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
#include <HCCIOContext.h>

namespace Harlinn::Common::Core::IO
{
    namespace
    {
        thread_local Context* workerContext = nullptr;
        thread_local Context* stoppingContext = nullptr;

        void ReportShutdownException( const std::exception_ptr& error )
        {
            try
            {
                std::rethrow_exception( error );
            }
            catch ( const Core::Exception& exception )
            {
                ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
            catch ( const std::exception& exception )
            {
                ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
            catch ( ... )
            {
                ReportUnknownException( CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
        }
    }

    Context::~Context( )
    {
        if ( workerContext == this || stoppingContext == this )
        {
            std::terminate( );
        }
        try
        {
            Stop( );
        }
        catch ( const Core::Exception& exception )
        {
            ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
        catch ( const std::exception& exception )
        {
            ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
        catch ( ... )
        {
            ReportUnknownException( CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
        {
            // Objects that outlive the context must not reach for it afterwards.
            std::lock_guard guard( criticalSection_ );
            for ( auto* object = objects_; object; )
            {
                auto* next = object->next_;
                object->previous_ = nullptr;
                object->next_ = nullptr;
                object->context_.store( nullptr, std::memory_order_release );
                object = next;
            }
            objects_ = nullptr;
        }
        for ( auto& pool : operationPools_ )
        {
            while ( auto* entry = InterlockedPopEntrySList( &pool ) )
            {
                _aligned_free( entry );
            }
        }
    }

    bool Context::IsWorkerThread( ) const noexcept
    {
        return workerContext == this;
    }

    bool Context::Associate( HANDLE handle, bool skipCompletionPortOnSuccess )
    {
        Bind( handle, reinterpret_cast<void*>( OperationId ) );
        if ( !skipCompletionPortOnSuccess )
        {
            return false;
        }
        // Optional: when the mode cannot be set, completions simply keep arriving through the port.
        return SetFileCompletionNotificationModes( handle, FILE_SKIP_COMPLETION_PORT_ON_SUCCESS | FILE_SKIP_SET_EVENT_ON_HANDLE ) != FALSE;
    }

    void Context::CompleteOperation( Operation* operation, DWORD errorCode, DWORD numberOfBytesTransferred )
    {
        struct WorkGuard
        {
            Context& context_;
            ~WorkGuard( )
            {
                context_.EndWork( );
            }
        } guard{ *this };
        try
        {
            operation->completionFunction_( operation, *this, errorCode, numberOfBytesTransferred );
        }
        HCC_CATCH_ALL_AND_REPORT_EXCEPTION
    }

    void Context::PostCompletion( Operation* operation, DWORD errorCode, DWORD numberOfBytesTransferred ) noexcept
    {
        operation->posted_ = true;
        operation->postedErrorCode_ = errorCode;
        try
        {
            Base::Post( numberOfBytesTransferred, reinterpret_cast<void*>( OperationId ), operation );
        }
        catch ( ... )
        {
            // The port did not accept the packet. Losing the completion would leave the
            // operation outstanding forever, so deliver it here instead.
            try
            {
                CompleteOperation( operation, errorCode, numberOfBytesTransferred );
            }
            catch ( ... )
            {
            }
        }
    }

    void Context::CancelAttachedObjects( ) noexcept
    {
        std::lock_guard guard( criticalSection_ );
        auto version = objectsVersion_;
        for ( auto* object = objects_; object; )
        {
            object->CancelPendingOperations( );
            if ( objectsVersion_ != version )
            {
                // A completion was delivered on this thread and changed the registry.
                // Cancellation is idempotent, so start over rather than follow a stale link.
                version = objectsVersion_;
                object = objects_;
                continue;
            }
            object = object->next_;
        }
    }

    void ContextObject::Attach( Context& context )
    {
        std::lock_guard guard( context.criticalSection_ );
        if ( context_.load( std::memory_order_acquire ) )
        {
            throw std::logic_error( "The object is already attached to an I/O context" );
        }
        previous_ = nullptr;
        next_ = context.objects_;
        if ( next_ )
        {
            next_->previous_ = this;
        }
        context.objects_ = this;
        ++context.objectsVersion_;
        context_.store( &context, std::memory_order_release );
    }

    void ContextObject::Detach( ) noexcept
    {
        auto* context = context_.load( std::memory_order_acquire );
        if ( !context )
        {
            return;
        }
        std::lock_guard guard( context->criticalSection_ );
        if ( !context_.load( std::memory_order_acquire ) )
        {
            return;
        }
        if ( previous_ )
        {
            previous_->next_ = next_;
        }
        else
        {
            context->objects_ = next_;
        }
        if ( next_ )
        {
            next_->previous_ = previous_;
        }
        previous_ = nullptr;
        next_ = nullptr;
        ++context->objectsVersion_;
        context_.store( nullptr, std::memory_order_release );
    }

    void Context::Start( )
    {
        std::vector<std::shared_ptr<ContextHandler>> handlers;
        {
            std::lock_guard guard( criticalSection_ );
            if ( state_ != State::Created )
            {
                throw std::logic_error( "I/O context can only be started once" );
            }
            handlers.assign( handlers_.begin( ), handlers_.end( ) );
            state_ = State::Starting;
        }
        try
        {
            for ( DWORD i = 0; i < numberOfThreads_; i++ )
            {
                threads_.Add( []( Context* context )
                {
                    workerContext = context;
                    try
                    {
                        CurrentThread::SetDescription( L"IO::Context worker thread" );
                    }
                    HCC_CATCH_ALL_AND_REPORT_EXCEPTION
                    context->ProcessRequests( );
                    workerContext = nullptr;
                }, this );
                ++startedThreads_;
            }
            for ( const auto& handler : handlers )
            {
                handler->Start( );
            }
            std::lock_guard guard( criticalSection_ );
            state_ = State::Running;
        }
        catch ( ... )
        {
            {
                std::lock_guard guard( criticalSection_ );
                state_ = State::Running;
            }
            try
            {
                Stop( );
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
            throw;
        }
    }

    void Context::Stop( )
    {
        if ( workerContext == this || stoppingContext == this )
        {
            throw std::logic_error( "I/O context cannot be stopped from its worker or stop callback" );
        }
        std::vector<std::shared_ptr<ContextHandler>> handlers;
        bool waitForStop = false;
        {
            std::lock_guard guard( criticalSection_ );
            if ( state_ == State::Stopped )
            {
                return;
            }
            if ( state_ == State::Starting )
            {
                throw std::logic_error( "I/O context is starting" );
            }
            if ( state_ == State::Stopping )
            {
                waitForStop = true;
            }
            else if ( state_ == State::Created )
            {
                // Never started: there are no workers, and no work can have been accepted.
                state_ = State::Stopped;
                event_.Signal( );
                return;
            }
            else
            {
                handlers.assign( handlers_.begin( ), handlers_.end( ) );
                state_ = State::Stopping;
            }
        }
        if ( waitForStop )
        {
            event_.Wait( );
            return;
        }
        stoppingContext = this;
        std::exception_ptr handlerError;
        for ( const auto& handler : handlers )
        {
            try
            {
                handler->Stop( );
            }
            catch ( ... )
            {
                if ( !handlerError )
                {
                    handlerError = std::current_exception( );
                }
                else
                {
                    ReportShutdownException( std::current_exception( ) );
                }
            }
        }
        stoppingContext = nullptr;

        // Release the reference held on behalf of the running state. The count now reaches
        // zero as soon as every operation that was started has been delivered by a worker.
        EndWork( );
        if ( startedThreads_ )
        {
            for ( ;; )
            {
                // Cancel repeatedly: an operation that passed the running check just
                // before the state changed may reach the kernel after an earlier sweep.
                CancelAttachedObjects( );
                if ( drained_.Wait( static_cast<UInt32>( 50 ) ) )
                {
                    break;
                }
            }
        }

        std::exception_ptr postError;
        try
        {
            for ( DWORD i = 0; i < startedThreads_; i++ )
            {
                Post( 0, reinterpret_cast<void*>( StopId ), nullptr );
            }
        }
        catch ( ... )
        {
            postError = std::current_exception( );
            Close( );
        }
        threads_.join( );
        {
            std::lock_guard guard( criticalSection_ );
            event_.Signal( );
            state_ = State::Stopped;
        }
        if ( postError )
        {
            if ( handlerError ) ReportShutdownException( handlerError );
            std::rethrow_exception( postError );
        }
        if ( handlerError ) std::rethrow_exception( handlerError );
    }

    void Context::HandleUnprocessedMessage( Message& message )
    {
        
    }

    void Context::ProcessRequests( )
    {
        while ( true )
        {
            Message message{};
            bool dequeued = false;
            try
            {
                dequeued = Dequeue( message, INFINITE );
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
            if ( !dequeued )
            {
                // The port was closed or failed. Retrying would spin, so the worker exits.
                break;
            }
            try
            {
                if ( message.Id( ) == OperationId )
                {
                    if ( auto* overlapped = message.Overlapped( ) )
                    {
                        auto* operation = static_cast<Operation*>( overlapped );
                        // A packet posted by PostCompletion carries its result in the operation.
                        const DWORD errorCode = operation->posted_ ? operation->postedErrorCode_ : message.ErrorCode( );
                        CompleteOperation( operation, errorCode, message.NumberOfBytesTransferred( ) );
                    }
                }
                else if ( message.Id( ) == StopId )
                {
                    break;
                }
                else
                {
                    ContextHandler* contextHandlerPtr = (ContextHandler*)message.Data( );
                    if ( message.Id( ) >= 0x10000 )
                    {
                        auto contextHandler = contextHandlerPtr->shared_from_this( );
                        try
                        {
                            auto rc = contextHandler->Process( message );
                            if ( !rc )
                            {
                                this->HandleUnprocessedMessage( message );
                            }
                        }
                        HCC_CATCH_ALL_AND_REPORT_EXCEPTION
                        contextHandler->ProcessDone( message );
                    }
                    else
                    {
                        this->HandleUnprocessedMessage( message );
                    }
                }
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
        }
    }

    // -----------------------------------------------------------------
    // Timer
    // -----------------------------------------------------------------
    namespace
    {
        FILETIME ToFileTime( Int64 value ) noexcept
        {
            FILETIME result;
            result.dwLowDateTime = static_cast<DWORD>( static_cast<UInt64>( value ) & 0xFFFFFFFFULL );
            result.dwHighDateTime = static_cast<DWORD>( static_cast<UInt64>( value ) >> 32 );
            return result;
        }
    }

    Timer::Timer( Context& context )
        : owner_( &context )
    {
        timer_ = CreateThreadpoolTimer( &Timer::OnTimer, this, nullptr );
        if ( !timer_ )
        {
            ThrowLastOSError( );
        }
        try
        {
            Attach( context );
        }
        catch ( ... )
        {
            CloseThreadpoolTimer( timer_ );
            timer_ = nullptr;
            throw;
        }
    }

    Timer::~Timer( )
    {
        Cancel( );
        Detach( );
        if ( timer_ )
        {
            WaitForThreadpoolTimerCallbacks( timer_, TRUE );
            CloseThreadpoolTimer( timer_ );
        }
    }

    void CALLBACK Timer::OnTimer( PTP_CALLBACK_INSTANCE instance, PVOID parameter, PTP_TIMER )
    {
        auto* self = static_cast<Timer*>( parameter );
        auto* context = self->owner_;
        auto* operation = self->pending_.exchange( nullptr, std::memory_order_acq_rel );
        if ( !operation )
        {
            return;
        }
        // The timer object is not touched again, so Cancel and the destructor need not
        // wait for this callback, and a handler may destroy the timer.
        DisassociateCurrentThreadFromCallback( instance );
        context->PostCompletion( operation, ERROR_SUCCESS, 0 );
    }

    void Timer::Arm( Operation* operation, Int64 dueTime )
    {
        std::lock_guard guard( lock_ );
        Operation* expected = nullptr;
        if ( !pending_.compare_exchange_strong( expected, operation, std::memory_order_acq_rel ) )
        {
            throw std::logic_error( "A wait is already pending on this timer" );
        }
        auto fileTime = ToFileTime( dueTime );
        SetThreadpoolTimer( timer_, &fileTime, 0, 0 );
    }

    bool Timer::Cancel( ) noexcept
    {
        Operation* operation = nullptr;
        {
            std::lock_guard guard( lock_ );
            if ( !pending_.load( std::memory_order_acquire ) )
            {
                return false;
            }
            // Stop the timer, then let a callback that was already queued finish. After
            // that no callback can exist, so whatever is still pending was not delivered.
            SetThreadpoolTimer( timer_, nullptr, 0, 0 );
            WaitForThreadpoolTimerCallbacks( timer_, FALSE );
            operation = pending_.exchange( nullptr, std::memory_order_acq_rel );
        }
        if ( !operation )
        {
            return false;
        }
        owner_->PostCompletion( operation, ERROR_OPERATION_ABORTED, 0 );
        return true;
    }

    void Timer::CancelPendingOperations( ) noexcept
    {
        Cancel( );
    }

    // -----------------------------------------------------------------
    // HandleWaiter
    // -----------------------------------------------------------------
    // A mutex is owned by the thread that acquires it. This thread acquires the mutex
    // on behalf of a pending wait and releases it at once, so that the wait reports
    // availability without leaving the mutex held by a thread that nobody controls.
    struct HandleWaiter::MutexWait
    {
        HandleWaiter& waiter_;
        // Auto-reset: a wait was armed, a wait was cancelled, or the thread must exit.
        EventWaitHandle wake_{ false };
        std::atomic<bool> stop_{ false };
        // Identifies the armed wait, so that the result of an earlier wait is never
        // delivered to a later one. Guarded by waiter_.lock_, as is timeout_.
        UInt64 generation_ = 0;
        DWORD timeout_ = INFINITE;
        // Declared last: the thread uses the members above.
        Thread thread_;

        explicit MutexWait( HandleWaiter& waiter )
            : waiter_( waiter ), thread_( [ this ] { Run( ); } )
        {
        }

        void Run( ) noexcept
        {
            try
            {
                CurrentThread::SetDescription( L"IO::HandleWaiter mutex wait thread" );
            }
            catch ( ... )
            {
            }
            const HANDLE handles[ 2 ] = { wake_.GetHandle( ), waiter_.handle_ };
            while ( !stop_.load( std::memory_order_acquire ) )
            {
                UInt64 generation = 0;
                DWORD timeout = INFINITE;
                bool armed = false;
                {
                    std::lock_guard guard( waiter_.lock_ );
                    armed = waiter_.pending_.load( std::memory_order_acquire ) != nullptr;
                    generation = generation_;
                    timeout = timeout_;
                }
                if ( !armed )
                {
                    WaitForSingleObject( handles[ 0 ], INFINITE );
                    continue;
                }
                const DWORD result = WaitForMultipleObjects( 2, handles, FALSE, timeout );
                if ( result == WAIT_OBJECT_0 )
                {
                    // Armed again, cancelled or stopping. Look at the state afresh.
                    continue;
                }
                DWORD errorCode = ERROR_SUCCESS;
                DWORD waitResult = WAIT_TIMEOUT;
                if ( result == WAIT_OBJECT_0 + 1 || result == WAIT_ABANDONED_0 + 1 )
                {
                    ReleaseMutex( handles[ 1 ] );
                    waitResult = result == WAIT_OBJECT_0 + 1 ? WAIT_OBJECT_0 : WAIT_ABANDONED_0;
                }
                else if ( result != WAIT_TIMEOUT )
                {
                    errorCode = GetLastError( );
                    if ( errorCode == ERROR_SUCCESS )
                    {
                        errorCode = ERROR_INVALID_HANDLE;
                    }
                }
                Operation* operation = nullptr;
                {
                    std::lock_guard guard( waiter_.lock_ );
                    if ( generation_ == generation )
                    {
                        operation = waiter_.pending_.exchange( nullptr, std::memory_order_acq_rel );
                    }
                }
                if ( operation )
                {
                    waiter_.owner_->PostCompletion( operation, errorCode, waitResult );
                }
            }
        }

        void Stop( ) noexcept
        {
            stop_.store( true, std::memory_order_release );
            ::SetEvent( wake_.GetHandle( ) );
            if ( thread_.GetHandle( ) )
            {
                WaitForSingleObject( thread_.GetHandle( ), INFINITE );
            }
        }
    };

    HandleWaiter::HandleWaiter( Context& context, HANDLE handle, WaitableKind kind )
        : handle_( handle ), owner_( &context )
    {
        if ( !handle || handle == INVALID_HANDLE_VALUE )
        {
            throw std::invalid_argument( "A valid waitable handle is required" );
        }
        if ( kind == WaitableKind::Mutex )
        {
            mutexWait_ = new MutexWait( *this );
        }
        else
        {
            wait_ = CreateThreadpoolWait( &HandleWaiter::OnWait, this, nullptr );
            if ( !wait_ )
            {
                ThrowLastOSError( );
            }
        }
        try
        {
            Attach( context );
        }
        catch ( ... )
        {
            if ( mutexWait_ )
            {
                mutexWait_->Stop( );
                delete mutexWait_;
                mutexWait_ = nullptr;
            }
            if ( wait_ )
            {
                CloseThreadpoolWait( wait_ );
                wait_ = nullptr;
            }
            throw;
        }
    }

    HandleWaiter::HandleWaiter( Context& context, const WaitableHandle& waitableHandle )
        : HandleWaiter( context, waitableHandle.GetHandle( ), WaitableKind::Regular )
    {
    }

    HandleWaiter::HandleWaiter( Context& context, const Mutex& mutex )
        : HandleWaiter( context, mutex.GetHandle( ), WaitableKind::Mutex )
    {
    }

    HandleWaiter::~HandleWaiter( )
    {
        Cancel( );
        Detach( );
        if ( mutexWait_ )
        {
            mutexWait_->Stop( );
            delete mutexWait_;
        }
        if ( wait_ )
        {
            WaitForThreadpoolWaitCallbacks( wait_, TRUE );
            CloseThreadpoolWait( wait_ );
        }
    }

    void CALLBACK HandleWaiter::OnWait( PTP_CALLBACK_INSTANCE instance, PVOID parameter, PTP_WAIT, TP_WAIT_RESULT waitResult )
    {
        auto* self = static_cast<HandleWaiter*>( parameter );
        auto* context = self->owner_;
        auto* operation = self->pending_.exchange( nullptr, std::memory_order_acq_rel );
        if ( !operation )
        {
            return;
        }
        DisassociateCurrentThreadFromCallback( instance );
        context->PostCompletion( operation, ERROR_SUCCESS, static_cast<DWORD>( waitResult ) );
    }

    void HandleWaiter::Arm( Operation* operation, bool hasTimeout, Int64 timeout )
    {
        std::lock_guard guard( lock_ );
        Operation* expected = nullptr;
        if ( !pending_.compare_exchange_strong( expected, operation, std::memory_order_acq_rel ) )
        {
            throw std::logic_error( "A wait is already pending on this handle waiter" );
        }
        if ( mutexWait_ )
        {
            DWORD milliseconds = INFINITE;
            if ( hasTimeout )
            {
                // The timeout arrives as a negative count of 100 nanosecond units. Round up,
                // so that the wait never ends before the requested time has passed.
                const UInt64 ticks = static_cast<UInt64>( -timeout );
                milliseconds = static_cast<DWORD>( ( std::min )( ( ticks + 9999 ) / 10000, static_cast<UInt64>( INFINITE - 1 ) ) );
            }
            ++mutexWait_->generation_;
            mutexWait_->timeout_ = milliseconds;
            ::SetEvent( mutexWait_->wake_.GetHandle( ) );
            return;
        }
        auto fileTime = ToFileTime( timeout );
        SetThreadpoolWait( wait_, handle_, hasTimeout ? &fileTime : nullptr );
    }

    bool HandleWaiter::Cancel( ) noexcept
    {
        Operation* operation = nullptr;
        {
            std::lock_guard guard( lock_ );
            if ( !pending_.load( std::memory_order_acquire ) )
            {
                return false;
            }
            if ( mutexWait_ )
            {
                // The wait thread holds this lock when it delivers a result, so the
                // operation is either taken here or was already delivered there.
                operation = pending_.exchange( nullptr, std::memory_order_acq_rel );
                ::SetEvent( mutexWait_->wake_.GetHandle( ) );
            }
            else
            {
                // A wait that was already satisfied has consumed the signal, for example by
                // resetting an auto-reset event. Let its callback run, so the waiter is told.
                SetThreadpoolWait( wait_, nullptr, nullptr );
                WaitForThreadpoolWaitCallbacks( wait_, FALSE );
                operation = pending_.exchange( nullptr, std::memory_order_acq_rel );
            }
        }
        if ( !operation )
        {
            return false;
        }
        owner_->PostCompletion( operation, ERROR_OPERATION_ABORTED, 0 );
        return true;
    }

    void HandleWaiter::CancelPendingOperations( ) noexcept
    {
        Cancel( );
    }

    // -----------------------------------------------------------------
    // Strand
    // -----------------------------------------------------------------
    namespace
    {
        thread_local const void* currentStrand = nullptr;

        struct StrandScope
        {
            const void* previous_;
            explicit StrandScope( const void* current ) noexcept
                : previous_( currentStrand )
            {
                currentStrand = current;
            }
            ~StrandScope( )
            {
                currentStrand = previous_;
            }
        };
    }

    Strand::State::~State( )
    {
        for ( auto* node = head_; node; )
        {
            auto* next = node->next_;
            node->run_( node, context_, false );
            node = next;
        }
    }

    bool Strand::RunningInThisThread( ) const noexcept
    {
        return currentStrand == state_.get( );
    }

    void Strand::Enqueue( Node* node ) const
    {
        auto& state = *state_;
        bool schedule = false;
        {
            std::lock_guard guard( state.criticalSection_ );
            if ( state.tail_ )
            {
                state.tail_->next_ = node;
            }
            else
            {
                state.head_ = node;
            }
            state.tail_ = node;
            if ( !state.running_ )
            {
                state.running_ = true;
                schedule = true;
            }
        }
        if ( !schedule )
        {
            return;
        }
        try
        {
            state.context_.Post( [ shared = state_ ]( )
            {
                Run( shared );
            } );
        }
        catch ( ... )
        {
            // Nothing will run the queue. Discard it, so that the strand is left idle and consistent.
            Node* pending = nullptr;
            {
                std::lock_guard guard( state.criticalSection_ );
                pending = state.head_;
                state.head_ = nullptr;
                state.tail_ = nullptr;
                state.running_ = false;
            }
            while ( pending )
            {
                auto* next = pending->next_;
                pending->run_( pending, state.context_, false );
                pending = next;
            }
            throw;
        }
    }

    void Strand::Run( const std::shared_ptr<State>& state )
    {
        constexpr size_t maxBatch = 64;
        StrandScope scope( state.get( ) );
        for ( size_t executed = 0; ; )
        {
            Node* node = nullptr;
            {
                std::lock_guard guard( state->criticalSection_ );
                node = state->head_;
                if ( !node )
                {
                    state->running_ = false;
                    return;
                }
                state->head_ = node->next_;
                if ( !state->head_ )
                {
                    state->tail_ = nullptr;
                }
            }
            try
            {
                node->run_( node, state->context_, true );
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
            if ( ++executed == maxBatch )
            {
                executed = 0;
                // Give the worker back, so that a busy strand does not monopolize it.
                try
                {
                    state->context_.Post( [ state ]( )
                    {
                        Run( state );
                    } );
                    return;
                }
                catch ( ... )
                {
                    // The context is stopping. Finish the queue on this worker.
                }
            }
        }
    }

}