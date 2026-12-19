#pragma once
#ifndef __HCCSOCKETS_H__
#define __HCCSOCKETS_H__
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

#include <HCCDef.h>
#include <HCCError.h>
#include <HCCString.h>
#include <HCCDateTime.h>
#include <HCCIOContext.h>
#include <ws2tcpip.h>
#include <bit>
#include <vector>

#pragma comment( lib, "Ws2_32.lib" )

namespace Harlinn::Common::Core::IO::Net::Sockets
{
    class Socket;

    /// <summary>
    /// Initializes Windows Sockets 2.2 for the process.
    /// </summary>
    /// <remarks>
    /// Called automatically when a socket is opened or an address is parsed or resolved,
    /// so calling it is only needed before using Winsock functions directly. It is
    /// thread-safe and performs the initialization once. WSACleanup is left to process
    /// termination, because calling it while the library unloads is not safe.
    /// </remarks>
    /// <exception cref="std::system_error">
    /// Windows Sockets could not be initialized.
    /// </exception>
    HCC_EXPORT void InitializeWinSock( );

    /// <summary>
    /// Throws a std::system_error for a Winsock error code.
    /// </summary>
    /// <param name="error">
    /// The error code. Nothing is thrown for WinError::None.
    /// </param>
    /// <exception cref="std::system_error">
    /// The error code is not WinError::None.
    /// </exception>
    HCC_EXPORT void ThrowSocketError( WinError error );

    /// <summary>
    /// Throws a std::system_error for the calling thread's last Winsock error.
    /// </summary>
    /// <exception cref="std::system_error">
    /// Always, unless the last error is zero.
    /// </exception>
    HCC_EXPORT void ThrowLastSocketError( );

    /// <summary>
    /// The address family of a socket or address.
    /// </summary>
    enum class AddressFamily : UInt16
    {
        /// <summary>
        /// Unspecified. Used when resolving names to accept any family.
        /// </summary>
        Unspecified = AF_UNSPEC,
        /// <summary>
        /// IPv4.
        /// </summary>
        InterNetwork = AF_INET,
        /// <summary>
        /// IPv6.
        /// </summary>
        InterNetworkV6 = AF_INET6
    };

    /// <summary>
    /// The communication semantics of a socket.
    /// </summary>
    enum class SocketType : Int32
    {
        /// <summary>
        /// Reliable, connection-based byte stream, such as TCP.
        /// </summary>
        Stream = SOCK_STREAM,
        /// <summary>
        /// Connectionless, unreliable messages of a fixed maximum length, such as UDP.
        /// </summary>
        Datagram = SOCK_DGRAM,
        /// <summary>
        /// Raw access to the underlying transport protocol.
        /// </summary>
        Raw = SOCK_RAW,
        /// <summary>
        /// Reliable message datagram.
        /// </summary>
        ReliableDatagramMessage = SOCK_RDM,
        /// <summary>
        /// Reliable, sequenced packets.
        /// </summary>
        SequencedPacketStream = SOCK_SEQPACKET
    };

    /// <summary>
    /// The protocol of a socket.
    /// </summary>
    enum class ProtocolType : Int32
    {
        /// <summary>
        /// Let the provider choose the protocol for the address family and socket type.
        /// </summary>
        Unspecified = 0,
        /// <summary>
        /// Internet Control Message Protocol.
        /// </summary>
        Icmp = IPPROTO_ICMP,
        /// <summary>
        /// Transmission Control Protocol.
        /// </summary>
        Tcp = IPPROTO_TCP,
        /// <summary>
        /// User Datagram Protocol.
        /// </summary>
        UserDatagram = IPPROTO_UDP,
        /// <summary>
        /// User Datagram Protocol.
        /// </summary>
        Udp = IPPROTO_UDP,
        /// <summary>
        /// Internet Control Message Protocol for IPv6.
        /// </summary>
        IcmpV6 = IPPROTO_ICMPV6
    };

    /// <summary>
    /// Selects which direction of a connection Socket::Shutdown disables.
    /// </summary>
    enum class ShutdownFlag : Int32
    {
        /// <summary>
        /// Disable further receives.
        /// </summary>
        Receive = SD_RECEIVE,
        /// <summary>
        /// Disable further sends. For TCP, a FIN is sent once queued data has been
        /// delivered.
        /// </summary>
        Send = SD_SEND,
        /// <summary>
        /// Disable both sends and receives.
        /// </summary>
        Both = SD_BOTH
    };

    /// <summary>
    /// Flags that modify a send or receive call.
    /// </summary>
    enum class MessageFlags : UInt32
    {
        /// <summary>
        /// No flags.
        /// </summary>
        None = 0,
        /// <summary>
        /// Process out-of-band data.
        /// </summary>
        OutOfBand = MSG_OOB,
        /// <summary>
        /// Copy incoming data without removing it from the queue. Synchronous receives
        /// only.
        /// </summary>
        Peek = MSG_PEEK,
        /// <summary>
        /// Do not subject the data to routing.
        /// </summary>
        DontRoute = MSG_DONTROUTE,
        /// <summary>
        /// Complete a receive only when the buffer is full, the connection closes or an
        /// error occurs.
        /// </summary>
        WaitAll = MSG_WAITALL
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( MessageFlags, UInt32 );

    /// <summary>
    /// A socket address: an IP address and port for the IPv4 and IPv6 families, or any
    /// other address that fits in a SOCKADDR_STORAGE.
    /// </summary>
    /// <remarks>
    /// Address is a value type and is cheap to copy. Ports are exposed in host byte
    /// order.
    /// </remarks>
    class Address
    {
        friend class Socket;
        SOCKADDR_STORAGE storage_{};
        int length_ = 0;
    public:
        /// <summary>
        /// The largest address, in bytes, that an Address can hold.
        /// </summary>
        static constexpr int Capacity = static_cast<int>( sizeof( SOCKADDR_STORAGE ) );

        /// <summary>
        /// Creates an empty address.
        /// </summary>
        Address( ) noexcept = default;

        /// <summary>
        /// Creates an address from a native socket address.
        /// </summary>
        /// <param name="address">
        /// The native address to copy.
        /// </param>
        /// <param name="length">
        /// The size of the native address in bytes.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The address is null, or the length is not between 1 and Capacity.
        /// </exception>
        Address( const sockaddr* address, int length )
        {
            if ( !address || length <= 0 || length > Capacity )
            {
                throw std::invalid_argument( "Invalid socket address" );
            }
            MemCopy( reinterpret_cast<char*>( &storage_ ), reinterpret_cast<const char*>( address ), static_cast<size_t>( length ) );
            length_ = length;
        }

        /// <summary>
        /// Creates an address from a numeric IPv4 or IPv6 address string.
        /// </summary>
        /// <param name="address">
        /// A literal such as "192.168.1.10", "::1" or "fe80::1%12". Names are not
        /// resolved, see Resolve.
        /// </param>
        /// <param name="port">
        /// The port number in host byte order.
        /// </param>
        /// <exception cref="std::system_error">
        /// The string is not a valid numeric address.
        /// </exception>
        HCC_EXPORT Address( const wchar_t* address, UInt16 port );

        /// <summary>
        /// Creates an address from a numeric IPv4 or IPv6 address string.
        /// </summary>
        /// <param name="address">
        /// A literal such as "192.168.1.10" or "::1".
        /// </param>
        /// <param name="port">
        /// The port number in host byte order.
        /// </param>
        /// <exception cref="std::system_error">
        /// The string is not a valid numeric address.
        /// </exception>
        Address( const WideString& address, UInt16 port )
            : Address( address.c_str( ), port )
        {
        }

        /// <summary>
        /// Creates the wildcard address, which accepts connections on every local
        /// interface.
        /// </summary>
        /// <param name="family">
        /// AddressFamily::InterNetwork or AddressFamily::InterNetworkV6.
        /// </param>
        /// <param name="port">
        /// The port number in host byte order. Zero lets the system choose a port on
        /// bind.
        /// </param>
        /// <returns>
        /// The wildcard address for the family.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The family is not IPv4 or IPv6.
        /// </exception>
        [[nodiscard]] static Address Any( AddressFamily family, UInt16 port = 0 )
        {
            Address result;
            if ( family == AddressFamily::InterNetwork )
            {
                auto* address = reinterpret_cast<sockaddr_in*>( &result.storage_ );
                address->sin_family = AF_INET;
                address->sin_port = std::byteswap( port );
                result.length_ = static_cast<int>( sizeof( sockaddr_in ) );
            }
            else if ( family == AddressFamily::InterNetworkV6 )
            {
                auto* address = reinterpret_cast<sockaddr_in6*>( &result.storage_ );
                address->sin6_family = AF_INET6;
                address->sin6_port = std::byteswap( port );
                result.length_ = static_cast<int>( sizeof( sockaddr_in6 ) );
            }
            else
            {
                throw std::invalid_argument( "Only the IPv4 and IPv6 address families are supported" );
            }
            return result;
        }

        /// <summary>
        /// Creates the loopback address, 127.0.0.1 or ::1.
        /// </summary>
        /// <param name="family">
        /// AddressFamily::InterNetwork or AddressFamily::InterNetworkV6.
        /// </param>
        /// <param name="port">
        /// The port number in host byte order.
        /// </param>
        /// <returns>
        /// The loopback address for the family.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The family is not IPv4 or IPv6.
        /// </exception>
        [[nodiscard]] static Address Loopback( AddressFamily family, UInt16 port = 0 )
        {
            Address result = Any( family, port );
            if ( family == AddressFamily::InterNetwork )
            {
                reinterpret_cast<sockaddr_in*>( &result.storage_ )->sin_addr.s_addr = std::byteswap( static_cast<UInt32>( INADDR_LOOPBACK ) );
            }
            else
            {
                reinterpret_cast<sockaddr_in6*>( &result.storage_ )->sin6_addr.u.Byte[ 15 ] = 1;
            }
            return result;
        }

        /// <summary>
        /// Resolves a host name to its addresses.
        /// </summary>
        /// <param name="host">
        /// A host name or numeric address.
        /// </param>
        /// <param name="port">
        /// The port number in host byte order.
        /// </param>
        /// <param name="family">
        /// Restricts the result to one family, or AddressFamily::Unspecified for all.
        /// </param>
        /// <param name="socketType">
        /// The socket type the addresses will be used with.
        /// </param>
        /// <returns>
        /// The resolved addresses in the order returned by the system. Never empty.
        /// </returns>
        /// <remarks>
        /// This call blocks while the name is resolved. Do not call it on a worker thread
        /// that must stay responsive.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The name could not be resolved.
        /// </exception>
        [[nodiscard]] HCC_EXPORT static std::vector<Address> Resolve( const wchar_t* host, UInt16 port, AddressFamily family = AddressFamily::Unspecified, SocketType socketType = SocketType::Stream );

        /// <summary>
        /// Gets the address family.
        /// </summary>
        /// <returns>
        /// The family, or AddressFamily::Unspecified for an empty address.
        /// </returns>
        [[nodiscard]] AddressFamily Family( ) const noexcept
        {
            return static_cast<AddressFamily>( storage_.ss_family );
        }

        /// <summary>
        /// Gets the port number.
        /// </summary>
        /// <returns>
        /// The port in host byte order, or zero when the family has no port.
        /// </returns>
        [[nodiscard]] UInt16 Port( ) const noexcept
        {
            if ( storage_.ss_family == AF_INET )
            {
                return std::byteswap( reinterpret_cast<const sockaddr_in*>( &storage_ )->sin_port );
            }
            if ( storage_.ss_family == AF_INET6 )
            {
                return std::byteswap( reinterpret_cast<const sockaddr_in6*>( &storage_ )->sin6_port );
            }
            return 0;
        }

        /// <summary>
        /// Sets the port number.
        /// </summary>
        /// <param name="port">
        /// The port in host byte order. Ignored when the family has no port.
        /// </param>
        void SetPort( UInt16 port ) noexcept
        {
            if ( storage_.ss_family == AF_INET )
            {
                reinterpret_cast<sockaddr_in*>( &storage_ )->sin_port = std::byteswap( port );
            }
            else if ( storage_.ss_family == AF_INET6 )
            {
                reinterpret_cast<sockaddr_in6*>( &storage_ )->sin6_port = std::byteswap( port );
            }
        }

        /// <summary>
        /// Indicates whether the address is empty.
        /// </summary>
        /// <returns>
        /// True when no address has been assigned.
        /// </returns>
        [[nodiscard]] bool empty( ) const noexcept
        {
            return length_ == 0;
        }

        /// <summary>
        /// Gets the native socket address.
        /// </summary>
        /// <returns>
        /// A pointer to size() bytes.
        /// </returns>
        [[nodiscard]] const sockaddr* data( ) const noexcept
        {
            return reinterpret_cast<const sockaddr*>( &storage_ );
        }

        /// <summary>
        /// Gets the size of the native socket address.
        /// </summary>
        /// <returns>
        /// The size in bytes, or zero for an empty address.
        /// </returns>
        [[nodiscard]] int size( ) const noexcept
        {
            return length_;
        }

        /// <summary>
        /// Formats the address as text.
        /// </summary>
        /// <returns>
        /// For example "127.0.0.1:8080" or "[::1]:8080". The port is omitted when it is
        /// zero.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The address cannot be formatted.
        /// </exception>
        [[nodiscard]] HCC_EXPORT WideString ToString( ) const;

        /// <summary>
        /// Compares two addresses byte for byte.
        /// </summary>
        /// <param name="other">
        /// The address to compare with.
        /// </param>
        /// <returns>
        /// True when both addresses have the same length and contents.
        /// </returns>
        [[nodiscard]] bool operator == ( const Address& other ) const noexcept
        {
            return length_ == other.length_ && MemCmp( reinterpret_cast<const char*>( &storage_ ), reinterpret_cast<const char*>( &other.storage_ ), static_cast<size_t>( length_ ) ) == 0;
        }
    };

    namespace Internal
    {
        class SocketIoAwaiter;
        class AcceptAwaiter;
        template<typename Handler>
        class SocketHandlerOperation;
        template<typename Handler>
        class AcceptHandlerOperation;
    }

    /// <summary>
    /// A Windows Sockets 2 socket with synchronous and asynchronous operations.
    /// </summary>
    /// <remarks>
    /// A Socket created without a context supports the synchronous functions. A Socket
    /// created with an IO::Context, or attached to one with AssociateWith, also supports
    /// the asynchronous functions, and the two kinds can be mixed on the same socket.
    /// <list type="bullet">
    /// <item>
    /// <description>
    /// Synchronous functions, such as Connect, Send and Receive, block the calling thread
    /// and throw std::system_error on failure.
    /// </description>
    /// </item>
    /// <item>
    /// <description>
    /// Awaitable functions, such as ConnectAsync, SendAsync and ReceiveAsync, are for
    /// coroutines. They report the outcome as a value instead of throwing, and allocate
    /// nothing.
    /// </description>
    /// </item>
    /// <item>
    /// <description>
    /// Callback functions, such as BeginConnect, BeginSend and BeginReceive, call a
    /// handler on a worker thread of the context, never from inside the function that
    /// started them.
    /// </description>
    /// </item>
    /// </list>
    /// <para>
    /// Asynchronous operations use overlapped I/O on the context's completion port:
    /// AcceptEx, ConnectEx, DisconnectEx, WSARecv, WSASend, WSARecvFrom and WSASendTo. An
    /// operation that the kernel completes immediately lets an awaiting coroutine
    /// continue without a thread switch.
    /// </para>
    /// <para>
    /// Buffers and Address objects passed to an asynchronous operation must stay valid
    /// until it completes, and a Socket object must not be destroyed or moved while a
    /// coroutine is awaiting one of its operations. Closing the socket, or stopping the
    /// context, cancels pending operations, which then complete with
    /// WinError::OperationAborted. A receive that completes successfully with zero bytes
    /// on a stream socket means that the peer closed its side of the connection.
    /// </para>
    /// <para>
    /// Thread safety. Different sockets can be used from different threads freely. One
    /// socket may have a send and a receive in progress at the same time, but do not
    /// start two sends, or two receives, concurrently on a stream socket, because their
    /// data would interleave. Close and the move operations must not race with other
    /// calls on the same object.
    /// </para>
    /// <example>
    /// <code language="cpp">
    /// using namespace Harlinn::Common::Core;
    /// using namespace Harlinn::Common::Core::IO::Net::Sockets;
    ///
    /// IO::Task&lt;void&gt; Serve( Socket connection )
    /// {
    ///     auto buffer = connection.RequireContext( ).Buffers( ).Acquire( );
    ///     for ( ;; )
    ///     {
    ///         auto received = co_await connection.ReceiveAsync( buffer );
    ///         if ( !received || received.BytesTransferred == 0 ) break;
    ///         auto sent = co_await connection.SendAsync(
    ///             buffer.data( ), received.BytesTransferred );
    ///         if ( !sent ) break;
    ///     }
    /// }
    ///
    /// IO::Task&lt;void&gt; Listen( IO::Context&amp; context, UInt16 port )
    /// {
    ///     Socket listener( context, AddressFamily::InterNetwork,
    ///         SocketType::Stream, ProtocolType::Tcp );
    ///     listener.Bind( Address::Any( AddressFamily::InterNetwork, port ) );
    ///     listener.Listen( );
    ///     for ( ;; )
    ///     {
    ///         auto accepted = co_await listener.AcceptAsync( );
    ///         if ( !accepted ) break;
    ///         context.Spawn( Serve( std::move( accepted.Connection ) ) );
    ///     }
    /// }
    /// </code>
    /// </example>
    /// </remarks>
    class Socket : public ContextObject
    {
        friend class Internal::SocketIoAwaiter;
        friend class Internal::AcceptAwaiter;
        template<typename Handler>
        friend class Internal::SocketHandlerOperation;
        template<typename Handler>
        friend class Internal::AcceptHandlerOperation;

        std::atomic<SOCKET> socket_{ INVALID_SOCKET };
        bool skipCompletionPortOnSuccess_ = false;
        AddressFamily family_ = AddressFamily::Unspecified;
        SocketType type_ = SocketType::Stream;
        ProtocolType protocol_ = ProtocolType::Unspecified;

        HCC_EXPORT DWORD InitiateReceive( OVERLAPPED* overlapped, void* buffer, UInt32 size, MessageFlags flags ) const noexcept;
        HCC_EXPORT DWORD InitiateSend( OVERLAPPED* overlapped, const void* buffer, UInt32 size, MessageFlags flags ) const noexcept;
        HCC_EXPORT DWORD InitiateReceiveFrom( OVERLAPPED* overlapped, void* buffer, UInt32 size, Address& from, MessageFlags flags ) const noexcept;
        HCC_EXPORT DWORD InitiateSendTo( OVERLAPPED* overlapped, const void* buffer, UInt32 size, const Address& to, MessageFlags flags ) const noexcept;
        HCC_EXPORT DWORD InitiateConnect( OVERLAPPED* overlapped, const Address& address ) const noexcept;
        HCC_EXPORT DWORD InitiateDisconnect( OVERLAPPED* overlapped, bool reuseSocket ) const noexcept;
        HCC_EXPORT DWORD InitiateAccept( OVERLAPPED* overlapped, SOCKET acceptSocket, void* addressBuffer ) const noexcept;

        // Translates the completion of a socket operation, and finishes a connect.
        HCC_EXPORT static IoResult CompleteIo( SOCKET socket, bool updateConnectContext, DWORD errorCode, DWORD numberOfBytesTransferred ) noexcept;
        // Translates the completion of an accept, and makes the accepted socket usable or closes it.
        HCC_EXPORT static IoResult CompleteAccept( SOCKET listener, Socket& accepted, DWORD errorCode ) noexcept;

        template<typename Handler, typename Initiator>
        void BeginIo( Handler&& handler, bool updateConnectContext, Initiator&& initiator ) const;
    protected:
        HCC_EXPORT void CancelPendingOperations( ) noexcept override;
    public:
        /// <summary>
        /// The number of bytes AcceptEx needs for the two addresses it stores.
        /// </summary>
        static constexpr size_t AcceptAddressBufferSize = 2 * ( sizeof( SOCKADDR_STORAGE ) + 16 );

        /// <summary>
        /// Creates a Socket object that does not hold a socket.
        /// </summary>
        Socket( ) noexcept = default;

        /// <summary>
        /// Opens a socket for synchronous use.
        /// </summary>
        /// <param name="family">
        /// The address family.
        /// </param>
        /// <param name="type">
        /// The socket type.
        /// </param>
        /// <param name="protocol">
        /// The protocol.
        /// </param>
        /// <exception cref="std::system_error">
        /// The socket could not be created.
        /// </exception>
        Socket( AddressFamily family, SocketType type, ProtocolType protocol = ProtocolType::Unspecified )
        {
            Open( family, type, protocol );
        }

        /// <summary>
        /// Opens a socket for synchronous and asynchronous use.
        /// </summary>
        /// <param name="context">
        /// The context that delivers the completions of asynchronous operations. It must
        /// outlive the socket.
        /// </param>
        /// <param name="family">
        /// The address family.
        /// </param>
        /// <param name="type">
        /// The socket type.
        /// </param>
        /// <param name="protocol">
        /// The protocol.
        /// </param>
        /// <exception cref="std::system_error">
        /// The socket could not be created.
        /// </exception>
        Socket( Context& context, AddressFamily family, SocketType type, ProtocolType protocol = ProtocolType::Unspecified )
        {
            Open( context, family, type, protocol );
        }

        /// <summary>
        /// Takes ownership of another socket, including its association with a context.
        /// </summary>
        /// <param name="other">
        /// The socket to move from, which is left closed.
        /// </param>
        HCC_EXPORT Socket( Socket&& other ) noexcept;

        /// <summary>
        /// Closes this socket and takes ownership of another.
        /// </summary>
        /// <param name="other">
        /// The socket to move from, which is left closed.
        /// </param>
        /// <returns>
        /// This socket.
        /// </returns>
        HCC_EXPORT Socket& operator = ( Socket&& other ) noexcept;

        /// <summary>
        /// Closes the socket.
        /// </summary>
        ~Socket( ) override
        {
            Close( );
        }

        /// <summary>
        /// Opens a socket for synchronous use, closing any socket currently held.
        /// </summary>
        /// <param name="family">
        /// The address family.
        /// </param>
        /// <param name="type">
        /// The socket type.
        /// </param>
        /// <param name="protocol">
        /// The protocol.
        /// </param>
        /// <exception cref="std::system_error">
        /// The socket could not be created.
        /// </exception>
        HCC_EXPORT void Open( AddressFamily family, SocketType type, ProtocolType protocol = ProtocolType::Unspecified );

        /// <summary>
        /// Opens a socket for synchronous and asynchronous use, closing any socket
        /// currently held.
        /// </summary>
        /// <param name="context">
        /// The context that delivers the completions of asynchronous operations.
        /// </param>
        /// <param name="family">
        /// The address family.
        /// </param>
        /// <param name="type">
        /// The socket type.
        /// </param>
        /// <param name="protocol">
        /// The protocol.
        /// </param>
        /// <exception cref="std::system_error">
        /// The socket could not be created.
        /// </exception>
        void Open( Context& context, AddressFamily family, SocketType type, ProtocolType protocol = ProtocolType::Unspecified )
        {
            Open( family, type, protocol );
            try
            {
                AssociateWith( context );
            }
            catch ( ... )
            {
                Close( );
                throw;
            }
        }

        /// <summary>
        /// Takes ownership of a native socket, closing any socket currently held.
        /// </summary>
        /// <param name="socket">
        /// A socket created with WSA_FLAG_OVERLAPPED if it is to be used asynchronously.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The socket is INVALID_SOCKET.
        /// </exception>
        HCC_EXPORT void Assign( SOCKET socket );

        /// <summary>
        /// Enables the asynchronous functions by associating the socket with a context.
        /// </summary>
        /// <param name="context">
        /// The context that delivers the completions. It must outlive the socket.
        /// </param>
        /// <remarks>
        /// A socket can be associated once, with one context. Sockets returned by Accept
        /// and AcceptAsync on an associated listener are already associated.
        /// </remarks>
        /// <exception cref="std::logic_error">
        /// The socket is closed, or is already associated with a context.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The socket could not be associated with the completion port.
        /// </exception>
        HCC_EXPORT void AssociateWith( Context& context );

        /// <summary>
        /// Closes the socket. Does nothing when the socket is not open.
        /// </summary>
        /// <remarks>
        /// Pending asynchronous operations complete with WinError::OperationAborted.
        /// </remarks>
        HCC_EXPORT void Close( ) noexcept;

        /// <summary>
        /// Releases ownership of the native socket without closing it.
        /// </summary>
        /// <returns>
        /// The native socket, or INVALID_SOCKET. It remains associated with its
        /// completion port.
        /// </returns>
        HCC_EXPORT SOCKET Release( ) noexcept;

        /// <summary>
        /// Gets the native socket.
        /// </summary>
        /// <returns>
        /// The native socket, or INVALID_SOCKET when the socket is not open.
        /// </returns>
        [[nodiscard]] SOCKET Handle( ) const noexcept
        {
            return socket_.load( std::memory_order_relaxed );
        }

        /// <summary>
        /// Indicates whether the socket is open.
        /// </summary>
        /// <returns>
        /// True when the object holds a socket.
        /// </returns>
        [[nodiscard]] bool IsOpen( ) const noexcept
        {
            return Handle( ) != INVALID_SOCKET;
        }

        /// <summary>
        /// Indicates whether the socket is open.
        /// </summary>
        /// <returns>
        /// True when the object holds a socket.
        /// </returns>
        explicit operator bool( ) const noexcept
        {
            return IsOpen( );
        }

        /// <summary>
        /// Gets the address family the socket was opened with.
        /// </summary>
        /// <returns>
        /// The address family.
        /// </returns>
        [[nodiscard]] AddressFamily Family( ) const noexcept
        {
            return family_;
        }

        /// <summary>
        /// Gets the socket type the socket was opened with.
        /// </summary>
        /// <returns>
        /// The socket type.
        /// </returns>
        [[nodiscard]] SocketType Type( ) const noexcept
        {
            return type_;
        }

        /// <summary>
        /// Gets the protocol the socket was opened with.
        /// </summary>
        /// <returns>
        /// The protocol.
        /// </returns>
        [[nodiscard]] ProtocolType Protocol( ) const noexcept
        {
            return protocol_;
        }

        // ---------------------------------------------------------------
        // Synchronous operations
        // ---------------------------------------------------------------

        /// <summary>
        /// Assigns a local address to the socket.
        /// </summary>
        /// <param name="address">
        /// The local address. Use Address::Any with port zero to let the system choose.
        /// </param>
        /// <exception cref="std::system_error">
        /// The address could not be assigned, for example because it is in use.
        /// </exception>
        HCC_EXPORT void Bind( const Address& address ) const;

        /// <summary>
        /// Starts listening for incoming connections.
        /// </summary>
        /// <param name="backlog">
        /// The maximum length of the queue of pending connections.
        /// </param>
        /// <exception cref="std::system_error">
        /// The socket could not be placed in the listening state.
        /// </exception>
        HCC_EXPORT void Listen( int backlog = SOMAXCONN ) const;

        /// <summary>
        /// Blocks until a connection arrives, and accepts it.
        /// </summary>
        /// <returns>
        /// The connected socket, associated with the same context as this socket, if any.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The accept failed, for example because the listener was closed.
        /// </exception>
        [[nodiscard]] HCC_EXPORT Socket Accept( ) const;

        /// <summary>
        /// Blocks until the connection to a remote address is established.
        /// </summary>
        /// <param name="address">
        /// The remote address.
        /// </param>
        /// <exception cref="std::system_error">
        /// The connection could not be established.
        /// </exception>
        HCC_EXPORT void Connect( const Address& address ) const;

        /// <summary>
        /// Sends data.
        /// </summary>
        /// <param name="buffer">
        /// The data to send.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// The number of bytes sent, which can be less than size on a non-blocking
        /// socket.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The send failed.
        /// </exception>
        HCC_EXPORT size_t Send( const void* buffer, size_t size, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Sends an entire buffer on a stream socket, calling Send until everything has
        /// been sent.
        /// </summary>
        /// <param name="buffer">
        /// The data to send.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <exception cref="std::system_error">
        /// A send failed before all data was sent.
        /// </exception>
        HCC_EXPORT void SendAll( const void* buffer, size_t size ) const;

        /// <summary>
        /// Receives data.
        /// </summary>
        /// <param name="buffer">
        /// Receives the data.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// The number of bytes received. Zero on a stream socket means that the peer
        /// closed the connection.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The receive failed.
        /// </exception>
        HCC_EXPORT size_t Receive( void* buffer, size_t size, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Sends a datagram to an address.
        /// </summary>
        /// <param name="buffer">
        /// The data to send.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="to">
        /// The destination address.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// The number of bytes sent.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The send failed.
        /// </exception>
        HCC_EXPORT size_t SendTo( const void* buffer, size_t size, const Address& to, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Receives a datagram and the address it was sent from.
        /// </summary>
        /// <param name="buffer">
        /// Receives the data.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="from">
        /// Receives the address of the sender.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// The number of bytes received.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The receive failed, or the datagram was larger than the buffer.
        /// </exception>
        HCC_EXPORT size_t ReceiveFrom( void* buffer, size_t size, Address& from, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Disables sends, receives, or both.
        /// </summary>
        /// <param name="how">
        /// The direction to disable.
        /// </param>
        /// <exception cref="std::system_error">
        /// The shutdown failed, for example because the socket is not connected.
        /// </exception>
        HCC_EXPORT void Shutdown( ShutdownFlag how = ShutdownFlag::Both ) const;

        /// <summary>
        /// Gets the local address of the socket.
        /// </summary>
        /// <returns>
        /// The address the socket is bound to.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The socket is not bound.
        /// </exception>
        [[nodiscard]] HCC_EXPORT Address LocalAddress( ) const;

        /// <summary>
        /// Gets the address of the peer the socket is connected to.
        /// </summary>
        /// <returns>
        /// The remote address.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The socket is not connected.
        /// </exception>
        [[nodiscard]] HCC_EXPORT Address RemoteAddress( ) const;

        /// <summary>
        /// Gets the number of bytes that can be read without blocking.
        /// </summary>
        /// <returns>
        /// The amount of data pending. For a datagram socket, the size of the first
        /// queued datagram.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The query failed.
        /// </exception>
        [[nodiscard]] HCC_EXPORT UInt32 BytesAvailable( ) const;

        /// <summary>
        /// Sets a socket option from raw bytes.
        /// </summary>
        /// <param name="level">
        /// The level at which the option is defined, for example SOL_SOCKET or
        /// IPPROTO_TCP.
        /// </param>
        /// <param name="name">
        /// The option name.
        /// </param>
        /// <param name="value">
        /// The option value.
        /// </param>
        /// <param name="size">
        /// The size of the option value in bytes.
        /// </param>
        /// <exception cref="std::system_error">
        /// The option could not be set.
        /// </exception>
        HCC_EXPORT void SetOption( int level, int name, const void* value, int size ) const;

        /// <summary>
        /// Gets a socket option as raw bytes.
        /// </summary>
        /// <param name="level">
        /// The level at which the option is defined.
        /// </param>
        /// <param name="name">
        /// The option name.
        /// </param>
        /// <param name="value">
        /// Receives the option value.
        /// </param>
        /// <param name="size">
        /// The size of the value buffer in bytes.
        /// </param>
        /// <returns>
        /// The number of bytes written to value.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The option could not be retrieved.
        /// </exception>
        HCC_EXPORT int GetOption( int level, int name, void* value, int size ) const;

        /// <summary>
        /// Sets a socket option.
        /// </summary>
        /// <typeparam name="T">
        /// The trivially copyable type of the option value, for example BOOL, int or
        /// linger.
        /// </typeparam>
        /// <param name="level">
        /// The level at which the option is defined.
        /// </param>
        /// <param name="name">
        /// The option name.
        /// </param>
        /// <param name="value">
        /// The option value.
        /// </param>
        /// <exception cref="std::system_error">
        /// The option could not be set.
        /// </exception>
        template<typename T>
            requires std::is_trivially_copyable_v<T>
        void SetOption( int level, int name, const T& value ) const
        {
            SetOption( level, name, &value, static_cast<int>( sizeof( T ) ) );
        }

        /// <summary>
        /// Gets a socket option.
        /// </summary>
        /// <typeparam name="T">
        /// The trivially copyable type of the option value.
        /// </typeparam>
        /// <param name="level">
        /// The level at which the option is defined.
        /// </param>
        /// <param name="name">
        /// The option name.
        /// </param>
        /// <returns>
        /// The option value.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The option could not be retrieved.
        /// </exception>
        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] T GetOption( int level, int name ) const
        {
            T value{};
            GetOption( level, name, &value, static_cast<int>( sizeof( T ) ) );
            return value;
        }

        /// <summary>
        /// Enables or disables the Nagle algorithm on a TCP socket.
        /// </summary>
        /// <param name="value">
        /// True to send small segments immediately.
        /// </param>
        void SetNoDelay( bool value ) const
        {
            SetOption<BOOL>( IPPROTO_TCP, TCP_NODELAY, value ? TRUE : FALSE );
        }

        /// <summary>
        /// Allows the socket to bind to an address that is already in use.
        /// </summary>
        /// <param name="value">
        /// True to allow reuse. Call before Bind.
        /// </param>
        void SetReuseAddress( bool value ) const
        {
            SetOption<BOOL>( SOL_SOCKET, SO_REUSEADDR, value ? TRUE : FALSE );
        }

        /// <summary>
        /// Prevents other sockets from binding to the same address and port.
        /// </summary>
        /// <param name="value">
        /// True to require exclusive use. Call before Bind. Recommended for servers.
        /// </param>
        void SetExclusiveAddressUse( bool value ) const
        {
            SetOption<BOOL>( SOL_SOCKET, SO_EXCLUSIVEADDRUSE, value ? TRUE : FALSE );
        }

        /// <summary>
        /// Enables or disables TCP keep-alive probes.
        /// </summary>
        /// <param name="value">
        /// True to enable keep-alive.
        /// </param>
        void SetKeepAlive( bool value ) const
        {
            SetOption<BOOL>( SOL_SOCKET, SO_KEEPALIVE, value ? TRUE : FALSE );
        }

        /// <summary>
        /// Allows a datagram socket to send to broadcast addresses.
        /// </summary>
        /// <param name="value">
        /// True to allow broadcast.
        /// </param>
        void SetBroadcast( bool value ) const
        {
            SetOption<BOOL>( SOL_SOCKET, SO_BROADCAST, value ? TRUE : FALSE );
        }

        /// <summary>
        /// Lets an IPv6 socket also accept and connect to IPv4 addresses.
        /// </summary>
        /// <param name="value">
        /// True for dual mode. Call before Bind or Connect.
        /// </param>
        void SetDualMode( bool value ) const
        {
            SetOption<DWORD>( IPPROTO_IPV6, IPV6_V6ONLY, value ? 0 : 1 );
        }

        /// <summary>
        /// Controls what Close does when unsent data remains.
        /// </summary>
        /// <param name="enabled">
        /// True to make Close wait for the data to be sent, up to the timeout. A timeout
        /// of zero aborts the connection.
        /// </param>
        /// <param name="seconds">
        /// The linger timeout in seconds.
        /// </param>
        void SetLinger( bool enabled, UInt16 seconds ) const
        {
            linger value{};
            value.l_onoff = enabled ? 1 : 0;
            value.l_linger = seconds;
            SetOption( SOL_SOCKET, SO_LINGER, value );
        }

        /// <summary>
        /// Sets the size of the receive buffer.
        /// </summary>
        /// <param name="bytes">
        /// The buffer size in bytes.
        /// </param>
        void SetReceiveBufferSize( int bytes ) const
        {
            SetOption<int>( SOL_SOCKET, SO_RCVBUF, bytes );
        }

        /// <summary>
        /// Sets the size of the send buffer.
        /// </summary>
        /// <param name="bytes">
        /// The buffer size in bytes.
        /// </param>
        void SetSendBufferSize( int bytes ) const
        {
            SetOption<int>( SOL_SOCKET, SO_SNDBUF, bytes );
        }

        /// <summary>
        /// Sets the timeout of the synchronous receive functions.
        /// </summary>
        /// <param name="timeout">
        /// The timeout. Zero means no timeout. Does not affect asynchronous operations.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The timeout is negative or too large.
        /// </exception>
        void SetReceiveTimeout( const TimeSpan& timeout ) const
        {
            SetOption<DWORD>( SOL_SOCKET, SO_RCVTIMEO, Core::Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
        }

        /// <summary>
        /// Sets the timeout of the synchronous send functions.
        /// </summary>
        /// <param name="timeout">
        /// The timeout. Zero means no timeout. Does not affect asynchronous operations.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The timeout is negative or too large.
        /// </exception>
        void SetSendTimeout( const TimeSpan& timeout ) const
        {
            SetOption<DWORD>( SOL_SOCKET, SO_SNDTIMEO, Core::Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
        }

        /// <summary>
        /// Selects blocking or non-blocking mode for the synchronous functions.
        /// </summary>
        /// <param name="value">
        /// True for blocking mode, which is the default.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mode could not be changed.
        /// </exception>
        HCC_EXPORT void SetBlocking( bool value ) const;

        // ---------------------------------------------------------------
        // Awaitable operations
        // ---------------------------------------------------------------

        /// <summary>
        /// Accepts a connection.
        /// </summary>
        /// <returns>
        /// An awaitable that yields an AcceptResult holding the connected socket,
        /// associated with the same context.
        /// </returns>
        [[nodiscard]] inline Internal::AcceptAwaiter AcceptAsync( ) const;

        /// <summary>
        /// Connects to a remote address.
        /// </summary>
        /// <param name="address">
        /// The remote address. It is copied. An unbound socket is bound to a
        /// system-chosen local address first.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter ConnectAsync( const Address& address ) const;

        /// <summary>
        /// Sends data.
        /// </summary>
        /// <param name="buffer">
        /// The data to send. Must stay valid until the operation completes.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult with the number of bytes sent.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter SendAsync( const void* buffer, UInt32 size, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Receives data.
        /// </summary>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the operation completes.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult. Success with zero bytes on a stream
        /// socket means the peer closed the connection.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter ReceiveAsync( void* buffer, UInt32 size, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Receives data into a pooled buffer.
        /// </summary>
        /// <param name="buffer">
        /// Receives up to buffer.size() bytes. Must stay valid until the operation
        /// completes.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter ReceiveAsync( PooledBuffer& buffer ) const;

        /// <summary>
        /// Sends a datagram to an address.
        /// </summary>
        /// <param name="buffer">
        /// The data to send. Must stay valid until the operation completes.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="to">
        /// The destination address. It is copied.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult with the number of bytes sent.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter SendToAsync( const void* buffer, UInt32 size, const Address& to, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Receives a datagram and the address it was sent from.
        /// </summary>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the operation completes.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="from">
        /// Receives the address of the sender. Must stay valid until the operation
        /// completes.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter ReceiveFromAsync( void* buffer, UInt32 size, Address& from, MessageFlags flags = MessageFlags::None ) const;

        /// <summary>
        /// Disconnects a connected socket.
        /// </summary>
        /// <param name="reuseSocket">
        /// True to leave the socket ready to be passed to another ConnectAsync or accept.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] inline Internal::SocketIoAwaiter DisconnectAsync( bool reuseSocket = false ) const;

        // ---------------------------------------------------------------
        // Callback operations
        // ---------------------------------------------------------------

        /// <summary>
        /// Accepts a connection and calls a handler with the connected socket.
        /// </summary>
        /// <typeparam name="Handler">
        /// A callable taking (IoResult, Socket). The socket is closed when the accept
        /// failed.
        /// </typeparam>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The socket for the incoming connection could not be created.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult, Socket>
        void BeginAccept( Handler&& handler ) const;

        /// <summary>
        /// Connects to a remote address and calls a handler when the attempt completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="address">
        /// The remote address.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginConnect( const Address& address, Handler&& handler ) const
        {
            BeginIo( std::forward<Handler>( handler ), true, [ this, &address ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateConnect( overlapped, address );
            } );
        }

        /// <summary>
        /// Sends data and calls a handler when the send completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// The data to send. Must stay valid until the handler is called.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginSend( const void* buffer, UInt32 size, Handler&& handler, MessageFlags flags = MessageFlags::None ) const
        {
            BeginIo( std::forward<Handler>( handler ), false, [ this, buffer, size, flags ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateSend( overlapped, buffer, size, flags );
            } );
        }

        /// <summary>
        /// Receives data and calls a handler when the receive completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the handler is called.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginReceive( void* buffer, UInt32 size, Handler&& handler, MessageFlags flags = MessageFlags::None ) const
        {
            BeginIo( std::forward<Handler>( handler ), false, [ this, buffer, size, flags ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateReceive( overlapped, buffer, size, flags );
            } );
        }

        /// <summary>
        /// Sends a datagram to an address and calls a handler when the send completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// The data to send. Must stay valid until the handler is called.
        /// </param>
        /// <param name="size">
        /// The number of bytes to send.
        /// </param>
        /// <param name="to">
        /// The destination address.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginSendTo( const void* buffer, UInt32 size, const Address& to, Handler&& handler, MessageFlags flags = MessageFlags::None ) const
        {
            BeginIo( std::forward<Handler>( handler ), false, [ this, buffer, size, &to, flags ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateSendTo( overlapped, buffer, size, to, flags );
            } );
        }

        /// <summary>
        /// Receives a datagram and its source address, and calls a handler when the
        /// receive completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the handler is called.
        /// </param>
        /// <param name="size">
        /// The size of the buffer in bytes.
        /// </param>
        /// <param name="from">
        /// Receives the address of the sender. Must stay valid until the handler is
        /// called.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="flags">
        /// Flags that modify the call.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginReceiveFrom( void* buffer, UInt32 size, Address& from, Handler&& handler, MessageFlags flags = MessageFlags::None ) const
        {
            BeginIo( std::forward<Handler>( handler ), false, [ this, buffer, size, &from, flags ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateReceiveFrom( overlapped, buffer, size, from, flags );
            } );
        }

        /// <summary>
        /// Disconnects a connected socket and calls a handler when done.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="reuseSocket">
        /// True to leave the socket ready to be passed to another connect or accept.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The socket is not associated with a context, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginDisconnect( bool reuseSocket, Handler&& handler ) const
        {
            BeginIo( std::forward<Handler>( handler ), false, [ this, reuseSocket ]( OVERLAPPED* overlapped ) -> DWORD
            {
                return InitiateDisconnect( overlapped, reuseSocket );
            } );
        }
    };

    /// <summary>
    /// The outcome of an asynchronous accept.
    /// </summary>
    struct AcceptResult
    {
        /// <summary>
        /// The error code, or WinError::None on success.
        /// </summary>
        WinError Error = WinError::None;
        /// <summary>
        /// The connected socket. Closed when the accept failed.
        /// </summary>
        Socket Connection;

        /// <summary>
        /// Indicates whether a connection was accepted.
        /// </summary>
        /// <returns>
        /// True when Error is WinError::None.
        /// </returns>
        explicit operator bool( ) const noexcept
        {
            return Error == WinError::None;
        }

        /// <summary>
        /// Indicates whether the accept was cancelled.
        /// </summary>
        /// <returns>
        /// True when the listener was closed or the context stopped.
        /// </returns>
        [[nodiscard]] bool Cancelled( ) const noexcept
        {
            return Error == WinError::OperationAborted;
        }
    };

    namespace Internal
    {
        /// <summary>
        /// The awaiter for every socket operation except accept. It is the OVERLAPPED of
        /// the operation.
        /// </summary>
        class SocketIoAwaiter final : public IO::Internal::AwaitableOperation
        {
        public:
            enum class Kind : UInt32 { Receive, Send, ReceiveFrom, SendTo, Connect, Disconnect };
        private:
            const Socket& socket_;
            Kind kind_;
            MessageFlags flags_;
            void* buffer_;
            UInt32 size_;
            bool reuseSocket_ = false;
            Address* from_ = nullptr;
            Address address_;
        public:
            SocketIoAwaiter( const Socket& socket, Kind kind, void* buffer, UInt32 size, MessageFlags flags ) noexcept
                : AwaitableOperation( socket.GetContext( ) ), socket_( socket ), kind_( kind ), flags_( flags ), buffer_( buffer ), size_( size )
            {
            }
            SocketIoAwaiter( const Socket& socket, Kind kind, void* buffer, UInt32 size, MessageFlags flags, const Address& address ) noexcept
                : AwaitableOperation( socket.GetContext( ) ), socket_( socket ), kind_( kind ), flags_( flags ), buffer_( buffer ), size_( size ), address_( address )
            {
            }
            SocketIoAwaiter( const Socket& socket, void* buffer, UInt32 size, MessageFlags flags, Address* from ) noexcept
                : AwaitableOperation( socket.GetContext( ) ), socket_( socket ), kind_( Kind::ReceiveFrom ), flags_( flags ), buffer_( buffer ), size_( size ), from_( from )
            {
            }
            SocketIoAwaiter( const Socket& socket, bool reuseSocket ) noexcept
                : AwaitableOperation( socket.GetContext( ) ), socket_( socket ), kind_( Kind::Disconnect ), flags_( MessageFlags::None ), buffer_( nullptr ), size_( 0 ), reuseSocket_( reuseSocket )
            {
            }

            HCC_EXPORT bool await_suspend( std::coroutine_handle<> continuation );
            HCC_EXPORT IoResult await_resume( ) const noexcept;
        };

        /// <summary>
        /// The awaiter for accept. It owns the socket for the incoming connection and the
        /// AcceptEx address buffer.
        /// </summary>
        class AcceptAwaiter final : public IO::Internal::AwaitableOperation
        {
            const Socket& listener_;
            SOCKET listenerSocket_ = INVALID_SOCKET;
            Socket accepted_;
            Byte addresses_[ Socket::AcceptAddressBufferSize ];
        public:
            explicit AcceptAwaiter( const Socket& listener ) noexcept
                : AwaitableOperation( listener.GetContext( ) ), listener_( listener ), addresses_{}
            {
            }

            HCC_EXPORT bool await_suspend( std::coroutine_handle<> continuation );
            HCC_EXPORT AcceptResult await_resume( );
        };

        template<typename Handler>
        class SocketHandlerOperation final : public Operation
        {
            Handler handler_;
            SOCKET socket_;
            bool updateConnectContext_;

            static void Invoke( Operation* operation, Context& context, DWORD errorCode, DWORD numberOfBytesTransferred )
            {
                auto* self = static_cast<SocketHandlerOperation*>( operation );
                const SOCKET socket = self->socket_;
                const bool updateConnectContext = self->updateConnectContext_;
                Handler handler = IO::Internal::TakeAndRelease( context, self, self->handler_ );
                handler( Socket::CompleteIo( socket, updateConnectContext, errorCode, numberOfBytesTransferred ) );
            }
        public:
            template<typename H>
            SocketHandlerOperation( H&& handler, SOCKET socket, bool updateConnectContext )
                : Operation( &Invoke ), handler_( std::forward<H>( handler ) ), socket_( socket ), updateConnectContext_( updateConnectContext )
            {
            }
        };

        template<typename Handler>
        class AcceptHandlerOperation final : public Operation
        {
            Handler handler_;
            SOCKET listener_;
            Socket accepted_;
            Byte addresses_[ Socket::AcceptAddressBufferSize ];

            static void Invoke( Operation* operation, Context& context, DWORD errorCode, DWORD )
            {
                auto* self = static_cast<AcceptHandlerOperation*>( operation );
                const SOCKET listener = self->listener_;
                Socket accepted( std::move( self->accepted_ ) );
                Handler handler = IO::Internal::TakeAndRelease( context, self, self->handler_ );
                const auto result = Socket::CompleteAccept( listener, accepted, errorCode );
                handler( result, std::move( accepted ) );
            }
        public:
            template<typename H>
            AcceptHandlerOperation( H&& handler, SOCKET listener, Socket&& accepted )
                : Operation( &Invoke ), handler_( std::forward<H>( handler ) ), listener_( listener ), accepted_( std::move( accepted ) ), addresses_{}
            {
            }
            [[nodiscard]] SOCKET AcceptSocket( ) const noexcept
            {
                return accepted_.Handle( );
            }
            [[nodiscard]] void* AddressBuffer( ) noexcept
            {
                return addresses_;
            }
        };
    }

    template<typename Handler, typename Initiator>
    inline void Socket::BeginIo( Handler&& handler, bool updateConnectContext, Initiator&& initiator ) const
    {
        using OperationType = Internal::SocketHandlerOperation<std::decay_t<Handler>>;
        IO::Internal::BeginOperation<OperationType>( RequireContext( ), skipCompletionPortOnSuccess_, [ &initiator ]( OperationType* operation ) -> DWORD
        {
            return initiator( static_cast<OVERLAPPED*>( operation ) );
        }, std::forward<Handler>( handler ), Handle( ), updateConnectContext );
    }

    template<typename Handler>
        requires std::invocable<std::decay_t<Handler>&, IoResult, Socket>
    inline void Socket::BeginAccept( Handler&& handler ) const
    {
        using OperationType = Internal::AcceptHandlerOperation<std::decay_t<Handler>>;
        auto& context = RequireContext( );
        IO::Internal::BeginOperation<OperationType>( context, skipCompletionPortOnSuccess_, [ this ]( OperationType* operation ) -> DWORD
        {
            return InitiateAccept( operation, operation->AcceptSocket( ), operation->AddressBuffer( ) );
        }, std::forward<Handler>( handler ), Handle( ), Socket( context, family_, type_, protocol_ ) );
    }

    inline Internal::AcceptAwaiter Socket::AcceptAsync( ) const
    {
        return Internal::AcceptAwaiter( *this );
    }

    inline Internal::SocketIoAwaiter Socket::ConnectAsync( const Address& address ) const
    {
        return Internal::SocketIoAwaiter( *this, Internal::SocketIoAwaiter::Kind::Connect, nullptr, 0, MessageFlags::None, address );
    }

    inline Internal::SocketIoAwaiter Socket::SendAsync( const void* buffer, UInt32 size, MessageFlags flags ) const
    {
        return Internal::SocketIoAwaiter( *this, Internal::SocketIoAwaiter::Kind::Send, const_cast<void*>( buffer ), size, flags );
    }

    inline Internal::SocketIoAwaiter Socket::ReceiveAsync( void* buffer, UInt32 size, MessageFlags flags ) const
    {
        return Internal::SocketIoAwaiter( *this, Internal::SocketIoAwaiter::Kind::Receive, buffer, size, flags );
    }

    inline Internal::SocketIoAwaiter Socket::ReceiveAsync( PooledBuffer& buffer ) const
    {
        const auto size = static_cast<UInt32>( ( std::min )( buffer.size( ), static_cast<size_t>( MAXDWORD ) ) );
        return Internal::SocketIoAwaiter( *this, Internal::SocketIoAwaiter::Kind::Receive, buffer.data( ), size, MessageFlags::None );
    }

    inline Internal::SocketIoAwaiter Socket::SendToAsync( const void* buffer, UInt32 size, const Address& to, MessageFlags flags ) const
    {
        return Internal::SocketIoAwaiter( *this, Internal::SocketIoAwaiter::Kind::SendTo, const_cast<void*>( buffer ), size, flags, to );
    }

    inline Internal::SocketIoAwaiter Socket::ReceiveFromAsync( void* buffer, UInt32 size, Address& from, MessageFlags flags ) const
    {
        return Internal::SocketIoAwaiter( *this, buffer, size, flags, &from );
    }

    inline Internal::SocketIoAwaiter Socket::DisconnectAsync( bool reuseSocket ) const
    {
        return Internal::SocketIoAwaiter( *this, reuseSocket );
    }
}

#endif
