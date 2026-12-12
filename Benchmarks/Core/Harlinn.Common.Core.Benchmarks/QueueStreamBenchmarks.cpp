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
#include <HCCBlocks.h>
#include <HCCConcurrentQueue.h>
#include <HCCSync.h>
#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <type_traits>
#include <vector>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;

namespace
{
    struct Message
    {
        size_t value = 0;
    };

    enum class QueueVariant
    {
        Pointer,
        NonBlocking,
        Blocking,
        BulkToBulk,
        BulkToSingle
    };

    template <QueueVariant variant>
    void QueueBenchmark( benchmark::State& state )
    {
        constexpr size_t ProducerCount = 10;
        constexpr size_t ConsumerCount = variant == QueueVariant::BulkToBulk ? 2 : ( variant == QueueVariant::BulkToSingle ? 1 : 10 );
        constexpr size_t EnqueueCount = variant == QueueVariant::BulkToBulk ? 3 : 7;
        constexpr bool Blocking = variant == QueueVariant::Blocking || variant == QueueVariant::BulkToBulk || variant == QueueVariant::BulkToSingle;
        using Item = std::conditional_t<variant == QueueVariant::Pointer, std::unique_ptr<Message>, Message>;
        using Queue = std::conditional_t<Blocking, BlockingConcurrentQueue<Item>, ConcurrentQueue<Item>>;
        const auto messagesPerProducer = static_cast<size_t>( state.range( 0 ) );
        const size_t expectedCount = ProducerCount * messagesPerProducer;
        const size_t expectedSum = ( ProducerCount * ( ProducerCount + 1 ) / 2 ) * messagesPerProducer;

        for ( auto _ : state )
        {
            Queue queue;
            std::atomic<bool> producersDone{ false };
            std::atomic<bool> enqueueFailed{ false };
            std::array<size_t, ConsumerCount> counts{ };
            std::array<size_t, ConsumerCount> sums{ };
            std::vector<std::thread> consumers;
            std::vector<std::thread> producers;
            consumers.reserve( ConsumerCount );
            producers.reserve( ProducerCount );

            for ( size_t consumer = 0; consumer < ConsumerCount; ++consumer )
            {
                consumers.emplace_back(
                    [&, consumer]
                    {
                        size_t count = 0;
                        size_t sum = 0;
                        if constexpr ( variant == QueueVariant::BulkToBulk )
                        {
                            std::array<Message, 71> messages{ };
                            size_t received = 0;
                            while ( ( received = queue.wait_dequeue_bulk( messages.data( ), messages.size( ) ) ) != 0 )
                            {
                                count += received;
                                for ( size_t i = 0; i < received; ++i )
                                {
                                    sum += messages[i].value;
                                }
                            }
                        }
                        else
                        {
                            Item message{ };
                            for ( ;; )
                            {
                                bool received;
                                if constexpr ( Blocking )
                                {
                                    received = queue.wait_dequeue( message );
                                    if ( !received )
                                    {
                                        break;
                                    }
                                }
                                else
                                {
                                    received = queue.try_dequeue( message );
                                    if ( !received )
                                    {
                                        if ( producersDone.load( std::memory_order_acquire ) )
                                        {
                                            received = queue.try_dequeue( message );
                                            if ( !received )
                                            {
                                                break;
                                            }
                                        }
                                        else
                                        {
                                            std::this_thread::yield( );
                                            continue;
                                        }
                                    }
                                }
                                ++count;
                                if constexpr ( variant == QueueVariant::Pointer )
                                {
                                    sum += message->value;
                                }
                                else
                                {
                                    sum += message.value;
                                }
                            }
                        }
                        counts[consumer] = count;
                        sums[consumer] = sum;
                    } );
            }

            for ( size_t producer = 0; producer < ProducerCount; ++producer )
            {
                producers.emplace_back(
                    [&, producer]
                    {
                        if constexpr ( variant == QueueVariant::BulkToBulk || variant == QueueVariant::BulkToSingle )
                        {
                            std::array<Message, EnqueueCount> messages{ };
                            for ( auto& message : messages )
                            {
                                message.value = producer + 1;
                            }
                            for ( size_t sent = 0; sent < messagesPerProducer; )
                            {
                                const auto count = (std::min)( messages.size( ), messagesPerProducer - sent );
                                if ( !queue.enqueue_bulk( messages.data( ), count ) )
                                {
                                    enqueueFailed.store( true, std::memory_order_relaxed );
                                    break;
                                }
                                sent += count;
                            }
                        }
                        else
                        {
                            for ( size_t sent = 0; sent < messagesPerProducer; ++sent )
                            {
                                bool enqueued;
                                if constexpr ( variant == QueueVariant::Pointer )
                                {
                                    enqueued = queue.enqueue( std::make_unique<Message>( Message{ producer + 1 } ) );
                                }
                                else
                                {
                                    enqueued = queue.enqueue( Message{ producer + 1 } );
                                }
                                if ( !enqueued )
                                {
                                    enqueueFailed.store( true, std::memory_order_relaxed );
                                    break;
                                }
                            }
                        }
                    } );
            }
            for ( auto& producer : producers )
            {
                producer.join( );
            }
            if constexpr ( Blocking )
            {
                queue.Close( );
            }
            else
            {
                producersDone.store( true, std::memory_order_release );
            }
            for ( auto& consumer : consumers )
            {
                consumer.join( );
            }
            size_t count = 0;
            size_t sum = 0;
            for ( size_t i = 0; i < ConsumerCount; ++i )
            {
                count += counts[i];
                sum += sums[i];
            }
            benchmark::DoNotOptimize( sum );
            if ( enqueueFailed.load( std::memory_order_relaxed ) || count != expectedCount || sum != expectedSum )
            {
                state.SkipWithError( "Queue enqueue failed or consumed count/checksum did not match" );
                break;
            }
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( expectedCount ) );
    }

    BENCHMARK_TEMPLATE( QueueBenchmark, QueueVariant::Pointer )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );
    BENCHMARK_TEMPLATE( QueueBenchmark, QueueVariant::NonBlocking )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );
    BENCHMARK_TEMPLATE( QueueBenchmark, QueueVariant::Blocking )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );
    BENCHMARK_TEMPLATE( QueueBenchmark, QueueVariant::BulkToBulk )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );
    BENCHMARK_TEMPLATE( QueueBenchmark, QueueVariant::BulkToSingle )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );

    template <bool overwrite>
    void StreamBenchmark( benchmark::State& state )
    {
        const auto size = static_cast<size_t>( state.range( 0 ) );
        const std::vector<Byte> data( size, overwrite ? Byte{ 2 } : Byte{ 1 } );
        const std::vector<Byte> initialData( overwrite ? size : 0, Byte{ 1 } );
        constexpr std::array<size_t, 5> WriteSizes{ 1, 2, 3, 4, 5 };
        size_t bytesPerIteration = 0;
        for ( auto _ : state )
        {
            state.PauseTiming( );
            IO::Blocks::Stream stream;
            if constexpr ( overwrite )
            {
                if ( stream.Write( initialData.data( ), size ) != static_cast<Int64>( size ) )
                {
                    state.ResumeTiming( );
                    state.SkipWithError( "Stream initialization failed" );
                    break;
                }
            }
            state.ResumeTiming( );

            size_t written = 0;
            bool failed = false;
            for ( size_t offset = 0; offset < size; )
            {
                const auto chunk = WriteSizes[offset % WriteSizes.size( )];
                const auto count = (std::min)( chunk, size - offset );
                if constexpr ( overwrite )
                {
                    if ( chunk < 4 )
                    {
                        stream.SetPosition( static_cast<Int64>( offset ) );
                        failed |= stream.Write( data.data( ) + offset, count ) != static_cast<Int64>( count );
                        written += count;
                    }
                }
                else
                {
                    failed |= stream.Write( data.data( ) + offset, count ) != static_cast<Int64>( count );
                    written += count;
                }
                offset += count;
            }
            benchmark::DoNotOptimize( stream.Size( ) );
            benchmark::ClobberMemory( );
            if ( failed || stream.Size( ) != size )
            {
                state.SkipWithError( "Stream write failed or changed the expected size" );
                break;
            }
            bytesPerIteration = written;
        }
        state.SetBytesProcessed( state.iterations( ) * static_cast<int64_t>( bytesPerIteration ) );
    }

    BENCHMARK_TEMPLATE( StreamBenchmark, false )->Arg( 65536 )->Arg( 24 * 1024 * 1024 );
    BENCHMARK_TEMPLATE( StreamBenchmark, true )->Arg( 65536 )->Arg( 24 * 1024 * 1024 );

    void SimpleQueueBenchmark( benchmark::State& state )
    {
        constexpr size_t ProducerCount = 10;
        constexpr size_t ConsumerCount = 10;
        constexpr size_t QueueCapacity = 255;
        if ( state.range( 0 ) <= 0 || state.range( 0 ) > 100000000 )
        {
            state.SkipWithError( "Messages per producer must be between 1 and 100000000" );
            return;
        }
        const size_t messagesPerProducer = static_cast<size_t>( state.range( 0 ) );
        const size_t expectedCount = ProducerCount * messagesPerProducer;
        const size_t expectedSum = ( ProducerCount * ( ProducerCount + 1 ) / 2 ) * messagesPerProducer;
        for ( auto _ : state )
        {
            SimpleConcurrentQueue<Message, QueueCapacity> queue;
            std::array<size_t, ConsumerCount> counts{ };
            std::array<size_t, ConsumerCount> sums{ };
            std::atomic<bool> failed{ false };
            std::vector<std::thread> consumers;
            std::vector<std::thread> producers;
            consumers.reserve( ConsumerCount );
            producers.reserve( ProducerCount );
            for ( size_t i = 0; i < ConsumerCount; ++i )
            {
                consumers.emplace_back(
                    [&, i]
                    {
                        Message message{ };
                        size_t count = 0;
                        size_t sum = 0;
                        while ( queue.Pop( message ) )
                        {
                            ++count;
                            sum += message.value;
                        }
                        counts[i] = count;
                        sums[i] = sum;
                    } );
            }
            for ( size_t i = 0; i < ProducerCount; ++i )
            {
                producers.emplace_back(
                    [&, i]
                    {
                        const Message message{ i + 1 };
                        for ( size_t j = 0; j < messagesPerProducer; ++j )
                        {
                            if ( !queue.Push( message ) )
                            {
                                failed.store( true, std::memory_order_relaxed );
                                break;
                            }
                        }
                    } );
            }
            for ( auto& producer : producers )
            {
                producer.join( );
            }
            queue.Close( );
            for ( auto& consumer : consumers )
            {
                consumer.join( );
            }
            size_t count = 0;
            size_t sum = 0;
            for ( size_t i = 0; i < ConsumerCount; ++i )
            {
                count += counts[i];
                sum += sums[i];
            }
            benchmark::DoNotOptimize( sum );
            if ( failed.load( std::memory_order_relaxed ) || count != expectedCount || sum != expectedSum )
            {
                state.SkipWithError( "Simple queue count or checksum mismatch" );
                break;
            }
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( expectedCount ) );
    }
    BENCHMARK( SimpleQueueBenchmark )->Arg( 10000 )->Arg( 1000000 )->UseRealTime( );

    void PeriodicTimerBenchmark( benchmark::State& state )
    {
        const int64_t periodMs = state.range( 0 );
        const int64_t waitCount = state.range( 1 );
        if ( periodMs <= 0 || periodMs > 60000 || waitCount <= 0 || waitCount > 1000000 )
        {
            state.SkipWithError( "Period must be 1..60000 ms and wait count 1..1000000" );
            return;
        }
        const auto period = TimeSpan::FromMilliseconds( static_cast<double>( periodMs ) );
        const auto timeout = static_cast<UInt32>( periodMs * 10 + 1000 );
        for ( auto _ : state )
        {
            WaitableTimer timer( false, true, period, period );
            int64_t completed = 0;
            while ( completed < waitCount && timer.Wait( timeout ) )
            {
                ++completed;
            }
            benchmark::DoNotOptimize( completed );
            if ( completed != waitCount )
            {
                state.SkipWithError( "Periodic timer wait timed out" );
                break;
            }
        }
        state.SetItemsProcessed( state.iterations( ) * waitCount );
    }
    BENCHMARK( PeriodicTimerBenchmark )->Args( { 3, 5 } )->Args( { 3, 10000 } )->UseRealTime( );

    void SpinlockContentionBenchmark( benchmark::State& state )
    {
        constexpr size_t ThreadCount = 4;
        if ( state.range( 0 ) <= 0 || state.range( 0 ) > 100000000 )
        {
            state.SkipWithError( "Iterations per thread must be between 1 and 100000000" );
            return;
        }
        const auto iterations = static_cast<size_t>( state.range( 0 ) );
        for ( auto _ : state )
        {
            Spinlock spinlock;
            size_t counter = 0;
            std::array<size_t, ThreadCount> threadCounts{ };
            std::atomic<bool> start{ false };
            std::vector<std::thread> threads;
            threads.reserve( ThreadCount );
            for ( size_t i = 0; i < ThreadCount; ++i )
            {
                threads.emplace_back(
                    [&, i]
                    {
                        while ( !start.load( std::memory_order_acquire ) )
                        {
                            std::this_thread::yield( );
                        }
                        for ( size_t j = 0; j < iterations; ++j )
                        {
                            std::unique_lock lock( spinlock );
                            ++counter;
                            ++threadCounts[i];
                        }
                    } );
            }
            start.store( true, std::memory_order_release );
            for ( auto& thread : threads )
            {
                thread.join( );
            }
            bool correct = counter == ThreadCount * iterations;
            for ( auto count : threadCounts )
            {
                correct = correct && count == iterations;
            }
            benchmark::DoNotOptimize( counter );
            if ( !correct )
            {
                state.SkipWithError( "Spinlock counter mismatch" );
                break;
            }
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( ThreadCount * iterations ) );
    }
    BENCHMARK( SpinlockContentionBenchmark )->Arg( 10000 )->Arg( 400000 )->UseRealTime( );
} // namespace
