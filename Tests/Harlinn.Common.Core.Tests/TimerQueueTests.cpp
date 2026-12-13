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

BOOST_AUTO_TEST_SUITE_END( )
