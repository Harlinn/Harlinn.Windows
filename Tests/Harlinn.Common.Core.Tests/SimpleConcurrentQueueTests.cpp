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
}

BOOST_FIXTURE_TEST_SUITE( SimpleConcurrentQueueTests, LocalFixture )

// --run_test=SimpleConcurrentQueueTests/MPMCTest1
BOOST_AUTO_TEST_CASE( MPMCTest1 )
{
    constexpr size_t MessagesPerProducerCount = 10000;
    constexpr size_t ProducerCount = 10;
    constexpr size_t TotalExpectedMessageCount = ProducerCount * MessagesPerProducerCount;
    constexpr size_t ConsumerCount = 10;
    constexpr size_t QueueSize = 255;

    struct Message
    {
        size_t Id = 0;
        size_t Value = 0;
    };
    using MessagePtr = std::unique_ptr<Message>;

    static_assert( std::is_copy_assignable_v<SimpleConcurrentQueue<MessagePtr, QueueSize>> == false );
    static_assert( std::is_copy_constructible_v<SimpleConcurrentQueue<MessagePtr, QueueSize>> == false );
    static_assert( std::is_move_assignable_v<SimpleConcurrentQueue<MessagePtr, QueueSize>> == false );
    static_assert( std::is_move_constructible_v<SimpleConcurrentQueue<MessagePtr, QueueSize>> == false );

    SimpleConcurrentQueue<MessagePtr, QueueSize> queue;
    std::atomic<size_t> messagesConsumedCount;
    ThreadGroup threadGroup;
    for ( UInt32 i = 0; i < ConsumerCount; ++i )
    {
        threadGroup.Add( [&queue,&messagesConsumedCount]( )
        {
            MessagePtr messagePtr;
            while ( queue.Pop( messagePtr ) )
            {
                ++messagesConsumedCount;
            }
        } );
    }
    SynchronizationBarrier barrier( ProducerCount );
    for ( UInt32 i = 0; i < ProducerCount; ++i )
    {
        threadGroup.Add( [&queue, &barrier,MessagesPerProducerCount]( )
        {
            for ( size_t i = 0; i < MessagesPerProducerCount; ++i )
            {
                auto message = std::make_unique<Message>( );
                queue.Push( std::move( message ) );
            }
            if ( barrier.Enter( ) )
            {
                queue.Close( );
            }
        } );
    }
    threadGroup.join( );
    
    BOOST_CHECK( messagesConsumedCount.load( ) == TotalExpectedMessageCount );
}


// --run_test=SimpleConcurrentQueueTests/MPMCTest2
BOOST_AUTO_TEST_CASE( MPMCTest2 )
{
    constexpr size_t MessagesPerProducerCount = 10000;
    constexpr size_t ProducerCount = 10;
    constexpr size_t TotalExpectedMessageCount = ProducerCount * MessagesPerProducerCount;
    constexpr size_t ConsumerCount = 10;
    constexpr size_t QueueSize = 255;

    struct Message
    {
        size_t Id = 0;
        size_t Value = 0;
    };

    SimpleConcurrentQueue<Message, QueueSize> queue;
    ThreadGroup threadGroup;
    size_t totalMessagesConsumed[ConsumerCount] = {};

    for ( UInt32 i = 0; i < ConsumerCount; ++i )
    {
        size_t* messagesConsumed = &totalMessagesConsumed[i];
        threadGroup.Add( [&queue, messagesConsumed]( )
        {
            size_t messagesConsumedCount = 0;
            Message message;
            while ( queue.Pop( message ) )
            {
                ++messagesConsumedCount;
            }
            *messagesConsumed = messagesConsumedCount;
        } );
    }
    SynchronizationBarrier barrier( ProducerCount );
    for ( UInt32 i = 0; i < ProducerCount; ++i )
    {
        threadGroup.Add( [&queue, &barrier, MessagesPerProducerCount]( )
        {
            for ( size_t i = 0; i < MessagesPerProducerCount; ++i )
            {
                Message message;
                queue.Push( message );
            }
            if ( barrier.Enter( ) )
            {
                queue.Close( );
            }
        } );
    }
    threadGroup.join( );

    size_t messagesConsumedCount = 0;

    for ( UInt32 i = 0; i < ConsumerCount; ++i )
    {
        messagesConsumedCount += totalMessagesConsumed[i];
    }

    BOOST_CHECK( messagesConsumedCount == TotalExpectedMessageCount );
}



// --run_test=SimpleConcurrentQueueTests/TryPushAndTryPop
BOOST_AUTO_TEST_CASE( TryPushAndTryPop )
{
    SimpleConcurrentQueue<int, 3> queue;
    int value = -1;
    const bool emptyAtStart = queue.Size( ) == 0 && !queue.TryPop( value ) && value == -1;
    BOOST_TEST( emptyAtStart );
    const bool filled = queue.TryPush( 1 ) && queue.TryPush( 2 ) && queue.TryPush( 3 ) && queue.Size( ) == 3;
    BOOST_TEST( filled );
    const bool fullQueueRejects = !queue.TryPush( 4 ) && queue.Size( ) == 3;
    BOOST_TEST( fullQueueRejects );
    // Removing and adding moves the start of the queue around the end of the array
    const bool firstOut = queue.TryPop( value ) && value == 1 && queue.TryPush( 4 );
    BOOST_TEST( firstOut );
    bool inOrder = true;
    for ( int expected = 2; expected <= 4; ++expected )
    {
        inOrder = inOrder && queue.TryPop( value ) && value == expected;
    }
    BOOST_TEST( inOrder );
    const bool emptyAtEnd = queue.Size( ) == 0 && !queue.TryPop( value ) && value == 4;
    BOOST_TEST( emptyAtEnd );
    const int lvalue = 9;
    const bool copied = queue.TryPush( lvalue ) && queue.Pop( value ) && value == 9;
    BOOST_TEST( copied );
}

// --run_test=SimpleConcurrentQueueTests/TimedPushAndPop
BOOST_AUTO_TEST_CASE( TimedPushAndPop )
{
    SimpleConcurrentQueue<int, 1> queue;
    int value = 0;
    auto start = std::chrono::steady_clock::now( );
    const bool popTimedOut = !queue.TryPop( value, 30 );
    const bool popWaited = std::chrono::steady_clock::now( ) - start >= std::chrono::milliseconds( 25 );
    BOOST_TEST( popTimedOut );
    BOOST_TEST( popWaited );

    const bool pushed = queue.Push( 1 );
    BOOST_TEST( pushed );
    start = std::chrono::steady_clock::now( );
    const bool pushTimedOut = !queue.TryPush( 2, 30 );
    const bool pushWaited = std::chrono::steady_clock::now( ) - start >= std::chrono::milliseconds( 25 );
    BOOST_TEST( pushTimedOut );
    BOOST_TEST( pushWaited );

    // A consumer makes room while a producer waits for it
    Thread consumer( [&queue]( )
    {
        CurrentThread::Sleep( 20 );
        int consumed = 0;
        return queue.Pop( consumed ) ? consumed : -1;
    } );
    const bool pushedAfterWait = queue.TryPush( 2, 30000 );
    BOOST_TEST( pushedAfterWait );
    consumer.join( );
    const bool firstItemConsumed = consumer.ExitCode( ) == 1;
    BOOST_TEST( firstItemConsumed );

    // A producer supplies an item while a consumer waits for it
    const bool secondItemRemoved = queue.TryPop( value ) && value == 2;
    BOOST_TEST( secondItemRemoved );
    Thread producer( [&queue]( )
    {
        CurrentThread::Sleep( 20 );
        queue.Push( 7 );
    } );
    const bool poppedAfterWait = queue.TryPop( value, 30000 ) && value == 7;
    BOOST_TEST( poppedAfterWait );
    producer.join( );
}

// --run_test=SimpleConcurrentQueueTests/CloseKeepsQueuedItems
BOOST_AUTO_TEST_CASE( CloseKeepsQueuedItems )
{
    SimpleConcurrentQueue<std::unique_ptr<int>, 2> queue;
    const bool pushed = queue.Push( std::make_unique<int>( 5 ) );
    BOOST_TEST( pushed );
    queue.Close( );
    queue.Close( );
    auto rejected = std::make_unique<int>( 6 );
    const bool closedRejects = queue.IsClosed( ) && !queue.Push( std::move( rejected ) ) && !queue.TryPush( std::make_unique<int>( 7 ), 10 );
    BOOST_TEST( closedRejects );
    // An item that was not accepted must not have been moved from
    const bool rejectedItemIntact = rejected != nullptr && *rejected == 6;
    BOOST_TEST( rejectedItemIntact );

    std::unique_ptr<int> item;
    const bool queuedItemRetrieved = queue.Size( ) == 1 && queue.TryPop( item ) && item != nullptr && *item == 5;
    BOOST_TEST( queuedItemRetrieved );
    const bool emptyAndClosed = !queue.Pop( item ) && !queue.TryPop( item, 10 ) && queue.Size( ) == 0;
    BOOST_TEST( emptyAndClosed );

    // Close releases a consumer that is blocked on an empty queue
    SimpleConcurrentQueue<int, 2> blocking;
    EventWaitHandle waiting( true );
    Thread consumer( [&blocking, &waiting]( )
    {
        waiting.Signal( );
        int consumed = 0;
        return blocking.Pop( consumed ) ? 1 : 0;
    } );
    const bool consumerStarted = waiting.Wait( 10000 );
    BOOST_REQUIRE( consumerStarted );
    CurrentThread::Sleep( 20 );
    blocking.Close( );
    const bool released = consumer.Wait( 10000 );
    BOOST_REQUIRE( released );
    const bool popFailed = consumer.ExitCode( ) == 0;
    BOOST_TEST( popFailed );
}


BOOST_AUTO_TEST_SUITE_END( )