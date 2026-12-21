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

BOOST_FIXTURE_TEST_SUITE( CriticalSectionTests, LocalFixture )

// --run_test=CriticalSectionTests/DefaultConstructorTest1
BOOST_AUTO_TEST_CASE( DefaultConstructorTest1 )
{
    static_assert( std::is_copy_assignable_v<CriticalSection> == false );
    static_assert( std::is_copy_constructible_v<CriticalSection> == false );
    static_assert( std::is_move_assignable_v<CriticalSection> == false );
    static_assert( std::is_move_constructible_v<CriticalSection> == false );
    CriticalSection criticalSection1;
    BOOST_CHECK( criticalSection1.TryEnter() );
}

// --run_test=CriticalSectionTests/EnterTest1
BOOST_AUTO_TEST_CASE( EnterTest1 )
{
    CriticalSection criticalSection;
    criticalSection.Enter( );
    EventWaitHandle event( true );

    Thread thread( [&criticalSection, &event]( )
    {
        criticalSection.Enter( );
        event.Signal( );
        criticalSection.Leave( );
    } );
    criticalSection.Leave( );
    BOOST_CHECK( event.Wait( ) );
    criticalSection.Enter();
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=CriticalSectionTests/TryEnterTest1
BOOST_AUTO_TEST_CASE( TryEnterTest1 )
{
    CriticalSection criticalSection;
    criticalSection.Enter( );
    EventWaitHandle event( true );
    std::atomic<bool> enteredCriticalSection = false;
    Thread thread( [&criticalSection, &event,&enteredCriticalSection]( )
    {
        if ( criticalSection.TryEnter( ) )
        {
            enteredCriticalSection = true;
            event.Signal( );
            criticalSection.Leave( );
        }
        else
        {
            event.Signal( );
        }
    } );
    criticalSection.Leave( );
    BOOST_CHECK( event.Wait( ) );
    criticalSection.Enter( );
    BOOST_CHECK( enteredCriticalSection.load() == true );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=CriticalSectionTests/SetSpinCountOnConstObject
BOOST_AUTO_TEST_CASE( SetSpinCountOnConstObject )
{
    const CriticalSection criticalSection( 100 );
    criticalSection.SetSpinCount( 200 );
    // The spin count is always zero on a single processor system
    const DWORD expected = GetActiveProcessorCount( ALL_PROCESSOR_GROUPS ) > 1 ? 200 : 0;
    const bool previousReturned = criticalSection.SetSpinCount( 300 ) == expected;
    BOOST_TEST( previousReturned );
}

// --run_test=CriticalSectionTests/ConditionVariableWaitsForPredicate
BOOST_AUTO_TEST_CASE( ConditionVariableWaitsForPredicate )
{
    CriticalSection criticalSection;
    ConditionVariable condition;
    int stage = 0;
    Thread worker( [&criticalSection, &condition, &stage]( )
    {
        for ( int next = 1; next <= 3; ++next )
        {
            CurrentThread::Sleep( 5 );
            {
                std::unique_lock lock( criticalSection );
                stage = next;
            }
            // Each change wakes the waiter, which must go back to sleep until stage 3
            condition.WakeAll( );
        }
    } );
    {
        std::unique_lock lock( criticalSection );
        condition.Sleep( criticalSection, [&stage]( ) { return stage == 3; } );
        const bool reachedLastStage = stage == 3;
        BOOST_TEST( reachedLastStage );
        // A predicate that already holds is not waited for, even with no time to wait
        const bool satisfied = condition.Sleep( criticalSection, 0, [&stage]( ) { return stage == 3; } );
        BOOST_TEST( satisfied );
        const bool notSatisfied = !condition.Sleep( criticalSection, 0, [ ]( ) { return false; } );
        BOOST_TEST( notSatisfied );
    }
    worker.join( );
}

// --run_test=CriticalSectionTests/ConditionVariableTimeoutCoversTheWholeWait
BOOST_AUTO_TEST_CASE( ConditionVariableTimeoutCoversTheWholeWait )
{
    CriticalSection criticalSection;
    ConditionVariable condition;
    std::atomic<bool> stop = false;
    // Wakes the waiter far more often than the timeout. A wait that started over on
    // every wakeup would not time out until the thread stops, after two seconds.
    Thread waker( [&condition, &stop]( )
    {
        const auto end = std::chrono::steady_clock::now( ) + std::chrono::seconds( 2 );
        while ( !stop.load( ) && std::chrono::steady_clock::now( ) < end )
        {
            condition.WakeAll( );
            CurrentThread::Sleep( 1 );
        }
    } );
    std::chrono::steady_clock::duration elapsed{ };
    bool timedOut = false;
    {
        std::unique_lock lock( criticalSection );
        const auto start = std::chrono::steady_clock::now( );
        timedOut = !condition.Sleep( criticalSection, 100, [ ]( ) { return false; } );
        elapsed = std::chrono::steady_clock::now( ) - start;
    }
    stop = true;
    waker.join( );
    BOOST_TEST( timedOut );
    const bool waitedForTheTimeout = elapsed >= std::chrono::milliseconds( 95 );
    BOOST_TEST( waitedForTheTimeout );
    const bool didNotStartOver = elapsed < std::chrono::milliseconds( 1500 );
    BOOST_TEST( didNotStartOver );
}




BOOST_AUTO_TEST_SUITE_END( )