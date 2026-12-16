#pragma once
#ifndef __HCCIOTASK_H__
#define __HCCIOTASK_H__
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
#include <HCCSync.h>
#include <concepts>
#include <coroutine>
#include <exception>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace Harlinn::Common::Core::IO
{
    template<typename T = void>
    class Task;

    namespace Internal
    {
        class TaskPromiseBase
        {
            std::coroutine_handle<> continuation_ = std::noop_coroutine( );
        protected:
            std::exception_ptr exception_;
        public:
            struct FinalAwaiter
            {
                constexpr bool await_ready( ) const noexcept
                {
                    return false;
                }
                template<typename PromiseT>
                std::coroutine_handle<> await_suspend( std::coroutine_handle<PromiseT> handle ) const noexcept
                {
                    // Symmetric transfer: resume the awaiting coroutine without growing the stack.
                    return handle.promise( ).continuation_;
                }
                constexpr void await_resume( ) const noexcept
                {
                }
            };

            constexpr std::suspend_always initial_suspend( ) const noexcept
            {
                return {};
            }
            constexpr FinalAwaiter final_suspend( ) const noexcept
            {
                return {};
            }
            void unhandled_exception( ) noexcept
            {
                exception_ = std::current_exception( );
            }
            void SetContinuation( std::coroutine_handle<> continuation ) noexcept
            {
                continuation_ = continuation;
            }
        };

        template<typename T>
        class TaskPromise final : public TaskPromiseBase
        {
            std::optional<T> value_;
        public:
            Task<T> get_return_object( ) noexcept;

            template<typename U>
                requires std::constructible_from<T, U&&>
            void return_value( U&& value )
            {
                value_.emplace( std::forward<U>( value ) );
            }

            T Result( )
            {
                if ( exception_ )
                {
                    std::rethrow_exception( exception_ );
                }
                return std::move( *value_ );
            }
        };

        template<>
        class TaskPromise<void> final : public TaskPromiseBase
        {
        public:
            Task<void> get_return_object( ) noexcept;

            constexpr void return_void( ) const noexcept
            {
            }

            void Result( )
            {
                if ( exception_ )
                {
                    std::rethrow_exception( exception_ );
                }
            }
        };
    }

    /// <summary>
    /// A lazily started coroutine that produces a value of type T.
    /// </summary>
    /// <typeparam name="T">The result type, or void.</typeparam>
    /// <remarks>
    /// A Task does not run until it is awaited, passed to SyncWait, or handed to Spawn.
    /// It owns its coroutine frame and destroys it when the Task is destroyed, so a Task
    /// must not be destroyed while its coroutine is suspended inside a pending operation.
    /// Awaiting a Task resumes the awaiting coroutine on whichever thread completes the
    /// Task, which for I/O is a worker thread of the IO::Context. An exception that escapes
    /// the coroutine is rethrown from the co_await expression. A Task may be awaited once.
    /// <example>
    /// <code language="cpp">
    /// IO::Task&lt;size_t&gt; Echo( Sockets::Socket&amp; socket, IO::PooledBuffer&amp; buffer )
    /// {
    ///     auto received = co_await socket.ReceiveAsync( buffer.data( ), static_cast&lt;UInt32&gt;( buffer.size( ) ) );
    ///     if ( !received || received.BytesTransferred == 0 ) co_return 0;
    ///     auto sent = co_await socket.SendAsync( buffer.data( ), received.BytesTransferred );
    ///     co_return sent.BytesTransferred;
    /// }
    /// </code>
    /// </example>
    /// </remarks>
    template<typename T>
    class [[nodiscard]] Task
    {
    public:
        using promise_type = Internal::TaskPromise<T>;
        using HandleType = std::coroutine_handle<promise_type>;
    private:
        HandleType handle_;
    public:
        /// <summary>Creates an empty task that owns no coroutine.</summary>
        constexpr Task( ) noexcept = default;

        /// <summary>Takes ownership of a coroutine.</summary>
        /// <param name="handle">The coroutine handle produced by the promise.</param>
        explicit Task( HandleType handle ) noexcept
            : handle_( handle )
        {
        }

        Task( const Task& other ) = delete;
        Task& operator = ( const Task& other ) = delete;

        /// <summary>Takes ownership of another task's coroutine.</summary>
        /// <param name="other">The task to move from, which is left empty.</param>
        Task( Task&& other ) noexcept
            : handle_( std::exchange( other.handle_, nullptr ) )
        {
        }

        /// <summary>Destroys the current coroutine and takes ownership of another task's coroutine.</summary>
        /// <param name="other">The task to move from, which is left empty.</param>
        /// <returns>This task.</returns>
        Task& operator = ( Task&& other ) noexcept
        {
            if ( this != &other )
            {
                if ( handle_ )
                {
                    handle_.destroy( );
                }
                handle_ = std::exchange( other.handle_, nullptr );
            }
            return *this;
        }

        /// <summary>Destroys the owned coroutine frame.</summary>
        ~Task( )
        {
            if ( handle_ )
            {
                handle_.destroy( );
            }
        }

        /// <summary>Indicates whether this task owns a coroutine.</summary>
        /// <returns>True when a coroutine is owned.</returns>
        explicit operator bool( ) const noexcept
        {
            return static_cast<bool>( handle_ );
        }

        /// <summary>Indicates whether the coroutine has run to completion.</summary>
        /// <returns>True when the task is empty or its coroutine has finished.</returns>
        [[nodiscard]] bool IsDone( ) const noexcept
        {
            return !handle_ || handle_.done( );
        }

        struct Awaiter
        {
            HandleType handle_;

            bool await_ready( ) const noexcept
            {
                return !handle_ || handle_.done( );
            }
            std::coroutine_handle<> await_suspend( std::coroutine_handle<> continuation ) const noexcept
            {
                handle_.promise( ).SetContinuation( continuation );
                return handle_;
            }
            T await_resume( ) const
            {
                if ( !handle_ )
                {
                    throw std::logic_error( "Cannot await an empty task" );
                }
                return handle_.promise( ).Result( );
            }
        };

        /// <summary>Starts the task and suspends the awaiting coroutine until it completes.</summary>
        /// <returns>An awaiter that yields the task's result or rethrows its exception.</returns>
        Awaiter operator co_await( ) const& noexcept
        {
            return Awaiter{ handle_ };
        }
    };

    namespace Internal
    {
        template<typename T>
        inline Task<T> TaskPromise<T>::get_return_object( ) noexcept
        {
            return Task<T>( std::coroutine_handle<TaskPromise<T>>::from_promise( *this ) );
        }

        inline Task<void> TaskPromise<void>::get_return_object( ) noexcept
        {
            return Task<void>( std::coroutine_handle<TaskPromise<void>>::from_promise( *this ) );
        }

        // An eagerly driven coroutine that signals an event when it reaches its final
        // suspend point. The frame stays alive until the SyncWaitTask is destroyed.
        class SyncWaitTask
        {
        public:
            struct promise_type
            {
                const EventWaitHandle* event_ = nullptr;
                std::exception_ptr exception_;

                SyncWaitTask get_return_object( ) noexcept
                {
                    return SyncWaitTask( std::coroutine_handle<promise_type>::from_promise( *this ) );
                }
                constexpr std::suspend_always initial_suspend( ) const noexcept
                {
                    return {};
                }
                struct FinalAwaiter
                {
                    constexpr bool await_ready( ) const noexcept
                    {
                        return false;
                    }
                    void await_suspend( std::coroutine_handle<promise_type> handle ) const noexcept
                    {
                        // The waiting thread may destroy the frame as soon as the event is
                        // signaled, so the frame must not be touched after this call.
                        handle.promise( ).event_->Signal( );
                    }
                    constexpr void await_resume( ) const noexcept
                    {
                    }
                };
                constexpr FinalAwaiter final_suspend( ) const noexcept
                {
                    return {};
                }
                constexpr void return_void( ) const noexcept
                {
                }
                void unhandled_exception( ) noexcept
                {
                    exception_ = std::current_exception( );
                }
            };
        private:
            std::coroutine_handle<promise_type> handle_;
        public:
            explicit SyncWaitTask( std::coroutine_handle<promise_type> handle ) noexcept
                : handle_( handle )
            {
            }
            SyncWaitTask( const SyncWaitTask& ) = delete;
            SyncWaitTask& operator = ( const SyncWaitTask& ) = delete;
            SyncWaitTask( SyncWaitTask&& other ) noexcept
                : handle_( std::exchange( other.handle_, nullptr ) )
            {
            }
            ~SyncWaitTask( )
            {
                if ( handle_ )
                {
                    handle_.destroy( );
                }
            }
            void Run( const EventWaitHandle& event )
            {
                handle_.promise( ).event_ = &event;
                handle_.resume( );
                event.Wait( );
                if ( handle_.promise( ).exception_ )
                {
                    std::rethrow_exception( handle_.promise( ).exception_ );
                }
            }
        };

        template<typename T>
        SyncWaitTask MakeSyncWaitTask( Task<T>& task, std::optional<T>& result )
        {
            result.emplace( co_await task );
        }

        inline SyncWaitTask MakeSyncWaitTask( Task<void>& task )
        {
            co_await task;
        }

        // A coroutine that starts immediately, owns itself, and reports escaping exceptions.
        struct DetachedTask
        {
            struct promise_type
            {
                constexpr DetachedTask get_return_object( ) const noexcept
                {
                    return {};
                }
                constexpr std::suspend_never initial_suspend( ) const noexcept
                {
                    return {};
                }
                constexpr std::suspend_never final_suspend( ) const noexcept
                {
                    return {};
                }
                constexpr void return_void( ) const noexcept
                {
                }
                void unhandled_exception( ) const
                {
                    // ThreadAbortException is rethrown by the macro and reaches the resumer.
                    try
                    {
                        throw;
                    }
                    HCC_CATCH_ALL_AND_REPORT_EXCEPTION
                }
            };
        };

        template<typename T>
        DetachedTask RunDetached( Task<T> task )
        {
            static_cast<void>( co_await task );
        }

        inline DetachedTask RunDetached( Task<void> task )
        {
            co_await task;
        }
    }

    /// <summary>
    /// Starts a task and blocks the calling thread until it completes.
    /// </summary>
    /// <typeparam name="T">The result type of the task.</typeparam>
    /// <param name="task">The task to run. Its first step executes on the calling thread.</param>
    /// <returns>The value produced by the task.</returns>
    /// <remarks>
    /// Any exception that escapes the task is rethrown. Do not call SyncWait from a worker
    /// thread of the IO::Context that the task depends on: blocking a worker can starve the
    /// pool and, with a single worker, deadlocks.
    /// </remarks>
    template<typename T>
    T SyncWait( Task<T> task )
    {
        std::optional<T> result;
        EventWaitHandle done( true );
        auto waiter = Internal::MakeSyncWaitTask( task, result );
        waiter.Run( done );
        return std::move( *result );
    }

    /// <summary>
    /// Starts a task and blocks the calling thread until it completes.
    /// </summary>
    /// <param name="task">The task to run. Its first step executes on the calling thread.</param>
    /// <remarks>
    /// Any exception that escapes the task is rethrown. Do not call SyncWait from a worker
    /// thread of the IO::Context that the task depends on.
    /// </remarks>
    inline void SyncWait( Task<void> task )
    {
        EventWaitHandle done( true );
        auto waiter = Internal::MakeSyncWaitTask( task );
        waiter.Run( done );
    }
}

#endif
