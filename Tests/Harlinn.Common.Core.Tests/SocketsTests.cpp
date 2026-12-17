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
using namespace Harlinn::Common::Core::IO::Net::Sockets;

namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    constexpr auto IPv4 = AddressFamily::InterNetwork;

    // Opens a TCP listener on a loopback port chosen by the system.
    Socket MakeListener( IO::Context* context, Address& address )
    {
        Socket listener = context ? Socket( *context, IPv4, SocketType::Stream, ProtocolType::Tcp ) : Socket( IPv4, SocketType::Stream, ProtocolType::Tcp );
        listener.SetExclusiveAddressUse( true );
        listener.Bind( Address::Loopback( IPv4 ) );
        listener.Listen( );
        address = listener.LocalAddress( );
        return listener;
    }

    // Reads until the peer closes its side of the connection.
    std::string ReceiveUntilClosed( const Socket& socket )
    {
        std::string result;
        char buffer[ 512 ];
        for ( ;; )
        {
            const auto received = socket.Receive( buffer, sizeof( buffer ) );
            if ( received == 0 )
            {
                break;
            }
            result.append( buffer, received );
        }
        return result;
    }

    // Echoes everything received on a connection until the peer closes it.
    IO::Task<void> Serve( Socket connection )
    {
        auto buffer = connection.RequireContext( ).Buffers( ).Acquire( );
        for ( ;; )
        {
            auto received = co_await connection.ReceiveAsync( buffer );
            if ( !received || received.BytesTransferred == 0 )
            {
                break;
            }
            auto sent = co_await connection.SendAsync( buffer.data( ), received.BytesTransferred );
            if ( !sent )
            {
                break;
            }
        }
    }

    // Accepts connections until the listener is closed or the context stops.
    IO::Task<void> AcceptLoop( IO::Context& context, Socket& listener, std::atomic<int>& accepted, WinError& lastError )
    {
        for ( ;; )
        {
            auto result = co_await listener.AcceptAsync( );
            lastError = result.Error;
            if ( !result )
            {
                break;
            }
            accepted.fetch_add( 1 );
            context.Spawn( Serve( std::move( result.Connection ) ) );
        }
    }

    // Connects, sends a message and reads the echo.
    IO::Task<std::string> EchoClient( IO::Context& context, Address address, std::string message )
    {
        Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
        auto connected = co_await client.ConnectAsync( address );
        if ( !connected )
        {
            co_return std::string( "connect failed" );
        }
        // ConnectEx leaves the socket half-initialized until its context is updated.
        if ( !( client.RemoteAddress( ) == address ) )
        {
            co_return std::string( "wrong peer" );
        }
        auto sent = co_await client.SendAsync( message.data( ), static_cast<UInt32>( message.size( ) ) );
        if ( !sent || sent.BytesTransferred != message.size( ) )
        {
            co_return std::string( "send failed" );
        }
        std::string reply;
        char buffer[ 4096 ];
        while ( reply.size( ) < message.size( ) )
        {
            auto received = co_await client.ReceiveAsync( buffer, sizeof( buffer ) );
            if ( !received || received.BytesTransferred == 0 )
            {
                break;
            }
            reply.append( buffer, received.BytesTransferred );
        }
        co_return reply;
    }

    IO::Task<void> CountingClient( IO::Context& context, Address address, int index, std::atomic<int>& succeeded, std::atomic<int>& remaining, const EventWaitHandle& allDone )
    {
        const std::string message( 4096 + static_cast<size_t>( index ), static_cast<char>( 'a' + index % 26 ) );
        const auto reply = co_await EchoClient( context, address, message );
        if ( reply == message )
        {
            succeeded.fetch_add( 1 );
        }
        if ( remaining.fetch_sub( 1 ) == 1 )
        {
            allDone.Signal( );
        }
    }

    IO::Task<IO::IoResult> ReceiveOnce( Socket& socket )
    {
        char buffer[ 8 ];
        co_return co_await socket.ReceiveAsync( buffer, sizeof( buffer ) );
    }

    IO::Task<WinError> AcceptOnce( Socket& listener )
    {
        auto result = co_await listener.AcceptAsync( );
        co_return result.Error;
    }

    IO::Task<IO::IoResult> ConnectOnce( IO::Context& context, Address address )
    {
        Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
        co_return co_await client.ConnectAsync( address );
    }

    IO::Task<std::string> DatagramExchange( IO::Context& context )
    {
        Socket receiver( context, IPv4, SocketType::Datagram, ProtocolType::Udp );
        receiver.Bind( Address::Loopback( IPv4 ) );
        const Address receiverAddress = receiver.LocalAddress( );
        Socket sender( context, IPv4, SocketType::Datagram, ProtocolType::Udp );
        sender.Bind( Address::Loopback( IPv4 ) );

        const char message[] = "datagram";
        auto sent = co_await sender.SendToAsync( message, sizeof( message ) - 1, receiverAddress );
        if ( !sent || sent.BytesTransferred != sizeof( message ) - 1 )
        {
            co_return std::string( "send failed" );
        }
        char buffer[ 64 ];
        Address from;
        auto received = co_await receiver.ReceiveFromAsync( buffer, sizeof( buffer ), from );
        if ( !received )
        {
            co_return std::string( "receive failed" );
        }
        if ( !( from == sender.LocalAddress( ) ) )
        {
            co_return std::string( "wrong source" );
        }
        co_return std::string( buffer, received.BytesTransferred );
    }

    IO::Task<bool> DisconnectGracefully( IO::Context& context, Address address )
    {
        Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
        auto connected = co_await client.ConnectAsync( address );
        if ( !connected )
        {
            co_return false;
        }
        auto disconnected = co_await client.DisconnectAsync( );
        co_return disconnected.Succeeded( );
    }

    // State for the callback-style echo: kept alive by the handlers that reference it.
    struct CallbackSession
    {
        Socket connection;
        char buffer[ 256 ]{};
    };
}

BOOST_FIXTURE_TEST_SUITE( SocketsTests, LocalFixture )

// --run_test=SocketsTests/AddressParsingAndFormatting
BOOST_AUTO_TEST_CASE( AddressParsingAndFormatting )
{
    Address v4( L"127.0.0.1", 8080 );
    const bool v4Parsed = v4.Family( ) == AddressFamily::InterNetwork && v4.Port( ) == 8080 && v4.size( ) == sizeof( sockaddr_in );
    BOOST_TEST( v4Parsed );
    const bool v4Formatted = v4.ToString( ) == L"127.0.0.1:8080";
    BOOST_TEST( v4Formatted );
    const bool v4IsLoopback = v4 == Address::Loopback( AddressFamily::InterNetwork, 8080 );
    BOOST_TEST( v4IsLoopback );

    Address v6( WideString( L"::1" ), 443 );
    const bool v6Parsed = v6.Family( ) == AddressFamily::InterNetworkV6 && v6.Port( ) == 443 && v6.size( ) == sizeof( sockaddr_in6 );
    BOOST_TEST( v6Parsed );
    const bool v6Formatted = v6.ToString( ) == L"[::1]:443";
    BOOST_TEST( v6Formatted );
    const bool v6IsLoopback = v6 == Address::Loopback( AddressFamily::InterNetworkV6, 443 );
    BOOST_TEST( v6IsLoopback );

    auto any = Address::Any( AddressFamily::InterNetwork );
    const bool anyIsUnbound = any.Port( ) == 0 && any.ToString( ) == L"0.0.0.0" && !( any == v4 );
    BOOST_TEST( anyIsUnbound );
    any.SetPort( 9 );
    const bool portChanged = any.Port( ) == 9;
    BOOST_TEST( portChanged );

    Address empty;
    const bool emptyIsEmpty = empty.empty( ) && empty.size( ) == 0 && empty.ToString( ).empty( ) && empty.Family( ) == AddressFamily::Unspecified;
    BOOST_TEST( emptyIsEmpty );

    const auto resolved = Address::Resolve( L"localhost", 80 );
    bool resolvedToLoopback = !resolved.empty( );
    for ( const auto& address : resolved )
    {
        resolvedToLoopback = resolvedToLoopback && address.Port( ) == 80 && ( address.Family( ) == AddressFamily::InterNetwork || address.Family( ) == AddressFamily::InterNetworkV6 );
    }
    BOOST_TEST( resolvedToLoopback );
    const auto resolvedV4 = Address::Resolve( L"localhost", 80, AddressFamily::InterNetwork );
    const bool onlyV4 = !resolvedV4.empty( ) && resolvedV4.front( ) == Address::Loopback( AddressFamily::InterNetwork, 80 );
    BOOST_TEST( onlyV4 );

    BOOST_CHECK_THROW( Address( L"not-an-address", 1 ), std::system_error );
    BOOST_CHECK_THROW( Address( static_cast<const wchar_t*>( nullptr ), 1 ), std::invalid_argument );
    BOOST_CHECK_THROW( Address( static_cast<const sockaddr*>( nullptr ), 16 ), std::invalid_argument );
    BOOST_CHECK_THROW( Address::Any( AddressFamily::Unspecified ), std::invalid_argument );
    BOOST_CHECK_THROW( Address::Resolve( nullptr, 80 ), std::invalid_argument );
}

// --run_test=SocketsTests/SynchronousTcpEcho
BOOST_AUTO_TEST_CASE( SynchronousTcpEcho )
{
    Address address;
    Socket listener = MakeListener( nullptr, address );
    const bool listening = listener.IsOpen( ) && address.Port( ) != 0 && listener.Family( ) == AddressFamily::InterNetwork;
    BOOST_REQUIRE( listening );

    Thread server( [ &listener ]
    {
        Socket connection = listener.Accept( );
        char buffer[ 64 ];
        const auto received = connection.Receive( buffer, sizeof( buffer ) );
        connection.SendAll( buffer, received );
        connection.Shutdown( ShutdownFlag::Send );
    } );

    Socket client( IPv4, SocketType::Stream, ProtocolType::Tcp );
    client.SetNoDelay( true );
    client.SetReceiveTimeout( TimeSpan::FromSeconds( 10 ) );
    client.Connect( address );
    const bool peerMatches = client.RemoteAddress( ) == address;
    BOOST_TEST( peerMatches );
    const bool noDelay = client.GetOption<BOOL>( IPPROTO_TCP, TCP_NODELAY ) != FALSE;
    BOOST_TEST( noDelay );

    const std::string message( "synchronous-echo" );
    client.SendAll( message.data( ), message.size( ) );
    const auto reply = ReceiveUntilClosed( client );
    server.join( );
    const bool echoed = reply == message;
    BOOST_TEST( echoed );

    client.Close( );
    client.Close( );
    const bool closed = !client.IsOpen( ) && !client;
    BOOST_TEST( closed );
    BOOST_CHECK_THROW( client.Send( message.data( ), message.size( ) ), std::system_error );
}

// --run_test=SocketsTests/SynchronousErrorsThrow
BOOST_AUTO_TEST_CASE( SynchronousErrorsThrow )
{
    Address address;
    Socket listener = MakeListener( nullptr, address );
    Socket second( IPv4, SocketType::Stream, ProtocolType::Tcp );
    // The listener asked for exclusive use of its address.
    BOOST_CHECK_THROW( second.Bind( address ), std::system_error );

    Socket unconnected( IPv4, SocketType::Stream, ProtocolType::Tcp );
    char buffer[ 8 ];
    BOOST_CHECK_THROW( unconnected.Receive( buffer, sizeof( buffer ) ), std::system_error );
    BOOST_CHECK_THROW( unconnected.RemoteAddress( ), std::system_error );
    BOOST_CHECK_THROW( unconnected.Shutdown( ), std::system_error );
    BOOST_CHECK_THROW( unconnected.SetReceiveTimeout( TimeSpan::FromSeconds( -1 ) ), std::out_of_range );

    Socket closed;
    BOOST_CHECK_THROW( closed.Bind( address ), std::system_error );
    BOOST_CHECK_THROW( closed.Assign( INVALID_SOCKET ), std::invalid_argument );

    // The asynchronous functions need a context.
    BOOST_CHECK_THROW( unconnected.BeginReceive( buffer, sizeof( buffer ), []( IO::IoResult ) { } ), std::logic_error );
    BOOST_CHECK_THROW( IO::SyncWait( ReceiveOnce( unconnected ) ), std::logic_error );
}

// --run_test=SocketsTests/SynchronousDatagrams
BOOST_AUTO_TEST_CASE( SynchronousDatagrams )
{
    Socket receiver( IPv4, SocketType::Datagram, ProtocolType::Udp );
    receiver.Bind( Address::Loopback( IPv4 ) );
    receiver.SetReceiveTimeout( TimeSpan::FromSeconds( 10 ) );
    Socket sender( IPv4, SocketType::Datagram, ProtocolType::Udp );
    sender.Bind( Address::Loopback( IPv4 ) );

    const std::string message( "synchronous-datagram" );
    const auto sent = sender.SendTo( message.data( ), message.size( ), receiver.LocalAddress( ) );
    const bool sentAll = sent == message.size( );
    BOOST_TEST( sentAll );

    char buffer[ 64 ];
    Address from;
    const auto received = receiver.ReceiveFrom( buffer, sizeof( buffer ), from );
    const bool matches = std::string( buffer, received ) == message && from == sender.LocalAddress( );
    BOOST_TEST( matches );
}

// --run_test=SocketsTests/CoroutineTcpEcho
BOOST_AUTO_TEST_CASE( CoroutineTcpEcho )
{
    IO::Context context( 4, 4 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );
    std::atomic<int> accepted{ 0 };
    WinError lastAcceptError = WinError::None;
    context.Spawn( AcceptLoop( context, listener, accepted, lastAcceptError ) );

    // Larger than one pooled buffer, so the server loops over several receives.
    const std::string message( 40000, 'x' );
    const auto reply = IO::SyncWait( EchoClient( context, address, message ) );
    const bool echoed = reply == message;
    BOOST_TEST( echoed );

    // Closing the listener ends the accept loop with a cancelled accept.
    listener.Close( );
    context.Stop( );
    const bool acceptedOne = accepted.load( ) == 1;
    BOOST_TEST( acceptedOne );
    const bool loopEndedByCancellation = lastAcceptError == WinError::OperationAborted;
    BOOST_TEST( loopEndedByCancellation );
    const bool buffersWereReused = context.Buffers( ).Statistics( ).Retained >= 1;
    BOOST_TEST( buffersWereReused );
}

// --run_test=SocketsTests/ManyConcurrentCoroutineClients
BOOST_AUTO_TEST_CASE( ManyConcurrentCoroutineClients )
{
    constexpr int clients = 64;
    IO::Context context( 4, 4 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );
    std::atomic<int> accepted{ 0 };
    WinError lastAcceptError = WinError::None;
    context.Spawn( AcceptLoop( context, listener, accepted, lastAcceptError ) );

    std::atomic<int> succeeded{ 0 };
    std::atomic<int> remaining{ clients };
    EventWaitHandle allDone( true );
    for ( int i = 0; i < clients; ++i )
    {
        context.Spawn( CountingClient( context, address, i, succeeded, remaining, allDone ) );
    }
    const bool finished = allDone.Wait( 60000 );
    BOOST_REQUIRE( finished );
    listener.Close( );
    context.Stop( );
    const bool allEchoed = succeeded.load( ) == clients && accepted.load( ) == clients;
    BOOST_TEST( allEchoed );
    // Far fewer buffers than connections were allocated, because they were recycled.
    const auto statistics = context.Buffers( ).Statistics( );
    const bool recycled = statistics.Allocated + statistics.Reused == static_cast<UInt64>( clients ) && statistics.Allocated <= static_cast<UInt64>( clients );
    BOOST_TEST( recycled );
}

// --run_test=SocketsTests/CallbackTcpEcho
BOOST_AUTO_TEST_CASE( CallbackTcpEcho )
{
    IO::Context context( 2, 2 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );
    EventWaitHandle served( true );
    bool handlersRanOnWorkers = true;

    listener.BeginAccept( [ &context, &served, &handlersRanOnWorkers ]( IO::IoResult accepted, Socket connection )
    {
        handlersRanOnWorkers = handlersRanOnWorkers && context.IsWorkerThread( );
        if ( !accepted )
        {
            served.Signal( );
            return;
        }
        auto session = std::make_shared<CallbackSession>( );
        session->connection = std::move( connection );
        auto* state = session.get( );
        state->connection.BeginReceive( state->buffer, sizeof( state->buffer ), [ session, &context, &served, &handlersRanOnWorkers ]( IO::IoResult received )
        {
            handlersRanOnWorkers = handlersRanOnWorkers && context.IsWorkerThread( );
            if ( !received )
            {
                served.Signal( );
                return;
            }
            auto* state = session.get( );
            state->connection.BeginSend( state->buffer, received.BytesTransferred, [ session, &served ]( IO::IoResult sent )
            {
                if ( sent )
                {
                    session->connection.Shutdown( ShutdownFlag::Send );
                }
                served.Signal( );
            } );
        } );
    } );

    Socket client( IPv4, SocketType::Stream, ProtocolType::Tcp );
    client.SetReceiveTimeout( TimeSpan::FromSeconds( 10 ) );
    client.Connect( address );
    const std::string message( "callback-echo" );
    client.SendAll( message.data( ), message.size( ) );
    const auto reply = ReceiveUntilClosed( client );
    const bool echoed = reply == message;
    BOOST_TEST( echoed );
    const bool servedSignaled = served.Wait( 5000 );
    BOOST_TEST( servedSignaled );
    context.Stop( );
    BOOST_TEST( handlersRanOnWorkers );
}

// --run_test=SocketsTests/CallbackConnectAndAccept
BOOST_AUTO_TEST_CASE( CallbackConnectAndAccept )
{
    IO::Context context( 2, 2 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );

    EventWaitHandle acceptDone( true );
    EventWaitHandle connectDone( true );
    IO::IoResult acceptResult;
    IO::IoResult connectResult;
    Socket serverSide;
    listener.BeginAccept( [ &acceptResult, &serverSide, &acceptDone ]( IO::IoResult result, Socket connection )
    {
        acceptResult = result;
        serverSide = std::move( connection );
        acceptDone.Signal( );
    } );
    Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
    client.BeginConnect( address, [ &connectResult, &connectDone ]( IO::IoResult result )
    {
        connectResult = result;
        connectDone.Signal( );
    } );
    const bool completed = connectDone.Wait( 10000 ) && acceptDone.Wait( 10000 );
    BOOST_REQUIRE( completed );
    const bool connected = connectResult.Succeeded( ) && acceptResult.Succeeded( ) && serverSide.IsOpen( );
    BOOST_REQUIRE( connected );
    // Both ends were finished properly, so the usual queries and synchronous calls work.
    const bool addressesAgree = serverSide.RemoteAddress( ) == client.LocalAddress( ) && client.RemoteAddress( ) == address;
    BOOST_TEST( addressesAgree );
    const bool acceptedIsAssociated = serverSide.GetContext( ) == &context;
    BOOST_TEST( acceptedIsAssociated );

    const std::string message( "mixed" );
    client.SendAll( message.data( ), message.size( ) );
    char buffer[ 16 ];
    const auto received = serverSide.Receive( buffer, sizeof( buffer ) );
    const bool mixedSyncAndAsync = std::string( buffer, received ) == message;
    BOOST_TEST( mixedSyncAndAsync );

    // A socket can only be associated once.
    BOOST_CHECK_THROW( client.AssociateWith( context ), std::logic_error );
    context.Stop( );
}

// --run_test=SocketsTests/AsynchronousDatagramsAndDisconnect
BOOST_AUTO_TEST_CASE( AsynchronousDatagramsAndDisconnect )
{
    IO::Context context( 2, 2 );
    context.Start( );
    const auto text = IO::SyncWait( DatagramExchange( context ) );
    const bool exchanged = text == "datagram";
    BOOST_TEST( exchanged );

    Address address;
    Socket listener = MakeListener( &context, address );
    std::atomic<int> accepted{ 0 };
    WinError lastAcceptError = WinError::None;
    context.Spawn( AcceptLoop( context, listener, accepted, lastAcceptError ) );
    const bool disconnected = IO::SyncWait( DisconnectGracefully( context, address ) );
    BOOST_TEST( disconnected );
    listener.Close( );
    context.Stop( );
}

// --run_test=SocketsTests/CallbackDatagramsAndDisconnect
BOOST_AUTO_TEST_CASE( CallbackDatagramsAndDisconnect )
{
    IO::Context context( 2, 2 );
    context.Start( );
    {
        Socket receiver( context, IPv4, SocketType::Datagram, ProtocolType::Udp );
        receiver.Bind( Address::Loopback( IPv4 ) );
        Socket sender( context, IPv4, SocketType::Datagram, ProtocolType::Udp );
        sender.Bind( Address::Loopback( IPv4 ) );
        const Address receiverAddress = receiver.LocalAddress( );
        const std::string message( "callback-datagram" );

        EventWaitHandle receiveDone( false );
        EventWaitHandle sendDone( false );
        IO::IoResult receiveResult;
        IO::IoResult sendResult;
        char buffer[ 64 ]{};
        Address from;
        auto onReceive = [ &receiveResult, &receiveDone ]( IO::IoResult value )
        {
            receiveResult = value;
            receiveDone.Signal( );
        };
        receiver.BeginReceiveFrom( buffer, sizeof( buffer ), from, onReceive );
        sender.BeginSendTo( message.data( ), static_cast<UInt32>( message.size( ) ), receiverAddress, [ &sendResult, &sendDone ]( IO::IoResult value )
        {
            sendResult = value;
            sendDone.Signal( );
        } );
        const bool completed = sendDone.Wait( 5000 ) && receiveDone.Wait( 5000 );
        BOOST_REQUIRE( completed );
        const bool sent = sendResult.Succeeded( ) && sendResult.BytesTransferred == message.size( );
        BOOST_TEST( sent );
        const bool received = receiveResult.Succeeded( ) && std::string( buffer, receiveResult.BytesTransferred ) == message && from == sender.LocalAddress( );
        BOOST_TEST( received );

        // A datagram that is larger than the buffer is truncated and reported as such,
        // whether the receive was waiting for it or it was waiting for the receive.
        char truncated[ 4 ]{};
        receiver.BeginReceiveFrom( truncated, sizeof( truncated ), from, onReceive );
        sender.SendTo( message.data( ), message.size( ), receiverAddress );
        const bool pendingTruncatedDelivered = receiveDone.Wait( 5000 );
        BOOST_REQUIRE( pendingTruncatedDelivered );
        const bool pendingTruncated = receiveResult.Error == WinError::WsaMessageSize;
        BOOST_TEST( pendingTruncated );

        sender.SendTo( message.data( ), message.size( ), receiverAddress );
        bool datagramQueued = false;
        for ( int attempt = 0; attempt < 5000 && !datagramQueued; ++attempt )
        {
            datagramQueued = receiver.BytesAvailable( ) != 0;
            if ( !datagramQueued )
            {
                Sleep( 1 );
            }
        }
        BOOST_REQUIRE( datagramQueued );
        receiver.BeginReceiveFrom( truncated, sizeof( truncated ), from, onReceive );
        const bool queuedTruncatedDelivered = receiveDone.Wait( 5000 );
        BOOST_REQUIRE( queuedTruncatedDelivered );
        const bool queuedTruncated = receiveResult.Error == WinError::WsaMessageSize;
        BOOST_TEST( queuedTruncated );
    }
    {
        Address address;
        Socket listener = MakeListener( &context, address );
        Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
        client.Connect( address );
        Socket serverSide = listener.Accept( );
        serverSide.SetReceiveTimeout( TimeSpan::FromSeconds( 10 ) );

        EventWaitHandle disconnectDone( true );
        IO::IoResult disconnectResult;
        client.BeginDisconnect( false, [ &disconnectResult, &disconnectDone ]( IO::IoResult value )
        {
            disconnectResult = value;
            disconnectDone.Signal( );
        } );
        const bool delivered = disconnectDone.Wait( 5000 );
        BOOST_REQUIRE( delivered );
        const bool disconnected = disconnectResult.Succeeded( );
        BOOST_TEST( disconnected );
        char buffer[ 8 ];
        const bool peerSawEnd = serverSide.Receive( buffer, sizeof( buffer ) ) == 0;
        BOOST_TEST( peerSawEnd );
    }
    context.Stop( );
}

// --run_test=SocketsTests/CloseCancelsPendingOperations
BOOST_AUTO_TEST_CASE( CloseCancelsPendingOperations )
{
    IO::Context context( 2, 2 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );
    Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
    client.Connect( address );
    Socket serverSide = listener.Accept( );

    EventWaitHandle done( true );
    IO::IoResult result;
    char buffer[ 16 ];
    client.BeginReceive( buffer, sizeof( buffer ), [ &result, &done ]( IO::IoResult value )
    {
        result = value;
        done.Signal( );
    } );
    client.Close( );
    const bool delivered = done.Wait( 5000 );
    BOOST_REQUIRE( delivered );
    const bool cancelled = result.Cancelled( );
    BOOST_TEST( cancelled );

    // Awaiting on a closed socket completes as cancelled without suspending.
    const auto afterClose = IO::SyncWait( ReceiveOnce( client ) );
    const bool closedIsCancelled = afterClose.Cancelled( );
    BOOST_TEST( closedIsCancelled );

    // The peer of the closed socket sees an orderly end of stream.
    serverSide.SetReceiveTimeout( TimeSpan::FromSeconds( 10 ) );
    const bool peerSawClose = serverSide.Receive( buffer, sizeof( buffer ) ) == 0;
    BOOST_TEST( peerSawClose );
    context.Stop( );
}

// --run_test=SocketsTests/StopCancelsPendingOperations
BOOST_AUTO_TEST_CASE( StopCancelsPendingOperations )
{
    IO::Context context( 2, 2 );
    context.Start( );
    Address address;
    Socket listener = MakeListener( &context, address );
    Socket client( context, IPv4, SocketType::Stream, ProtocolType::Tcp );
    client.Connect( address );
    Socket serverSide = listener.Accept( );

    IO::IoResult acceptResult;
    IO::IoResult receiveResult;
    bool acceptDelivered = false;
    bool receiveDelivered = false;
    bool acceptedSocketOpen = true;
    char buffer[ 16 ];
    listener.BeginAccept( [ &acceptResult, &acceptDelivered, &acceptedSocketOpen ]( IO::IoResult value, Socket connection )
    {
        acceptResult = value;
        acceptedSocketOpen = connection.IsOpen( );
        acceptDelivered = true;
    } );
    serverSide.BeginReceive( buffer, sizeof( buffer ), [ &receiveResult, &receiveDelivered ]( IO::IoResult value )
    {
        receiveResult = value;
        receiveDelivered = true;
    } );

    // Neither operation can complete by itself. Stop cancels both and delivers them before returning.
    context.Stop( );
    const bool bothDelivered = acceptDelivered && receiveDelivered;
    BOOST_REQUIRE( bothDelivered );
    const bool bothCancelled = acceptResult.Cancelled( ) && receiveResult.Cancelled( ) && !acceptedSocketOpen;
    BOOST_TEST( bothCancelled );

    // The sockets themselves stay open and usable synchronously.
    const std::string message( "after-stop" );
    client.SendAll( message.data( ), message.size( ) );
    const auto received = serverSide.Receive( buffer, sizeof( buffer ) );
    const bool stillUsable = std::string( buffer, received ) == message;
    BOOST_TEST( stillUsable );

    // New asynchronous work is refused.
    BOOST_CHECK_THROW( listener.BeginAccept( []( IO::IoResult, Socket ) { } ), std::logic_error );
    const bool awaitableAcceptCancelled = IO::SyncWait( AcceptOnce( listener ) ) == WinError::OperationAborted;
    BOOST_TEST( awaitableAcceptCancelled );
    const bool awaitableReceiveCancelled = IO::SyncWait( ReceiveOnce( serverSide ) ).Cancelled( );
    BOOST_TEST( awaitableReceiveCancelled );
}

// --run_test=SocketsTests/ConnectToClosedPortIsRefused
BOOST_AUTO_TEST_CASE( ConnectToClosedPortIsRefused )
{
    Address unused;
    {
        // Find a port that nothing is listening on.
        Socket probe( IPv4, SocketType::Stream, ProtocolType::Tcp );
        probe.Bind( Address::Loopback( IPv4 ) );
        unused = probe.LocalAddress( );
    }
    IO::Context context( 2, 2 );
    context.Start( );
    const auto result = IO::SyncWait( ConnectOnce( context, unused ) );
    // The completion port reports ERROR_CONNECTION_REFUSED, which is mapped to the Winsock code.
    const bool refused = result.Error == WinError::WsaConnectionRefused;
    BOOST_TEST( refused );
    context.Stop( );
}

// --run_test=SocketsTests/MoveTransfersOwnershipAndAssociation
BOOST_AUTO_TEST_CASE( MoveTransfersOwnershipAndAssociation )
{
    IO::Context context( 2, 2 );
    context.Start( );
    Socket original( context, IPv4, SocketType::Datagram, ProtocolType::Udp );
    const SOCKET native = original.Handle( );
    Socket moved( std::move( original ) );
    const bool constructed = moved.Handle( ) == native && moved.GetContext( ) == &context && !original.IsOpen( ) && original.GetContext( ) == nullptr;
    BOOST_TEST( constructed );

    Socket assigned( IPv4, SocketType::Stream, ProtocolType::Tcp );
    assigned = std::move( moved );
    const bool wasAssigned = assigned.Handle( ) == native && assigned.GetContext( ) == &context && assigned.Type( ) == SocketType::Datagram && !moved.IsOpen( );
    BOOST_TEST( wasAssigned );

    const SOCKET released = assigned.Release( );
    const bool wasReleased = released == native && !assigned.IsOpen( ) && assigned.GetContext( ) == nullptr;
    BOOST_TEST( wasReleased );
    Socket adopted;
    adopted.Assign( released );
    const bool adoptedDescribesSocket = adopted.Handle( ) == native && adopted.Family( ) == AddressFamily::InterNetwork && adopted.Type( ) == SocketType::Datagram && adopted.Protocol( ) == ProtocolType::Udp;
    BOOST_TEST( adoptedDescribesSocket );
    context.Stop( );
}

BOOST_AUTO_TEST_SUITE_END( )
