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

BOOST_FIXTURE_TEST_SUITE( MutexTests, LocalFixture )

// --run_test=MutexTests/WaitTest1
BOOST_AUTO_TEST_CASE( WaitTest1 )
{
    Mutex mutex( true );
    EventWaitHandle event(true);

    Thread thread( [&mutex,&event]( )
    {
        mutex.Wait();
        event.Signal( );
        mutex.Release( );
    } );
    mutex.Release( );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( mutex.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=MutexTests/OpenTest1
BOOST_AUTO_TEST_CASE( OpenTest1 )
{
    WideString mutexName( L"OpenTest1MutexName" );
    Mutex mutex( mutexName, true );
    EventWaitHandle event(true);

    Thread thread( [&mutexName, &event]( )
    {
        auto mutex = Mutex::OpenExisting( mutexName );
        mutex.Wait( );
        event.Signal( );
        mutex.Release( );
    } );
    mutex.Release( );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( mutex.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=MutexTests/TryOpenTest1
BOOST_AUTO_TEST_CASE( TryOpenTest1 )
{
    WideString mutexName( L"OpenTest1MutexName" );
    Mutex mutex( mutexName, true );
    EventWaitHandle event( true );

    Thread thread( [&mutexName, &event]( )
    {
        auto mutex = Mutex::TryOpenExisting( mutexName );
        mutex.Wait( );
        event.Signal( );
        mutex.Release( );
    } );
    mutex.Release( );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( mutex.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}

// --run_test=MutexTests/WaitExReportsAbandonedMutex
BOOST_AUTO_TEST_CASE( WaitExReportsAbandonedMutex )
{
    using WaitResult = WaitableHandle::WaitResult;
    Mutex mutex( false );
    // The thread exits while it owns the mutex
    Thread first( [&mutex]( ) { mutex.Wait( ); } );
    first.join( );
    const bool abandoned = mutex.WaitEx( 10000 ) == WaitResult::Abandoned;
    BOOST_TEST( abandoned );
    // The calling thread owns the mutex now, so acquiring it again is not abandonment
    const bool owned = mutex.WaitEx( 0 ) == WaitResult::Signaled;
    BOOST_TEST( owned );
    mutex.Release( );
    mutex.Release( );

    // Wait does not distinguish an abandoned mutex from a released one
    Thread second( [&mutex]( ) { mutex.Wait( ); } );
    second.join( );
    const bool acquired = mutex.Wait( 10000 );
    BOOST_TEST( acquired );
    mutex.Release( );

    // Once the mutex has been acquired and released, it is no longer abandoned
    Thread third( [&mutex]( )
    {
        const bool signaled = mutex.WaitEx( 0 ) == WaitResult::Signaled;
        if ( signaled )
        {
            mutex.Release( );
        }
        return signaled ? 1 : 0;
    } );
    third.join( );
    const bool abandonmentReportedOnce = third.ExitCode( ) == 1;
    BOOST_TEST( abandonmentReportedOnce );
}
BOOST_AUTO_TEST_SUITE_END( )
