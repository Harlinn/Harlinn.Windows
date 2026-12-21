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

BOOST_FIXTURE_TEST_SUITE( SlimReaderWriterLockTests, LocalFixture )

// --run_test=SlimReaderWriterLockTests/AcquireExclusiveTest1
BOOST_AUTO_TEST_CASE( AcquireExclusiveTest1 )
{
    static_assert( std::is_copy_assignable_v<SlimReaderWriterLock> == false );
    static_assert( std::is_copy_constructible_v<SlimReaderWriterLock> == false );
    static_assert( std::is_move_assignable_v<SlimReaderWriterLock> == false );
    static_assert( std::is_move_constructible_v<SlimReaderWriterLock> == false );

    SlimReaderWriterLock slimReaderWriterLock;
    slimReaderWriterLock.AcquireExclusive( );
    EventWaitHandle event( true );
    bool success = false;

    Thread thread( [&slimReaderWriterLock, &event,&success]( )
    {
        slimReaderWriterLock.AcquireExclusive();
        success = true;
        event.Signal( );
        slimReaderWriterLock.ReleaseExclusive( );
    } );
    slimReaderWriterLock.ReleaseExclusive( );
    BOOST_CHECK( event.Wait( ) );
    slimReaderWriterLock.AcquireExclusive( );
    BOOST_CHECK( success );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=SlimReaderWriterLockTests/TryAcquireExclusiveTest1
BOOST_AUTO_TEST_CASE( TryAcquireExclusiveTest1 )
{
    SlimReaderWriterLock slimReaderWriterLock;
    slimReaderWriterLock.AcquireExclusive( );
    EventWaitHandle event( true );
    bool success = false;

    Thread thread( [&slimReaderWriterLock, &event, &success]( )
    {
        while ( !slimReaderWriterLock.TryAcquireExclusive( ) )
        {
            
        }
        success = true;
        event.Signal( );
        slimReaderWriterLock.ReleaseExclusive( );
    } );
    slimReaderWriterLock.ReleaseExclusive( );
    BOOST_CHECK( event.Wait( ) );
    slimReaderWriterLock.AcquireExclusive( );
    BOOST_CHECK( success );
    BOOST_CHECK( thread.Wait( ) );
}



// --run_test=SlimReaderWriterLockTests/AcquireSharedTest1
BOOST_AUTO_TEST_CASE( AcquireSharedTest1 )
{
    SlimReaderWriterLock slimReaderWriterLock;
    slimReaderWriterLock.AcquireExclusive( );
    EventWaitHandle event( true );
    bool success = false;

    Thread thread( [&slimReaderWriterLock, &event, &success]( )
    {
        slimReaderWriterLock.AcquireShared( );
        success = true;
        event.Signal( );
        slimReaderWriterLock.ReleaseShared( );
    } );
    slimReaderWriterLock.ReleaseExclusive( );
    BOOST_CHECK( event.Wait( ) );
    slimReaderWriterLock.AcquireExclusive( );
    BOOST_CHECK( success );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=SlimReaderWriterLockTests/TryAcquireSharedTest1
BOOST_AUTO_TEST_CASE( TryAcquireSharedTest1 )
{
    SlimReaderWriterLock slimReaderWriterLock;
    slimReaderWriterLock.AcquireExclusive( );
    EventWaitHandle event( true );
    bool success = false;

    Thread thread( [&slimReaderWriterLock, &event, &success]( )
    {
        while ( !slimReaderWriterLock.TryAcquireShared( ) )
        {
        }
        success = true;
        event.Signal( );
        slimReaderWriterLock.ReleaseShared( );
    } );
    slimReaderWriterLock.ReleaseExclusive( );
    BOOST_CHECK( event.Wait( ) );
    slimReaderWriterLock.AcquireExclusive( );
    BOOST_CHECK( success );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=SlimReaderWriterLockTests/ConditionVariableWaitsForPredicate
BOOST_AUTO_TEST_CASE( ConditionVariableWaitsForPredicate )
{
    static_assert( noexcept( std::declval<const SlimReaderWriterLock&>( ).lock( ) ) );
    static_assert( noexcept( std::declval<const SlimReaderWriterLock&>( ).unlock_shared( ) ) );

    SlimReaderWriterLock slimReaderWriterLock;
    ConditionVariable condition;
    int value = 0;
    Thread writer( [&slimReaderWriterLock, &condition, &value]( )
    {
        CurrentThread::Sleep( 10 );
        {
            std::unique_lock lock( slimReaderWriterLock );
            value = 1;
        }
        condition.WakeAll( );
    } );
    {
        // Waiting with the lock held in shared mode lets the writer in
        std::shared_lock lock( slimReaderWriterLock );
        condition.Sleep( slimReaderWriterLock, [&value]( ) { return value == 1; }, true );
        const bool changeSeen = value == 1;
        BOOST_TEST( changeSeen );
        const bool timedOut = !condition.Sleep( slimReaderWriterLock, 20, [ ]( ) { return false; }, true );
        BOOST_TEST( timedOut );
    }
    writer.join( );
    {
        std::unique_lock lock( slimReaderWriterLock );
        const bool satisfied = condition.Sleep( slimReaderWriterLock, 0, [&value]( ) { return value == 1; } );
        BOOST_TEST( satisfied );
        const bool timedOut = !condition.Sleep( slimReaderWriterLock, 20, [ ]( ) { return false; } );
        BOOST_TEST( timedOut );
    }
    // The lock is still usable, so each wait released and reacquired it in the right mode
    const bool usable = slimReaderWriterLock.TryAcquireExclusive( );
    BOOST_TEST( usable );
    slimReaderWriterLock.ReleaseExclusive( );
}



BOOST_AUTO_TEST_SUITE_END( )