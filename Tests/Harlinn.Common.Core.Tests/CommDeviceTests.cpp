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
        LocalFixture( )
        {
        }
        ~LocalFixture( )
        {
        }
    };

    struct CloseTestHandle
    {
        void operator()( void* handle ) const noexcept
        {
            if ( handle && handle != INVALID_HANDLE_VALUE ) CloseHandle( handle );
        }
    };
    using TestHandle = std::unique_ptr<void, CloseTestHandle>;
}

BOOST_FIXTURE_TEST_SUITE( SerialPortTests, LocalFixture )

BOOST_AUTO_TEST_CASE( DeviceControlBlockAndConfiguration )
{
    IO::DeviceControlBlock control;
    const bool initialized = control.data( )->DCBlength == sizeof( DCB ) && control.BaudRate( ) == 0 && control.Binary( );
    BOOST_TEST( initialized );
    IO::CommConfig config;
    const bool nativeInitialized = config.data( )->dwSize == sizeof( COMMCONFIG ) && config.data( )->dcb.DCBlength == sizeof( DCB );
    BOOST_TEST( nativeInitialized );
    control.SetBaudRate( 115200 );
    control.SetParityEnabled( );
    config.SetDeviceControlBlock( control );
    auto copy = config.DeviceControlBlock( );
    copy.SetBaudRate( 9600 );
    const bool independentCopy = config.data( )->dcb.BaudRate == 115200 && copy.BaudRate( ) == 9600 && copy.ParityEnabled( );
    BOOST_TEST( independentCopy );
    config.resize( sizeof( COMMCONFIG ) + 13 );
    const bool preserved = config.size( ) == sizeof( COMMCONFIG ) + 13 && config.data( )->dwSize == config.size( ) && config.DeviceControlBlock( ).BaudRate( ) == 115200;
    BOOST_TEST( preserved );
    BOOST_CHECK_THROW( config.resize( sizeof( COMMCONFIG ) - 1 ), std::invalid_argument );
    const bool unchanged = config.size( ) == sizeof( COMMCONFIG ) + 13;
    BOOST_TEST( unchanged );
    IO::SerialPort highPort( 0xffffffffu );
    auto name = highPort.Name( );
    const bool nameCorrect = std::wstring_view( name.data( ), name.size( ) ) == L"COM4294967295";
    BOOST_TEST( nameCorrect );
}

BOOST_AUTO_TEST_CASE( AsyncReadReportsBrokenPipeAndValidatesRequests )
{
    wchar_t name[128];
    swprintf_s( name, L"\\\\.\\pipe\\HccCommTest-%lu-%llu", GetCurrentProcessId( ), GetTickCount64( ) );
    TestHandle server( CreateNamedPipeW( name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1024, 1024, 0, nullptr ) );
    BOOST_REQUIRE( server.get( ) != INVALID_HANDLE_VALUE );
    TestHandle client( CreateFileW( name, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr ) );
    BOOST_REQUIRE( client.get( ) != INVALID_HANDLE_VALUE );
    IO::CommDeviceStream stream( server.release( ) );
    Harlinn::Common::Byte buffer = 0;
    IO::ReadCommDeviceRequest request( stream, &buffer, 1 );
    IO::ReadCommDeviceRequest foreign( client.get( ), &buffer, 1 );
    IO::ReadCommDeviceRequest nullBuffer( stream, nullptr, 1 );
    IO::ReadCommDeviceRequest noCompletion( stream.Handle( ), reinterpret_cast<HANDLE>( 1 ), false, &buffer, 1 );
    IO::WriteCommDeviceRequest nullWriteBuffer( stream, nullptr, 1 );
    IO::WaitEventCommDeviceRequest nullMask( stream, nullptr );
    EventWaitHandle done( true );
    DWORD error = ERROR_SUCCESS;
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<IO::CommDeviceDispatcher>( context, stream );
    context->Add( handler );
    handler->OnReadCompleted.connect( [&done, &error]( const IO::CommDeviceDispatcher&, IO::ReadCommDeviceRequest* completed )
    {
        error = completed->CompletionError( );
        done.Signal( );
    } );
    context->Start( );
    BOOST_CHECK_THROW( handler->BeginAsyncRead( nullptr ), std::invalid_argument );
    BOOST_CHECK_THROW( handler->BeginAsyncRead( &foreign ), std::invalid_argument );
    BOOST_CHECK_THROW( handler->BeginAsyncRead( &nullBuffer ), std::invalid_argument );
    BOOST_CHECK_THROW( handler->BeginAsyncRead( &noCompletion ), std::invalid_argument );
    BOOST_CHECK_THROW( handler->BeginAsyncWrite( &nullWriteBuffer ), std::invalid_argument );
    BOOST_CHECK_THROW( handler->BeginAsyncWait( &nullMask ), std::invalid_argument );
    BOOST_CHECK_THROW( stream.WaitEvent( nullptr ), std::invalid_argument );
    const bool queued = !handler->BeginAsyncRead( &request );
    BOOST_TEST( queued );
    client.reset( );
    const bool signaled = done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    const bool failedAsExpected = error == ERROR_BROKEN_PIPE;
    BOOST_TEST( failedAsExpected );
    context->Stop( );
}

BOOST_AUTO_TEST_CASE( AsyncReadDeliversSuccessfulCompletionOnce )
{
    wchar_t name[128];
    swprintf_s( name, L"\\\\.\\pipe\\HccCommSuccess-%lu-%llu", GetCurrentProcessId( ), GetTickCount64( ) );
    TestHandle server( CreateNamedPipeW( name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1024, 1024, 0, nullptr ) );
    BOOST_REQUIRE( server.get( ) != INVALID_HANDLE_VALUE );
    TestHandle client( CreateFileW( name, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr ) );
    BOOST_REQUIRE( client.get( ) != INVALID_HANDLE_VALUE );
    IO::CommDeviceStream stream( server.release( ) );
    Harlinn::Common::Byte buffer = 0;
    IO::ReadCommDeviceRequest request( stream, &buffer, 1 );
    EventWaitHandle done( true );
    int callbacks = 0;
    DWORD error = ERROR_INVALID_DATA;
    auto context = std::make_shared<IO::Context>( 1, 1 );
    auto handler = std::make_shared<IO::CommDeviceDispatcher>( context, stream );
    context->Add( handler );
    handler->OnReadCompleted.connect( [&done, &callbacks, &error]( const IO::CommDeviceDispatcher&, IO::ReadCommDeviceRequest* completed )
    {
        ++callbacks;
        error = completed->CompletionError( );
        done.Signal( );
    } );
    const char value = 'A';
    DWORD written = 0;
    const bool sent = WriteFile( client.get( ), &value, 1, &written, nullptr ) != FALSE && written == 1;
    BOOST_REQUIRE( sent );
    context->Start( );
    const bool queued = !handler->BeginAsyncRead( &request );
    BOOST_TEST( queued );
    const bool signaled = done.Wait( 5000 );
    BOOST_REQUIRE( signaled );
    context->Stop( );
    const bool correct = callbacks == 1 && error == ERROR_SUCCESS && buffer == 'A' && request.NumberOfBytesTransferred( ) == 1;
    BOOST_TEST( correct );
}

// --run_test=SerialPortTests/SerialPortsTest1
BOOST_AUTO_TEST_CASE( SerialPortsTest1 )
{
    IO::SerialPorts serialPorts;

    for ( const auto& serialPort : serialPorts )
    {
        std::wcout << serialPort.Name( ) << std::endl;
        auto commConfig = serialPort.DefaultConfig( );
        auto configData = commConfig.data( );
        if ( configData )
        {
            std::wcout << L"Found config data" << std::endl;
        }
    }
}


BOOST_AUTO_TEST_SUITE_END( )