#pragma once
#ifndef __HCCIOCONTEXT_H__
#define __HCCIOCONTEXT_H__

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


#include <HCCIO.h>
#include <HCCIOCompletionPort.h>
#include <HCCIOBufferPool.h>
#include <HCCIOTask.h>
#include <HCCThread.h>
#include <HCCSync.h>
#include <HCCMemory.h>
#include <HCCDateTime.h>
#include <atomic>
#include <concepts>
#include <coroutine>
#include <malloc.h>
#include <tuple>

namespace Harlinn::Common::Core::IO
{
    class Context;
    class ContextObject;

    /// <summary>
    /// The outcome of an asynchronous I/O operation.
    /// </summary>
    /// <remarks>
    /// Asynchronous operations report failure through this value rather than by throwing,
    /// because failures such as a closed connection are ordinary events in I/O code. An
    /// operation that was cancelled, or that was started on a context that is stopping,
    /// completes with WinError::OperationAborted.
    /// </remarks>
    struct IoResult
    {
        /// <summary>
        /// The Win32 or Winsock error code, or WinError::None on success.
        /// </summary>
        WinError Error = WinError::None;
        
        /// <summary>
        /// The number of bytes transferred by the operation.
        /// </summary>
        UInt32 BytesTransferred = 0;

        /// <summary>
        /// Indicates whether the operation completed without an error.
        /// </summary>
        /// <returns>
        /// True when Error is WinError::None.
        /// </returns>
        [[nodiscard]] constexpr bool Succeeded( ) const noexcept
        {
            return Error == WinError::None;
        }

        /// <summary>
        /// Indicates whether the operation was cancelled.
        /// </summary>
        /// <returns>
        /// True when Error is WinError::OperationAborted.
        /// </returns>
        [[nodiscard]] constexpr bool Cancelled( ) const noexcept
        {
            return Error == WinError::OperationAborted;
        }

        /// <summary>
        /// Indicates whether the operation completed without an error.
        /// </summary>
        /// <returns>
        /// True when Error is WinError::None.
        /// </returns>
        constexpr explicit operator bool( ) const noexcept
        {
            return Error == WinError::None;
        }

        /// <summary>
        /// Throws when the operation failed.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The operation completed with an error.
        /// </exception>
        void ThrowIfFailed( ) const
        {
            if ( Error != WinError::None )
            {
                ThrowOSError( static_cast<DWORD>( Error ) );
            }
        }
    };

    /// <summary>
    /// The outcome of an asynchronous wait on a waitable kernel object.
    /// </summary>
    enum class WaitResult : UInt32
    {
        /// <summary>
        /// The object was signaled.
        /// </summary>
        Signaled,
        /// <summary>
        /// The timeout elapsed before the object was signaled.
        /// </summary>
        Timeout,
        /// <summary>
        /// The object is a mutex that was abandoned by the thread that owned it.
        /// </summary>
        Abandoned,
        /// <summary>
        /// The wait was cancelled, or the context is stopping.
        /// </summary>
        Cancelled
    };

    /// <summary>
    /// Selects how a HandleWaiter waits for a handle.
    /// </summary>
    enum class WaitableKind : UInt32
    {
        /// <summary>
        /// Any waitable object except a mutex. The wait is performed by the system thread
        /// pool.
        /// </summary>
        Regular,
        /// <summary>
        /// A mutex. The wait is performed by a dedicated thread, see HandleWaiter.
        /// </summary>
        Mutex
    };

    /// <summary>
    /// Base class for everything that travels through the completion port of an
    /// IO::Context.
    /// </summary>
    /// <remarks>
    /// An Operation is an OVERLAPPED structure followed by a completion function pointer.
    /// A worker thread that dequeues the OVERLAPPED casts it back to the Operation and
    /// calls that function, so dispatch costs one indirect call and needs no lookup, no
    /// virtual table, and no reference counting.
    /// <para>
    /// The completion function owns the operation: it must release or reuse the object,
    /// and the context does not touch the operation after calling it. An Operation is
    /// single use, and must stay at a fixed address from the moment it is started until
    /// it completes.
    /// </para>
    /// </remarks>
    class Operation : public OVERLAPPED
    {
        friend class Context;
    public:
        /// <summary>
        /// The signature of a completion function.
        /// </summary>
        using CompletionFunction = void ( * )( Operation* operation, Context& context, DWORD errorCode, DWORD numberOfBytesTransferred );
    private:
        CompletionFunction completionFunction_;
        DWORD postedErrorCode_ = ERROR_SUCCESS;
        bool posted_ = false;
    protected:
        /// <summary>
        /// Initializes the operation.
        /// </summary>
        /// <param name="completionFunction">
        /// Called on a worker thread when the operation completes.
        /// </param>
        explicit Operation( CompletionFunction completionFunction ) noexcept
            : OVERLAPPED{}, completionFunction_( completionFunction )
        {
        }

        ~Operation( ) = default;
    public:
        Operation( const Operation& other ) = delete;
        Operation& operator = ( const Operation& other ) = delete;

        /// <summary>
        /// Sets the file position at which the operation starts.
        /// </summary>
        /// <param name="position">
        /// The byte offset. Ignored by devices that do not seek, such as pipes and
        /// sockets.
        /// </param>
        void SetPosition( UInt64 position ) noexcept
        {
            Offset = static_cast<DWORD>( position & 0xFFFFFFFFULL );
            OffsetHigh = static_cast<DWORD>( position >> 32 );
        }

        /// <summary>
        /// Gets the file position at which the operation starts.
        /// </summary>
        /// <returns>
        /// The byte offset.
        /// </returns>
        [[nodiscard]] UInt64 Position( ) const noexcept
        {
            return ( static_cast<UInt64>( OffsetHigh ) << 32 ) | Offset;
        }
    };

    /// <summary>
    /// Base class for I/O objects that register with an IO::Context so that the context
    /// can cancel their pending operations when it stops.
    /// </summary>
    /// <remarks>
    /// Derived classes must call Attach as the last step of their constructor and Detach
    /// as the first step of their destructor. The context calls CancelPendingOperations
    /// while holding its registry lock, and Detach takes the same lock, so an object is
    /// never asked to cancel while it is partly constructed or partly destroyed.
    /// <para>
    /// The context must outlive the objects attached to it. If it does not, the context
    /// detaches the remaining objects when it is destroyed, after which GetContext
    /// returns nullptr and their asynchronous operations fail.
    /// </para>
    /// </remarks>
    class ContextObject
    {
        friend class Context;
        std::atomic<Context*> context_{ nullptr };
        ContextObject* previous_ = nullptr;
        ContextObject* next_ = nullptr;
    protected:
        ContextObject( ) noexcept = default;

        virtual ~ContextObject( )
        {
            Detach( );
        }

        /// <summary>
        /// Registers this object with a context.
        /// </summary>
        /// <param name="context">
        /// The context to register with.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The object is already attached to a context.
        /// </exception>
        HCC_EXPORT void Attach( Context& context );

        /// <summary>
        /// Removes this object from the registry of its context. Does nothing when not
        /// attached.
        /// </summary>
        HCC_EXPORT void Detach( ) noexcept;

        /// <summary>
        /// Cancels every operation this object has pending.
        /// </summary>
        /// <remarks>
        /// Called by the context when it stops, with the registry lock held and possibly
        /// more than once. Implementations must not block on work performed by the
        /// context's worker threads, and must tolerate being called when nothing is
        /// pending.
        /// </remarks>
        virtual void CancelPendingOperations( ) noexcept = 0;
    public:
        ContextObject( const ContextObject& other ) = delete;
        ContextObject& operator = ( const ContextObject& other ) = delete;

        /// <summary>
        /// Gets the context this object is attached to.
        /// </summary>
        /// <returns>
        /// The context, or nullptr when the object is not attached.
        /// </returns>
        [[nodiscard]] Context* GetContext( ) const noexcept
        {
            return context_.load( std::memory_order_acquire );
        }

        /// <summary>
        /// Gets the context this object is attached to.
        /// </summary>
        /// <returns>
        /// The context.
        /// </returns>
        /// <exception cref="std::logic_error">
        /// The object is not attached to a context.
        /// </exception>
        [[nodiscard]] Context& RequireContext( ) const
        {
            auto* context = GetContext( );
            if ( !context )
            {
                throw std::logic_error( "The object is not attached to an I/O context" );
            }
            return *context;
        }
    };

    namespace Internal
    {
        template<typename Function>
        class PostedFunction;
        class ScheduleAwaiter;
    }

    /// <summary>
    /// Base class for asynchronous I/O notification handlers.
    /// </summary>
    /// <remarks>
    /// <p>
    /// Classes derived from <c>ContextHandler</c> are responsible for initializing
    /// asynchronous I/O requests, and handling I/O completion notifications.
    /// </p>
    /// <p>
    /// There are usually a one-to-one relationship between a handle and an instance of a
    /// class derived from <c>ContextHandler</c>.
    /// </p>
    /// </remarks>
    class ContextHandler abstract : public std::enable_shared_from_this<ContextHandler>
    {
        friend class Context;
        mutable std::weak_ptr<Context> context_;
    public:
        using Message = IOCompletionPort::Message;
    protected:
        /// <summary>
        /// Initializes a new instance of <c>ContextHandler</c>.
        /// </summary>
        /// <param name="context">
        /// The context to which the handler belongs. The caller must add the handler
        /// explicitly.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The context is null.
        /// </exception>
        ContextHandler( const std::shared_ptr<Context>& context );
    public:
        virtual ~ContextHandler( ) = default;

        /// <summary>
        /// Retrieves a const reference to the <c>IO::Context</c> that this
        /// <c>ContextHandler</c> is bound to.
        /// </summary>
        /// <returns>
        /// A const reference to the IO::Context
        /// </returns>
        std::shared_ptr<const IO::Context> Context( ) const noexcept
        {
            return context_.lock();
        }
        /// <summary>
        /// Retrieves a reference to the <c>IO::Context</c> that this
        /// <c>ContextHandler</c> is bound to.
        /// </summary>
        /// <returns>
        /// A reference to the IO::Context
        /// </returns>
        std::shared_ptr<IO::Context> Context( ) noexcept
        {
            return context_.lock( );
        }

        /// <summary>
        /// Starts the <c>ContextHandler</c>.
        /// </summary>
        /// <remarks>
        /// <p>
        /// Called by the <c>IO::Context</c> after the context has populated its
        /// thread-pool for every <c>ContextHandler</c> added to the context before the
        /// context is started.
        /// </p>
        /// If a <c>ContextHandler</c> is added to the <c>IO::Context</c> after the
        /// context is started, the caller must call <c>Start()</c> on the
        /// <c>ContextHandler</c> after it has been added to the <c>IO::Context</c>.
        /// </remarks>
        virtual void Start( )
        {
        }

        /// <summary>
        /// Called by the context when it stops.
        /// </summary>
        virtual void Stop( )
        {
        }
    protected:
        /// <summary>
        /// This function is responsible for handling the I/O completion notification
        /// messages
        /// </summary>
        /// <param name="message">
        /// The I/O completion notification received from the completion queue of the I/O
        /// completion port.
        /// </param>
        /// <returns>
        /// <c>true</c> if the handler successfully processed the I/O completion
        /// notification message, otherwise false.
        /// </returns>
        virtual bool Process( Message& message ) = 0;

        /// <summary>
        /// This is the last function that gets called when an I/O completion notification
        /// message is processed asynchronously be a thread in the thread-pool.
        /// </summary>
        /// <param name="message">
        /// The I/O completion notification received from the completion queue of the I/O
        /// completion port.
        /// </param>
        /// <remarks>
        /// <p>
        /// If the <c>IO::Request</c> object for the asynchronous operation was allocated
        /// dynamically, the this function must be overridden to release the
        /// <c>IO::Request</c> object.
        /// </p>
        /// <code>
        /// auto* request = message.Request( );
        /// delete request;
        /// </code>
        /// <p>
        /// It is generally simpler to have a single instance of each <c>IO::Request</c>
        /// derived type required for an implementation of an <c>IO::ContextHandler</c>
        /// that shares the lifetime of that <c>IO::ContextHandler</c> implementation. If
        /// this is the case, then there is no need to override this function.
        /// </p>
        /// <p>
        /// Another option would be to have a pool of <c>IO::Request</c> derived objects,
        /// and then override this function to release the <c>IO::Request</c> derived
        /// objects back to the pool.
        /// </p>
        /// </remarks>
        virtual void ProcessDone( Message& message )
        {

        }

        void BindRequestToContext( IO::Request* request ) const
        {
            if ( !request )
            {
                throw std::invalid_argument( "I/O request cannot be null" );
            }
            request->SetContext( context_ );
        }

    };

    /// <summary>
    /// An I/O completion port with an attached thread pool that runs completion handlers,
    /// posted functions, timers, waits and coroutines.
    /// </summary>
    /// <remarks>
    /// Context plays the role that io_context plays in Boost.Asio, built directly on the
    /// Windows I/O completion port.
    /// <list type="bullet">
    /// <item>
    /// <description>
    /// Overlapped I/O. Any handle that supports overlapped I/O can be associated with the
    /// context: files, pipes, sockets, serial ports, HTTP request queues and devices. See
    /// OverlappedHandle and Net::Sockets::Socket.
    /// </description>
    /// </item>
    /// <item>
    /// <description>
    /// Waitable kernel objects. HandleWaiter delivers the signaled state of an event,
    /// mutex, semaphore, waitable timer, process, thread or any other waitable handle.
    /// Timer provides delays and deadlines.
    /// </description>
    /// </item>
    /// <item>
    /// <description>
    /// Functions. Post and Dispatch run a callable on a worker thread, and Strand runs
    /// callables one at a time.
    /// </description>
    /// </item>
    /// <item>
    /// <description>
    /// Coroutines. Every asynchronous operation has an awaitable form, see Task, Spawn
    /// and Schedule.
    /// </description>
    /// </item>
    /// </list>
    /// <para>
    /// Threading. Start creates the worker threads and Stop joins them. Completion
    /// handlers and resumed coroutines run on worker threads, concurrently unless
    /// serialized through a Strand. The I/O completion port limits the number of runnable
    /// workers to the concurrency value, and releases another worker when one blocks.
    /// </para>
    /// <para>
    /// Stopping. Stop refuses new work, cancels the pending operations of every attached
    /// I/O object, waits until all outstanding work has been delivered on the worker
    /// threads, and then joins the workers. Every operation that was started therefore
    /// completes exactly once, cancelled ones with WinError::OperationAborted. Stop
    /// blocks for as long as a handler or posted function blocks.
    /// </para>
    /// <para>
    /// Lifetime. The context must outlive the I/O objects attached to it, and must be
    /// destroyed from a thread that is not one of its workers.
    /// </para>
    /// <para>
    /// The ContextHandler and Request classes are an older interface that remains
    /// supported. Their completions are routed by completion key and are not tracked by
    /// Stop.
    /// </para>
    /// </remarks>
    class Context : public std::enable_shared_from_this<Context>, public IOCompletionPort
    {
        friend class ContextObject;
    private:
        enum class State : UInt32 { Created, Starting, Running, Stopping, Stopped };
        static constexpr size_t OperationPoolCount = 4;
        static constexpr size_t SmallestPooledOperationSize = 64;
        static constexpr USHORT MaxPooledOperations = 1024;

        EventWaitHandle event_;
        EventWaitHandle drained_;
        DWORD numberOfThreads_;
        DWORD startedThreads_ = 0;
        ThreadGroup threads_;
        mutable CriticalSection criticalSection_;
        std::atomic<State> state_{ State::Created };

        // Starts at one. Stop removes that reference, so the count only reaches zero
        // once the context is stopping and every started operation has been delivered.
        std::atomic<Int64> outstandingWork_{ 1 };
        std::set<std::shared_ptr<ContextHandler>> handlers_;
        ContextObject* objects_ = nullptr;
        UInt64 objectsVersion_ = 0;
        BufferPool buffers_;
        SLIST_HEADER operationPools_[ OperationPoolCount ];

        static DWORD ValidatedConcurrency( DWORD numberOfThreads, DWORD numberOfConcurrentThreads )
        {
            if ( numberOfThreads == 0 || numberOfConcurrentThreads == 0 || numberOfConcurrentThreads > numberOfThreads )
            {
                throw std::invalid_argument( "Invalid I/O context thread count" );
            }
            return numberOfConcurrentThreads;
        }

        static constexpr size_t OperationPoolIndex( size_t size ) noexcept
        {
            return size <= 64 ? 0 : size <= 128 ? 1 : size <= 256 ? 2 : size <= 512 ? 3 : OperationPoolCount;
        }
    public:
        using Base = IOCompletionPort;
        /// <summary>
        /// Completion key that tells a worker thread to exit.
        /// </summary>
        static constexpr ULONG_PTR StopId = 1;
        /// <summary>
        /// Reserved. Retained for source compatibility; no longer used.
        /// </summary>
        static constexpr ULONG_PTR AsynchId = 2;
        /// <summary>
        /// Completion key of handles and packets whose OVERLAPPED is an IO::Operation.
        /// </summary>
        static constexpr ULONG_PTR OperationId = 3;

        /// <summary>
        /// Initializes a new Context object.
        /// </summary>
        /// <param name="numberOfThreads">
        /// The number of threads that will be added to the thread-pool when the
        /// <c>Context</c> is started.
        /// </param>
        /// <param name="numberOfConcurrentThreads">
        /// The number of threads that will be allowed to execute concurrently. Must not
        /// exceed numberOfThreads.
        /// </param>
        /// <param name="bufferSize">
        /// The size in bytes of the buffers handed out by Buffers().
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// A thread count is zero, or the concurrency exceeds the thread count.
        /// </exception>
        explicit Context( DWORD numberOfThreads, DWORD numberOfConcurrentThreads, size_t bufferSize = BufferPool::DefaultBufferSize )
            : Base( ValidatedConcurrency( numberOfThreads, numberOfConcurrentThreads ) ), event_( true ), drained_( true ), numberOfThreads_( numberOfThreads ), buffers_( bufferSize )
        {
            for ( auto& pool : operationPools_ )
            {
                InitializeSListHead( &pool );
            }
        }

        /// <summary>
        /// Initializes a new Context object that allows half of its threads, and at least
        /// one, to run concurrently.
        /// </summary>
        /// <param name="numberOfThreads">
        /// The number of threads in the thread pool.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// numberOfThreads is zero.
        /// </exception>
        explicit Context( DWORD numberOfThreads )
            : Context( numberOfThreads, ( std::max )( numberOfThreads / 2, static_cast<DWORD>( 1 ) ) )
        {
        }

        /// <summary>
        /// Initializes a new Context object sized for the machine: one concurrently
        /// running thread per logical processor, and twice that many threads in the pool
        /// so that a worker that blocks can be replaced.
        /// </summary>
        Context( )
            : Context( static_cast<DWORD>( Thread::HardwareConcurrency( ) ) * 2, static_cast<DWORD>( Thread::HardwareConcurrency( ) ) )
        {
        }
        Context( const Context& other ) = delete;
        Context( Context&& other ) = delete;

        /// <summary>
        /// Stops the workers and destroys the context.
        /// </summary>
        /// <remarks>
        /// The final owner must release the context outside its worker and stop
        /// callbacks. Derived contexts must stop before their own destruction begins.
        /// </remarks>
        HCC_EXPORT virtual ~Context( );

        Context& operator = ( const Context& other ) = delete;
        Context& operator = ( Context&& other ) = delete;


        /// <summary>
        /// Adds the specified <c>ContextHandler</c> to this context.
        /// </summary>
        /// <param name="handler">
        /// Pointer to the <c>ContextHandler</c> that will be added to the context.
        /// </param>
        /// <remarks>
        /// Handlers added during or after startup must be started by the caller. Keep the
        /// handler alive until its I/O is drained.
        /// </remarks>
        /// <returns>
        /// <c>true</c> if the handler was added.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The handler is null or belongs to another context.
        /// </exception>
        bool Add( std::shared_ptr<ContextHandler> handler )
        {
            if ( !handler || handler->context_.lock( ).get( ) != this )
            {
                throw std::invalid_argument( "Handler must belong to this I/O context" );
            }
            std::lock_guard guard( criticalSection_ );
            if ( state_ == State::Stopping || state_ == State::Stopped )
            {
                throw std::logic_error( "Cannot add a handler to a stopped I/O context" );
            }
            return handlers_.emplace( std::move( handler ) ).second;
        }

        /// <summary>
        /// Removes the specified <c>ContextHandler</c> from this context. There should be
        /// no outstanding I/O requests for this <c>ContextHandler</c>.
        /// </summary>
        /// <remarks>
        /// The caller must ensure no completion can still reference the handler.
        /// </remarks>
        /// <param name="handler">
        /// Pointer to the <c>ContextHandler</c> that will be removed.
        /// </param>
        /// <returns>
        /// <c>true</c> if the <c>ContextHandler</c> was removed.
        /// </returns>
        bool Remove( std::shared_ptr<ContextHandler> handler )
        {
            std::lock_guard guard( criticalSection_ );
            return handlers_.erase( handler ) != 0;
        }

        /// <summary>
        /// Populates the thread-pool before calling Start on each instance of a
        /// <c>ContextHandler</c> derived class that has been added to the context.
        /// </summary>
        /// <remarks>
        /// A context can only be started once.
        /// </remarks>
        HCC_EXPORT void Start( );

        /// <summary>
        /// Stops handlers, signals the workers and waits for them to terminate.
        /// </summary>
        /// <remarks>
        /// Call from outside the worker pool. Handlers must cancel and drain outstanding
        /// I/O before shutdown.
        /// </remarks>
        HCC_EXPORT void Stop( );
    protected:
        /// <summary>
        /// Called for messages that were not successfully handled by their associated
        /// <c>ContextHandler</c>.
        /// </summary>
        /// <param name="message">
        /// The I/O completion notification received from the completion queue of the I/O
        /// completion port.
        /// </param>
        /// <remarks>
        /// The current default implementation does nothing.
        /// </remarks>
        HCC_EXPORT virtual void HandleUnprocessedMessage( Message& message );
        /// <summary>
        /// Implements the per thread message loop.
        /// </summary>
        HCC_EXPORT virtual void ProcessRequests( );
    private:
        void CompleteOperation( Operation* operation, DWORD errorCode, DWORD numberOfBytesTransferred );
        void CancelAttachedObjects( ) noexcept;
    public:
        /// <summary>
        /// Indicates whether the context accepts new work.
        /// </summary>
        /// <returns>
        /// True from the beginning of Start until Stop is called.
        /// </returns>
        [[nodiscard]] bool IsRunning( ) const noexcept
        {
            const auto state = state_.load( std::memory_order_acquire );
            return state == State::Running || state == State::Starting;
        }

        /// <summary>
        /// Indicates whether the calling thread is one of this context's worker threads.
        /// </summary>
        /// <returns>
        /// True when called from a worker thread of this context.
        /// </returns>
        [[nodiscard]] HCC_EXPORT bool IsWorkerThread( ) const noexcept;

        /// <summary>
        /// Gets the number of threads in the thread pool.
        /// </summary>
        /// <returns>
        /// The number of worker threads created by Start.
        /// </returns>
        [[nodiscard]] DWORD NumberOfThreads( ) const noexcept
        {
            return numberOfThreads_;
        }

        /// <summary>
        /// Gets the buffer pool owned by this context.
        /// </summary>
        /// <returns>
        /// A pool of fixed-size buffers for I/O. Buffers may outlive the context.
        /// </returns>
        [[nodiscard]] const BufferPool& Buffers( ) const noexcept
        {
            return buffers_;
        }

        /// <summary>
        /// Registers one unit of outstanding work, provided the context accepts new work.
        /// </summary>
        /// <returns>
        /// True when the work was registered; false when the context is not running.
        /// </returns>
        /// <remarks>
        /// Every successful call must be matched by exactly one completion delivered
        /// through an Operation, or by one call to EndWork. Stop waits until the count is
        /// balanced. This is infrastructure for implementing I/O objects.
        /// </remarks>
        [[nodiscard]] bool TryBeginWork( ) noexcept
        {
            
            // Count first, then check the state. Stop publishes the state first and then
            // releases its own reference, so it cannot miss work that saw the context running.
            outstandingWork_.fetch_add( 1, std::memory_order_seq_cst );
            const auto state = state_.load( std::memory_order_seq_cst );
            if ( state == State::Running || state == State::Starting ) [[likely]]
            {
                return true;
            }
            EndWork( );
            return false;
        }

        /// <summary>
        /// Releases one unit of outstanding work registered by TryBeginWork.
        /// </summary>
        void EndWork( ) noexcept
        {
            if ( outstandingWork_.fetch_sub( 1, std::memory_order_seq_cst ) == 1 )
            {
                ::SetEvent( drained_.GetHandle( ) );
            }
        }

        /// <summary>
        /// Allocates memory for an operation from the context's free lists.
        /// </summary>
        /// <param name="size">
        /// The number of bytes required.
        /// </param>
        /// <returns>
        /// Memory aligned to MEMORY_ALLOCATION_ALIGNMENT.
        /// </returns>
        /// <remarks>
        /// Blocks of up to 512 bytes are recycled through lock-free lists, so
        /// steady-state operation does not touch the process heap. Release with
        /// FreeOperationMemory, passing the same size.
        /// </remarks>
        /// <exception cref="std::bad_alloc">
        /// Memory could not be allocated.
        /// </exception>
        [[nodiscard]] void* AllocateOperationMemory( size_t size )
        {
            const auto index = OperationPoolIndex( size );
            if ( index < OperationPoolCount )
            {
                if ( auto* entry = InterlockedPopEntrySList( &operationPools_[ index ] ) )
                {
                    return entry;
                }
                size = SmallestPooledOperationSize << index;
            }
            auto* memory = _aligned_malloc( size, MEMORY_ALLOCATION_ALIGNMENT );
            if ( !memory )
            {
                throw std::bad_alloc( );
            }
            return memory;
        }

        /// <summary>
        /// Releases memory obtained from AllocateOperationMemory.
        /// </summary>
        /// <param name="memory">
        /// The block to release.
        /// </param>
        /// <param name="size">
        /// The size that was passed to AllocateOperationMemory.
        /// </param>
        void FreeOperationMemory( void* memory, size_t size ) noexcept
        {
            const auto index = OperationPoolIndex( size );
            if ( index < OperationPoolCount && QueryDepthSList( &operationPools_[ index ] ) < MaxPooledOperations )
            {
                InterlockedPushEntrySList( &operationPools_[ index ], static_cast<PSLIST_ENTRY>( memory ) );
                return;
            }
            _aligned_free( memory );
        }

        /// <summary>
        /// Constructs an object in memory taken from the context's free lists.
        /// </summary>
        /// <typeparam name="T">
        /// The type to construct. Its alignment must not exceed
        /// MEMORY_ALLOCATION_ALIGNMENT.
        /// </typeparam>
        /// <typeparam name="Args">
        /// The constructor argument types.
        /// </typeparam>
        /// <param name="args">
        /// Arguments forwarded to the constructor of T.
        /// </param>
        /// <returns>
        /// The new object. Destroy it with DeleteOperation.
        /// </returns>
        template<typename T, typename... Args>
        [[nodiscard]] T* NewOperation( Args&&... args )
        {
            static_assert( alignof( T ) <= MEMORY_ALLOCATION_ALIGNMENT, "Over-aligned types cannot be allocated from the operation pool" );
            void* memory = AllocateOperationMemory( sizeof( T ) );
            try
            {
                return ::new ( memory ) T( std::forward<Args>( args )... );
            }
            catch ( ... )
            {
                FreeOperationMemory( memory, sizeof( T ) );
                throw;
            }
        }

        /// <summary>
        /// Destroys an object created by NewOperation and recycles its memory.
        /// </summary>
        /// <typeparam name="T">
        /// The exact type that was passed to NewOperation.
        /// </typeparam>
        /// <param name="operation">
        /// The object to destroy.
        /// </param>
        template<typename T>
        void DeleteOperation( T* operation ) noexcept
        {
            operation->~T( );
            FreeOperationMemory( operation, sizeof( T ) );
        }

        /// <summary>
        /// Queues the completion of an operation, to be delivered on a worker thread.
        /// </summary>
        /// <param name="operation">
        /// An operation whose work was registered with TryBeginWork.
        /// </param>
        /// <param name="errorCode">
        /// The error code to deliver.
        /// </param>
        /// <param name="numberOfBytesTransferred">
        /// The byte count to deliver.
        /// </param>
        /// <remarks>
        /// Used for operations that finished without the kernel queuing a completion
        /// packet. Delivery through the port keeps handlers from running inside the
        /// function that started the operation. If the port cannot accept the packet, the
        /// completion is delivered on the calling thread instead, so that it is never
        /// lost.
        /// </remarks>
        HCC_EXPORT void PostCompletion( Operation* operation, DWORD errorCode, DWORD numberOfBytesTransferred ) noexcept;

        /// <summary>
        /// Associates a handle opened for overlapped I/O with this context, so that its
        /// completions are delivered to the IO::Operation that started them.
        /// </summary>
        /// <param name="handle">
        /// A file, pipe, socket, device or other handle opened with FILE_FLAG_OVERLAPPED.
        /// </param>
        /// <param name="skipCompletionPortOnSuccess">
        /// True to ask the kernel not to queue a completion packet when an operation
        /// completes synchronously. Coroutines then continue without a thread switch.
        /// </param>
        /// <returns>
        /// True when synchronous completions skip the port; pass this value to Initiate.
        /// </returns>
        /// <remarks>
        /// A handle can be associated with one completion port only, and cannot be
        /// dissociated.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The handle could not be associated with the port.
        /// </exception>
        HCC_EXPORT bool Associate( HANDLE handle, bool skipCompletionPortOnSuccess = true );

        /// <summary>
        /// Determines whether the kernel will queue a completion packet for an overlapped
        /// call.
        /// </summary>
        /// <param name="result">
        /// ERROR_SUCCESS, ERROR_IO_PENDING or the error returned by the call.
        /// </param>
        /// <param name="skipCompletionPortOnSuccess">
        /// The value returned by Associate for the handle.
        /// </param>
        /// <returns>
        /// True when a packet will arrive; false when the caller must deliver the
        /// completion.
        /// </returns>
        /// <remarks>
        /// A packet is queued when the call is pending, and when it succeeded immediately
        /// on a handle that does not skip the port. A call that fails with any other code
        /// has not started an operation, so nothing will be queued for it. A warning
        /// status from the kernel, such as a partially read pipe message, is not reported
        /// synchronously: the call returns ERROR_IO_PENDING and the packet carries
        /// ERROR_MORE_DATA.
        /// </remarks>
        [[nodiscard]] static constexpr bool CompletionIsQueued( DWORD result, bool skipCompletionPortOnSuccess ) noexcept
        {
            return result == ERROR_IO_PENDING || ( result == ERROR_SUCCESS && !skipCompletionPortOnSuccess );
        }

        /// <summary>
        /// Starts an overlapped call and guarantees that its outcome reaches the
        /// operation's completion function on a worker thread.
        /// </summary>
        /// <typeparam name="Initiator">
        /// A callable taking OVERLAPPED* and returning a Win32 error code.
        /// </typeparam>
        /// <param name="operation">
        /// An operation whose work was registered with TryBeginWork.
        /// </param>
        /// <param name="skipCompletionPortOnSuccess">
        /// The value returned by Associate for the handle.
        /// </param>
        /// <param name="initiator">
        /// Makes the overlapped call and returns ERROR_SUCCESS, ERROR_IO_PENDING, or the
        /// error that the call failed with.
        /// </param>
        /// <remarks>
        /// When this function returns normally, ownership of the operation has passed to
        /// its completion function and the operation may already have been released. If
        /// the initiator throws, no completion is delivered and the caller still owns the
        /// operation.
        /// </remarks>
        template<typename Initiator>
            requires std::is_invocable_r_v<DWORD, Initiator&, OVERLAPPED*>
        void Initiate( Operation* operation, bool skipCompletionPortOnSuccess, Initiator&& initiator )
        {
            const DWORD result = initiator( static_cast<OVERLAPPED*>( operation ) );
            if ( CompletionIsQueued( result, skipCompletionPortOnSuccess ) )
            {
                return;
            }
            PostCompletion( operation, result, result == ERROR_SUCCESS ? static_cast<DWORD>( operation->InternalHigh ) : 0 );
        }

        using Base::Post;

        /// <summary>
        /// Queues a function to run on a worker thread.
        /// </summary>
        /// <typeparam name="Function">
        /// A callable taking no arguments.
        /// </typeparam>
        /// <param name="function">
        /// The function to run. It is decay-copied.
        /// </param>
        /// <remarks>
        /// The function never runs inside Post. An exception that escapes it is reported
        /// and does not terminate the worker.
        /// </remarks>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename Function>
            requires std::invocable<std::decay_t<Function>&>
        void Post( Function&& function )
        {
            using OperationType = Internal::PostedFunction<std::decay_t<Function>>;
            if ( !TryBeginWork( ) )
            {
                throw std::logic_error( "I/O context is not running" );
            }
            OperationType* operation = nullptr;
            try
            {
                operation = NewOperation<OperationType>( std::forward<Function>( function ) );
                Base::Post( 0, reinterpret_cast<void*>( OperationId ), operation );
            }
            catch ( ... )
            {
                if ( operation )
                {
                    DeleteOperation( operation );
                }
                EndWork( );
                throw;
            }
        }

        /// <summary>
        /// Runs a function immediately when called from a worker thread of this context,
        /// and otherwise queues it like Post.
        /// </summary>
        /// <typeparam name="Function">
        /// A callable taking no arguments.
        /// </typeparam>
        /// <param name="function">
        /// The function to run.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The function had to be queued and the context is not running.
        /// </exception>
        template<typename Function>
            requires std::invocable<std::decay_t<Function>&>
        void Dispatch( Function&& function )
        {
            if ( IsWorkerThread( ) )
            {
                std::decay_t<Function> callable( std::forward<Function>( function ) );
                callable( );
            }
            else
            {
                Post( std::forward<Function>( function ) );
            }
        }

        /// <summary>
        /// Creates an awaitable that moves the awaiting coroutine onto a worker thread.
        /// </summary>
        /// <returns>
        /// An awaitable. The co_await expression throws std::logic_error when the context
        /// is not running.
        /// </returns>
        /// <example>
        /// <code language="cpp">
        /// IO::Task&lt;int&gt; Compute( IO::Context&amp; context )
        /// {
        ///     co_await context.Schedule( );
        ///     // Now running on a worker thread.
        ///     co_return 42;
        /// }
        /// </code>
        /// </example>
        [[nodiscard]] Internal::ScheduleAwaiter Schedule( ) noexcept;

        /// <summary>
        /// Starts a task on a worker thread and lets it run to completion on its own.
        /// </summary>
        /// <typeparam name="T">
        /// The result type of the task. The result is discarded.
        /// </typeparam>
        /// <param name="task">
        /// The task to run. The context takes ownership of it.
        /// </param>
        /// <remarks>
        /// An exception that escapes the task is reported and otherwise ignored.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The task is empty.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename T>
        void Spawn( Task<T> task )
        {
            if ( !task )
            {
                throw std::invalid_argument( "Cannot spawn an empty task" );
            }
            Post( [ task = std::move( task ) ]( ) mutable
            {
                Internal::RunDetached( std::move( task ) );
            } );
        }

        /// <summary>
        /// Delegates the execution of a callable object to a thread in the thread-pool.
        /// </summary>
        /// <param name="function">
        /// The callable object to execute in a thread in the thread-pool.
        /// </param>
        /// <param name="...args">
        /// arguments to pass to the callable object.
        /// </param>
        /// <remarks>
        /// Equivalent to Post with the arguments bound. The context must be starting or
        /// running. Exceptions from the callable are reported by the worker.
        /// </remarks>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template <class Function, class... Args>
        void Async( Function&& function, Args&&... args ) const
        {
            using TupleType = std::tuple<std::decay_t<Function>, std::decay_t<Args>...>;
            const_cast<Context*>( this )->Post( [ tuple = TupleType( std::forward<Function>( function ), std::forward<Args>( args )... ) ]( ) mutable
            {
                std::apply( []( auto&&... items )
                {
                    std::invoke( std::move( items )... );
                }, std::move( tuple ) );
            } );
        }
    };

    
    inline ContextHandler::ContextHandler( const std::shared_ptr<IO::Context>& context )
        : context_( context )
    {
        if ( !context )
        {
            throw std::invalid_argument( "I/O context cannot be null" );
        }
    }

    class Timer;
    class HandleWaiter;

    namespace Internal
    {
        // Moves a member out of a pooled operation and releases the operation, in that
        // order, so the memory is recycled before the handler runs and is not leaked
        // if moving the member throws.
        template<typename OperationT, typename MemberT>
        MemberT TakeAndRelease( Context& context, OperationT* operation, MemberT& member )
        {
            struct Releaser
            {
                Context& context_;
                OperationT* operation_;
                ~Releaser( )
                {
                    context_.DeleteOperation( operation_ );
                }
            } releaser{ context, operation };
            return MemberT( std::move( member ) );
        }

        template<typename Function>
        class PostedFunction final : public Operation
        {
            Function function_;

            static void Invoke( Operation* operation, Context& context, DWORD, DWORD )
            {
                auto* self = static_cast<PostedFunction*>( operation );
                Function function = TakeAndRelease( context, self, self->function_ );
                function( );
            }
        public:
            template<typename F>
            explicit PostedFunction( F&& function )
                : Operation( &Invoke ), function_( std::forward<F>( function ) )
            {
            }
        };

        class ScheduleAwaiter final : public Operation
        {
            Context& context_;
            std::coroutine_handle<> continuation_;

            static void Resume( Operation* operation, Context&, DWORD, DWORD )
            {
                static_cast<ScheduleAwaiter*>( operation )->continuation_.resume( );
            }
        public:
            explicit ScheduleAwaiter( Context& context ) noexcept
                : Operation( &Resume ), context_( context )
            {
            }
            constexpr bool await_ready( ) const noexcept
            {
                return false;
            }
            void await_suspend( std::coroutine_handle<> continuation )
            {
                continuation_ = continuation;
                if ( !context_.TryBeginWork( ) )
                {
                    throw std::logic_error( "I/O context is not running" );
                }
                try
                {
                    // The coroutine may be resumed, and this awaiter destroyed, before Post returns.
                    context_.Post( 0, reinterpret_cast<void*>( Context::OperationId ), this );
                }
                catch ( ... )
                {
                    context_.EndWork( );
                    throw;
                }
            }
            constexpr void await_resume( ) const noexcept
            {
            }
        };

        struct IoResultConverter
        {
            static constexpr IoResult Convert( DWORD errorCode, DWORD numberOfBytesTransferred ) noexcept
            {
                return IoResult{ static_cast<WinError>( errorCode ), numberOfBytesTransferred };
            }
        };

        struct ExpiredConverter
        {
            static constexpr bool Convert( DWORD errorCode, DWORD ) noexcept
            {
                return errorCode == ERROR_SUCCESS;
            }
        };

        struct WaitResultConverter
        {
            static constexpr WaitResult Convert( DWORD errorCode, DWORD waitResult ) noexcept
            {
                if ( errorCode != ERROR_SUCCESS )
                {
                    return WaitResult::Cancelled;
                }
                if ( waitResult == WAIT_TIMEOUT )
                {
                    return WaitResult::Timeout;
                }
                if ( waitResult >= WAIT_ABANDONED_0 && waitResult < WAIT_ABANDONED_0 + MAXIMUM_WAIT_OBJECTS )
                {
                    return WaitResult::Abandoned;
                }
                return WaitResult::Signaled;
            }
        };

        // A pooled operation that passes its converted result to a handler.
        template<typename Handler, typename Converter>
        class HandlerOperation final : public Operation
        {
            Handler handler_;

            static void Invoke( Operation* operation, Context& context, DWORD errorCode, DWORD numberOfBytesTransferred )
            {
                auto* self = static_cast<HandlerOperation*>( operation );
                Handler handler = TakeAndRelease( context, self, self->handler_ );
                handler( Converter::Convert( errorCode, numberOfBytesTransferred ) );
            }
        public:
            template<typename H>
            explicit HandlerOperation( H&& handler )
                : Operation( &Invoke ), handler_( std::forward<H>( handler ) )
            {
            }
        };

        template<typename Handler>
        using IoHandlerOperation = HandlerOperation<Handler, IoResultConverter>;

        // Registers work, creates a pooled operation and starts it. The initiator receives
        // the operation and returns the Win32 result of the overlapped call.
        template<typename OperationT, typename Initiator, typename... Args>
        void BeginOperation( Context& context, bool skipCompletionPortOnSuccess, Initiator&& initiator, Args&&... args )
        {
            if ( !context.TryBeginWork( ) )
            {
                throw std::logic_error( "I/O context is not running" );
            }
            OperationT* operation = nullptr;
            try
            {
                operation = context.NewOperation<OperationT>( std::forward<Args>( args )... );
                context.Initiate( operation, skipCompletionPortOnSuccess, [ &initiator, operation ]( OVERLAPPED* ) -> DWORD
                {
                    return initiator( operation );
                } );
            }
            catch ( ... )
            {
                // Only reached when no completion will be delivered.
                if ( operation )
                {
                    context.DeleteOperation( operation );
                }
                context.EndWork( );
                throw;
            }
        }

        // Base class for awaiters that are themselves the OVERLAPPED of the operation,
        // so that awaiting I/O allocates nothing.
        class AwaitableOperation : public Operation
        {
            Context* context_;
            std::coroutine_handle<> continuation_;
            DWORD errorCode_ = ERROR_SUCCESS;
            DWORD numberOfBytesTransferred_ = 0;

            static void Resume( Operation* operation, Context&, DWORD errorCode, DWORD numberOfBytesTransferred )
            {
                auto* self = static_cast<AwaitableOperation*>( operation );
                self->errorCode_ = errorCode;
                self->numberOfBytesTransferred_ = numberOfBytesTransferred;
                self->continuation_.resume( );
            }
        protected:
            explicit AwaitableOperation( Context* context ) noexcept
                : Operation( &Resume ), context_( context )
            {
            }
            ~AwaitableOperation( ) = default;

            [[nodiscard]] Context* GetContext( ) const noexcept
            {
                return context_;
            }
            [[nodiscard]] DWORD ErrorCode( ) const noexcept
            {
                return errorCode_;
            }
            void SetErrorCode( DWORD errorCode ) noexcept
            {
                errorCode_ = errorCode;
            }
            [[nodiscard]] IoResult Result( ) const noexcept
            {
                return IoResult{ static_cast<WinError>( errorCode_ ), numberOfBytesTransferred_ };
            }

            // Returns true when the coroutine must stay suspended, false when the
            // operation finished without a completion packet and the coroutine continues.
            template<typename Initiator>
            bool Suspend( std::coroutine_handle<> continuation, bool skipCompletionPortOnSuccess, Initiator&& initiator )
            {
                continuation_ = continuation;
                if ( !context_ || !context_->TryBeginWork( ) )
                {
                    errorCode_ = ERROR_OPERATION_ABORTED;
                    return false;
                }
                DWORD result = ERROR_SUCCESS;
                try
                {
                    result = initiator( static_cast<OVERLAPPED*>( this ) );
                }
                catch ( ... )
                {
                    context_->EndWork( );
                    throw;
                }
                if ( Context::CompletionIsQueued( result, skipCompletionPortOnSuccess ) )
                {
                    // The operation may already have completed on another thread, in which
                    // case this awaiter no longer exists. Nothing may touch it from here on.
                    return true;
                }
                errorCode_ = result;
                numberOfBytesTransferred_ = result == ERROR_SUCCESS ? static_cast<DWORD>( InternalHigh ) : 0;
                context_->EndWork( );
                return false;
            }
        public:
            constexpr bool await_ready( ) const noexcept
            {
                return false;
            }
        };

        template<typename Initiator>
        class OverlappedAwaiter final : public AwaitableOperation
        {
            HANDLE handle_;
            bool skipCompletionPortOnSuccess_;
            Initiator initiator_;
        public:
            template<typename I>
            OverlappedAwaiter( Context* context, HANDLE handle, bool skipCompletionPortOnSuccess, UInt64 position, I&& initiator )
                : AwaitableOperation( context ), handle_( handle ), skipCompletionPortOnSuccess_( skipCompletionPortOnSuccess ), initiator_( std::forward<I>( initiator ) )
            {
                SetPosition( position );
            }
            bool await_suspend( std::coroutine_handle<> continuation )
            {
                return Suspend( continuation, skipCompletionPortOnSuccess_, [ this ]( OVERLAPPED* overlapped ) -> DWORD
                {
                    return initiator_( handle_, overlapped );
                } );
            }
            IoResult await_resume( ) const noexcept
            {
                return Result( );
            }
        };

        class TimerAwaiter final : public Operation
        {
            Timer& timer_;
            Int64 dueTime_;
            std::coroutine_handle<> continuation_;
            DWORD errorCode_ = ERROR_SUCCESS;

            static void Resume( Operation* operation, Context&, DWORD errorCode, DWORD )
            {
                auto* self = static_cast<TimerAwaiter*>( operation );
                self->errorCode_ = errorCode;
                self->continuation_.resume( );
            }
        public:
            TimerAwaiter( Timer& timer, Int64 dueTime ) noexcept
                : Operation( &Resume ), timer_( timer ), dueTime_( dueTime )
            {
            }
            constexpr bool await_ready( ) const noexcept
            {
                return false;
            }
            inline bool await_suspend( std::coroutine_handle<> continuation );
            bool await_resume( ) const noexcept
            {
                return errorCode_ == ERROR_SUCCESS;
            }
        };

        class WaitAwaiter final : public Operation
        {
            HandleWaiter& waiter_;
            Int64 timeout_;
            bool hasTimeout_;
            std::coroutine_handle<> continuation_;
            DWORD errorCode_ = ERROR_SUCCESS;
            DWORD waitResult_ = WAIT_OBJECT_0;

            static void Resume( Operation* operation, Context&, DWORD errorCode, DWORD waitResult )
            {
                auto* self = static_cast<WaitAwaiter*>( operation );
                self->errorCode_ = errorCode;
                self->waitResult_ = waitResult;
                self->continuation_.resume( );
            }
        public:
            WaitAwaiter( HandleWaiter& waiter, bool hasTimeout, Int64 timeout ) noexcept
                : Operation( &Resume ), waiter_( waiter ), timeout_( timeout ), hasTimeout_( hasTimeout )
            {
            }
            constexpr bool await_ready( ) const noexcept
            {
                return false;
            }
            inline bool await_suspend( std::coroutine_handle<> continuation );
            WaitResult await_resume( ) const noexcept
            {
                return WaitResultConverter::Convert( errorCode_, waitResult_ );
            }
        };

        // Converts a relative delay to the negative FILETIME form used by the thread pool.
        inline Int64 RelativeDueTime( const TimeSpan& delay )
        {
            const auto ticks = delay.Ticks( );
            if ( ticks < 0 )
            {
                throw std::out_of_range( "A delay or timeout cannot be negative" );
            }
            return -ticks;
        }
    }

    inline Internal::ScheduleAwaiter Context::Schedule( ) noexcept
    {
        return Internal::ScheduleAwaiter( *this );
    }

    /// <summary>
    /// Associates a handle opened for overlapped I/O with an IO::Context and starts
    /// asynchronous operations on it.
    /// </summary>
    /// <remarks>
    /// OverlappedHandle works with every kind of handle that an I/O completion port
    /// accepts: files, named pipes, mailslots, serial ports, volumes, devices and HTTP
    /// request queues. ReadAsync and WriteAsync cover the common cases, and
    /// OverlappedAsync runs any API that takes an OVERLAPPED pointer, for example
    /// ConnectNamedPipe, DeviceIoControl, LockFileEx, ReadDirectoryChangesW or
    /// WaitCommEvent.
    /// <para>
    /// The handle is borrowed. It must have been opened with FILE_FLAG_OVERLAPPED, must
    /// remain open for the lifetime of this object, and must not already be associated
    /// with a completion port. Destroy the OverlappedHandle before closing the handle.
    /// Buffers passed to an operation must stay valid until the operation completes.
    /// </para>
    /// <para>
    /// Results are reported as IoResult values. Reading at the end of a file completes
    /// with WinError::HandleEndOfFile, and reading a pipe whose writer has closed
    /// completes with WinError::BrokenPipe. Reading a pipe message that is larger than
    /// the buffer completes with ERROR_MORE_DATA and the number of bytes that did fit;
    /// the rest of the message is returned by the following reads.
    /// </para>
    /// <example>
    /// <code language="cpp">
    /// IO::Task&lt;size_t&gt; ReadAll( IO::Context&amp; context,
    ///     IO::FileStream&amp; file,
    ///     std::vector&lt;Byte&gt;&amp; destination )
    /// {
    ///     IO::OverlappedHandle handle( context, file.Handle( ) );
    ///     auto buffer = context.Buffers( ).Acquire( );
    ///     UInt64 position = 0;
    ///     for ( ;; )
    ///     {
    ///         auto result = co_await handle.ReadAsync( buffer.data( ),
    ///             static_cast&lt;UInt32&gt;( buffer.size( ) ), position );
    ///         if ( !result || result.BytesTransferred == 0 ) break;
    ///         destination.insert( destination.end( ), buffer.data( ),
    ///             buffer.data( ) + result.BytesTransferred );
    ///         position += result.BytesTransferred;
    ///     }
    ///     co_return destination.size( );
    /// }
    /// </code>
    /// </example>
    /// </remarks>
    class OverlappedHandle : public ContextObject
    {
        HANDLE handle_;
        bool skipCompletionPortOnSuccess_ = false;
    protected:
        void CancelPendingOperations( ) noexcept override
        {
            ::CancelIoEx( handle_, nullptr );
        }
    public:
        /// <summary>
        /// Associates a handle with a context.
        /// </summary>
        /// <param name="context">
        /// The context whose worker threads will deliver the completions.
        /// </param>
        /// <param name="handle">
        /// A handle opened for overlapped I/O.
        /// </param>
        /// <param name="skipCompletionPortOnSuccess">
        /// True to let operations that complete synchronously continue without going
        /// through the completion port.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The handle is null or invalid.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The handle could not be associated with the completion port.
        /// </exception>
        OverlappedHandle( Context& context, HANDLE handle, bool skipCompletionPortOnSuccess = true )
            : handle_( handle )
        {
            if ( !handle || handle == INVALID_HANDLE_VALUE )
            {
                throw std::invalid_argument( "A valid handle is required" );
            }
            skipCompletionPortOnSuccess_ = context.Associate( handle, skipCompletionPortOnSuccess );
            Attach( context );
        }

        /// <summary>
        /// Detaches from the context. Does not close the handle or cancel pending
        /// operations.
        /// </summary>
        ~OverlappedHandle( ) override
        {
            Detach( );
        }

        /// <summary>
        /// Gets the borrowed handle.
        /// </summary>
        /// <returns>
        /// The handle passed to the constructor.
        /// </returns>
        [[nodiscard]] HANDLE Handle( ) const noexcept
        {
            return handle_;
        }

        /// <summary>
        /// Cancels every operation pending on the handle.
        /// </summary>
        /// <returns>
        /// True when at least one operation was cancelled.
        /// </returns>
        /// <remarks>
        /// Cancelled operations complete with WinError::OperationAborted.
        /// </remarks>
        bool Cancel( ) const noexcept
        {
            return ::CancelIoEx( handle_, nullptr ) != FALSE;
        }

        /// <summary>
        /// Starts an arbitrary overlapped operation and returns an awaitable for its
        /// result.
        /// </summary>
        /// <typeparam name="Initiator">
        /// A callable taking (HANDLE, OVERLAPPED*) and returning a Win32 error code.
        /// </typeparam>
        /// <param name="initiator">
        /// Makes the overlapped call when the awaitable is awaited, and returns
        /// ERROR_SUCCESS, ERROR_IO_PENDING, or the error the call failed with.
        /// </param>
        /// <param name="position">
        /// The file position for seekable devices.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        /// <example>
        /// <code language="cpp">
        /// auto result = co_await pipe.OverlappedAsync(
        ///     []( HANDLE handle, OVERLAPPED* overlapped ) -&gt; DWORD
        /// {
        ///     return ConnectNamedPipe( handle, overlapped )
        ///         ? ERROR_SUCCESS : GetLastError( );
        /// } );
        /// </code>
        /// </example>
        template<typename Initiator>
            requires std::is_invocable_r_v<DWORD, std::decay_t<Initiator>&, HANDLE, OVERLAPPED*>
        [[nodiscard]] Internal::OverlappedAwaiter<std::decay_t<Initiator>> OverlappedAsync( Initiator&& initiator, UInt64 position = 0 ) const
        {
            return Internal::OverlappedAwaiter<std::decay_t<Initiator>>( GetContext( ), handle_, skipCompletionPortOnSuccess_, position, std::forward<Initiator>( initiator ) );
        }

        /// <summary>
        /// Starts an arbitrary overlapped operation and calls a handler when it
        /// completes.
        /// </summary>
        /// <typeparam name="Initiator">
        /// A callable taking (HANDLE, OVERLAPPED*) and returning a Win32 error code.
        /// </typeparam>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="initiator">
        /// Makes the overlapped call and returns ERROR_SUCCESS, ERROR_IO_PENDING, or an
        /// error.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread, never from inside this function.
        /// </param>
        /// <param name="position">
        /// The file position for seekable devices.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename Initiator, typename Handler>
            requires std::is_invocable_r_v<DWORD, std::decay_t<Initiator>&, HANDLE, OVERLAPPED*> && std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginOverlapped( Initiator&& initiator, Handler&& handler, UInt64 position = 0 ) const
        {
            using OperationType = Internal::IoHandlerOperation<std::decay_t<Handler>>;
            const HANDLE handle = handle_;
            Internal::BeginOperation<OperationType>( RequireContext( ), skipCompletionPortOnSuccess_, [ &initiator, handle, position ]( OperationType* operation ) -> DWORD
            {
                operation->SetPosition( position );
                return initiator( handle, static_cast<OVERLAPPED*>( operation ) );
            }, std::forward<Handler>( handler ) );
        }

        /// <summary>
        /// Reads from the handle.
        /// </summary>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the operation completes.
        /// </param>
        /// <param name="numberOfBytesToRead">
        /// The maximum number of bytes to read.
        /// </param>
        /// <param name="position">
        /// The file position to read from. Ignored by pipes and devices that do not seek.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] auto ReadAsync( void* buffer, UInt32 numberOfBytesToRead, UInt64 position = 0 ) const
        {
            return OverlappedAsync( [ buffer, numberOfBytesToRead ]( HANDLE handle, OVERLAPPED* overlapped ) -> DWORD
            {
                return ::ReadFile( handle, buffer, numberOfBytesToRead, nullptr, overlapped ) ? ERROR_SUCCESS : ::GetLastError( );
            }, position );
        }

        /// <summary>
        /// Writes to the handle.
        /// </summary>
        /// <param name="buffer">
        /// The data to write. Must stay valid until the operation completes.
        /// </param>
        /// <param name="numberOfBytesToWrite">
        /// The number of bytes to write.
        /// </param>
        /// <param name="position">
        /// The file position to write at. Ignored by pipes and devices that do not seek.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult.
        /// </returns>
        [[nodiscard]] auto WriteAsync( const void* buffer, UInt32 numberOfBytesToWrite, UInt64 position = 0 ) const
        {
            return OverlappedAsync( [ buffer, numberOfBytesToWrite ]( HANDLE handle, OVERLAPPED* overlapped ) -> DWORD
            {
                return ::WriteFile( handle, buffer, numberOfBytesToWrite, nullptr, overlapped ) ? ERROR_SUCCESS : ::GetLastError( );
            }, position );
        }

        /// <summary>
        /// Sends a control code to the device.
        /// </summary>
        /// <param name="controlCode">
        /// The control code for the operation.
        /// </param>
        /// <param name="inputBuffer">
        /// The input data, or nullptr. Must stay valid until the operation completes.
        /// </param>
        /// <param name="inputBufferSize">
        /// The size of the input data in bytes.
        /// </param>
        /// <param name="outputBuffer">
        /// Receives the output data, or nullptr. Must stay valid until the operation
        /// completes.
        /// </param>
        /// <param name="outputBufferSize">
        /// The size of the output buffer in bytes.
        /// </param>
        /// <returns>
        /// An awaitable that yields an IoResult whose byte count is the size of the
        /// output data.
        /// </returns>
        [[nodiscard]] auto IoControlAsync( DWORD controlCode, void* inputBuffer, UInt32 inputBufferSize, void* outputBuffer, UInt32 outputBufferSize ) const
        {
            return OverlappedAsync( [ controlCode, inputBuffer, inputBufferSize, outputBuffer, outputBufferSize ]( HANDLE handle, OVERLAPPED* overlapped ) -> DWORD
            {
                return ::DeviceIoControl( handle, controlCode, inputBuffer, inputBufferSize, outputBuffer, outputBufferSize, nullptr, overlapped ) ? ERROR_SUCCESS : ::GetLastError( );
            } );
        }

        /// <summary>
        /// Reads from the handle and calls a handler when the read completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// Receives the data. Must stay valid until the handler is called.
        /// </param>
        /// <param name="numberOfBytesToRead">
        /// The maximum number of bytes to read.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="position">
        /// The file position to read from.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginRead( void* buffer, UInt32 numberOfBytesToRead, Handler&& handler, UInt64 position = 0 ) const
        {
            BeginOverlapped( [ buffer, numberOfBytesToRead ]( HANDLE handle, OVERLAPPED* overlapped ) -> DWORD
            {
                return ::ReadFile( handle, buffer, numberOfBytesToRead, nullptr, overlapped ) ? ERROR_SUCCESS : ::GetLastError( );
            }, std::forward<Handler>( handler ), position );
        }

        /// <summary>
        /// Writes to the handle and calls a handler when the write completes.
        /// </summary>
        /// <typeparam name="Handler">A callable taking an IoResult.</typeparam>
        /// <param name="buffer">
        /// The data to write. Must stay valid until the handler is called.
        /// </param>
        /// <param name="numberOfBytesToWrite">
        /// The number of bytes to write.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <param name="position">
        /// The file position to write at.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, IoResult>
        void BeginWrite( const void* buffer, UInt32 numberOfBytesToWrite, Handler&& handler, UInt64 position = 0 ) const
        {
            BeginOverlapped( [ buffer, numberOfBytesToWrite ]( HANDLE handle, OVERLAPPED* overlapped ) -> DWORD
            {
                return ::WriteFile( handle, buffer, numberOfBytesToWrite, nullptr, overlapped ) ? ERROR_SUCCESS : ::GetLastError( );
            }, std::forward<Handler>( handler ), position );
        }
    };

    /// <summary>
    /// A one-shot timer whose expiry is delivered on a worker thread of an IO::Context.
    /// </summary>
    /// <remarks>
    /// A Timer supports one pending wait at a time. Starting a wait while another is
    /// pending throws std::logic_error. Cancel, destruction of the Timer, and stopping
    /// the context all complete a pending wait as cancelled. The timer is driven by the
    /// system thread pool, which only posts the expiry to the context: handlers never run
    /// on a system thread. The member functions may be called from any thread.
    /// <example>
    /// <code language="cpp">
    /// IO::Task&lt;void&gt; Pause( IO::Context&amp; context )
    /// {
    ///     IO::Timer timer( context );
    ///     bool expired = co_await timer.WaitAsync( TimeSpan::FromMilliseconds( 250 ) );
    ///     // expired is false when the wait was cancelled.
    /// }
    /// </code>
    /// </example>
    /// </remarks>
    class Timer : public ContextObject
    {
        friend class Internal::TimerAwaiter;
        PTP_TIMER timer_ = nullptr;
        // The context that pending waits are posted to. Unlike GetContext() it is not
        // cleared by Detach, and it is only used while a wait is outstanding.
        Context* owner_ = nullptr;
        SlimReaderWriterLock lock_;
        std::atomic<Operation*> pending_{ nullptr };

        static void CALLBACK OnTimer( PTP_CALLBACK_INSTANCE instance, PVOID parameter, PTP_TIMER timer );
        HCC_EXPORT void Arm( Operation* operation, Int64 dueTime );

        template<typename Handler>
        void BeginWaitUntil( Int64 dueTime, Handler&& handler )
        {
            using OperationType = Internal::HandlerOperation<std::decay_t<Handler>, Internal::ExpiredConverter>;
            auto& context = RequireContext( );
            if ( !context.TryBeginWork( ) )
            {
                throw std::logic_error( "I/O context is not running" );
            }
            OperationType* operation = nullptr;
            try
            {
                operation = context.NewOperation<OperationType>( std::forward<Handler>( handler ) );
                Arm( operation, dueTime );
            }
            catch ( ... )
            {
                if ( operation )
                {
                    context.DeleteOperation( operation );
                }
                context.EndWork( );
                throw;
            }
        }
    protected:
        HCC_EXPORT void CancelPendingOperations( ) noexcept override;
    public:
        /// <summary>
        /// Creates a timer that delivers its expiry through the specified context.
        /// </summary>
        /// <param name="context">
        /// The context whose worker threads will run the handlers.
        /// </param>
        /// <exception cref="std::system_error">
        /// The thread pool timer could not be created.
        /// </exception>
        HCC_EXPORT explicit Timer( Context& context );

        /// <summary>
        /// Cancels a pending wait and releases the timer.
        /// </summary>
        HCC_EXPORT ~Timer( ) override;

        /// <summary>
        /// Cancels the pending wait, if any.
        /// </summary>
        /// <returns>
        /// True when a wait was cancelled; false when no wait was pending or it had
        /// already expired.
        /// </returns>
        /// <remarks>
        /// A cancelled wait completes on a worker thread with a result of false.
        /// </remarks>
        HCC_EXPORT bool Cancel( ) noexcept;

        /// <summary>
        /// Waits for a delay to elapse and then calls a handler.
        /// </summary>
        /// <typeparam name="Handler">
        /// A callable taking a bool that is true when the timer expired and false when
        /// the wait was cancelled.
        /// </typeparam>
        /// <param name="delay">
        /// The delay from now. Must not be negative.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// A wait is already pending, or the context is not running.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// The delay is negative.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, bool>
        void BeginWait( const TimeSpan& delay, Handler&& handler )
        {
            BeginWaitUntil( Internal::RelativeDueTime( delay ), std::forward<Handler>( handler ) );
        }

        /// <summary>
        /// Waits until a point in time and then calls a handler.
        /// </summary>
        /// <typeparam name="Handler">
        /// A callable taking a bool that is true when the timer expired and false when
        /// the wait was cancelled.
        /// </typeparam>
        /// <param name="dueTime">
        /// The time at which the timer expires, in UTC as returned by DateTime::UtcNow().
        /// A time in the past expires immediately.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// A wait is already pending, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, bool>
        void BeginWait( const DateTime& dueTime, Handler&& handler )
        {
            BeginWaitUntil( dueTime.ToFileTime( ), std::forward<Handler>( handler ) );
        }

        /// <summary>
        /// Creates an awaitable that completes when a delay has elapsed.
        /// </summary>
        /// <param name="delay">
        /// The delay from the moment the awaitable is awaited. Must not be negative.
        /// </param>
        /// <returns>
        /// An awaitable that yields true when the timer expired and false when the wait
        /// was cancelled.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The delay is negative.
        /// </exception>
        [[nodiscard]] Internal::TimerAwaiter WaitAsync( const TimeSpan& delay )
        {
            return Internal::TimerAwaiter( *this, Internal::RelativeDueTime( delay ) );
        }

        /// <summary>
        /// Creates an awaitable that completes at a point in time.
        /// </summary>
        /// <param name="dueTime">
        /// The time at which the timer expires, in UTC as returned by DateTime::UtcNow().
        /// </param>
        /// <returns>
        /// An awaitable that yields true when the timer expired and false when the wait
        /// was cancelled.
        /// </returns>
        [[nodiscard]] Internal::TimerAwaiter WaitAsync( const DateTime& dueTime )
        {
            return Internal::TimerAwaiter( *this, dueTime.ToFileTime( ) );
        }
    };

    /// <summary>
    /// Waits asynchronously for a waitable kernel object to become signaled.
    /// </summary>
    /// <remarks>
    /// HandleWaiter accepts every handle that WaitForSingleObject accepts: events,
    /// semaphores, waitable timers, processes, threads, jobs, change notifications,
    /// console input and memory resource notifications, and, in a dedicated mode,
    /// mutexes. The classes in HCCSync.h can be passed directly.
    /// <para>
    /// The wait is performed by the system thread pool, which posts the outcome to the
    /// context. Handlers and resumed coroutines run on the context's worker threads. A
    /// satisfied wait has the same side effects as WaitForSingleObject: an auto-reset
    /// event is reset and a semaphore count is decremented.
    /// </para>
    /// <para>
    /// Mutexes are different, because a mutex is owned by the thread that acquired it and
    /// only that thread can release it. Construct the waiter from a Mutex, or pass
    /// WaitableKind::Mutex with a raw handle. The waiter then uses a thread of its own,
    /// which acquires the mutex and releases it again at once. WaitResult::Signaled
    /// therefore means that the mutex was free at that moment, not that the caller owns
    /// it, and WaitResult::Abandoned means that its previous owner exited without
    /// releasing it. Use a semaphore or an event when a resource must be held across
    /// threads.
    /// </para>
    /// <para>
    /// Never wait on a mutex handle with WaitableKind::Regular. The system thread pool
    /// would be left owning the mutex, and Windows raises an exception in the pool when
    /// such a mutex is abandoned.
    /// </para>
    /// <para>
    /// A HandleWaiter supports one pending wait at a time. The handle is borrowed and
    /// must remain open while a wait is pending. The member functions may be called from
    /// any thread.
    /// </para>
    /// <example>
    /// <code language="cpp">
    /// IO::Task&lt;DWORD&gt; WaitForExit(
    ///     IO::Context&amp; context, const Process&amp; process )
    /// {
    ///     IO::HandleWaiter waiter( context, process );
    ///     auto result = co_await waiter.WaitAsync( TimeSpan::FromSeconds( 30 ) );
    ///     co_return result == IO::WaitResult::Signaled
    ///         ? process.ExitCode( ) : STILL_ACTIVE;
    /// }
    /// </code>
    /// </example>
    /// </remarks>
    class HandleWaiter : public ContextObject
    {
        friend class Internal::WaitAwaiter;
        struct MutexWait;
        PTP_WAIT wait_ = nullptr;
        HANDLE handle_;
        Context* owner_ = nullptr;
        // Present only in mutex mode, in which the thread pool wait is not used.
        MutexWait* mutexWait_ = nullptr;
        SlimReaderWriterLock lock_;
        std::atomic<Operation*> pending_{ nullptr };

        static void CALLBACK OnWait( PTP_CALLBACK_INSTANCE instance, PVOID parameter, PTP_WAIT wait, TP_WAIT_RESULT waitResult );
        HCC_EXPORT void Arm( Operation* operation, bool hasTimeout, Int64 timeout );

        template<typename Handler>
        void BeginWaitFor( bool hasTimeout, Int64 timeout, Handler&& handler )
        {
            using OperationType = Internal::HandlerOperation<std::decay_t<Handler>, Internal::WaitResultConverter>;
            auto& context = RequireContext( );
            if ( !context.TryBeginWork( ) )
            {
                throw std::logic_error( "I/O context is not running" );
            }
            OperationType* operation = nullptr;
            try
            {
                operation = context.NewOperation<OperationType>( std::forward<Handler>( handler ) );
                Arm( operation, hasTimeout, timeout );
            }
            catch ( ... )
            {
                if ( operation )
                {
                    context.DeleteOperation( operation );
                }
                context.EndWork( );
                throw;
            }
        }
    protected:
        HCC_EXPORT void CancelPendingOperations( ) noexcept override;
    public:
        /// <summary>
        /// Creates a waiter for a waitable handle.
        /// </summary>
        /// <param name="context">
        /// The context whose worker threads will run the handlers.
        /// </param>
        /// <param name="handle">
        /// A handle with the SYNCHRONIZE access right. It is borrowed, not owned.
        /// </param>
        /// <param name="kind">
        /// WaitableKind::Mutex when the handle is a mutex, which also requires the
        /// MUTEX_MODIFY_STATE access right.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The handle is null or invalid.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The thread pool wait object could not be created.
        /// </exception>
        HCC_EXPORT HandleWaiter( Context& context, HANDLE handle, WaitableKind kind = WaitableKind::Regular );

        /// <summary>
        /// Creates a waiter for a mutex.
        /// </summary>
        /// <param name="context">
        /// The context whose worker threads will run the handlers.
        /// </param>
        /// <param name="mutex">
        /// The mutex to wait for. It must outlive the waiter.
        /// </param>
        /// <remarks>
        /// The waiter starts a thread that acquires and immediately releases the mutex,
        /// see the class remarks.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The object does not hold a handle.
        /// </exception>
        HCC_EXPORT HandleWaiter( Context& context, const Mutex& mutex );

        /// <summary>
        /// Creates a waiter for a synchronization object from HCCSync.h, a Thread or a
        /// Process.
        /// </summary>
        /// <param name="context">
        /// The context whose worker threads will run the handlers.
        /// </param>
        /// <param name="waitableHandle">
        /// The object to wait for, which must not be a mutex. It must outlive pending
        /// waits.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The object does not hold a handle.
        /// </exception>
        HCC_EXPORT HandleWaiter( Context& context, const WaitableHandle& waitableHandle );

        /// <summary>
        /// Cancels a pending wait and releases the wait object.
        /// </summary>
        HCC_EXPORT ~HandleWaiter( ) override;

        /// <summary>
        /// Gets the handle being waited on.
        /// </summary>
        /// <returns>
        /// The borrowed handle.
        /// </returns>
        [[nodiscard]] HANDLE Handle( ) const noexcept
        {
            return handle_;
        }

        /// <summary>
        /// Cancels the pending wait, if any.
        /// </summary>
        /// <returns>
        /// True when a wait was cancelled; false when no wait was pending or it had
        /// already been satisfied.
        /// </returns>
        /// <remarks>
        /// A cancelled wait completes on a worker thread with WaitResult::Cancelled.
        /// </remarks>
        HCC_EXPORT bool Cancel( ) noexcept;

        /// <summary>
        /// Waits until the object is signaled and then calls a handler.
        /// </summary>
        /// <typeparam name="Handler">A callable taking a WaitResult.</typeparam>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// A wait is already pending, or the context is not running.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, WaitResult>
        void BeginWait( Handler&& handler )
        {
            BeginWaitFor( false, 0, std::forward<Handler>( handler ) );
        }

        /// <summary>
        /// Waits until the object is signaled or a timeout elapses, and then calls a
        /// handler.
        /// </summary>
        /// <typeparam name="Handler">A callable taking a WaitResult.</typeparam>
        /// <param name="timeout">
        /// The maximum time to wait. Must not be negative.
        /// </param>
        /// <param name="handler">
        /// Called once on a worker thread.
        /// </param>
        /// <exception cref="std::logic_error">
        /// A wait is already pending, or the context is not running.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// The timeout is negative.
        /// </exception>
        template<typename Handler>
            requires std::invocable<std::decay_t<Handler>&, WaitResult>
        void BeginWait( const TimeSpan& timeout, Handler&& handler )
        {
            BeginWaitFor( true, Internal::RelativeDueTime( timeout ), std::forward<Handler>( handler ) );
        }

        /// <summary>
        /// Creates an awaitable that completes when the object is signaled.
        /// </summary>
        /// <returns>
        /// An awaitable that yields a WaitResult.
        /// </returns>
        [[nodiscard]] Internal::WaitAwaiter WaitAsync( )
        {
            return Internal::WaitAwaiter( *this, false, 0 );
        }

        /// <summary>
        /// Creates an awaitable that completes when the object is signaled or a timeout
        /// elapses.
        /// </summary>
        /// <param name="timeout">
        /// The maximum time to wait. Must not be negative.
        /// </param>
        /// <returns>
        /// An awaitable that yields a WaitResult.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The timeout is negative.
        /// </exception>
        [[nodiscard]] Internal::WaitAwaiter WaitAsync( const TimeSpan& timeout )
        {
            return Internal::WaitAwaiter( *this, true, Internal::RelativeDueTime( timeout ) );
        }
    };

    namespace Internal
    {
        inline bool TimerAwaiter::await_suspend( std::coroutine_handle<> continuation )
        {
            continuation_ = continuation;
            auto* context = timer_.GetContext( );
            if ( !context || !context->TryBeginWork( ) )
            {
                errorCode_ = ERROR_OPERATION_ABORTED;
                return false;
            }
            try
            {
                // The timer may expire, and this awaiter be destroyed, before Arm returns.
                timer_.Arm( this, dueTime_ );
            }
            catch ( ... )
            {
                context->EndWork( );
                throw;
            }
            return true;
        }

        inline bool WaitAwaiter::await_suspend( std::coroutine_handle<> continuation )
        {
            continuation_ = continuation;
            auto* context = waiter_.GetContext( );
            if ( !context || !context->TryBeginWork( ) )
            {
                errorCode_ = ERROR_OPERATION_ABORTED;
                return false;
            }
            try
            {
                // The wait may be satisfied, and this awaiter destroyed, before Arm returns.
                waiter_.Arm( this, hasTimeout_, timeout_ );
            }
            catch ( ... )
            {
                context->EndWork( );
                throw;
            }
            return true;
        }
    }

    /// <summary>
    /// Runs functions one at a time, in the order they were posted, on the worker threads
    /// of an IO::Context.
    /// </summary>
    /// <remarks>
    /// A Strand gives handlers that share state mutual exclusion without a lock: no two
    /// functions posted to the same strand run concurrently, although consecutive
    /// functions may run on different worker threads. Strand is a cheap, copyable handle;
    /// copies refer to the same strand.
    /// <para>
    /// A coroutine that awaits Schedule continues on the strand, but only until its next
    /// suspension. After awaiting an I/O operation it resumes on an arbitrary worker
    /// thread and must await Schedule again to return to the strand.
    /// </para>
    /// <para>
    /// Functions still queued when the context stops are destroyed without being called.
    /// The context must outlive every strand created from it.
    /// </para>
    /// </remarks>
    class Strand
    {
        struct Node
        {
            Node* next_ = nullptr;
            void ( *run_ )( Node* node, Context& context, bool invoke ) = nullptr;
        };

        template<typename Function>
        struct FunctionNode : Node
        {
            Function function_;

            template<typename F>
            explicit FunctionNode( F&& function )
                : function_( std::forward<F>( function ) )
            {
                run_ = &Run;
            }

            static void Run( Node* node, Context& context, bool invoke )
            {
                auto* self = static_cast<FunctionNode*>( node );
                Function function = Internal::TakeAndRelease( context, self, self->function_ );
                if ( invoke )
                {
                    function( );
                }
            }
        };

        struct State
        {
            Context& context_;
            CriticalSection criticalSection_;
            Node* head_ = nullptr;
            Node* tail_ = nullptr;
            bool running_ = false;

            explicit State( Context& context )
                : context_( context )
            {
            }
            HCC_EXPORT ~State( );
        };

        std::shared_ptr<State> state_;

        HCC_EXPORT void Enqueue( Node* node ) const;
        HCC_EXPORT static void Run( const std::shared_ptr<State>& state );
    public:
        /// <summary>
        /// Creates a strand that runs its functions on the specified context.
        /// </summary>
        /// <param name="context">
        /// The context that provides the worker threads.
        /// </param>
        explicit Strand( Context& context )
            : state_( std::make_shared<State>( context ) )
        {
        }

        /// <summary>
        /// Gets the context this strand runs on.
        /// </summary>
        /// <returns>
        /// The context passed to the constructor.
        /// </returns>
        [[nodiscard]] Context& GetContext( ) const noexcept
        {
            return state_->context_;
        }

        /// <summary>
        /// Indicates whether the calling thread is currently running a function of this
        /// strand.
        /// </summary>
        /// <returns>
        /// True when called from inside a function that this strand is running.
        /// </returns>
        [[nodiscard]] HCC_EXPORT bool RunningInThisThread( ) const noexcept;

        /// <summary>
        /// Queues a function to run on the strand.
        /// </summary>
        /// <typeparam name="Function">A callable taking no arguments.</typeparam>
        /// <param name="function">
        /// The function to run. It is decay-copied.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The context is not running.
        /// </exception>
        template<typename Function>
            requires std::invocable<std::decay_t<Function>&>
        void Post( Function&& function ) const
        {
            Enqueue( state_->context_.NewOperation<FunctionNode<std::decay_t<Function>>>( std::forward<Function>( function ) ) );
        }

        /// <summary>
        /// Runs a function immediately when already on the strand, and otherwise queues
        /// it like Post.
        /// </summary>
        /// <typeparam name="Function">A callable taking no arguments.</typeparam>
        /// <param name="function">
        /// The function to run.
        /// </param>
        /// <exception cref="std::logic_error">
        /// The function had to be queued and the context is not running.
        /// </exception>
        template<typename Function>
            requires std::invocable<std::decay_t<Function>&>
        void Dispatch( Function&& function ) const
        {
            if ( RunningInThisThread( ) )
            {
                std::decay_t<Function> callable( std::forward<Function>( function ) );
                callable( );
            }
            else
            {
                Post( std::forward<Function>( function ) );
            }
        }

        /// <summary>
        /// The awaiter returned by Schedule. It posts the awaiting coroutine to the
        /// strand.
        /// </summary>
        struct ScheduleAwaiter
        {
            const Strand& strand_;

            constexpr bool await_ready( ) const noexcept
            {
                return false;
            }
            void await_suspend( std::coroutine_handle<> continuation ) const
            {
                strand_.Post( [ continuation ]( )
                {
                    continuation.resume( );
                } );
            }
            constexpr void await_resume( ) const noexcept
            {
            }
        };

        /// <summary>
        /// Creates an awaitable that continues the awaiting coroutine on this strand.
        /// </summary>
        /// <returns>
        /// An awaitable. The co_await expression throws std::logic_error when the context
        /// is not running.
        /// </returns>
        [[nodiscard]] ScheduleAwaiter Schedule( ) const noexcept
        {
            return ScheduleAwaiter{ *this };
        }
    };

    

    enum class FileRequestType
    {
        Unknown,
        Read,
        Write,
        ReadScatter,
        WriteGather
    };


    class FileRequest : public IO::Request
    {
    public:
        using Base = IO::Request;
    private:
        template<typename> friend class FileHandler;
        FileRequestType type_;
        DWORD completionError_ = ERROR_SUCCESS;
    protected:
        FileRequest( HANDLE handle, FileRequestType type )
            : Base( handle ), type_( type )
        {
        }

        constexpr FileRequest( HANDLE handle, HANDLE manualResetEvent, bool ownsEvent, FileRequestType type ) noexcept
            : Base( handle, manualResetEvent, ownsEvent ), type_( type )
        {
        }
    public:
        constexpr FileRequestType Type( ) const noexcept
        {
            return type_;
        }
        /// <summary>
        /// Returns the Win32 status delivered to the file completion callback.
        /// </summary>
        /// <returns>
        /// ERROR_SUCCESS on success; otherwise the operation's Win32 error code.
        /// </returns>
        constexpr DWORD CompletionError( ) const noexcept
        {
            return completionError_;
        }
    };



    
    class ReadFileRequest : public FileRequest
    {
    public:
        using Base = FileRequest;
        static constexpr FileRequestType RequestType = FileRequestType::Read;
    private:
        Byte* buffer_;
        UInt32 numberOfBytesToRead_;
    public:
        ReadFileRequest( HANDLE handle, Byte* buffer, UInt32 numberOfBytesToRead )
            : Base( handle, RequestType ), buffer_( buffer ), numberOfBytesToRead_( numberOfBytesToRead )
        { }

        constexpr ReadFileRequest( HANDLE handle, HANDLE manualResetEvent, bool ownsEvent, Byte* buffer, UInt32 numberOfBytesToRead ) noexcept
            : Base( handle, manualResetEvent, ownsEvent, RequestType ), buffer_( buffer ), numberOfBytesToRead_( numberOfBytesToRead )
        { }

        ReadFileRequest( const FileStream& fileStream, Byte* buffer, UInt32 numberOfBytesToRead )
            : Base( fileStream.Handle( ), RequestType ), buffer_( buffer ), numberOfBytesToRead_( numberOfBytesToRead )
        { }

        constexpr ReadFileRequest( const FileStream& fileStream, HANDLE manualResetEvent, bool ownsEvent, Byte* buffer, UInt32 numberOfBytesToRead ) noexcept
            : Base( fileStream.Handle( ), manualResetEvent, ownsEvent, RequestType ), buffer_( buffer ), numberOfBytesToRead_( numberOfBytesToRead )
        { }

        constexpr Byte* Buffer( ) const noexcept
        {
            return buffer_;
        }
        constexpr UInt32 NumberOfBytesToRead( ) const noexcept
        {
            return numberOfBytesToRead_;
        }

    };

    class WriteFileRequest : public FileRequest
    {
    public:
        using Base = FileRequest;
        static constexpr FileRequestType RequestType = FileRequestType::Write;
    private:
        Byte* buffer_;
        UInt32 numberOfBytesToWrite_;
    public:
        WriteFileRequest( HANDLE handle, Byte* buffer, UInt32 numberOfBytesToWrite )
            : Base( handle, RequestType ), buffer_( buffer ), numberOfBytesToWrite_( numberOfBytesToWrite )
        { }

        constexpr WriteFileRequest( HANDLE handle, HANDLE manualResetEvent, bool ownsEvent, Byte* buffer, UInt32 numberOfBytesToWrite ) noexcept
            : Base( handle, manualResetEvent, ownsEvent, RequestType ), buffer_( buffer ), numberOfBytesToWrite_( numberOfBytesToWrite )
        { }

        WriteFileRequest( const FileStream& fileStream, Byte* buffer, UInt32 numberOfBytesToWrite )
            : Base( fileStream.Handle( ), RequestType ), buffer_( buffer ), numberOfBytesToWrite_( numberOfBytesToWrite )
        { }

        constexpr WriteFileRequest( const FileStream& fileStream, HANDLE manualResetEvent, bool ownsEvent, Byte* buffer, UInt32 numberOfBytesToWrite ) noexcept
            : Base( fileStream.Handle( ), manualResetEvent, ownsEvent, RequestType ), buffer_( buffer ), numberOfBytesToWrite_( numberOfBytesToWrite )
        { }

        constexpr Byte* Buffer( ) const noexcept
        {
            return buffer_;
        }
        constexpr UInt32 NumberOfBytesToWrite( ) const noexcept
        {
            return numberOfBytesToWrite_;
        }

    };

    template<typename DerivedT>
    class FileHandler : public ContextHandler
    {
    public:
        using Base = ContextHandler;
        using DerivedType = DerivedT;
    private:
        FileStream& fileStream_;
    public:
        FileHandler( std::shared_ptr<IO::Context>& context, FileStream& fileStream )
            : Base( context ), fileStream_( fileStream )
        { 
            context->Bind( fileStream.Handle(), this );
        }
    public:
        constexpr const FileStream& Stream( ) const noexcept
        {
            return fileStream_;
        }

        bool BeginAsyncRead( ReadFileRequest* request )
        {
            BindRequestToContext( request );
            auto handle = request->Handle( );
            if ( handle != fileStream_.Handle( ) )
            {
                throw std::invalid_argument( "Request handle does not belong to this file handler" );
            }
            request->completionError_ = ERROR_SUCCESS;
            auto rc = ReadFile( handle, request->Buffer( ), request->NumberOfBytesToRead( ), nullptr, request );
            if ( !rc )
            {
                auto errorCode = GetLastError( );
                if ( errorCode != ERROR_IO_PENDING )
                {
                    ThrowOSError( errorCode );
                }
            }
            return false;
        }

        bool BeginAsyncWrite( WriteFileRequest* request )
        {
            BindRequestToContext( request );
            auto handle = request->Handle( );
            if ( handle != fileStream_.Handle( ) )
            {
                throw std::invalid_argument( "Request handle does not belong to this file handler" );
            }
            request->completionError_ = ERROR_SUCCESS;
            auto rc = WriteFile( handle, request->Buffer( ), request->NumberOfBytesToWrite( ), nullptr, request );
            if ( !rc )
            {
                auto errorCode = GetLastError( );
                if ( errorCode != ERROR_IO_PENDING )
                {
                    ThrowOSError( errorCode );
                }
            }
            return false;
        }

        virtual bool Process( Message& message ) override
        {
            bool result = false;
            auto request = static_cast<FileRequest*>( message.Request( ) );
            if ( !request )
            {
                return false;
            }
            request->completionError_ = message.ErrorCode( );
            FileRequestType requestType = request->Type( );
            DerivedType& self = static_cast<DerivedType&>( *this );
            switch ( requestType )
            {
                case FileRequestType::Read:
                {
                    result = self.HandleReadCompleted( static_cast<ReadFileRequest*>( request ) );
                }
                break;
                case FileRequestType::Write:
                {
                    result = self.HandleWriteCompleted( static_cast<WriteFileRequest*>( request ) );
                }
                break;
            }
            return result;
        }
    protected:
        constexpr bool HandleReadCompleted( ReadFileRequest* request ) noexcept
        {
            return false;
        }

        constexpr bool HandleWriteCompleted( WriteFileRequest* request ) noexcept
        {
            return false;
        }
    };


    class FileDispatcher : public FileHandler<FileDispatcher>
    {
        template<typename DerivedT>
        friend class FileHandler;
    public:
        using Base = FileHandler<FileDispatcher>;
        ::Harlinn::Common::Core::Signal<void( const FileDispatcher& dispatcher, ReadFileRequest* request )> OnReadCompleted;
        ::Harlinn::Common::Core::Signal<void( const FileDispatcher& dispatcher, WriteFileRequest* request )> OnWriteCompleted;

        FileDispatcher( std::shared_ptr<IO::Context>& context, FileStream& fileStream )
            : Base( context, fileStream )
        {
        }

    private:
        bool HandleReadCompleted( ReadFileRequest* request )
        {
            OnReadCompleted( *this, request );
            return true;
        }

        bool HandleWriteCompleted( WriteFileRequest* request )
        {
            OnWriteCompleted( *this, request );
            return true;
        }

    };
}

#endif
