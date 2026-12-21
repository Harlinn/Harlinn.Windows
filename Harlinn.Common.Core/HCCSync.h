#pragma once
#ifndef __HCCSYNC_H__
#define __HCCSYNC_H__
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
#include <HCCSecurity.h>
#include <HCCDateTime.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <concepts>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

namespace Harlinn::Common::Core
{
    namespace Internal
    {
        /// <summary>
        /// Converts a duration to whole milliseconds for use as a Windows timeout.
        /// </summary>
        /// <param name="value">
        /// The nonnegative duration to convert.
        /// </param>
        /// <param name="maximum">
        /// The largest number of milliseconds that is accepted.
        /// </param>
        /// <returns>
        /// The duration in milliseconds, rounded up.
        /// </returns>
        /// <remarks>
        /// Rounding up means that a positive duration never becomes zero, which Windows
        /// treats as "do not wait" or, for some settings, as "wait forever", and that a
        /// wait never ends earlier than requested.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The duration is negative or, after rounding, exceeds the maximum.
        /// </exception>
        inline DWORD FiniteMilliseconds( const TimeSpan& value, DWORD maximum )
        {
            const auto ticks = value.Ticks( );
            if ( ticks < 0 )
            {
                throw std::out_of_range( "Duration is outside the supported millisecond range" );
            }
            const auto milliseconds = ticks / TimeSpan::TicksPerMillisecond + ( ticks % TimeSpan::TicksPerMillisecond ? 1 : 0 );
            if ( milliseconds > maximum )
            {
                throw std::out_of_range( "Duration is outside the supported millisecond range" );
            }
            return static_cast<DWORD>( milliseconds );
        }

        // Tracks how much of a timeout in milliseconds remains, so that a wait that
        // is resumed after a spurious wakeup does not start over.
        class TimeoutTracker
        {
            using Clock = std::chrono::steady_clock;
            Clock::time_point expires_;
            bool infinite_;
        public:
            explicit TimeoutTracker( DWORD milliseconds ) noexcept
                : expires_( milliseconds == INFINITE ? Clock::time_point{ } : Clock::now( ) + std::chrono::milliseconds( milliseconds ) ),
                  infinite_( milliseconds == INFINITE )
            {
            }

            // The milliseconds that remain, rounded up, or INFINITE
            DWORD Remaining( ) const noexcept
            {
                if ( infinite_ )
                {
                    return INFINITE;
                }
                const auto remaining = expires_ - Clock::now( );
                if ( remaining <= Clock::duration::zero( ) )
                {
                    return 0;
                }
                return static_cast<DWORD>( std::chrono::ceil<std::chrono::milliseconds>( remaining ).count( ) );
            }
        };
    }

    class ConditionVariable;
    /// <summary>
    /// A critical section object provides synchronization similar to that 
    /// provided by a mutex object, except that a critical section can be 
    /// used only by the threads of a single process. Critical section 
    /// objects cannot be shared across processes.
    /// </summary>
    class CriticalSection
    {
        friend class ConditionVariable;
        mutable CRITICAL_SECTION criticalSection_;
    public:
        /// <summary>
        /// The number of times a thread spins, by default, before it blocks.
        /// </summary>
        static constexpr UInt32 DefaultSpinCount = 4000;

        /// <summary>
        /// Initializes the critical section.
        /// </summary>
        /// <param name="spinCount">
        /// The number of times a thread spins while trying to enter the critical section
        /// before it blocks. The value is ignored on a single processor system.
        /// </param>
        /// <param name="noDebugInfo">
        /// True to skip allocating debug information for the critical section, which
        /// makes creating it cheaper.
        /// </param>
        /// <exception cref="std::system_error">
        /// The critical section could not be initialized.
        /// </exception>
        explicit CriticalSection( UInt32 spinCount = DefaultSpinCount, bool noDebugInfo = true )
        {
            auto rc = InitializeCriticalSectionEx( &criticalSection_, spinCount, noDebugInfo? CRITICAL_SECTION_NO_DEBUG_INFO:0 );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Releases the resources of the critical section, which no thread may own.
        /// </summary>
        ~CriticalSection( ) noexcept
        {
            DeleteCriticalSection( &criticalSection_ );
        }

        CriticalSection( const CriticalSection& other ) = delete;
        CriticalSection( CriticalSection&& other ) = delete;
        CriticalSection& operator =( const CriticalSection& other ) = delete;
        CriticalSection& operator =( CriticalSection&& other ) = delete;


        /// <summary>
        /// Attempts to enter a critical section without blocking. If the 
        /// call is successful, the calling thread takes ownership of the 
        /// critical section
        /// </summary>
        /// <returns>
        /// If the critical section is successfully entered or the current 
        /// thread already owns the critical section, the return value is
        /// true. 
        /// 
        /// If another thread already owns the critical section, the 
        /// return value is false.
        /// </returns>
        bool TryEnter( ) const noexcept
        {
            return TryEnterCriticalSection( &criticalSection_ ) != 0;
        }

        /// <summary>
        /// Attempts to enter a critical section without blocking. If the 
        /// call is successful, the calling thread takes ownership of the 
        /// critical section
        /// </summary>
        /// <returns>
        /// If the critical section is successfully entered or the current 
        /// thread already owns the critical section, the return value is
        /// true. 
        /// 
        /// If another thread already owns the critical section, the 
        /// return value is false.
        /// </returns>
        bool try_lock( ) const noexcept
        {
            return TryEnter( );
        }

        /// <summary>
        /// Waits for ownership of the specified critical section object. The 
        /// function returns when the calling thread is granted ownership.
        /// </summary>
        /// <remarks>
        /// A thread that owns the critical section can enter it again without blocking.
        /// It must then leave it once for each time it entered it.
        /// </remarks>
        void Enter( ) const noexcept
        {
            EnterCriticalSection( &criticalSection_ );
        }

        /// <summary>
        /// Waits for ownership of the specified critical section object. The 
        /// function returns when the calling thread is granted ownership.
        /// </summary>
        void lock( ) const noexcept
        {
            Enter( );
        }

        /// <summary>
        /// Releases ownership of the specified critical section object.
        /// </summary>
        void Leave( ) const noexcept
        {
            LeaveCriticalSection( &criticalSection_ );
        }

        /// <summary>
        /// Releases ownership of the specified critical section object.
        /// </summary>
        void unlock( ) const noexcept
        {
            Leave( );
        }

        
        /// <summary>
        /// Sets the spin count for the specified critical section. Spinning 
        /// means that when a thread tries to acquire a critical section that 
        /// is locked, the thread enters a loop, checks to see if the lock is 
        /// released, and if the lock is not released, the thread goes to sleep.
        /// </summary>
        /// <param name="spinCount">
        /// The spin count for the critical section object.
        /// </param>
        /// <returns>
        /// The previous spin count for the critical section
        /// </returns>
        UInt32 SetSpinCount( UInt32 spinCount ) const noexcept
        {
            return SetCriticalSectionSpinCount( &criticalSection_, spinCount );
        }
    };

    /// <summary>
    /// Flags that control the behavior of threads that enter a barrier
    /// </summary>
    enum class SynchronizationBarrierFlags : UInt32
    {
        None = 0,
        /// <summary>
        /// Specifies that the thread entering the barrier 
        /// should block immediately until the last thread 
        /// enters the barrier.
        /// </summary>
        BlockOnly = SYNCHRONIZATION_BARRIER_FLAGS_BLOCK_ONLY,

        /// <summary>
        /// Specifies that the thread entering the barrier 
        /// should spin until the last thread enters the 
        /// barrier, even if the spinning thread exceeds 
        /// the barrier's maximum spin count.
        /// </summary>
        SpinOnly = SYNCHRONIZATION_BARRIER_FLAGS_SPIN_ONLY,

        /// <summary>
        /// Specifies that the function can skip the work 
        /// required to ensure that it is safe to delete 
        /// the barrier, which can improve performance. 
        /// All threads that enter this barrier must specify 
        /// the flag; otherwise, the flag is ignored.
        /// </summary>
        NoDelete = SYNCHRONIZATION_BARRIER_FLAGS_NO_DELETE

    };

    HCC_DEFINE_ENUM_FLAG_OPERATORS( SynchronizationBarrierFlags, UInt32 );

    /// <summary>
    /// A synchronization barrier enables multiple threads to wait until 
    /// all threads have all reached a particular point of execution 
    /// before any thread continues. Synchronization barriers cannot be 
    /// shared across processes.
    /// </summary>
    class SynchronizationBarrier
    {
        mutable SYNCHRONIZATION_BARRIER synchronizationBarrier_;
    public:
        using Flags = SynchronizationBarrierFlags;

        /// <summary>
        /// Initializes the barrier.
        /// </summary>
        /// <param name="totalThreads">
        /// The number of threads that must enter the barrier before any of them is
        /// released.
        /// </param>
        /// <param name="spinCount">
        /// The number of times a thread spins while waiting for the other threads before
        /// it blocks, or minus one for the default of 2000.
        /// </param>
        /// <exception cref="std::system_error">
        /// The barrier could not be initialized.
        /// </exception>
        explicit SynchronizationBarrier( UInt32 totalThreads, Int32 spinCount = -1 )
        {
            auto rc = InitializeSynchronizationBarrier( &synchronizationBarrier_, totalThreads, spinCount );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Deletes the barrier, waiting for threads that are inside Enter to leave it.
        /// </summary>
        ~SynchronizationBarrier( ) noexcept
        {
            DeleteSynchronizationBarrier( &synchronizationBarrier_ );
        }


        SynchronizationBarrier( const SynchronizationBarrier& other ) = delete;
        SynchronizationBarrier( SynchronizationBarrier&& other ) = delete;
        SynchronizationBarrier& operator =( const SynchronizationBarrier& other ) = delete;
        SynchronizationBarrier& operator =( SynchronizationBarrier&& other ) = delete;


        /// <summary>
        /// Causes the calling thread to wait at a synchronization barrier 
        /// until the maximum number of threads have entered the barrier.
        /// </summary>
        /// <param name="flags">
        /// Flags that control the behavior of threads that enter this barrier.
        /// </param>
        /// <returns>
        /// true for the last thread to signal the barrier. Threads that 
        /// signal the barrier before the last thread signals it receive 
        /// a return value of false.
        /// </returns>
        bool Enter( Flags flags = Flags::None ) const
        {
            return EnterSynchronizationBarrier( &synchronizationBarrier_, static_cast<UInt32>( flags ) ) != 0;
        }
    };


    /// <summary>
    /// Slim reader/writer (SRW) locks enable the threads of 
    /// a single process to access shared resources; they are 
    /// optimized for speed and occupy very little memory. 
    /// Slim reader-writer locks cannot be shared across processes.
    /// </summary>
    class SlimReaderWriterLock
    {
        friend class ConditionVariable;
        mutable SRWLOCK lock_;
    public:
        /// <summary>
        /// Initializes the lock in the unlocked state.
        /// </summary>
        /// <remarks>
        /// The lock is not recursive: a thread that acquires it twice in exclusive mode
        /// deadlocks. It has no owner, so it does not need to be released before it is
        /// destroyed, but no thread may be waiting for it.
        /// </remarks>
        SlimReaderWriterLock( ) noexcept
        {
            InitializeSRWLock( &lock_ );
        }

        SlimReaderWriterLock( const SlimReaderWriterLock& other ) = delete;
        SlimReaderWriterLock( SlimReaderWriterLock&& other ) = delete;
        SlimReaderWriterLock& operator =( const SlimReaderWriterLock& other ) = delete;
        SlimReaderWriterLock& operator =( SlimReaderWriterLock&& other ) = delete;

        /// <summary>
        /// Acquires a slim reader/writer (SRW) lock in exclusive mode.
        /// </summary>
        void AcquireExclusive( ) const noexcept
        {
            AcquireSRWLockExclusive( &lock_ );
        }

        /// <summary>
        /// Acquires a slim reader/writer (SRW) lock in exclusive mode.
        /// </summary>
        void lock( ) const noexcept
        {
            AcquireSRWLockExclusive( &lock_ );
        }

        /// <summary>
        /// Acquires a slim reader/writer (SRW) lock in shared mode.
        /// </summary>
        void AcquireShared( ) const noexcept
        {
            AcquireSRWLockShared( &lock_ );
        }

        /// <summary>
        /// Acquires a slim reader/writer (SRW) lock in shared mode.
        /// </summary>
        void lock_shared( ) const noexcept
        {
            AcquireShared( );
        }

        /// <summary>
        /// Attempts to acquire a slim reader/writer (SRW) lock in 
        /// exclusive mode. If the call is successful, the calling 
        /// thread takes ownership of the lock.
        /// </summary>
        /// <returns>
        /// If the lock is successfully acquired, the return value is true.
        /// </returns>
        bool TryAcquireExclusive( ) const noexcept
        {
            return TryAcquireSRWLockExclusive( &lock_ ) != 0;
        }

        /// <summary>
        /// Attempts to acquire a slim reader/writer (SRW) lock in 
        /// exclusive mode. If the call is successful, the calling 
        /// thread takes ownership of the lock.
        /// </summary>
        /// <returns>
        /// If the lock is successfully acquired, the return value is true.
        /// </returns>
        bool try_lock( ) const noexcept
        {
            return TryAcquireExclusive( );
        }

        /// <summary>
        /// Attempts to acquire a slim reader/writer (SRW) lock in 
        /// shared mode. If the call is successful, the calling thread 
        /// takes ownership of the lock.
        /// </summary>
        /// <returns>
        /// If the lock is successfully acquired, the return value is true.
        /// </returns>
        bool TryAcquireShared( ) const noexcept
        {
            return TryAcquireSRWLockShared( &lock_ ) != 0;
        }

        /// <summary>
        /// Attempts to acquire a slim reader/writer (SRW) lock in 
        /// shared mode. If the call is successful, the calling thread 
        /// takes ownership of the lock.
        /// </summary>
        /// <returns>
        /// If the lock is successfully acquired, the return value is true.
        /// </returns>
        bool try_lock_shared( ) const noexcept
        {
            return TryAcquireShared( );
        }


        /// <summary>
        /// Releases a slim reader/writer (SRW) lock that was acquired in exclusive mode.
        /// </summary>
        void ReleaseExclusive( ) const noexcept
        {
            ReleaseSRWLockExclusive( &lock_ );
        }

        /// <summary>
        /// Releases a slim reader/writer (SRW) lock that was acquired in exclusive mode.
        /// </summary>
        void unlock( ) const noexcept
        {
            ReleaseExclusive( );
        }

        /// <summary>
        /// Releases a slim reader/writer (SRW) lock that was acquired in shared mode.
        /// </summary>
        void ReleaseShared( ) const noexcept
        {
            ReleaseSRWLockShared( &lock_ );
        }

        /// <summary>
        /// Releases a slim reader/writer (SRW) lock that was acquired in shared mode.
        /// </summary>
        void unlock_shared( ) const noexcept
        {
            ReleaseShared( );
        }

    };


    /// <summary>
    /// Condition variables are synchronization primitives that enable 
    /// threads to wait until a particular condition occurs. Condition 
    /// variables are user-mode objects that cannot be shared across 
    /// processes.
    /// </summary>
    class ConditionVariable
    {
        mutable CONDITION_VARIABLE conditionVariable_;
    public:
        /// <summary>
        /// Initializes the condition variable with no waiting threads.
        /// </summary>
        ConditionVariable( ) noexcept
        {
            InitializeConditionVariable( &conditionVariable_ );
        }

        ConditionVariable( const ConditionVariable& other ) = delete;
        ConditionVariable( ConditionVariable&& other ) = delete;
        ConditionVariable& operator =( const ConditionVariable& other ) = delete;
        ConditionVariable& operator =( ConditionVariable&& other ) = delete;

        /// <summary>
        /// Wake a single thread waiting on the specified condition variable.
        /// </summary>
        void Wake( ) const noexcept
        {
            WakeConditionVariable( &conditionVariable_ );
        }

        /// <summary>
        /// Wake all threads waiting on the specified condition variable.
        /// </summary>
        void WakeAll( ) const noexcept
        {
            WakeAllConditionVariable( &conditionVariable_ );
        }

        /// <summary>
        /// Sleeps on the specified condition variable and releases the specified
        /// critical section as an atomic operation.
        /// </summary>
        /// <param name="criticalSection">
        /// The critical section object. This critical section 
        /// must be entered exactly once by the caller at the time of the call.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time-out interval, in milliseconds. If the time-out 
        /// interval elapses, the function re-acquires the critical 
        /// section and returns zero. If dwMilliseconds is zero, the 
        /// function tests the states of the specified objects and 
        /// returns immediately. If dwMilliseconds is INFINITE, the 
        /// function's time-out interval never elapses.
        /// </param>
        /// <returns>
        /// If the function succeeds, the return value is true. 
        /// If function returns false to indicate that the time-out 
        /// interval has elapsed before another thread has attempted 
        /// to wake the sleeping thread.
        /// </returns>
        /// <remarks>
        /// The function can return true although the condition the caller waits for does
        /// not hold, because wakeups can be spurious and another thread can run first.
        /// Test the condition in a loop, or use an overload that takes a predicate.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        bool Sleep( const CriticalSection& criticalSection, DWORD timeoutInMillis = INFINITE ) const
        {
            auto rc = SleepConditionVariableCS( &conditionVariable_, &criticalSection.criticalSection_, timeoutInMillis );
            if ( !rc )
            {
                auto err = GetLastError( );
                if ( err != ERROR_TIMEOUT )
                {
                    ThrowOSError( err );
                }
                return false;
            }
            else
            {
                return true;
            }
        }

        /// <summary>
        /// Waits on a critical section for a finite duration.
        /// </summary>
        /// <param name="criticalSection">
        /// The critical section held exactly once by the caller.
        /// </param>
        /// <param name="timeout">
        /// A nonnegative duration shorter than INFINITE milliseconds.
        /// </param>
        /// <returns>
        /// True if awakened, or false on timeout.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The duration is negative or too long.
        /// </exception>
        bool Sleep( const CriticalSection& criticalSection, const TimeSpan& timeout ) const
        {
            return Sleep( criticalSection, Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
        }

        /// <summary>
        /// Sleeps on the condition variable until a predicate is satisfied.
        /// </summary>
        /// <typeparam name="PredicateT">
        /// A callable that takes no arguments and returns a value convertible to bool.
        /// </typeparam>
        /// <param name="criticalSection">
        /// The critical section held exactly once by the caller.
        /// </param>
        /// <param name="predicate">
        /// Called with the critical section held. The wait ends when it returns true.
        /// </param>
        /// <remarks>
        /// The predicate is tested before the first wait and after every wakeup, which
        /// handles spurious wakeups and a notification sent before the call.
        /// </remarks>
        template<typename PredicateT>
            requires std::predicate<PredicateT&>
        void Sleep( const CriticalSection& criticalSection, PredicateT&& predicate ) const
        {
            while ( !predicate( ) )
            {
                Sleep( criticalSection );
            }
        }

        /// <summary>
        /// Sleeps on the condition variable until a predicate is satisfied or a timeout
        /// elapses.
        /// </summary>
        /// <typeparam name="PredicateT">
        /// A callable that takes no arguments and returns a value convertible to bool.
        /// </typeparam>
        /// <param name="criticalSection">
        /// The critical section held exactly once by the caller.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The total time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="predicate">
        /// Called with the critical section held. The wait ends when it returns true.
        /// </param>
        /// <returns>
        /// The value of the predicate when the wait ended: false if the timeout elapsed
        /// first.
        /// </returns>
        /// <remarks>
        /// The timeout covers the whole call, however many times the thread is awakened.
        /// </remarks>
        template<typename PredicateT>
            requires std::predicate<PredicateT&>
        bool Sleep( const CriticalSection& criticalSection, DWORD timeoutInMillis, PredicateT&& predicate ) const
        {
            if ( predicate( ) )
            {
                return true;
            }
            if ( timeoutInMillis == 0 )
            {
                return false;
            }
            const Internal::TimeoutTracker timeout( timeoutInMillis );
            do
            {
                if ( !Sleep( criticalSection, timeout.Remaining( ) ) )
                {
                    return predicate( );
                }
            } while ( !predicate( ) );
            return true;
        }

        /// <summary>
        /// Sleeps on the specified condition variable and releases the specified
        /// reader/writer lock as an atomic operation.
        /// </summary>
        /// <param name="slimReaderWriterLock">
        /// The lock, held by the caller in the mode given by sharedMode.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="sharedMode">
        /// True if the lock is held in shared mode; false if it is held in exclusive
        /// mode.
        /// </param>
        /// <returns>
        /// True if awakened, or false on timeout. The lock is held again in both cases.
        /// </returns>
        /// <remarks>
        /// The function can return true although the condition the caller waits for does
        /// not hold. Test the condition in a loop, or use an overload that takes a
        /// predicate.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        bool Sleep( const SlimReaderWriterLock& slimReaderWriterLock, DWORD timeoutInMillis = INFINITE, bool sharedMode = false ) const
        {
            auto rc = SleepConditionVariableSRW( &conditionVariable_, &slimReaderWriterLock.lock_, timeoutInMillis, sharedMode? CONDITION_VARIABLE_LOCKMODE_SHARED:0 );
            if ( !rc )
            {
                auto err = GetLastError( );
                if ( err != ERROR_TIMEOUT )
                {
                    ThrowOSError( err );
                }
                return false;
            }
            else
            {
                return true;
            }
        }

        /// <summary>
        /// Waits on a reader/writer lock for a finite duration.
        /// </summary>
        /// <param name="slimReaderWriterLock">
        /// The lock held by the caller.
        /// </param>
        /// <param name="timeout">
        /// A nonnegative duration shorter than INFINITE milliseconds.
        /// </param>
        /// <param name="sharedMode">
        /// True if the lock is held in shared mode.
        /// </param>
        /// <returns>
        /// True if awakened, or false on timeout.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The duration is negative or too long.
        /// </exception>
        bool Sleep( const SlimReaderWriterLock& slimReaderWriterLock, const TimeSpan& timeout, bool sharedMode = false ) const
        {
            return Sleep( slimReaderWriterLock, Internal::FiniteMilliseconds( timeout, INFINITE - 1 ), sharedMode );
        }

        /// <summary>
        /// Sleeps on the condition variable until a predicate is satisfied.
        /// </summary>
        /// <typeparam name="PredicateT">
        /// A callable that takes no arguments and returns a value convertible to bool.
        /// </typeparam>
        /// <param name="slimReaderWriterLock">
        /// The lock, held by the caller in the mode given by sharedMode.
        /// </param>
        /// <param name="predicate">
        /// Called with the lock held. The wait ends when it returns true.
        /// </param>
        /// <param name="sharedMode">
        /// True if the lock is held in shared mode; false if it is held in exclusive
        /// mode.
        /// </param>
        template<typename PredicateT>
            requires std::predicate<PredicateT&>
        void Sleep( const SlimReaderWriterLock& slimReaderWriterLock, PredicateT&& predicate, bool sharedMode = false ) const
        {
            while ( !predicate( ) )
            {
                Sleep( slimReaderWriterLock, INFINITE, sharedMode );
            }
        }

        /// <summary>
        /// Sleeps on the condition variable until a predicate is satisfied or a timeout
        /// elapses.
        /// </summary>
        /// <typeparam name="PredicateT">
        /// A callable that takes no arguments and returns a value convertible to bool.
        /// </typeparam>
        /// <param name="slimReaderWriterLock">
        /// The lock, held by the caller in the mode given by sharedMode.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The total time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="predicate">
        /// Called with the lock held. The wait ends when it returns true.
        /// </param>
        /// <param name="sharedMode">
        /// True if the lock is held in shared mode; false if it is held in exclusive
        /// mode.
        /// </param>
        /// <returns>
        /// The value of the predicate when the wait ended: false if the timeout elapsed
        /// first.
        /// </returns>
        template<typename PredicateT>
            requires std::predicate<PredicateT&>
        bool Sleep( const SlimReaderWriterLock& slimReaderWriterLock, DWORD timeoutInMillis, PredicateT&& predicate, bool sharedMode = false ) const
        {
            if ( predicate( ) )
            {
                return true;
            }
            if ( timeoutInMillis == 0 )
            {
                return false;
            }
            const Internal::TimeoutTracker timeout( timeoutInMillis );
            do
            {
                if ( !Sleep( slimReaderWriterLock, timeout.Remaining( ), sharedMode ) )
                {
                    return predicate( );
                }
            } while ( !predicate( ) );
            return true;
        }
    };

    /// <summary>
    /// Simple blocking fixed size queue.
    /// </summary>
    /// <remarks>
    /// Pop returns false when the queue is both empty and closed, so items queued
    /// before Close can still be retrieved. Push returns false when the queue is
    /// closed; an item that a producer was waiting to add is then not placed in the
    /// queue. The element type must be default constructible and assignable, because
    /// the elements are stored in a fixed array.
    /// </remarks>
    /// <typeparam name="T">
    /// The type of elements to put in the queue
    /// </typeparam>
    /// <typeparam name="maxQueueSize">
    /// The number of elements the queue can hold.
    /// </typeparam>
    template<typename T, size_t maxQueueSize>
    class SimpleConcurrentQueue
    {
        static_assert( maxQueueSize > 0, "Queue capacity must be positive" );
        ConditionVariable queueEmpty_;
        ConditionVariable queueFull_;
        CriticalSection criticalSection_;
        // The fields below are only accessed with criticalSection_ held, so they do
        // not need to be atomic.
        size_t queueSize_ = 0;
        size_t startOffset_ = 0;
        bool closed_ = false;

    public:
        /// <summary>
        /// The number of elements the queue can hold.
        /// </summary>
        static constexpr size_t MaxQueueSize = maxQueueSize;
        /// <summary>
        /// The type of the fixed array that holds the elements.
        /// </summary>
        using Container = std::array<T, MaxQueueSize>;
    private:
        Container container_;

        template<typename ValueT>
        bool PushValue( ValueT&& item, DWORD timeoutInMillis )
        {
            {
                std::unique_lock lock( criticalSection_ );
                const bool ready = queueFull_.Sleep( criticalSection_, timeoutInMillis, [ this ]( ) noexcept
                {
                    return queueSize_ != MaxQueueSize || closed_;
                } );
                if ( !ready || closed_ )
                {
                    return false;
                }
                container_[ ( startOffset_ + queueSize_ ) % MaxQueueSize ] = std::forward<ValueT>( item );
                ++queueSize_;
            }
            queueEmpty_.Wake( );
            return true;
        }

        bool PopValue( T& item, DWORD timeoutInMillis )
        {
            bool closed = false;
            {
                std::unique_lock lock( criticalSection_ );
                queueEmpty_.Sleep( criticalSection_, timeoutInMillis, [ this ]( ) noexcept
                {
                    return queueSize_ != 0 || closed_;
                } );
                if ( queueSize_ == 0 )
                {
                    return false;
                }
                auto& slot = container_[ startOffset_ ];
                if constexpr ( std::is_move_assignable_v<T> )
                {
                    item = std::move( slot );
                }
                else
                {
                    item = slot;
                    slot = {};
                }
                --queueSize_;
                if ( ++startOffset_ == MaxQueueSize )
                {
                    startOffset_ = 0;
                }
                closed = closed_;
            }
            if ( !closed )
            {
                queueFull_.Wake( );
            }
            return true;
        }
    public:
        /// <summary>
        /// Initializes an empty, open queue.
        /// </summary>
        SimpleConcurrentQueue( )
            : container_{}
        {
        }

        SimpleConcurrentQueue( const SimpleConcurrentQueue& other ) = delete;
        SimpleConcurrentQueue( SimpleConcurrentQueue&& other ) = delete;
        SimpleConcurrentQueue& operator = ( const SimpleConcurrentQueue& other ) = delete;
        SimpleConcurrentQueue& operator = ( SimpleConcurrentQueue&& other ) = delete;

        /// <summary>
        /// Closes the queue and wakes every thread that is waiting in Push or Pop.
        /// </summary>
        /// <remarks>
        /// Items already in the queue can still be retrieved. Closing a closed queue has
        /// no effect.
        /// </remarks>
        void Close( ) noexcept
        {
            {
                std::unique_lock lock( criticalSection_ );
                closed_ = true;
            }
            queueEmpty_.WakeAll( );
            queueFull_.WakeAll( );
        }

        /// <summary>
        /// Gets whether the queue has been closed.
        /// </summary>
        /// <returns>
        /// True if Close has been called.
        /// </returns>
        bool IsClosed() const noexcept
        {
            std::unique_lock lock(criticalSection_);
            return closed_;
        }

        /// <summary>
        /// Gets the number of items in the queue.
        /// </summary>
        /// <returns>
        /// The number of items, which other threads can change at any time.
        /// </returns>
        size_t Size( ) const noexcept
        {
            std::unique_lock lock( criticalSection_ );
            return queueSize_;
        }

        /// <summary>
        /// Moves an item into the queue, waiting while the queue is full.
        /// </summary>
        /// <param name="item">
        /// The item to add. It is left unchanged if the call returns false.
        /// </param>
        /// <returns>
        /// True if the item was added; false if the queue is closed.
        /// </returns>
        bool Push( T&& item )
        {
            return PushValue( std::move( item ), INFINITE );
        }
        /// <summary>
        /// Copies an item into the queue, waiting while the queue is full.
        /// </summary>
        /// <param name="item">
        /// The item to add.
        /// </param>
        /// <returns>
        /// True if the item was added; false if the queue is closed.
        /// </returns>
        bool Push( const T& item )
        {
            return PushValue( item, INFINITE );
        }

        /// <summary>
        /// Moves an item into the queue, waiting at most a given time for room.
        /// </summary>
        /// <param name="item">
        /// The item to add. It is left unchanged if the call returns false.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait for room in milliseconds. Zero, the default, does not wait.
        /// </param>
        /// <returns>
        /// True if the item was added; false if the queue is closed or stayed full.
        /// </returns>
        bool TryPush( T&& item, DWORD timeoutInMillis = 0 )
        {
            return PushValue( std::move( item ), timeoutInMillis );
        }
        /// <summary>
        /// Copies an item into the queue, waiting at most a given time for room.
        /// </summary>
        /// <param name="item">
        /// The item to add.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait for room in milliseconds. Zero, the default, does not wait.
        /// </param>
        /// <returns>
        /// True if the item was added; false if the queue is closed or stayed full.
        /// </returns>
        bool TryPush( const T& item, DWORD timeoutInMillis = 0 )
        {
            return PushValue( item, timeoutInMillis );
        }

        /// <summary>
        /// Removes the oldest item from the queue, waiting while the queue is empty.
        /// </summary>
        /// <param name="item">
        /// Receives the item. It is left unchanged if the call returns false.
        /// </param>
        /// <returns>
        /// True if an item was removed; false if the queue is empty and closed.
        /// </returns>
        bool Pop( T& item )
        {
            return PopValue( item, INFINITE );
        }

        /// <summary>
        /// Removes the oldest item from the queue, waiting at most a given time for one.
        /// </summary>
        /// <param name="item">
        /// Receives the item. It is left unchanged if the call returns false.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait for an item in milliseconds. Zero, the default, does not
        /// wait.
        /// </param>
        /// <returns>
        /// True if an item was removed; false if the queue stayed empty or is empty and
        /// closed.
        /// </returns>
        bool TryPop( T& item, DWORD timeoutInMillis = 0 )
        {
            return PopValue( item, timeoutInMillis );
        }
    };


    /// <summary>
    /// Owns a handle to a kernel object that a thread can wait on.
    /// </summary>
    /// <remarks>
    /// The handle is closed when the object is destroyed. This is the base class of the
    /// event, mutex, semaphore, waitable timer and thread classes.
    /// </remarks>
    class WaitableHandle
    {
    public:
        /// <summary>
        /// The outcome of a wait.
        /// </summary>
        enum class WaitResult
        {
            /// <summary>
            /// The object was signaled.
            /// </summary>
            Signaled,
            /// <summary>
            /// The object is a mutex whose owning thread exited without releasing it.
            /// The calling thread now owns the mutex, but the state the mutex protects
            /// may be inconsistent.
            /// </summary>
            Abandoned,
            /// <summary>
            /// The timeout elapsed before the object was signaled.
            /// </summary>
            Timeout,
            /// <summary>
            /// An alertable wait ended because an asynchronous procedure call or an I/O
            /// completion routine was queued to the thread, and has been executed.
            /// </summary>
            IoCompletion
        };
    private:
        HANDLE handle_;

        static std::optional<size_t> WaitForMultiple( std::span<const HANDLE> handles, bool all, UInt32 timeoutInMillis )
        {
            if ( handles.empty( ) || handles.size( ) > MAXIMUM_WAIT_OBJECTS )
            {
                throw std::invalid_argument( "The number of handles to wait for must be between 1 and MAXIMUM_WAIT_OBJECTS" );
            }
            const auto count = static_cast<DWORD>( handles.size( ) );
            const auto rc = WaitForMultipleObjects( count, handles.data( ), all, timeoutInMillis );
            if ( rc < WAIT_OBJECT_0 + count )
            {
                return static_cast<size_t>( rc - WAIT_OBJECT_0 );
            }
            if ( rc >= WAIT_ABANDONED_0 && rc < WAIT_ABANDONED_0 + count )
            {
                return static_cast<size_t>( rc - WAIT_ABANDONED_0 );
            }
            if ( rc != WAIT_TIMEOUT )
            {
                const auto error = GetLastError( );
                ThrowOSError( error ? error : ERROR_GEN_FAILURE );
            }
            return std::nullopt;
        }
    public:
        /// <summary>
        /// Initializes an object that does not own a handle.
        /// </summary>
        constexpr WaitableHandle( ) noexcept
            : handle_( nullptr )
        {
        }
    protected:
        /// <summary>
        /// Takes ownership of a handle.
        /// </summary>
        /// <param name="handle">
        /// The handle, which is closed when the object is destroyed, or null.
        /// </param>
        constexpr explicit WaitableHandle( HANDLE handle ) noexcept
            : handle_( handle )
        {
        }
    public:
        WaitableHandle( const WaitableHandle& other ) = delete;

        /// <summary>
        /// Takes ownership of the handle of another object.
        /// </summary>
        /// <param name="other">
        /// The object to move from, which afterwards does not own a handle.
        /// </param>
        WaitableHandle( WaitableHandle&& other ) noexcept
            : handle_( other.handle_ )
        {
            other.handle_ = nullptr;
        }


        /// <summary>
        /// Closes the handle.
        /// </summary>
        ~WaitableHandle( ) noexcept
        {
            Close( );
        }

        WaitableHandle& operator = ( const WaitableHandle& other ) = delete;

    protected:
        /// <summary>
        /// Closes the handle and takes ownership of the handle of another object.
        /// </summary>
        /// <typeparam name="T">
        /// A type derived from WaitableHandle.
        /// </typeparam>
        /// <param name="other">
        /// The object to move from, which afterwards does not own a handle.
        /// </param>
        template<typename T>
            requires std::is_base_of_v< WaitableHandle, T>
        void TakeOwnership( T&& other )
        {
            if ( &other != this )
            {
                Close( );
                handle_ = other.handle_;
                other.handle_ = nullptr;
            }
        }
    public:
        /// <summary>
        /// Gets whether the object owns a handle.
        /// </summary>
        /// <returns>
        /// True if the object owns a handle.
        /// </returns>
        /// <remarks>
        /// The conversion is explicit, so it applies in conditions but does not let two
        /// objects be compared or used as numbers by way of bool.
        /// </remarks>
        constexpr explicit operator bool( ) const noexcept
        {
            return handle_ != nullptr;
        }

        /// <summary>
        /// Closes the handle and takes ownership of the handle of another object.
        /// </summary>
        /// <param name="other">
        /// The object to move from, which afterwards does not own a handle.
        /// </param>
        /// <returns>
        /// A reference to this object.
        /// </returns>
        WaitableHandle& operator = ( WaitableHandle&& other ) noexcept
        {
            TakeOwnership( std::move( other ) );
            return *this;
        }


        /// <summary>
        /// Closes the handle, after which the object does not own a handle.
        /// </summary>
        void Close( ) noexcept
        {
            if ( handle_ )
            {
                CloseHandle( handle_ );
                handle_ = nullptr;
            }
        }

        /// <summary>
        /// Gets the handle.
        /// </summary>
        /// <returns>
        /// The handle, which the object continues to own, or null.
        /// </returns>
        constexpr HANDLE GetHandle( ) const noexcept
        {
            return handle_;
        }
        /// <summary>
        /// Closes the current handle and takes ownership of another.
        /// </summary>
        /// <param name="value">
        /// The handle to own, or null.
        /// </param>
        void SetHandle( HANDLE value ) noexcept
        {
            if ( handle_ != value )
            {
                Close( );
                handle_ = value;
            }
        }

        /// <summary>
        /// Gives up ownership of the handle without closing it.
        /// </summary>
        /// <returns>
        /// The handle, which the caller must now close, or null.
        /// </returns>
        [[nodiscard]] HANDLE ReleaseHandle( ) noexcept
        {
            auto result = handle_;
            handle_ = nullptr;
            return result;
        }


        /// <summary>
        /// Waits until the object is signaled or a timeout elapses.
        /// </summary>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE. Zero tests the state of the
        /// object without waiting.
        /// </param>
        /// <returns>
        /// True if the object was signaled; false if the timeout elapsed.
        /// </returns>
        /// <remarks>
        /// For a mutex the function also returns true when the mutex was abandoned by a
        /// thread that exited while owning it. Use WaitEx to tell the two apart.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The wait failed, for instance because the object does not own a handle.
        /// </exception>
        bool Wait( UInt32 timeoutInMillis = INFINITE ) const
        {
            auto rc = WaitForSingleObject( handle_, timeoutInMillis );
            if ( rc == WAIT_FAILED )
            {
                ThrowLastOSError( );
            }
            return rc != WAIT_TIMEOUT;
        }
        /// <summary>
        /// Waits for the handle for a finite duration.
        /// </summary>
        /// <param name="timeout">
        /// A nonnegative duration shorter than INFINITE milliseconds.
        /// </param>
        /// <returns>
        /// True if signaled, or false on timeout.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The duration is negative or too long.
        /// </exception>
        bool Wait( const TimeSpan& timeout ) const
        {
            return Wait( Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
        }

        /// <summary>
        /// Waits until the object is signaled or a timeout elapses, and reports why the
        /// wait ended.
        /// </summary>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="alertable">
        /// True to let the wait end when an asynchronous procedure call or an I/O
        /// completion routine is queued to the thread. A waitable timer completion
        /// routine only runs while its thread is in an alertable wait.
        /// </param>
        /// <returns>
        /// The reason the wait ended.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The wait failed, for instance because the object does not own a handle.
        /// </exception>
        WaitResult WaitEx( UInt32 timeoutInMillis = INFINITE, bool alertable = false ) const
        {
            switch ( WaitForSingleObjectEx( handle_, timeoutInMillis, alertable ) )
            {
                case WAIT_OBJECT_0:
                    return WaitResult::Signaled;
                case WAIT_ABANDONED:
                    return WaitResult::Abandoned;
                case WAIT_TIMEOUT:
                    return WaitResult::Timeout;
                case WAIT_IO_COMPLETION:
                    return WaitResult::IoCompletion;
            }
            const auto error = GetLastError( );
            ThrowOSError( error ? error : ERROR_GEN_FAILURE );
            std::unreachable( );
        }

        /// <summary>
        /// Tests whether the object is signaled, without waiting.
        /// </summary>
        /// <returns>
        /// True if the object was signaled. This acquires a mutex or a semaphore count,
        /// and resets an auto-reset event.
        /// </returns>
        bool TryWait( ) const
        {
            return Wait( 0 );
        }

        /// <summary>
        /// Waits until any one of several objects is signaled.
        /// </summary>
        /// <param name="handles">
        /// Between one and MAXIMUM_WAIT_OBJECTS handles.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <returns>
        /// The index of the signaled object, the lowest if several are signaled, or no
        /// value if the timeout elapsed. An abandoned mutex counts as signaled.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The number of handles is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        static std::optional<size_t> WaitAny( std::span<const HANDLE> handles, UInt32 timeoutInMillis = INFINITE )
        {
            return WaitForMultiple( handles, false, timeoutInMillis );
        }

        /// <summary>
        /// Waits until any one of several objects is signaled.
        /// </summary>
        /// <typeparam name="HandleT">
        /// Types derived from WaitableHandle.
        /// </typeparam>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="handles">
        /// Between one and MAXIMUM_WAIT_OBJECTS objects to wait for.
        /// </param>
        /// <returns>
        /// The zero-based position of the signaled object among the arguments, the
        /// lowest if several are signaled, or no value if the timeout elapsed.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        template<typename... HandleT>
            requires ( sizeof...( HandleT ) > 0 ) && ( std::derived_from<HandleT, WaitableHandle> && ... )
        static std::optional<size_t> WaitAny( UInt32 timeoutInMillis, const HandleT&... handles )
        {
            const std::array<HANDLE, sizeof...( HandleT )> values{ handles.GetHandle( )... };
            return WaitForMultiple( values, false, timeoutInMillis );
        }

        /// <summary>
        /// Waits until all of several objects are signaled at the same time.
        /// </summary>
        /// <param name="handles">
        /// Between one and MAXIMUM_WAIT_OBJECTS handles.
        /// </param>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <returns>
        /// True if all objects were signaled; false if the timeout elapsed. The state
        /// of no object is changed unless the function returns true.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The number of handles is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        static bool WaitAll( std::span<const HANDLE> handles, UInt32 timeoutInMillis = INFINITE )
        {
            return WaitForMultiple( handles, true, timeoutInMillis ).has_value( );
        }

        /// <summary>
        /// Waits until all of several objects are signaled at the same time.
        /// </summary>
        /// <typeparam name="HandleT">
        /// Types derived from WaitableHandle.
        /// </typeparam>
        /// <param name="timeoutInMillis">
        /// The time to wait in milliseconds, or INFINITE.
        /// </param>
        /// <param name="handles">
        /// Between one and MAXIMUM_WAIT_OBJECTS objects to wait for.
        /// </param>
        /// <returns>
        /// True if all objects were signaled; false if the timeout elapsed.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        template<typename... HandleT>
            requires ( sizeof...( HandleT ) > 0 ) && ( std::derived_from<HandleT, WaitableHandle> && ... )
        static bool WaitAll( UInt32 timeoutInMillis, const HandleT&... handles )
        {
            const std::array<HANDLE, sizeof...( HandleT )> values{ handles.GetHandle( )... };
            return WaitForMultiple( values, true, timeoutInMillis ).has_value( );
        }

        /// <summary>
        /// Waits until the object is signaled, which lets the object be used with
        /// std::lock_guard and std::unique_lock.
        /// </summary>
        void lock( ) const
        {
            Wait( );
        }
        /// <summary>
        /// Tests whether the object is signaled, without waiting.
        /// </summary>
        /// <returns>
        /// True if the object was signaled.
        /// </returns>
        bool try_lock( ) const
        {
            return Wait( 0 );
        }
    };

    /// <summary>
    /// The access rights of an event object.
    /// </summary>
    enum class EventWaitHandleRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        /// <summary>
        /// Required to read the state of the event. This is EVENT_QUERY_STATE, which the
        /// Windows SDK headers do not define. GENERIC_READ grants it.
        /// </summary>
        Query = 0x0001,
        /// <summary>
        /// Required to set, reset and pulse the event.
        /// </summary>
        Modify = EVENT_MODIFY_STATE,
        /// <summary>
        /// All the access rights of an event object.
        /// </summary>
        FullControl = EVENT_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( EventWaitHandleRights, DWORD );


    /// <summary>
    /// An access mask for event objects.
    /// </summary>
    class EventWaitHandleAccessMask : public Security::AccessMaskT<EventWaitHandleAccessMask,EventWaitHandleRights>
    {
    public:
        using Base = Security::AccessMaskT<EventWaitHandleAccessMask, EventWaitHandleRights>;

        /// <summary>
        /// The rights that the generic access rights grant on an event object.
        /// </summary>
        /// <remarks>
        /// These are the rights the system grants for GENERIC_READ, GENERIC_WRITE,
        /// GENERIC_EXECUTE and GENERIC_ALL when an event is created or opened.
        /// </remarks>
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_READ | static_cast<ACCESS_MASK>( EventWaitHandleRights::Query ) ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_WRITE | EVENT_MODIFY_STATE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE ),
            static_cast<ACCESS_MASK>( EventWaitHandleRights::FullControl ) };

        /// <summary>
        /// Initializes an access mask that grants no rights.
        /// </summary>
        constexpr EventWaitHandleAccessMask( ) noexcept
        {
        }
        /// <summary>
        /// Initializes an access mask from a native mask.
        /// </summary>
        /// <param name="mask">
        /// The native access mask.
        /// </param>
        constexpr explicit EventWaitHandleAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        /// <summary>
        /// Initializes an access mask from event access rights.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant.
        /// </param>
        constexpr explicit EventWaitHandleAccessMask( EventWaitHandleRights rights ) noexcept
            : Base( rights )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( const EventWaitHandleAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask.Value(), genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( const EventWaitHandleAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( EventWaitHandleRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally EventWaitHandleAccessMask::Mapping.
        /// </param>
        explicit EventWaitHandleAccessMask( EventWaitHandleRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }


        /// <summary>
        /// Gets whether the mask grants the right to read the state of the event.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanQuery( ) const noexcept
        {
            return Check<EventWaitHandleRights::Query>( );
        }
        /// <summary>
        /// Grants or revokes the right to read the state of the event.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetQuery( bool value = true ) noexcept
        {
            SetBitFlag<EventWaitHandleRights::Query>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to set, reset and pulse the event.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanModify( ) const noexcept
        {
            return Check<EventWaitHandleRights::Modify>( );
        }
        /// <summary>
        /// Grants or revokes the right to set, reset and pulse the event.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetModify( bool value = true ) noexcept
        {
            SetBitFlag<EventWaitHandleRights::Modify>( value );
        }


    };



    /// <summary>
    /// An event object, which threads wait on until another thread signals it.
    /// </summary>
    /// <remarks>
    /// A manual-reset event stays signaled, releasing every waiting thread, until it is
    /// reset. An auto-reset event releases a single waiting thread and then resets
    /// itself. A named event can be shared between processes.
    /// </remarks>
    class EventWaitHandle : public WaitableHandle
    {
    public:
        using Base = WaitableHandle;
    private:
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool manualReset, bool initialState, EventWaitHandleRights desiredAccess, LPCWSTR name )
        {
            DWORD flags = manualReset? CREATE_EVENT_MANUAL_RESET:0;
            if ( initialState )
            {
                flags |= CREATE_EVENT_INITIAL_SET;
            }

            auto result = CreateEventExW( securityAttributes, name, flags, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool manualReset, bool initialState, EventWaitHandleRights desiredAccess, LPCSTR name )
        {
            DWORD flags = manualReset ? CREATE_EVENT_MANUAL_RESET : 0;
            if ( initialState )
            {
                flags |= CREATE_EVENT_INITIAL_SET;
            }
            auto result = CreateEventExA( securityAttributes, name, flags, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        static HANDLE Open( EventWaitHandleRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenEventW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Open( EventWaitHandleRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenEventA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        static HANDLE TryOpen( EventWaitHandleRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenEventW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }
        static HANDLE TryOpen( EventWaitHandleRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenEventA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }


        explicit EventWaitHandle( HANDLE handle ) noexcept
            : Base( handle )
        {
        }
    public:
        /// <summary>
        /// Initializes an object that does not refer to an event.
        /// </summary>
        constexpr EventWaitHandle( ) noexcept
            : Base( )
        {
        }

        /// <summary>
        /// Creates an unnamed event.
        /// </summary>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the event, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The event could not be created.
        /// </exception>
        explicit EventWaitHandle( bool manualReset, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, initialState, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
        }

        /// <summary>
        /// Creates a named event, or opens the event if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the event, or null to create an unnamed event.
        /// </param>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// event already exists.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state. Ignored if the event already
        /// exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the event, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The event could not be created or opened.
        /// </exception>
        explicit EventWaitHandle( LPCWSTR name, bool manualReset = true, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, initialState, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named event, or opens the event if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the event, or null to create an unnamed event.
        /// </param>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// event already exists.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state. Ignored if the event already
        /// exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the event, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The event could not be created or opened.
        /// </exception>
        explicit EventWaitHandle( LPCSTR name, bool manualReset = true, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, initialState, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named event, or opens the event if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the event. An empty string creates an unnamed event.
        /// </param>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// event already exists.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state. Ignored if the event already
        /// exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the event, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The event could not be created or opened.
        /// </exception>
        explicit EventWaitHandle( const WideString& name, bool manualReset = true, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, initialState, desiredAccess, name.empty()? static_cast<LPCWSTR>(nullptr):name.c_str() ) )
        {
        }
        /// <summary>
        /// Creates a named event, or opens the event if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the event. An empty string creates an unnamed event.
        /// </param>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// event already exists.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state. Ignored if the event already
        /// exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the event, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The event could not be created or opened.
        /// </exception>
        explicit EventWaitHandle( const AnsiString& name, bool manualReset = true, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, initialState, desiredAccess, name.empty( ) ? static_cast<LPCSTR>( nullptr ) : name.c_str( ) ) )
        {
        }

        /// <summary>
        /// Creates an unnamed event.
        /// </summary>
        /// <param name="manualReset">
        /// True for an event that stays signaled until it is reset; false for an event
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="initialState">
        /// True to create the event in the signaled state.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <returns>
        /// The new event.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The event could not be created.
        /// </exception>
        static EventWaitHandle New( bool manualReset = true, bool initialState = false, EventWaitHandleRights desiredAccess = EventWaitHandleRights::FullControl )
        {
            auto handle = Create( nullptr, manualReset, initialState, desiredAccess,static_cast<LPCWSTR>( nullptr ) );
            return EventWaitHandle( handle );
        }

        /// <summary>
        /// Opens an existing named event.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The event does not exist, or access was denied.
        /// </exception>
        static EventWaitHandle OpenExisting( LPCWSTR name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The event does not exist, or access was denied.
        /// </exception>
        static EventWaitHandle OpenExisting( LPCSTR name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The event does not exist, or access was denied.
        /// </exception>
        static EventWaitHandle OpenExisting( const WideString& name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str() );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The event does not exist, or access was denied.
        /// </exception>
        static EventWaitHandle OpenExisting( const AnsiString& name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return EventWaitHandle( handle );
        }

        /// <summary>
        /// Opens an existing named event, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event, or an object that does not refer to an event if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static EventWaitHandle TryOpenExisting( LPCWSTR name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event, or an object that does not refer to an event if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static EventWaitHandle TryOpenExisting( LPCSTR name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event, or an object that does not refer to an event if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static EventWaitHandle TryOpenExisting( const WideString& name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return EventWaitHandle( handle );
        }
        /// <summary>
        /// Opens an existing named event, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the event.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the event.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The event, or an object that does not refer to an event if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static EventWaitHandle TryOpenExisting( const AnsiString& name, EventWaitHandleRights desiredAccess = EventWaitHandleRights::Synchronize | EventWaitHandleRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return EventWaitHandle( handle );
        }


        /// <summary>
        /// Sets the event to the signaled state.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The state of the event could not be changed.
        /// </exception>
        void SetEvent( ) const
        {
            auto rc = ::SetEvent( GetHandle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Signals the event, releases the threads that are waiting for it, and resets
        /// it.
        /// </summary>
        /// <remarks>
        /// This is unreliable and exists for compatibility: a thread that the system has
        /// momentarily removed from its wait, for instance to run a kernel-mode
        /// asynchronous procedure call, misses the pulse. Use a condition variable
        /// instead.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The state of the event could not be changed.
        /// </exception>
        void PulseEvent( ) const
        {
            auto rc = ::PulseEvent( GetHandle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Sets the event to the signaled state.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The state of the event could not be changed.
        /// </exception>
        void Signal( ) const
        {
            SetEvent( );
        }


        /// <summary>
        /// Sets the event to the nonsignaled state.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The state of the event could not be changed.
        /// </exception>
        void ResetEvent( ) const
        {
            auto rc = ::ResetEvent( GetHandle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
            
        /// <summary>
        /// Sets the event to the nonsignaled state.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The state of the event could not be changed.
        /// </exception>
        void Reset( ) const
        {
            ResetEvent( );
        }

        /// <summary>
        /// Sets the event to the nonsignaled state. With lock, which waits for the
        /// event, this lets the event be used with std::lock_guard.
        /// </summary>
        void unlock( ) const
        {
            ResetEvent( );
        }

    };

    

    /// <summary>
    /// The access rights of a mutex object.
    /// </summary>
    enum class MutexRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        /// <summary>
        /// MUTEX_MODIFY_STATE, which the system reserves and which has the same value as
        /// the right to read the state of the mutex. GENERIC_READ grants it. Waiting
        /// for a mutex requires Synchronize; releasing it requires owning it.
        /// </summary>
        Modify = MUTEX_MODIFY_STATE,
        /// <summary>
        /// All the access rights of a mutex object.
        /// </summary>
        FullControl = MUTEX_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( MutexRights, DWORD );

    /// <summary>
    /// An access mask for mutex objects.
    /// </summary>
    class MutexAccessMask : public Security::AccessMaskT<MutexAccessMask, MutexRights>
    {
    public:
        using Base = Security::AccessMaskT<MutexAccessMask, MutexRights>;

        /// <summary>
        /// The rights that the generic access rights grant on a mutex object.
        /// </summary>
        /// <remarks>
        /// These are the rights the system grants for GENERIC_READ, GENERIC_WRITE,
        /// GENERIC_EXECUTE and GENERIC_ALL when a mutex is created or opened.
        /// </remarks>
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_READ | MUTANT_QUERY_STATE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_WRITE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE ),
            static_cast<ACCESS_MASK>( MutexRights::FullControl ) };

        /// <summary>
        /// Initializes an access mask that grants no rights.
        /// </summary>
        constexpr MutexAccessMask( ) noexcept
        {
        }
        /// <summary>
        /// Initializes an access mask from a native mask.
        /// </summary>
        /// <param name="mask">
        /// The native access mask.
        /// </param>
        constexpr explicit MutexAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        /// <summary>
        /// Initializes an access mask from mutex access rights.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant.
        /// </param>
        constexpr explicit MutexAccessMask( MutexRights rights ) noexcept
            : Base( rights )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( const MutexAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( const MutexAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( MutexRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally MutexAccessMask::Mapping.
        /// </param>
        explicit MutexAccessMask( MutexRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }


        /// <summary>
        /// Gets whether the mask grants the MutexRights::Modify right.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanModify( ) const noexcept
        {
            return Check<MutexRights::Modify>( );
        }
        /// <summary>
        /// Grants or revokes the MutexRights::Modify right.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetModify( bool value = true ) noexcept
        {
            SetBitFlag<MutexRights::Modify>( value );
        }


    };


    /// <summary>
    /// A mutex object, which only one thread at a time can own.
    /// </summary>
    /// <remarks>
    /// A thread acquires the mutex by waiting for it and gives it up with Release. The
    /// owning thread can acquire the mutex again without blocking, and must then
    /// release it once for each acquisition. A named mutex can be shared between
    /// processes. If a thread exits while it owns the mutex, the mutex is abandoned:
    /// the next wait succeeds, and WaitEx reports it as WaitResult::Abandoned.
    /// </remarks>
    class Mutex : public WaitableHandle
    {
    public:
        using Base = WaitableHandle;
    private:
    private:
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool initiallyOwned, MutexRights desiredAccess, LPCWSTR name )
        {
            auto result = CreateMutexExW( securityAttributes, name, initiallyOwned ? CREATE_MUTEX_INITIAL_OWNER : 0, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool initiallyOwned, MutexRights desiredAccess, LPCSTR name )
        {
            auto result = CreateMutexExA( securityAttributes, name, initiallyOwned ? CREATE_MUTEX_INITIAL_OWNER : 0, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        static HANDLE Open( MutexRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenMutexW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Open( MutexRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenMutexA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE TryOpen( MutexRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenMutexW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }
        static HANDLE TryOpen( MutexRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenMutexA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }

        explicit Mutex( HANDLE handle ) noexcept
            : Base( handle )
        {
        }
    public:
        /// <summary>
        /// Initializes an object that does not refer to a mutex.
        /// </summary>
        constexpr Mutex( ) noexcept
            : Base( )
        {
        }

        /// <summary>
        /// Creates an unnamed mutex.
        /// </summary>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the new mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the mutex, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mutex could not be created.
        /// </exception>
        explicit Mutex( bool initiallyOwned, MutexRights desiredAccess = MutexRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initiallyOwned, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
        }

        /// <summary>
        /// Creates a named mutex, or opens the mutex if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex, or null to create an unnamed mutex.
        /// </param>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the mutex. This only applies
        /// when the mutex is created: if it already exists the thread does not become
        /// its owner, and GetLastError returns ERROR_ALREADY_EXISTS.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the mutex, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mutex could not be created or opened.
        /// </exception>
        explicit Mutex( LPCWSTR name, bool initiallyOwned = true, MutexRights desiredAccess = MutexRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initiallyOwned, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named mutex, or opens the mutex if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex, or null to create an unnamed mutex.
        /// </param>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the mutex. This only applies
        /// when the mutex is created: if it already exists the thread does not become
        /// its owner, and GetLastError returns ERROR_ALREADY_EXISTS.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the mutex, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mutex could not be created or opened.
        /// </exception>
        explicit Mutex( LPCSTR name, bool initiallyOwned = true, MutexRights desiredAccess = MutexRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initiallyOwned, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named mutex, or opens the mutex if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex. An empty string creates an unnamed mutex.
        /// </param>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the mutex. This only applies
        /// when the mutex is created: if it already exists the thread does not become
        /// its owner, and GetLastError returns ERROR_ALREADY_EXISTS.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the mutex, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mutex could not be created or opened.
        /// </exception>
        explicit Mutex( const WideString& name, bool initiallyOwned = true, MutexRights desiredAccess = MutexRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initiallyOwned, desiredAccess, name.empty( ) ? static_cast<LPCWSTR>( nullptr ) : name.c_str( ) ) )
        {
        }
        /// <summary>
        /// Creates a named mutex, or opens the mutex if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex. An empty string creates an unnamed mutex.
        /// </param>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the mutex. This only applies
        /// when the mutex is created: if it already exists the thread does not become
        /// its owner, and GetLastError returns ERROR_ALREADY_EXISTS.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the mutex, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The mutex could not be created or opened.
        /// </exception>
        explicit Mutex( const AnsiString& name, bool initiallyOwned = true, MutexRights desiredAccess = MutexRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initiallyOwned, desiredAccess, name.empty( ) ? static_cast<LPCSTR>( nullptr ) : name.c_str( ) ) )
        {
        }

        /// <summary>
        /// Creates an unnamed mutex.
        /// </summary>
        /// <param name="initiallyOwned">
        /// True to make the calling thread the owner of the new mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <returns>
        /// The new mutex.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The mutex could not be created.
        /// </exception>
        static Mutex New( bool initiallyOwned = false, MutexRights desiredAccess = MutexRights::FullControl )
        {
            auto handle = Create( nullptr, initiallyOwned, desiredAccess, static_cast<LPCWSTR>( nullptr ) );
            return Mutex( handle );
        }

        /// <summary>
        /// Opens an existing named mutex.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The mutex does not exist, or access was denied.
        /// </exception>
        static Mutex OpenExisting( LPCWSTR name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The mutex does not exist, or access was denied.
        /// </exception>
        static Mutex OpenExisting( LPCSTR name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The mutex does not exist, or access was denied.
        /// </exception>
        static Mutex OpenExisting( const WideString& name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The mutex does not exist, or access was denied.
        /// </exception>
        static Mutex OpenExisting( const AnsiString& name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return Mutex( handle );
        }

        /// <summary>
        /// Opens an existing named mutex, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex, or an object that does not refer to a mutex if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static Mutex TryOpenExisting( LPCWSTR name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex, or an object that does not refer to a mutex if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static Mutex TryOpenExisting( LPCSTR name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex, or an object that does not refer to a mutex if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static Mutex TryOpenExisting( const WideString& name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return Mutex( handle );
        }
        /// <summary>
        /// Opens an existing named mutex, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the mutex.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the mutex.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The mutex, or an object that does not refer to a mutex if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static Mutex TryOpenExisting( const AnsiString& name, MutexRights desiredAccess = MutexRights::Synchronize | MutexRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return Mutex( handle );
        }

        /// <summary>
        /// Releases ownership of the mutex.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The calling thread does not own the mutex.
        /// </exception>
        void ReleaseMutex( ) const
        {
            auto rc = ::ReleaseMutex( GetHandle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Releases ownership of the mutex.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The calling thread does not own the mutex.
        /// </exception>
        void Release( ) const
        {
            ReleaseMutex( );
        }

        /// <summary>
        /// Releases ownership of the mutex. With lock, which waits for the mutex, this
        /// lets the mutex be used with std::lock_guard and std::unique_lock.
        /// </summary>
        void unlock( ) const
        {
            ReleaseMutex( );
        }
    };


    /// <summary>
    /// The access rights of a semaphore object.
    /// </summary>
    enum class SemaphoreRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        /// <summary>
        /// Required to read the state of the semaphore. This is SEMAPHORE_QUERY_STATE,
        /// which the Windows SDK headers do not define. GENERIC_READ grants it.
        /// </summary>
        Query = 0x0001,
        /// <summary>
        /// Required to release the semaphore.
        /// </summary>
        Modify = SEMAPHORE_MODIFY_STATE,
        /// <summary>
        /// All the access rights of a semaphore object.
        /// </summary>
        FullControl = SEMAPHORE_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( SemaphoreRights, DWORD );

    /// <summary>
    /// An access mask for semaphore objects.
    /// </summary>
    class SemaphoreAccessMask : public Security::AccessMaskT<SemaphoreAccessMask, SemaphoreRights>
    {
    public:
        using Base = Security::AccessMaskT<SemaphoreAccessMask, SemaphoreRights>;

        /// <summary>
        /// The rights that the generic access rights grant on a semaphore object.
        /// </summary>
        /// <remarks>
        /// These are the rights the system grants for GENERIC_READ, GENERIC_WRITE,
        /// GENERIC_EXECUTE and GENERIC_ALL when a semaphore is created or opened.
        /// </remarks>
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_READ | static_cast<ACCESS_MASK>( SemaphoreRights::Query ) ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_WRITE | SEMAPHORE_MODIFY_STATE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE ),
            static_cast<ACCESS_MASK>( SemaphoreRights::FullControl ) };

        /// <summary>
        /// Initializes an access mask that grants no rights.
        /// </summary>
        constexpr SemaphoreAccessMask( ) noexcept
        {
        }
        /// <summary>
        /// Initializes an access mask from a native mask.
        /// </summary>
        /// <param name="mask">
        /// The native access mask.
        /// </param>
        constexpr explicit SemaphoreAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        /// <summary>
        /// Initializes an access mask from semaphore access rights.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant.
        /// </param>
        constexpr explicit SemaphoreAccessMask( SemaphoreRights rights ) noexcept
            : Base( rights )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( const SemaphoreAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( const SemaphoreAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( SemaphoreRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally SemaphoreAccessMask::Mapping.
        /// </param>
        explicit SemaphoreAccessMask( SemaphoreRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }


        /// <summary>
        /// Gets whether the mask grants the right to read the state of the semaphore.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanQuery( ) const noexcept
        {
            return Check<SemaphoreRights::Query>( );
        }
        /// <summary>
        /// Grants or revokes the right to read the state of the semaphore.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetQuery( bool value = true ) noexcept
        {
            SetBitFlag<SemaphoreRights::Query>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to release the semaphore.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanModify( ) const noexcept
        {
            return Check<SemaphoreRights::Modify>( );
        }
        /// <summary>
        /// Grants or revokes the right to release the semaphore.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetModify( bool value = true ) noexcept
        {
            SetBitFlag<SemaphoreRights::Modify>( value );
        }


    };
        

    /// <summary>
    /// A semaphore object, which maintains a count between zero and a maximum.
    /// </summary>
    /// <remarks>
    /// The semaphore is signaled while its count is greater than zero. Each successful
    /// wait decrements the count, and Release increments it. A semaphore has no owner,
    /// so any thread can release it. A named semaphore can be shared between processes.
    /// </remarks>
    class Semaphore : public WaitableHandle
    {
    public:
        using Base = WaitableHandle;
        /// <summary>
        /// The largest maximum count a semaphore can have.
        /// </summary>
        static constexpr long MaximumCount = 0x7FFFFFFF;
    private:
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, long initialCount, long maximumCount, SemaphoreRights desiredAccess, LPCWSTR name )
        {
            auto result = CreateSemaphoreExW( securityAttributes, initialCount, maximumCount, name, 0, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, long initialCount, long maximumCount, SemaphoreRights desiredAccess, LPCSTR name )
        {
            auto result = CreateSemaphoreExA( securityAttributes, initialCount, maximumCount, name, 0, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        static HANDLE Open( SemaphoreRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenSemaphoreW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Open( SemaphoreRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenSemaphoreA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE TryOpen( SemaphoreRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenSemaphoreW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }
        static HANDLE TryOpen( SemaphoreRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenSemaphoreA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }

        explicit Semaphore( HANDLE handle ) noexcept
            : Base( handle )
        {
        }
    public:
        /// <summary>
        /// Initializes an object that does not refer to a semaphore.
        /// </summary>
        constexpr Semaphore( ) noexcept
            : Base( )
        {
        }

        /// <summary>
        /// Creates an unnamed semaphore.
        /// </summary>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the semaphore, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created.
        /// </exception>
        explicit Semaphore( long initialCount, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initialCount, maximumCount, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
        }

        /// <summary>
        /// Creates a named semaphore, or opens the semaphore if one with that name
        /// exists.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore, or null to create an unnamed semaphore.
        /// </param>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the semaphore, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created or opened.
        /// </exception>
        explicit Semaphore( LPCWSTR name, long initialCount, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initialCount, maximumCount, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named semaphore, or opens the semaphore if one with that name
        /// exists.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore, or null to create an unnamed semaphore.
        /// </param>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the semaphore, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created or opened.
        /// </exception>
        explicit Semaphore( LPCSTR name, long initialCount, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initialCount, maximumCount, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named semaphore, or opens the semaphore if one with that name
        /// exists.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore. An empty string creates an unnamed semaphore.
        /// </param>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the semaphore, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created or opened.
        /// </exception>
        explicit Semaphore( const WideString& name, long initialCount, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initialCount, maximumCount, desiredAccess, name.empty( ) ? static_cast<LPCWSTR>( nullptr ) : name.c_str( ) ) )
        {
        }
        /// <summary>
        /// Creates a named semaphore, or opens the semaphore if one with that name
        /// exists.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore. An empty string creates an unnamed semaphore.
        /// </param>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero. Ignored if the semaphore
        /// already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the semaphore, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created or opened.
        /// </exception>
        explicit Semaphore( const AnsiString& name, long initialCount, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, initialCount, maximumCount, desiredAccess, name.empty( ) ? static_cast<LPCSTR>( nullptr ) : name.c_str( ) ) )
        {
        }

        /// <summary>
        /// Creates an unnamed semaphore.
        /// </summary>
        /// <param name="initialCount">
        /// The initial count, between zero and maximumCount.
        /// </param>
        /// <param name="maximumCount">
        /// The maximum count, which must be greater than zero.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <returns>
        /// The new semaphore.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The semaphore could not be created.
        /// </exception>
        static Semaphore New( long initialCount = 0, long maximumCount = MaximumCount, SemaphoreRights desiredAccess = SemaphoreRights::FullControl )
        {
            auto handle = Create( nullptr, initialCount, maximumCount, desiredAccess, static_cast<LPCWSTR>( nullptr ) );
            return Semaphore( handle );
        }

        /// <summary>
        /// Opens an existing named semaphore.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The semaphore does not exist, or access was denied.
        /// </exception>
        static Semaphore OpenExisting( LPCWSTR name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The semaphore does not exist, or access was denied.
        /// </exception>
        static Semaphore OpenExisting( LPCSTR name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The semaphore does not exist, or access was denied.
        /// </exception>
        static Semaphore OpenExisting( const WideString& name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The semaphore does not exist, or access was denied.
        /// </exception>
        static Semaphore OpenExisting( const AnsiString& name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return Semaphore( handle );
        }

        /// <summary>
        /// Opens an existing named semaphore, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore, or an object that does not refer to a semaphore if it could
        /// not be opened. GetLastError then gives the reason.
        /// </returns>
        static Semaphore TryOpenExisting( LPCWSTR name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore, or an object that does not refer to a semaphore if it could
        /// not be opened. GetLastError then gives the reason.
        /// </returns>
        static Semaphore TryOpenExisting( LPCSTR name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore, or an object that does not refer to a semaphore if it could
        /// not be opened. GetLastError then gives the reason.
        /// </returns>
        static Semaphore TryOpenExisting( const WideString& name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return Semaphore( handle );
        }
        /// <summary>
        /// Opens an existing named semaphore, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the semaphore.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the semaphore.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The semaphore, or an object that does not refer to a semaphore if it could
        /// not be opened. GetLastError then gives the reason.
        /// </returns>
        static Semaphore TryOpenExisting( const AnsiString& name, SemaphoreRights desiredAccess = SemaphoreRights::Synchronize | SemaphoreRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return Semaphore( handle );
        }


        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long ReleaseSemaphore( long releaseCount = 1 ) const
        {
            long previousReleaseCount = 0;
            auto rc = ::ReleaseSemaphore( GetHandle( ), releaseCount, &previousReleaseCount );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return previousReleaseCount;
        }
        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long Release( long releaseCount = 1 ) const
        {
            return ReleaseSemaphore( releaseCount );
        }
        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long Signal( long releaseCount = 1 ) const
        {
            return ReleaseSemaphore( releaseCount );
        }

        /// <summary>
        /// Increases the count of the semaphore by one. With lock, which waits for the
        /// semaphore, this lets the semaphore be used with std::lock_guard.
        /// </summary>
        void unlock( ) const
        {
            ReleaseSemaphore( 1 );
        }
    };

    /// <summary>
    /// The access rights of a waitable timer object.
    /// </summary>
    enum class WaitableTimerRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        /// <summary>
        /// Required to read the state of the timer. GENERIC_READ grants it.
        /// </summary>
        Query = TIMER_QUERY_STATE,
        /// <summary>
        /// Required to set and cancel the timer.
        /// </summary>
        Modify = TIMER_MODIFY_STATE,
        /// <summary>
        /// All the access rights of a waitable timer object.
        /// </summary>
        FullControl = TIMER_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( WaitableTimerRights, DWORD );


    /// <summary>
    /// An access mask for waitable timer objects.
    /// </summary>
    class WaitableTimerAccessMask : public Security::AccessMaskT<WaitableTimerAccessMask,WaitableTimerRights>
    {
    public:
        using Base = Security::AccessMaskT<WaitableTimerAccessMask, WaitableTimerRights>;

        /// <summary>
        /// The rights that the generic access rights grant on a waitable timer object.
        /// </summary>
        /// <remarks>
        /// These are the rights the system grants for GENERIC_READ, GENERIC_WRITE,
        /// GENERIC_EXECUTE and GENERIC_ALL when a waitable timer is created or opened.
        /// </remarks>
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_READ | TIMER_QUERY_STATE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_WRITE | TIMER_MODIFY_STATE ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE ),
            static_cast<ACCESS_MASK>( WaitableTimerRights::FullControl ) };

        /// <summary>
        /// Initializes an access mask that grants no rights.
        /// </summary>
        constexpr WaitableTimerAccessMask( ) noexcept
        {
        }
        /// <summary>
        /// Initializes an access mask from a native mask.
        /// </summary>
        /// <param name="mask">
        /// The native access mask.
        /// </param>
        constexpr explicit WaitableTimerAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        /// <summary>
        /// Initializes an access mask from waitable timer access rights.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant.
        /// </param>
        constexpr explicit WaitableTimerAccessMask( WaitableTimerRights rights ) noexcept
            : Base( rights )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The native access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( const WaitableTimerAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask.Value(), genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="mask">
        /// The access mask, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( const WaitableTimerAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }

        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( WaitableTimerRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }
        /// <summary>
        /// Initializes an access mask, replacing generic rights with the rights they map
        /// to.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant, which can contain generic rights.
        /// </param>
        /// <param name="genericMapping">
        /// The mapping to apply, normally WaitableTimerAccessMask::Mapping.
        /// </param>
        explicit WaitableTimerAccessMask( WaitableTimerRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }

        /// <summary>
        /// Gets whether the mask grants the right to read the state of the timer.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanQuery( ) const noexcept
        {
            return Check<WaitableTimerRights::Query>( );
        }
        /// <summary>
        /// Grants or revokes the right to read the state of the timer.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetQuery( bool value = true ) noexcept
        {
            SetBitFlag<WaitableTimerRights::Query>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to set and cancel the timer.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanModify( ) const noexcept
        {
            return Check<WaitableTimerRights::Modify>( );
        }
        /// <summary>
        /// Grants or revokes the right to set and cancel the timer.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetModify( bool value = true ) noexcept
        {
            SetBitFlag<WaitableTimerRights::Modify>( value );
        }


    };

    /// <summary>
    /// A waitable timer object, which is signaled when its due time arrives.
    /// </summary>
    /// <remarks>
    /// A manual-reset timer stays signaled until it is set again. The alternative, a
    /// synchronization timer, resets itself after releasing a single waiting thread. A
    /// periodic timer is signaled again each time its period elapses. A named timer
    /// can be shared between processes.
    /// </remarks>
    class WaitableTimer : public WaitableHandle
    {
    public:
        using Base = WaitableHandle;
    private:
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool manualReset, bool highResolution, WaitableTimerRights desiredAccess, LPCWSTR name )
        {
            DWORD flags = manualReset ? CREATE_WAITABLE_TIMER_MANUAL_RESET : 0;
            if ( highResolution )
            {
                flags |= CREATE_WAITABLE_TIMER_HIGH_RESOLUTION;
            }

            auto result = CreateWaitableTimerExW( securityAttributes, name, flags, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Create( LPSECURITY_ATTRIBUTES securityAttributes, bool manualReset, bool highResolution, WaitableTimerRights desiredAccess, LPCSTR name )
        {
            DWORD flags = manualReset ? CREATE_WAITABLE_TIMER_MANUAL_RESET : 0;
            if ( highResolution )
            {
                flags |= CREATE_WAITABLE_TIMER_HIGH_RESOLUTION;
            }

            auto result = CreateWaitableTimerExA( securityAttributes, name, flags, static_cast<DWORD>( desiredAccess ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Open( WaitableTimerRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenWaitableTimerW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        static HANDLE Open( WaitableTimerRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenWaitableTimerA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        static HANDLE TryOpen( WaitableTimerRights desiredAccess, bool inheritHandle, LPCWSTR name )
        {
            auto result = OpenWaitableTimerW( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }
        static HANDLE TryOpen( WaitableTimerRights desiredAccess, bool inheritHandle, LPCSTR name )
        {
            auto result = OpenWaitableTimerA( static_cast<DWORD>( desiredAccess ), inheritHandle, name );
            return result;
        }

        explicit WaitableTimer( HANDLE handle ) noexcept
            : Base( handle )
        {
        }
    public:
        /// <summary>
        /// Initializes an object that does not refer to a timer.
        /// </summary>
        constexpr WaitableTimer( ) noexcept
            : Base( )
        {
        }

        /// <summary>
        /// Creates an unnamed timer, which is inactive until SetTimer is called.
        /// </summary>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer, which expires with a precision well below a
        /// millisecond at the cost of higher power use.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created.
        /// </exception>
        explicit WaitableTimer( bool manualReset, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
        }

        /// <summary>
        /// Creates an unnamed timer and sets it to expire at a point in time.
        /// </summary>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer, which expires with a precision well below a
        /// millisecond at the cost of higher power use.
        /// </param>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer is first signaled.
        /// </param>
        /// <param name="interval">
        /// The period of the timer, rounded up to whole milliseconds, or zero for a
        /// timer that is signaled once.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or set.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// The due time or the interval is out of range.
        /// </exception>
        explicit WaitableTimer( bool manualReset, bool highResolution, const DateTime& dueTime, const TimeSpan& interval = TimeSpan( ), WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
            SetTimer( dueTime, interval );
        }

        /// <summary>
        /// Creates an unnamed timer and sets it to expire after a duration.
        /// </summary>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer, which expires with a precision well below a
        /// millisecond at the cost of higher power use.
        /// </param>
        /// <param name="dueTime">
        /// The nonnegative time until the timer is first signaled.
        /// </param>
        /// <param name="interval">
        /// The period of the timer, rounded up to whole milliseconds, or zero for a
        /// timer that is signaled once.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or set.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// The due time or the interval is out of range.
        /// </exception>
        explicit WaitableTimer( bool manualReset, bool highResolution, const TimeSpan& dueTime, const TimeSpan& interval = TimeSpan( ), WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, static_cast<LPCWSTR>( nullptr ) ) )
        {
            SetTimer( dueTime, interval );
        }


        /// <summary>
        /// Creates a named timer, or opens the timer if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the timer, or null to create an unnamed timer.
        /// </param>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// timer already exists.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer. Ignored if the timer already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or opened.
        /// </exception>
        explicit WaitableTimer( LPCWSTR name, bool manualReset = true, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named timer, or opens the timer if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the timer, or null to create an unnamed timer.
        /// </param>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// timer already exists.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer. Ignored if the timer already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or opened.
        /// </exception>
        explicit WaitableTimer( LPCSTR name, bool manualReset = true, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, name ) )
        {
        }
        /// <summary>
        /// Creates a named timer, or opens the timer if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the timer. An empty string creates an unnamed timer.
        /// </param>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// timer already exists.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer. Ignored if the timer already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or opened.
        /// </exception>
        explicit WaitableTimer( const WideString& name, bool manualReset = true, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, name.empty( ) ? static_cast<LPCWSTR>( nullptr ) : name.c_str( ) ) )
        {
        }
        /// <summary>
        /// Creates a named timer, or opens the timer if one with that name exists.
        /// </summary>
        /// <param name="name">
        /// The name of the timer. An empty string creates an unnamed timer.
        /// </param>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread. Ignored if the
        /// timer already exists.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer. Ignored if the timer already exists.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="securityAttributes">
        /// The security attributes of the timer, or null for the defaults.
        /// </param>
        /// <exception cref="std::system_error">
        /// The timer could not be created or opened.
        /// </exception>
        explicit WaitableTimer( const AnsiString& name, bool manualReset = true, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl, LPSECURITY_ATTRIBUTES securityAttributes = nullptr )
            : Base( Create( securityAttributes, manualReset, highResolution, desiredAccess, name.empty( ) ? static_cast<LPCSTR>( nullptr ) : name.c_str( ) ) )
        {
        }

        /// <summary>
        /// Creates an unnamed timer, which is inactive until SetTimer is called.
        /// </summary>
        /// <param name="manualReset">
        /// True for a timer that stays signaled until it is set again; false for a timer
        /// that resets itself after releasing a single waiting thread.
        /// </param>
        /// <param name="highResolution">
        /// True for a high resolution timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <returns>
        /// The new timer.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The timer could not be created.
        /// </exception>
        static WaitableTimer New( bool manualReset = true, bool highResolution = false, WaitableTimerRights desiredAccess = WaitableTimerRights::FullControl )
        {
            auto handle = Create( nullptr, manualReset, highResolution, desiredAccess, static_cast<LPCWSTR>( nullptr ) );
            return WaitableTimer( handle );
        }

        /// <summary>
        /// Opens an existing named timer.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The timer does not exist, or access was denied.
        /// </exception>
        static WaitableTimer OpenExisting( LPCWSTR name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The timer does not exist, or access was denied.
        /// </exception>
        static WaitableTimer OpenExisting( LPCSTR name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The timer does not exist, or access was denied.
        /// </exception>
        static WaitableTimer OpenExisting( const WideString& name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The timer does not exist, or access was denied.
        /// </exception>
        static WaitableTimer OpenExisting( const AnsiString& name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = Open( desiredAccess, inheritHandle, name.c_str( ) );
            return WaitableTimer( handle );
        }

        /// <summary>
        /// Opens an existing named timer, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer, or an object that does not refer to a timer if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static WaitableTimer TryOpenExisting( LPCWSTR name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer, or an object that does not refer to a timer if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static WaitableTimer TryOpenExisting( LPCSTR name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer, or an object that does not refer to a timer if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static WaitableTimer TryOpenExisting( const WideString& name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return WaitableTimer( handle );
        }
        /// <summary>
        /// Opens an existing named timer, without throwing if that fails.
        /// </summary>
        /// <param name="name">
        /// The name of the timer.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the timer.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// The timer, or an object that does not refer to a timer if it could not be
        /// opened. GetLastError then gives the reason.
        /// </returns>
        static WaitableTimer TryOpenExisting( const AnsiString& name, WaitableTimerRights desiredAccess = WaitableTimerRights::Synchronize | WaitableTimerRights::Modify, bool inheritHandle = false )
        {
            auto handle = TryOpen( desiredAccess, inheritHandle, name.c_str( ) );
            return WaitableTimer( handle );
        }

        /// <summary>
        /// Sets the timer with a Win32 due time and period.
        /// </summary>
        /// <param name="dueTime">
        /// The due time in 100-nanosecond units. A positive value is an absolute time in
        /// UTC, in the format of a FILETIME; a negative value is relative to now.
        /// </param>
        /// <param name="interval">
        /// Period in milliseconds, not exceeding LONG_MAX; zero disables repetition.
        /// </param>
        /// <param name="completionRoutine">
        /// Optional completion routine, which is queued to the thread that set the timer
        /// as an asynchronous procedure call each time the timer expires. It runs only
        /// while that thread is in an alertable wait, such as WaitEx with alertable set.
        /// </param>
        /// <param name="argToCompletionRoutine">
        /// Argument passed to the completion routine.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The period exceeds LONG_MAX milliseconds.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( LARGE_INTEGER dueTime, DWORD interval, PTIMERAPCROUTINE completionRoutine, void* argToCompletionRoutine, bool resumeSystemIfSuspended ) const
        {
            if ( interval > static_cast<DWORD>( ( std::numeric_limits<LONG>::max )( ) ) )
            {
                throw std::out_of_range( "Timer period exceeds LONG_MAX" );
            }
            auto rc = SetWaitableTimer( GetHandle( ), &dueTime, static_cast<LONG>( interval ), completionRoutine, argToCompletionRoutine, resumeSystemIfSuspended );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Sets the timer with a Win32 due time and period.
        /// </summary>
        /// <param name="dueTime">
        /// The due time in 100-nanosecond units. A positive value is an absolute time in
        /// UTC, in the format of a FILETIME; a negative value is relative to now.
        /// </param>
        /// <param name="interval">
        /// Period in milliseconds, not exceeding LONG_MAX; zero disables repetition.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The period exceeds LONG_MAX milliseconds.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( LARGE_INTEGER dueTime, DWORD interval, bool resumeSystemIfSuspended = false ) const
        {
            SetTimer( dueTime, interval, nullptr, nullptr, resumeSystemIfSuspended );
        }

        /// <summary>
        /// Sets the timer to expire at a point in time.
        /// </summary>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer is first signaled.
        /// </param>
        /// <param name="interval">
        /// Nonnegative period, rounded up to whole milliseconds and at most LONG_MAX
        /// milliseconds; zero disables repetition.
        /// </param>
        /// <param name="completionRoutine">
        /// Optional completion routine, which runs only while the thread that set the
        /// timer is in an alertable wait.
        /// </param>
        /// <param name="argToCompletionRoutine">
        /// Argument passed to the completion routine.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The due time or the period is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( const DateTime& dueTime, const TimeSpan& interval, PTIMERAPCROUTINE completionRoutine, void* argToCompletionRoutine, bool resumeSystemIfSuspended ) const
        {
            LARGE_INTEGER fileTime;
            fileTime.QuadPart =  dueTime.ToFileTime( );
            DWORD period = Internal::FiniteMilliseconds( interval, ( std::numeric_limits<LONG>::max )( ) );
            SetTimer( fileTime, period, completionRoutine, argToCompletionRoutine, resumeSystemIfSuspended );
        }

        /// <summary>
        /// Sets the timer using a relative due time.
        /// </summary>
        /// <param name="dueTime">
        /// Nonnegative time until the timer fires.
        /// </param>
        /// <param name="interval">
        /// Nonnegative period, rounded up to whole milliseconds and at most LONG_MAX
        /// milliseconds; zero disables repetition.
        /// </param>
        /// <param name="completionRoutine">
        /// Optional completion routine, which runs only while the thread that set the
        /// timer is in an alertable wait.
        /// </param>
        /// <param name="argToCompletionRoutine">
        /// Argument passed to the completion routine.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The due time is negative, or the period is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( const TimeSpan& dueTime, const TimeSpan& interval, PTIMERAPCROUTINE completionRoutine, void* argToCompletionRoutine, bool resumeSystemIfSuspended ) const
        {
            if ( dueTime.Ticks( ) < 0 )
            {
                throw std::out_of_range( "Relative timer due time must not be negative" );
            }
            LARGE_INTEGER fileTime;
            fileTime.QuadPart = -dueTime.Ticks( );
            DWORD period = Internal::FiniteMilliseconds( interval, ( std::numeric_limits<LONG>::max )( ) );
            SetTimer( fileTime, period, completionRoutine, argToCompletionRoutine, resumeSystemIfSuspended );
        }

        /// <summary>
        /// Sets the timer to expire at a point in time.
        /// </summary>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer is first signaled.
        /// </param>
        /// <param name="interval">
        /// Nonnegative period, rounded up to whole milliseconds and at most LONG_MAX
        /// milliseconds; zero disables repetition.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The due time or the period is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( const DateTime& dueTime, const TimeSpan& interval = TimeSpan( ), bool resumeSystemIfSuspended = false ) const
        {
            SetTimer( dueTime, interval, nullptr, nullptr, resumeSystemIfSuspended );
        }

        /// <summary>
        /// Sets the timer using a relative due time.
        /// </summary>
        /// <param name="dueTime">
        /// Nonnegative time until the timer fires.
        /// </param>
        /// <param name="interval">
        /// Nonnegative period, rounded up to whole milliseconds and at most LONG_MAX
        /// milliseconds; zero disables repetition.
        /// </param>
        /// <param name="resumeSystemIfSuspended">
        /// Whether to request system resume.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The due time is negative, or the period is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be set.
        /// </exception>
        void SetTimer( const TimeSpan& dueTime, const TimeSpan& interval = TimeSpan( ), bool resumeSystemIfSuspended = false ) const
        {
            SetTimer( dueTime, interval, nullptr, nullptr, resumeSystemIfSuspended );
        }

        /// <summary>
        /// Makes the timer inactive, without changing whether it is signaled.
        /// </summary>
        /// <exception cref="std::system_error">
        /// The timer could not be canceled.
        /// </exception>
        void Cancel( ) const
        {
            auto rc = CancelWaitableTimer( GetHandle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
    };


    /// <summary>
    /// Flags that control how the callback of a timer queue timer is executed.
    /// </summary>
    enum class TimerQueueTimerFlags : DWORD
    {
        /// <summary>
        /// By default, the callback function is queued to a non-I/O worker thread.
        /// </summary>
        Default = WT_EXECUTEDEFAULT,

        /// <summary>
        /// The callback function is invoked by the timer thread itself. 
        /// This flag should be used only for short tasks or it could 
        /// affect other timer operations.
        /// <para>
        /// The callback function is queued as an APC. It should not 
        /// perform alertable wait operations.
        /// </para>
        /// </summary>
        ExecuteInTimerThread = WT_EXECUTEINTIMERTHREAD,

        /// <summary>
        /// The callback function is queued to a thread that never 
        /// terminates. It does not guarantee that the same thread 
        /// is used each time. This flag should be used only for 
        /// short tasks or it could affect other timer operations.
        /// 
        /// This flag must be set if the thread calls functions that 
        /// use APCs.
        /// </summary>
        ExecuteInPersistentThread = WT_EXECUTEINPERSISTENTTHREAD,

        /// <summary>
        /// The callback function can perform a long wait. This flag 
        /// helps the system to decide if it should create a new thread.
        /// </summary>
        ExecuteLongFunction = WT_EXECUTELONGFUNCTION,

        /// <summary>
        /// The timer will be set to the signaled state only once. 
        /// If this flag is set, the Period parameter must be zero.
        /// </summary>
        ExecuteOnlyOnce = WT_EXECUTEONLYONCE,

        /// <summary>
        /// Callback functions will use the current access token, 
        /// whether it is a process or impersonation token. If this 
        /// flag is not specified, callback functions execute only 
        /// with the process token.
        /// </summary>
        TransferImpersonation = WT_TRANSFER_IMPERSONATION

    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( TimerQueueTimerFlags, DWORD );

    class TimerQueue;
    class TimerQueueTimer;

    namespace Internal
    {
        // The callable and the arguments of a timer queue timer, which the timer
        // callback receives as its parameter.
        class TimerQueueTimerArgs
        {
        public:
            virtual ~TimerQueueTimerArgs( ) = default;
        };

        template<typename ...Types>
        class TimerQueueTimerArgsTuple : public TimerQueueTimerArgs, public std::tuple<Types...>
        {
        public:
            template<typename ...Values>
            explicit TimerQueueTimerArgsTuple( Values&& ...args )
                : std::tuple<Types...>( std::forward<Values>( args )... )
            {
            }
        };

        // A callable that a timer can invoke with its stored arguments. The
        // arguments are passed as lvalues, because a periodic timer invokes the
        // callable repeatedly and must not move from them.
        template <class Function, class... Args>
        concept TimerQueueCallable = std::is_invocable_v<std::decay_t<Function>&, std::decay_t<Args>&...> &&
            !std::is_same_v<std::remove_cvref_t<Function>, TimerQueue>;

        // The state that a timer queue shares with the timers created from it.
        //
        // Deleting the native queue deletes its timers, after which a timer must not
        // use its handles. lock_ guards handle_: a timer operation holds the lock
        // shared while it uses the handles, and closing the queue holds it
        // exclusively while it invalidates them. The lock is never held across a
        // call that blocks.
        struct TimerQueueState
        {
            SlimReaderWriterLock lock_;
            HANDLE handle_;
            // Signaled when the queue has been deleted and every callback has
            // returned. Only then can the arguments of its timers be released.
            EventWaitHandle drained_;

            TimerQueueState( )
                : handle_( nullptr ), drained_( true )
            {
                handle_ = CreateTimerQueue( );
                if ( !handle_ )
                {
                    const auto error = GetLastError( );
                    ThrowOSError( error ? error : ERROR_GEN_FAILURE );
                }
            }

            TimerQueueState( const TimerQueueState& other ) = delete;
            TimerQueueState& operator = ( const TimerQueueState& other ) = delete;

            ~TimerQueueState( )
            {
                // The queue is only still alive here if it never had an owner
                if ( handle_ )
                {
                    (void)DeleteTimerQueueEx( handle_, nullptr );
                }
            }
        };

        // Releases the arguments of a timer, and optionally signals an event, once a
        // completion event has been signaled. This is used when the caller must not
        // block until the callbacks that may be using the arguments have returned.
        class TimerQueueCleanup
        {
            PTP_WAIT wait_;

            static void __stdcall Callback( PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT ) noexcept
            {
                const std::unique_ptr<TimerQueueCleanup> self( static_cast<TimerQueueCleanup*>( context ) );
                if ( self->notify_ )
                {
                    ::SetEvent( self->notify_ );
                }
            }
        public:
            // The completion event of a single timer, when that is what is waited for
            EventWaitHandle completed_;
            // The queue whose drained event is waited for, otherwise
            std::shared_ptr<TimerQueueState> queue_;
            std::unique_ptr<TimerQueueTimerArgs> args_;
            HANDLE notify_ = nullptr;

            TimerQueueCleanup( )
                : wait_( CreateThreadpoolWait( Callback, this, nullptr ) )
            {
                if ( !wait_ )
                {
                    const auto error = GetLastError( );
                    ThrowOSError( error ? error : ERROR_GEN_FAILURE );
                }
            }

            TimerQueueCleanup( const TimerQueueCleanup& other ) = delete;
            TimerQueueCleanup& operator = ( const TimerQueueCleanup& other ) = delete;

            ~TimerQueueCleanup( )
            {
                // This is also valid inside the callback, where it runs
                CloseThreadpoolWait( wait_ );
            }

            // Hands the object over to the thread pool, which destroys it when the
            // event is signaled.
            static void Start( std::unique_ptr<TimerQueueCleanup> cleanup, HANDLE event ) noexcept
            {
                auto* released = cleanup.release( );
                SetThreadpoolWait( released->wait_, event, nullptr );
            }
        };
    }

    /// <summary>
    /// A timer created by a TimerQueue, which invokes a callable on a thread pool
    /// thread when it expires.
    /// </summary>
    /// <remarks>
    /// The object owns the timer and the copies of the callable and its arguments.
    /// Closing or destroying it cancels the timer. The copies are kept alive until
    /// every callback that may be using them has returned, including when the timer
    /// is closed without waiting and when its queue is closed first. A timer may
    /// outlive the TimerQueue object that created it. The object itself is not
    /// synchronized: do not call its members from several threads at the same time.
    /// </remarks>
    class TimerQueueTimer
    {
        friend class TimerQueue;
        using State = Internal::TimerQueueState;
        using Args = Internal::TimerQueueTimerArgs;

        std::shared_ptr<State> queue_;
        HANDLE handle_ = nullptr;
        std::unique_ptr<Args> args_;

        TimerQueueTimer( std::shared_ptr<State>&& queue, HANDLE handle, std::unique_ptr<Args>&& args ) noexcept
            : queue_( std::move( queue ) ), handle_( handle ), args_( std::move( args ) )
        {
        }

        // Deletes the native timer and releases the arguments when no callback can
        // be using them any longer. Nothing has changed if this throws.
        void Delete( bool wait )
        {
            // Everything that can fail is acquired before the timer is deleted
            EventWaitHandle completed( true );
            std::unique_ptr<Internal::TimerQueueCleanup> cleanup;
            if ( !wait )
            {
                cleanup = std::make_unique<Internal::TimerQueueCleanup>( );
            }
            bool deletedByQueue = false;
            {
                std::shared_lock lock( queue_->lock_ );
                if ( queue_->handle_ )
                {
                    // With an event the call does not block. The event is signaled
                    // when the timer is gone and its callbacks have returned.
                    if ( !DeleteTimerQueueTimer( queue_->handle_, handle_, completed.GetHandle( ) ) )
                    {
                        const auto error = GetLastError( );
                        if ( error != ERROR_IO_PENDING )
                        {
                            ThrowOSError( error ? error : ERROR_GEN_FAILURE );
                        }
                    }
                }
                else
                {
                    // The queue deleted the timer when it was closed
                    deletedByQueue = true;
                }
            }
            const HANDLE done = deletedByQueue ? queue_->drained_.GetHandle( ) : completed.GetHandle( );
            if ( wait )
            {
                if ( WaitForSingleObject( done, INFINITE ) != WAIT_OBJECT_0 )
                {
                    // Not expected. Without knowing that the callbacks have returned,
                    // the arguments cannot be released, so they are leaked.
                    (void)args_.release( );
                }
                args_.reset( );
            }
            else if ( WaitForSingleObject( done, 0 ) == WAIT_OBJECT_0 )
            {
                args_.reset( );
            }
            else
            {
                // A callback may still be running, so the arguments must outlive
                // this call
                cleanup->args_ = std::move( args_ );
                if ( deletedByQueue )
                {
                    cleanup->queue_ = queue_;
                }
                else
                {
                    cleanup->completed_ = std::move( completed );
                }
                Internal::TimerQueueCleanup::Start( std::move( cleanup ), done );
            }
            handle_ = nullptr;
            queue_.reset( );
        }
    public:
        /// <summary>
        /// Initializes an object that does not refer to a timer.
        /// </summary>
        TimerQueueTimer( ) noexcept = default;

        TimerQueueTimer( const TimerQueueTimer& other ) = delete;
        /// <summary>
        /// Takes ownership of the timer of another object.
        /// </summary>
        /// <param name="other">
        /// The object to move from, which afterwards does not refer to a timer.
        /// </param>
        TimerQueueTimer( TimerQueueTimer&& other ) noexcept
            : queue_( std::move( other.queue_ ) ), handle_( std::exchange( other.handle_, nullptr ) ), args_( std::move( other.args_ ) )
        {
        }


        /// <summary>
        /// Cancels the timer and waits for its callbacks to return.
        /// </summary>
        /// <remarks>
        /// Because it waits, the object must not be destroyed by a callback of a timer
        /// in the same queue. Call Close( false ) first to avoid the wait.
        /// </remarks>
        ~TimerQueueTimer( )
        {
            if ( handle_ )
            {
                try
                {
                    Delete( true );
                }
                catch ( ... )
                {
                    // The timer could not be deleted, so its callback can still run:
                    // leak the arguments rather than release them under it.
                    (void)args_.release( );
                }
            }
        }

        /// <summary>
        /// Cancels the timer.
        /// </summary>
        /// <param name="wait">
        /// True to wait until the callbacks of the timer have returned, after which the
        /// state they use can be destroyed. False to return at once, which is required
        /// when the call is made by a callback of a timer in the same queue; a callback
        /// that is running then completes normally.
        /// </param>
        /// <returns>
        /// True if the object referred to a timer; false if it did not.
        /// </returns>
        /// <remarks>
        /// Afterwards the object does not refer to a timer. The copies of the callable
        /// and its arguments are released when the last callback has returned, which
        /// can be after the call returns if wait is false. A waiting call made by a
        /// callback of a timer in the same queue can deadlock.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The timer could not be deleted. The object then still refers to it.
        /// </exception>
        bool Close( bool wait = true )
        {
            if ( !handle_ )
            {
                return false;
            }
            Delete( wait );
            return true;
        }

        /// <summary>
        /// Gets whether the object refers to a timer.
        /// </summary>
        /// <returns>
        /// True if the object refers to a timer that has not been closed.
        /// </returns>
        explicit operator bool( ) const noexcept
        {
            return handle_ != nullptr;
        }

        /// <summary>
        /// Changes the due time and the period of the timer.
        /// </summary>
        /// <param name="dueTimeInMillis">
        /// The time in milliseconds until the timer next expires.
        /// </param>
        /// <param name="periodInMillis">
        /// The period of the timer in milliseconds, or zero for a timer that expires
        /// once.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The object does not refer to a timer, or its queue has been closed.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be changed.
        /// </exception>
        void SetTimer(ULONG dueTimeInMillis, ULONG periodInMillis )
        {
            if ( handle_ )
            {
                std::shared_lock lock( queue_->lock_ );
                if ( queue_->handle_ )
                {
                    auto rc = ChangeTimerQueueTimer( queue_->handle_, handle_, dueTimeInMillis, periodInMillis );
                    if ( !rc )
                    {
                        ThrowLastOSError( );
                    }
                    return;
                }
            }
            ThrowNullReferenceException( L"Invalid TimerQueueTimer" );
        }

        /// <summary>
        /// Changes the due time and the period of the timer.
        /// </summary>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer next expires. A time in the past makes
        /// the timer expire at once.
        /// </param>
        /// <param name="period">
        /// The nonnegative period of the timer, rounded up to whole milliseconds, or
        /// zero for a timer that expires once.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The due time is too far in the future, or the period is out of range.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The object does not refer to a timer, or its queue has been closed.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be changed.
        /// </exception>
        void SetTimer( const DateTime& dueTime, const TimeSpan& period )
        {
            ULONG dueTimeInMillis = 0;
            if ( dueTime )
            {
                auto when = dueTime - DateTime::UtcNow( );
                if ( when.Ticks( ) > 0 )
                {
                    dueTimeInMillis = Internal::FiniteMilliseconds( when, INFINITE - 1 );
                }
            }
            ULONG periodInMillis = Internal::FiniteMilliseconds( period, ( std::numeric_limits<ULONG>::max )( ) );
            SetTimer( dueTimeInMillis, periodInMillis );
        }



        TimerQueueTimer& operator = ( const TimerQueueTimer& other ) = delete;
        /// <summary>
        /// Exchanges the timers of two objects.
        /// </summary>
        /// <param name="other">
        /// The object to exchange with. When it is a temporary, the timer this object
        /// referred to is canceled, with a wait, when the temporary is destroyed.
        /// </param>
        /// <returns>
        /// A reference to this object.
        /// </returns>
        TimerQueueTimer& operator = ( TimerQueueTimer&& other ) noexcept
        {
            if ( &other != this )
            {
                std::swap( queue_, other.queue_ );
                std::swap( handle_, other.handle_ );
                std::swap( args_, other.args_ );
            }
            return *this;
        }
    };

    /// <summary>
    /// A queue of timers whose callbacks are executed by thread pool threads.
    /// </summary>
    /// <remarks>
    /// The native queue is created when it is first needed. Closing or destroying the
    /// queue cancels all its timers; the TimerQueueTimer objects that refer to them
    /// remain valid to close and destroy afterwards, in any order. CreateTimer, Close
    /// and Value can be called from several threads at the same time.
    /// </remarks>
    class TimerQueue
    {
        using State = Internal::TimerQueueState;
        // Atomic, so that a callback can create a timer while another thread closes
        // the queue.
        std::atomic<std::shared_ptr<State>> state_;

        explicit TimerQueue( std::shared_ptr<State>&& state ) noexcept
            : state_( std::move( state ) )
        {
        }

        // Gets the state of the queue, creating the native queue on first use
        std::shared_ptr<State> Ensure( )
        {
            auto state = state_.load( );
            if ( !state )
            {
                auto created = std::make_shared<State>( );
                if ( state_.compare_exchange_strong( state, created ) )
                {
                    state = std::move( created );
                }
            }
            return state;
        }

        bool CloseQueue( bool wait, HANDLE notify )
        {
            auto state = state_.load( );
            if ( !state )
            {
                return false;
            }
            // Everything that can fail is acquired before the queue is deleted
            std::unique_ptr<Internal::TimerQueueCleanup> cleanup;
            if ( notify )
            {
                cleanup = std::make_unique<Internal::TimerQueueCleanup>( );
            }
            {
                std::unique_lock lock( state->lock_ );
                if ( !state->handle_ )
                {
                    // Another thread closed the queue first
                    return false;
                }
                // With an event the call does not block. The event is signaled when
                // the timers are gone and every callback has returned.
                if ( !DeleteTimerQueueEx( state->handle_, state->drained_.GetHandle( ) ) )
                {
                    const auto error = GetLastError( );
                    if ( error != ERROR_IO_PENDING )
                    {
                        ThrowOSError( error ? error : ERROR_GEN_FAILURE );
                    }
                }
                state->handle_ = nullptr;
                // Detach the state, so that a new queue is created if this object is
                // used again
                auto expected = state;
                state_.compare_exchange_strong( expected, nullptr );
            }
            if ( cleanup )
            {
                cleanup->queue_ = state;
                cleanup->notify_ = notify;
                Internal::TimerQueueCleanup::Start( std::move( cleanup ), state->drained_.GetHandle( ) );
            }
            if ( wait )
            {
                state->drained_.Wait( );
            }
            return true;
        }
    public:
        /// <summary>
        /// Initializes a queue whose native timer queue is created on first use.
        /// </summary>
        TimerQueue( ) noexcept = default;

        TimerQueue( const TimerQueue& other ) = delete;
        /// <summary>
        /// Takes ownership of the native timer queue of another object.
        /// </summary>
        /// <param name="other">
        /// The object to move from, which afterwards has no native timer queue.
        /// </param>
        TimerQueue( TimerQueue&& other ) noexcept
            : state_( other.state_.exchange( nullptr ) )
        {
        }


        /// <summary>
        /// Cancels all the timers of the queue and waits for their callbacks to return.
        /// </summary>
        /// <remarks>
        /// Because it waits, the queue must not be destroyed by one of its own
        /// callbacks.
        /// </remarks>
        ~TimerQueue( )
        {
            try
            {
                CloseQueue( true, nullptr );
            }
            catch ( ... )
            {
            }
        }

        /// <summary>
        /// Creates a queue whose native timer queue exists from the start.
        /// </summary>
        /// <returns>
        /// The new queue.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The native timer queue could not be created.
        /// </exception>
        static TimerQueue Create( )
        {
            return TimerQueue( std::make_shared<State>( ) );
        }


        TimerQueue& operator = ( const TimerQueue& other ) = delete;
        /// <summary>
        /// Exchanges the native timer queues of two objects.
        /// </summary>
        /// <param name="other">
        /// The object to exchange with. When it is a temporary, the queue this object
        /// owned is closed, with a wait, when the temporary is destroyed.
        /// </param>
        /// <returns>
        /// A reference to this object.
        /// </returns>
        TimerQueue& operator = ( TimerQueue&& other ) noexcept
        {
            if ( this != &other )
            {
                auto previous = state_.exchange( other.state_.exchange( nullptr ) );
                other.state_.store( std::move( previous ) );
            }
            return *this;
        }

        /// <summary>
        /// Gets the handle of the native timer queue, creating the queue if needed.
        /// </summary>
        /// <returns>
        /// The handle, which is valid until the queue is closed or destroyed.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The native timer queue could not be created.
        /// </exception>
        HANDLE Value( )
        {
            auto state = Ensure( );
            std::shared_lock lock( state->lock_ );
            return state->handle_;
        }


        /// <summary>
        /// Cancels all the timers of the queue and deletes the native timer queue.
        /// </summary>
        /// <param name="waitForAll">
        /// True to wait until every callback has returned. False to return at once,
        /// which is required when the call is made by a callback of the queue; the
        /// callbacks that are running then complete normally.
        /// </param>
        /// <returns>
        /// True if the queue had a native timer queue; false if there was nothing to
        /// close.
        /// </returns>
        /// <remarks>
        /// The TimerQueueTimer objects of the queue stay valid to close and destroy. The
        /// queue object can be used again; it then creates a new native timer queue.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The native timer queue could not be deleted.
        /// </exception>
        bool Close( bool waitForAll = true )
        {
            return CloseQueue( waitForAll, nullptr );
        }

        /// <summary>
        /// Cancels all the timers of the queue and deletes the native timer queue,
        /// signaling an event when every callback has returned.
        /// </summary>
        /// <param name="eventHandle">
        /// The event to signal, which must stay valid until it has been signaled. Null
        /// returns at once without a notification, and INVALID_HANDLE_VALUE waits for
        /// the callbacks to return.
        /// </param>
        /// <returns>
        /// True if the queue had a native timer queue; false if there was nothing to
        /// close, in which case the event is not signaled.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The native timer queue could not be deleted.
        /// </exception>
        bool Close( HANDLE eventHandle )
        {
            if ( eventHandle == INVALID_HANDLE_VALUE )
            {
                return CloseQueue( true, nullptr );
            }
            return CloseQueue( false, eventHandle );
        }

        /// <summary>
        /// Cancels all the timers of the queue and deletes the native timer queue,
        /// signaling an event when every callback has returned.
        /// </summary>
        /// <param name="eventWaitHandle">
        /// The event to signal, which must stay valid until it has been signaled.
        /// </param>
        /// <returns>
        /// True if the queue had a native timer queue; false if there was nothing to
        /// close, in which case the event is not signaled.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The native timer queue could not be deleted.
        /// </exception>
        bool Close( const EventWaitHandle& eventWaitHandle )
        {
            return Close( eventWaitHandle.GetHandle( ) );
        }

    private:
        template <class TupleType, size_t... indices>
        static void __stdcall Invoke( void* callbackArgs, BOOLEAN ) noexcept
        {
            TupleType& tuple = *static_cast<TupleType*>( callbackArgs );
            try
            {
                // The callable and its arguments are used as lvalues: a periodic timer
                // invokes them repeatedly, so they must not be moved from.
                std::invoke( std::get<indices>( tuple )... );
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

        template <class TupleType, size_t... indices>
        static constexpr auto MakeInvoke( std::index_sequence<indices...> ) noexcept
        {
            return &Invoke<TupleType, indices...>;
        }
    public:


        /// <summary>
        /// Creates a timer that invokes a callable on a thread pool thread.
        /// </summary>
        /// <typeparam name="Function">
        /// The callable type.
        /// </typeparam>
        /// <typeparam name="Args">
        /// The callable argument types.
        /// </typeparam>
        /// <param name="dueTime">
        /// The time in milliseconds until the timer first expires.
        /// </param>
        /// <param name="period">
        /// The period of the timer in milliseconds, or zero for a timer that expires
        /// once.
        /// </param>
        /// <param name="flags">
        /// Flags that control how the callback is executed.
        /// </param>
        /// <param name="function">
        /// The callable to invoke, which is copied or moved into the timer.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved into the timer. Use std::ref to pass a reference.
        /// </param>
        /// <returns>
        /// The object that owns the timer. Destroying it cancels the timer.
        /// </returns>
        /// <remarks>
        /// The stored callable is invoked with the stored arguments as lvalues each time
        /// the timer expires, so it sees the same values every time, and it must be
        /// callable that way. A periodic timer can invoke the callable on several
        /// threads at once if a call takes longer than the period. Exceptions that the
        /// callable throws are reported and do not stop the timer.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The timer could not be created, or the queue was closed during the call.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::TimerQueueCallable<Function, Args...>
        [[nodiscard]] TimerQueueTimer CreateTimer( ULONG dueTime, ULONG period, TimerQueueTimerFlags flags, Function&& function, Args&&... args )
        {
            using TupleType = Internal::TimerQueueTimerArgsTuple<std::decay_t<Function>, std::decay_t<Args>...>;
            auto decayCopied = std::make_unique<TupleType>( std::forward<Function>( function ), std::forward<Args>( args )... );
            constexpr auto invoker = MakeInvoke<TupleType>( std::make_index_sequence<1 + sizeof...( Args )>{} );
            auto state = Ensure( );
            HANDLE timerHandle = nullptr;
            {
                std::shared_lock lock( state->lock_ );
                if ( !state->handle_ )
                {
                    // The queue was closed while the timer was being created
                    ThrowOSError( ERROR_INVALID_HANDLE );
                }
                auto rc = CreateTimerQueueTimer( &timerHandle, state->handle_, invoker, decayCopied.get( ), dueTime, period, static_cast<DWORD>( flags ) );
                if ( !rc )
                {
                    const auto error = GetLastError( );
                    ThrowOSError( error ? error : ERROR_GEN_FAILURE );
                }
            }
            return TimerQueueTimer( std::move( state ), timerHandle, std::move( decayCopied ) );
        }

        /// <summary>
        /// Creates a periodic timer that first expires after one period.
        /// </summary>
        /// <typeparam name="Function">
        /// The callable type.
        /// </typeparam>
        /// <typeparam name="Args">
        /// The callable argument types.
        /// </typeparam>
        /// <param name="period">
        /// The nonnegative period, rounded up to whole milliseconds. Zero creates a
        /// timer that expires once, at once.
        /// </param>
        /// <param name="flags">
        /// Flags that control how the callback is executed.
        /// </param>
        /// <param name="function">
        /// The callable to invoke, which is copied or moved into the timer.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved into the timer. Use std::ref to pass a reference.
        /// </param>
        /// <returns>
        /// The object that owns the timer. Destroying it cancels the timer.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The period is negative or too long.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be created, or the queue was closed during the call.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::TimerQueueCallable<Function, Args...>
        [[nodiscard]] TimerQueueTimer CreateTimer( TimeSpan period, TimerQueueTimerFlags flags, Function&& function, Args&&... args )
        {
            ULONG periodInMillis = Internal::FiniteMilliseconds( period, INFINITE - 1 );
            return CreateTimer( periodInMillis, periodInMillis, flags, std::forward<Function>( function ), std::forward<Args>( args )... );
        }

        /// <summary>
        /// Creates a timer that expires once, at a point in time.
        /// </summary>
        /// <typeparam name="Function">
        /// The callable type.
        /// </typeparam>
        /// <typeparam name="Args">
        /// The callable argument types.
        /// </typeparam>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer expires. A time in the past makes the
        /// timer expire at once.
        /// </param>
        /// <param name="flags">
        /// Flags that control how the callback is executed.
        /// </param>
        /// <param name="function">
        /// The callable to invoke, which is copied or moved into the timer.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved into the timer. Use std::ref to pass a reference.
        /// </param>
        /// <returns>
        /// The object that owns the timer. Destroying it cancels the timer.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The due time is too far in the future.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be created, or the queue was closed during the call.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::TimerQueueCallable<Function, Args...>
        [[nodiscard]] TimerQueueTimer CreateTimer( DateTime dueTime, TimerQueueTimerFlags flags, Function&& function, Args&&... args )
        {
            TimeSpan timeSpan = dueTime - DateTime::UtcNow( );
            ULONG dueTimeInMillis = timeSpan.Ticks( ) > 0 ? Internal::FiniteMilliseconds( timeSpan, INFINITE - 1 ) : 0;
            return CreateTimer( dueTimeInMillis, 0, flags, std::forward<Function>( function ), std::forward<Args>( args )... );
        }

        /// <summary>
        /// Creates a periodic timer that first expires at a point in time.
        /// </summary>
        /// <typeparam name="Function">
        /// The callable type.
        /// </typeparam>
        /// <typeparam name="Args">
        /// The callable argument types.
        /// </typeparam>
        /// <param name="dueTime">
        /// The time, in UTC, at which the timer first expires. A time in the past makes
        /// the timer expire at once.
        /// </param>
        /// <param name="period">
        /// The nonnegative period, rounded up to whole milliseconds, or zero for a timer
        /// that expires once.
        /// </param>
        /// <param name="flags">
        /// Flags that control how the callback is executed.
        /// </param>
        /// <param name="function">
        /// The callable to invoke, which is copied or moved into the timer.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved into the timer. Use std::ref to pass a reference.
        /// </param>
        /// <returns>
        /// The object that owns the timer. Destroying it cancels the timer.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The due time is too far in the future, or the period is out of range.
        /// </exception>
        /// <exception cref="std::system_error">
        /// The timer could not be created, or the queue was closed during the call.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::TimerQueueCallable<Function, Args...>
        [[nodiscard]] TimerQueueTimer CreateTimer( DateTime dueTime, TimeSpan period, TimerQueueTimerFlags flags, Function&& function, Args&&... args )
        {
            TimeSpan timeSpan = dueTime - DateTime::UtcNow( );
            ULONG dueTimeInMillis = timeSpan.Ticks( ) > 0 ? Internal::FiniteMilliseconds( timeSpan, INFINITE - 1 ) : 0;
            ULONG periodInMillis = Internal::FiniteMilliseconds( period, ( std::numeric_limits<ULONG>::max )( ) );
            return CreateTimer( dueTimeInMillis, periodInMillis, flags, std::forward<Function>( function ), std::forward<Args>( args )... );
        }


    };


    /// <summary>
    /// A lock that waits by spinning in user mode instead of blocking in the kernel.
    /// </summary>
    /// <remarks>
    /// Acquiring a free spinlock is a single atomic exchange, which makes it cheaper
    /// than a critical section when the lock is held for a few instructions only. It
    /// wastes processor time when the lock is held for longer, and it is not
    /// recursive: a thread that locks it twice deadlocks. The class meets the standard
    /// Lockable requirements, so it works with std::lock_guard and std::unique_lock.
    /// </remarks>
    class Spinlock
    {
        // The largest number of pauses between two tests of the lock. The number
        // doubles after each test up to this limit, after which a waiting thread
        // gives up the rest of its time slice instead, which lets an owner that has
        // been preempted run and release the lock.
        static constexpr UInt32 MaxPauses = 64;
        std::atomic<bool> locked_;
    public:
        /// <summary>
        /// Initializes the lock in the unlocked state.
        /// </summary>
        constexpr Spinlock( ) noexcept
            : locked_( false )
        {
        }

        /// <summary>
        /// Initializes the lock.
        /// </summary>
        /// <param name="locked">
        /// True to create the lock in the locked state.
        /// </param>
        constexpr explicit Spinlock( bool locked ) noexcept
            : locked_( locked )
        {
        }


        Spinlock( const Spinlock& other ) = delete;
        Spinlock( Spinlock&& other ) = delete;
        Spinlock& operator = ( const Spinlock& other ) = delete;
        Spinlock& operator = ( Spinlock&& other ) = delete;


        /// <summary>
        /// Acquires the lock, spinning until it is available.
        /// </summary>
        /// <remarks>
        /// The lock is not fair: a thread that releases it and asks for it again often
        /// gets it before the threads that are waiting.
        /// </remarks>
        void lock( ) noexcept
        {
            UInt32 pauses = 1;
            while ( locked_.exchange( true, std::memory_order_acquire ) )
            {
                // Wait with loads rather than exchanges, and test less and less
                // often. A load leaves the cache line shared between the waiting
                // processors, where an exchange makes each of them take it
                // exclusively in turn, also away from the owner.
                do
                {
                    if ( pauses <= MaxPauses )
                    {
                        for ( UInt32 i = 0; i < pauses; ++i )
                        {
                            _mm_pause( );
                        }
                        pauses <<= 1;
                    }
                    else
                    {
                        SwitchToThread( );
                    }
                } while ( locked_.load( std::memory_order_relaxed ) );
            }
        }
        /// <summary>
        /// Acquires the lock if it is available, without waiting.
        /// </summary>
        /// <returns>
        /// True if the lock was acquired.
        /// </returns>
        bool try_lock( ) noexcept
        {
            // Test first, so that a failed attempt does not write to the cache line
            return !locked_.load( std::memory_order_relaxed ) && !locked_.exchange( true, std::memory_order_acquire );
        }
        /// <summary>
        /// Releases the lock.
        /// </summary>
        void unlock( ) noexcept
        {
            locked_.store( false, std::memory_order_release );
        }
        /// <summary>
        /// Gets whether the lock is held by some thread.
        /// </summary>
        /// <returns>
        /// True if the lock was held when it was tested. Another thread can change that
        /// at any time, so the value is only useful for diagnostics and assertions.
        /// </returns>
        bool IsLocked( ) const noexcept
        {
            return locked_.load( std::memory_order_relaxed );
        }
    };



    /// <summary>
    /// A semaphore whose waits can be interrupted by signaling an event.
    /// </summary>
    /// <remarks>
    /// Wait waits for the semaphore and for a manual-reset event at the same time.
    /// Signaling the event, for instance to shut down, makes every current and later
    /// Wait return false until the event is reset. The semaphore takes precedence:
    /// while its count is greater than zero, Wait succeeds even if the event is
    /// signaled.
    /// </remarks>
    class SemaphoreEx
    {
        Semaphore semaphore_;
        EventWaitHandle event_;
        std::array<HANDLE, 2> handles_{};
    public:
        /// <summary>
        /// Creates the semaphore and its event, which is not signaled.
        /// </summary>
        /// <param name="initialCount">
        /// The nonnegative initial count of the semaphore.
        /// </param>
        /// <exception cref="std::system_error">
        /// The semaphore or the event could not be created.
        /// </exception>
        SemaphoreEx( Int32 initialCount = 0 )
            : semaphore_( initialCount ), event_( true )
        {
            handles_[0] = semaphore_.GetHandle( );
            handles_[1] = event_.GetHandle( );
        }

        /// <summary>
        /// Gets the semaphore.
        /// </summary>
        /// <returns>
        /// The semaphore that Wait waits for.
        /// </returns>
        const Core::Semaphore& Semaphore( ) const noexcept
        {
            return semaphore_;
        }
        /// <summary>
        /// Gets the event that interrupts waits.
        /// </summary>
        /// <returns>
        /// The manual-reset event. Signal it to make Wait return false.
        /// </returns>
        const Core::EventWaitHandle& Event( ) const noexcept
        {
            return event_;
        }

        /// <summary>
        /// Decrements the count of the semaphore if it is greater than zero, without
        /// waiting.
        /// </summary>
        /// <returns>
        /// True if the count was decremented.
        /// </returns>
        bool TryWait( ) const
        {
            return semaphore_.TryWait( );
        }

        /// <summary>
        /// Waits until the count of the semaphore is greater than zero and decrements
        /// it, unless the event is signaled or a timeout elapses first.
        /// </summary>
        /// <param name="timeoutInMilliseconds">
        /// The time to wait in milliseconds, or INFINITE. Zero does not wait and ignores
        /// the event.
        /// </param>
        /// <returns>
        /// True if the count was decremented; false if the event was signaled or the
        /// timeout elapsed.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The wait failed.
        /// </exception>
        bool Wait( DWORD timeoutInMilliseconds = INFINITE ) const
        {
            bool result = false;
            if ( timeoutInMilliseconds )
            {
                auto rc = WaitForMultipleObjects( static_cast<DWORD>( handles_.size( ) ), handles_.data( ), false, timeoutInMilliseconds );
                switch ( rc )
                {
                    case WAIT_OBJECT_0:
                    {
                        result = true;
                    }
                    break;
                    case WAIT_OBJECT_0 + 1:
                    case WAIT_TIMEOUT:
                    {
                        result = false;
                    }
                    break;
                    default:
                    {
                        ThrowLastOSError( );
                    }
                }
            }
            else
            {
                return semaphore_.TryWait( );
            }
            return result;
        }

        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long ReleaseSemaphore( long releaseCount = 1 ) const
        {
            return semaphore_.ReleaseSemaphore( releaseCount );
        }
        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long Release( long releaseCount = 1 ) const
        {
            return ReleaseSemaphore( releaseCount );
        }
        /// <summary>
        /// Increases the count of the semaphore.
        /// </summary>
        /// <param name="releaseCount">
        /// The amount to add to the count, which must be greater than zero.
        /// </param>
        /// <returns>
        /// The count before it was increased.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The count would exceed the maximum count, in which case it is unchanged.
        /// </exception>
        long Signal( long releaseCount = 1 ) const
        {
            return ReleaseSemaphore( releaseCount );
        }


        /// <summary>
        /// Waits for the semaphore. The call also returns, without having acquired the
        /// semaphore, when the event is signaled.
        /// </summary>
        void lock( )
        {
            Wait( );
        }
        /// <summary>
        /// Decrements the count of the semaphore if it is greater than zero, without
        /// waiting.
        /// </summary>
        /// <returns>
        /// True if the count was decremented.
        /// </returns>
        bool try_lock( )
        {
            return TryWait( );
        }

        /// <summary>
        /// Increases the count of the semaphore by one.
        /// </summary>
        void unlock( )
        {
            Release( );
        }
    };

    namespace Internal
    {
        /// <summary>
        /// A semaphore that only enters the kernel when a thread has to block or be
        /// awakened.
        /// </summary>
        /// <remarks>
        /// <para>
        /// This is a modified version of Cameron Desrochers LightweightSemaphore.
        /// </para>
        /// <para>
        /// I have changed it to work with my Semaphore class, and converted it into 
        /// a template that takes an <c>Int32</c> argument specifying the maximum
        /// spin count. Timeout are specified in milliseconds.
        /// </para>
        /// <code>
        /// Original file comment:
        ///      Provides an efficient implementation of a semaphore
        ///      (LightweightSemaphore).
        ///      This is an extension of Jeff Preshing's sempahore implementation
        ///      (licensed under the terms of its separate zlib license) that has been
        ///      adapted and extended by Cameron Desrochers.
        /// </code>
        /// </remarks>
        template<typename SemaphoreT = Semaphore, Int32 maxSpins = 10000>
        class LightweightSemaphoreImpl
        {
        public:
            using SemaphoreType = SemaphoreT;
            static constexpr Int32 MaxSpins = maxSpins;
            static_assert( MaxSpins >= 0 );
        private:
            std::atomic<Int32> count_;
            SemaphoreType semaphore_;
        public:
            /// <summary>
            /// Creates a semaphore with the specified initial permit count.
            /// </summary>
            /// <param name="initialCount">
            /// The nonnegative initial permit count.
            /// </param>
            /// <exception cref="std::invalid_argument">
            /// The count is negative.
            /// </exception>
            LightweightSemaphoreImpl( Int32 initialCount = 0 )
                : count_( initialCount ), semaphore_( static_cast<Int32>( 0 ) )
            {
                if ( initialCount < 0 )
                {
                    throw std::invalid_argument( "Semaphore count must not be negative" );
                }
            }
            /// <summary>
            /// Gets the kernel semaphore that threads block on.
            /// </summary>
            /// <returns>
            /// The kernel semaphore. Its count is not the number of available permits.
            /// </returns>
            const SemaphoreType& Semaphore( ) const
            {
                return semaphore_;
            }
        private:
            bool WaitWithPartialSpinning( DWORD timeoutInMilliseconds = INFINITE )
            {
                Int32 oldCount;
                int spin = MaxSpins;
                while ( --spin >= 0 )
                {
                    oldCount = count_.load( std::memory_order_relaxed );
                    if ( ( oldCount > 0 ) && count_.compare_exchange_strong( oldCount, oldCount - 1, std::memory_order_acquire, std::memory_order_relaxed ) )
                    {
                        return true;
                    }
                    // Prevent the compiler from collapsing the loop.
                    std::atomic_signal_fence( std::memory_order_acquire );
                }
                oldCount = count_.fetch_sub( 1, std::memory_order_acquire );
                if ( oldCount > 0 )
                {
                    return true;
                }
                if ( timeoutInMilliseconds != 0 )
                {
                    if ( semaphore_.Wait( timeoutInMilliseconds ) )
                    {
                        return true;
                    }
                }

                // At this point, we've timed out waiting for the semaphore, but the
                // count is still decremented indicating we may still be waiting on
                // it. So we have to re-adjust the count, but only if the semaphore
                // wasn't signaled enough times for us too since then. If it was, we
                // need to release the semaphore too.
                while ( true )
                {
                    oldCount = count_.load( std::memory_order_acquire );
                    if ( oldCount >= 0 && semaphore_.Wait( 0 ) )
                    {
                        return true;
                    }
                    if ( oldCount < 0 && count_.compare_exchange_strong( oldCount, oldCount + 1, std::memory_order_relaxed, std::memory_order_relaxed ) )
                    {
                        return false;
                    }
                }
            }

            Int32 WaitManyWithPartialSpinning( Int32 max, DWORD timeoutInMilliseconds = INFINITE )
            {
                assert( max > 0 );
                Int32 oldCount;
                int spin = MaxSpins;
                while ( --spin >= 0 )
                {
                    oldCount = count_.load( std::memory_order_relaxed );
                    if ( oldCount > 0 )
                    {
                        Int32 newCount = oldCount > max ? oldCount - max : 0;
                        if ( count_.compare_exchange_strong( oldCount, newCount, std::memory_order_acquire, std::memory_order_relaxed ) )
                        {
                            return oldCount - newCount;
                        }
                    }
                    std::atomic_signal_fence( std::memory_order_acquire );
                }
                oldCount = count_.fetch_sub( 1, std::memory_order_acquire );
                if ( oldCount <= 0 )
                {
                    if ( ( timeoutInMilliseconds == 0 ) || ( timeoutInMilliseconds != 0 && !semaphore_.Wait( timeoutInMilliseconds ) ) )
                    {
                        while ( true )
                        {
                            oldCount = count_.load( std::memory_order_acquire );
                            if ( oldCount >= 0 && semaphore_.Wait( 0 ) )
                            {
                                break;
                            }
                            if ( oldCount < 0 && count_.compare_exchange_strong( oldCount, oldCount + 1, std::memory_order_relaxed, std::memory_order_relaxed ) )
                            {
                                return 0;
                            }
                        }
                    }
                }
                if ( max > 1 )
                {
                    return 1 + TryWaitMany( max - 1 );
                }
                return 1;
            }

        public:

            /// <summary>
            /// Acquires a permit if one is available, without waiting or spinning.
            /// </summary>
            /// <returns>
            /// True if a permit was acquired.
            /// </returns>
            bool TryWait( )
            {
                Int32 oldCount = count_.load( std::memory_order_relaxed );
                while ( oldCount > 0 )
                {
                    if ( count_.compare_exchange_weak( oldCount, oldCount - 1, std::memory_order_acquire, std::memory_order_relaxed ) )
                    {
                        return true;
                    }
                }
                return false;
            }

            /// <summary>
            /// Acquires a permit, waiting until one is available or a timeout elapses.
            /// </summary>
            /// <param name="timeoutInMilliseconds">
            /// The time to wait in milliseconds, or INFINITE. With zero the function
            /// spins briefly but does not block.
            /// </param>
            /// <returns>
            /// True if a permit was acquired; false if the timeout elapsed.
            /// </returns>
            bool Wait( DWORD timeoutInMilliseconds = INFINITE )
            {
                return TryWait( ) || WaitWithPartialSpinning( timeoutInMilliseconds );
            }

            /// <summary>
            /// Acquires a permit, waiting a finite duration for one to become available.
            /// </summary>
            /// <param name="timeout">
            /// A nonnegative duration shorter than INFINITE milliseconds.
            /// </param>
            /// <returns>
            /// True if a permit was acquired; false if the timeout elapsed.
            /// </returns>
            /// <exception cref="std::out_of_range">
            /// The duration is negative or too long.
            /// </exception>
            bool Wait( const TimeSpan& timeout )
            {
                return Wait( Core::Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
            }

            /// <summary>
            /// Acquires as many permits as are available, up to a maximum, without
            /// waiting.
            /// </summary>
            /// <param name="max">
            /// The nonnegative maximum number of permits to acquire.
            /// </param>
            /// <returns>
            /// The number of permits acquired, between zero and max.
            /// </returns>
            /// <exception cref="std::invalid_argument">
            /// The maximum is negative.
            /// </exception>
            Int32 TryWaitMany( Int32 max )
            {
                if ( max < 0 ) throw std::invalid_argument( "Semaphore maximum must not be negative" );
                Int32 oldCount = count_.load( std::memory_order_relaxed );
                while ( oldCount > 0 )
                {
                    Int32 newCount = oldCount > max ? oldCount - max : 0;
                    if ( count_.compare_exchange_weak( oldCount, newCount, std::memory_order_acquire, std::memory_order_relaxed ) )
                    {
                        return oldCount - newCount;
                    }
                }
                return 0;
            }

            /// <summary>
            /// Acquires at least one permit and as many more as are available, up to a
            /// maximum, waiting until one is available or a timeout elapses.
            /// </summary>
            /// <param name="max">
            /// The nonnegative maximum number of permits to acquire.
            /// </param>
            /// <param name="timeoutInMilliseconds">
            /// The time to wait for the first permit in milliseconds, or INFINITE.
            /// </param>
            /// <returns>
            /// The number of permits acquired, which is zero if the timeout elapsed or
            /// max is zero.
            /// </returns>
            /// <exception cref="std::invalid_argument">
            /// The maximum is negative.
            /// </exception>
            Int32 WaitMany( Int32 max, DWORD timeoutInMilliseconds = INFINITE )
            {
                if ( max < 0 ) throw std::invalid_argument( "Semaphore maximum must not be negative" );
                Int32 result = TryWaitMany( max );
                if ( result == 0 && max > 0 )
                {
                    result = WaitManyWithPartialSpinning( max, timeoutInMilliseconds );
                }
                return result;
            }

            /// <summary>
            /// Releases permits, waking waiting threads as needed.
            /// </summary>
            /// <param name="count">
            /// The nonnegative number of permits to release.
            /// </param>
            /// <exception cref="std::invalid_argument">
            /// The count is negative.
            /// </exception>
            /// <exception cref="std::overflow_error">
            /// The resulting count would exceed Int32 maximum.
            /// </exception>
            void Release( Int32 count = 1 )
            {
                if ( count < 0 )
                {
                    throw std::invalid_argument( "Semaphore release count must not be negative" );
                }
                Int32 oldCount = count_.load( std::memory_order_relaxed );
                do
                {
                    if ( oldCount > ( std::numeric_limits<Int32>::max )( ) - count )
                    {
                        throw std::overflow_error( "Semaphore count overflow" );
                    }
                } while ( !count_.compare_exchange_weak( oldCount, oldCount + count, std::memory_order_release, std::memory_order_relaxed ) );
                Int32 toRelease = oldCount < 0 ? static_cast<Int32>( ( std::min )( -static_cast<Int64>( oldCount ), static_cast<Int64>( count ) ) ) : 0;
                if ( toRelease > 0 )
                {
                    semaphore_.Release( toRelease );
                }
            }
            /// <summary>
            /// Releases permits, waking waiting threads as needed.
            /// </summary>
            /// <param name="count">
            /// The nonnegative number of permits to release.
            /// </param>
            /// <exception cref="std::invalid_argument">
            /// The count is negative.
            /// </exception>
            /// <exception cref="std::overflow_error">
            /// The resulting count would exceed Int32 maximum.
            /// </exception>
            void Signal( Int32 count = 1 )
            {
                Release( count );
            }


            /// <summary>
            /// Gets the number of permits that are available.
            /// </summary>
            /// <returns>
            /// The number of permits, which other threads can change at any time.
            /// </returns>
            size_t Available( ) const
            {
                Int32 count = count_.load( std::memory_order_relaxed );
                return count > 0 ? static_cast<size_t>( count ) : 0;
            }

            /// <summary>
            /// Acquires a permit, waiting until one is available.
            /// </summary>
            void lock( )
            {
                Wait( );
            }
            /// <summary>
            /// Acquires a permit if one is available, without waiting or spinning.
            /// </summary>
            /// <returns>
            /// True if a permit was acquired.
            /// </returns>
            bool try_lock( )
            {
                return TryWait( );
            }

            /// <summary>
            /// Releases one permit.
            /// </summary>
            void unlock( )
            {
                Release( );
            }
        };
    }


    /// <summary>
    /// A semaphore that only enters the kernel when a thread has to block or be
    /// awakened, which makes it much cheaper than Semaphore when it is uncontended.
    /// </summary>
    /// <remarks>
    /// A thread that finds no permit available spins for a short while before it
    /// blocks. The semaphore cannot be shared between processes.
    /// </remarks>
    class LightweightSemaphore : public Core::Internal::LightweightSemaphoreImpl<>
    {
    public:
        using Base = Core::Internal::LightweightSemaphoreImpl<>;
        /// <summary>
        /// Creates a semaphore with the specified initial permit count.
        /// </summary>
        /// <param name="initialCount">
        /// The nonnegative initial permit count.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The count is negative.
        /// </exception>
        LightweightSemaphore( Int32 initialCount = 0 )
            : Base( initialCount )
        { }
    };


    




}

#endif
