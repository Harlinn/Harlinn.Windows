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

// TcpChatClient: a console based, asynchronous client for TcpChatServer.
//
//   TcpChatClient [host [port [name]]]
//
// Type a line and press Enter to send it to the other users. /help lists the
// commands of the server, and /quit leaves the chat. The protocol is described
// in TcpChat.h.
//
// How it works:
//
//   - One IO::Context provides the thread pool that completes the socket I/O.
//   - Connect is a coroutine that tries the addresses of the host in turn.
//   - ReceiveLoop is a coroutine that the context runs for as long as the
//     connection lasts. It prints every line the server sends.
//   - The main thread reads the console, because console input cannot be read
//     asynchronously, and sends each line with the SendLine coroutine. It waits
//     for a line to be sent before reading the next one, so there is never more
//     than one send in progress, while the receive runs at the same time.

#include <HCCApplication.h>
#include <HCCSockets.h>
#include "../TcpChat.h"
#include <atomic>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::IO::Net::Sockets;
using namespace TcpChat;

namespace
{
    // What the main thread shares with ReceiveLoop. The coroutine holds a
    // shared_ptr to it, so it stays valid for as long as the coroutine runs.
    struct Connection
    {
        Socket socket;
        // Set by the main thread when the user leaves, so that the end of the
        // connection is not reported as a failure.
        std::atomic<bool> leaving{ false };
        // Signaled by ReceiveLoop when the connection has ended.
        EventWaitHandle disconnected{ true };
    };

    // Connects to the first address that accepts the connection.
    IO::Task<Socket> Connect( IO::Context& context, std::vector<Address> addresses )
    {
        WinError error = WinError::WsaHostUnreachable;
        for ( const auto& address : addresses )
        {
            Socket socket( context, address.Family( ), SocketType::Stream, ProtocolType::Tcp );
            const auto connected = co_await socket.ConnectAsync( address );
            if ( connected )
            {
                socket.SetNoDelay( true );
                co_return std::move( socket );
            }
            error = connected.Error;
        }
        ThrowSocketError( error );
        co_return Socket( );
    }

    // Prints what the server sends until the connection ends.
    IO::Task<void> ReceiveLoop( std::shared_ptr<Connection> connection )
    {
        const Socket& socket = connection->socket;
        auto buffer = socket.RequireContext( ).Buffers( ).Acquire( );
        LineBuffer lines;
        AnsiString line;
        for ( ;; )
        {
            const auto received = co_await socket.ReceiveAsync( buffer );
            if ( !received || received.BytesTransferred == 0 )
            {
                // The server closed the connection, the connection failed, or the context is stopping.
                break;
            }
            lines.Append( buffer.data( ), received.BytesTransferred );
            while ( lines.TryGetLine( line ) )
            {
                WriteLine( FromUtf8( line ) );
            }
            if ( lines.PendingSize( ) > MaxLineLength )
            {
                WriteLine( L"* The server sent a line that is too long" );
                break;
            }
        }
        if ( !connection->leaving )
        {
            // The main thread is waiting for the console, and that wait cannot be interrupted.
            WriteLine( L"* The connection to the server was lost. Press Enter to exit" );
        }
        connection->disconnected.Signal( );
    }

    // Sends one line of text. Returns false when the connection has failed.
    IO::Task<bool> SendLine( const Socket& socket, AnsiString line )
    {
        line += '\n';
        size_t offset = 0;
        while ( offset < line.size( ) )
        {
            const auto sent = co_await socket.SendAsync( line.c_str( ) + offset, static_cast<UInt32>( line.size( ) - offset ) );
            if ( !sent || sent.BytesTransferred == 0 )
            {
                co_return false;
            }
            offset += sent.BytesTransferred;
        }
        co_return true;
    }

    UInt16 ParsePort( const wchar_t* text )
    {
        wchar_t* end = nullptr;
        const auto value = wcstoul( text, &end, 10 );
        if ( end == text || *end != L'\0' || value == 0 || value > 65535 )
        {
            throw std::invalid_argument( "The port must be a number from 1 to 65535" );
        }
        return static_cast<UInt16>( value );
    }
}

int wmain( int argc, wchar_t* argv[] )
{
    auto options = std::make_shared<ApplicationOptions>( );
    options->Load( );
    auto application = std::make_shared<Application>( options );
    application->Start( );

    int exitCode = 0;
    try
    {
        const wchar_t* host = argc > 1 ? argv[ 1 ] : L"localhost";
        const UInt16 port = argc > 2 ? ParsePort( argv[ 2 ] ) : DefaultPort;

        // A client has one connection, so two threads are plenty.
        IO::Context context( 2, 2 );
        context.Start( );

        // SyncWait starts a coroutine and blocks this thread until it has finished.
        auto connection = std::make_shared<Connection>( );
        connection->socket = IO::SyncWait( Connect( context, Address::Resolve( host, port ) ) );
        const Socket& socket = connection->socket;
        WriteLine( Format( L"* Connected to {}. Type /help to list the commands, and /quit to leave", socket.RemoteAddress( ).ToString( ) ) );

        // Spawn starts a coroutine on the thread pool and lets it run on its own.
        context.Spawn( ReceiveLoop( connection ) );

        bool connected = true;
        if ( argc > 3 )
        {
            connected = IO::SyncWait( SendLine( socket, "/nick " + ToUtf8( argv[ 3 ] ) ) );
        }

        WideString text;
        while ( connected && !connection->leaving && ReadLine( text ) )
        {
            if ( connection->disconnected.TryWait( ) )
            {
                break;
            }
            text.Trim( );
            const AnsiString line = ToUtf8( text );
            if ( line.empty( ) )
            {
                continue;
            }
            if ( line.size( ) > MaxLineLength )
            {
                WriteLine( Format( L"* A line can be at most {} bytes long", MaxLineLength ) );
                continue;
            }
            connection->leaving = line == "/quit";
            connected = IO::SyncWait( SendLine( socket, line ) );
        }

        if ( connected && !connection->leaving && !connection->disconnected.TryWait( ) )
        {
            // The input ended without a /quit. Ask the server to close the connection.
            connection->leaving = true;
            connected = IO::SyncWait( SendLine( socket, "/quit" ) );
        }

        // The server answers /quit by sending what it still has for this client and
        // then closing the connection, which ends ReceiveLoop.
        connection->leaving = true;
        connection->disconnected.Wait( TimeSpan::FromSeconds( 5 ) );

        // Stop cancels the receive if it is still pending, and returns when every
        // coroutine that was waiting for I/O has been resumed.
        context.Stop( );
    }
    catch ( const Exception& exception )
    {
        WriteLine( Format( L"Error: {}", exception.Message( ) ) );
        exitCode = 1;
    }
    catch ( const std::exception& exception )
    {
        WriteLine( Format( L"Error: {}", ToWideString( exception.what( ) ) ) );
        exitCode = 1;
    }

    application->Stop( );
    return exitCode;
}
