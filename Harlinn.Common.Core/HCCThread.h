#pragma once
#ifndef __HCCTHREAD_H__
#define __HCCTHREAD_H__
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
#include <HCCSync.h>
#include <algorithm>
#include <cerrno>
#include <functional>
#include <iterator>
#include <memory>
#include <span>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include <process.h>
#include <boost/container/small_vector.hpp>

namespace Harlinn::Common::Core
{
    
    /// <summary>
    /// The access rights of a thread object.
    /// </summary>
    enum class ThreadAccessRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        Terminate = THREAD_TERMINATE,
        SuspendAndResume = THREAD_SUSPEND_RESUME,
        /// <summary>
        /// Required to alert the thread. This is THREAD_ALERT, which the Windows SDK
        /// headers do not define. GENERIC_WRITE grants it.
        /// </summary>
        Alert = 0x0004,
        GetContext = THREAD_GET_CONTEXT,
        SetContext = THREAD_SET_CONTEXT,
        ReadInformation = THREAD_QUERY_INFORMATION,
        WriteInformation = THREAD_SET_INFORMATION,
        WriteThreadToken = THREAD_SET_THREAD_TOKEN,
        Impersonate = THREAD_IMPERSONATE,
        ImpersonateClient = THREAD_DIRECT_IMPERSONATION,
        WriteLimitedInformation = THREAD_SET_LIMITED_INFORMATION,
        ReadLimitedInformation = THREAD_QUERY_LIMITED_INFORMATION,
        Resume = THREAD_RESUME,
        FullControl = THREAD_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( ThreadAccessRights, DWORD );


    /// <summary>
    /// An access mask for thread objects.
    /// </summary>
    class ThreadAccessMask : public Security::AccessMaskT<ThreadAccessMask, ThreadAccessRights>
    {
    public:
        using Base = Security::AccessMaskT<ThreadAccessMask, ThreadAccessRights>;

        /// <summary>
        /// The rights that the generic access rights grant on a thread object.
        /// </summary>
        /// <remarks>
        /// These are the rights that OpenThread grants for GENERIC_READ, GENERIC_WRITE,
        /// GENERIC_EXECUTE and GENERIC_ALL on Windows 11, including the limited rights
        /// that the system grants together with their unrestricted counterparts.
        /// </remarks>
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_READ | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION | THREAD_QUERY_LIMITED_INFORMATION ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_WRITE | THREAD_TERMINATE | THREAD_SUSPEND_RESUME | static_cast<ACCESS_MASK>( ThreadAccessRights::Alert ) |
                THREAD_SET_CONTEXT | THREAD_SET_INFORMATION | THREAD_SET_LIMITED_INFORMATION | THREAD_RESUME ),
            static_cast<ACCESS_MASK>( STANDARD_RIGHTS_EXECUTE | SYNCHRONIZE | THREAD_QUERY_LIMITED_INFORMATION | THREAD_RESUME ),
            static_cast<ACCESS_MASK>( ThreadAccessRights::FullControl ) };

        /// <summary>
        /// Initializes an access mask that grants no rights.
        /// </summary>
        constexpr ThreadAccessMask( ) noexcept
        {
        }
        /// <summary>
        /// Initializes an access mask from a native mask.
        /// </summary>
        /// <param name="mask">
        /// The native access mask.
        /// </param>
        constexpr explicit ThreadAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        /// <summary>
        /// Initializes an access mask from thread access rights.
        /// </summary>
        /// <param name="rights">
        /// The rights to grant.
        /// </param>
        constexpr explicit ThreadAccessMask( ThreadAccessRights rights ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( const ThreadAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( const ThreadAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( ThreadAccessRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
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
        /// The mapping to apply, normally ThreadAccessMask::Mapping.
        /// </param>
        explicit ThreadAccessMask( ThreadAccessRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }


        /// <summary>
        /// Gets whether the mask grants the right to terminate the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanTerminate( ) const noexcept
        {
            return Check<ThreadAccessRights::Terminate>( );
        }
        /// <summary>
        /// Grants or revokes the right to terminate the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetTerminate( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::Terminate>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to suspend and resume the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanSuspendAndResume( ) const noexcept
        {
            return Check<ThreadAccessRights::SuspendAndResume>( );
        }
        /// <summary>
        /// Grants or revokes the right to suspend and resume the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetSuspendAndResume( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::SuspendAndResume>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to alert the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanAlert( ) const noexcept
        {
            return Check<ThreadAccessRights::Alert>( );
        }
        /// <summary>
        /// Grants or revokes the right to alert the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetAlert( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::Alert>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to read the context of the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanGetContext( ) const noexcept
        {
            return Check<ThreadAccessRights::GetContext>( );
        }
        /// <summary>
        /// Grants or revokes the right to read the context of the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetGetContext( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::GetContext>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to write the context of the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanSetContext( ) const noexcept
        {
            return Check<ThreadAccessRights::SetContext>( );
        }
        /// <summary>
        /// Grants or revokes the right to write the context of the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetSetContext( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::SetContext>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to read information about the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanReadInformation( ) const noexcept
        {
            return Check<ThreadAccessRights::ReadInformation>( );
        }
        /// <summary>
        /// Grants or revokes the right to read information about the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetReadInformation( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::ReadInformation>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to write information about the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanWriteInformation( ) const noexcept
        {
            return Check<ThreadAccessRights::WriteInformation>( );
        }
        /// <summary>
        /// Grants or revokes the right to write information about the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetWriteInformation( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::WriteInformation>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to set the impersonation token of the
        /// thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanWriteThreadToken( ) const noexcept
        {
            return Check<ThreadAccessRights::WriteThreadToken>( );
        }
        /// <summary>
        /// Grants or revokes the right to set the impersonation token of the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetWriteThreadToken( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::WriteThreadToken>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to use the security information of the
        /// thread without impersonating it.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanImpersonate( ) const noexcept
        {
            return Check<ThreadAccessRights::Impersonate>( );
        }
        /// <summary>
        /// Grants or revokes the right to use the security information of the thread
        /// without impersonating it.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetImpersonate( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::Impersonate>( value );
        }

        /// <summary>
        /// Gets whether the mask grants a server thread the right to impersonate a
        /// client.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanImpersonateClient( ) const noexcept
        {
            return Check<ThreadAccessRights::ImpersonateClient>( );
        }
        /// <summary>
        /// Grants or revokes the right of a server thread to impersonate a client.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetImpersonateClient( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::ImpersonateClient>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to write limited information about the
        /// thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanWriteLimitedInformation( ) const noexcept
        {
            return Check<ThreadAccessRights::WriteLimitedInformation>( );
        }
        /// <summary>
        /// Grants or revokes the right to write limited information about the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetWriteLimitedInformation( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::WriteLimitedInformation>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to read limited information about the
        /// thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanReadLimitedInformation( ) const noexcept
        {
            return Check<ThreadAccessRights::ReadLimitedInformation>( );
        }
        /// <summary>
        /// Grants or revokes the right to read limited information about the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetReadLimitedInformation( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::ReadLimitedInformation>( value );
        }

        /// <summary>
        /// Gets whether the mask grants the right to resume the thread.
        /// </summary>
        /// <returns>
        /// True if the right is granted.
        /// </returns>
        constexpr bool CanResume( ) const noexcept
        {
            return Check<ThreadAccessRights::Resume>( );
        }
        /// <summary>
        /// Grants or revokes the right to resume the thread.
        /// </summary>
        /// <param name="value">
        /// True to grant the right; false to revoke it.
        /// </param>
        constexpr void SetResume( bool value = true ) noexcept
        {
            SetBitFlag<ThreadAccessRights::Resume>( value );
        }

    };


    /// <summary>
    /// The scheduling priority of a thread relative to the priority class of its process.
    /// </summary>
    /// <remarks>
    /// BackgroundBegin and BackgroundEnd switch the calling thread into and out of
    /// background processing mode; they are valid for the calling thread only.
    /// </remarks>
    enum class ThreadPriority
    {
        Idle = THREAD_PRIORITY_IDLE,
        Lowest = THREAD_PRIORITY_LOWEST,
        BelowNormal = THREAD_PRIORITY_BELOW_NORMAL,
        Normal = THREAD_PRIORITY_NORMAL,
        AboveNormal = THREAD_PRIORITY_ABOVE_NORMAL,
        Highest = THREAD_PRIORITY_HIGHEST,
        TimeCritical = THREAD_PRIORITY_TIME_CRITICAL,
        BackgroundBegin = THREAD_MODE_BACKGROUND_BEGIN,
        BackgroundEnd = THREAD_MODE_BACKGROUND_END
    };

    /// <summary>
    /// Timing information for a thread.
    /// </summary>
    struct ThreadTimes
    {
        /// <summary>
        /// The time, in UTC, at which the thread was created.
        /// </summary>
        DateTime CreationTime;
        /// <summary>
        /// The time, in UTC, at which the thread exited; a default-constructed DateTime
        /// while it is running.
        /// </summary>
        DateTime ExitTime;
        /// <summary>
        /// The time the thread has spent executing in kernel mode.
        /// </summary>
        TimeSpan KernelTime;
        /// <summary>
        /// The time the thread has spent executing in user mode.
        /// </summary>
        TimeSpan UserTime;
    };

    /// <summary>
    /// Options that control how a Thread is created.
    /// </summary>
    struct ThreadOptions
    {
        /// <summary>
        /// The security attributes of the new thread, or null for the defaults.
        /// </summary>
        LPSECURITY_ATTRIBUTES SecurityAttributes = nullptr;
        /// <summary>
        /// The stack size in bytes, or zero to use the default of the executable.
        /// </summary>
        UInt32 StackSize = 0;
        /// <summary>
        /// True if StackSize is the size to reserve; false if it is the size to commit
        /// initially.
        /// </summary>
        bool StackSizeIsReservation = false;
        /// <summary>
        /// True to create the thread suspended; it then runs once Thread::Resume is
        /// called.
        /// </summary>
        bool CreateSuspended = false;
    };


    namespace Internal::Threads
    {
        inline WideString Description( HANDLE thread )
        {
            PWSTR data = nullptr;
            auto hr = GetThreadDescription( thread, &data );
            if ( FAILED( hr ) ) CheckHRESULT( hr );
            auto freeLocal = []( wchar_t* value ) noexcept { if ( value ) LocalFree( value ); };
            std::unique_ptr<wchar_t, decltype( freeLocal )> holder( data, freeLocal );
            return data ? WideString( data ) : WideString( );
        }

        inline void SetDescription( HANDLE thread, const wchar_t* threadDescription )
        {
            auto hr = ::SetThreadDescription( thread, threadDescription );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        inline ThreadPriority Priority( HANDLE thread )
        {
            auto priority = GetThreadPriority( thread );
            if ( priority == THREAD_PRIORITY_ERROR_RETURN )
            {
                ThrowLastOSError( );
            }
            return static_cast< ThreadPriority >( priority );
        }

        inline void SetPriority( HANDLE thread, ThreadPriority priority )
        {
            if ( !SetThreadPriority( thread, static_cast< int >( priority ) ) )
            {
                ThrowLastOSError( );
            }
        }

        inline UInt64 QueryCycleTime( HANDLE thread )
        {
            UInt64 result = 0;
            if ( !QueryThreadCycleTime( thread, &result ) )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        inline Security::Token OpenToken( HANDLE thread, Security::TokenAccessMask desiredAccess, bool useProcessSecurityContext )
        {
            HANDLE token = nullptr;
            if ( !OpenThreadToken( thread, desiredAccess.Value( ), useProcessSecurityContext, &token ) )
            {
                ThrowLastOSError( );
            }
            return Security::Token( token );
        }

        inline GROUP_AFFINITY Affinity( HANDLE thread )
        {
            GROUP_AFFINITY affinity{};
            if ( !GetThreadGroupAffinity( thread, &affinity ) )
            {
                ThrowLastOSError( );
            }
            return affinity;
        }

        inline GROUP_AFFINITY SetAffinity( HANDLE thread, const GROUP_AFFINITY& affinity )
        {
            GROUP_AFFINITY previousAffinity{};
            if ( !SetThreadGroupAffinity( thread, &affinity, &previousAffinity ) )
            {
                ThrowLastOSError( );
            }
            return previousAffinity;
        }

        inline bool HasExited( HANDLE thread )
        {
            DWORD exitCode = 0;
            if ( !GetExitCodeThread( thread, &exitCode ) )
            {
                ThrowLastOSError( );
            }
            // A thread can exit with STILL_ACTIVE as its exit code;
            // then only its wait state is conclusive
            return exitCode != STILL_ACTIVE || WaitForSingleObject( thread, 0 ) == WAIT_OBJECT_0;
        }

        constexpr Int64 ToInt64( const FILETIME& fileTime ) noexcept
        {
            return static_cast< Int64 >( ( static_cast< UInt64 >( fileTime.dwHighDateTime ) << 32 ) | fileTime.dwLowDateTime );
        }

        inline ThreadTimes Times( HANDLE thread )
        {
            FILETIME creationTime{};
            FILETIME exitTime{};
            FILETIME kernelTime{};
            FILETIME userTime{};
            if ( !GetThreadTimes( thread, &creationTime, &exitTime, &kernelTime, &userTime ) )
            {
                ThrowLastOSError( );
            }
            ThreadTimes result;
            result.CreationTime = DateTime::FromFileTime( creationTime );
            // GetThreadTimes leaves the exit time undefined until the thread has exited
            if ( HasExited( thread ) )
            {
                result.ExitTime = DateTime::FromFileTime( exitTime );
            }
            result.KernelTime = TimeSpan( ToInt64( kernelTime ) );
            result.UserTime = TimeSpan( ToInt64( userTime ) );
            return result;
        }
    }


    namespace CurrentThread
    {
        namespace Internal
        {
            struct ClientId
            {
#ifdef _WIN64
                UInt64 Process;
                UInt64 Thread;
#else
                UInt32 Process;
                UInt32 Thread;
#endif
            };
            struct ThreadEnvironmentBlock : public NT_TIB
            {
                PVOID EnvironmentPointer;
                ClientId ClientId;
            };


        }

        /// <summary>
        /// Gets the identifier of the calling thread.
        /// </summary>
        /// <returns>
        /// The thread identifier.
        /// </returns>
        inline UInt32 Id( ) noexcept
        {
            return GetCurrentThreadId( );
        }
        /// <summary>
        /// Gets a pseudo handle for the calling thread.
        /// </summary>
        /// <returns>
        /// A pseudo handle that refers to whichever thread uses it; it does not need to
        /// be closed.
        /// </returns>
        inline HANDLE Handle( ) noexcept
        {
            return GetCurrentThread( );
        }

        /// <summary>
        /// Gets the thread environment block of the calling thread.
        /// </summary>
        /// <returns>
        /// A pointer to the documented leading part of the thread environment block.
        /// </returns>
        inline CurrentThread::Internal::ThreadEnvironmentBlock* EnvironmentBlock( ) noexcept
        {
            return reinterpret_cast<CurrentThread::Internal::ThreadEnvironmentBlock*>( NtCurrentTeb( ) );
        }


        /// <summary>
        /// Gets the description assigned to the calling thread.
        /// </summary>
        /// <returns>
        /// The description, or an empty string if none has been assigned.
        /// </returns>
        inline WideString Description( )
        {
            return Core::Internal::Threads::Description( GetCurrentThread( ) );
        }
        /// <summary>
        /// Assigns a description to the calling thread, which debuggers and diagnostic
        /// tools display.
        /// </summary>
        /// <param name="threadDescription">
        /// The zero-terminated description.
        /// </param>
        inline void SetDescription( const wchar_t* threadDescription )
        {
            Core::Internal::Threads::SetDescription( GetCurrentThread( ), threadDescription );
        }

        /// <summary>
        /// Gets the priority of the calling thread.
        /// </summary>
        /// <returns>
        /// The thread priority.
        /// </returns>
        [[nodiscard]] inline ThreadPriority Priority( )
        {
            return Core::Internal::Threads::Priority( GetCurrentThread( ) );
        }

        /// <summary>
        /// Sets the priority of the calling thread.
        /// </summary>
        /// <param name="priority">
        /// The new priority.
        /// </param>
        inline void SetPriority( ThreadPriority priority )
        {
            Core::Internal::Threads::SetPriority( GetCurrentThread( ), priority );
        }

        /// <summary>
        /// Gets the processor group affinity of the calling thread.
        /// </summary>
        /// <returns>
        /// The group affinity.
        /// </returns>
        [[nodiscard]] inline GROUP_AFFINITY Affinity( )
        {
            return Core::Internal::Threads::Affinity( GetCurrentThread( ) );
        }

        /// <summary>
        /// Sets the processor group affinity of the calling thread.
        /// </summary>
        /// <param name="affinity">
        /// The processor group and the processors within it that the thread can run on.
        /// </param>
        /// <returns>
        /// The previous group affinity.
        /// </returns>
        inline GROUP_AFFINITY SetAffinity( const GROUP_AFFINITY& affinity )
        {
            return Core::Internal::Threads::SetAffinity( GetCurrentThread( ), affinity );
        }

        /// <summary>
        /// Gets the processor the calling thread is running on.
        /// </summary>
        /// <returns>
        /// The processor group and number. The thread can move to another processor at
        /// any time.
        /// </returns>
        [[nodiscard]] inline PROCESSOR_NUMBER ProcessorNumber( ) noexcept
        {
            PROCESSOR_NUMBER result{ };
            GetCurrentProcessorNumberEx( &result );
            return result;
        }

        /// <summary>
        /// Gets timing information for the calling thread.
        /// </summary>
        /// <returns>
        /// The creation time and the time spent in kernel and user mode.
        /// </returns>
        [[nodiscard]] inline ThreadTimes Times( )
        {
            return Core::Internal::Threads::Times( GetCurrentThread( ) );
        }

        /// <summary>
        /// Ends the calling thread by unwinding its stack.
        /// </summary>
        /// <param name="exitCode">
        /// The exit code of the thread.
        /// </param>
        /// <remarks>
        /// Throws ThreadExitException, which a thread started by Thread or ThreadGroup
        /// converts into its exit code after destroying the objects on its stack. The
        /// exception must be allowed to propagate out of the thread's callable.
        /// </remarks>
        [[noreturn]] inline void Exit( DWORD exitCode )
        {
            throw ThreadExitException( exitCode );
        }


#ifdef Yield
#undef Yield
#endif
        /// <summary>
        /// Causes the calling thread to yield execution to another 
        /// thread that is ready to run on the current processor. 
        /// The operating system selects the next thread to be executed.
        /// </summary>
        /// <returns>
        /// True if the operating system switched execution to another thread; otherwise
        /// false.
        /// </returns>
        inline bool Yield( ) noexcept
        {
            return SwitchToThread( ) != FALSE;
        }
        /// <summary>
        /// Causes the calling thread to yield execution to another 
        /// thread that is ready to run on the current processor. 
        /// The operating system selects the next thread to be executed.
        /// </summary>
        /// <returns>
        /// True if the operating system switched execution to another thread; otherwise
        /// false.
        /// </returns>
        inline bool yield( ) noexcept
        {
            return SwitchToThread( ) != FALSE;
        }

        /// <summary>
        /// Suspends the calling thread.
        /// </summary>
        /// <param name="milliSeconds">
        /// The time to sleep in milliseconds. Zero yields the rest of the time slice;
        /// INFINITE never returns.
        /// </param>
        inline void Sleep( DWORD milliSeconds ) noexcept
        {
            ::Sleep( milliSeconds );
        }
        /// <summary>
        /// Suspends the calling thread.
        /// </summary>
        /// <param name="milliSeconds">
        /// The time to sleep in milliseconds. Zero yields the rest of the time slice;
        /// INFINITE never returns.
        /// </param>
        inline void sleep( DWORD milliSeconds ) noexcept
        {
            ::Sleep( milliSeconds );
        }

        /// <summary>
        /// Suspends the current thread for a finite duration.
        /// </summary>
        /// <param name="period">
        /// A nonnegative interval shorter than INFINITE milliseconds; fractional
        /// milliseconds are truncated.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The interval is negative or exceeds the finite Windows timeout range.
        /// </exception>
        inline void Sleep( const TimeSpan& period )
        {
            auto ticks = period.Ticks( );
            if ( ticks < 0 || ticks / TimeSpan::TicksPerMillisecond >= INFINITE )
            {
                throw std::out_of_range( "Sleep duration is outside the finite Windows timeout range" );
            }
            ::Sleep( static_cast<DWORD>( ticks / TimeSpan::TicksPerMillisecond ) );
        }
        /// <summary>
        /// Suspends the current thread for a finite duration.
        /// </summary>
        /// <param name="period">
        /// A nonnegative interval shorter than INFINITE milliseconds; fractional
        /// milliseconds are truncated.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The interval is negative or exceeds the finite Windows timeout range.
        /// </exception>
        inline void sleep( const TimeSpan& period )
        {
            Sleep( period );
        }

        /// <summary>
        /// Gets the number of processor clock cycles the calling thread has used.
        /// </summary>
        /// <returns>
        /// The cycle count, including cycles spent in interrupt handling.
        /// </returns>
        inline UInt64 QueryCycleTime( )
        {
            return Core::Internal::Threads::QueryCycleTime( GetCurrentThread( ) );
        }

        /// <summary>
        /// Opens the impersonation token of the calling thread.
        /// </summary>
        /// <param name="desiredAccess">
        /// The access requested to the token.
        /// </param>
        /// <param name="useProcessSecurityContext">
        /// True to make the access check against the process; false to make it against
        /// the impersonated security context.
        /// </param>
        /// <returns>
        /// The impersonation token.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread is not impersonating, or access was denied.
        /// </exception>
        inline Security::Token OpenToken( Security::TokenAccessMask desiredAccess, bool useProcessSecurityContext = false )
        {
            return Core::Internal::Threads::OpenToken( GetCurrentThread( ), desiredAccess, useProcessSecurityContext );
        }

        /// <summary>
        /// Opens the impersonation token of the calling thread.
        /// </summary>
        /// <param name="desiredAccess">
        /// The access requested to the token.
        /// </param>
        /// <param name="useProcessSecurityContext">
        /// True to make the access check against the process; false to make it against
        /// the impersonated security context.
        /// </param>
        /// <returns>
        /// The impersonation token.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread is not impersonating, or access was denied.
        /// </exception>
        inline Security::Token OpenToken( Security::TokenAccessRights desiredAccess, bool useProcessSecurityContext = false )
        {
            return Core::Internal::Threads::OpenToken( GetCurrentThread( ), Security::TokenAccessMask( desiredAccess ), useProcessSecurityContext );
        }

    }




    class Thread;

    namespace Internal
    {
        // A callable and arguments that a thread can be started with. Without this
        // constraint the variadic constructors of Thread capture every argument list,
        // including a native handle and thread identifier or a null security attributes
        // pointer, and then fail to compile.
        template <class Function, class... Args>
        concept ThreadStartable = std::is_invocable_v<std::decay_t<Function>, std::decay_t<Args>...> &&
            !std::is_same_v<std::remove_cvref_t<Function>, Thread>;
    }

    /// <summary>
    /// Owns a native thread handle and provides thread operations.
    /// </summary>
    /// <remarks>
    /// Closing or destroying the handle does not stop or wait for the thread. Uncaught
    /// callable exceptions terminate the process, except ThreadExitException, which
    /// ends the thread with the exit code it carries. A callable that returns an
    /// integral or enumeration value sets the exit code of the thread; any other
    /// result is discarded and the exit code is zero.
    /// </remarks>
    class Thread : public WaitableHandle
    {
        UInt32 threadId_;
    public:
        using Base = WaitableHandle;
        using native_handle_type = HANDLE;
    private:
        template <class TupleType, size_t... indices>
        static UInt32 __stdcall Invoke( void* threadArgs ) noexcept
        {
            UInt32 result = 0;
            // Take ownership of the arguments
            const std::unique_ptr<TupleType> callableAndArgs( static_cast<TupleType*>( threadArgs ) );
            TupleType& tuple = *callableAndArgs;
            try
            {
                using ResultType = std::remove_cvref_t<decltype( std::invoke( std::move( std::get<indices>( tuple ) )... ) )>;
                if constexpr ( std::is_integral_v<ResultType> || std::is_enum_v<ResultType> )
                {
                    result = static_cast<UInt32>( std::invoke( std::move( std::get<indices>( tuple ) )... ) );
                }
                else
                {
                    std::invoke( std::move( std::get<indices>( tuple ) )... );
                }
            }
            catch ( const ThreadExitException& exitException )
            {
                result = exitException.ExitCode( );
            }
            _Cnd_do_broadcast_at_thread_exit( );
            return result;
        }

        template <class TupleType, size_t... indices>
        static constexpr auto MakeInvoke( std::index_sequence<indices...> ) noexcept
        {
            return &Invoke<TupleType, indices...>;
        }

        template <class Function, class... Args>
        void Start( const ThreadOptions& options, Function&& function, Args&&... args )
        {
            using TupleType = std::tuple<std::decay_t<Function>, std::decay_t<Args>...>;
            auto decayCopied = std::make_unique<TupleType>( std::forward<Function>( function ), std::forward<Args>( args )... );
            constexpr auto invoker = MakeInvoke<TupleType>( std::make_index_sequence<1 + sizeof...( Args )>{} );

            const UInt32 flags = ( options.CreateSuspended ? CREATE_SUSPENDED : 0u ) |
                ( options.StackSizeIsReservation ? STACK_SIZE_PARAM_IS_A_RESERVATION : 0u );
            UInt32 threadId = 0;
#pragma warning(push)
#pragma warning(disable : 5039)
            auto handle = reinterpret_cast<HANDLE>( _beginthreadex( options.SecurityAttributes, options.StackSize, invoker, decayCopied.get( ), flags, &threadId ) );
#pragma warning(pop)
            if ( !handle )
            {
                throw std::system_error( errno, std::generic_category( ), "_beginthreadex failed" );
            }
            // The new thread now owns the arguments
            (void)decayCopied.release( );
            SetHandle( handle );
            threadId_ = threadId;
        }
    public:
        /// <summary>
        /// Initializes a Thread that does not refer to a thread.
        /// </summary>
        constexpr Thread( ) noexcept
            : threadId_( 0 )
        {
        }

        /// <summary>
        /// Takes ownership of the handle of an existing thread.
        /// </summary>
        /// <param name="handle">
        /// The thread handle, which the Thread closes when it is destroyed.
        /// </param>
        /// <param name="threadId">
        /// The identifier of the thread the handle refers to.
        /// </param>
        constexpr Thread( HANDLE handle, UInt32 threadId ) noexcept
            : Base( handle ), threadId_( threadId )
        {
        }


        /// <summary>
        /// Starts a thread that invokes a callable.
        /// </summary>
        /// <typeparam name="Function">The callable type.</typeparam>
        /// <typeparam name="Args">The callable argument types.</typeparam>
        /// <param name="function">
        /// The callable to execute; it is copied or moved to the new thread.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved to the new thread. Use std::ref to pass a reference.
        /// </param>
        /// <exception cref="std::system_error">
        /// The thread could not be created.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::ThreadStartable<Function, Args...>
        explicit Thread( Function&& function, Args&&... args )
            : Base( nullptr ), threadId_( 0 )
        {
            Start( ThreadOptions{ }, std::forward<Function>( function ), std::forward<Args>( args )... );
        }

        /// <summary>
        /// Starts a thread with the specified security attributes.
        /// </summary>
        /// <typeparam name="Function">The callable type.</typeparam>
        /// <typeparam name="Args">The callable argument types.</typeparam>
        /// <param name="securityAttributes">
        /// The security attributes of the new thread, or null for the defaults.
        /// </param>
        /// <param name="function">
        /// The callable to execute; it is copied or moved to the new thread.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved to the new thread. Use std::ref to pass a reference.
        /// </param>
        /// <exception cref="std::system_error">
        /// The thread could not be created.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::ThreadStartable<Function, Args...>
        explicit Thread( LPSECURITY_ATTRIBUTES securityAttributes, Function&& function, Args&&... args )
            : Base( nullptr ), threadId_( 0 )
        {
            Start( ThreadOptions{ .SecurityAttributes = securityAttributes }, std::forward<Function>( function ), std::forward<Args>( args )... );
        }

        /// <summary>
        /// Starts a thread with the specified creation options.
        /// </summary>
        /// <typeparam name="Function">The callable type.</typeparam>
        /// <typeparam name="Args">The callable argument types.</typeparam>
        /// <param name="options">
        /// The stack size, security attributes and initial state of the new thread.
        /// </param>
        /// <param name="function">
        /// The callable to execute; it is copied or moved to the new thread.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved to the new thread. Use std::ref to pass a reference.
        /// </param>
        /// <remarks>
        /// A thread created suspended does not invoke the callable until Resume is
        /// called.
        /// If it is never resumed, the copies of the callable and its arguments are not
        /// released.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The thread could not be created.
        /// </exception>
        template <class Function, class... Args>
            requires Internal::ThreadStartable<Function, Args...>
        explicit Thread( const ThreadOptions& options, Function&& function, Args&&... args )
            : Base( nullptr ), threadId_( 0 )
        {
            Start( options, std::forward<Function>( function ), std::forward<Args>( args )... );
        }

        Thread( const Thread& other ) = delete;
        /// <summary>
        /// Takes ownership of the thread handle of another Thread.
        /// </summary>
        /// <param name="other">
        /// The Thread to move from; afterwards it does not refer to a thread.
        /// </param>
        Thread( Thread&& other ) noexcept
            : Base( other.ReleaseHandle() ), threadId_( other.threadId_ )
        {
            other.threadId_ = 0;
        }


        Thread& operator = ( const Thread& other ) = delete;
        /// <summary>
        /// Closes the current handle and takes ownership of the thread handle of another
        /// Thread.
        /// </summary>
        /// <param name="other">
        /// The Thread to move from; afterwards it does not refer to a thread.
        /// </param>
        /// <returns>
        /// A reference to this Thread.
        /// </returns>
        /// <remarks>
        /// The thread previously referred to keeps running.
        /// </remarks>
        Thread& operator = ( Thread&& other ) noexcept
        {
            if ( this != &other )
            {
                TakeOwnership( std::move( other ) );
                threadId_ = other.threadId_;
                other.threadId_ = 0;
            }
            return *this;
        }

        /// <summary>
        /// Closes the thread handle without stopping or waiting for the thread.
        /// </summary>
        /// <remarks>
        /// Afterwards the Thread does not refer to a thread and Id returns zero.
        /// </remarks>
        void Close( ) noexcept
        {
            Base::Close( );
            threadId_ = 0;
        }

        /// <summary>
        /// Closes the thread handle without stopping or waiting for the thread.
        /// </summary>
        /// <remarks>
        /// Unlike std::thread::detach this does nothing if the Thread does not refer to a
        /// thread.
        /// </remarks>
        void detach( ) noexcept
        {
            Close( );
        }

        /// <summary>
        /// Exchanges the threads referred to by two Thread objects.
        /// </summary>
        /// <param name="other">
        /// The Thread to exchange with.
        /// </param>
        void swap( Thread& other ) noexcept
        {
            auto handle = ReleaseHandle( );
            SetHandle( other.ReleaseHandle( ) );
            other.SetHandle( handle );
            std::swap( threadId_, other.threadId_ );
        }

        /// <summary>
        /// Exchanges the threads referred to by two Thread objects.
        /// </summary>
        /// <param name="first">
        /// The first Thread.
        /// </param>
        /// <param name="second">
        /// The second Thread.
        /// </param>
        friend void swap( Thread& first, Thread& second ) noexcept
        {
            first.swap( second );
        }

        /// <summary>
        /// Gets whether the Thread refers to a thread other than the calling thread.
        /// </summary>
        /// <returns>
        /// True if join can be called without throwing a deadlock error.
        /// </returns>
        /// <remarks>
        /// Unlike std::thread, a Thread remains joinable after join because join does not
        /// close the handle.
        /// </remarks>
        bool joinable( ) const noexcept
        {
            return GetHandle() && threadId_ != CurrentThread::Id( );
        }

        /// <summary>
        /// Waits for the thread to exit without closing its handle.
        /// </summary>
        /// <remarks>
        /// The handle remains valid for exit-code queries and repeated waits. Joining the
        /// calling thread throws.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The Thread refers to the calling thread, or does not refer to a thread.
        /// </exception>
        void join( ) const
        {
            if ( GetHandle( ) && threadId_ == CurrentThread::Id( ) && !Wait( 0 ) )
            {
                throw std::system_error( std::make_error_code( std::errc::resource_deadlock_would_occur ) );
            }
            Wait( );
        }

        /// <summary>
        /// Gets the identifier of the thread.
        /// </summary>
        /// <returns>
        /// The thread identifier, or zero if the Thread does not refer to a thread.
        /// </returns>
        constexpr UInt32 get_id( ) const noexcept
        {
            return threadId_;
        }
        /// <summary>
        /// Gets the identifier of the thread.
        /// </summary>
        /// <returns>
        /// The thread identifier, or zero if the Thread does not refer to a thread.
        /// </returns>
        constexpr UInt32 Id( ) const noexcept
        {
            return threadId_;
        }

        /// <summary>
        /// Gets the native thread handle.
        /// </summary>
        /// <returns>
        /// The handle, which the Thread continues to own, or null.
        /// </returns>
        constexpr native_handle_type native_handle( ) const noexcept
        {
            return GetHandle( );
        }

        /// <summary>
        /// Gets the identifier of the process the thread belongs to.
        /// </summary>
        /// <returns>
        /// The process identifier.
        /// </returns>
        [[nodiscard]] UInt32 ProcessId( ) const
        {
            auto result = GetProcessIdOfThread( GetHandle( ) );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        /// <summary>
        /// Opens an existing thread.
        /// </summary>
        /// <param name="threadId">
        /// The identifier of the thread to open.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the thread. Waiting requires
        /// ThreadAccessRights::Synchronize.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// A Thread that owns the opened handle.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread does not exist, or access was denied.
        /// </exception>
        [[nodiscard]] static Thread Open( UInt32 threadId, ThreadAccessMask desiredAccess, bool inheritHandle = false )
        {
            auto handle = OpenThread( desiredAccess.Value( ), inheritHandle, threadId );
            if ( !handle )
            {
                ThrowLastOSError( );
            }
            return Thread( handle, threadId );
        }

        /// <summary>
        /// Opens an existing thread.
        /// </summary>
        /// <param name="threadId">
        /// The identifier of the thread to open.
        /// </param>
        /// <param name="desiredAccess">
        /// The access requested to the thread. Waiting requires
        /// ThreadAccessRights::Synchronize.
        /// </param>
        /// <param name="inheritHandle">
        /// True if processes created by this process inherit the handle.
        /// </param>
        /// <returns>
        /// A Thread that owns the opened handle.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread does not exist, or access was denied.
        /// </exception>
        [[nodiscard]] static Thread Open( UInt32 threadId, ThreadAccessRights desiredAccess, bool inheritHandle = false )
        {
            return Open( threadId, ThreadAccessMask( desiredAccess ), inheritHandle );
        }

        /// <summary>
        /// Ends the calling thread by unwinding its stack.
        /// </summary>
        /// <param name="exitCode">
        /// The exit code of the thread.
        /// </param>
        /// <remarks>
        /// This always applies to the calling thread, never to the thread a Thread
        /// object refers to; see CurrentThread::Exit.
        /// </remarks>
        [[noreturn]] static void Exit( DWORD exitCode )
        {
            CurrentThread::Exit( exitCode );
        }

        /// <summary>
        /// Attaches or detaches the input processing mechanism of the argument thread 
        /// to that this thread.
        /// </summary>
        /// <remarks>
        /// The AttachInput function lets a thread can share its input states (such as 
        /// keyboard states and the current focus window) with another thread. Keyboard 
        /// and mouse events received by both threads are processed in the order they 
        /// were received until the threads are detached by calling AttachInput a second 
        /// time and specifying false for the attach parameter.
        /// 
        /// The function fails if either of the specified threads does not have a message 
        /// queue. The system creates a thread's message queue when the thread makes its 
        /// first call to one of the USER or GDI functions. The function also fails if a 
        /// journal record hook is installed. Journal record hooks attach all input 
        /// queues together.
        /// 
        /// Note that key state, which can be ascertained by calls to the GetKeyState 
        /// or GetKeyboardState function, is reset after a call to this function. You
        /// cannot
        /// attach a thread to a thread in another desktop.
        /// </remarks>
        /// <param name="attachFrom">
        /// The thread to be attached to this thread. The thread to be attached cannot be
        /// a system thread
        /// </param>
        /// <param name="attach">
        /// If this parameter is true, the threads are attached. If the parameter is
        /// false, the threads are detached.
        /// </param>
        void AttachInput( const Thread& attachFrom, bool attach = true ) const
        {
            auto rc = AttachThreadInput( attachFrom.Id( ), Id( ), attach );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// The exit code GetExitCodeThread reports for a thread that has not exited. A
        /// thread can also exit with this value, so use IsStillActive to test for exit.
        /// </summary>
        static constexpr DWORD StillActive = STILL_ACTIVE;

        /// <summary>
        /// Retrieves the termination status of the specified thread
        /// </summary>
        /// <returns>
        /// The thread termination status
        /// </returns>
        DWORD ExitCode( ) const
        {
            DWORD exitCode = 0;
            auto rc = GetExitCodeThread( GetHandle(), &exitCode );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return exitCode;
        }

        /// <summary>
        /// Check if the thread is still active
        /// </summary>
        /// <returns>
        /// True if the thread is still active
        /// </returns>
        /// <remarks>
        /// A thread that exited with StillActive as its exit code is reported as exited,
        /// provided the handle has ThreadAccessRights::Synchronize access.
        /// </remarks>
        bool IsStillActive( ) const
        {
            return !Core::Internal::Threads::HasExited( GetHandle( ) );
        }

        /// <summary>
        /// Gets timing information for the thread.
        /// </summary>
        /// <returns>
        /// The creation and exit times and the time spent in kernel and user mode.
        /// </returns>
        [[nodiscard]] ThreadTimes Times( ) const
        {
            return Core::Internal::Threads::Times( GetHandle( ) );
        }

        /// <summary>
        /// Gets the description assigned to the thread.
        /// </summary>
        /// <returns>
        /// The description, or an empty string if none has been assigned.
        /// </returns>
        [[nodiscard]] WideString Description( ) const
        {
            return Core::Internal::Threads::Description( GetHandle( ) );
        }
        /// <summary>
        /// Assigns a description to the thread, which debuggers and diagnostic tools
        /// display.
        /// </summary>
        /// <param name="threadDescription">
        /// The zero-terminated description.
        /// </param>
        void SetDescription( const wchar_t* threadDescription ) const
        {
            Core::Internal::Threads::SetDescription( GetHandle( ), threadDescription );
        }

        /// <summary>
        /// Retrieves the processor group affinity of the thread
        /// </summary>
        /// <returns>
        /// The group affinity of the thread
        /// </returns>
        [[nodiscard]] GROUP_AFFINITY Affinity( ) const
        {
            return Core::Internal::Threads::Affinity( GetHandle( ) );
        }

        /// <summary>
        /// Sets the processor group affinity for the specified thread
        /// </summary>
        /// <param name="affinity">
        /// The GROUP_AFFINITY structure that specifies the processor group affinity to be
        /// used for the thread
        /// </param>
        /// <returns>
        /// The thread's previous group affinity
        /// </returns>
        GROUP_AFFINITY SetAffinity( const GROUP_AFFINITY& affinity ) const
        {
            return Core::Internal::Threads::SetAffinity( GetHandle( ), affinity );
        }

        /// <summary>
        /// Retrieves the processor number of the ideal processor for the specified
        /// thread.
        /// </summary>
        /// <returns>
        /// PROCESSOR_NUMBER structure with number of the ideal processor
        /// </returns>
        [[nodiscard]] PROCESSOR_NUMBER IdealProcessor( ) const
        {
            PROCESSOR_NUMBER result{ };
            auto rc = GetThreadIdealProcessorEx( GetHandle( ), &result );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        /// <summary>
        /// Sets the ideal processor for the specified thread
        /// </summary>
        /// <param name="processorNumber">
        /// The PROCESSOR_NUMBER structure that specifies the processor number of the
        /// desired ideal processor.
        /// </param>
        /// <returns>
        /// The previous ideal processor
        /// </returns>
        PROCESSOR_NUMBER SetIdealProcessor(const PROCESSOR_NUMBER& processorNumber ) const
        {
            PROCESSOR_NUMBER result{ };
            auto rc = SetThreadIdealProcessorEx( GetHandle( ), const_cast<PROCESSOR_NUMBER*>(&processorNumber), &result );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        /// <summary>
        /// Gets the memory priority of the thread.
        /// </summary>
        /// <param name="memoryPriorityInformation">
        /// Receives the memory priority.
        /// </param>
        void GetInformation( MEMORY_PRIORITY_INFORMATION& memoryPriorityInformation ) const
        {
            auto rc = GetThreadInformation( GetHandle(), ThreadMemoryPriority, &memoryPriorityInformation, sizeof( MEMORY_PRIORITY_INFORMATION ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Sets the memory priority of the thread.
        /// </summary>
        /// <param name="memoryPriorityInformation">
        /// The new memory priority.
        /// </param>
        void SetInformation( const MEMORY_PRIORITY_INFORMATION& memoryPriorityInformation ) const
        {
            auto rc = SetThreadInformation( GetHandle( ), ThreadMemoryPriority, const_cast<MEMORY_PRIORITY_INFORMATION*>(&memoryPriorityInformation), sizeof( MEMORY_PRIORITY_INFORMATION ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Gets the power throttling state of the thread.
        /// </summary>
        /// <param name="threadPowerThrottlingState">
        /// Receives the state. Its Version member must be set to
        /// THREAD_POWER_THROTTLING_CURRENT_VERSION before the call.
        /// </param>
        void GetInformation( THREAD_POWER_THROTTLING_STATE& threadPowerThrottlingState ) const
        {
            auto rc = GetThreadInformation( GetHandle( ), ThreadPowerThrottling, &threadPowerThrottlingState, sizeof( THREAD_POWER_THROTTLING_STATE ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Sets the power throttling state of the thread.
        /// </summary>
        /// <param name="threadPowerThrottlingState">
        /// The new power throttling state.
        /// </param>
        void SetInformation( const THREAD_POWER_THROTTLING_STATE& threadPowerThrottlingState ) const
        {
            auto rc = SetThreadInformation( GetHandle( ), ThreadPowerThrottling, const_cast<THREAD_POWER_THROTTLING_STATE*>(&threadPowerThrottlingState), sizeof( THREAD_POWER_THROTTLING_STATE ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Determines whether the thread has any pending I/O requests 
        /// </summary>
        /// <returns>
        /// True if the thread has one or more pending I/O requests
        /// </returns>
        bool HasIOPending( ) const
        {
            BOOL result = FALSE;
            auto rc = GetThreadIOPendingFlag( GetHandle( ), &result );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return result != 0;
        }


        /// <summary>
        /// Retrieves the priority for the thread
        /// </summary>
        /// <returns>
        /// The priority for the thread
        /// </returns>
        [[nodiscard]] ThreadPriority Priority( ) const
        {
            return Core::Internal::Threads::Priority( GetHandle( ) );
        }

        /// <summary>
        /// Sets the priority of the thread.
        /// </summary>
        /// <param name="priority">
        /// The new priority. The background modes are valid for the calling thread only.
        /// </param>
        void SetPriority( ThreadPriority priority ) const
        {
            Core::Internal::Threads::SetPriority( GetHandle( ), priority );
        }

        /// <summary>
        /// Check if dynamic boosting is disabled
        /// </summary>
        /// <returns>
        /// True if dynamic boosting is disabled
        /// </returns>
        bool PriorityBoostDisabled( ) const
        {
            BOOL result = FALSE;
            auto rc = GetThreadPriorityBoost( GetHandle( ), &result );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return result != 0;
        }

        /// <summary>
        /// Enables or disables dynamic priority boosting for the thread.
        /// </summary>
        /// <param name="disablePriorityBoost">
        /// True to disable dynamic boosting; false to enable it.
        /// </param>
        void SetPriorityBoostDisabled( bool disablePriorityBoost = true ) const
        {
            auto rc = SetThreadPriorityBoost( GetHandle( ), disablePriorityBoost );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Decrements the thread's suspend count
        /// </summary>
        /// <returns>
        /// The previous suspend count; the thread runs when it was one.
        /// </returns>
        DWORD Resume( ) const
        {
            auto rc = ResumeThread( GetHandle( ) );
            if ( rc == static_cast<DWORD>( -1 ) )
            {
                ThrowLastOSError( );
            }
            return rc;
        }

        /// <summary>
        /// Suspends the specified thread
        /// </summary>
        /// <returns>
        /// The previous suspend count
        /// </returns>
        DWORD Suspend( )  const
        {
            auto rc = SuspendThread( GetHandle( ) );
            if ( rc == static_cast<DWORD>( -1 ) )
            {
                ThrowLastOSError( );
            }
            return rc;
        }

        /// <summary>
        /// Retrieves the cycle time for the thread
        /// </summary>
        /// <returns>
        /// The number of CPU clock cycles used by the thread.
        /// </returns>
        UInt64 QueryCycleTime( ) const
        {
            return Core::Internal::Threads::QueryCycleTime( GetHandle( ) );
        }

        /// <summary>
        /// Opens the impersonation token of the thread.
        /// </summary>
        /// <param name="desiredAccess">
        /// The access requested to the token.
        /// </param>
        /// <param name="useProcessSecurityContext">
        /// True to make the access check against the process; false to make it against
        /// the security context of the calling thread.
        /// </param>
        /// <returns>
        /// The impersonation token.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread is not impersonating, or access was denied.
        /// </exception>
        Security::Token OpenToken( Security::TokenAccessMask desiredAccess, bool useProcessSecurityContext = false ) const
        {
            return Core::Internal::Threads::OpenToken( GetHandle( ), desiredAccess, useProcessSecurityContext );
        }

        /// <summary>
        /// Opens the impersonation token of the thread.
        /// </summary>
        /// <param name="desiredAccess">
        /// The access requested to the token.
        /// </param>
        /// <param name="useProcessSecurityContext">
        /// True to make the access check against the process; false to make it against
        /// the security context of the calling thread.
        /// </param>
        /// <returns>
        /// The impersonation token.
        /// </returns>
        /// <exception cref="std::system_error">
        /// The thread is not impersonating, or access was denied.
        /// </exception>
        Security::Token OpenToken( Security::TokenAccessRights desiredAccess, bool useProcessSecurityContext = false ) const
        {
            return Core::Internal::Threads::OpenToken( GetHandle( ), Security::TokenAccessMask( desiredAccess ), useProcessSecurityContext );
        }

        /// <summary>
        /// Gets the number of logical processors available to the system.
        /// </summary>
        /// <returns>
        /// The number of active logical processors in all processor groups.
        /// </returns>
        /// <remarks>
        /// GetNativeSystemInfo only counts the processors of the processor group of the
        /// calling thread, which is at most 64, so it is used only as a fallback.
        /// </remarks>
        static size_t HardwareConcurrency( ) noexcept
        {
            if ( auto count = GetActiveProcessorCount( ALL_PROCESSOR_GROUPS ) )
            {
                return count;
            }
            SYSTEM_INFO systemInfo{};
            GetNativeSystemInfo( &systemInfo );
            return systemInfo.dwNumberOfProcessors;
        }

        /// <summary>
        /// Gets the number of logical processors available to the system.
        /// </summary>
        /// <returns>
        /// The number of active logical processors in all processor groups.
        /// </returns>
        static unsigned int hardware_concurrency( ) noexcept
        {
            return static_cast<unsigned int>( HardwareConcurrency( ) );
        }

    };

    static_assert( std::is_nothrow_move_constructible_v<Thread>, "ThreadGroup relies on Thread moving without throwing" );

    /// <summary>
    /// Owns thread handles and waits for snapshots of the group's threads.
    /// </summary>
    /// <remarks>
    /// The members can be called concurrently, and the group must outlive those calls.
    /// Destruction closes handles but does not stop or wait for threads.
    /// </remarks>
    class ThreadGroup
    {
        using HandleVector = boost::container::small_vector<HANDLE, MAXIMUM_WAIT_OBJECTS>;

        CriticalSection criticalSection_;
        std::vector<Thread> threads_;
        // Threads removed while a wait was in progress. Their handles stay open until
        // the last wait ends, because a wait may still be using them.
        mutable std::vector<Thread> retired_;
        // The number of Add calls that have reserved capacity in threads_ but have not
        // inserted their thread yet.
        size_t pending_ = 0;
        mutable size_t waiters_ = 0;

        // A snapshot of the handles of the group's threads. While one exists, removed
        // threads are retired rather than closed, so the handles in it remain valid.
        class Snapshot
        {
            const ThreadGroup& group_;
            HandleVector handles_;
            bool containsCaller_ = false;
        public:
            explicit Snapshot( const ThreadGroup& group )
                : group_( group )
            {
                const auto currentId = CurrentThread::Id( );
                std::lock_guard lock( group_.criticalSection_ );
                handles_.reserve( group_.threads_.size( ) );
                for ( const auto& thread : group_.threads_ )
                {
                    handles_.push_back( thread.GetHandle( ) );
                    // An identifier is not reused while the group holds a handle to its
                    // thread, so a match can only be the calling thread
                    containsCaller_ |= thread.Id( ) == currentId;
                }
                ++group_.waiters_;
            }

            Snapshot( const Snapshot& other ) = delete;
            Snapshot& operator = ( const Snapshot& other ) = delete;

            ~Snapshot( )
            {
                // Declared before the lock, so the handles are closed after it is released
                std::vector<Thread> retired;
                std::lock_guard lock( group_.criticalSection_ );
                if ( --group_.waiters_ == 0 )
                {
                    retired.swap( group_.retired_ );
                }
            }

            std::span<const HANDLE> Handles( ) const noexcept
            {
                return { handles_.data( ), handles_.size( ) };
            }

            bool ContainsCaller( ) const noexcept
            {
                return containsCaller_;
            }
        };

        // Waits until every thread has exited, using one system call for each
        // MAXIMUM_WAIT_OBJECTS handles rather than one for each handle.
        static bool WaitForAll( std::span<const HANDLE> handles, DWORD timeout )
        {
            const bool timed = timeout != 0 && timeout != INFINITE;
            const ULONGLONG start = timed ? GetTickCount64( ) : 0;
            while ( !handles.empty( ) )
            {
                DWORD remaining = timeout;
                if ( timed )
                {
                    const auto elapsed = GetTickCount64( ) - start;
                    remaining = elapsed < timeout ? timeout - static_cast<DWORD>( elapsed ) : 0;
                }
                const auto count = ( std::min )( handles.size( ), static_cast<size_t>( MAXIMUM_WAIT_OBJECTS ) );
                const auto rc = WaitForMultipleObjects( static_cast<DWORD>( count ), handles.data( ), TRUE, remaining );
                if ( rc == WAIT_TIMEOUT )
                {
                    return false;
                }
                if ( rc == WAIT_FAILED )
                {
                    ThrowLastOSError( );
                }
                handles = handles.subspan( count );
            }
            return true;
        }

        // Reserves room for one more thread, so that Commit cannot fail once the
        // thread is running.
        void ReserveSlot( )
        {
            std::lock_guard lock( criticalSection_ );
            const auto required = threads_.size( ) + pending_ + 1;
            if ( threads_.capacity( ) < required )
            {
                // reserve allocates exactly what it is asked for, so grow geometrically
                threads_.reserve( ( std::max )( required, threads_.capacity( ) + threads_.capacity( ) / 2 ) );
            }
            ++pending_;
        }

        void ReleaseSlot( ) noexcept
        {
            std::lock_guard lock( criticalSection_ );
            --pending_;
        }

        UInt32 Commit( Thread&& thread ) noexcept
        {
            const auto threadId = thread.Id( );
            std::lock_guard lock( criticalSection_ );
            --pending_;
            threads_.push_back( std::move( thread ) );
            return threadId;
        }
    public:
        /// <summary>
        /// Initializes an empty group.
        /// </summary>
        ThreadGroup( ) = default;


        ThreadGroup( const ThreadGroup& other ) = delete;
        ThreadGroup& operator = ( const ThreadGroup& other ) = delete;

        /// <summary>
        /// Starts a thread and adds its handle to the group.
        /// </summary>
        /// <typeparam name="Function">The callable type.</typeparam>
        /// <typeparam name="Args">The callable argument types.</typeparam>
        /// <param name="function">
        /// The callable to execute.
        /// </param>
        /// <param name="args">
        /// Arguments copied or moved to the new thread.
        /// </param>
        /// <returns>
        /// The identifier of the new thread.
        /// </returns>
        /// <remarks>
        /// If the thread cannot be started the group is left unchanged.
        /// </remarks>
        template <class Function, class... Args>
            requires Internal::ThreadStartable<Function, Args...>
        UInt32 Add( Function&& function, Args&&... args )
        {
            ReserveSlot( );
            Thread thread;
            try
            {
                thread = Thread( std::forward<Function>( function ), std::forward<Args>( args )... );
            }
            catch ( ... )
            {
                ReleaseSlot( );
                throw;
            }
            return Commit( std::move( thread ) );
        }

        /// <summary>
        /// Gets the number of threads the group owns.
        /// </summary>
        /// <returns>
        /// The number of threads added and not removed, whether or not they have exited.
        /// </returns>
        [[nodiscard]] size_t Count( ) const noexcept
        {
            std::lock_guard lock( criticalSection_ );
            return threads_.size( );
        }

        /// <summary>
        /// Gets the number of threads the group owns.
        /// </summary>
        /// <returns>
        /// The number of threads added and not removed, whether or not they have exited.
        /// </returns>
        [[nodiscard]] size_t size( ) const noexcept
        {
            return Count( );
        }

        /// <summary>
        /// Removes the threads that have exited from the group and closes their handles.
        /// </summary>
        /// <returns>
        /// The number of threads removed.
        /// </returns>
        /// <remarks>
        /// A group otherwise keeps a handle for every thread it has started, so call this
        /// periodically on a long-lived group that keeps starting threads. Handles that a
        /// Wait or join in progress may be using are closed when the last such call
        /// returns.
        /// </remarks>
        size_t RemoveCompleted( )
        {
            // Declared before the lock, so the handles are closed after it is released
            std::vector<Thread> completed;
            std::lock_guard lock( criticalSection_ );
            const auto firstCompleted = std::partition( threads_.begin( ), threads_.end( ), []( const Thread& thread )
            {
                return WaitForSingleObject( thread.GetHandle( ), 0 ) != WAIT_OBJECT_0;
            } );
            const auto count = static_cast<size_t>( threads_.end( ) - firstCompleted );
            if ( count )
            {
                auto& destination = waiters_ ? retired_ : completed;
                destination.insert( destination.end( ), std::make_move_iterator( firstCompleted ), std::make_move_iterator( threads_.end( ) ) );
                threads_.erase( firstCompleted, threads_.end( ) );
            }
            return count;
        }

        /// <summary>
        /// Waits for all threads in a snapshot taken at the start of the call.
        /// </summary>
        /// <param name="timeout">
        /// The total timeout in milliseconds, or INFINITE.
        /// </param>
        /// <returns>
        /// True if all snapshot threads exited; false if the timeout elapsed.
        /// </returns>
        /// <remarks>
        /// Threads not yet inserted when the snapshot is taken are excluded, including
        /// Add calls still in progress. An empty snapshot succeeds immediately.
        /// </remarks>
        bool Wait( DWORD timeout = INFINITE ) const
        {
            Snapshot snapshot( *this );
            return WaitForAll( snapshot.Handles( ), timeout );
        }

        /// <summary>
        /// Waits a finite duration for all threads in a snapshot taken at the start of
        /// the call.
        /// </summary>
        /// <param name="timeout">
        /// A nonnegative duration shorter than INFINITE milliseconds.
        /// </param>
        /// <returns>
        /// True if all snapshot threads exited; false if the timeout elapsed.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The duration is negative or too long.
        /// </exception>
        bool Wait( const TimeSpan& timeout ) const
        {
            return Wait( Internal::FiniteMilliseconds( timeout, INFINITE - 1 ) );
        }

        /// <summary>
        /// Waits for all threads in a snapshot without closing their handles.
        /// </summary>
        /// <remarks>
        /// Throws if the snapshot contains the calling thread, rather than deadlocking.
        /// </remarks>
        /// <exception cref="std::system_error">
        /// The calling thread is a running member of the group.
        /// </exception>
        void join( ) const
        {
            Snapshot snapshot( *this );
            if ( snapshot.ContainsCaller( ) )
            {
                throw std::system_error( std::make_error_code( std::errc::resource_deadlock_would_occur ) );
            }
            WaitForAll( snapshot.Handles( ), INFINITE );
        }

    };




}

#endif
