#include "pch.h"
#include <HCCActiveObject.h>

#include <atomic>
#include <chrono>
#include <future>
#include <functional>
#include <memory>
#include <stdexcept>
#include <thread>
#include <vector>

using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::Concurrency;

namespace
{
    template <size_t capacity>
    class TestActiveObjectT : public ActiveObject<int, capacity>
    {
    public:
        using Base = ActiveObject<int, capacity>;
        std::function<void( )> before;
        std::function<void( int )> process;
        std::function<void( )> after;

        TestActiveObjectT( ) : Base( L"ActiveObjectTests" )
        {
        }

    protected:
        bool IsStopMessage( const int& message ) const noexcept override
        {
            return message == -1;
        }
        void PostStopMessage( ) override
        {
            this->PostMessage( -1 );
        }
        void BeforeProcessMessages( ) override
        {
            Base::BeforeProcessMessages( );
            if ( before )
                before( );
        }
        void ProcessMessage( const int& message ) override
        {
            if ( process )
                process( message );
            else
                Base::ProcessMessage( message );
        }
        void AfterProcessMessages( ) override
        {
            if ( after )
                after( );
        }
    };
    using TestActiveObject = TestActiveObjectT<1>;

    const auto LongTimeout = TimeSpan::FromSeconds( 5 );
    const auto NoTimeout = TimeSpan::FromMilliseconds( 0 );
}

BOOST_AUTO_TEST_SUITE( ActiveObjectTests )

BOOST_AUTO_TEST_CASE( StartupTimeoutKeepsObjectAndEventAlive )
{
    std::promise<void> entered;
    std::promise<void> release;
    auto released = release.get_future( ).share( );
    auto object = std::make_shared<TestActiveObject>( );
    object->before = [&]
    {
        entered.set_value( );
        released.wait( );
    };
    std::weak_ptr<TestActiveObject> weak = object;
    bool timedOut = !object->Start( NoTimeout );
    entered.get_future( ).wait( );
    bool beforeComplete = !object->Started( );
    object.reset( );
    auto retained = weak.lock( );
    bool keptAlive = static_cast<bool>( retained );
    release.set_value( );
    bool stopped = retained && retained->Stop( LongTimeout );
    BOOST_TEST( timedOut );
    BOOST_TEST( beforeComplete );
    BOOST_TEST( keptAlive );
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( FullQueueStopHonorsTimeoutAndRejectsBlockedProducer )
{
    auto object = std::make_shared<TestActiveObject>( );
    std::promise<void> entered;
    std::promise<void> release;
    auto released = release.get_future( ).share( );
    std::vector<int> processed;
    object->process = [&]( int message )
    {
        processed.push_back( message );
        if ( message == 1 )
        {
            entered.set_value( );
            released.wait( );
        }
    };
    bool started = object->Start( LongTimeout );
    bool first = object->PostMessage( 1 );
    entered.get_future( ).wait( );
    bool second = object->PostMessage( 2 );
    std::promise<void> producerEntered;
    auto producer = std::async( std::launch::async,
                                [&]
                                {
                                    producerEntered.set_value( );
                                    return object->PostMessage( 3 );
                                } );
    producerEntered.get_future( ).wait( );
    bool firstTimedOut = !object->Stop( NoTimeout );
    bool stillRunning = !object->Stopped( );
    bool rejected = !producer.get( );
    bool secondTimedOut = !object->Stop( NoTimeout );
    release.set_value( );
    bool stopped = object->Stop( LongTimeout );
    bool drained = processed == std::vector<int>{ 1, 2 };
    bool counts = object->MessagesPosted( ) == 2 && object->MessagesProcessed( ) == 2;
    BOOST_TEST( started );
    BOOST_TEST( first );
    BOOST_TEST( second );
    BOOST_TEST( firstTimedOut );
    BOOST_TEST( stillRunning );
    BOOST_TEST( rejected );
    BOOST_TEST( secondTimedOut );
    BOOST_TEST( stopped );
    BOOST_TEST( drained );
    BOOST_TEST( counts );
}

BOOST_AUTO_TEST_CASE( WorkerCanRequestStopWithoutWaitingForItself )
{
    auto object = std::make_shared<TestActiveObject>( );
    std::promise<void> entered;
    std::promise<void> release;
    std::promise<bool> result;
    auto released = release.get_future( ).share( );
    int processed = 0;
    object->process = [&]( int message )
    {
        ++processed;
        if ( message == 1 )
        {
            entered.set_value( );
            released.wait( );
            result.set_value( object->Stop( LongTimeout ) );
        }
    };
    bool started = object->Start( LongTimeout );
    bool posted = object->PostMessage( 1 );
    entered.get_future( ).wait( );
    bool queued = object->PostMessage( 2 );
    release.set_value( );
    bool workerDidNotWait = !result.get_future( ).get( );
    bool stopped = object->Stop( LongTimeout );
    bool drained = processed == 2;
    BOOST_TEST( started );
    BOOST_TEST( posted );
    BOOST_TEST( queued );
    BOOST_TEST( workerDidNotWait );
    BOOST_TEST( stopped );
    BOOST_TEST( drained );
}

BOOST_AUTO_TEST_CASE( StopMessageDrainsMessagesAcceptedBehindIt )
{
    auto object = std::make_shared<TestActiveObjectT<2>>( );
    std::promise<void> entered;
    std::promise<void> release;
    std::promise<void> drainedSignal;
    auto drainedFuture = drainedSignal.get_future( );
    auto released = release.get_future( ).share( );
    std::vector<int> processed;
    object->process = [&]( int message )
    {
        processed.push_back( message );
        if ( message == 1 )
        {
            entered.set_value( );
            released.wait( );
        }
        else if ( message == 2 )
        {
            drainedSignal.set_value( );
        }
    };
    bool started = object->Start( LongTimeout );
    bool first = object->PostMessage( 1 );
    entered.get_future( ).wait( );
    bool sentinel = object->PostMessage( -1 );
    bool third = object->PostMessage( 2 );
    release.set_value( );
    bool drainedBeforeStop = drainedFuture.wait_for( std::chrono::seconds( 5 ) ) == std::future_status::ready;
    bool stopped = object->Stop( LongTimeout );
    bool drained = processed == std::vector<int>{ 1, 2 };
    BOOST_TEST( started );
    BOOST_TEST( first );
    BOOST_TEST( sentinel );
    BOOST_TEST( third );
    BOOST_TEST( drainedBeforeStop );
    BOOST_TEST( stopped );
    BOOST_TEST( drained );
}

BOOST_AUTO_TEST_CASE( StartIsOneShotAndStopBeforeStartPreservesQueuedWork )
{
    auto object = std::make_shared<TestActiveObject>( );
    int processed = 0;
    object->process = [&]( int message ) { processed += message; };
    bool initiallyRunningOrUnstarted = !object->Stopped( );
    bool posted = object->PostMessage( 1 );
    BOOST_CHECK_THROW( object->Stop( LongTimeout ), std::logic_error );
    bool started = object->Start( LongTimeout );
    BOOST_CHECK_THROW( object->Start( LongTimeout ), std::logic_error );
    bool stopped = object->Stop( LongTimeout );
    BOOST_CHECK_THROW( object->Start( LongTimeout ), std::logic_error );
    bool drained = processed == 1;
    BOOST_TEST( initiallyRunningOrUnstarted );
    BOOST_TEST( posted );
    BOOST_TEST( started );
    BOOST_TEST( stopped );
    BOOST_TEST( drained );
}

BOOST_AUTO_TEST_CASE( ConcurrentStopCallsDoNotReportCompletionBeforeWorkerExits )
{
    auto object = std::make_shared<TestActiveObject>( );
    std::promise<void> entered;
    std::promise<void> release;
    auto released = release.get_future( ).share( );
    object->process = [&]( int )
    {
        entered.set_value( );
        released.wait( );
    };
    bool started = object->Start( LongTimeout );
    bool posted = object->PostMessage( 1 );
    entered.get_future( ).wait( );
    auto first = std::async( std::launch::async, [&] { return object->Stop( NoTimeout ); } );
    auto second = std::async( std::launch::async, [&] { return object->Stop( NoTimeout ); } );
    bool firstTimedOut = !first.get( );
    bool secondTimedOut = !second.get( );
    release.set_value( );
    bool stopped = object->Stop( LongTimeout );
    BOOST_TEST( started );
    BOOST_TEST( posted );
    BOOST_TEST( firstTimedOut );
    BOOST_TEST( secondTimedOut );
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( InitializationAndWorkerFailuresAreObservable )
{
    auto startup = std::make_shared<TestActiveObject>( );
    startup->before = [] { throw std::runtime_error( "startup" ); };
    BOOST_CHECK_THROW( startup->Start( LongTimeout ), std::runtime_error );
    BOOST_CHECK_THROW( startup->Stop( LongTimeout ), std::runtime_error );
    bool startupFailure = static_cast<bool>( startup->Failure( ) );
    bool startupClosed = !startup->PostMessage( 1 );
    BOOST_TEST( startupFailure );
    BOOST_TEST( startupClosed );

    auto worker = std::make_shared<TestActiveObject>( );
    std::promise<void> entered;
    worker->process = [&]( int )
    {
        entered.set_value( );
        throw std::runtime_error( "worker" );
    };
    bool started = worker->Start( LongTimeout );
    bool posted = worker->PostMessage( 1 );
    entered.get_future( ).wait( );
    BOOST_CHECK_THROW( worker->Stop( LongTimeout ), std::runtime_error );
    bool workerFailure = static_cast<bool>( worker->Failure( ) );
    BOOST_TEST( started );
    BOOST_TEST( posted );
    BOOST_TEST( workerFailure );
}

BOOST_AUTO_TEST_CASE( NonStandardAndExceptionHandlerFailuresAreObservable )
{
    auto worker = std::make_shared<TestActiveObject>( );
    std::promise<void> entered;
    worker->process = [&]( int )
    {
        entered.set_value( );
        throw 42;
    };
    bool started = worker->Start( LongTimeout );
    bool posted = worker->PostMessage( 1 );
    entered.get_future( ).wait( );
    BOOST_CHECK_THROW( worker->Stop( LongTimeout ), int );
    BOOST_TEST( started );
    BOOST_TEST( posted );

    auto handler = std::make_shared<TestActiveObject>( );
    std::promise<void> handlerEntered;
    handler->process = [&]( int )
    {
        handlerEntered.set_value( );
        throw std::runtime_error( "message" );
    };
    handler->OnException.connect( []( auto*, const auto& ) { throw std::logic_error( "handler" ); } );
    bool handlerStarted = handler->Start( LongTimeout );
    bool handlerPosted = handler->PostMessage( 1 );
    handlerEntered.get_future( ).wait( );
    BOOST_CHECK_THROW( handler->Stop( LongTimeout ), std::logic_error );
    BOOST_TEST( handlerStarted );
    BOOST_TEST( handlerPosted );
}

BOOST_AUTO_TEST_CASE( RegisteredExceptionHandlerAllowsProcessingToContinue )
{
    auto worker = std::make_shared<TestActiveObject>( );
    std::atomic<int> handled = 0;
    std::atomic<int> processed = 0;
    worker->process = [&]( int message )
    {
        if ( message == 1 )
            throw std::runtime_error( "message" );
        ++processed;
    };
    worker->OnException.connect( [&]( auto*, const auto& ) { ++handled; } );
    bool started = worker->Start( LongTimeout );
    bool first = worker->PostMessage( 1 );
    bool second = worker->PostMessage( 2 );
    bool stopped = worker->Stop( LongTimeout );
    bool result = handled == 1 && processed == 1 && !worker->Failure( );
    BOOST_TEST( started );
    BOOST_TEST( first );
    BOOST_TEST( second );
    BOOST_TEST( stopped );
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( ProcessMessageSignalSupportsOrderedHandlersAndDisconnect )
{
    auto worker = std::make_shared<TestActiveObject>( );
    std::vector<int> observed;
    auto first = worker->OnProcessMessage.connect( [&]( auto*, const auto& args ) { observed.push_back( args.Message( ) ); } );
    auto second = worker->OnProcessMessage.connect( [&]( auto*, const auto& args ) { observed.push_back( args.Message( ) * 10 ); } );
    worker->OnProcessMessage.connect( [&]( auto*, const auto& args ) { observed.push_back( args.Message( ) * 100 ); } );
    first.disconnect( );
    bool started = worker->Start( LongTimeout );
    bool posted = worker->PostMessage( 7 );
    bool stopped = worker->Stop( LongTimeout );
    bool delivered = observed == std::vector<int>{ 70, 700 };
    bool connections = !first.connected( ) && second.connected( );
    BOOST_TEST( started );
    BOOST_TEST( posted );
    BOOST_TEST( stopped );
    BOOST_TEST( delivered );
    BOOST_TEST( connections );
}

BOOST_AUTO_TEST_SUITE_END( )
