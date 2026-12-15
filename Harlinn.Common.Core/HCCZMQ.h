#pragma once
#ifndef HCCZMQ_h_
#define HCCZMQ_h_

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

#include <zmq.hpp>
#include "HCCIOBase.h"
#include "HCCIO.h"
#include "HCCMemory.h"
#include "HCCThread.h"
#include <algorithm>
#include <exception>
#include <future>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace Harlinn::Common::Core::ZeroMq
{
    using SocketType = zmq::socket_type;
    using SendFlags = zmq::send_flags;
    using SendResult = zmq::send_result_t;
    using ReceiveFlags = zmq::recv_flags;
    using ReceiveBufferResult = zmq::recv_buffer_result_t;
    using ReceiveResult = zmq::recv_result_t;
    using MutableBuffer = zmq::mutable_buffer;
    using PollItem = zmq::pollitem_t;
    using ConstBuffer = zmq::const_buffer;

    using MemoryManager = FixedSizeMemoryManager<64 * 1024, 1024>;


    class Message : public zmq::message_t
    {
    public:
        using Base = zmq::message_t;

        Message( ) noexcept
            : Base()
        {
        }

        explicit Message( size_t size )
            : Base( size )
        {
        }

        template<class ForwardIter> 
        Message( ForwardIter first, ForwardIter last )
            : Base( first, last )
        {
        }

        Message( const void* data_, size_t size_ )
            : Base( data_, size_ )
        {
        }

        Message( void* data_, size_t size_, zmq::free_fn* ffn_, void* hint_ = ZMQ_NULLPTR )
            : Base( data_, size_, ffn_, hint_ )
        {
        }



    };

    
    class Context;

    class Socket : public zmq::socket_t
    {
    public:
        using Base = zmq::socket_t;
    private:    
        ZeroMq::Context* context_;
    public:
        inline Socket( ZeroMq::Context& context, SocketType socketType );

        Socket( const Socket& other ) = delete;
        Socket( Socket&& other ) = default;

        Socket& operator = ( const Socket& other ) = delete;
        Socket& operator = ( Socket&& other ) = default;


        ZeroMq::Context& Context( ) noexcept
        {
            return *context_;
        }

        inline ZeroMq::MemoryManager* MemoryManager( );


        void Close( )
        {
            Base::close( );
        }

        void Connect( const char* address )
        {
            Base::connect( address );
        }
        template<SimpleAnsiStringLike StringT>
        void Connect( const StringT& address )
        {
            Base::connect( address.c_str() );
        }
        template<SimpleWideStringLike StringT>
        void Connect( const StringT& address )
        {
            auto str = ToAnsiString( address );
            Base::connect( str.c_str( ) );
        }
        void Connect( const wchar_t* address )
        {
            auto str = ToAnsiString( address );
            Base::connect( str.c_str( ) );
        }

        void Disconnect( const char* address )
        {
            Base::disconnect( address );
        }

        template<SimpleAnsiStringLike StringT>
        void Disconnect( const StringT& address )
        {
            Base::disconnect( address.c_str( ) );
        }
        template<SimpleWideStringLike StringT>
        void Disconnect( const StringT& address )
        {
            auto str = ToAnsiString( address );
            Base::disconnect( str.c_str( ) );
        }
        void Disconnect( const wchar_t* address )
        {
            auto str = ToAnsiString( address );
            Base::disconnect( str.c_str( ) );
        }

        void Bind( const char* address )
        {
            Base::bind( address );
        }

        template<SimpleAnsiStringLike StringT>
        void Bind( const StringT& address )
        {
            Base::bind( address.c_str( ) );
        }
        template<SimpleWideStringLike StringT>
        void Bind( const StringT& address )
        {
            auto str = ToAnsiString( address );
            Base::bind( str.c_str( ) );
        }
        void Bind( const wchar_t* address )
        {
            auto str = ToAnsiString( address );
            Base::bind( str.c_str( ) );
        }

        void Unbind( const char* address )
        {
            Base::unbind( address );
        }

        template<SimpleAnsiStringLike StringT>
        void Unbind( const StringT& address )
        {
            Base::unbind( address.c_str( ) );
        }
        template<SimpleWideStringLike StringT>
        void Unbind( const StringT& address )
        {
            auto str = ToAnsiString( address );
            Base::unbind( str.c_str( ) );
        }
        void Unbind( const wchar_t* address )
        {
            auto str = ToAnsiString( address );
            Base::unbind( str.c_str( ) );
        }



        SendResult Send( Message& message, SendFlags flags = SendFlags::none )
        {
            return Base::send( message, flags );
        }

        /// <summary>Sends a buffer view, including temporary views.</summary>
        /// <param name="buffer">Bytes to send.</param>
        /// <param name="flags">ZeroMQ send flags.</param>
        /// <returns>The bytes sent, or an empty result if sending would block.</returns>
        SendResult Send( ConstBuffer buffer, SendFlags flags = SendFlags::none )
        {
            return Base::send( buffer, flags );
        }

        SendResult Send( const IO::MemoryStream& memoryStream, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( memoryStream.Buffer( ), memoryStream.Size( ) );
            return Base::send( buffer, flags );
        }

        SendResult Send( const void* data, size_t dataSize, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( data, dataSize );
            return Base::send( buffer, flags );
        }

        template<SimpleAnsiStringLike StringT>
        SendResult Send( const StringT& str, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( str.data( ), str.size( ) );
            return Base::send( buffer, flags );
        }

        template<SimpleWideStringLike StringT>
        SendResult Send( const StringT& wstr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( wstr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return Base::send( buffer, flags );
        }
        SendResult Send( const wchar_t* wstr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( wstr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return Base::send( buffer, flags );
        }

        SendResult Send( const char* astr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( astr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return Base::send( buffer, flags );
        }



        ReceiveResult Receive( Message& message, ReceiveFlags flags = ReceiveFlags::none )
        {
            return Base::recv( message, flags );
        }

        /// <summary>Receives a message into a buffer view.</summary>
        /// <param name="buffer">Destination for received bytes.</param>
        /// <param name="flags">ZeroMQ receive flags.</param>
        /// <returns>The received and untruncated sizes, or an empty result if receiving would block.</returns>
        ReceiveBufferResult Receive( MutableBuffer buffer, ReceiveFlags flags = ReceiveFlags::none )
        {
            return Base::recv( buffer, flags );
        }



    };

    
    class Context : public zmq::context_t
    {
    public:
        using Base = zmq::context_t;
        static constexpr size_t BlockSize = MemoryManager::BlockSize;
        static constexpr size_t MaxFreeCount = MemoryManager::MaxFreeCount;
        
    private:
        ZeroMq::MemoryManager memoryManager_;
    public:
        Context()
            : Base( )
        { }

        Context( int io_threads_, int max_sockets_ = ZMQ_MAX_SOCKETS_DFLT )
            : Base( io_threads_, max_sockets_ )
        {
        }

        void Close( )
        {
            Base::close( );
        }

        void Shutdown( )
        {
            Base::shutdown( );
        }


        ZeroMq::MemoryManager* MemoryManager( )
        {
            return &memoryManager_;
        }

    };

    inline Socket::Socket( ZeroMq::Context& context, SocketType socketType )
        : Base( context, socketType ), context_( &context )
    {
    }

    inline ZeroMq::MemoryManager* Socket::MemoryManager( )
    {
        return context_->MemoryManager( );
    }


    class ZMQStreamBase
    {
    public:
        
    private:
        ZeroMq::Socket& socket_;
    public:
        ZMQStreamBase( ZeroMq::Socket& socket )
            : socket_( socket )
        { }
    protected:
        ZeroMq::Socket& Socket( )
        {
            return socket_;
        }
    };


    class ZMQReadStream : public ZMQStreamBase
    {
    public:
        using recv_result_t = zmq::recv_result_t;
    private:
        Message message_;
        bool more_ = false;
        bool received_ = false;
        Byte* buffer_ = nullptr;
        size_t bufferSize_ = 0;
        size_t bufferPosition_ = 0;
    public:
        using Base = ZMQStreamBase;

        ZMQReadStream( ZeroMq::Socket& socket )
            : Base( socket )
        {
        }
    private:
        bool ReceiveMessage( )
        {
            auto result = Socket( ).recv( message_, zmq::recv_flags::dontwait );
            if ( !result )
            {
                return false;
            }
            received_ = true;
            more_ = message_.more( );
            buffer_ = reinterpret_cast< Byte* >( message_.data( ) );
            bufferSize_ = message_.size( );
            bufferPosition_ = 0;
            return true;
        }
    public:
        /// <summary>Reads available bytes from one multipart message without waiting.</summary>
        /// <param name="buffer">Destination buffer, which must hold the requested bytes.</param>
        /// <param name="numberOfBytesToRead">Maximum number of bytes to read.</param>
        /// <returns>The number of bytes read; zero indicates no data or the end of the message.</returns>
        long long Read( void* buffer, size_t numberOfBytesToRead )
        {
            if ( numberOfBytesToRead > static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) ||
                ( numberOfBytesToRead && !buffer ) )
            {
                throw std::invalid_argument( "Invalid read buffer or size" );
            }
            auto* bufferPtr = reinterpret_cast<Byte*>( buffer );
            size_t bytesRead = 0;
            while ( bytesRead < numberOfBytesToRead )
            {
                if ( bufferPosition_ == bufferSize_ )
                {
                    if ( ( received_ && !more_ ) || !ReceiveMessage( ) )
                    {
                        break;
                    }
                    if ( bufferSize_ == 0 )
                    {
                        continue;
                    }
                }
                const auto count = ( std::min )( bufferSize_ - bufferPosition_, numberOfBytesToRead - bytesRead );
                MemCopy( reinterpret_cast<char*>( bufferPtr + bytesRead ), reinterpret_cast<const char*>( buffer_ + bufferPosition_ ), count );
                bufferPosition_ += count;
                bytesRead += count;
            }
            return static_cast<long long>( bytesRead );
        }

        constexpr bool CanRead( ) const noexcept
        {
            return true;
        }
        constexpr bool CanSeek( ) const noexcept
        {
            return false;
        }
        constexpr bool CanTimeout( ) const noexcept
        {
            return true;
        }
        constexpr bool CanWrite( ) const noexcept
        {
            return false;
        }
    };
    static_assert( IO::StreamReader<ZMQReadStream> );

    
    class ZMQWriteStream : public ZMQStreamBase
    {
    public:
        static constexpr size_t BufferSize = Context::BlockSize;
    private:
        size_t bufferPosition_ = 0;
        std::vector<Byte> buffer_;
        bool lastSeen_ = false;
        bool sentFrames_ = false;
    public:
        using Base = ZMQStreamBase;

        ZMQWriteStream( ZeroMq::Socket& socket )
            : Base( socket ), buffer_( BufferSize )
        {
        }
        ZMQWriteStream( const ZMQWriteStream& ) = delete;
        ZMQWriteStream& operator = ( const ZMQWriteStream& ) = delete;

        /// <summary>Flushes buffered data unless an exception is already unwinding.</summary>
        /// <remarks>Call Flush explicitly to observe send errors before destruction.</remarks>
        ~ZMQWriteStream( ) noexcept( false )
        {
            if ( !lastSeen_ && ( bufferPosition_ || sentFrames_ ) && !std::uncaught_exceptions( ) )
            {
                Flush( );
            }
        }
    private:
        void SendMessage( bool last )
        {
            if ( !lastSeen_ )
            {
                ConstBuffer data( buffer_.data( ), bufferPosition_ );
                auto result = Socket( ).send( data, last ? SendFlags::none : SendFlags::sndmore );
                if ( !result )
                {
                    throw zmq::error_t( EAGAIN );
                }
                bufferPosition_ = 0;
                lastSeen_ = last;
                sentFrames_ = true;
            }
        }
    public:
        /// <summary>Writes bytes to a single multipart message.</summary>
        /// <param name="buffer">Source buffer containing the requested bytes.</param>
        /// <param name="numberOfBytesToWrite">Number of bytes to write.</param>
        /// <returns>The number of bytes written.</returns>
        /// <remarks>Writes after Flush are invalid; construct another stream for another message.</remarks>
        long long Write( const void* buffer, size_t numberOfBytesToWrite )
        {
            if ( lastSeen_ )
            {
                throw std::logic_error( "Cannot write after flushing a ZeroMQ message" );
            }
            if ( numberOfBytesToWrite > static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) ||
                ( numberOfBytesToWrite && !buffer ) )
            {
                throw std::invalid_argument( "Invalid write buffer or size" );
            }
            const Byte* bufferPtr = reinterpret_cast< const Byte* >( buffer );
            auto numberOfBytesRemainingToWrite = numberOfBytesToWrite;
            while ( numberOfBytesRemainingToWrite )
            {
                auto remaining = BufferSize - bufferPosition_;
                if ( numberOfBytesRemainingToWrite < remaining )
                {
                    MemCopy( reinterpret_cast<char*>( buffer_.data( ) + bufferPosition_ ), reinterpret_cast<const char*>( bufferPtr ), numberOfBytesRemainingToWrite );
                    bufferPosition_ += numberOfBytesRemainingToWrite;
                    bufferPtr += numberOfBytesRemainingToWrite;
                    numberOfBytesRemainingToWrite = 0;
                }
                else
                {
                    MemCopy( reinterpret_cast<char*>( buffer_.data( ) + bufferPosition_ ), reinterpret_cast<const char*>( bufferPtr ), remaining );
                    bufferPosition_ = BufferSize;
                    SendMessage( false );
                    bufferPtr += remaining;
                    numberOfBytesRemainingToWrite -= remaining;
                }
            }
            return static_cast< long long >( numberOfBytesToWrite );
        }
    

        /// <summary>Completes the multipart message, sending an empty final frame when necessary.</summary>
        void Flush( )
        {
            SendMessage( true );
        }
    public:



        constexpr bool CanRead( ) const noexcept
        {
            return false;
            
        }
        constexpr bool CanSeek( ) const noexcept
        {
            return false;
        }
        constexpr bool CanTimeout( ) const noexcept
        {
            return true;
        }
        constexpr bool CanWrite( ) const noexcept
        {
            return true;
        }
    };
    static_assert( IO::StreamWriter<ZMQWriteStream> );
    static_assert( IO::StreamFlush<ZMQWriteStream> );

    /// <summary>Processes requests on a dedicated ZeroMQ server thread.</summary>
    /// <remarks>Call Stop before destroying the most-derived server or its context. Start and Stop must be serialized by the caller.</remarks>
    class ZMQServer : public std::enable_shared_from_this<ZMQServer>
    {
    public:
        ZeroMq::Context& context_;
        WideString threadName_;
        AnsiString serverEndpoint_;
        AnsiString serverInprocEndpoint_;
        Thread thread_;
    private:
        std::promise<void> startup_;
        std::exception_ptr failure_;
    public:
        ::Harlinn::Common::Core::Signal<void( ZMQServer* sender, IO::MemoryStream& requestStream, IO::MemoryStream& replyStream, IO::MemoryStream& errorStream )> OnProcess;

        ZMQServer( ZeroMq::Context& context, const WideString& threadName, const AnsiString& serverEndpoint, const AnsiString& serverInprocEndpoint )
            : context_( context ), threadName_( threadName ), serverEndpoint_( serverEndpoint ), serverInprocEndpoint_( serverInprocEndpoint )
        { }

        ZMQServer( ZeroMq::Context& context, const wchar_t* threadName, const AnsiString& serverEndpoint, const AnsiString& serverInprocEndpoint )
            : context_( context ), threadName_( threadName ), serverEndpoint_( serverEndpoint ), serverInprocEndpoint_( serverInprocEndpoint )
        {
        }

        ZMQServer( ZeroMq::Context& context, const wchar_t* threadName, const char* serverEndpoint, const char* serverInprocEndpoint )
            : context_( context ), threadName_( threadName ), serverEndpoint_( serverEndpoint ), serverInprocEndpoint_( serverInprocEndpoint )
        {
        }

        ZeroMq::Context& Context( )
        {
            return context_;
        }

        /// <summary>Starts the server and waits until its endpoints are bound.</summary>
        /// <remarks>Bind and initialization errors are propagated to the caller.</remarks>
        virtual void Start( )
        {
            if ( thread_.GetHandle( ) )
            {
                throw std::logic_error( "ZeroMQ server is already started" );
            }
            if ( threadName_.empty( ) )
            {
                threadName_ = L"ZMQServer";
            }
            failure_ = nullptr;
            startup_ = std::promise<void>( );
            auto ready = startup_.get_future( );
            thread_ = Thread( [this] { Run( ); } );
            try
            {
                ready.get( );
            }
            catch ( ... )
            {
                thread_.join( );
                thread_.Close( );
                throw;
            }
        }

        /// <summary>Stops and joins the server, reporting any worker failure.</summary>
        /// <remarks>Notification-server shutdown cancels outstanding and queued notifications.</remarks>
        virtual void Stop( )
        {
            if ( thread_.GetHandle( ) )
            {
                if ( thread_.Id( ) == CurrentThread::Id( ) )
                {
                    throw std::system_error( std::make_error_code( std::errc::resource_deadlock_would_occur ) );
                }
                if ( !thread_.Wait( 0 ) )
                {
                    try
                    {
                        auto socket = CreateInprocServerRequestSocket( );
                        socket.set( zmq::sockopt::linger, 0 );
                        socket.Connect( serverInprocEndpoint_ );
                        if ( !socket.Send( "S" ) )
                        {
                            throw zmq::error_t( EAGAIN );
                        }
                        thread_.join( );
                    }
                    catch ( const zmq::error_t& error )
                    {
                        if ( error.num( ) != ETERM )
                        {
                            throw;
                        }
                        thread_.join( );
                        thread_.Close( );
                        if ( failure_ )
                        {
                            std::rethrow_exception( failure_ );
                        }
                        throw;
                    }
                }
                thread_.Close( );
                if ( failure_ )
                {
                    std::rethrow_exception( failure_ );
                }
            }
        }

        const AnsiString& LocalServerEndPoint( ) const noexcept
        {
            return serverEndpoint_;
        }
        const AnsiString& LocalServerEndPointForRemoteHost( ) const noexcept
        {
            if ( serverEndpoint_.StartsWith( "tcp://*:" ) )
            {

            }
            return serverEndpoint_;
        }

    protected:
        virtual bool Process( IO::MemoryStream& requestStream, IO::MemoryStream& replyStream, IO::MemoryStream& errorStream )
        {
            OnProcess( this, requestStream, replyStream, errorStream );
            return true;
        }
    private:
        Socket CreateServerSocket( )
        {
            Socket socket( context_, SocketType::rep );
            return socket;
        }

        Socket CreateCreateInprocServerResponseSocket( )
        {
            Socket socket( context_, zmq::socket_type::rep );
            return socket;
        }

        Socket CreateInprocServerRequestSocket( )
        {
            Socket socket( context_, zmq::socket_type::req );
            return socket;
        }

        void Run( )
        {
            bool ready = false;
            bool initialized = false;
            try
            {
                if ( !this->BeforeProcessMessages( ) )
                {
                    throw std::runtime_error( "ZeroMQ server initialization failed" );
                }
                initialized = true;
                ProcessMessages( ready );
            }
            catch ( ... )
            {
                failure_ = std::current_exception( );
                if ( !ready )
                {
                    startup_.set_exception( failure_ );
                }
            }
            if ( initialized )
            {
                try
                {
                    this->AfterProcessMessages( );
                }
                catch ( ... )
                {
                    if ( !failure_ )
                    {
                        failure_ = std::current_exception( );
                    }
                }
            }
        }
    protected:
        virtual bool BeforeProcessMessages( )
        {
            return true;
        }

        virtual void AfterProcessMessages( )
        {

        }
    private:
        void ProcessMessages( bool& ready )
        {
            if ( !threadName_.empty( ) )
            {
                CurrentThread::SetDescription( threadName_.c_str( ) );
            }

            auto socket = CreateServerSocket( );
            auto inprocSocket = CreateCreateInprocServerResponseSocket( );
            socket.Bind( serverEndpoint_ );
            inprocSocket.Bind( serverInprocEndpoint_ );
            ready = true;
            startup_.set_value( );

            PollItem pollItems[ 2 ] =
            {
                { socket.handle( ), 0, static_cast<short>( ZMQ_POLLIN ), 0 },
                { inprocSocket.handle( ), 0, static_cast<short>( ZMQ_POLLIN ), 0 }
            };
            while ( true )
            {
                zmq::poll( pollItems, 2 );
                if ( pollItems[ 1 ].revents & ZMQ_POLLIN )
                {
                    Message message;
                    if ( !inprocSocket.Receive( message ) )
                    {
                        throw zmq::error_t( EAGAIN );
                    }
                    break;
                }
                if ( pollItems[ 0 ].revents & ZMQ_POLLIN )
                {
                    Message requestMessage;
                    IO::MemoryStream requestStream;
                    do
                    {
                        if ( !socket.Receive( requestMessage ) )
                        {
                            throw zmq::error_t( EAGAIN );
                        }
                        if ( requestMessage.size( ) )
                        {
                            requestStream.Write( requestMessage.data( ), requestMessage.size( ) );
                        }
                    } while ( requestMessage.more( ) );
                    requestStream.SetPosition( 0 );
                    IO::MemoryStream replyStream;
                    replyStream.SetCapacity( 64 * 1024 );
                    IO::MemoryStream errorStream;
                    const bool processed = this->Process( requestStream, replyStream, errorStream );
                    if ( !socket.Send( processed ? replyStream : errorStream ) )
                    {
                        throw zmq::error_t( EAGAIN );
                    }
                }
            }
        }

    };

    class ZMQNotification : public std::enable_shared_from_this<ZMQNotification>
    {
    public:
        ZMQNotification( ) = default;
        virtual ~ZMQNotification( ) = default;
        virtual const Byte* data( ) const = 0;
        virtual size_t size( ) const = 0;
    };

    class ZMQNotificationMemoryStream : public ZMQNotification, public IO::MemoryStream
    { 
    public:
        using Base = IO::MemoryStream;
        ZMQNotificationMemoryStream( ) = default;
        ZMQNotificationMemoryStream( Byte* buffer, size_t bufferSize )
            : Base( buffer, bufferSize )
        { }

        ZMQNotificationMemoryStream( Byte* buffer, size_t bufferSize, bool ownsData )
            : Base( buffer, bufferSize, ownsData )
        { }

        ZMQNotificationMemoryStream( const MemoryStream& other )
            : Base( other )
        { }

        ZMQNotificationMemoryStream( MemoryStream&& other )
            : Base( std::move(other) )
        { }

        virtual const Byte* data( ) const override
        {
            return Base::Buffer( );
        }
        virtual size_t size( ) const override
        {
            return Base::Size( );
        }

    };


    class ZMQNotificationClientEndPoint : public std::enable_shared_from_this<ZMQNotificationClientEndPoint>
    {
        AnsiString endPoint_;
    public:
        ZMQNotificationClientEndPoint(const AnsiString& endPoint )
            : endPoint_( endPoint )
        { }
        virtual ~ZMQNotificationClientEndPoint( ) = default;

        const AnsiString& EndPoint( ) const noexcept
        {
            return endPoint_;
        }
    };



    class ZMQNotificationServer : public ZMQServer
    {
    public:
        using Base = ZMQServer;
        static constexpr size_t MaxNotificationQueueSize = 1024;
    protected:
        virtual void DoBeforeSendNotification( Socket& socket, const std::shared_ptr<ZMQNotificationClientEndPoint>& clientEndpoint, const std::shared_ptr<ZMQNotification>& notification )
        {

        }
        virtual void DoAfterSendNotification( Socket& socket, const std::shared_ptr<ZMQNotificationClientEndPoint>& clientEndpoint, const std::shared_ptr<ZMQNotification>& notification )
        {

        }
    private:
        class NotificationEntry : public std::enable_shared_from_this<NotificationEntry>
        {
            enum class NotificationMessageType
            {
                Unknown,
                Stop,
                Send
            };
            struct NotificationMessage
            {
                NotificationMessageType Type;
                std::shared_ptr<ZMQNotification> Payload;

            };
            using ConcurrentQueue = SimpleConcurrentQueue<NotificationMessage, MaxNotificationQueueSize>;

            ZMQNotificationServer& server_;
            ConcurrentQueue messages_;
            WideString threadName_;
            std::atomic<bool> started_{ false };
            std::atomic<bool> stopped_{ false };
            std::shared_ptr<ZMQNotificationClientEndPoint> clientEndpoint_;
            std::unique_ptr<Socket> socket_;
            Thread thread_;
            std::exception_ptr failure_;
        public:
            NotificationEntry( ZMQNotificationServer& server, const std::shared_ptr<ZMQNotificationClientEndPoint>& clientEndpoint )
                : server_( server ), clientEndpoint_( clientEndpoint )
            {
            }

            NotificationEntry( ZMQNotificationServer& server, const AnsiString& clientEndpoint )
                : server_( server ), clientEndpoint_( std::make_shared<ZMQNotificationClientEndPoint>( clientEndpoint ) )
            { }


            void Start( )
            {
                auto self = shared_from_this( );
                thread_ = Thread( [ self ] { self->Run( ); } );
                started_ = true;
            }
            void Stop( )
            {
                if ( stopped_.exchange( true ) )
                    return;
                messages_.Close( );
                thread_.join( );
                if ( failure_ )
                {
                    std::rethrow_exception( failure_ );
                }
            }


            Socket CreateNotificationSocket( )
            {
                Socket socket( server_.Context(), SocketType::req );
                return socket;
            }

            const WideString& ThreadName( ) const noexcept
            {
                return threadName_;
            }

            bool Started( ) const noexcept
            {
                return started_;
            }

            bool Stopped( ) const noexcept
            {
                return stopped_;
            }

            bool PostNotification( const std::shared_ptr<ZMQNotification>& notification )
            {
                if ( messages_.IsClosed( ) == false )
                {
                    NotificationMessage message{ .Type = NotificationMessageType::Send, .Payload = notification };
                    return messages_.Push( message );
                }
                else
                {
                    return false;
                }
            }

            bool PostStopMessage( )
            {
                if ( messages_.IsClosed( ) == false )
                {
                    NotificationMessage message{ .Type = NotificationMessageType::Stop, .Payload = nullptr };
                    return messages_.Push( message );
                }
                else
                {
                    return false;
                }
            }

            void ProcessMessage( const NotificationMessage& message )
            {
                switch ( message.Type )
                {
                    case NotificationMessageType::Send:
                        ProcessSendMessage( message.Payload );
                        break;
                }
            }

            void DoBeforeSendNotification( const std::shared_ptr<ZMQNotification>& notification )
            {
                server_.DoBeforeSendNotification( *socket_.get( ), clientEndpoint_, notification );
            }
            void DoAfterSendNotification( const std::shared_ptr<ZMQNotification>& notification )
            {
                server_.DoAfterSendNotification( *socket_.get( ), clientEndpoint_, notification );
            }

            void ProcessSendMessage( const std::shared_ptr<ZMQNotification>& notification )
            {
                if ( notification )
                {
                    if ( socket_ == nullptr )
                    {
                        socket_ = std::make_unique<Socket>( server_.Context(), SocketType::req );
                        socket_->set( zmq::sockopt::linger, 0 );
                        socket_->set( zmq::sockopt::sndtimeo, 100 );
                        socket_->set( zmq::sockopt::rcvtimeo, 100 );
                        socket_->Connect( clientEndpoint_->EndPoint() );
                    }
                    DoBeforeSendNotification( notification );
                    while ( !stopped_ && !socket_->Send( notification->data(), notification->size() ) )
                    {
                    }
                    Message replyMessage;
                    while ( !stopped_ )
                    {
                        if ( socket_->Receive( replyMessage ) )
                        {
                            DoAfterSendNotification( notification );
                            break;
                        }
                    }
                }
            }

            void Run( )
            {
                try
                {
                    if ( !threadName_.empty( ) )
                    {
                        CurrentThread::SetDescription( threadName_.c_str( ) );
                    }
                    ProcessMessages( );
                }
                catch ( ... )
                {
                    failure_ = std::current_exception( );
                    messages_.Close( );
                }
                socket_.reset( );
            }

            void ProcessMessages( )
            {
                while ( true )
                {
                    NotificationMessage message;
                    if ( !messages_.Pop( message ) || stopped_ || message.Type == NotificationMessageType::Stop )
                    {
                        break;
                    }
                    ProcessMessage( message );
                }
            }
        };

        CriticalSection criticalSection_;
        std::unordered_map<AnsiString, std::shared_ptr<NotificationEntry>> entries_;
    public:
        ZMQNotificationServer( ZeroMq::Context& context, const WideString& threadName, const AnsiString& serverEndpoint, const AnsiString& serverInprocEndpoint )
            : Base( context, threadName, serverEndpoint, serverInprocEndpoint )
        { }
        ZMQNotificationServer( ZeroMq::Context& context, const wchar_t* threadName, const AnsiString& serverEndpoint, const AnsiString& serverInprocEndpoint )
            : Base( context, threadName, serverEndpoint, serverInprocEndpoint )
        {
        }
        ZMQNotificationServer( ZeroMq::Context& context, const wchar_t* threadName, const char* serverEndpoint, const char* serverInprocEndpoint )
            : Base( context, threadName, serverEndpoint, serverInprocEndpoint )
        {
        }

    private:
        NotificationEntry* FindClient( const AnsiString& clientEndpoint )
        {
            auto it = entries_.find( clientEndpoint );
            if ( it != entries_.end( ) )
            {
                return it->second.get( );
            }
            return nullptr;
        }

        void RemoveAll(  )
        {
            decltype( entries_ ) entries;
            {
                std::lock_guard guard( criticalSection_ );
                entries.swap( entries_ );
            }
            std::exception_ptr failure;
            for ( auto& entry : entries )
            {
                try
                {
                    entry.second->Stop( );
                }
                catch ( ... )
                {
                    if ( !failure )
                    {
                        failure = std::current_exception( );
                    }
                }
            }
            if ( failure )
            {
                std::rethrow_exception( failure );
            }
        }
    protected:
        virtual void AfterProcessMessages( ) override
        {
            RemoveAll( );
            Base::AfterProcessMessages( );
        }
    public:
        /// <summary>Stops the server and all notification workers, including pre-start clients.</summary>
        void Stop( ) override
        {
            std::exception_ptr failure;
            try
            {
                Base::Stop( );
            }
            catch ( ... )
            {
                failure = std::current_exception( );
            }
            try
            {
                RemoveAll( );
            }
            catch ( ... )
            {
                if ( !failure )
                {
                    failure = std::current_exception( );
                }
            }
            if ( failure )
            {
                std::rethrow_exception( failure );
            }
        }

        bool AddClient( const std::shared_ptr<ZMQNotificationClientEndPoint>& clientEndpoint )
        {
            if ( !clientEndpoint )
            {
                throw std::invalid_argument( "Null notification endpoint" );
            }
            std::lock_guard guard( criticalSection_ );
            if ( entries_.contains( clientEndpoint->EndPoint() ) == false )
            {
                auto newEntry = std::make_shared<NotificationEntry>( *this, clientEndpoint );
                auto [it, inserted] = entries_.emplace( clientEndpoint->EndPoint( ), newEntry );
                try
                {
                    newEntry->Start( );
                }
                catch ( ... )
                {
                    entries_.erase( it );
                    throw;
                }
                return true;
            }
            return false;
        }

        bool AddClient( const AnsiString& clientEndpoint )
        {
            return AddClient( std::make_shared<ZMQNotificationClientEndPoint>( clientEndpoint ) );
        }

        bool RemoveClient( const AnsiString& clientEndpoint )
        {
            std::shared_ptr<NotificationEntry> entry;
            {
                std::lock_guard guard( criticalSection_ );
                auto it = entries_.find( clientEndpoint );
                if ( it == entries_.end( ) )
                {
                    return false;
                }
                entry = it->second;
                entries_.erase( it );
            }
            entry->Stop( );
            return true;
        }
        bool RemoveClient( const std::shared_ptr<ZMQNotificationClientEndPoint>& clientEndpoint )
        {
            if ( !clientEndpoint )
            {
                throw std::invalid_argument( "Null notification endpoint" );
            }
            return RemoveClient( clientEndpoint->EndPoint( ) );
        }


        bool Publish( const std::shared_ptr<ZMQNotification>& notification )
        {
            return Publish( AnsiString( ), notification );
        }

        bool Publish( const AnsiString& sender, const std::shared_ptr<ZMQNotification>& notification )
        {
            if ( !notification )
            {
                throw std::invalid_argument( "Null notification" );
            }
            std::vector<std::shared_ptr<NotificationEntry>> entries;
            {
                std::lock_guard guard( criticalSection_ );
                entries.reserve( entries_.size( ) );
                for ( const auto& entry : entries_ )
                {
                    if ( sender.empty( ) || entry.first != sender )
                    {
                        entries.push_back( entry.second );
                    }
                }
            }
            bool posted = false;
            for ( const auto& entry : entries )
            {
                posted = entry->PostNotification( notification ) || posted;
            }
            return posted;
        }


    };


    class ZMQNotificationClient : public ZMQServer
    {
        AnsiString serverEndpoint_;
        Socket clientSocket_;
    public:
        using Base = ZMQServer;

        ZMQNotificationClient( ZeroMq::Context& context, const WideString& threadName, const AnsiString& serverEndpoint, const AnsiString& notificationEndpoint, const AnsiString& notificationInprocEndpoint )
            : Base( context, threadName, notificationEndpoint, notificationInprocEndpoint ), serverEndpoint_( serverEndpoint ), clientSocket_( context, SocketType::req )
        {
        }

        ZMQNotificationClient( ZeroMq::Context& context, const wchar_t* threadName, const AnsiString& serverEndpoint, const AnsiString& notificationEndpoint, const AnsiString& notificationInprocEndpoint )
            : Base( context, threadName, notificationEndpoint, notificationInprocEndpoint ), serverEndpoint_( serverEndpoint ), clientSocket_( context, SocketType::req )
        {
        }

        ZMQNotificationClient( ZeroMq::Context& context, const wchar_t* threadName, const char* serverEndpoint, const char* notificationEndpoint, const char* notificationInprocEndpoint )
            : Base( context, threadName, notificationEndpoint, notificationInprocEndpoint ), serverEndpoint_( serverEndpoint ), clientSocket_( context, SocketType::req )
        {
        }

        Socket& ClientSocket( )
        {
            return clientSocket_;
        }

        void Connect( )
        {
            clientSocket_.Connect( serverEndpoint_ );
        }

        void Disconnect( )
        {
            clientSocket_.Disconnect( serverEndpoint_ );
        }

        SendResult Send( Message& message, SendFlags flags = SendFlags::none )
        {
            return clientSocket_.Send( message, flags );
        }

        /// <summary>Sends a buffer view, including temporary views.</summary>
        /// <param name="buffer">Bytes to send.</param>
        /// <param name="flags">ZeroMQ send flags.</param>
        /// <returns>The bytes sent, or an empty result if sending would block.</returns>
        SendResult Send( ConstBuffer buffer, SendFlags flags = SendFlags::none )
        {
            return clientSocket_.Send( buffer, flags );
        }

        SendResult Send( const IO::MemoryStream& memoryStream, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( memoryStream.Buffer( ), memoryStream.Size( ) );
            return clientSocket_.Send( buffer, flags );
        }

        SendResult Send( const void* data, size_t dataSize, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( data, dataSize );
            return clientSocket_.Send( buffer, flags );
        }

        template<SimpleAnsiStringLike StringT>
        SendResult Send( const StringT& str, SendFlags flags = SendFlags::none )
        {
            ConstBuffer buffer( str.data( ), str.size( ) );
            return clientSocket_.Send( buffer, flags );
        }

        template<SimpleWideStringLike StringT>
        SendResult Send( const StringT& wstr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( wstr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return clientSocket_.Send( buffer, flags );
        }
        SendResult Send( const wchar_t* wstr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( wstr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return clientSocket_.Send( buffer, flags );
        }

        SendResult Send( const char* astr, SendFlags flags = SendFlags::none )
        {
            auto str = ToAnsiString( astr );
            ConstBuffer buffer( str.data( ), str.size( ) );
            return clientSocket_.Send( buffer, flags );
        }


        ReceiveResult Receive( Message& message, ReceiveFlags flags = ReceiveFlags::none )
        {
            return clientSocket_.Receive( message, flags );
        }

        /// <summary>Receives a message into a buffer view.</summary>
        /// <param name="buffer">Destination for received bytes.</param>
        /// <param name="flags">ZeroMQ receive flags.</param>
        /// <returns>The received and untruncated sizes, or an empty result if receiving would block.</returns>
        ReceiveBufferResult Receive( MutableBuffer buffer, ReceiveFlags flags = ReceiveFlags::none )
        {
            return clientSocket_.Receive( buffer, flags );
        }



    };



}


#endif
