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
#include <HCCSockets.h>

namespace Harlinn::Common::Core::IO::Net::Sockets
{
    namespace
    {
        WinError LastSocketError( ) noexcept
        {
            return static_cast<WinError>( WSAGetLastError( ) );
        }

        // A completion dequeued from the port reports the NTSTATUS of the request
        // translated to a Win32 error. These are the codes that differ from the
        // Winsock error an application expects for the same condition.
        DWORD MapCompletionError( DWORD errorCode ) noexcept
        {
            switch ( errorCode )
            {
                case ERROR_NETNAME_DELETED:
                    return WSAECONNRESET;
                case ERROR_CONNECTION_REFUSED:
                case ERROR_PORT_UNREACHABLE:
                    return WSAECONNREFUSED;
                case ERROR_NETWORK_UNREACHABLE:
                    return WSAENETUNREACH;
                case ERROR_HOST_UNREACHABLE:
                    return WSAEHOSTUNREACH;
                case ERROR_SEM_TIMEOUT:
                    return WSAETIMEDOUT;
                case ERROR_CONNECTION_ABORTED:
                    return WSAECONNABORTED;
                case ERROR_MORE_DATA:
                    // A datagram or message was larger than the buffer and has been truncated.
                    return WSAEMSGSIZE;
                default:
                    return errorCode;
            }
        }

        // AcceptEx, ConnectEx and DisconnectEx are obtained from the provider at run time.
        // The pointers are the same for every socket of a family served by the same
        // provider, so they are cached for IPv4 and IPv6.
        struct ExtensionFunctions
        {
            std::atomic<LPFN_ACCEPTEX> acceptEx_{ nullptr };
            std::atomic<LPFN_CONNECTEX> connectEx_{ nullptr };
            std::atomic<LPFN_DISCONNECTEX> disconnectEx_{ nullptr };
        };

        ExtensionFunctions extensionFunctions[ 2 ];

        ExtensionFunctions* ExtensionFunctionsFor( AddressFamily family ) noexcept
        {
            if ( family == AddressFamily::InterNetwork )
            {
                return &extensionFunctions[ 0 ];
            }
            if ( family == AddressFamily::InterNetworkV6 )
            {
                return &extensionFunctions[ 1 ];
            }
            return nullptr;
        }

        template<typename FunctionT>
        DWORD GetExtensionFunction( SOCKET socket, GUID id, std::atomic<FunctionT>* cache, FunctionT& function ) noexcept
        {
            if ( cache )
            {
                function = cache->load( std::memory_order_relaxed );
                if ( function )
                {
                    return ERROR_SUCCESS;
                }
            }
            DWORD bytes = 0;
            if ( WSAIoctl( socket, SIO_GET_EXTENSION_FUNCTION_POINTER, &id, sizeof( id ), &function, sizeof( function ), &bytes, nullptr, nullptr ) == SOCKET_ERROR )
            {
                function = nullptr;
                return static_cast<DWORD>( WSAGetLastError( ) );
            }
            if ( cache )
            {
                cache->store( function, std::memory_order_relaxed );
            }
            return ERROR_SUCCESS;
        }

        int ClampToInt( size_t size ) noexcept
        {
            return static_cast<int>( ( std::min )( size, static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) ) );
        }

        bool IsClosed( SOCKET socket ) noexcept
        {
            if ( socket == INVALID_SOCKET )
            {
                return true;
            }
            int type = 0;
            int size = static_cast<int>( sizeof( type ) );
            return ::getsockopt( socket, SOL_SOCKET, SO_TYPE, reinterpret_cast<char*>( &type ), &size ) == SOCKET_ERROR && WSAGetLastError( ) == WSAENOTSOCK;
        }
    }

    void InitializeWinSock( )
    {
        struct Initializer
        {
            Initializer( )
            {
                WSADATA data{};
                const int result = WSAStartup( MAKEWORD( 2, 2 ), &data );
                if ( result != 0 )
                {
                    ThrowSocketError( static_cast<WinError>( result ) );
                }
            }
        };
        // Initialization is retried on the next call if the constructor throws.
        static Initializer initializer;
    }

    void ThrowSocketError( WinError error )
    {
        if ( error != WinError::None )
        {
            auto message = FormatError( static_cast<DWORD>( error ) );
            throw SocketException( static_cast<long long>( error ), message );
        }
    }

    void ThrowLastSocketError( )
    {
        ThrowSocketError( LastSocketError( ) );
    }

    // ------------------------------------------------------------------------
    // Address
    // ------------------------------------------------------------------------
    Address::Address( const wchar_t* address, UInt16 port )
    {
        if ( !address )
        {
            throw std::invalid_argument( "The address string cannot be null" );
        }
        InitializeWinSock( );
        for ( const int family : { AF_INET, AF_INET6 } )
        {
            storage_ = {};
            int length = Capacity;
            if ( WSAStringToAddressW( const_cast<LPWSTR>( address ), family, nullptr, reinterpret_cast<sockaddr*>( &storage_ ), &length ) == 0 )
            {
                length_ = length;
                SetPort( port );
                return;
            }
        }
        const auto error = LastSocketError( );
        storage_ = {};
        ThrowSocketError( error != WinError::None ? error : WinError::WsaInvalidArgument );
    }

    std::vector<Address> Address::Resolve( const wchar_t* host, UInt16 port, AddressFamily family, SocketType socketType )
    {
        if ( !host )
        {
            throw std::invalid_argument( "The host name cannot be null" );
        }
        InitializeWinSock( );
        ADDRINFOW hints{};
        hints.ai_family = static_cast<int>( family );
        hints.ai_socktype = static_cast<int>( socketType );
        wchar_t service[ 8 ]{};
        swprintf_s( service, L"%u", static_cast<unsigned>( port ) );

        ADDRINFOW* list = nullptr;
        const int result = GetAddrInfoW( host, service, &hints, &list );
        if ( result != 0 )
        {
            ThrowSocketError( static_cast<WinError>( result ) );
        }
        struct ListGuard
        {
            ADDRINFOW* list_;
            ~ListGuard( )
            {
                FreeAddrInfoW( list_ );
            }
        } guard{ list };

        std::vector<Address> addresses;
        for ( auto* item = list; item; item = item->ai_next )
        {
            if ( item->ai_addr && item->ai_addrlen > 0 && item->ai_addrlen <= static_cast<size_t>( Capacity ) )
            {
                addresses.emplace_back( item->ai_addr, static_cast<int>( item->ai_addrlen ) );
            }
        }
        if ( addresses.empty( ) )
        {
            ThrowSocketError( static_cast<WinError>( WSAHOST_NOT_FOUND ) );
        }
        return addresses;
    }

    WideString Address::ToString( ) const
    {
        if ( length_ == 0 )
        {
            return WideString( );
        }
        InitializeWinSock( );
        wchar_t buffer[ 128 ]{};
        DWORD size = static_cast<DWORD>( std::size( buffer ) );
        if ( WSAAddressToStringW( const_cast<sockaddr*>( data( ) ), static_cast<DWORD>( length_ ), nullptr, buffer, &size ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        // The returned length includes the terminating null character.
        return WideString( buffer, static_cast<size_t>( size > 0 ? size - 1 : 0 ) );
    }

    // ------------------------------------------------------------------------
    // Socket
    // ------------------------------------------------------------------------
    Socket::Socket( Socket&& other ) noexcept
        : socket_( other.socket_.exchange( INVALID_SOCKET, std::memory_order_acq_rel ) ),
          skipCompletionPortOnSuccess_( other.skipCompletionPortOnSuccess_ ),
          family_( other.family_ ), type_( other.type_ ), protocol_( other.protocol_ )
    {
        if ( auto* context = other.GetContext( ) )
        {
            other.Detach( );
            Attach( *context );
        }
        other.skipCompletionPortOnSuccess_ = false;
    }

    Socket& Socket::operator = ( Socket&& other ) noexcept
    {
        if ( this != &other )
        {
            Close( );
            auto* context = other.GetContext( );
            other.Detach( );
            socket_.store( other.socket_.exchange( INVALID_SOCKET, std::memory_order_acq_rel ), std::memory_order_release );
            skipCompletionPortOnSuccess_ = other.skipCompletionPortOnSuccess_;
            family_ = other.family_;
            type_ = other.type_;
            protocol_ = other.protocol_;
            other.skipCompletionPortOnSuccess_ = false;
            if ( context )
            {
                Attach( *context );
            }
        }
        return *this;
    }

    void Socket::Open( AddressFamily family, SocketType type, ProtocolType protocol )
    {
        Close( );
        InitializeWinSock( );
        // Always overlapped, so that the socket can be associated with a context later.
        const SOCKET socket = WSASocketW( static_cast<int>( family ), static_cast<int>( type ), static_cast<int>( protocol ), nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT );
        if ( socket == INVALID_SOCKET )
        {
            ThrowLastSocketError( );
        }
        socket_.store( socket, std::memory_order_release );
        family_ = family;
        type_ = type;
        protocol_ = protocol;
    }

    void Socket::Assign( SOCKET socket )
    {
        if ( socket == INVALID_SOCKET )
        {
            throw std::invalid_argument( "A valid socket is required" );
        }
        Close( );
        socket_.store( socket, std::memory_order_release );
        WSAPROTOCOL_INFOW info{};
        int size = static_cast<int>( sizeof( info ) );
        if ( getsockopt( socket, SOL_SOCKET, SO_PROTOCOL_INFOW, reinterpret_cast<char*>( &info ), &size ) == 0 )
        {
            family_ = static_cast<AddressFamily>( info.iAddressFamily );
            type_ = static_cast<SocketType>( info.iSocketType );
            protocol_ = static_cast<ProtocolType>( info.iProtocol );
        }
    }

    void Socket::AssociateWith( Context& context )
    {
        const SOCKET socket = Handle( );
        if ( socket == INVALID_SOCKET )
        {
            throw std::logic_error( "The socket is not open" );
        }
        if ( GetContext( ) )
        {
            throw std::logic_error( "The socket is already associated with an I/O context" );
        }
        // Skipping the completion port on synchronous completion is only reliable when the
        // socket is a true kernel handle. A layered provider that is not installable-file-system
        // based completes requests in user mode and depends on the packet being queued.
        WSAPROTOCOL_INFOW info{};
        int size = static_cast<int>( sizeof( info ) );
        const bool kernelHandle = getsockopt( socket, SOL_SOCKET, SO_PROTOCOL_INFOW, reinterpret_cast<char*>( &info ), &size ) == 0 && ( info.dwServiceFlags1 & XP1_IFS_HANDLES ) != 0;
        skipCompletionPortOnSuccess_ = context.Associate( reinterpret_cast<HANDLE>( socket ), kernelHandle );
        Attach( context );
    }

    void Socket::Close( ) noexcept
    {
        // Detach first: once the context can no longer reach this object, it cannot
        // cancel I/O on a handle value that has been closed and possibly reused.
        Detach( );
        const SOCKET socket = socket_.exchange( INVALID_SOCKET, std::memory_order_acq_rel );
        if ( socket != INVALID_SOCKET )
        {
            // Closing a socket that still has a receive pending makes Windows reset the
            // connection and fail the receive with a connection error. Cancelling first
            // completes pending operations as aborted and lets the close be graceful.
            CancelIoEx( reinterpret_cast<HANDLE>( socket ), nullptr );
            closesocket( socket );
        }
        skipCompletionPortOnSuccess_ = false;
    }

    SOCKET Socket::Release( ) noexcept
    {
        Detach( );
        skipCompletionPortOnSuccess_ = false;
        return socket_.exchange( INVALID_SOCKET, std::memory_order_acq_rel );
    }

    void Socket::CancelPendingOperations( ) noexcept
    {
        const SOCKET socket = Handle( );
        if ( socket != INVALID_SOCKET )
        {
            CancelIoEx( reinterpret_cast<HANDLE>( socket ), nullptr );
        }
    }

    void Socket::Bind( const Address& address ) const
    {
        if ( ::bind( Handle( ), address.data( ), address.size( ) ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    void Socket::Listen( int backlog ) const
    {
        if ( ::listen( Handle( ), backlog ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    Socket Socket::Accept( ) const
    {
        const SOCKET accepted = ::accept( Handle( ), nullptr, nullptr );
        if ( accepted == INVALID_SOCKET )
        {
            ThrowLastSocketError( );
        }
        Socket result;
        result.socket_.store( accepted, std::memory_order_release );
        result.family_ = family_;
        result.type_ = type_;
        result.protocol_ = protocol_;
        if ( auto* context = GetContext( ) )
        {
            result.AssociateWith( *context );
        }
        return result;
    }

    void Socket::Connect( const Address& address ) const
    {
        if ( ::connect( Handle( ), address.data( ), address.size( ) ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    size_t Socket::Send( const void* buffer, size_t size, MessageFlags flags ) const
    {
        const int result = ::send( Handle( ), static_cast<const char*>( buffer ), ClampToInt( size ), static_cast<int>( flags ) );
        if ( result == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return static_cast<size_t>( result );
    }

    void Socket::SendAll( const void* buffer, size_t size ) const
    {
        const auto* bytes = static_cast<const Byte*>( buffer );
        while ( size )
        {
            const auto sent = Send( bytes, size );
            bytes += sent;
            size -= sent;
        }
    }

    size_t Socket::Receive( void* buffer, size_t size, MessageFlags flags ) const
    {
        const int result = ::recv( Handle( ), static_cast<char*>( buffer ), ClampToInt( size ), static_cast<int>( flags ) );
        if ( result == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return static_cast<size_t>( result );
    }

    size_t Socket::SendTo( const void* buffer, size_t size, const Address& to, MessageFlags flags ) const
    {
        const int result = ::sendto( Handle( ), static_cast<const char*>( buffer ), ClampToInt( size ), static_cast<int>( flags ), to.data( ), to.size( ) );
        if ( result == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return static_cast<size_t>( result );
    }

    size_t Socket::ReceiveFrom( void* buffer, size_t size, Address& from, MessageFlags flags ) const
    {
        from.length_ = Address::Capacity;
        const int result = ::recvfrom( Handle( ), static_cast<char*>( buffer ), ClampToInt( size ), static_cast<int>( flags ), reinterpret_cast<sockaddr*>( &from.storage_ ), &from.length_ );
        if ( result == SOCKET_ERROR )
        {
            from.length_ = 0;
            ThrowLastSocketError( );
        }
        return static_cast<size_t>( result );
    }

    void Socket::Shutdown( ShutdownFlag how ) const
    {
        if ( ::shutdown( Handle( ), static_cast<int>( how ) ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    Address Socket::LocalAddress( ) const
    {
        Address result;
        result.length_ = Address::Capacity;
        if ( ::getsockname( Handle( ), reinterpret_cast<sockaddr*>( &result.storage_ ), &result.length_ ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return result;
    }

    Address Socket::RemoteAddress( ) const
    {
        Address result;
        result.length_ = Address::Capacity;
        if ( ::getpeername( Handle( ), reinterpret_cast<sockaddr*>( &result.storage_ ), &result.length_ ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return result;
    }

    UInt32 Socket::BytesAvailable( ) const
    {
        u_long available = 0;
        if ( ::ioctlsocket( Handle( ), FIONREAD, &available ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return static_cast<UInt32>( available );
    }

    void Socket::SetOption( int level, int name, const void* value, int size ) const
    {
        if ( ::setsockopt( Handle( ), level, name, static_cast<const char*>( value ), size ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    int Socket::GetOption( int level, int name, void* value, int size ) const
    {
        if ( ::getsockopt( Handle( ), level, name, static_cast<char*>( value ), &size ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
        return size;
    }

    void Socket::SetBlocking( bool value ) const
    {
        u_long nonBlocking = value ? 0 : 1;
        if ( ::ioctlsocket( Handle( ), FIONBIO, &nonBlocking ) == SOCKET_ERROR )
        {
            ThrowLastSocketError( );
        }
    }

    DWORD Socket::InitiateReceive( OVERLAPPED* overlapped, void* buffer, UInt32 size, MessageFlags flags ) const noexcept
    {
        WSABUF data{ size, static_cast<CHAR*>( buffer ) };
        DWORD receiveFlags = static_cast<DWORD>( flags );
        return WSARecv( Handle( ), &data, 1, nullptr, &receiveFlags, overlapped, nullptr ) == 0 ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateSend( OVERLAPPED* overlapped, const void* buffer, UInt32 size, MessageFlags flags ) const noexcept
    {
        WSABUF data{ size, static_cast<CHAR*>( const_cast<void*>( buffer ) ) };
        return WSASend( Handle( ), &data, 1, nullptr, static_cast<DWORD>( flags ), overlapped, nullptr ) == 0 ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateReceiveFrom( OVERLAPPED* overlapped, void* buffer, UInt32 size, Address& from, MessageFlags flags ) const noexcept
    {
        WSABUF data{ size, static_cast<CHAR*>( buffer ) };
        DWORD receiveFlags = static_cast<DWORD>( flags );
        // Winsock writes the source address and its length when the operation completes.
        from.length_ = Address::Capacity;
        return WSARecvFrom( Handle( ), &data, 1, nullptr, &receiveFlags, reinterpret_cast<sockaddr*>( &from.storage_ ), &from.length_, overlapped, nullptr ) == 0 ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateSendTo( OVERLAPPED* overlapped, const void* buffer, UInt32 size, const Address& to, MessageFlags flags ) const noexcept
    {
        WSABUF data{ size, static_cast<CHAR*>( const_cast<void*>( buffer ) ) };
        return WSASendTo( Handle( ), &data, 1, nullptr, static_cast<DWORD>( flags ), to.data( ), to.size( ), overlapped, nullptr ) == 0 ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateConnect( OVERLAPPED* overlapped, const Address& address ) const noexcept
    {
        const SOCKET socket = Handle( );
        auto* cache = ExtensionFunctionsFor( family_ );
        LPFN_CONNECTEX connectEx = nullptr;
        if ( const auto error = GetExtensionFunction( socket, WSAID_CONNECTEX, cache ? &cache->connectEx_ : nullptr, connectEx ) )
        {
            return error;
        }
        // ConnectEx requires a bound socket. WSAEINVAL means that it is bound already.
        if ( address.Family( ) == AddressFamily::InterNetwork || address.Family( ) == AddressFamily::InterNetworkV6 )
        {
            SOCKADDR_STORAGE any{};
            any.ss_family = static_cast<ADDRESS_FAMILY>( address.Family( ) );
            const int anyLength = address.Family( ) == AddressFamily::InterNetwork ? static_cast<int>( sizeof( sockaddr_in ) ) : static_cast<int>( sizeof( sockaddr_in6 ) );
            if ( ::bind( socket, reinterpret_cast<const sockaddr*>( &any ), anyLength ) == SOCKET_ERROR )
            {
                const auto error = WSAGetLastError( );
                if ( error != WSAEINVAL )
                {
                    return static_cast<DWORD>( error );
                }
            }
        }
        return connectEx( socket, address.data( ), address.size( ), nullptr, 0, nullptr, overlapped ) ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateDisconnect( OVERLAPPED* overlapped, bool reuseSocket ) const noexcept
    {
        const SOCKET socket = Handle( );
        auto* cache = ExtensionFunctionsFor( family_ );
        LPFN_DISCONNECTEX disconnectEx = nullptr;
        if ( const auto error = GetExtensionFunction( socket, WSAID_DISCONNECTEX, cache ? &cache->disconnectEx_ : nullptr, disconnectEx ) )
        {
            return error;
        }
        return disconnectEx( socket, overlapped, reuseSocket ? TF_REUSE_SOCKET : 0, 0 ) ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    DWORD Socket::InitiateAccept( OVERLAPPED* overlapped, SOCKET acceptSocket, void* addressBuffer ) const noexcept
    {
        const SOCKET socket = Handle( );
        auto* cache = ExtensionFunctionsFor( family_ );
        LPFN_ACCEPTEX acceptEx = nullptr;
        if ( const auto error = GetExtensionFunction( socket, WSAID_ACCEPTEX, cache ? &cache->acceptEx_ : nullptr, acceptEx ) )
        {
            return error;
        }
        // No receive is combined with the accept, so the buffer only holds the two addresses.
        const DWORD addressLength = static_cast<DWORD>( sizeof( SOCKADDR_STORAGE ) + 16 );
        DWORD bytes = 0;
        return acceptEx( socket, acceptSocket, addressBuffer, 0, addressLength, addressLength, &bytes, overlapped ) ? ERROR_SUCCESS : static_cast<DWORD>( WSAGetLastError( ) );
    }

    IoResult Socket::CompleteIo( SOCKET socket, bool updateConnectContext, DWORD errorCode, DWORD numberOfBytesTransferred ) noexcept
    {
        IoResult result{ static_cast<WinError>( MapCompletionError( errorCode ) ), numberOfBytesTransferred };
        if ( errorCode == ERROR_NETNAME_DELETED && IsClosed( socket ) )
        {
            // The same status is reported when the peer resets the connection and when
            // this side closes the socket under the operation. Only the first is a reset.
            result.Error = WinError::OperationAborted;
        }
        if ( updateConnectContext && result.Succeeded( ) )
        {
            // Until this is done getpeername, shutdown and most options fail on a ConnectEx socket.
            if ( ::setsockopt( socket, SOL_SOCKET, SO_UPDATE_CONNECT_CONTEXT, nullptr, 0 ) == SOCKET_ERROR )
            {
                result.Error = LastSocketError( );
            }
        }
        return result;
    }

    IoResult Socket::CompleteAccept( SOCKET listener, Socket& accepted, DWORD errorCode ) noexcept
    {
        IoResult result{ static_cast<WinError>( MapCompletionError( errorCode ) ), 0 };
        if ( result.Succeeded( ) )
        {
            // Gives the accepted socket the properties of the listener, and makes
            // getsockname, getpeername and shutdown work on it.
            if ( ::setsockopt( accepted.Handle( ), SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT, reinterpret_cast<const char*>( &listener ), static_cast<int>( sizeof( listener ) ) ) == SOCKET_ERROR )
            {
                result.Error = LastSocketError( );
            }
        }
        if ( !result.Succeeded( ) )
        {
            accepted.Close( );
        }
        return result;
    }

    namespace Internal
    {
        bool SocketIoAwaiter::await_suspend( std::coroutine_handle<> continuation )
        {
            if ( !GetContext( ) && socket_.IsOpen( ) )
            {
                throw std::logic_error( "The socket is not associated with an I/O context" );
            }
            // A closed socket has no context, and completes as cancelled without suspending.
            return Suspend( continuation, socket_.skipCompletionPortOnSuccess_, [ this ]( OVERLAPPED* overlapped ) -> DWORD
            {
                switch ( kind_ )
                {
                    case Kind::Receive:
                        return socket_.InitiateReceive( overlapped, buffer_, size_, flags_ );
                    case Kind::Send:
                        return socket_.InitiateSend( overlapped, buffer_, size_, flags_ );
                    case Kind::ReceiveFrom:
                        return socket_.InitiateReceiveFrom( overlapped, buffer_, size_, *from_, flags_ );
                    case Kind::SendTo:
                        return socket_.InitiateSendTo( overlapped, buffer_, size_, address_, flags_ );
                    case Kind::Connect:
                        return socket_.InitiateConnect( overlapped, address_ );
                    case Kind::Disconnect:
                        return socket_.InitiateDisconnect( overlapped, reuseSocket_ );
                }
                return ERROR_INVALID_FUNCTION;
            } );
        }

        IoResult SocketIoAwaiter::await_resume( ) const noexcept
        {
            const auto result = Result( );
            return Socket::CompleteIo( socket_.Handle( ), kind_ == Kind::Connect, static_cast<DWORD>( result.Error ), result.BytesTransferred );
        }

        bool AcceptAwaiter::await_suspend( std::coroutine_handle<> continuation )
        {
            auto* context = GetContext( );
            if ( !context && listener_.IsOpen( ) )
            {
                throw std::logic_error( "The socket is not associated with an I/O context" );
            }
            listenerSocket_ = listener_.Handle( );
            if ( context && context->IsRunning( ) )
            {
                accepted_.Open( *context, listener_.Family( ), listener_.Type( ), listener_.Protocol( ) );
            }
            return Suspend( continuation, listener_.skipCompletionPortOnSuccess_, [ this ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return listener_.InitiateAccept( overlapped, accepted_.Handle( ), addresses_ );
            } );
        }

        AcceptResult AcceptAwaiter::await_resume( )
        {
            const auto result = Socket::CompleteAccept( listenerSocket_, accepted_, ErrorCode( ) );
            return AcceptResult{ result.Error, std::move( accepted_ ) };
        }
    }
}
