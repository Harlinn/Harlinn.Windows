#pragma once
#ifndef __HCCACTIVEOBJECT_H__
#define __HCCACTIVEOBJECT_H__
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


#include <HCCThread.h>
#include <HCCConcurrentQueue.h>
#include <HCCMemory.h>

#include <exception>
#include <stdexcept>

namespace Harlinn::Common::Core::Concurrency
{
    /// <summary>
    /// The default implementation of ActiveObjectBase&lt;MessageT,maxQueueSize&gt;::ProcessMessage(const MessageType& message)
    /// calls each of the callbacks registered with the OnProcessMessage signal. 
    /// </summary>
    /// <typeparam name="MessageT">
    /// The base type of the message type for ActiveObjectBase.
    /// </typeparam>
    template<typename MessageT>
    class ActiveObjectMessageEventArgs
    {
    public:
        using MessageType = MessageT;
    private:
        const MessageType& message_;
    public:
        /// <summary>
        /// constructs a new instance of an ActiveObjectMessageEventArgs object.
        /// </summary>
        /// <param name="message">
        /// The message passed to ActiveObjectBase&lt;MessageT,maxQueueSize&gt;::ProcessMessage(const MessageType& message)
        /// </param>
        ActiveObjectMessageEventArgs( const MessageType& message )
            : message_( message )
        {
        }

        const MessageType& Message( ) const noexcept
        {
            return message_;
        }
    };

    /// <summary>
    /// <para>
    /// When an exception is caught in the message processing loop in
    /// ActiveObjectBase&lt;MessageT,maxQueueSize&gt;::ProcessMessages( ) the function
    /// calls HandleException( const std::exception& error, const WideString& message )
    /// passing information about the exception.
    /// </para>
    /// <para>
    /// The default implementation of HandleException calls each of the callbacks
    /// registered with the OnException signal passing an instance of ActiveObjectExceptionEventArgs
    /// containing the information about the exception. 
    /// </para>
    /// </summary>
    class ActiveObjectExceptionEventArgs
    {
    public:

    private:
        const std::exception& exception_;
        const WideString& message_;
    public:
        /// <summary>
        /// Constructs a new instance of an ActiveObjectExceptionEventArgs object.
        /// </summary>
        /// <param name="exception">A reference to the caught exception.</param>
        /// <param name="message">A reference to the message passed to HandleException.</param>
        ActiveObjectExceptionEventArgs( const std::exception& exception, const WideString& message )
            : exception_( exception ), message_( message )
        {
        }

        /// <summary>
        /// The exception passed to HandleException.
        /// </summary>
        /// <returns>The exception</returns>
        const std::exception& Exception( ) const noexcept
        {
            return exception_;
        }

        /// <summary>
        /// The message passed to HandleException.
        /// </summary>
        /// <returns>
        /// The message.
        /// </returns>
        const WideString& Message( ) const noexcept
        {
            return message_;
        }
    };


    namespace Messages
    {
        /// <summary>
        /// A template that may be used as a base class for message
        /// types that will be posted to the active object.
        /// </summary>
        /// <typeparam name="MessageIdT">
        /// The type used to discriminate between derived message types.
        /// </typeparam>
        template<typename MessageIdT>
        class Message : public std::enable_shared_from_this<Message<MessageIdT>>
        {
        public:
            using MessageIdType = MessageIdT;
        private:
            MessageIdType messageType_;
        protected:
            Message( MessageIdType messageType )
                : messageType_( messageType )
            {
            }
        public:
            virtual ~Message( ) = default;

            constexpr MessageIdType MessageType( ) const noexcept
            {
                return messageType_;
            }
        };

        /// <summary>
        /// A template that may be used to implement 
        /// whose meaning can be fully determined the value
        /// messageId template parameter.
        /// </summary>
        /// <typeparam name="MessageIdT">
        /// The type used to discriminate between derived message types.
        /// </typeparam>
        /// <typeparam name="messageId"></typeparam>
        template<typename MessageIdT, MessageIdT messageId>
        class SimpleMessage : public Message<MessageIdT>
        {
        public:
            using Base = Message<MessageIdT>;
            SimpleMessage( )
                : Base( messageId )
            {
            }
        };


        /// <summary>
        /// A template that may be used to implement messages
        /// that requests a single object from the active object.
        /// </summary>
        template<typename ReplyT, typename MessageIdT, MessageIdT messageId>
        class SimpleRequestMessage : public Message<MessageIdT>
        {
        public:
            using Base = Message<MessageIdT>;
            using reply_type = ReplyT;
            using ReplyType = ReplyT;
        private:
            std::promise<ReplyType> promise_;
        public:
            SimpleRequestMessage( ) 
                : Base( messageId )
            { }
        protected:
            SimpleRequestMessage( MessageIdT msgId )
                : Base( msgId )
            { }
        public:
            std::future<ReplyType> GetFuture( )
            {
                return promise_.get_future( );
            }
            void SetResult( const ReplyType& model )
            {
                promise_.set_value( model );
            }

            void SetException( )
            {
                try
                {
                    promise_.set_exception( std::current_exception( ) );
                }
                catch ( ... )
                {
                }
            }

        };


        /// <summary>
        /// A template that may be used to implement messages
        /// that pass a single value to the active object.
        /// </summary>
        /// <typeparam name="ValueT"></typeparam>
        /// <typeparam name="MessageIdT"></typeparam>
        /// <typeparam name="messageId"></typeparam>
        template<typename ValueT, typename MessageIdT, MessageIdT messageId>
        class SimpleValueMessage : public Message<MessageIdT>
        {
        public:
            using Base = Message<MessageIdT>;
            using value_type = ValueT;
            using ValueType = ValueT;
        private:
            ValueType value_;
        public:
            SimpleValueMessage( ValueType value )
                : Base( messageId ), value_( value )
            {
            }

            ValueType Value( ) const
            {
                return value_;
            }
        };

        /// <summary>
        /// A template that may be used to implement messages
        /// that pass a single value to the active object, and 
        /// requests a reply in the form of a single object 
        /// from the active object.
        /// </summary>
        template<typename ValueT, typename ReplyT, typename MessageIdT, MessageIdT messageId>
        class SimpleValueRequestMessage : public SimpleRequestMessage<ReplyT, MessageIdT, messageId>
        {
        public:
            using Base = SimpleRequestMessage<ReplyT, MessageIdT, messageId>;
            using value_type = ValueT;
            using ValueType = ValueT;
        private:
            ValueType value_;
        public:
            SimpleValueRequestMessage( const ValueType& value )
                : Base( messageId ), value_( value )
            { }
            SimpleValueRequestMessage( ValueType&& value )
                : Base( messageId ), value_( std::move( value ) )
            { }

            ValueType Value( ) const
            {
                return value_;
            }
        };

    }

    



    template<typename MessageT, size_t maxQueueSize = 10 * 1024>
    class ActiveObject;


#define USES_SIMPLECONCURRENTQUEUE 1
    /// <summary>
    /// The base template class for the active object type.
    /// </summary>
    /// <typeparam name="MessageT">
    /// The message type for the active object.
    /// </typeparam>
    /// <typeparam name="maxQueueSize">
    /// The maximum queue size for the active object.
    /// </typeparam>
    template<typename MessageT, size_t maxQueueSize = 10 * 1024>
    class ActiveObjectBase
    {
        template<typename MessageT, size_t maxQueueSize>
        friend class ActiveObject;
    public:
        using MessageType = MessageT;
#ifdef USES_SIMPLECONCURRENTQUEUE
        using ConcurrentQueue = SimpleConcurrentQueue<MessageT, maxQueueSize>;
#else
        using ConcurrentQueue = BlockingConcurrentQueue<MessageT>;
#endif
        template<typename CallbackT>
        using Event = ::Harlinn::Common::Core::Signal<CallbackT>;
    private:
        ConcurrentQueue messages_;

        WideString threadName_;
        std::atomic<bool> started_{ false };
        std::atomic<bool> stopped_{ false };
        std::atomic<size_t> messagesPosted_{ 0 };
        std::atomic<size_t> messagesProcessed_{ 0 };
    public:
        /// <summary>
        /// Register callbacks with this signal to process messages passed to the
        /// active object.
        /// </summary>
        Event<void( ActiveObjectBase*, const ActiveObjectMessageEventArgs<MessageType>& )> OnProcessMessage;
        /// <summary>
        /// Register callbacks with this signal to process exceptions caught in the message event loop
        /// of the active object. If no callback is registered, the worker terminates and the
        /// exception is reported through Failure and Stop.
        /// </summary>
        Event<void( ActiveObjectBase*, const ActiveObjectExceptionEventArgs& )> OnException;

        /// <summary>
        /// Constructs a new active object
        /// </summary>
        /// <param name="threadName">
        /// This is the thread name for the message processing thread
        /// created by the active object. 
        /// </param>
        ActiveObjectBase( const WideString& threadName )
            : threadName_( threadName )
        {
        }

    protected:
        /// <summary>
        /// Identifies a stop message. On receiving one, the worker closes message
        /// admission and drains messages already accepted before exiting.
        /// </summary>
        /// <param name="message"></param>
        /// <returns></returns>
        virtual bool IsStopMessage( const MessageType& message ) const noexcept = 0;
        /// <summary>
        /// Legacy hook for posting a stop message. Stop closes and drains the queue
        /// directly and does not invoke this hook.
        /// </summary>
        virtual void PostStopMessage( ) = 0;
    public:
        const WideString& ThreadName( ) const noexcept
        {
            return threadName_;
        }

        /// <summary>
        /// Determine whether the active object has started the message processing thread.
        /// </summary>
        /// <returns>true if the message processing thread has started.</returns>
        bool Started( ) const noexcept
        {
            return started_;
        }

        /// <summary>
        /// Determines whether the worker has finished its message processing and cleanup.
        /// </summary>
        /// <returns>
        /// true if processing and cleanup have finished.
        /// </returns>
        bool Stopped( ) const noexcept
        {
            return stopped_;
        }

        /// <summary>
        /// Retrieves the number of messages posted to the active object.
        /// </summary>
        /// <returns>
        /// The number of messages posted to the active object.
        /// </returns>
        size_t MessagesPosted( ) const
        {
            return messagesPosted_;
        }
        /// <summary>
        /// Retrieves the number of messages processed by the message processing loop.
        /// </summary>
        /// <returns>
        /// The number of messages processed by the message processing loop.
        /// </returns>
        size_t MessagesProcessed( ) const
        {
            return messagesProcessed_;
        }

        /// <summary>
        /// Start must be implemented by derived classes. The implementation
        /// should only return when it is able to determine that the 
        /// thread has successfully started.
        /// </summary>
        virtual bool Start( const TimeSpan& timeout ) = 0;
        /// <summary>
        /// Stop must be implemented by derived classes. The implementation
        /// should wait a reasonable amount time for the message processing
        /// thread to exit.
        /// </summary>
        virtual bool Stop( const TimeSpan& timeout ) = 0;

        /// <summary>
        /// Posts a message to the active object.
        /// </summary>
        /// <param name="message">
        /// The message to post.
        /// </param>
        /// <returns>
        /// false if the message queue is closed, indicating that the 
        /// active object has shut down, or is about to do so - otherwise true. 
        /// </returns>
        virtual bool PostMessage( const MessageType& message )
        {
            if ( !messages_.Push( message ) )
            {
                return false;
            }
            ++messagesPosted_;
            return true;
        }



        /// <summary>
        /// Posts a message, by moving it, to the active object.
        /// </summary>
        /// <param name="message">
        /// The message to post.
        /// </param>
        /// <returns>
        /// false if the message queue is closed, indicating that the 
        /// active object has shut down, or is about to do so - otherwise true. 
        /// </returns>
        virtual bool PostMessage( MessageType&& message )
        {
            if ( !messages_.Push( std::move( message ) ) )
            {
                return false;
            }
            ++messagesPosted_;
            return true;
        }

    protected:
        /// <summary>
        /// <para>
        /// Called by the active object to process a single message.
        /// </para>
        /// <para>
        /// When overridden by a derived class, the implementation
        /// should call the implementation of the base class.
        /// </para>
        /// </summary>
        /// <param name="message">The message to process.</param>
        virtual void ProcessMessage( const MessageType& message )
        {
            ActiveObjectMessageEventArgs eventArgs( message );
            OnProcessMessage( this, eventArgs );
        }

        /// <summary>
        /// <para>
        /// Provides an opportunity to implement any initialization
        /// that needs to be performed in the context of the worker 
        /// thread of the active object before it starts the message
        /// loop.
        /// </para>
        /// <para>
        /// Exceptions from this hook are captured by the worker and reported by Start.
        /// </para>
        /// <para>
        /// If overridden by a derived class, the implementation must call the
        /// implementation provided by the base class.
        /// </para>
        /// </summary>
        virtual void BeforeProcessMessages( )
        {
        }

        /// <summary>
        /// This function implements the message processing loop.
        /// </summary>
        void ProcessMessages( )
        {
            while ( true )
            {
                try
                {
                    MessageType message;
#ifdef USES_SIMPLECONCURRENTQUEUE
                    auto popped = messages_.Pop( message );
                    if ( popped )
                    {
                        ++messagesProcessed_;
                        if ( this->IsStopMessage( message ) == false )
                        {
                            ProcessMessage( message );
                        }
                        else
                        {
                            messages_.Close( );
                        }
                    }
                    else
                    {
                        break;
                    }
#else
                    messages_.wait_dequeue( message );
                    if ( this->IsStopMessage( message ) == false )
                    {
                        ProcessMessage( message );
                    }
                    else
                    {
                        break;
                    }
#endif
                }
                catch ( std::exception& ex )
                {
                    auto message = Format( L"Exception caught in {}", CURRENT_FUNCTION );
                    this->HandleException( ex, message );
                }
            }
        }


        /// <summary>
        /// Provides an opportunity to implement any cleanup
        /// that needs to be performed in the context of the worker 
        /// thread of the active object after the message loop exits.
        /// </summary>
        virtual void AfterProcessMessages( )
        {
        }

        /// <summary>
        /// Run must be called by the thread that will be used to process
        /// messages for the active object. Overrides must delegate to this
        /// implementation to publish successful startup.
        /// </summary>
        /// <param name="manualEventWaitHandle">
        /// An un-signalled manual reset event. This event will be signalled 
        /// to indicate that the active object is running its message processing
        /// loop.
        /// </param>
        virtual void Run( EventWaitHandle& manualEventWaitHandle )
        {
            this->BeforeProcessMessages( );
            try
            {
                started_ = true;
                manualEventWaitHandle.Signal( );
                ProcessMessages( );
            }
            catch ( ... )
            {
                this->AfterProcessMessages( );
                throw;
            }
            this->AfterProcessMessages( );
        }

        /// <summary>
        /// Called when exceptions are caught in the message processing loop.
        /// </summary>
        /// <param name="error"></param>
        /// <param name="message"></param>
        virtual void HandleException( const std::exception& error, const WideString& message )
        {
            if ( OnException.num_slots( ) )
            {
                ActiveObjectExceptionEventArgs eventAregs( error, message );
                OnException( this, eventAregs );
            }
            else
            {
                auto failure = std::current_exception( );
                if ( failure )
                {
                    std::rethrow_exception( failure );
                }
                throw std::logic_error( "HandleException requires an active exception when no handler is registered" );
            }
        }
    };

    /// <summary>
    /// Extends the ActiveObjectBase template, implementing the message
    /// processing thread and the Start and Stop functions.
    /// </summary>
    /// <typeparam name="MessageT">
    /// The message type for the active object.
    /// </typeparam>
    /// <typeparam name="maxQueueSize">
    /// The maximum queue size for the active object.
    /// </typeparam>
    template<typename MessageT, size_t maxQueueSize>
    class ActiveObject : public ActiveObjectBase<MessageT, maxQueueSize>, public std::enable_shared_from_this<ActiveObject<MessageT, maxQueueSize>>
    {
        Thread thread_;
        mutable CriticalSection lifecycleMutex_;
        bool launched_ = false;
        bool stopRequested_ = false;
        std::exception_ptr failure_;
    public:
        static constexpr Int64 DefaultStartStopTimeoutInTicks = TimeSpan::TicksPerMinute * 10;
        using Base = ActiveObjectBase<MessageT, maxQueueSize>;
        using ESFT = std::enable_shared_from_this < ActiveObject<MessageT, maxQueueSize> >;
        /// <summary>
        /// Constructs a new instance of an ActiveObject object. 
        /// </summary>
        /// <param name="threadName">
        /// This is the thread name for the message processing thread
        /// created by the active object. 
        /// </param>
        ActiveObject( const WideString& threadName )
            : Base( threadName )
        {
        }

        virtual ~ActiveObject( ) = default;
        /// <summary>
        /// Starts the message processing thread.
        /// </summary>
        /// <param name="timeout">
        /// The maximum amount of time to wait for the message processing thread to
        /// start.
        /// </param>
        /// <returns>
        /// true if the message processing thread started in time, false otherwise.
        /// </returns>
        /// <remarks>
        /// The object must be owned by a shared pointer. Start may be called only once;
        /// a timeout does not cancel startup. Retain the object and call Stop to cancel
        /// further admission and wait for the worker. Initialization errors are rethrown.
        /// </remarks>
        virtual bool Start( const TimeSpan& timeout ) override
        {
            auto activeObject = this->shared_from_this( );
            auto startupEvent = std::make_shared<EventWaitHandle>( true );
            {
                std::lock_guard lock( lifecycleMutex_ );
                if ( launched_ || stopRequested_ )
                {
                    throw std::logic_error( "Active object cannot be started more than once or after stopping" );
                }
                thread_ = Thread( [ activeObject, startupEvent ]
                    {
                        try
                        {
                            const auto& threadName = activeObject->ThreadName( );
                            CurrentThread::SetDescription( threadName.c_str( ) );
                            activeObject->Run( *startupEvent );
                        }
                        catch ( ... )
                        {
                            std::lock_guard lock( activeObject->lifecycleMutex_ );
                            activeObject->failure_ = std::current_exception( );
                        }
                        activeObject->messages_.Close( );
                        activeObject->stopped_ = true;
                        try
                        {
                            startupEvent->Signal( );
                        }
                        catch ( ... )
                        {
                            std::lock_guard lock( activeObject->lifecycleMutex_ );
                            if ( !activeObject->failure_ )
                            {
                                activeObject->failure_ = std::current_exception( );
                            }
                        }
                    } );
                launched_ = true;
            }
            if ( !startupEvent->Wait( timeout ) )
            {
                return false;
            }
            if ( !Base::started_ )
            {
                auto failure = Failure( );
                if ( failure )
                {
                    std::rethrow_exception( failure );
                }
                throw std::runtime_error( "Active object exited before startup completed" );
            }
            return true;
        }

        /// <summary>
        /// Starts the message processing thread.
        /// </summary>
        /// <returns>
        /// true if the message processing thread started in time, false otherwise.
        /// </returns>
        bool Start( )
        {
            return this->Start( TimeSpan( DefaultStartStopTimeoutInTicks ) );
        }

        /// <summary>
        /// Closes message admission, drains accepted messages, and waits for the worker.
        /// </summary>
        /// <param name="timeout">
        /// The maximum amount of time to wait for the message processing thread to exit.
        /// </param>
        /// <returns>
        /// true if the worker has exited, or false on timeout or when called by the worker.
        /// </returns>
        /// <remarks>
        /// Calls from the worker request shutdown but do not wait. A worker failure is
        /// rethrown after the worker exits; messages remaining after a fatal failure are
        /// not processed. Stop before Start throws, and the object cannot be restarted.
        /// </remarks>
        virtual bool Stop( const TimeSpan& timeout ) override
        {
            {
                std::lock_guard lock( lifecycleMutex_ );
                if ( !launched_ )
                {
                    throw std::logic_error( "Active object has not been started" );
                }
                stopRequested_ = true;
                Base::messages_.Close( );
                if ( thread_.Id( ) == CurrentThread::Id( ) && !thread_.TryWait( ) )
                {
                    return false;
                }
            }
            if ( !thread_.Wait( timeout ) )
            {
                return false;
            }
            auto failure = Failure( );
            if ( failure )
            {
                std::rethrow_exception( failure );
            }
            return true;
        }

        /// <summary>
        /// Returns the worker failure, if one has occurred.
        /// </summary>
        /// <returns>The captured exception, or an empty exception pointer.</returns>
        std::exception_ptr Failure( ) const
        {
            std::lock_guard lock( lifecycleMutex_ );
            return failure_;
        }

        /// <summary>
        /// Closes message admission, drains accepted messages, and waits for the worker.
        /// </summary>
        /// <returns>
        /// true if the message processing thread has stopped, otherwise false.
        /// </returns>
        bool Stop( )
        {
            return this->Stop( TimeSpan( DefaultStartStopTimeoutInTicks ) );
        }

    };
}


#endif
