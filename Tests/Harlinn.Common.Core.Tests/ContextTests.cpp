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





BOOST_AUTO_TEST_SUITE_END( )