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

    class CustomProcessStream : public IO::SystemStream<CustomProcessStream>
    {
    public:
        using Base = IO::SystemStream<CustomProcessStream>;
        using Base::Base;
    };
}

BOOST_FIXTURE_TEST_SUITE( ProcessTests, LocalFixture )

// --run_test=ProcessTests/ProcessCmdDirTest1
BOOST_AUTO_TEST_CASE( ProcessCmdDirTest1 )
{
    ProcessOptions processOptions( L"C:\\Windows\\System32\\cmd.exe", L"/c time /t" );
    Process process( processOptions );
    process.Wait( );
    auto exitcode = process.ExitCode( );
    BOOST_CHECK( exitcode == 0 );
}

BOOST_AUTO_TEST_CASE( ProcessExitSignalAndExitCode )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c exit 23" );
    Process process( options );
    unsigned int exitNotifications = 0;
    auto connection = process.Exited.Connect( [&]( Process& ) { ++exitNotifications; } );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    BOOST_TEST( process.HasExited( ) );
    BOOST_TEST( process.ExitCode( ) == 23u );
    BOOST_TEST( exitNotifications == 1u );
    BOOST_TEST( process.WaitForExit( 0 ) );
    BOOST_TEST( exitNotifications == 1u );
    BOOST_TEST( connection.IsConnected( ) );
}

BOOST_AUTO_TEST_CASE( ProcessRedirectedStandardOutput )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c echo redirected-output" );
    options.SetRedirectStandardOutput( );
    Process process( options );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    char buffer[128]{};
    const auto count = process.StandardOutput( ).Read( buffer, sizeof( buffer ) );
    BOOST_TEST( count > 0 );
    const std::string output( buffer, static_cast<size_t>( count ) );
    BOOST_TEST( output.find( "redirected-output" ) != std::string::npos );
}

BOOST_AUTO_TEST_CASE( ProcessRedirectedStandardInputAndOutput )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c findstr ." );
    options.SetRedirectStandardInput( );
    options.SetRedirectStandardOutput( );
    Process process( options );
    const char input[] = "process-stdin-probe\r\n";
    const auto written = process.StandardInput( ).Write( input, sizeof( input ) - 1 );
    BOOST_TEST( written == static_cast<long long>( sizeof( input ) - 1 ) );
    auto inputHandle = process.StandardInput( ).DetachHandle( );
    BOOST_REQUIRE( CloseHandle( inputHandle ) != 0 );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    char buffer[128]{};
    const auto count = process.StandardOutput( ).Read( buffer, sizeof( buffer ) );
    BOOST_TEST( count > 0 );
    const std::string output( buffer, static_cast<size_t>( count ) );
    BOOST_TEST( output.find( "process-stdin-probe" ) != std::string::npos );
}

BOOST_AUTO_TEST_CASE( ProcessTypedStandardOutputView )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c echo typed-stream-output" );
    options.SetRedirectStandardOutput( );
    Process process( options );
    auto output = process.StandardOutput<IO::Pipe>( );
    const bool outputBorrowsProcessHandle = output.Handle( ) == process.StandardOutput( ).Handle( );
    BOOST_TEST( outputBorrowsProcessHandle );
    auto clonedOutput = output.Clone( );
    const bool cloneOwnsDistinctHandle = clonedOutput.Handle( ) != output.Handle( );
    BOOST_TEST( cloneOwnsDistinctHandle );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    char buffer[128]{};
    const auto count = output.Read( buffer, sizeof( buffer ) );
    BOOST_TEST( count > 0 );
    const std::string text( buffer, static_cast<size_t>( count ) );
    BOOST_TEST( text.find( "typed-stream-output" ) != std::string::npos );
}

BOOST_AUTO_TEST_CASE( ProcessAsyncStandardOutputAndError )
{
    auto context = std::make_shared<IO::Context>( 2, 2 );
    context->Start( );

    ProcessOptions outputOptions( L"C:\\Windows\\System32\\cmd.exe", L"/d /c echo async-stdout" );
    outputOptions.SetRedirectStandardOutput( );
    Process outputProcess( outputOptions );
    EventWaitHandle outputDone( true );
    ProcessIOResult outputResult;
    auto outputBuffer = std::make_shared<std::vector<Harlinn::Common::Byte>>( 128 );
    outputProcess.AsyncReadStandardOutput( context, outputBuffer, [&outputDone, &outputResult]( ProcessIOResult result )
    {
        outputResult = std::move( result );
        outputDone.Signal( );
    } );
    const bool outputCompleted = outputDone.Wait( 5000 );
    BOOST_REQUIRE( outputCompleted );
    const bool outputSucceeded = outputResult.Succeeded( ) && outputResult.BytesTransferred > 0;
    BOOST_TEST( outputSucceeded );
    const std::string outputText( reinterpret_cast<const char*>( outputResult.Buffer->data( ) ), outputResult.BytesTransferred );
    BOOST_TEST( outputText.find( "async-stdout" ) != std::string::npos );
    const bool outputExited = outputProcess.WaitForExit( 5000 );
    BOOST_TEST( outputExited );

    EventWaitHandle outputEndDone( true );
    ProcessIOResult outputEndResult;
    outputProcess.AsyncReadStandardOutput( context, std::make_shared<std::vector<Harlinn::Common::Byte>>( 16 ), [&outputEndDone, &outputEndResult]( ProcessIOResult result )
    {
        outputEndResult = std::move( result );
        outputEndDone.Signal( );
    } );
    const bool outputEndCompleted = outputEndDone.Wait( 5000 );
    BOOST_REQUIRE( outputEndCompleted );
    const bool outputEndOfStream = outputEndResult.EndOfStream( );
    BOOST_TEST( outputEndOfStream );

    ProcessOptions errorOptions( L"C:\\Windows\\System32\\cmd.exe", L"/d /c echo async-stderr 1>&2" );
    errorOptions.SetRedirectStandardError( );
    Process errorProcess( errorOptions );
    EventWaitHandle errorDone( true );
    ProcessIOResult errorResult;
    auto errorBuffer = std::make_shared<std::vector<Harlinn::Common::Byte>>( 128 );
    errorProcess.AsyncReadStandardError( context, errorBuffer, [&errorDone, &errorResult]( ProcessIOResult result )
    {
        errorResult = std::move( result );
        errorDone.Signal( );
    } );
    const bool errorCompleted = errorDone.Wait( 5000 );
    BOOST_REQUIRE( errorCompleted );
    const bool errorSucceeded = errorResult.Succeeded( ) && errorResult.BytesTransferred > 0;
    BOOST_TEST( errorSucceeded );
    const std::string errorText( reinterpret_cast<const char*>( errorResult.Buffer->data( ) ), errorResult.BytesTransferred );
    BOOST_TEST( errorText.find( "async-stderr" ) != std::string::npos );
    const bool errorExited = errorProcess.WaitForExit( 5000 );
    BOOST_TEST( errorExited );
    context->Stop( );
}

BOOST_AUTO_TEST_CASE( ProcessAsyncStandardInput )
{
    auto context = std::make_shared<IO::Context>( 2, 2 );
    context->Start( );

    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c findstr ." );
    options.SetRedirectStandardInput( );
    options.SetRedirectStandardOutput( );
    Process process( options );

    EventWaitHandle readDone( true );
    EventWaitHandle writeDone( true );
    ProcessIOResult readResult;
    ProcessIOResult writeResult;
    auto readBuffer = std::make_shared<std::vector<Harlinn::Common::Byte>>( 128 );
    const std::string inputText( "async-stdin\\r\\n" );
    auto writeBuffer = std::make_shared<std::vector<Harlinn::Common::Byte>>( inputText.begin( ), inputText.end( ) );

    process.AsyncReadStandardOutput( context, readBuffer, [&readDone, &readResult]( ProcessIOResult result )
    {
        readResult = std::move( result );
        readDone.Signal( );
    } );
    process.AsyncWriteStandardInput( context, writeBuffer, [&writeDone, &writeResult]( ProcessIOResult result )
    {
        writeResult = std::move( result );
        writeDone.Signal( );
    } );

    const bool writeCompleted = writeDone.Wait( 5000 );
    BOOST_REQUIRE( writeCompleted );
    const bool writeSucceeded = writeResult.Succeeded( ) && writeResult.BytesTransferred == writeResult.BytesRequested;
    BOOST_TEST( writeSucceeded );
    auto inputHandle = process.StandardInput( ).DetachHandle( );
    BOOST_REQUIRE( CloseHandle( inputHandle ) != 0 );

    const bool readCompleted = readDone.Wait( 5000 );
    BOOST_REQUIRE( readCompleted );
    const bool readSucceeded = readResult.Succeeded( ) && readResult.BytesTransferred > 0;
    BOOST_TEST( readSucceeded );
    const std::string outputText( reinterpret_cast<const char*>( readResult.Buffer->data( ) ), readResult.BytesTransferred );
    BOOST_TEST( outputText.find( "async-stdin" ) != std::string::npos );
    const bool exited = process.WaitForExit( 5000 );
    BOOST_TEST( exited );
    context->Stop( );
}

BOOST_AUTO_TEST_CASE( ProcessStreamBindingSignatures )
{
    static_assert( requires( ProcessOptions& options, IO::FileStream& stream ) { options.SetStandardInput( stream ); options.SetStandardOutput( stream ); options.SetStandardError( stream ); } );
    static_assert( requires( ProcessOptions& options, IO::Pipe& stream ) { options.SetStandardInput( stream ); options.SetStandardOutput( stream ); options.SetStandardError( stream ); } );
    static_assert( requires( ProcessOptions& options, CustomProcessStream& stream ) { options.SetStandardInput( stream ); options.SetStandardOutput( stream ); options.SetStandardError( stream ); } );
    static_assert( requires( Process& process ) { process.StandardInput<IO::Pipe>( ); process.StandardOutput<IO::Pipe>( ); process.StandardError<IO::Pipe>( ); } );
    static_assert( requires( Process& process ) { process.StandardInput<CustomProcessStream>( ); process.StandardOutput<CustomProcessStream>( ); process.StandardError<CustomProcessStream>( ); } );
    const bool signaturesCompile = true;
    BOOST_TEST( signaturesCompile );
}

BOOST_AUTO_TEST_CASE( ProcessWaitTimeoutAndMove )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c ping -n 3 127.0.0.1 >nul" );
    Process original( options );
    const auto processId = original.ProcessId( );
    Process process( std::move( original ) );
    BOOST_TEST( original.ProcessId( ) == 0u );
    BOOST_TEST( process.ProcessId( ) == processId );
    const bool exitedImmediately = process.WaitForExit( 50 );
    BOOST_TEST( !exitedImmediately );
    const bool exited = process.WaitForExit( 5000 );
    BOOST_TEST( exited );
}

BOOST_AUTO_TEST_CASE( ProcessStructuredArguments )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"" );
    options.SetArguments( { L"/d", L"/c", L"echo", L"", L"argument with spaces" } );
    options.SetRedirectStandardOutput( );
    Process process( options );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    BOOST_TEST( process.ExitCode( ) == 0u );
    char buffer[128]{};
    const auto count = process.StandardOutput( ).Read( buffer, sizeof( buffer ) );
    BOOST_TEST( count > 0 );
    const std::string output( buffer, static_cast<size_t>( count ) );
    BOOST_TEST( output.find( "argument with spaces" ) != std::string::npos );
}

BOOST_AUTO_TEST_CASE( ProcessEnvironmentAndStandardError )
{
    ProcessOptions options( L"C:\\Windows\\System32\\cmd.exe", L"/d /c echo %HARLINN_PROCESS_TEST% 1>&2" );
    options.SetEnvironmentVariable( L"HARLINN_PROCESS_TEST", L"environment-probe" );
    options.SetRedirectStandardError( );
    Process process( options );
    const bool exited = process.WaitForExit( 10000 );
    BOOST_TEST( exited );
    char buffer[128]{};
    const auto count = process.StandardError( ).Read( buffer, sizeof( buffer ) );
    BOOST_TEST( count > 0 );
    const std::string output( buffer, static_cast<size_t>( count ) );
    BOOST_TEST( output.find( "environment-probe" ) != std::string::npos );
}

BOOST_AUTO_TEST_CASE( ProcessAttachAndInspect )
{
    Process process( GetCurrentProcessId( ), ProcessAccessRights::ReadLimitedInformation | ProcessAccessRights::Synchronize );
    BOOST_TEST( process.ProcessId( ) == GetCurrentProcessId( ) );
    BOOST_TEST( !process.HasExited( ) );
    BOOST_TEST( !process.ProcessName( ).empty( ) );
    BOOST_TEST( !process.ThreadIds( ).empty( ) );
    BOOST_TEST( !process.ModuleFilenames( ).empty( ) );
    BOOST_TEST( process.MemoryInfo( ).WorkingSetSize > 0u );
    BOOST_TEST( process.TotalProcessorTime( ).Ticks( ) >= 0 );
    BOOST_TEST( process.GetProcessesByName( process.ProcessName( ) ).size( ) >= 1u );
}

BOOST_AUTO_TEST_CASE( ProcessCloseDoesNotTerminateProcess )
{
    Process process( GetCurrentProcessId( ) );
    process.Close( );
    process.Close( );
    BOOST_TEST( process.ProcessId( ) == 0u );
    BOOST_TEST( GetCurrentProcessId( ) != 0u );
    BOOST_CHECK_THROW( process.HasExited( ), InvalidOperationException );
}


BOOST_AUTO_TEST_SUITE_END( )
