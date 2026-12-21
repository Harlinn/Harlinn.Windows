/*
   Copyright 2024-2026 Espen Harlinn

   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at

       http://www.apache.org/licenses/LICENSE-2.0

   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.
*/

#include "pch.h"

using namespace Harlinn::Common::Core;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };
}

BOOST_FIXTURE_TEST_SUITE( SpinlockTests, LocalFixture )

// --run_test=SpinlockTests/LockTest1
BOOST_AUTO_TEST_CASE( LockTest1 )
{
    Spinlock spinlock( true );
    EventWaitHandle event( true );

    Thread thread( [&spinlock, &event]( )
    {
        spinlock.lock();
        event.Signal( );
        spinlock.unlock( );
    } );
    spinlock.unlock( );
    BOOST_CHECK( event.Wait( ) );
    spinlock.lock( );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=SpinlockTests/TryLockTest1
BOOST_AUTO_TEST_CASE( TryLockTest1 )
{
    Spinlock spinlock( true );
    EventWaitHandle event( true );

    Thread thread( [&spinlock, &event]( )
    {
        while ( !spinlock.try_lock( ) )
        {
        }
        event.Signal( );
        spinlock.unlock( );
    } );
    spinlock.unlock( );
    BOOST_CHECK( event.Wait( ) );
    spinlock.lock( );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=SpinlockTests/TryLockAndIsLocked
BOOST_AUTO_TEST_CASE( TryLockAndIsLocked )
{
    Spinlock spinlock;
    const bool initiallyFree = !spinlock.IsLocked( );
    BOOST_TEST( initiallyFree );
    const bool acquiredOnce = spinlock.try_lock( ) && spinlock.IsLocked( ) && !spinlock.try_lock( );
    BOOST_TEST( acquiredOnce );
    spinlock.unlock( );
    const bool released = !spinlock.IsLocked( ) && spinlock.try_lock( );
    BOOST_TEST( released );
    spinlock.unlock( );

    Spinlock locked( true );
    const bool createdLocked = locked.IsLocked( ) && !locked.try_lock( );
    BOOST_TEST( createdLocked );
    locked.unlock( );
}

// --run_test=SpinlockTests/MutualExclusionWithMoreThreadsThanProcessors
BOOST_AUTO_TEST_CASE( MutualExclusionWithMoreThreadsThanProcessors )
{
    // With more threads than processors, lock owners get preempted and the threads
    // that wait for them have to give up their time slice rather than spin
    const size_t threadCount = Thread::HardwareConcurrency( ) * 2;
    constexpr size_t Iterations = 5000;
    Spinlock spinlock;
    size_t counter = 0;
    int inside = 0;
    std::atomic<bool> overlapped = false;
    ThreadGroup threads;
    for ( size_t i = 0; i < threadCount; ++i )
    {
        threads.Add( [&spinlock, &counter, &inside, &overlapped]( )
        {
            for ( size_t j = 0; j < Iterations; ++j )
            {
                std::lock_guard guard( spinlock );
                if ( ++inside != 1 )
                {
                    overlapped = true;
                }
                ++counter;
                --inside;
            }
        } );
    }
    const bool completed = threads.Wait( 120000 );
    BOOST_REQUIRE( completed );
    const bool exclusive = !overlapped.load( );
    BOOST_TEST( exclusive );
    const bool allCounted = counter == threadCount * Iterations;
    BOOST_TEST( allCounted );
    const bool freeAtTheEnd = !spinlock.IsLocked( );
    BOOST_TEST( freeAtTheEnd );
}

BOOST_AUTO_TEST_SUITE_END( )
