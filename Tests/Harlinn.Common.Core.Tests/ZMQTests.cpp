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
#include "HCCZMQ.h"


using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::ZeroMq;

namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    class TestNotificationServer : public ZMQNotificationServer
    {
    public:
        EventWaitHandle beforeSend{ true };
        bool failBeforeSend = false;

        explicit TestNotificationServer( ZeroMq::Context& context )
            : ZMQNotificationServer( context, L"Notifications", "inproc://zmq-notification-main", "inproc://zmq-notification-control" )
        {
        }

    protected:
        void DoBeforeSendNotification( Socket&, const std::shared_ptr<ZMQNotificationClientEndPoint>&, const std::shared_ptr<ZMQNotification>& ) override
        {
            beforeSend.Signal( );
            if ( failBeforeSend )
            {
                throw std::runtime_error( "notification failure" );
            }
        }
    };
}

BOOST_FIXTURE_TEST_SUITE( ZMQTests, LocalFixture )



// --run_test=ZMQTests/ServerStartStopTest1
BOOST_AUTO_TEST_CASE( ServerStartStopTest1 )
{
    Context context;
    ZMQServer server( context, L"TestServer", "inproc://server-main", "inproc://server-control" );
    server.Start( );
    server.Stop( );
}

// --run_test=ZMQTests/NotificationClientServerTest1
BOOST_AUTO_TEST_CASE( NotificationClientServerTest1 )
{
    WideString receivedOnServer;
    WideString receivedOnClient1;
    WideString receivedOnClient2;
    EventWaitHandle eventWaitHandle1( true );
    EventWaitHandle eventWaitHandle2( true );
    Context context;
    ZMQNotificationServer server( context, L"TestServer", "inproc://notification-server", "inproc://notification-server-control" );
    ZMQNotificationClient client1( context, L"TestClient1", "inproc://notification-server", "inproc://notification-client1", "inproc://notification-control1" );
    ZMQNotificationClient client2( context, L"TestClient2", "inproc://notification-server", "inproc://notification-client2", "inproc://notification-control2" );

    server.OnProcess.connect( [&receivedOnServer]( ZMQServer* sender, IO::MemoryStream& request, IO::MemoryStream&, IO::MemoryStream& )
        {
            IO::BinaryReader<IO::MemoryStream> reader( request );
            receivedOnServer = reader.Read<WideString>( );
            auto notification = std::make_shared<ZMQNotificationMemoryStream>( );
            IO::BinaryWriter<ZMQNotificationMemoryStream> writer( *notification );
            writer.Write( receivedOnServer );
            static_cast<ZMQNotificationServer*>( sender )->Publish( notification );
        } );
    client1.OnProcess.connect( [&receivedOnClient1, &eventWaitHandle1]( ZMQServer*, IO::MemoryStream& request, IO::MemoryStream&, IO::MemoryStream& )
        {
            IO::BinaryReader<IO::MemoryStream> reader( request );
            receivedOnClient1 = reader.Read<WideString>( );
            eventWaitHandle1.Signal( );
        } );
    client2.OnProcess.connect( [&receivedOnClient2, &eventWaitHandle2]( ZMQServer*, IO::MemoryStream& request, IO::MemoryStream&, IO::MemoryStream& )
        {
            IO::BinaryReader<IO::MemoryStream> reader( request );
            receivedOnClient2 = reader.Read<WideString>( );
            eventWaitHandle2.Signal( );
        } );

    server.Start( );
    client1.Start( );
    client2.Start( );
    client1.ClientSocket( ).set( zmq::sockopt::rcvtimeo, 2000 );
    client1.Connect( );
    client2.Connect( );
    BOOST_CHECK( server.AddClient( AnsiString( "inproc://notification-client1" ) ) );
    BOOST_CHECK( server.AddClient( AnsiString( "inproc://notification-client2" ) ) );

    ZMQWriteStream stream( client1.ClientSocket( ) );
    IO::BinaryWriter<ZMQWriteStream> writer( stream );
    const WideString text{ L"Message" };
    writer.Write( text );
    stream.Flush( );
    Message reply;
    BOOST_CHECK( client1.Receive( reply ).has_value( ) );
    BOOST_CHECK( eventWaitHandle1.Wait( 2000 ) );
    BOOST_CHECK( eventWaitHandle2.Wait( 2000 ) );

    client2.Disconnect( );
    client1.Disconnect( );
    server.Stop( );
    client2.Stop( );
    client1.Stop( );
    BOOST_CHECK( receivedOnServer == text );
    BOOST_CHECK( receivedOnClient1 == text );
    BOOST_CHECK( receivedOnClient2 == text );
}

BOOST_AUTO_TEST_CASE( MultipartStreamBoundariesAndFlush )
{
    Context context;
    Socket sender( context, SocketType::pair );
    Socket receiver( context, SocketType::pair );
    receiver.set( zmq::sockopt::rcvtimeo, 2000 );
    sender.Bind( "inproc://zmq-stream-boundaries" );
    receiver.Connect( "inproc://zmq-stream-boundaries" );

    ZMQReadStream emptyReader( receiver );
    char byte = 0;
    BOOST_CHECK_EQUAL( emptyReader.Read( &byte, 1 ), 0 );

    const std::vector<unsigned char> payload( ZMQWriteStream::BufferSize + 7, 42 );
    ZMQWriteStream writer( sender );
    BOOST_CHECK_EQUAL( writer.Write( payload.data( ), payload.size( ) ), payload.size( ) );
    writer.Flush( );
    writer.Flush( );
    BOOST_CHECK_THROW( writer.Write( payload.data( ), 1 ), std::logic_error );
    BOOST_REQUIRE( sender.Send( "next" ).has_value( ) );

    PollItem item{ receiver.handle( ), 0, ZMQ_POLLIN, 0 };
    BOOST_REQUIRE_GT( zmq::poll( &item, 1, std::chrono::milliseconds( 2000 ) ), 0 );
    ZMQReadStream reader( receiver );
    std::vector<unsigned char> actual( payload.size( ) + 4 );
    BOOST_CHECK_EQUAL( reader.Read( actual.data( ), actual.size( ) ), payload.size( ) );
    BOOST_CHECK_EQUAL_COLLECTIONS( payload.begin( ), payload.end( ), actual.begin( ), actual.begin( ) + payload.size( ) );
    BOOST_CHECK_EQUAL( reader.Read( &byte, 1 ), 0 );
    Message next;
    auto received = receiver.Receive( next );
    BOOST_REQUIRE( received.has_value( ) );
    BOOST_CHECK_EQUAL( next.to_string( ), "next" );

    {
        ZMQWriteStream exact( sender );
        exact.Write( payload.data( ), ZMQWriteStream::BufferSize );
    }
    BOOST_REQUIRE_GT( zmq::poll( &item, 1, std::chrono::milliseconds( 2000 ) ), 0 );
    ZMQReadStream exactReader( receiver );
    actual.resize( ZMQWriteStream::BufferSize + 1 );
    BOOST_CHECK_EQUAL( exactReader.Read( actual.data( ), actual.size( ) ), ZMQWriteStream::BufferSize );
    BOOST_CHECK_EQUAL( exactReader.Read( &byte, 1 ), 0 );

    const char message[] = "buffer";
    BOOST_CHECK( sender.Send( ConstBuffer( message, sizeof( message ) - 1 ) ).has_value( ) );
    char destination[ 3 ]{};
    auto bufferResult = receiver.Receive( MutableBuffer( destination, sizeof( destination ) ) );
    BOOST_REQUIRE( bufferResult.has_value( ) );
    BOOST_CHECK_EQUAL( bufferResult->size, sizeof( destination ) );
    BOOST_CHECK_EQUAL( bufferResult->untruncated_size, sizeof( message ) - 1 );
    BOOST_CHECK_EQUAL_COLLECTIONS( destination, destination + sizeof( destination ), message, message + sizeof( destination ) );
}

BOOST_AUTO_TEST_CASE( ServerStartupMultipartAndRestart )
{
    Context context;
    ZMQServer server( context, L"ZMQRegression", "inproc://zmq-server-request", "inproc://zmq-server-control" );
    server.OnProcess.connect( []( ZMQServer*, IO::MemoryStream& request, IO::MemoryStream& reply, IO::MemoryStream& )
        {
            reply.Write( request.Buffer( ), request.Size( ) );
        } );
    server.Start( );
    BOOST_CHECK_THROW( server.Start( ), std::logic_error );
    ZMQServer duplicate( context, L"Duplicate", "inproc://zmq-server-request", "inproc://zmq-server-control-duplicate" );
    BOOST_CHECK_THROW( duplicate.Start( ), zmq::error_t );
    Socket client( context, SocketType::req );
    client.set( zmq::sockopt::rcvtimeo, 2000 );
    client.Connect( "inproc://zmq-server-request" );
    BOOST_CHECK( client.Send( "hello", SendFlags::sndmore ).has_value( ) );
    BOOST_CHECK( client.Send( " world" ).has_value( ) );
    Message reply;
    auto received = client.Receive( reply );
    BOOST_CHECK( received.has_value( ) );
    if ( received )
    {
        BOOST_CHECK_EQUAL( reply.to_string( ), "hello world" );
    }
    client.Close( );
    server.Stop( );
    server.Stop( );
    server.Start( );
    server.Stop( );
}

BOOST_AUTO_TEST_CASE( NotificationRemovalAndCancellation )
{
    Context context;
    TestNotificationServer server( context );
    server.Start( );
    BOOST_CHECK( server.AddClient( AnsiString( "inproc://zmq-notification-unreachable" ) ) );
    BOOST_CHECK( !server.AddClient( AnsiString( "inproc://zmq-notification-unreachable" ) ) );
    auto notification = std::make_shared<ZMQNotificationMemoryStream>( );
    const char data[] = "test";
    notification->Write( data, sizeof( data ) );
    BOOST_CHECK( server.Publish( notification ) );
    BOOST_CHECK( server.beforeSend.Wait( 2000 ) );
    BOOST_CHECK( server.RemoveClient( AnsiString( "inproc://zmq-notification-unreachable" ) ) );
    BOOST_CHECK( !server.RemoveClient( AnsiString( "inproc://zmq-notification-unreachable" ) ) );
    BOOST_CHECK( !server.Publish( notification ) );
    server.Stop( );
}

BOOST_AUTO_TEST_CASE( WorkerFailuresAreReported )
{
    Context context;
    EventWaitHandle invoked( true );
    ZMQServer server( context, L"Failure", "inproc://zmq-failure-request", "inproc://zmq-failure-control" );
    server.OnProcess.connect( [&invoked]( ZMQServer*, IO::MemoryStream&, IO::MemoryStream&, IO::MemoryStream& )
        {
            invoked.Signal( );
            throw std::runtime_error( "request failure" );
        } );
    server.Start( );
    Socket client( context, SocketType::req );
    client.Connect( "inproc://zmq-failure-request" );
    BOOST_CHECK( client.Send( "request" ).has_value( ) );
    BOOST_CHECK( invoked.Wait( 2000 ) );
    BOOST_CHECK_THROW( server.Stop( ), std::runtime_error );
    client.Close( );

    TestNotificationServer notifications( context );
    notifications.failBeforeSend = true;
    notifications.Start( );
    const AnsiString endpoint( "inproc://zmq-notification-failure" );
    BOOST_CHECK( notifications.AddClient( endpoint ) );
    auto message = std::make_shared<ZMQNotificationMemoryStream>( );
    BOOST_CHECK( notifications.Publish( message ) );
    BOOST_CHECK( notifications.beforeSend.Wait( 2000 ) );
    BOOST_CHECK_THROW( notifications.RemoveClient( endpoint ), std::runtime_error );
    notifications.Stop( );
}

BOOST_AUTO_TEST_CASE( ShutdownAndSendFailures )
{
    {
        Context context;
        Socket socket( context, SocketType::pair );
        BOOST_CHECK_THROW( [&socket]
            {
                ZMQWriteStream stream( socket );
                stream.Write( "data", 4 );
                socket.Close( );
                stream.Flush( );
            }( ), zmq::error_t );
    }
    {
        Context context;
        ZMQServer server( context, L"Shutdown", "inproc://zmq-shutdown-main", "inproc://zmq-shutdown-control" );
        server.Start( );
        context.Shutdown( );
        BOOST_CHECK_THROW( server.Stop( ), zmq::error_t );
        server.Stop( );
    }
    {
        Context context;
        TestNotificationServer server( context );
        BOOST_CHECK( server.AddClient( AnsiString( "inproc://zmq-prestart-client" ) ) );
        server.Stop( );
        BOOST_CHECK( !server.RemoveClient( AnsiString( "inproc://zmq-prestart-client" ) ) );
    }
}

BOOST_AUTO_TEST_SUITE_END( )