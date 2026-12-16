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

// TcpChatServer: a console based, asynchronous TCP chat server.
//
//   TcpChatServer [port]
//
// The server accepts any number of connections and relays each line of text it
// receives to the other users. The protocol is described in TcpChat.h.
//
// How it works:
//
//   - One IO::Context provides the thread pool. Nothing below creates a thread
//     or blocks one: every connection is served by coroutines that the pool
//     resumes when an I/O operation completes.
//   - Each connection is a Session with two coroutines. Run reads lines from the
//     socket, and WriteLoop sends what is queued for the user.
//   - A coroutine continues on whichever worker thread completed its I/O, so the
//     two coroutines of a session, and the other sessions that deliver messages
//     to it, can run at the same time. Each Session therefore has an IO::Strand,
//     and touches its own state only while it is on that strand. That makes the
//     state safe to use without a lock, and it also makes it safe to close the
//     socket: an operation is never being started while the socket is closed.
//   - The Room holds what the sessions share, the list of users, behind a lock.

#include <HCCApplication.h>
#include <HCCSockets.h>
#include "../TcpChat.h"
#include <map>
#include <utility>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::IO::Net::Sockets;
using namespace TcpChat;

namespace
{
    // The number of bytes that may wait to be sent to one user. A user that falls
    // further behind than this is disconnected, so that a connection that has
    // stopped reading cannot make the server use memory without limit.
    constexpr size_t MaxQueuedBytes = 1024 * 1024;

    class Session;

    /// <summary>
    /// The users that are online. All members may be called from any thread.
    /// </summary>
    class Room
    {
        CriticalSection criticalSection_;
        // Every session that exists, with the name of its user. The name is empty
        // before the session has joined and after it has left.
        std::map<Session*, AnsiString> sessions_;
        // Signaled while there are no sessions.
        EventWaitHandle empty_{ true, true };
        UInt64 guestNumber_ = 0;

        bool IsNameInUse( const AnsiString& name ) const;
        // Sends a message to every user except one. The lock must be held, which
        // also means that all users receive the messages in the same order.
        void Broadcast( const AnsiString& message, const Session* except = nullptr ) const;
    public:
        void Register( Session* session );
        void Unregister( Session* session );

        void Join( Session* session );
        void Leave( Session* session );
        bool Rename( Session* session, const AnsiString& name );
        void Say( Session* session, const AnsiString& text );
        AnsiString Who( );

        // Asks every session to close once it has sent what is queued for it.
        void DisconnectAll( const AnsiString& notice );
        // Closes every session immediately.
        void AbortAll( );
        bool WaitUntilEmpty( const TimeSpan& timeout ) const
        {
            return empty_.Wait( timeout );
        }
    };

    // Removes spaces from both ends of UTF-8 text. Only the ASCII space is removed:
    // the bytes of a multi-byte character must not be classified one at a time,
    // which is what a locale based test such as isspace would do.
    AnsiString TrimSpaces( const AnsiString& text )
    {
        size_t start = 0;
        size_t end = text.size( );
        while ( start < end && text[ start ] == ' ' )
        {
            ++start;
        }
        while ( end > start && text[ end - 1 ] == ' ' )
        {
            --end;
        }
        return text.SubString( start, end - start );
    }

    AnsiString RemoveControlCharacters( const AnsiString& text )
    {
        // Text from the network must not be able to send escape sequences to the
        // consoles of the other users.
        AnsiString result;
        for ( const char c : text )
        {
            const auto value = static_cast<unsigned char>( c );
            if ( value >= 0x20 && value != 0x7F )
            {
                result.Append( c );
            }
        }
        return TrimSpaces( result );
    }

    bool IsValidName( const AnsiString& name )
    {
        if ( name.empty( ) || name.size( ) > MaxNameLength )
        {
            return false;
        }
        for ( const char c : name )
        {
            // The brackets are reserved, because a message is shown as "<name> text".
            if ( c == ' ' || c == '<' || c == '>' )
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>
    /// One connection to a client.
    /// </summary>
    /// <remarks>
    /// A session is owned by its coroutines, which hold a shared_ptr to it, and is
    /// destroyed when the last of them has finished.
    /// </remarks>
    class Session : public std::enable_shared_from_this<Session>
    {
        Room& room_;
        IO::Context& context_;
        Socket socket_;
        IO::Strand strand_;
        WideString peer_;

        // The members below are only used on strand_.
        // The messages that wait to be sent, one after the other.
        AnsiString outgoing_;
        // True while WriteLoop is running.
        bool sending_ = false;
        // True when the session will close as soon as outgoing_ has been sent.
        bool closing_ = false;
        bool closed_ = false;
    public:
        Session( Room& room, IO::Context& context, Socket&& socket )
            : room_( room ), context_( context ), socket_( std::move( socket ) ), strand_( context )
        {
            socket_.SetNoDelay( true );
            // Lets the server notice, eventually, a client that vanished without closing its connection.
            socket_.SetKeepAlive( true );
            peer_ = socket_.RemoteAddress( ).ToString( );
            room_.Register( this );
            WriteLine( Format( L"{} connected", peer_ ) );
        }

        ~Session( )
        {
            room_.Unregister( this );
            WriteLine( Format( L"{} disconnected", peer_ ) );
        }

        /// <summary>Starts serving the connection.</summary>
        void Start( )
        {
            context_.Spawn( Run( shared_from_this( ) ) );
        }

        /// <summary>Queues a message for the user. May be called from any thread.</summary>
        void Deliver( const AnsiString& message )
        {
            Post( [ message ]( Session& session )
            {
                session.Enqueue( message );
            } );
        }

        /// <summary>Closes the connection once the queued messages have been sent. May be called from any thread.</summary>
        void Disconnect( )
        {
            Post( []( Session& session )
            {
                session.BeginDisconnect( );
            } );
        }

        /// <summary>Closes the connection immediately. May be called from any thread.</summary>
        void Abort( )
        {
            Post( []( Session& session )
            {
                session.CloseNow( );
            } );
        }
    private:
        // Runs a function on the strand of this session.
        template<typename Function>
        void Post( Function&& function )
        {
            // Empty when the session is already being destroyed.
            auto self = weak_from_this( ).lock( );
            if ( !self )
            {
                return;
            }
            try
            {
                strand_.Post( [ self = std::move( self ), function = std::forward<Function>( function ) ]( ) mutable
                {
                    function( *self );
                } );
            }
            catch ( const std::logic_error& )
            {
                // The context has stopped, and with it the session.
            }
        }

        void Enqueue( const AnsiString& message )
        {
            if ( closing_ || closed_ )
            {
                return;
            }
            if ( outgoing_.size( ) + message.size( ) > MaxQueuedBytes )
            {
                WriteLine( Format( L"{} is not reading its messages", peer_ ) );
                CloseNow( );
                return;
            }
            outgoing_.Append( message.c_str( ), message.size( ) );
            if ( !sending_ )
            {
                context_.Spawn( WriteLoop( shared_from_this( ) ) );
                sending_ = true;
            }
        }

        void BeginDisconnect( )
        {
            if ( closing_ || closed_ )
            {
                return;
            }
            closing_ = true;
            if ( !sending_ )
            {
                CloseNow( );
            }
        }

        void CloseNow( )
        {
            if ( closed_ )
            {
                return;
            }
            closed_ = true;
            outgoing_.clear( );
            // Cancels the receive and the send that may be pending. Both complete
            // with WinError::OperationAborted, which ends the two coroutines.
            socket_.Close( );
        }

        // Reads lines from the client until the connection ends.
        // The parameter keeps the session alive for as long as the coroutine runs.
        IO::Task<void> Run( std::shared_ptr<Session> self )
        {
            co_await strand_.Schedule( );
            room_.Join( this );

            auto buffer = context_.Buffers( ).Acquire( );
            LineBuffer lines;
            AnsiString line;
            // True when the user has asked to leave.
            bool quit = false;
            while ( !quit && !closing_ && !closed_ )
            {
                const auto received = co_await socket_.ReceiveAsync( buffer );
                // The receive completed on some worker thread. Return to the strand
                // before touching the state of the session.
                co_await strand_.Schedule( );
                if ( !received || received.BytesTransferred == 0 )
                {
                    // The client closed the connection, the connection failed, or the socket was closed.
                    break;
                }
                lines.Append( buffer.data( ), received.BytesTransferred );
                while ( !quit && !closing_ && !closed_ && lines.TryGetLine( line ) )
                {
                    quit = !ProcessLine( line );
                }
                if ( !quit && !closing_ && !closed_ && lines.PendingSize( ) > MaxLineLength )
                {
                    WriteLine( Format( L"{} sent a line that is too long", peer_ ) );
                    CloseNow( );
                }
            }

            room_.Leave( this );
            if ( quit )
            {
                // Close when the replies to the commands before /quit have been sent.
                Disconnect( );
            }
            else if ( !closing_ )
            {
                CloseNow( );
            }
        }

        // Sends what is queued until the queue is empty.
        IO::Task<void> WriteLoop( std::shared_ptr<Session> self )
        {
            co_await strand_.Schedule( );
            while ( !closed_ && !outgoing_.empty( ) )
            {
                // Take everything that is queued and send it with one call. More can be
                // queued while the send is in progress, and goes out with the next one.
                // The batch lives in the coroutine frame, so the bytes stay valid during the send.
                const AnsiString batch = std::exchange( outgoing_, AnsiString( ) );
                size_t offset = 0;
                while ( offset < batch.size( ) )
                {
                    const auto sent = co_await socket_.SendAsync( batch.c_str( ) + offset, static_cast<UInt32>( batch.size( ) - offset ) );
                    co_await strand_.Schedule( );
                    if ( !sent || sent.BytesTransferred == 0 )
                    {
                        CloseNow( );
                        break;
                    }
                    offset += sent.BytesTransferred;
                }
            }
            sending_ = false;
            if ( closing_ )
            {
                CloseNow( );
            }
        }

        // Handles one line from the client. Returns false when the user asked to leave.
        //
        // Replies are sent with Deliver, like the messages from the room, so that
        // everything reaches the user in the order in which it was produced.
        bool ProcessLine( const AnsiString& received )
        {
            if ( received.size( ) > MaxLineLength )
            {
                WriteLine( Format( L"{} sent a line that is too long", peer_ ) );
                CloseNow( );
                return true;
            }
            const AnsiString line = RemoveControlCharacters( received );
            if ( line.empty( ) )
            {
                return true;
            }
            if ( line[ 0 ] != '/' )
            {
                room_.Say( this, line );
                return true;
            }

            const auto space = line.find( ' ' );
            const AnsiString command = space == AnsiString::npos ? line : line.SubString( 0, space );
            const AnsiString argument = space == AnsiString::npos ? AnsiString( ) : TrimSpaces( line.SubString( space + 1 ) );

            if ( command == "/quit" )
            {
                return false;
            }
            if ( command == "/nick" )
            {
                if ( !IsValidName( argument ) )
                {
                    Deliver( Format( "* A name is 1 to {} bytes long and cannot contain a space, '<' or '>'\r\n", MaxNameLength ) );
                }
                else if ( !room_.Rename( this, argument ) )
                {
                    Deliver( Format( "* The name {} is already in use\r\n", argument ) );
                }
            }
            else if ( command == "/who" )
            {
                Deliver( room_.Who( ) );
            }
            else if ( command == "/help" )
            {
                Deliver( "* /nick <name>  choose a name\r\n"
                         "* /who          list the users that are online\r\n"
                         "* /quit         leave the chat\r\n"
                         "* Any other line is sent to the other users\r\n" );
            }
            else
            {
                Deliver( Format( "* Unknown command {}. Type /help to list the commands\r\n", command ) );
            }
            return true;
        }
    };

    bool Room::IsNameInUse( const AnsiString& name ) const
    {
        for ( const auto& entry : sessions_ )
        {
            if ( entry.second == name )
            {
                return true;
            }
        }
        return false;
    }

    void Room::Broadcast( const AnsiString& message, const Session* except ) const
    {
        for ( const auto& entry : sessions_ )
        {
            if ( entry.first != except && !entry.second.empty( ) )
            {
                entry.first->Deliver( message );
            }
        }
    }

    void Room::Register( Session* session )
    {
        std::lock_guard guard( criticalSection_ );
        sessions_.emplace( session, AnsiString( ) );
        empty_.Reset( );
    }

    void Room::Unregister( Session* session )
    {
        std::lock_guard guard( criticalSection_ );
        sessions_.erase( session );
        if ( sessions_.empty( ) )
        {
            empty_.Signal( );
        }
    }

    void Room::Join( Session* session )
    {
        AnsiString name;
        {
            std::lock_guard guard( criticalSection_ );
            do
            {
                name = Format( "guest{}", ++guestNumber_ );
            } while ( IsNameInUse( name ) );
            Broadcast( Format( "* {} joined\r\n", name ) );
            sessions_[ session ] = name;
            session->Deliver( Format( "* Welcome {}. Type /help to list the commands\r\n", name ) );
        }
        WriteLine( Format( L"{} joined", FromUtf8( name ) ) );
    }

    void Room::Leave( Session* session )
    {
        AnsiString name;
        {
            std::lock_guard guard( criticalSection_ );
            const auto entry = sessions_.find( session );
            if ( entry == sessions_.end( ) || entry->second.empty( ) )
            {
                return;
            }
            name = entry->second;
            entry->second.clear( );
            Broadcast( Format( "* {} left\r\n", name ) );
        }
        WriteLine( Format( L"{} left", FromUtf8( name ) ) );
    }

    bool Room::Rename( Session* session, const AnsiString& name )
    {
        AnsiString previous;
        {
            std::lock_guard guard( criticalSection_ );
            const auto entry = sessions_.find( session );
            if ( entry == sessions_.end( ) || entry->second.empty( ) )
            {
                return false;
            }
            if ( entry->second == name )
            {
                return true;
            }
            if ( IsNameInUse( name ) )
            {
                return false;
            }
            previous = entry->second;
            entry->second = name;
            // Sent to everyone, so the user that asked for the name sees that it was accepted.
            Broadcast( Format( "* {} is now known as {}\r\n", previous, name ) );
        }
        WriteLine( Format( L"{} is now known as {}", FromUtf8( previous ), FromUtf8( name ) ) );
        return true;
    }

    void Room::Say( Session* session, const AnsiString& text )
    {
        std::lock_guard guard( criticalSection_ );
        const auto entry = sessions_.find( session );
        if ( entry != sessions_.end( ) && !entry->second.empty( ) )
        {
            // Not echoed to the sender, whose console already shows what was typed.
            Broadcast( Format( "<{}> {}\r\n", entry->second, text ), session );
        }
    }

    AnsiString Room::Who( )
    {
        std::lock_guard guard( criticalSection_ );
        AnsiString result( "* Online:" );
        for ( const auto& entry : sessions_ )
        {
            if ( !entry.second.empty( ) )
            {
                result += ' ';
                result += entry.second;
            }
        }
        result += "\r\n";
        return result;
    }

    void Room::DisconnectAll( const AnsiString& notice )
    {
        std::lock_guard guard( criticalSection_ );
        for ( const auto& entry : sessions_ )
        {
            entry.first->Deliver( notice );
            entry.first->Disconnect( );
        }
    }

    void Room::AbortAll( )
    {
        std::lock_guard guard( criticalSection_ );
        for ( const auto& entry : sessions_ )
        {
            entry.first->Abort( );
        }
    }

    /// <summary>
    /// Accepts connections and starts a Session for each of them.
    /// </summary>
    class Server
    {
        IO::Context& context_;
        Room& room_;
        Socket listener_;
        // The accept loop and Stop both use the listener. Running them on a strand
        // ensures that the listener is not closed while an accept is being started.
        IO::Strand strand_;
        IO::Timer retryTimer_;
        EventWaitHandle acceptLoopEnded_{ true };
    public:
        Server( IO::Context& context, Room& room, UInt16 port )
            : context_( context ), room_( room ), strand_( context ), retryTimer_( context )
        {
            // An IPv6 socket in dual mode also accepts IPv4 connections.
            listener_.Open( context, AddressFamily::InterNetworkV6, SocketType::Stream, ProtocolType::Tcp );
            listener_.SetDualMode( true );
            listener_.SetExclusiveAddressUse( true );
            listener_.Bind( Address::Any( AddressFamily::InterNetworkV6, port ) );
            listener_.Listen( );
        }

        Address LocalAddress( ) const
        {
            return listener_.LocalAddress( );
        }

        void Start( )
        {
            context_.Spawn( AcceptLoop( ) );
        }

        /// <summary>Stops accepting connections, and returns when the accept loop has ended.</summary>
        void Stop( )
        {
            strand_.Post( [ this ]
            {
                // Closing the listener cancels the accept that is pending.
                listener_.Close( );
                retryTimer_.Cancel( );
            } );
            acceptLoopEnded_.Wait( );
        }
    private:
        IO::Task<void> AcceptLoop( )
        {
            // Tells Stop that the coroutine has ended, whether it returns or throws.
            struct Ended
            {
                const EventWaitHandle& event_;
                ~Ended( )
                {
                    event_.Signal( );
                }
            } ended{ acceptLoopEnded_ };

            co_await strand_.Schedule( );
            while ( listener_.IsOpen( ) )
            {
                auto accepted = co_await listener_.AcceptAsync( );
                co_await strand_.Schedule( );
                if ( accepted )
                {
                    try
                    {
                        std::make_shared<Session>( room_, context_, std::move( accepted.Connection ) )->Start( );
                    }
                    catch ( const std::exception& exception )
                    {
                        // For example a connection that the client reset right after connecting.
                        WriteLine( Format( L"Could not start a session: {}", ToWideString( exception.what( ) ) ) );
                    }
                }
                else if ( listener_.IsOpen( ) )
                {
                    // Wait a moment, so that an error that persists cannot keep a worker thread busy.
                    WriteLine( Format( L"Accept failed with error {}", static_cast<UInt32>( accepted.Error ) ) );
                    co_await retryTimer_.WaitAsync( TimeSpan::FromMilliseconds( 100 ) );
                    co_await strand_.Schedule( );
                }
            }
        }
    };

    // Signaled when the user asks the server to stop.
    EventWaitHandle stopRequested( true );
    // Signaled when the server has stopped.
    EventWaitHandle stopCompleted( true );

    BOOL WINAPI OnConsoleControl( DWORD controlType )
    {
        ::SetEvent( stopRequested.GetHandle( ) );
        if ( controlType != CTRL_C_EVENT && controlType != CTRL_BREAK_EVENT )
        {
            // The console is closing, or the user is logging off. Windows ends the
            // process when this function returns, so give the server time to stop.
            ::WaitForSingleObject( stopCompleted.GetHandle( ), 4000 );
        }
        return TRUE;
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
        const UInt16 port = argc > 1 ? ParsePort( argv[ 1 ] ) : DefaultPort;

        // The default context has two threads for each logical processor, and lets
        // one thread for each logical processor run at the same time.
        IO::Context context;
        context.Start( );

        Room room;
        Server server( context, room, port );
        ::SetConsoleCtrlHandler( OnConsoleControl, TRUE );
        WriteLine( Format( L"The chat server is listening on {}. Press Ctrl+C to stop", server.LocalAddress( ).ToString( ) ) );
        server.Start( );

        stopRequested.Wait( );

        // Stop in an orderly way: first no new connections, then let the sessions
        // that exist say goodbye and finish, and finally stop the thread pool.
        WriteLine( L"Stopping" );
        server.Stop( );
        room.DisconnectAll( "* The server is shutting down\r\n" );
        if ( !room.WaitUntilEmpty( TimeSpan::FromSeconds( 3 ) ) )
        {
            // Some clients are not reading what is sent to them. Do not wait for them.
            room.AbortAll( );
            room.WaitUntilEmpty( TimeSpan::FromSeconds( 3 ) );
        }
        context.Stop( );
        WriteLine( L"Stopped" );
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
    ::SetEvent( stopCompleted.GetHandle( ) );
    return exitCode;
}
