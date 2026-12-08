#include "pch.h"
#include <HCCSignal.h>

#include <atomic>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( SignalTests )

BOOST_AUTO_TEST_CASE( OrderedHandlersReceiveReferencesAndIndependentValues )
{
    Signal<void( int&, std::string )> signal;
    std::vector<std::string> seen;
    signal.connect(
        [&]( int& value, std::string text )
        {
            value += 1;
            text += " changed";
            seen.push_back( text );
        } );
    signal.connect(
        [&]( int& value, std::string text )
        {
            value *= 2;
            seen.push_back( text );
        } );
    int value = 2;
    signal( value, "original" );
    bool result = value == 6 && seen == std::vector<std::string>{ "original changed", "original" };
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( ConnectionsAreNonOwningAndDisconnectIndependently )
{
    Signal<void( )> signal;
    int count = 0;
    auto first = signal.connect( [&] { ++count; } );
    auto copy = first;
    signal.connect( [&] { count += 10; } );
    bool initial = first.connected( ) && signal.num_slots( ) == 2 && !signal.empty( );
    BOOST_TEST( initial );
    copy.disconnect( );
    signal( );
    bool afterDisconnect = !first.connected( ) && signal.num_slots( ) == 1 && count == 10;
    BOOST_TEST( afterDisconnect );
    signal.disconnect_all_slots( );
    bool empty = signal.empty( ) && signal.num_slots( ) == 0;
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( ScopedConnectionAndSignalMovesPreserveOwnership )
{
    Signal<void( )> signal;
    int count = 0;
    auto connection = signal.connect( [&] { ++count; } );
    {
        ScopedSignalConnection first( connection );
        ScopedSignalConnection second( std::move( first ) );
        Signal<void( )> moved( std::move( signal ) );
        moved( );
        signal = std::move( moved );
        bool alive = second.connected( ) && connection.connected( ) && count == 1;
        BOOST_TEST( alive );
    }
    signal( );
    bool disconnected = !connection.connected( ) && count == 1;
    BOOST_TEST( disconnected );
}

BOOST_AUTO_TEST_CASE( ConnectionOutlivesSignalAndDisconnectReleasesCaptures )
{
    SignalConnection connection;
    std::weak_ptr<int> weak;
    {
        Signal<void( )> signal;
        auto value = std::make_shared<int>( 3 );
        weak = value;
        connection = signal.connect( [value] {} );
        value.reset( );
        bool retained = !weak.expired( );
        BOOST_TEST( retained );
        connection.disconnect( );
        bool released = weak.expired( );
        BOOST_TEST( released );
        connection = signal.connect( [] {} );
    }
    bool expired = !connection.connected( );
    BOOST_TEST( expired );
    connection.disconnect( );
}

BOOST_AUTO_TEST_CASE( MutationDuringEmissionUsesSnapshotAndHonorsDisconnect )
{
    Signal<void( )> signal;
    SignalConnection second;
    std::vector<int> calls;
    bool added = false;
    signal.connect(
        [&]
        {
            calls.push_back( 1 );
            second.disconnect( );
            if ( !added )
            {
                added = true;
                signal.connect( [&] { calls.push_back( 3 ); } );
            }
        } );
    second = signal.connect( [&] { calls.push_back( 2 ); } );
    signal( );
    bool firstEmission = calls == std::vector<int>{ 1 };
    BOOST_TEST( firstEmission );
    signal( );
    bool secondEmission = calls == std::vector<int>{ 1, 1, 3 };
    BOOST_TEST( secondEmission );
}

BOOST_AUTO_TEST_CASE( RecursiveEmissionTakesNewSnapshot )
{
    Signal<void( int )> signal;
    std::vector<int> calls;
    signal.connect(
        [&]( int depth )
        {
            calls.push_back( 10 + depth );
            if ( depth == 0 )
            {
                signal.connect( [&]( int nestedDepth ) { calls.push_back( 30 + nestedDepth ); } );
                signal( 1 );
            }
        } );
    signal.connect( [&]( int depth ) { calls.push_back( 20 + depth ); } );
    signal( 0 );
    bool expected = calls == std::vector<int>{ 10, 11, 21, 31, 20 };
    BOOST_TEST( expected );
}

BOOST_AUTO_TEST_CASE( ExceptionsPropagateAndEmptyCallbacksAreRejected )
{
    Signal<void( )> signal;
    BOOST_CHECK_THROW( signal.connect( std::function<void( )>{ } ), std::invalid_argument );
    bool empty = signal.empty( );
    BOOST_TEST( empty );
    int count = 0;
    auto throwing = signal.connect( [] { throw std::runtime_error( "callback" ); } );
    signal.connect( [&] { ++count; } );
    BOOST_CHECK_THROW( signal( ), std::runtime_error );
    bool stopped = count == 0;
    BOOST_TEST( stopped );
    throwing.disconnect( );
    signal( );
    bool recovered = count == 1;
    BOOST_TEST( recovered );
}

BOOST_AUTO_TEST_CASE( ConcurrentDisconnectDoesNotWaitForActiveCallback )
{
    Signal<void( )> signal;
    std::promise<void> entered;
    std::promise<void> release;
    auto released = release.get_future( ).share( );
    std::atomic<int> count{ 0 };
    auto connection = signal.connect(
        [&]
        {
            entered.set_value( );
            released.wait( );
            ++count;
        } );
    std::thread emitter( [&] { signal( ); } );
    entered.get_future( ).wait( );
    connection.disconnect( );
    bool disconnected = !connection.connected( );
    BOOST_TEST( disconnected );
    release.set_value( );
    emitter.join( );
    signal( );
    bool once = count.load( ) == 1;
    BOOST_TEST( once );
}

BOOST_AUTO_TEST_CASE( ConcurrentConnectAndEmit )
{
    Signal<void( )> signal;
    constexpr int threadCount = 4;
    constexpr int handlersPerThread = 32;
    std::atomic<int> calls{ 0 };
    std::vector<std::thread> threads;
    for ( int i = 0; i < threadCount; ++i )
    {
        threads.emplace_back(
            [&]
            {
                for ( int j = 0; j < handlersPerThread; ++j )
                {
                    signal.connect( [&] { ++calls; } );
                    signal( );
                }
            } );
    }
    for ( auto& thread : threads )
    {
        thread.join( );
    }
    calls = 0;
    signal( );
    bool allConnected = signal.num_slots( ) == threadCount * handlersPerThread;
    bool allCalled = calls.load( ) == threadCount * handlersPerThread;
    BOOST_TEST( allConnected );
    BOOST_TEST( allCalled );
}

BOOST_AUTO_TEST_CASE( DisconnectAllAllowsReentrantCaptureDestruction )
{
    Signal<void( )> signal;
    int calls = 0;
    struct ReconnectOnDestruction
    {
        Signal<void( )>* signal;
        int* calls;
        ~ReconnectOnDestruction( )
        {
            signal->connect( [counter = calls] { ++*counter; } );
        }
    };
    auto captured = std::make_shared<ReconnectOnDestruction>( &signal, &calls );
    auto old = signal.connect( [captured] {} );
    captured.reset( );
    signal.disconnect_all_slots( );
    signal( );
    bool result = !old.connected( ) && signal.num_slots( ) == 1 && calls == 1;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( DestroyingSignalDuringEmissionDisconnectsRemainingHandlers )
{
    auto signal = std::make_unique<Signal<void( )>>( );
    int calls = 0;
    auto first = signal->connect(
        [&]
        {
            signal.reset( );
            ++calls;
        } );
    auto second = signal->connect( [&] { calls += 10; } );
    ( *signal )( );
    bool result = !signal && calls == 1 && !first.connected( ) && !second.connected( );
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( MoveAssignmentDisconnectsPreviousSubscribers )
{
    Signal<void( )> source;
    Signal<void( )> destination;
    int calls = 0;
    auto previous = destination.connect( [&] { calls += 10; } );
    auto current = source.connect( [&] { ++calls; } );
    destination = std::move( source );
    destination( );
    bool result = !previous.connected( ) && current.connected( ) && source.empty( ) && calls == 1;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_SUITE_END( )
