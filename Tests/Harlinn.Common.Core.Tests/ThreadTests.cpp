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

    struct ThrowingThreadCallable
    {
        ThrowingThreadCallable( ) = default;
        ThrowingThreadCallable( const ThrowingThreadCallable& ) { throw std::runtime_error( "callable copy failed" ); }
        void operator()( ) const { }
    };

    struct BlockingThreadCallable
    {
        EventWaitHandle& copying;
        EventWaitHandle& proceed;
        BlockingThreadCallable( EventWaitHandle& copyingEvent, EventWaitHandle& proceedEvent ) : copying( copyingEvent ), proceed( proceedEvent ) { }
        BlockingThreadCallable( const BlockingThreadCallable& other ) : copying( other.copying ), proceed( other.proceed )
        {
            copying.Signal( );
            proceed.Wait( );
        }
        void operator()( ) const { }
    };
}

BOOST_FIXTURE_TEST_SUITE( ThreadTests, LocalFixture )


// --run_test=ThreadTests/RunThreadTest1
BOOST_AUTO_TEST_CASE( RunThreadTest1 )
{
    EventWaitHandle event1( true );
    EventWaitHandle event2( true );
    Thread thread( [&event1, &event2]( )
    {
        event1.Signal( );
        event2.Wait( );
    } );
    BOOST_CHECK( thread.GetHandle( ) != nullptr );
    BOOST_CHECK( event1.Wait( ) );
    event2.Signal( );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=ThreadTests/RunThreadTest2
BOOST_AUTO_TEST_CASE( RunThreadTest2 )
{
    size_t counter = 0;
    Mutex mutex( true );
    ThreadGroup threadGroup;
    for ( int i = 0; i < 100; ++i )
    {
        threadGroup.Add( [i, &mutex, &counter]( )
        {
            auto id = i + 1;
            for ( int i = 0; i < 10; ++i )
            {
                std::unique_lock lock( mutex );
                ++counter;
            }
        } );
    }
    mutex.unlock( );
    threadGroup.join();
    BOOST_CHECK( counter == 1000 );
}

// --run_test=ThreadTests/RunThreadTest3
BOOST_AUTO_TEST_CASE( RunThreadTest3 )
{
    size_t counter = 0;
    Spinlock spinlock;
    spinlock.lock( );
    ThreadGroup threadGroup;
    for ( int i = 0; i < 10; ++i )
    {
        threadGroup.Add( [i, &spinlock, &counter]( )
        {
            auto id = i + 1;
            for ( int i = 0; i < 100; ++i )
            {
                std::unique_lock lock( spinlock );
                ++counter;
            }
        } );
    }
    spinlock.unlock( );
    threadGroup.join( );
    BOOST_CHECK( counter == 1000 );
}


// --run_test=ThreadTests/RunThreadTest4a
BOOST_AUTO_TEST_CASE( RunThreadTest4a )
{
    EventWaitHandle event( true );
    WaitableTimer timer(true, false ,TimeSpan::FromMilliseconds( 10 ) );
    Thread thread( [&timer, &event]( )
    {
        timer.Wait( );
        event.Signal( );
    } );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=ThreadTests/RunThreadTest4b
BOOST_AUTO_TEST_CASE( RunThreadTest4b )
{
    constexpr size_t Iterations = 5;
    EventWaitHandle event( true );
    WaitableTimer timer( false, true, TimeSpan::FromMilliseconds( 3 ), TimeSpan::FromMilliseconds( 3 ) );
    size_t completed = 0;
    Thread thread( [&timer, &event, &completed]( )
    {
        for ( size_t i = 0; i < Iterations; ++i )
        {
            if ( !timer.Wait( 1000 ) )
            {
                break;
            }
            ++completed;
        }
        event.Signal( );
    } );
    BOOST_CHECK( event.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
    const bool allCompleted = completed == Iterations;
    BOOST_TEST( allCompleted );

}



namespace ResourceManager
{
    struct Resource
    {
        long long counter_ = 0;
    };

    class Resources
    {
        constexpr static size_t ResourceCount = 5;
        Semaphore semaphore_;
        Mutex mutex_;
        std::array<Resource, ResourceCount> resources_;
        std::list< Resource* > freeList_;
    public:
        Resources( )
            : semaphore_( ResourceCount, ResourceCount ), mutex_( false )
        {
            for ( auto& r : resources_ )
            {
                freeList_.push_back( &r );
            }
        }
        Resource* GetResource( )
        {
            if ( semaphore_.Wait( ) )
            {
                std::unique_lock lock( mutex_ );
                auto* result = freeList_.back( );
                freeList_.pop_back( );
                return result;
            }
            return nullptr;
        }
        void Release( Resource* r )
        {
            std::unique_lock lock( mutex_ );
            freeList_.push_back( r );
            semaphore_.Release( );
        }
        size_t Sum( ) const
        {
            size_t result = 0;
            for ( auto& r : resources_ )
            {
                result += r.counter_;
            }
            return result;
        }
    };
}

// --run_test=ThreadTests/RunThreadTest5
BOOST_AUTO_TEST_CASE( RunThreadTest5 )
{
    using namespace ResourceManager;
    Resources resources;

    ThreadGroup threadGroup;
    for ( int i = 0; i < 100; ++i )
    {
        threadGroup.Add( [i, &resources]( )
        {
            auto id = i + 1;
            for ( int i = 0; i < 10; ++i )
            {
                auto* r = resources.GetResource( );
                r->counter_++;
                resources.Release( r );
            }
        } );
    }
    threadGroup.join( );
    auto sum = resources.Sum( );
    BOOST_CHECK( sum == 1000 );
}



class SimpleQueue
{
    ConditionVariable queueEmpty_;
    ConditionVariable queueFull_;
    CriticalSection criticalSection_;
    size_t lastItemProduced_ = 0;
    size_t queueSize_ = 0;
    size_t startOffset_ = 0;
    bool closed_ = false;
public:
    static constexpr size_t MaxQueueSize = 50;
    using Container = std::array<size_t, MaxQueueSize>;
private:
    Container conatainer_;
public:
    SimpleQueue( )
        : conatainer_{}
    {
    }

    void Close( )
    {
        {
            std::unique_lock lock( criticalSection_ );
            closed_ = true;
        }
        queueEmpty_.WakeAll( );
        queueFull_.WakeAll( );
    }

    bool Push( size_t item )
    {
        {
            std::unique_lock lock( criticalSection_ );
            while ( queueSize_ == MaxQueueSize && closed_ == false )
            {
                queueFull_.Sleep( criticalSection_ );
            }
            if ( closed_ )
            {
                return false;
            }
            auto containerOffset = ( startOffset_ + queueSize_ ) % MaxQueueSize;
            conatainer_[containerOffset] = item;
            queueSize_++;
        }
        queueEmpty_.Wake( );
        return true;
    }
private:
    size_t PopValue( )
    {
        auto result = conatainer_[startOffset_];

        queueSize_--;
        startOffset_++;

        if ( startOffset_ == MaxQueueSize )
        {
            startOffset_ = 0;
        }
        return result;
    }
public:
    bool Pop( size_t& item )
    {
        bool result = false;
        {
            std::unique_lock lock( criticalSection_ );
            if ( closed_ == false )
            {
                while ( queueSize_ == 0 && closed_ == false )
                {
                    queueEmpty_.Sleep( criticalSection_ );
                }
            }
            if( queueSize_ )
            {
                item = PopValue( );
                result = true;
            }
        }
        if ( result && closed_ == false )
        {
            queueFull_.Wake( );
        }
        return result;
    }
};


// --run_test=ThreadTests/RunThreadTest6
BOOST_AUTO_TEST_CASE( RunThreadTest6 )
{
    SimpleQueue queue;
    constexpr size_t ProducerCount = 4;
    constexpr size_t MessagesPerProducer = 1000;
    std::atomic<size_t> generated{ 0 };
    std::atomic<size_t> consumed{ 0 };
    ThreadGroup producerThreadGroup;
    ThreadGroup consumerThreadGroup;

    for ( size_t i = 0; i < ProducerCount; ++i )
    {
        producerThreadGroup.Add( [&queue, &generated]( )
        {
            for ( size_t j = 0; j < MessagesPerProducer; ++j )
            {
                if ( !queue.Push( 1 ) )
                {
                    break;
                }
                ++generated;
            }
        } );
    }
    for ( int i = 0; i < 4; ++i )
    {
        consumerThreadGroup.Add( [i, &queue, &consumed]( )
        {
            size_t value = 0;
            while ( queue.Pop( value ) )
            {
                ++consumed;
            }
        } );
    }

    producerThreadGroup.join( );
    queue.Close( );
    consumerThreadGroup.join( );
    size_t sent = generated;
    size_t received = consumed;
    BOOST_CHECK( sent == received );
    const bool allGenerated = sent == ProducerCount * MessagesPerProducer;
    BOOST_TEST( allGenerated );
}


// --run_test=ThreadTests/RunThreadTest7
BOOST_AUTO_TEST_CASE( RunThreadTest7 )
{
    size_t counter = 0;
    CriticalSection criticalSection;
    criticalSection.Enter( );
    ThreadGroup threadGroup;
    for ( int i = 0; i < 100; ++i )
    {
        threadGroup.Add( [i, &criticalSection, &counter]( )
        {
            auto id = i + 1;
            for ( int i = 0; i < 10; ++i )
            {
                std::unique_lock lock( criticalSection );
                ++counter;
            }
        } );
    }
    criticalSection.Leave( );
    threadGroup.join( );
    BOOST_CHECK( counter == 1000 );
}



// --run_test=ThreadTests/RunThreadTest8
BOOST_AUTO_TEST_CASE( RunThreadTest8 )
{
    constexpr size_t ThreadCount = 4;
    constexpr size_t ThreadIterationCount = 10'000;
    struct Data
    {
        Spinlock spinlock;
        size_t counter = 0;
    };
    Data data;
    std::array<size_t, ThreadCount> threadCounters = {};
    
    ThreadGroup threadGroup;
    for ( size_t i = 0; i < ThreadCount; ++i )
    {
        threadGroup.Add( [i, &data,&threadCounters]( )
        {
            for ( size_t j = 0; j < ThreadIterationCount; ++j )
            {
                std::unique_lock lock( data.spinlock );
                data.counter++;
                threadCounters[i]++;
            }
        } );
    }
    threadGroup.join( );

    BOOST_CHECK( data.counter == (ThreadIterationCount * ThreadCount) );
    for ( size_t i = 0; i < ThreadCount; ++i )
    {
        BOOST_CHECK( threadCounters[i] == ThreadIterationCount );
    }
}






// --run_test=ThreadTests/RunThreadTest9
BOOST_AUTO_TEST_CASE( RunThreadTest9 )
{
    Thread thread( []( ) { return 5; } );
    thread.join( );
    auto exitCode = thread.ExitCode( );
    BOOST_CHECK( exitCode == 5 );
}

BOOST_AUTO_TEST_CASE( ThreadErrorsAndProperties )
{
    Thread invalid;
    BOOST_CHECK_THROW( invalid.QueryCycleTime( ), std::system_error );
    BOOST_CHECK_THROW( (void)invalid.Priority( ), std::system_error );
    BOOST_CHECK_THROW( (void)invalid.Description( ), std::exception );
    BOOST_CHECK_THROW( invalid.SetDescription( L"invalid" ), std::exception );
    BOOST_CHECK_THROW( CurrentThread::Sleep( TimeSpan( -1 ) ), std::out_of_range );
    BOOST_CHECK_THROW( CurrentThread::sleep( TimeSpan( static_cast<long long>( INFINITE ) * TimeSpan::TicksPerMillisecond ) ), std::out_of_range );
    CurrentThread::Sleep( TimeSpan( 0 ) );

    auto currentCycle = CurrentThread::QueryCycleTime( );
    const bool priorityValid = CurrentThread::Priority( ) != static_cast<ThreadPriority>( THREAD_PRIORITY_ERROR_RETURN );
    BOOST_TEST( priorityValid );
    (void)currentCycle;

    EventWaitHandle gate( true );
    Thread worker( [&gate]( ) { gate.Wait( ); return 42; } );
    worker.SetDescription( L"Harlinn thread regression" );
    const bool descriptionMatches = worker.Description( ) == L"Harlinn thread regression";
    BOOST_TEST( descriptionMatches );
    const bool workerPriorityValid = worker.Priority( ) != static_cast<ThreadPriority>( THREAD_PRIORITY_ERROR_RETURN );
    BOOST_TEST( workerPriorityValid );
    auto cycle = worker.QueryCycleTime( );
    (void)cycle;
    gate.Signal( );
    worker.join( );
    worker.join( );
    const bool exitCodeCorrect = worker.ExitCode( ) == 42 && worker.joinable( );
    BOOST_TEST( exitCodeCorrect );
    Thread aborted( [] { throw ThreadExitException( 123 ); } );
    aborted.join( );
    const bool abortCodeCorrect = aborted.ExitCode( ) == 123;
    BOOST_TEST( abortCodeCorrect );
}

BOOST_AUTO_TEST_CASE( ThreadSelfJoinFails )
{
    EventWaitHandle start( true );
    std::atomic<bool> rejected = false;
    Thread worker;
    worker = Thread( [&worker, &start, &rejected]( )
    {
        start.Wait( );
        try
        {
            worker.join( );
        }
        catch ( const std::system_error& error )
        {
            rejected = error.code( ) == std::make_error_code( std::errc::resource_deadlock_would_occur );
        }
    } );
    start.Signal( );
    const bool exited = worker.Wait( 10000 );
    BOOST_REQUIRE( exited );
    const bool selfJoinRejected = rejected.load( );
    BOOST_TEST( selfJoinRejected );
}

BOOST_AUTO_TEST_CASE( ThreadGroupWaitAndMoveOnlyArguments )
{
    ThreadGroup group;
    const bool emptyWait = group.Wait( 0 );
    BOOST_TEST( emptyWait );
    ThrowingThreadCallable callable;
    BOOST_CHECK_THROW( group.Add( callable ), std::runtime_error );
    const bool emptyAfterFailure = group.Wait( 0 );
    BOOST_TEST( emptyAfterFailure );
    EventWaitHandle gate( true );
    std::atomic<int> completed = 0;
    for ( int i = 0; i < MAXIMUM_WAIT_OBJECTS + 6; ++i )
    {
        group.Add( [&gate, &completed]( std::unique_ptr<int> value )
        {
            gate.Wait( );
            completed.fetch_add( *value );
        }, std::make_unique<int>( 1 ) );
    }
    const bool timedOut = !group.Wait( 0 );
    BOOST_TEST( timedOut );
    gate.Signal( );
    const bool allExited = group.Wait( 10000 );
    BOOST_TEST( allExited );
    group.join( );
    const bool complete = completed.load( ) == MAXIMUM_WAIT_OBJECTS + 6;
    BOOST_TEST( complete );
}

BOOST_AUTO_TEST_CASE( ThreadGroupSnapshotDuringAdd )
{
    ThreadGroup group;
    EventWaitHandle copying( true );
    EventWaitHandle proceed( true );
    BlockingThreadCallable callable( copying, proceed );
    Thread producer( [&group, &callable]( ) { group.Add( callable ); } );
    const bool copyStarted = copying.Wait( 10000 );
    BOOST_REQUIRE( copyStarted );
    const bool emptySnapshot = group.Wait( 0 );
    BOOST_TEST( emptySnapshot );
    proceed.Signal( );
    producer.join( );
    const bool completed = group.Wait( 10000 );
    BOOST_TEST( completed );
}

BOOST_AUTO_TEST_CASE( ThreadGroupConcurrentAddAndWait )
{
    ThreadGroup group;
    EventWaitHandle gate( true );
    std::atomic<int> completed = 0;
    std::atomic<bool> done = false;
    Thread producer( [&group, &gate, &completed, &done]( )
    {
        for ( int i = 0; i < 50; ++i )
        {
            group.Add( [&gate, &completed]( ) { gate.Wait( ); ++completed; } );
        }
        done = true;
    } );
    while ( !done.load( ) )
    {
        group.Wait( 0 );
        CurrentThread::Yield( );
    }
    producer.join( );
    const bool pending = !group.Wait( 0 );
    BOOST_TEST( pending );
    gate.Signal( );
    const bool exited = group.Wait( 10000 );
    BOOST_TEST( exited );
    const bool complete = completed.load( ) == 50;
    BOOST_TEST( complete );
}

BOOST_AUTO_TEST_CASE( ThreadGroupSelfJoinFails )
{
    ThreadGroup group;
    EventWaitHandle start( true );
    std::atomic<bool> rejected = false;
    group.Add( [&group, &start, &rejected]( )
    {
        start.Wait( );
        try
        {
            group.join( );
        }
        catch ( const std::system_error& error )
        {
            rejected = error.code( ) == std::make_error_code( std::errc::resource_deadlock_would_occur );
        }
    } );
    start.Signal( );
    const bool exited = group.Wait( 10000 );
    BOOST_REQUIRE( exited );
    const bool selfJoinRejected = rejected.load( );
    BOOST_TEST( selfJoinRejected );
}

BOOST_AUTO_TEST_SUITE_END( )