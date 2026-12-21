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

    // The access granted to a handle, read through NtQueryObject using the layout
    // that winternl.h documents as PUBLIC_OBJECT_BASIC_INFORMATION.
    ACCESS_MASK GrantedAccess( HANDLE handle )
    {
        struct BasicInformation
        {
            ULONG Attributes;
            ACCESS_MASK GrantedAccess;
            ULONG HandleCount;
            ULONG PointerCount;
            ULONG Reserved[ 10 ];
        };
        using QueryObject = LONG( __stdcall* )( HANDLE, int, void*, ULONG, ULONG* );
        auto queryObject = reinterpret_cast<QueryObject>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "NtQueryObject" ) );
        BasicInformation information{ };
        if ( !queryObject || queryObject( handle, 0, &information, sizeof( information ), nullptr ) < 0 )
        {
            throw std::runtime_error( "NtQueryObject failed" );
        }
        return information.GrantedAccess;
    }

    // Waits for a thread identified by the value ThreadGroup::Add returned.
    void JoinById( UInt32 threadId )
    {
        Thread::Open( threadId, ThreadAccessRights::Synchronize ).join( );
    }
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

// --run_test=ThreadTests/ThreadAccessMaskMapsGenericRights
BOOST_AUTO_TEST_CASE( ThreadAccessMaskMapsGenericRights )
{
    const auto& mapping = ThreadAccessMask::Mapping.data( );
    const std::pair<ACCESS_MASK, ACCESS_MASK> expectations[] =
    {
        { GENERIC_READ, mapping.GenericRead },
        { GENERIC_WRITE, mapping.GenericWrite },
        { GENERIC_EXECUTE, mapping.GenericExecute },
        { GENERIC_ALL, mapping.GenericAll }
    };
    for ( const auto& [generic, expected] : expectations )
    {
        // The mapping must describe what the system really grants for the generic right
        auto opened = Thread::Open( CurrentThread::Id( ), ThreadAccessMask( generic ) );
        const bool grantedMatches = GrantedAccess( opened.GetHandle( ) ) == expected;
        BOOST_TEST( grantedMatches );
        const bool mappedMatches = ThreadAccessMask( generic, ThreadAccessMask::Mapping ).Value( ) == expected;
        BOOST_TEST( mappedMatches );
    }
    ThreadAccessMask mask;
    const bool alertInitiallyDenied = !mask.CanAlert( );
    BOOST_TEST( alertInitiallyDenied );
    mask.SetAlert( );
    const bool alertGranted = mask.CanAlert( ) && mask.Value( ) == 0x0004;
    BOOST_TEST( alertGranted );
    const bool writeGrantsAlert = ThreadAccessMask( GENERIC_WRITE, ThreadAccessMask::Mapping ).CanAlert( );
    BOOST_TEST( writeGrantsAlert );
}

// --run_test=ThreadTests/ThreadConstructorsAreConstrained
BOOST_AUTO_TEST_CASE( ThreadConstructorsAreConstrained )
{
    static_assert( std::is_constructible_v<Thread, HANDLE, DWORD> );
    static_assert( std::is_constructible_v<Thread, HANDLE&, DWORD&> );
    static_assert( !std::is_constructible_v<Thread, HANDLE> );
    static_assert( !std::is_constructible_v<Thread, int> );
    static_assert( !std::is_constructible_v<Thread, Thread&> );
    static_assert( !std::is_constructible_v<Thread, void( * )( int )> );
    static_assert( std::is_constructible_v<Thread, void( * )( int ), int> );

    EventWaitHandle gate( true );
    Thread worker( [&gate]( ) { gate.Wait( ); return 7; } );
    HANDLE duplicate = nullptr;
    const bool duplicated = DuplicateHandle( GetCurrentProcess( ), worker.GetHandle( ), GetCurrentProcess( ), &duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS ) != FALSE;
    BOOST_REQUIRE( duplicated );
    // A DWORD identifier used to select the variadic constructor and fail to compile
    DWORD workerId = worker.Id( );
    Thread adopted( duplicate, workerId );
    const bool adoptedRefersToWorker = adopted.Id( ) == worker.Id( ) && adopted.GetHandle( ) == duplicate && adopted.IsStillActive( );
    BOOST_TEST( adoptedRefersToWorker );
    gate.Signal( );
    adopted.join( );
    const bool adoptedExitCode = adopted.ExitCode( ) == 7;
    BOOST_TEST( adoptedExitCode );

    // A null security attributes pointer used to select the variadic constructor too
    Thread withSecurity( nullptr, []( int value ) { return value; }, 11 );
    withSecurity.join( );
    const bool securityExitCode = withSecurity.ExitCode( ) == 11;
    BOOST_TEST( securityExitCode );
}

// --run_test=ThreadTests/ThreadExitCodes
BOOST_AUTO_TEST_CASE( ThreadExitCodes )
{
    enum class WorkerResult : DWORD { Done = 31 };
    static int referenced = 77;

    Thread byReference( []( ) -> int& { return referenced; } );
    byReference.join( );
    const bool referenceUsed = byReference.ExitCode( ) == 77;
    BOOST_TEST( referenceUsed );

    Thread byEnumeration( []( ) { return WorkerResult::Done; } );
    byEnumeration.join( );
    const bool enumerationUsed = byEnumeration.ExitCode( ) == 31;
    BOOST_TEST( enumerationUsed );

    Thread byBool( []( ) { return true; } );
    byBool.join( );
    const bool boolUsed = byBool.ExitCode( ) == 1;
    BOOST_TEST( boolUsed );

    Thread discarded( []( ) { return 2.5; } );
    discarded.join( );
    const bool otherResultDiscarded = discarded.ExitCode( ) == 0;
    BOOST_TEST( otherResultDiscarded );

    std::atomic<bool> unwound = false;
    struct MarkOnExit
    {
        std::atomic<bool>& flag;
        ~MarkOnExit( ) { flag = true; }
    };
    Thread exited( [&unwound]( )
    {
        MarkOnExit mark{ unwound };
        CurrentThread::Exit( 55 );
    } );
    exited.join( );
    const bool exitUnwinds = exited.ExitCode( ) == 55 && unwound.load( );
    BOOST_TEST( exitUnwinds );

    Thread staticExit( []( ) { Thread::Exit( 56 ); } );
    staticExit.join( );
    const bool staticExitCode = staticExit.ExitCode( ) == 56;
    BOOST_TEST( staticExitCode );
}

// --run_test=ThreadTests/ThreadExitedWithStillActiveCode
BOOST_AUTO_TEST_CASE( ThreadExitedWithStillActiveCode )
{
    EventWaitHandle gate( true );
    Thread worker( [&gate]( ) { gate.Wait( ); return static_cast<int>( Thread::StillActive ); } );
    const bool activeWhileRunning = worker.IsStillActive( );
    BOOST_TEST( activeWhileRunning );
    gate.Signal( );
    worker.join( );
    const bool exitedWithStillActive = worker.ExitCode( ) == Thread::StillActive && !worker.IsStillActive( );
    BOOST_TEST( exitedWithStillActive );
    const bool exitTimeSet = worker.Times( ).ExitTime != DateTime( );
    BOOST_TEST( exitTimeSet );
}

// --run_test=ThreadTests/ThreadCloseDetachAndSwap
BOOST_AUTO_TEST_CASE( ThreadCloseDetachAndSwap )
{
    Thread first( []( ) { return 1; } );
    Thread second( []( ) { return 2; } );
    const auto firstId = first.Id( );
    const auto secondId = second.Id( );
    const auto firstHandle = first.GetHandle( );
    const auto secondHandle = second.GetHandle( );
    swap( first, second );
    const bool swapped = first.Id( ) == secondId && first.GetHandle( ) == secondHandle &&
        second.Id( ) == firstId && second.GetHandle( ) == firstHandle;
    BOOST_TEST( swapped );
    first.join( );
    second.join( );
    const bool exitCodesFollow = first.ExitCode( ) == 2 && second.ExitCode( ) == 1;
    BOOST_TEST( exitCodesFollow );

    Thread empty;
    first.swap( empty );
    const bool swappedWithEmpty = !first.GetHandle( ) && first.Id( ) == 0 && empty.Id( ) == secondId && empty.GetHandle( ) == secondHandle;
    BOOST_TEST( swappedWithEmpty );

    empty.Close( );
    const bool closed = !empty.GetHandle( ) && empty.Id( ) == 0 && !empty.joinable( );
    BOOST_TEST( closed );
    second.detach( );
    const bool detached = !second.GetHandle( ) && second.Id( ) == 0 && !second.joinable( );
    BOOST_TEST( detached );
    // Closing a Thread that does not refer to a thread does nothing
    second.detach( );
    second.Close( );
    BOOST_CHECK_THROW( second.join( ), std::system_error );
}

// --run_test=ThreadTests/ThreadOptionsAreApplied
BOOST_AUTO_TEST_CASE( ThreadOptionsAreApplied )
{
    constexpr UInt32 StackSize = 4 * 1024 * 1024;
    std::atomic<bool> started = false;
    std::atomic<size_t> reserved = 0;
    ThreadOptions options;
    options.StackSize = StackSize;
    options.StackSizeIsReservation = true;
    options.CreateSuspended = true;
    Thread worker( options, [&started, &reserved]( int value )
    {
        started = true;
        ULONG_PTR low = 0;
        ULONG_PTR high = 0;
        GetCurrentThreadStackLimits( &low, &high );
        reserved = high - low;
        return value;
    }, 3 );
    const bool suspended = !worker.Wait( 50 ) && !started.load( ) && worker.IsStillActive( );
    BOOST_TEST( suspended );
    const bool resumed = worker.Resume( ) == 1;
    BOOST_TEST( resumed );
    worker.join( );
    const bool ran = started.load( ) && worker.ExitCode( ) == 3;
    BOOST_TEST( ran );
    const bool stackSizeApplied = reserved.load( ) >= StackSize;
    BOOST_TEST( stackSizeApplied );

    // The default stack is smaller, so the size above came from the options
    Thread defaults( [&reserved]( )
    {
        ULONG_PTR low = 0;
        ULONG_PTR high = 0;
        GetCurrentThreadStackLimits( &low, &high );
        reserved = high - low;
    } );
    defaults.join( );
    const bool defaultIsSmaller = reserved.load( ) < StackSize;
    BOOST_TEST( defaultIsSmaller );
}

// --run_test=ThreadTests/ThreadOpenProcessIdAndTimes
BOOST_AUTO_TEST_CASE( ThreadOpenProcessIdAndTimes )
{
    const auto before = DateTime::UtcNow( );
    EventWaitHandle gate( true );
    Thread worker( [&gate]( ) { gate.Wait( ); return 9; } );
    auto opened = Thread::Open( worker.Id( ), ThreadAccessRights::Synchronize | ThreadAccessRights::ReadLimitedInformation );
    const bool openedSameThread = opened.Id( ) == worker.Id( ) && opened.GetHandle( ) != worker.GetHandle( ) &&
        opened.ProcessId( ) == GetCurrentProcessId( ) && opened.IsStillActive( );
    BOOST_TEST( openedSameThread );
    const auto runningTimes = worker.Times( );
    const bool runningTimesValid = runningTimes.ExitTime == DateTime( ) && runningTimes.CreationTime >= before - TimeSpan::FromSeconds( 1 ) &&
        runningTimes.CreationTime <= DateTime::UtcNow( );
    BOOST_TEST( runningTimesValid );
    gate.Signal( );
    opened.join( );
    const auto finalTimes = opened.Times( );
    const bool finalTimesValid = finalTimes.CreationTime == runningTimes.CreationTime && finalTimes.ExitTime >= finalTimes.CreationTime &&
        finalTimes.ExitTime <= DateTime::UtcNow( ) && finalTimes.KernelTime.Ticks( ) >= 0 && finalTimes.UserTime.Ticks( ) >= 0;
    BOOST_TEST( finalTimesValid );
    const bool openedExitCode = opened.ExitCode( ) == 9 && !opened.IsStillActive( );
    BOOST_TEST( openedExitCode );

    BOOST_CHECK_THROW( (void)Thread::Open( 0, ThreadAccessRights::Synchronize ), std::system_error );
    Thread invalid;
    BOOST_CHECK_THROW( (void)invalid.ProcessId( ), std::system_error );
    BOOST_CHECK_THROW( (void)invalid.Times( ), std::system_error );
    BOOST_CHECK_THROW( (void)invalid.IsStillActive( ), std::system_error );
}

// --run_test=ThreadTests/CurrentThreadProperties
BOOST_AUTO_TEST_CASE( CurrentThreadProperties )
{
    const auto affinity = CurrentThread::Affinity( );
    const bool affinityValid = affinity.Mask != 0;
    BOOST_TEST( affinityValid );
    const auto previous = CurrentThread::SetAffinity( affinity );
    const bool affinityUnchanged = previous.Mask == affinity.Mask && previous.Group == affinity.Group;
    BOOST_TEST( affinityUnchanged );

    const auto processor = CurrentThread::ProcessorNumber( );
    const bool processorValid = processor.Group < GetActiveProcessorGroupCount( ) &&
        processor.Number < GetActiveProcessorCount( processor.Group );
    BOOST_TEST( processorValid );

    const auto times = CurrentThread::Times( );
    const bool timesValid = times.ExitTime == DateTime( ) && times.CreationTime != DateTime( ) &&
        times.CreationTime <= DateTime::UtcNow( ) && times.KernelTime.Ticks( ) >= 0 && times.UserTime.Ticks( ) >= 0;
    BOOST_TEST( timesValid );

    const auto description = CurrentThread::Description( );
    CurrentThread::SetDescription( L"Harlinn current thread" );
    const bool descriptionSet = CurrentThread::Description( ) == L"Harlinn current thread";
    BOOST_TEST( descriptionSet );
    CurrentThread::SetDescription( description.c_str( ) );

    const auto priority = CurrentThread::Priority( );
    CurrentThread::SetPriority( ThreadPriority::AboveNormal );
    const bool prioritySet = CurrentThread::Priority( ) == ThreadPriority::AboveNormal;
    BOOST_TEST( prioritySet );
    CurrentThread::SetPriority( priority );

    const bool concurrency = Thread::HardwareConcurrency( ) == GetActiveProcessorCount( ALL_PROCESSOR_GROUPS ) &&
        Thread::hardware_concurrency( ) == Thread::HardwareConcurrency( ) && Thread::HardwareConcurrency( ) > 0;
    BOOST_TEST( concurrency );
}

// --run_test=ThreadTests/ThreadGroupCountAndRemoveCompleted
BOOST_AUTO_TEST_CASE( ThreadGroupCountAndRemoveCompleted )
{
    constexpr size_t QuickCount = 5;
    constexpr size_t BlockedCount = 3;
    ThreadGroup group;
    const bool initiallyEmpty = group.Count( ) == 0 && group.size( ) == 0 && group.RemoveCompleted( ) == 0;
    BOOST_TEST( initiallyEmpty );

    EventWaitHandle gate( true );
    std::atomic<UInt32> observedId = 0;
    const auto firstId = group.Add( [&observedId]( ) { observedId = CurrentThread::Id( ); } );
    std::vector<UInt32> quickIds{ firstId };
    for ( size_t i = 1; i < QuickCount; ++i )
    {
        quickIds.push_back( group.Add( []( ) { } ) );
    }
    for ( size_t i = 0; i < BlockedCount; ++i )
    {
        group.Add( [&gate]( ) { gate.Wait( ); } );
    }
    for ( auto id : quickIds )
    {
        JoinById( id );
    }
    const bool addReturnsThreadId = firstId != 0 && observedId.load( ) == firstId;
    BOOST_TEST( addReturnsThreadId );
    const bool allCounted = group.Count( ) == QuickCount + BlockedCount;
    BOOST_TEST( allCounted );

    const bool removedQuick = group.RemoveCompleted( ) == QuickCount && group.Count( ) == BlockedCount;
    BOOST_TEST( removedQuick );
    const bool nothingMoreToRemove = group.RemoveCompleted( ) == 0 && !group.Wait( 0 );
    BOOST_TEST( nothingMoreToRemove );
    const bool timedOut = !group.Wait( TimeSpan::FromMilliseconds( 1 ) );
    BOOST_TEST( timedOut );
    BOOST_CHECK_THROW( group.Wait( TimeSpan( -1 ) ), std::out_of_range );

    gate.Signal( );
    const bool exited = group.Wait( TimeSpan::FromSeconds( 10 ) );
    BOOST_TEST( exited );
    const bool removedRest = group.RemoveCompleted( ) == BlockedCount && group.Count( ) == 0 && group.Wait( 0 );
    BOOST_TEST( removedRest );

    // The group remains usable after its threads have been removed
    std::atomic<int> completed = 0;
    for ( int i = 0; i < MAXIMUM_WAIT_OBJECTS + 3; ++i )
    {
        group.Add( [&completed]( ) { ++completed; } );
    }
    group.join( );
    const bool reused = completed.load( ) == MAXIMUM_WAIT_OBJECTS + 3 && group.RemoveCompleted( ) == MAXIMUM_WAIT_OBJECTS + 3;
    BOOST_TEST( reused );
}

// --run_test=ThreadTests/ThreadGroupRemoveCompletedDuringWait
BOOST_AUTO_TEST_CASE( ThreadGroupRemoveCompletedDuringWait )
{
    constexpr size_t ThreadCount = 500;
    ThreadGroup group;
    std::atomic<bool> stop = false;
    std::atomic<bool> failed = false;
    std::atomic<size_t> removed = 0;
    // Waiting uses the handles in a snapshot, so removing threads concurrently must
    // not close a handle that a wait is still using
    auto wait = [&group, &stop, &failed]( )
    {
        try
        {
            while ( !stop.load( ) )
            {
                group.Wait( 1 );
            }
        }
        catch ( ... )
        {
            failed = true;
        }
    };
    Thread firstWaiter( wait );
    Thread secondWaiter( wait );
    Thread remover( [&group, &stop, &failed, &removed]( )
    {
        try
        {
            while ( !stop.load( ) )
            {
                removed += group.RemoveCompleted( );
                CurrentThread::Yield( );
            }
        }
        catch ( ... )
        {
            failed = true;
        }
    } );
    for ( size_t i = 0; i < ThreadCount; ++i )
    {
        group.Add( []( ) { } );
    }
    const bool allExited = group.Wait( 30000 );
    BOOST_TEST( allExited );
    stop = true;
    firstWaiter.join( );
    secondWaiter.join( );
    remover.join( );
    removed += group.RemoveCompleted( );
    const bool noFailures = !failed.load( );
    BOOST_TEST( noFailures );
    const bool allRemoved = removed.load( ) == ThreadCount && group.Count( ) == 0;
    BOOST_TEST( allRemoved );
}

BOOST_AUTO_TEST_SUITE_END( )