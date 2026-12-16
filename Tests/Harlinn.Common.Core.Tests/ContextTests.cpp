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
using namespace Harlinn::Common::Core::IO::Sockets;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    class TestHandler : public IO::ContextHandler
    {
    public:
        EventWaitHandle done{ true };
        DWORD errorCode = ERROR_SUCCESS;
        IO::Request* request = nullptr;
        explicit TestHandler( const std::shared_ptr<IO::Context>& context ) : ContextHandler( context ) { }
        bool Process( Message& message ) override
        {
            errorCode = message.ErrorCode( );
            request = message.Request( );
            return true;
        }
        void ProcessDone( Message& ) override { done.Signal( ); }
    };

    class LifecycleHandler : public IO::ContextHandler
    {
    public:
        EventWaitHandle releaseWorker{ true };
        EventWaitHandle workerDone{ true };
        bool workerCompleted = false;
        bool throwOnStart = false;
        int stopCount = 0;
        explicit LifecycleHandler( const std::shared_ptr<IO::Context>& context ) : ContextHandler( context ) { }
        void Start( ) override
        {
            if ( throwOnStart ) throw std::runtime_error( "start failed" );
        }
        void Stop( ) override
        {
            ++stopCount;
            if ( !throwOnStart )
            {
                releaseWorker.Signal( );
                workerCompleted = workerDone.Wait( 5000 );
            }
        }
        bool Process( Message& ) override { return true; }
    };

    struct CloseTestHandle
    {
        void operator()( void* handle ) const noexcept { if ( handle && handle != INVALID_HANDLE_VALUE ) CloseHandle( handle ); }
    };
    using TestHandle = std::unique_ptr<void, CloseTestHandle>;

    struct PipePair
    {
        TestHandle server;
        TestHandle client;
    };

    // Creates both ends of a pipe, each opened for overlapped I/O.
    PipePair MakeOverlappedPipePair( const wchar_t* tag, bool messageMode = false )
    {
        wchar_t name[ 128 ];
        swprintf_s( name, L"\\\\.\\pipe\\HccOperation-%s-%lu-%llu", tag, GetCurrentProcessId( ), GetTickCount64( ) );
        const DWORD pipeMode = messageMode ? ( PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT ) : ( PIPE_TYPE_BYTE | PIPE_WAIT );
        PipePair result;
        result.server.reset( CreateNamedPipeW( name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, pipeMode, 1, 4096, 4096, 0, nullptr ) );
        result.client.reset( CreateFileW( name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr ) );
        return result;
    }

    IO::Task<IO::IoResult> ReadSome( const IO::OverlappedHandle& handle, void* buffer, UInt32 size, UInt64 position = 0 )
    {
        co_return co_await handle.ReadAsync( buffer, size, position );
    }

    IO::Task<IO::IoResult> WriteSome( const IO::OverlappedHandle& handle, const void* buffer, UInt32 size, UInt64 position = 0 )
    {
        co_return co_await handle.WriteAsync( buffer, size, position );
    }

    IO::Task<IO::IoResult> ControlSome( const IO::OverlappedHandle& handle, DWORD controlCode, void* output, UInt32 outputSize )
    {
        co_return co_await handle.IoControlAsync( controlCode, nullptr, 0, output, outputSize );
    }

    IO::Task<int> AddOnWorker( IO::Context& context, int first, int second, bool& ranOnWorker )
    {
        co_await context.Schedule( );
        ranOnWorker = context.IsWorkerThread( );
        co_return first + second;
    }

    IO::Task<int> AddTwice( IO::Context& context )
    {
        bool ranOnWorker = false;
        const int first = co_await AddOnWorker( context, 1, 2, ranOnWorker );
        const int second = co_await AddOnWorker( context, first, 4, ranOnWorker );
        co_return second;
    }

    IO::Task<void> ThrowOnWorker( IO::Context& context )
    {
        co_await context.Schedule( );
        throw std::runtime_error( "expected coroutine exception" );
    }

    IO::Task<bool> DelayOnTimer( IO::Context& context, TimeSpan delay )
    {
        IO::Timer timer( context );
        co_return co_await timer.WaitAsync( delay );
    }

    IO::Task<IO::WaitResult> WaitOnHandle( IO::Context& context, const WaitableHandle& handle, TimeSpan timeout )
    {
        IO::HandleWaiter waiter( context, handle );
        co_return co_await waiter.WaitAsync( timeout );
    }

    IO::Task<IO::WaitResult> WaitOnMutex( IO::Context& context, const Mutex& mutex, TimeSpan timeout )
    {
        IO::HandleWaiter waiter( context, mutex );
        co_return co_await waiter.WaitAsync( timeout );
    }

    IO::Task<std::string> PipeRoundTrip( IO::Context& context, HANDLE server, HANDLE client )
    {
        IO::OverlappedHandle serverHandle( context, server );
        IO::OverlappedHandle clientHandle( context, client );
        const char message[] = "overlapped-coroutine";
        auto written = co_await clientHandle.WriteAsync( message, sizeof( message ) - 1 );
        if ( !written || written.BytesTransferred != sizeof( message ) - 1 )
        {
            co_return std::string( "write failed" );
        }
        char buffer[ 64 ]{};
        auto read = co_await serverHandle.ReadAsync( buffer, sizeof( buffer ) );
        if ( !read )
        {
            co_return std::string( "read failed" );
        }
        co_return std::string( buffer, read.BytesTransferred );
    }

    IO::Task<WinError> ReadAfterWriterClosed( IO::Context& context, HANDLE server, TestHandle& client )
    {
        IO::OverlappedHandle serverHandle( context, server );
        client.reset( );
        char buffer[ 8 ]{};
        auto read = co_await serverHandle.ReadAsync( buffer, sizeof( buffer ) );
        co_return read.Error;
    }

    IO::Task<int> CountOnStrand( IO::Context& context, IO::Strand strand, int& counter, int iterations )
    {
        for ( int i = 0; i < iterations; ++i )
        {
            co_await context.Schedule( );
            co_await strand.Schedule( );
            // Only one coroutine at a time is on the strand, so the increment needs no lock.
            ++counter;
        }
        co_return iterations;
    }
}

BOOST_FIXTURE_TEST_SUITE( ContextTests, LocalFixture )

// --run_test=ContextTests/ContextTest1
BOOST_AUTO_TEST_CASE( ContextTest1 )
{
    EventWaitHandle event( true );
    IO::Context context( 8 );
    context.Start( );
    context.Async( [&event]( )
    {
        event.Signal( );
    } );
    BOOST_CHECK( event.Wait() );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( AsyncForwardingAndLifecycle )
{
    IO::Context context( 2 );
    auto noOp = [] { };
    BOOST_CHECK_THROW( context.Async( noOp ), std::logic_error );
    context.Start( );
    BOOST_CHECK_THROW( context.Start( ), std::logic_error );
    EventWaitHandle event( true );
    int value = 42;
    int received = 0;
    auto callback = [&event, &received]( int argument ) { received = argument; event.Signal( ); };
    context.Async( callback, value );
    const bool signaled = event.Wait( 5000 );
    BOOST_TEST( signaled );
    context.Stop( );
    const bool correct = received == 42;
    BOOST_TEST( correct );
    context.Stop( );
    BOOST_CHECK_THROW( context.Async( noOp ), std::logic_error );
    BOOST_CHECK_THROW( context.Start( ), std::logic_error );
    BOOST_CHECK_THROW( IO::Context( 0, 0 ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( HandlerRegistrationValidatesContext )
{
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto other = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<LifecycleHandler>( context );
    BOOST_CHECK_THROW( std::make_shared<TestHandler>( std::shared_ptr<IO::Context>{} ), std::invalid_argument );
    BOOST_CHECK_THROW( context->Add( nullptr ), std::invalid_argument );
    BOOST_CHECK_THROW( other->Add( handler ), std::invalid_argument );
    const bool added = context->Add( handler );
    BOOST_TEST( added );
    context->Stop( );
    const bool notStoppedBeforeStart = handler->stopCount == 0;
    BOOST_TEST( notStoppedBeforeStart );
}

BOOST_AUTO_TEST_CASE( CompletionPortMoveAssignmentAndTimeout )
{
    IO::IOCompletionPort first( 1 );
    IO::IOCompletionPort second( 1 );
    auto* assigned = &( second = std::move( first ) );
    const bool assignmentReturnedDestination = assigned == &second;
    BOOST_TEST( assignmentReturnedDestination );
    IO::IOCompletionPort::Message message;
    const bool timedOut = !second.Dequeue( message, 0 );
    BOOST_TEST( timedOut );
    second.Post( 7, nullptr, nullptr );
    const bool received = second.Dequeue( message, 1000 ) && message.NumberOfBytesTransferred( ) == 7 && message.ErrorCode( ) == ERROR_SUCCESS;
    BOOST_TEST( received );
}

BOOST_AUTO_TEST_CASE( AsyncExceptionDoesNotTerminateWorker )
{
    IO::Context context( 1, 1 );
    EventWaitHandle done( true );
    context.Start( );
    context.Async( [] { throw std::runtime_error( "expected test exception" ); } );
    context.Async( [&done] { done.Signal( ); } );
    const bool signaled = done.Wait( 5000 );
    BOOST_TEST( signaled );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( DestructorStopsWorkers )
{
    EventWaitHandle done( true );
    {
        IO::Context context( 2 );
        context.Start( );
        context.Async( [&done] { done.Signal( ); } );
    }
    const bool signaled = done.Wait( 0 );
    BOOST_TEST( signaled );
}

BOOST_AUTO_TEST_CASE( StopAllowsWorkerToAccessHandlerRegistry )
{
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<LifecycleHandler>( context );
    const bool added = context->Add( handler );
    BOOST_TEST( added );
    context->Start( );
    context->Async( [context, handler]
    {
        if ( handler->releaseWorker.Wait( 5000 ) )
        {
            context->Remove( handler );
            handler->workerDone.Signal( );
        }
    } );
    context->Stop( );
    const bool completed = handler->workerCompleted && handler->stopCount == 1;
    BOOST_TEST( completed );
}

BOOST_AUTO_TEST_CASE( FailedHandlerStartStopsWorkers )
{
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<LifecycleHandler>( context );
    handler->throwOnStart = true;
    context->Add( handler );
    BOOST_CHECK_THROW( context->Start( ), std::runtime_error );
    const bool stopped = handler->stopCount == 1;
    BOOST_TEST( stopped );
    BOOST_CHECK_THROW( context->Start( ), std::logic_error );
    context->Stop( );
}

BOOST_AUTO_TEST_CASE( FailedCompletionReachesHandlerAndWorkerContinues )
{
    wchar_t name[128];
    swprintf_s( name, L"\\\\.\\pipe\\HccContextTest-%lu-%llu", GetCurrentProcessId( ), GetTickCount64( ) );
    TestHandle server( CreateNamedPipeW( name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1024, 1024, 0, nullptr ) );
    BOOST_REQUIRE( server.get( ) != INVALID_HANDLE_VALUE );
    TestHandle client( CreateFileW( name, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr ) );
    BOOST_REQUIRE( client.get( ) != INVALID_HANDLE_VALUE );
    IO::Request request( server.get( ) );
    char buffer = 0;
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<TestHandler>( context );
    context->Add( handler );
    context->Bind( server.get( ), handler.get( ) );
    context->Start( );
    const BOOL readResult = ReadFile( server.get( ), &buffer, 1, nullptr, &request );
    const DWORD readError = readResult ? ERROR_SUCCESS : GetLastError( );
    const bool pending = !readResult && readError == ERROR_IO_PENDING;
    BOOST_REQUIRE( pending );
    client.reset( );
    const bool signaled = handler->done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    const bool delivered = handler->request == &request && handler->errorCode == ERROR_BROKEN_PIPE;
    BOOST_TEST( delivered );
    EventWaitHandle workerDone( true );
    context->Async( [&workerDone] { workerDone.Signal( ); } );
    const bool workerContinues = workerDone.Wait( 5000 );
    BOOST_TEST( workerContinues );
    context->Stop( );
}

BOOST_AUTO_TEST_CASE( FileDispatcherReportsFailureAndRejectsInvalidRequests )
{
    wchar_t name[128];
    swprintf_s( name, L"\\\\.\\pipe\\HccFileContextTest-%lu-%llu", GetCurrentProcessId( ), GetTickCount64( ) );
    TestHandle server( CreateNamedPipeW( name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1024, 1024, 0, nullptr ) );
    BOOST_REQUIRE( server.get( ) != INVALID_HANDLE_VALUE );
    TestHandle client( CreateFileW( name, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr ) );
    BOOST_REQUIRE( client.get( ) != INVALID_HANDLE_VALUE );
    IO::FileStream stream( server.release( ) );
    Byte buffer = 0;
    IO::ReadFileRequest request( stream, &buffer, 1 );
    IO::ReadFileRequest foreignRequest( client.get( ), &buffer, 1 );
    EventWaitHandle done( true );
    DWORD completionError = ERROR_SUCCESS;
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto dispatcher = std::make_shared<IO::FileDispatcher>( context, stream );
    context->Add( dispatcher );
    dispatcher->OnReadCompleted.connect( [&done, &completionError]( const IO::FileDispatcher&, IO::ReadFileRequest* completed )
    {
        completionError = completed->CompletionError( );
        done.Signal( );
    } );
    context->Start( );
    BOOST_CHECK_THROW( dispatcher->BeginAsyncRead( nullptr ), std::invalid_argument );
    BOOST_CHECK_THROW( dispatcher->BeginAsyncRead( &foreignRequest ), std::invalid_argument );
    dispatcher->BeginAsyncRead( &request );
    client.reset( );
    const bool signaled = done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    const bool failedAsExpected = completionError == ERROR_BROKEN_PIPE;
    BOOST_TEST( failedAsExpected );
    context->Stop( );
}

// --run_test=ContextTests/FileWriteReadTest1
BOOST_AUTO_TEST_CASE( FileWriteReadTest1 )
{
    EventWaitHandle event( true );
    auto context = std::make_shared<IO::Context>( 8 );
    context->Start( );

    auto filename = IO::Directory::GetTemporary( ) + L"HExTpEx01.txt";

    IO::FileStream fileStream( filename,
        IO::FileAccess::Default,
        IO::FileShare::Default,
        IO::FileMode::OpenOrCreate,
        IO::FileAttributes::Normal,
        IO::FileOptions::Asynchronous | IO::FileOptions::DeleteOnClose );

    auto dispatcher = std::make_shared<IO::FileDispatcher>( context, fileStream );
    const char* textToWrite = "Some text to write to the file";
    UInt32 numberOfBytesToWrite = 30;
    Byte* buffer = (Byte*)textToWrite;

    IO::WriteFileRequest writeFileRequest( fileStream.Handle(), buffer, numberOfBytesToWrite );

    EventWaitHandle writeDoneEvent( true );
    dispatcher->OnWriteCompleted.connect( [&writeDoneEvent]( const IO::FileDispatcher& dispatcher, IO::WriteFileRequest* request )
    {
        printf( "Write done\n" );
        writeDoneEvent.Signal( );

    } );

    dispatcher->BeginAsyncWrite( &writeFileRequest );
    printf( "Waiting for Write\n" );
    writeDoneEvent.Wait( );

    AnsiString str;
    str.resize( numberOfBytesToWrite );

    IO::ReadFileRequest readFileRequest( fileStream.Handle( ), (Byte*)str.data( ), numberOfBytesToWrite );
    EventWaitHandle readDoneEvent( true );
    dispatcher->OnReadCompleted.connect( [&readDoneEvent]( const IO::FileDispatcher& dispatcher, const IO::ReadFileRequest* request )
    {
        printf( "Read done\n" );
        readDoneEvent.Signal( );
    } );
    dispatcher->BeginAsyncRead( &readFileRequest );
    printf( "Waiting for Read\n" );
    readDoneEvent.Wait( );

    bool isEqual = str == textToWrite;
    BOOST_TEST( isEqual );

    context->Stop( );
}

BOOST_AUTO_TEST_CASE( SingleThreadContextRunsPostedWork )
{
    // A one-thread context used to be rejected because half of one thread is zero.
    IO::Context context( 1 );
    context.Start( );
    EventWaitHandle done( true );
    bool ranOnWorker = false;
    context.Post( [ &context, &ranOnWorker, &done ]
    {
        ranOnWorker = context.IsWorkerThread( );
        done.Signal( );
    } );
    const bool signaled = done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    context.Stop( );
    BOOST_TEST( ranOnWorker );
    const bool callerIsNotWorker = !context.IsWorkerThread( );
    BOOST_TEST( callerIsNotWorker );
    const bool stopped = !context.IsRunning( );
    BOOST_TEST( stopped );
    BOOST_CHECK_THROW( IO::Context( 0 ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( DispatchRunsInlineOnlyOnWorkerThreads )
{
    IO::Context context( 2, 2 );
    context.Start( );
    EventWaitHandle done( true );
    bool ranBeforeDispatchReturned = false;
    context.Post( [ &context, &ranBeforeDispatchReturned, &done ]
    {
        bool ran = false;
        context.Dispatch( [ &ran ] { ran = true; } );
        ranBeforeDispatchReturned = ran;
        done.Signal( );
    } );
    const bool signaled = done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    BOOST_TEST( ranBeforeDispatchReturned );

    EventWaitHandle queued( true );
    bool ranOnWorker = false;
    context.Dispatch( [ &context, &ranOnWorker, &queued ]
    {
        ranOnWorker = context.IsWorkerThread( );
        queued.Signal( );
    } );
    const bool queuedRan = queued.Wait( 5000 );
    BOOST_REQUIRE( queuedRan );
    BOOST_TEST( ranOnWorker );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( StopRunsEverythingThatWasPosted )
{
    constexpr int total = 5000;
    std::atomic<int> count{ 0 };
    IO::Context context( 4, 4 );
    context.Start( );
    for ( int i = 0; i < total; ++i )
    {
        context.Post( [ &count ] { count.fetch_add( 1, std::memory_order_relaxed ); } );
    }
    context.Stop( );
    const bool allRan = count.load( ) == total;
    BOOST_TEST( allRan );
    BOOST_CHECK_THROW( context.Post( [] { } ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( TimerExpiresAndCancels )
{
    IO::Context context( 2, 2 );
    context.Start( );
    {
        IO::Timer timer( context );
        EventWaitHandle done( true );
        bool expired = false;
        timer.BeginWait( TimeSpan::FromMilliseconds( 20 ), [ &expired, &done ]( bool value )
        {
            expired = value;
            done.Signal( );
        } );
        const bool signaled = done.Wait( 5000 );
        BOOST_REQUIRE( signaled );
        BOOST_TEST( expired );

        EventWaitHandle cancelled( true );
        bool secondExpired = true;
        timer.BeginWait( TimeSpan::FromSeconds( 60 ), [ &secondExpired, &cancelled ]( bool value )
        {
            secondExpired = value;
            cancelled.Signal( );
        } );
        // Only one wait can be pending on a timer.
        BOOST_CHECK_THROW( timer.BeginWait( TimeSpan::FromSeconds( 60 ), []( bool ) { } ), std::logic_error );
        const bool cancelRequested = timer.Cancel( );
        BOOST_TEST( cancelRequested );
        const bool cancelDelivered = cancelled.Wait( 5000 );
        BOOST_REQUIRE( cancelDelivered );
        const bool reportedAsCancelled = !secondExpired;
        BOOST_TEST( reportedAsCancelled );
        const bool nothingLeftToCancel = !timer.Cancel( );
        BOOST_TEST( nothingLeftToCancel );
        BOOST_CHECK_THROW( timer.BeginWait( TimeSpan::FromMilliseconds( -1 ), []( bool ) { } ), std::out_of_range );

        // An absolute time in the past expires immediately.
        EventWaitHandle past( true );
        bool pastExpired = false;
        timer.BeginWait( DateTime::UtcNow( ) - TimeSpan::FromSeconds( 1 ), [ &pastExpired, &past ]( bool value )
        {
            pastExpired = value;
            past.Signal( );
        } );
        const bool pastSignaled = past.Wait( 5000 );
        BOOST_REQUIRE( pastSignaled );
        BOOST_TEST( pastExpired );
    }
    const bool awaited = IO::SyncWait( DelayOnTimer( context, TimeSpan::FromMilliseconds( 10 ) ) );
    BOOST_TEST( awaited );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( DestroyingTimerCancelsPendingWait )
{
    IO::Context context( 2, 2 );
    context.Start( );
    EventWaitHandle done( true );
    bool expired = true;
    {
        IO::Timer timer( context );
        timer.BeginWait( TimeSpan::FromSeconds( 60 ), [ &expired, &done ]( bool value )
        {
            expired = value;
            done.Signal( );
        } );
    }
    const bool delivered = done.Wait( 5000 );
    BOOST_REQUIRE( delivered );
    const bool reportedAsCancelled = !expired;
    BOOST_TEST( reportedAsCancelled );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( HandleWaiterReportsSignalTimeoutAndCancel )
{
    IO::Context context( 2, 2 );
    context.Start( );
    {
        EventWaitHandle autoReset( false );
        IO::HandleWaiter waiter( context, autoReset );
        EventWaitHandle done( false );
        IO::WaitResult result = IO::WaitResult::Cancelled;
        auto handler = [ &result, &done ]( IO::WaitResult value )
        {
            result = value;
            done.Signal( );
        };

        waiter.BeginWait( handler );
        BOOST_CHECK_THROW( waiter.BeginWait( handler ), std::logic_error );
        autoReset.Signal( );
        const bool signaledDelivered = done.Wait( 5000 );
        BOOST_REQUIRE( signaledDelivered );
        const bool signaled = result == IO::WaitResult::Signaled;
        BOOST_TEST( signaled );
        // The wait consumed the signal, exactly as WaitForSingleObject would have.
        const bool eventWasReset = !autoReset.Wait( 0 );
        BOOST_TEST( eventWasReset );

        waiter.BeginWait( TimeSpan::FromMilliseconds( 20 ), handler );
        const bool timeoutDelivered = done.Wait( 5000 );
        BOOST_REQUIRE( timeoutDelivered );
        const bool timedOut = result == IO::WaitResult::Timeout;
        BOOST_TEST( timedOut );

        waiter.BeginWait( handler );
        const bool cancelRequested = waiter.Cancel( );
        BOOST_TEST( cancelRequested );
        const bool cancelDelivered = done.Wait( 5000 );
        BOOST_REQUIRE( cancelDelivered );
        const bool cancelled = result == IO::WaitResult::Cancelled;
        BOOST_TEST( cancelled );
    }
    {
        // A semaphore: the satisfied wait takes one count.
        Semaphore semaphore( 0L, 2L );
        semaphore.Release( 2 );
        const auto first = IO::SyncWait( WaitOnHandle( context, semaphore, TimeSpan::FromSeconds( 5 ) ) );
        const auto second = IO::SyncWait( WaitOnHandle( context, semaphore, TimeSpan::FromSeconds( 5 ) ) );
        const auto third = IO::SyncWait( WaitOnHandle( context, semaphore, TimeSpan::FromMilliseconds( 20 ) ) );
        const bool countsConsumed = first == IO::WaitResult::Signaled && second == IO::WaitResult::Signaled && third == IO::WaitResult::Timeout;
        BOOST_TEST( countsConsumed );
    }
    {
        // A thread handle becomes signaled when the thread exits.
        EventWaitHandle release( true );
        Thread thread( [ &release ] { release.Wait( 5000 ); } );
        const auto stillRunning = IO::SyncWait( WaitOnHandle( context, thread, TimeSpan::FromMilliseconds( 20 ) ) );
        release.Signal( );
        const auto exited = IO::SyncWait( WaitOnHandle( context, thread, TimeSpan::FromSeconds( 5 ) ) );
        const bool observedExit = stillRunning == IO::WaitResult::Timeout && exited == IO::WaitResult::Signaled;
        BOOST_TEST( observedExit );
    }
    {
        // A mutex is owned by the thread that acquires it, so the waiter reports that
        // the mutex was free and leaves it free.
        Mutex mutex( false );
        const auto whenFree = IO::SyncWait( WaitOnMutex( context, mutex, TimeSpan::FromSeconds( 5 ) ) );
        const bool reportedFree = whenFree == IO::WaitResult::Signaled;
        BOOST_TEST( reportedFree );
        const bool notLeftOwned = mutex.Wait( 0 );
        BOOST_REQUIRE( notLeftOwned );

        // This thread now holds the mutex, so a wait cannot be satisfied.
        const auto whenHeld = IO::SyncWait( WaitOnMutex( context, mutex, TimeSpan::FromMilliseconds( 20 ) ) );
        const bool timedOutWhileHeld = whenHeld == IO::WaitResult::Timeout;
        BOOST_TEST( timedOutWhileHeld );
        mutex.Release( );

        // A mutex whose owner exited without releasing it is reported as abandoned.
        Thread owner( [ &mutex ] { mutex.Wait( 5000 ); } );
        owner.join( );
        const auto whenAbandoned = IO::SyncWait( WaitOnMutex( context, mutex, TimeSpan::FromSeconds( 5 ) ) );
        const bool reportedAbandoned = whenAbandoned == IO::WaitResult::Abandoned;
        BOOST_TEST( reportedAbandoned );
        const bool freeAfterAbandonment = mutex.Wait( 0 );
        BOOST_REQUIRE( freeAfterAbandonment );
        mutex.Release( );

        // A pending mutex wait can be cancelled, and the waiter can be used again.
        const bool heldAgain = mutex.Wait( 0 );
        BOOST_REQUIRE( heldAgain );
        IO::HandleWaiter waiter( context, mutex );
        EventWaitHandle done( false );
        IO::WaitResult result = IO::WaitResult::Signaled;
        auto handler = [ &result, &done ]( IO::WaitResult value )
        {
            result = value;
            done.Signal( );
        };
        waiter.BeginWait( handler );
        const bool cancelRequested = waiter.Cancel( );
        BOOST_TEST( cancelRequested );
        const bool cancelDelivered = done.Wait( 5000 );
        BOOST_REQUIRE( cancelDelivered );
        const bool cancelled = result == IO::WaitResult::Cancelled;
        BOOST_TEST( cancelled );
        waiter.BeginWait( handler );
        mutex.Release( );
        const bool signalDelivered = done.Wait( 5000 );
        BOOST_REQUIRE( signalDelivered );
        const bool signaledAfterRelease = result == IO::WaitResult::Signaled;
        BOOST_TEST( signaledAfterRelease );
    }
    BOOST_CHECK_THROW( IO::HandleWaiter( context, static_cast<HANDLE>( nullptr ) ), std::invalid_argument );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( StopCancelsPendingWaitsAndTimers )
{
    IO::Context context( 2, 2 );
    context.Start( );
    EventWaitHandle neverSignaled( true );
    IO::HandleWaiter waiter( context, neverSignaled );
    IO::Timer timer( context );
    IO::WaitResult waitResult = IO::WaitResult::Signaled;
    bool timerExpired = true;
    waiter.BeginWait( [ &waitResult ]( IO::WaitResult value ) { waitResult = value; } );
    timer.BeginWait( TimeSpan::FromSeconds( 60 ), [ &timerExpired ]( bool value ) { timerExpired = value; } );
    // Stop must deliver both as cancelled before it returns, not hang and not drop them.
    context.Stop( );
    const bool bothCancelled = waitResult == IO::WaitResult::Cancelled && !timerExpired;
    BOOST_TEST( bothCancelled );
    BOOST_CHECK_THROW( waiter.BeginWait( []( IO::WaitResult ) { } ), std::logic_error );
    const auto afterStop = IO::SyncWait( WaitOnHandle( context, neverSignaled, TimeSpan::FromSeconds( 5 ) ) );
    const bool awaitableCancelled = afterStop == IO::WaitResult::Cancelled;
    BOOST_TEST( awaitableCancelled );
}

BOOST_AUTO_TEST_CASE( OverlappedHandleReadsAndWritesWithCallbacks )
{
    auto pipes = MakeOverlappedPipePair( L"Callback" );
    BOOST_REQUIRE( pipes.server.get( ) != INVALID_HANDLE_VALUE );
    BOOST_REQUIRE( pipes.client.get( ) != INVALID_HANDLE_VALUE );
    IO::Context context( 2, 2 );
    context.Start( );
    {
        IO::OverlappedHandle server( context, pipes.server.get( ) );
        IO::OverlappedHandle client( context, pipes.client.get( ) );
        EventWaitHandle readDone( true );
        EventWaitHandle writeDone( true );
        IO::IoResult readResult;
        IO::IoResult writeResult;
        bool readRanOnWorker = false;
        char buffer[ 32 ]{};
        const char message[] = "overlapped-callback";

        server.BeginRead( buffer, sizeof( buffer ), [ &context, &readResult, &readRanOnWorker, &readDone ]( IO::IoResult value )
        {
            readResult = value;
            readRanOnWorker = context.IsWorkerThread( );
            readDone.Signal( );
        } );
        client.BeginWrite( message, sizeof( message ) - 1, [ &writeResult, &writeDone ]( IO::IoResult value )
        {
            writeResult = value;
            writeDone.Signal( );
        } );
        const bool completed = writeDone.Wait( 5000 ) && readDone.Wait( 5000 );
        BOOST_REQUIRE( completed );
        const bool wrote = writeResult.Succeeded( ) && writeResult.BytesTransferred == sizeof( message ) - 1;
        BOOST_TEST( wrote );
        const bool read = readResult.Succeeded( ) && std::string( buffer, readResult.BytesTransferred ) == message;
        BOOST_TEST( read );
        BOOST_TEST( readRanOnWorker );

        // Explicit cancellation completes the operation as aborted.
        EventWaitHandle cancelDone( true );
        IO::IoResult cancelResult;
        server.BeginRead( buffer, sizeof( buffer ), [ &cancelResult, &cancelDone ]( IO::IoResult value )
        {
            cancelResult = value;
            cancelDone.Signal( );
        } );
        const bool cancelRequested = server.Cancel( );
        BOOST_TEST( cancelRequested );
        const bool cancelDelivered = cancelDone.Wait( 5000 );
        BOOST_REQUIRE( cancelDelivered );
        const bool cancelled = cancelResult.Cancelled( );
        BOOST_TEST( cancelled );
        BOOST_CHECK_THROW( cancelResult.ThrowIfFailed( ), SystemException );
    }
    context.Stop( );
    BOOST_CHECK_THROW( IO::OverlappedHandle( context, INVALID_HANDLE_VALUE ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( OverlappedHandleWorksWithCoroutines )
{
    IO::Context context( 2, 2 );
    context.Start( );
    {
        auto pipes = MakeOverlappedPipePair( L"Coroutine" );
        BOOST_REQUIRE( pipes.server.get( ) != INVALID_HANDLE_VALUE );
        const auto text = IO::SyncWait( PipeRoundTrip( context, pipes.server.get( ), pipes.client.get( ) ) );
        const bool roundTripped = text == "overlapped-coroutine";
        BOOST_TEST( roundTripped );
    }
    {
        auto pipes = MakeOverlappedPipePair( L"Eof" );
        BOOST_REQUIRE( pipes.server.get( ) != INVALID_HANDLE_VALUE );
        const auto error = IO::SyncWait( ReadAfterWriterClosed( context, pipes.server.get( ), pipes.client ) );
        const bool brokenPipe = error == WinError::BrokenPipe;
        BOOST_TEST( brokenPipe );
    }
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( DefaultContextIsSizedForTheMachine )
{
    IO::Context context;
    const auto processors = static_cast<DWORD>( Thread::HardwareConcurrency( ) );
    const bool sized = context.NumberOfThreads( ) == processors * 2 && !context.IsRunning( );
    BOOST_TEST( sized );
    context.Start( );
    const bool running = context.IsRunning( );
    BOOST_TEST( running );
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( MessagePipeReportsPartialMessagesInBothCompletionModes )
{
    IO::Context context( 2, 2 );
    context.Start( );
    // The same sequence with and without completions that skip the port when the
    // kernel finishes the call immediately. The results must not depend on the mode.
    for ( const bool skipCompletionPortOnSuccess : { true, false } )
    {
        auto pipes = MakeOverlappedPipePair( skipCompletionPortOnSuccess ? L"MessageSkip" : L"MessageQueue", true );
        BOOST_REQUIRE( pipes.server.get( ) != INVALID_HANDLE_VALUE );
        BOOST_REQUIRE( pipes.client.get( ) != INVALID_HANDLE_VALUE );
        IO::OverlappedHandle server( context, pipes.server.get( ), skipCompletionPortOnSuccess );
        IO::OverlappedHandle client( context, pipes.client.get( ), skipCompletionPortOnSuccess );

        const auto written = IO::SyncWait( WriteSome( client, "0123456789", 10 ) );
        const bool wrote = written.Succeeded( ) && written.BytesTransferred == 10;
        BOOST_TEST( wrote );

        // The message does not fit: what fits is delivered, with ERROR_MORE_DATA.
        char buffer[ 16 ]{};
        const auto first = IO::SyncWait( ReadSome( server, buffer, 4 ) );
        const bool partial = first.Error == static_cast<WinError>( ERROR_MORE_DATA ) && first.BytesTransferred == 4 && std::string( buffer, 4 ) == "0123";
        BOOST_TEST( partial );
        const auto rest = IO::SyncWait( ReadSome( server, buffer, sizeof( buffer ) ) );
        const bool remainder = rest.Succeeded( ) && rest.BytesTransferred == 6 && std::string( buffer, 6 ) == "456789";
        BOOST_TEST( remainder );

        // The callback form delivers the same result through the port.
        const auto second = IO::SyncWait( WriteSome( client, "abcdefgh", 8 ) );
        const bool wroteSecond = second.Succeeded( );
        BOOST_REQUIRE( wroteSecond );
        EventWaitHandle done( true );
        IO::IoResult callbackResult;
        bool callbackOnWorker = false;
        server.BeginRead( buffer, 3, [ &context, &callbackResult, &callbackOnWorker, &done ]( IO::IoResult value )
        {
            callbackResult = value;
            callbackOnWorker = context.IsWorkerThread( );
            done.Signal( );
        } );
        const bool delivered = done.Wait( 5000 );
        BOOST_REQUIRE( delivered );
        const bool callbackPartial = callbackResult.Error == static_cast<WinError>( ERROR_MORE_DATA ) && callbackResult.BytesTransferred == 3 && callbackOnWorker;
        BOOST_TEST( callbackPartial );
    }
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( OverlappedHandleReadsAndWritesFilesAtPositions )
{
    wchar_t name[ 64 ];
    swprintf_s( name, L"HccOverlapped-%lu-%llu.tmp", GetCurrentProcessId( ), GetTickCount64( ) );
    const auto filename = IO::Directory::GetTemporary( ) + name;
    TestHandle file( CreateFileW( filename.c_str( ), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_DELETE_ON_CLOSE, nullptr ) );
    BOOST_REQUIRE( file.get( ) != INVALID_HANDLE_VALUE );
    IO::Context context( 2, 2 );
    context.Start( );
    {
        IO::OverlappedHandle handle( context, file.get( ) );
        // Written out of order, each at an explicit position.
        const auto wroteTail = IO::SyncWait( WriteSome( handle, "BBBB", 4, 4 ) );
        const auto wroteHead = IO::SyncWait( WriteSome( handle, "AAAA", 4, 0 ) );
        const bool wrote = wroteTail.Succeeded( ) && wroteTail.BytesTransferred == 4 && wroteHead.Succeeded( ) && wroteHead.BytesTransferred == 4;
        BOOST_TEST( wrote );

        char buffer[ 16 ]{};
        const auto all = IO::SyncWait( ReadSome( handle, buffer, sizeof( buffer ), 0 ) );
        const bool readAll = all.Succeeded( ) && all.BytesTransferred == 8 && std::string( buffer, 8 ) == "AAAABBBB";
        BOOST_TEST( readAll );
        const auto tail = IO::SyncWait( ReadSome( handle, buffer, 4, 4 ) );
        const bool readTail = tail.Succeeded( ) && tail.BytesTransferred == 4 && std::string( buffer, 4 ) == "BBBB";
        BOOST_TEST( readTail );
        const auto beyondEnd = IO::SyncWait( ReadSome( handle, buffer, sizeof( buffer ), 8 ) );
        const bool endOfFile = beyondEnd.Error == WinError::HandleEndOfFile && beyondEnd.BytesTransferred == 0;
        BOOST_TEST( endOfFile );

        // A control code that no file system implements fails, and the failure is reported.
        USHORT compression = 0xFFFF;
        const DWORD unknownControlCode = CTL_CODE( FILE_DEVICE_FILE_SYSTEM, 0xFFF, METHOD_BUFFERED, FILE_ANY_ACCESS );
        const auto unknown = IO::SyncWait( ControlSome( handle, unknownControlCode, &compression, sizeof( compression ) ) );
        const bool unknownFailed = !unknown.Succeeded( ) && unknown.BytesTransferred == 0;
        BOOST_TEST( unknownFailed );

        // NTFS reports the compression state of a file as a 16-bit value.
        wchar_t fileSystem[ MAX_PATH + 1 ]{};
        const bool isNtfs = GetVolumeInformationByHandleW( file.get( ), nullptr, 0, nullptr, nullptr, nullptr, fileSystem, MAX_PATH + 1 ) && wcscmp( fileSystem, L"NTFS" ) == 0;
        if ( isNtfs )
        {
            const auto control = IO::SyncWait( ControlSome( handle, FSCTL_GET_COMPRESSION, &compression, sizeof( compression ) ) );
            const bool controlled = control.Succeeded( ) && control.BytesTransferred == sizeof( compression ) && compression != 0xFFFF;
            BOOST_TEST( controlled );
        }
        else
        {
            BOOST_TEST_MESSAGE( "The temporary directory is not on NTFS: the successful device control check was skipped" );
        }
    }
    context.Stop( );
}

BOOST_AUTO_TEST_CASE( StopCancelsPendingOverlappedOperations )
{
    auto pipes = MakeOverlappedPipePair( L"Stop" );
    BOOST_REQUIRE( pipes.server.get( ) != INVALID_HANDLE_VALUE );
    IO::Context context( 2, 2 );
    context.Start( );
    IO::OverlappedHandle server( context, pipes.server.get( ) );
    IO::IoResult result;
    bool delivered = false;
    char buffer[ 16 ]{};
    server.BeginRead( buffer, sizeof( buffer ), [ &result, &delivered ]( IO::IoResult value )
    {
        result = value;
        delivered = true;
    } );
    // Nothing will ever be written. Stop has to cancel the read and deliver it.
    context.Stop( );
    BOOST_REQUIRE( delivered );
    const bool cancelled = result.Cancelled( );
    BOOST_TEST( cancelled );
    BOOST_CHECK_THROW( server.BeginRead( buffer, sizeof( buffer ), []( IO::IoResult ) { } ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( StrandRunsHandlersOneAtATimeInOrder )
{
    constexpr int total = 4000;
    IO::Context context( 4, 4 );
    context.Start( );
    IO::Strand strand( context );
    std::atomic<int> active{ 0 };
    std::atomic<bool> overlapped{ false };
    std::vector<int> order;
    order.reserve( total );
    EventWaitHandle done( true );
    for ( int i = 0; i < total; ++i )
    {
        strand.Post( [ &active, &overlapped, &order, &done, i ]
        {
            if ( active.fetch_add( 1 ) != 0 )
            {
                overlapped = true;
            }
            order.push_back( i );
            active.fetch_sub( 1 );
            if ( i == total - 1 )
            {
                done.Signal( );
            }
        } );
    }
    const bool finished = done.Wait( 30000 );
    BOOST_REQUIRE( finished );
    const bool serialized = !overlapped.load( );
    BOOST_TEST( serialized );
    const bool ordered = order.size( ) == static_cast<size_t>( total ) && std::is_sorted( order.begin( ), order.end( ) );
    BOOST_TEST( ordered );

    EventWaitHandle dispatched( true );
    bool ranInline = false;
    strand.Post( [ &strand, &ranInline, &dispatched ]
    {
        bool ran = false;
        strand.Dispatch( [ &ran ] { ran = true; } );
        ranInline = ran && strand.RunningInThisThread( );
        dispatched.Signal( );
    } );
    const bool dispatchFinished = dispatched.Wait( 5000 );
    BOOST_REQUIRE( dispatchFinished );
    BOOST_TEST( ranInline );
    const bool callerIsNotOnStrand = !strand.RunningInThisThread( );
    BOOST_TEST( callerIsNotOnStrand );

    // A handler that throws does not stop the strand.
    EventWaitHandle afterThrow( true );
    strand.Post( [] { throw std::runtime_error( "expected strand exception" ); } );
    strand.Post( [ &afterThrow ] { afterThrow.Signal( ); } );
    const bool continued = afterThrow.Wait( 5000 );
    BOOST_TEST( continued );

    context.Stop( );
    BOOST_CHECK_THROW( strand.Post( [] { } ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( BufferPoolRecyclesStorage )
{
    IO::BufferPool pool( 4096, 2 );
    const Byte* firstStorage = nullptr;
    {
        auto buffer = pool.Acquire( );
        const bool sized = buffer.size( ) == 4096 && static_cast<bool>( buffer );
        BOOST_TEST( sized );
        firstStorage = buffer.data( );
        buffer.data( )[ 0 ] = 0x5A;
    }
    {
        auto reused = pool.Acquire( );
        const bool sameStorage = reused.data( ) == firstStorage && reused.size( ) == 4096;
        BOOST_TEST( sameStorage );
    }
    {
        // Three out at once: when they return, only two fit under the retention limit.
        auto first = pool.Acquire( );
        auto second = pool.Acquire( );
        auto third = pool.Acquire( );
    }
    auto statistics = pool.Statistics( );
    const bool counted = statistics.Allocated == 3 && statistics.Reused == 2 && statistics.Retained == 4 && statistics.Discarded == 1 && statistics.Available == 2;
    BOOST_TEST( counted );
    {
        // A detached buffer belongs to the caller and is not returned.
        auto pooled = pool.Acquire( );
        Binary detached = pooled.Detach( );
        const bool detachedOwnsStorage = detached.size( ) == 4096 && !pooled;
        BOOST_TEST( detachedOwnsStorage );
    }
    const bool notReturned = pool.Statistics( ).Available == 1;
    BOOST_TEST( notReturned );
    {
        // A buffer whose storage is shared cannot be recycled.
        auto binary = pool.AcquireBinary( );
        Binary copy = binary;
        pool.Release( std::move( binary ) );
        const bool copyIntact = copy.size( ) == 4096;
        BOOST_TEST( copyIntact );
    }
    BOOST_CHECK_THROW( IO::BufferPool( 0 ), std::invalid_argument );

    IO::Context context( 1, 1, 8192 );
    const bool contextPoolSized = context.Buffers( ).BufferSize( ) == 8192;
    BOOST_TEST( contextPoolSized );
}

BOOST_AUTO_TEST_CASE( CoroutinesScheduleReturnValuesAndPropagateExceptions )
{
    IO::Context context( 2, 2 );
    context.Start( );
    bool ranOnWorker = false;
    const int sum = IO::SyncWait( AddOnWorker( context, 2, 3, ranOnWorker ) );
    const bool added = sum == 5;
    BOOST_TEST( added );
    BOOST_TEST( ranOnWorker );
    const bool nested = IO::SyncWait( AddTwice( context ) ) == 7;
    BOOST_TEST( nested );
    BOOST_CHECK_THROW( IO::SyncWait( ThrowOnWorker( context ) ), std::runtime_error );

    // Spawn runs a task to completion without anyone awaiting it.
    EventWaitHandle spawned( true );
    bool spawnedOnWorker = false;
    auto detached = []( IO::Context& context, bool& onWorker, const EventWaitHandle& event ) -> IO::Task<void>
    {
        onWorker = context.IsWorkerThread( );
        event.Signal( );
        co_return;
    };
    context.Spawn( detached( context, spawnedOnWorker, spawned ) );
    const bool spawnedRan = spawned.Wait( 5000 );
    BOOST_REQUIRE( spawnedRan );
    BOOST_TEST( spawnedOnWorker );
    BOOST_CHECK_THROW( context.Spawn( IO::Task<void>( ) ), std::invalid_argument );

    // Several coroutines hop between the pool and a strand, sharing an unsynchronized counter.
    IO::Strand strand( context );
    int counter = 0;
    std::atomic<int> remaining{ 8 };
    EventWaitHandle allDone( true );
    auto runner = []( IO::Context& context, IO::Strand strand, int& counter, std::atomic<int>& remaining, const EventWaitHandle& event ) -> IO::Task<void>
    {
        co_await CountOnStrand( context, strand, counter, 250 );
        co_await strand.Schedule( );
        if ( remaining.fetch_sub( 1 ) == 1 )
        {
            event.Signal( );
        }
    };
    for ( int i = 0; i < 8; ++i )
    {
        context.Spawn( runner( context, strand, counter, remaining, allDone ) );
    }
    const bool countersFinished = allDone.Wait( 30000 );
    BOOST_REQUIRE( countersFinished );
    context.Stop( );
    const bool noLostUpdates = counter == 8 * 250;
    BOOST_TEST( noLostUpdates );

    // Once the context has stopped, Schedule fails inside the coroutine.
    BOOST_CHECK_THROW( IO::SyncWait( AddOnWorker( context, 1, 1, ranOnWorker ) ), std::logic_error );
    BOOST_CHECK_THROW( context.Spawn( detached( context, spawnedOnWorker, spawned ) ), std::logic_error );
}





BOOST_AUTO_TEST_SUITE_END( )