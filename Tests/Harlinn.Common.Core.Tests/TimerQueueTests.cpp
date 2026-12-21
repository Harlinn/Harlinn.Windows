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

BOOST_FIXTURE_TEST_SUITE( TimerQueueTests, LocalFixture )

// --run_test=TimerQueueTests/WaitTest1
BOOST_AUTO_TEST_CASE( WaitTest1 )
{
    size_t counter = 0;
    EventWaitHandle event( true );

    TimerQueue timerQueue;
    auto timer = timerQueue.CreateTimer( 100, 100, TimerQueueTimerFlags::Default, [&counter,&event]( )
    {
        counter++;
        if ( counter == 5 )
        {
            event.Signal( );
        }
    } );

    BOOST_CHECK( event.Wait( ) );
    timer.Close( );
    timerQueue.Close( );
}

BOOST_AUTO_TEST_CASE( PastDueAndInvalidDurations )
{
    EventWaitHandle fired( true );
    TimerQueue queue;
    auto timer = queue.CreateTimer( DateTime::UtcNow( ) - TimeSpan::FromSeconds( 1 ), TimerQueueTimerFlags::ExecuteOnlyOnce, [&fired]( )
    {
        fired.Signal( );
    } );
    BOOST_CHECK( fired.Wait( 5000 ) );
    BOOST_CHECK_THROW( timer.SetTimer( DateTime::UtcNow( ), TimeSpan( -1 ) ), std::out_of_range );
    timer.Close( );
    BOOST_CHECK_THROW( queue.CreateTimer( TimeSpan( -1 ), TimerQueueTimerFlags::Default, []( ) {} ), std::out_of_range );
    BOOST_CHECK_THROW( queue.CreateTimer( TimeSpan::MaxValue( ), TimerQueueTimerFlags::Default, []( ) {} ), std::out_of_range );
    queue.Close( );
}

BOOST_AUTO_TEST_CASE( LvalueCallbackArguments )
{
    EventWaitHandle fired( true );
    TimerQueue queue;
    int expected = 42;
    std::atomic<int> observed = 0;
    auto callback = [&fired, &observed]( int value )
    {
        observed = value;
        fired.Signal( );
    };
    auto timer = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, callback, expected );
    BOOST_CHECK( fired.Wait( 5000 ) );
    timer.Close( );
    BOOST_CHECK_EQUAL( observed.load( ), expected );
    queue.Close( );
}

// --run_test=TimerQueueTests/PeriodicTimerKeepsItsArguments
BOOST_AUTO_TEST_CASE( PeriodicTimerKeepsItsArguments )
{
    // A callable that takes an argument by value can only be invoked once without
    // copying the stored argument, so a move-only argument is rejected
    static_assert( !Harlinn::Common::Core::Internal::TimerQueueCallable<void( * )( std::unique_ptr<int> ), std::unique_ptr<int>> );
    static_assert( Harlinn::Common::Core::Internal::TimerQueueCallable<void( * )( std::unique_ptr<int>& ), std::unique_ptr<int>> );

    EventWaitHandle done( true );
    std::atomic<int> calls = 0;
    std::atomic<bool> intact = true;
    TimerQueue queue;
    auto timer = queue.CreateTimer( 1, 1, TimerQueueTimerFlags::Default, [&done, &calls, &intact]( std::string text, const std::vector<int>& numbers )
    {
        // The arguments used to be moved from by the first call
        if ( text != std::string( 64, 'x' ) || numbers.size( ) != 3 )
        {
            intact = false;
        }
        if ( ++calls == 5 )
        {
            done.Signal( );
        }
    }, std::string( 64, 'x' ), std::vector<int>{ 1, 2, 3 } );
    const bool fired = done.Wait( 10000 );
    timer.Close( );
    BOOST_REQUIRE( fired );
    const bool argumentsIntact = intact.load( );
    BOOST_TEST( argumentsIntact );
}

// --run_test=TimerQueueTests/NonBlockingCloseKeepsArgumentsAlive
BOOST_AUTO_TEST_CASE( NonBlockingCloseKeepsArgumentsAlive )
{
    EventWaitHandle running( true );
    EventWaitHandle proceed( true );
    EventWaitHandle done( true );
    std::atomic<bool> intact = false;
    auto token = std::make_shared<int>( 1 );
    std::weak_ptr<int> watch = token;
    TimerQueue queue;
    {
        auto timer = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce,
            [&running, &proceed, &done, &intact, token = std::move( token ), payload = std::string( 256, 'x' )]( )
        {
            running.Signal( );
            proceed.Wait( );
            // The timer object is gone by now. The callable and what it captured must
            // not be, which the address sanitizer verifies.
            intact = payload == std::string( 256, 'x' ) && *token == 1;
            done.Signal( );
        } );
        const bool started = running.Wait( 10000 );
        BOOST_REQUIRE( started );
        const bool closed = timer.Close( false ) && !timer && !timer.Close( );
        BOOST_TEST( closed );
    }
    const bool keptAlive = !watch.expired( );
    BOOST_TEST( keptAlive );
    proceed.Signal( );
    const bool completed = done.Wait( 10000 );
    BOOST_REQUIRE( completed );
    const bool argumentsIntact = intact.load( );
    BOOST_TEST( argumentsIntact );
    // The arguments are released once the callback has returned
    for ( int i = 0; i < 1000 && !watch.expired( ); ++i )
    {
        CurrentThread::Sleep( 10 );
    }
    const bool released = watch.expired( );
    BOOST_TEST( released );
    queue.Close( );
}

// --run_test=TimerQueueTests/CallbackCanCloseItsOwnTimer
BOOST_AUTO_TEST_CASE( CallbackCanCloseItsOwnTimer )
{
    EventWaitHandle created( true );
    EventWaitHandle done( true );
    std::atomic<int> calls = 0;
    std::atomic<bool> closed = false;
    TimerQueue queue;
    TimerQueueTimer timer;
    // The period is long, so that only the first callback runs
    timer = queue.CreateTimer( 0, 600000, TimerQueueTimerFlags::Default, [&created, &done, &calls, &closed, &timer]( )
    {
        created.Wait( );
        ++calls;
        // Waiting here would deadlock, so the callback must not wait for itself
        closed = timer.Close( false );
        done.Signal( );
    } );
    created.Signal( );
    const bool completed = done.Wait( 10000 );
    BOOST_REQUIRE( completed );
    queue.Close( );
    const bool closedByCallback = closed.load( ) && calls.load( ) == 1 && !timer;
    BOOST_TEST( closedByCallback );
}

// --run_test=TimerQueueTests/QueueCanBeDestroyedBeforeItsTimers
BOOST_AUTO_TEST_CASE( QueueCanBeDestroyedBeforeItsTimers )
{
    std::atomic<int> calls = 0;
    EventWaitHandle done( true );
    TimerQueueTimer pending;
    TimerQueueTimer fired;
    {
        TimerQueue queue;
        pending = queue.CreateTimer( 600000, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&calls]( ) { ++calls; } );
        fired = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&calls, &done]( )
        {
            ++calls;
            done.Signal( );
        } );
        const bool completed = done.Wait( 10000 );
        BOOST_REQUIRE( completed );
    }
    // Destroying the queue deleted the native timers. The objects that refer to them
    // used to pass their dangling handles to the system when they were closed.
    const bool stillOwned = static_cast<bool>( pending ) && static_cast<bool>( fired );
    BOOST_TEST( stillOwned );
    BOOST_CHECK_THROW( pending.SetTimer( 1, 0 ), std::invalid_argument );
    const bool closed = pending.Close( ) && fired.Close( false ) && !pending && !fired;
    BOOST_TEST( closed );
    const bool onlyTheDueTimerFired = calls.load( ) == 1;
    BOOST_TEST( onlyTheDueTimerFired );

    TimerQueueTimer empty;
    const bool nothingToClose = !empty && !empty.Close( );
    BOOST_TEST( nothingToClose );
    BOOST_CHECK_THROW( empty.SetTimer( 1, 0 ), std::invalid_argument );
}

// --run_test=TimerQueueTests/QueueCloseWithoutWaitingLetsCallbacksFinish
BOOST_AUTO_TEST_CASE( QueueCloseWithoutWaitingLetsCallbacksFinish )
{
    EventWaitHandle running( true );
    EventWaitHandle proceed( true );
    EventWaitHandle drained( true );
    std::atomic<bool> finished = false;
    TimerQueue queue;
    auto timer = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&running, &proceed, &finished, payload = std::string( 256, 'y' )]( )
    {
        running.Signal( );
        proceed.Wait( );
        finished = payload == std::string( 256, 'y' );
    } );
    const bool started = running.Wait( 10000 );
    BOOST_REQUIRE( started );

    // Closing the queue while a callback runs used to throw ERROR_IO_PENDING and leave
    // the queue to be deleted a second time
    const bool closed = queue.Close( drained );
    BOOST_TEST( closed );
    const bool nothingLeftToClose = !queue.Close( drained ) && !queue.Close( false );
    BOOST_TEST( nothingLeftToClose );
    const bool notDrainedYet = !drained.Wait( 50 );
    BOOST_TEST( notDrainedYet );
    // The timer was deleted with the queue, but its callback is still using the arguments
    const bool timerClosed = timer.Close( false );
    BOOST_TEST( timerClosed );
    proceed.Signal( );
    const bool drainedAfterCallback = drained.Wait( 10000 ) && finished.load( );
    BOOST_TEST( drainedAfterCallback );

    // The queue object creates a new native queue when it is used again
    EventWaitHandle again( true );
    auto second = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&again]( ) { again.Signal( ); } );
    const bool reusable = again.Wait( 10000 );
    BOOST_TEST( reusable );
    second.Close( );
    const bool closedAgain = queue.Close( ) && !queue.Close( );
    BOOST_TEST( closedAgain );
}

// --run_test=TimerQueueTests/WaitingCloseAfterNonBlockingQueueClose
BOOST_AUTO_TEST_CASE( WaitingCloseAfterNonBlockingQueueClose )
{
    EventWaitHandle running( true );
    EventWaitHandle proceed( true );
    std::atomic<bool> finished = false;
    TimerQueue queue;
    auto timer = queue.CreateTimer( 0, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&running, &proceed, &finished]( )
    {
        running.Signal( );
        proceed.Wait( );
        CurrentThread::Sleep( 20 );
        finished = true;
    } );
    const bool started = running.Wait( 10000 );
    BOOST_REQUIRE( started );
    const bool closed = queue.Close( false );
    BOOST_TEST( closed );
    proceed.Signal( );
    // A waiting close must not return before the callback has, although the queue
    // has already deleted the timer
    const bool timerClosed = timer.Close( true );
    const bool waitedForCallback = finished.load( );
    BOOST_TEST( timerClosed );
    BOOST_TEST( waitedForCallback );
}

// --run_test=TimerQueueTests/MoveOperations
BOOST_AUTO_TEST_CASE( MoveOperations )
{
    static_assert( !std::is_copy_constructible_v<TimerQueue> && !std::is_copy_constructible_v<TimerQueueTimer> );
    static_assert( std::is_nothrow_move_constructible_v<TimerQueue> && std::is_nothrow_move_constructible_v<TimerQueueTimer> );

    EventWaitHandle fired( true );
    auto queue = TimerQueue::Create( );
    const bool created = queue.Value( ) != nullptr;
    BOOST_TEST( created );
    auto timer = queue.CreateTimer( 600000, 0, TimerQueueTimerFlags::ExecuteOnlyOnce, [&fired]( ) { fired.Signal( ); } );
    TimerQueueTimer moved( std::move( timer ) );
    const bool timerMoved = !timer && moved;
    BOOST_TEST( timerMoved );
    TimerQueue other( std::move( queue ) );
    // The timer still belongs to the native queue, which the other object now owns
    moved.SetTimer( 0, 0 );
    const bool firedAfterMove = fired.Wait( 10000 );
    BOOST_TEST( firedAfterMove );
    timer = std::move( moved );
    const bool assigned = timer && !moved;
    BOOST_TEST( assigned );
    const bool closed = timer.Close( ) && other.Close( ) && !queue.Close( );
    BOOST_TEST( closed );
}

BOOST_AUTO_TEST_SUITE_END( )
