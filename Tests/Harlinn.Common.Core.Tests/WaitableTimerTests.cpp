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

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    void __stdcall CountTimerCompletion( void* argument, DWORD, DWORD )
    {
        ++*static_cast<int*>( argument );
    }
}

BOOST_FIXTURE_TEST_SUITE( WaitableTimerTests, LocalFixture )

// --run_test=WaitableTimerTests/WaitTest1
BOOST_AUTO_TEST_CASE( WaitTest1 )
{
    WaitableTimer waitableTimer( true );
    EventWaitHandle event( true );

    Thread thread( [&waitableTimer, &event]( )
    {
        waitableTimer.Wait( );
        waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
        event.Signal( );

    } );
    waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( waitableTimer.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=WaitableTimerTests/OpenTest1
BOOST_AUTO_TEST_CASE( OpenTest1 )
{
    WideString waitableTimerName( L"OpenTest1WaitableTimerName" );
    WaitableTimer waitableTimer( waitableTimerName, true );
    EventWaitHandle event( true );

    Thread thread( [&waitableTimerName, &event]( )
    {
        auto waitableTimer = WaitableTimer::OpenExisting( waitableTimerName );
        waitableTimer.Wait( );
        waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
        event.Signal( );

    } );
    waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( waitableTimer.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=WaitableTimerTests/TryOpenTest1
BOOST_AUTO_TEST_CASE( TryOpenTest1 )
{
    WideString waitableTimerName( L"OpenTest1WaitableTimerName" );
    WaitableTimer waitableTimer( waitableTimerName, true );
    EventWaitHandle event( true );

    Thread thread( [&waitableTimerName, &event]( )
    {
        auto waitableTimer = WaitableTimer::TryOpenExisting( waitableTimerName );
        waitableTimer.Wait( );
        waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
        event.Signal( );

    } );
    waitableTimer.SetTimer( TimeSpan::FromMilliseconds( 10 ) );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( waitableTimer.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

BOOST_AUTO_TEST_CASE( DurationBounds )
{
    EventWaitHandle event( true );
    const TimeSpan negative( -1 );
    const TimeSpan infiniteMilliseconds( static_cast<Int64>( INFINITE ) * TimeSpan::TicksPerMillisecond );
    BOOST_CHECK_THROW( event.Wait( negative ), std::out_of_range );
    BOOST_CHECK_THROW( event.Wait( infiniteMilliseconds ), std::out_of_range );
    BOOST_CHECK( !event.Wait( TimeSpan( 0 ) ) );

    CriticalSection criticalSection;
    ConditionVariable condition;
    {
        std::unique_lock lock( criticalSection );
        BOOST_CHECK_THROW( condition.Sleep( criticalSection, negative ), std::out_of_range );
        BOOST_CHECK_THROW( condition.Sleep( criticalSection, infiniteMilliseconds ), std::out_of_range );
        BOOST_CHECK( !condition.Sleep( criticalSection, TimeSpan( 0 ) ) );
    }

    WaitableTimer timer( true );
    BOOST_CHECK_THROW( timer.SetTimer( TimeSpan::MinValue( ) ), std::out_of_range );
    BOOST_CHECK_THROW( timer.SetTimer( TimeSpan( 0 ), negative ), std::out_of_range );
    const TimeSpan largePeriod( ( static_cast<Int64>( LONG_MAX ) + 1 ) * TimeSpan::TicksPerMillisecond );
    BOOST_CHECK_THROW( timer.SetTimer( TimeSpan( 0 ), largePeriod ), std::out_of_range );
    LARGE_INTEGER due{};
    BOOST_CHECK_THROW( timer.SetTimer( due, static_cast<DWORD>( LONG_MAX ) + 1 ), std::out_of_range );
}

BOOST_AUTO_TEST_CASE( LightweightSemaphorePermitAccounting )
{
    using TestSemaphore = Core::Internal::LightweightSemaphoreImpl<Semaphore, 0>;
    TestSemaphore semaphore( 1 );
    BOOST_CHECK( semaphore.Wait( 0 ) );
    BOOST_CHECK( !semaphore.Wait( 1 ) );
    BOOST_CHECK_EQUAL( semaphore.WaitMany( 2, 1 ), 0 );
    semaphore.Release( 2 );
    BOOST_CHECK_EQUAL( semaphore.WaitMany( 3, 0 ), 2 );
    BOOST_CHECK( !semaphore.Wait( 0 ) );
    BOOST_CHECK_THROW( TestSemaphore( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( semaphore.Release( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( semaphore.TryWaitMany( -1 ), std::invalid_argument );
    semaphore.Release( ( std::numeric_limits<Int32>::max )( ) );
    BOOST_CHECK_THROW( semaphore.Release( 1 ), std::overflow_error );
    BOOST_CHECK_EQUAL( semaphore.Available( ), static_cast<size_t>( ( std::numeric_limits<Int32>::max )( ) ) );

    Core::Internal::LightweightSemaphoreImpl<SemaphoreEx, 0> interruptible( 1 );
    BOOST_CHECK( interruptible.Wait( 0 ) );
    BOOST_CHECK( !interruptible.Wait( 1 ) );
}

BOOST_AUTO_TEST_CASE( LightweightSemaphoreTimeoutReleaseRace )
{
    for ( int iteration = 0; iteration < 10; ++iteration )
    {
        Core::Internal::LightweightSemaphoreImpl<Semaphore, 0> semaphore;
        EventWaitHandle ready( true );
        EventWaitHandle start( true );
        std::atomic<int> waiting = 0;
        std::atomic<int> acquired = 0;
        ThreadGroup threads;
        for ( int i = 0; i < 8; ++i )
        {
            threads.Add( [&]
            {
                if ( ++waiting == 8 ) ready.Signal( );
                start.Wait( );
                if ( semaphore.Wait( 2 ) ) ++acquired;
            } );
        }
        BOOST_CHECK( ready.Wait( 5000 ) );
        start.Signal( );
        semaphore.Release( 4 );
        threads.join( );
        BOOST_CHECK_EQUAL( static_cast<size_t>( acquired.load( ) ) + semaphore.Available( ), 4u );
    }
}

// --run_test=WaitableTimerTests/CompletionRoutineRunsInAlertableWait
BOOST_AUTO_TEST_CASE( CompletionRoutineRunsInAlertableWait )
{
    using WaitResult = WaitableHandle::WaitResult;
    int completions = 0;
    WaitableTimer timer( true );
    timer.SetTimer( TimeSpan::FromMilliseconds( 5 ), TimeSpan( ), CountTimerCompletion, &completions, false );
    // The timer is signaled, but its completion routine cannot run in a wait that is
    // not alertable
    const bool signaled = timer.WaitEx( 10000, false ) == WaitResult::Signaled && completions == 0;
    BOOST_TEST( signaled );
    EventWaitHandle never( true );
    const bool completed = never.WaitEx( 10000, true ) == WaitResult::IoCompletion && completions == 1;
    BOOST_TEST( completed );
    timer.Cancel( );
}

// --run_test=WaitableTimerTests/LightweightSemaphoreTryLockAndTimeSpanWait
BOOST_AUTO_TEST_CASE( LightweightSemaphoreTryLockAndTimeSpanWait )
{
    LightweightSemaphore semaphore( 1 );
    const bool acquiredOnce = semaphore.try_lock( ) && !semaphore.try_lock( ) && semaphore.Available( ) == 0;
    BOOST_TEST( acquiredOnce );

    // try_lock used to spin thousands of times before it gave up. Timing the fastest
    // of several batches keeps the check independent of how busy the machine is.
    auto fastest = std::chrono::steady_clock::duration::max( );
    for ( int batch = 0; batch < 5; ++batch )
    {
        const auto start = std::chrono::steady_clock::now( );
        for ( int i = 0; i < 200; ++i )
        {
            semaphore.try_lock( );
        }
        fastest = ( std::min )( fastest, std::chrono::steady_clock::now( ) - start );
    }
    const bool doesNotSpin = fastest < std::chrono::milliseconds( 4 );
    BOOST_TEST( doesNotSpin );

    semaphore.unlock( );
    const bool timedWaits = semaphore.Wait( TimeSpan::FromMilliseconds( 100 ) ) && !semaphore.Wait( TimeSpan( 1 ) );
    BOOST_TEST( timedWaits );
    BOOST_CHECK_THROW( semaphore.Wait( TimeSpan( -1 ) ), std::out_of_range );
    const bool unchanged = semaphore.Available( ) == 0;
    BOOST_TEST( unchanged );
}

BOOST_AUTO_TEST_SUITE_END( )
