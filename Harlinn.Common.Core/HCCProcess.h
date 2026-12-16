#pragma once
#ifndef __HCCPROCESS_H__
#define __HCCPROCESS_H__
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
#include <HCCException.h>
#include <HCCThread.h>
#include <HCCPipe.h>
#include <HCCIO.h>
#include <HCCIOContext.h>
#include <HCCDateTime.h>
#include <vector>
#include <utility>
#include <atomic>
#include <concepts>
#include <functional>
#include <memory>


namespace Harlinn::Common::Core
{
    enum class ProcessAccessRights : DWORD
    {
        HCC_COMMON_CORE_SECURITY_BASE_ENUM_ACCESS_RIGHTS,
        
        Terminate = PROCESS_TERMINATE,
        CreateThread = PROCESS_CREATE_THREAD,
        WriteSessionId = PROCESS_SET_SESSIONID,
        AccessMemory = PROCESS_VM_OPERATION,
        ReadMemory = PROCESS_VM_READ,
        WriteMemory = PROCESS_VM_WRITE,
        DuplicateHandle = PROCESS_DUP_HANDLE,
        ExecuteProcess = PROCESS_CREATE_PROCESS,
        WriteQuota = PROCESS_SET_QUOTA,
        WriteInformation = PROCESS_SET_INFORMATION,
        ReadInformation = PROCESS_QUERY_INFORMATION,
        SuspenAndResume = PROCESS_SUSPEND_RESUME,
        ReadLimitedInformation = PROCESS_QUERY_LIMITED_INFORMATION,
        WriteLimitedInformation = PROCESS_SET_LIMITED_INFORMATION,
        FullControl = PROCESS_ALL_ACCESS
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( ProcessAccessRights, DWORD );

    class ProcessAccessMask : public Security::AccessMaskT<ProcessAccessMask, ProcessAccessRights>
    {
    public:
        using Base = Security::AccessMaskT<ProcessAccessMask, ProcessAccessRights>;
        static constexpr const Security::GenericMapping Mapping{
            static_cast<ACCESS_MASK>( 0 ),
            static_cast<ACCESS_MASK>( 0 ),
            static_cast<ACCESS_MASK>( 0 ),
            static_cast<ACCESS_MASK>( static_cast<ACCESS_MASK>( ProcessAccessRights::FullControl ) ) };

        constexpr ProcessAccessMask( ) noexcept
        {
        }
        constexpr explicit ProcessAccessMask( ACCESS_MASK mask ) noexcept
            : Base( mask )
        {
        }

        constexpr explicit ProcessAccessMask( ProcessAccessRights rights ) noexcept
            : Base( rights )
        {
        }

        explicit ProcessAccessMask( ACCESS_MASK mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }
        explicit ProcessAccessMask( ACCESS_MASK mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask, genericMapping )
        {
        }

        explicit ProcessAccessMask( const ProcessAccessMask& mask, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }
        explicit ProcessAccessMask( const ProcessAccessMask& mask, const Security::GenericMapping& genericMapping ) noexcept
            : Base( mask.Value( ), genericMapping )
        {
        }

        explicit ProcessAccessMask( ProcessAccessRights rights, const GENERIC_MAPPING& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }
        explicit ProcessAccessMask( ProcessAccessRights rights, const Security::GenericMapping& genericMapping ) noexcept
            : Base( rights, genericMapping )
        {
        }


        constexpr bool CanTerminate( ) const noexcept
        {
            return Check<ProcessAccessRights::Terminate>( );
        }
        constexpr void SetTerminate( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::Terminate>( value );
        }

        constexpr bool CanCreateThread( ) const noexcept
        {
            return Check<ProcessAccessRights::CreateThread>( );
        }
        constexpr void SetCreateThread( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::CreateThread>( value );
        }

        constexpr bool CanWriteSessionId( ) const noexcept
        {
            return Check<ProcessAccessRights::WriteSessionId>( );
        }
        constexpr void SetWriteSessionId( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::WriteSessionId>( value );
        }

        constexpr bool CanAccessMemory( ) const noexcept
        {
            return Check<ProcessAccessRights::AccessMemory>( );
        }
        constexpr void SetAccessMemory( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::AccessMemory>( value );
        }

        constexpr bool CanReadMemory( ) const noexcept
        {
            return Check<ProcessAccessRights::ReadMemory>( );
        }
        constexpr void SetReadMemory( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::ReadMemory>( value );
        }

        constexpr bool CanWriteMemory( ) const noexcept
        {
            return Check<ProcessAccessRights::WriteMemory>( );
        }
        constexpr void SetWriteMemory( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::WriteMemory>( value );
        }

        constexpr bool CanDuplicateHandle( ) const noexcept
        {
            return Check<ProcessAccessRights::DuplicateHandle>( );
        }
        constexpr void SetDuplicateHandle( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::DuplicateHandle>( value );
        }

        constexpr bool CanExecuteProcess( ) const noexcept
        {
            return Check<ProcessAccessRights::ExecuteProcess>( );
        }
        constexpr void SetExecuteProcess( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::ExecuteProcess>( value );
        }

        constexpr bool CanWriteQuota( ) const noexcept
        {
            return Check<ProcessAccessRights::WriteQuota>( );
        }
        constexpr void SetWriteQuota( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::WriteQuota>( value );
        }

        constexpr bool CanWriteInformation( ) const noexcept
        {
            return Check<ProcessAccessRights::WriteInformation>( );
        }
        constexpr void SetWriteInformation( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::WriteInformation>( value );
        }

        constexpr bool CanReadInformation( ) const noexcept
        {
            return Check<ProcessAccessRights::ReadInformation>( );
        }
        constexpr void SetReadInformation( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::ReadInformation>( value );
        }

        constexpr bool CanSuspenAndResume( ) const noexcept
        {
            return Check<ProcessAccessRights::SuspenAndResume>( );
        }
        constexpr void SetSuspenAndResume( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::SuspenAndResume>( value );
        }

        constexpr bool CanReadLimitedInformation( ) const noexcept
        {
            return Check<ProcessAccessRights::ReadLimitedInformation>( );
        }
        constexpr void SetReadLimitedInformation( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::ReadLimitedInformation>( value );
        }

        constexpr bool CanWriteLimitedInformation( ) const noexcept
        {
            return Check<ProcessAccessRights::WriteLimitedInformation>( );
        }
        constexpr void SetWriteLimitedInformation( bool value = true ) noexcept
        {
            SetBitFlag<ProcessAccessRights::WriteLimitedInformation>( value );
        }
    };




    enum class ProcessCreationFlags : DWORD
    {
        None = 0,
        Debug = DEBUG_PROCESS,
        DebugOnlyThis = DEBUG_ONLY_THIS_PROCESS,
        Suspended = CREATE_SUSPENDED,
        Detached = DETACHED_PROCESS,
        CreateNewConsole = CREATE_NEW_CONSOLE,
        NormalPriority = NORMAL_PRIORITY_CLASS,
        IdlePriority = IDLE_PRIORITY_CLASS,
        HighPriority = HIGH_PRIORITY_CLASS,
        RealTimePriority = REALTIME_PRIORITY_CLASS,
        CreateNewProcessGroup = CREATE_NEW_PROCESS_GROUP,
        CreateUnicodeEnvironment = CREATE_UNICODE_ENVIRONMENT,
        CreateSeparateWowVdm = CREATE_SEPARATE_WOW_VDM,
        CreateSharedWowVdm = CREATE_SHARED_WOW_VDM,
        CreateForceDos =  CREATE_FORCEDOS,
        BelowNormalPriority = BELOW_NORMAL_PRIORITY_CLASS,
        AboveNormalPriority = ABOVE_NORMAL_PRIORITY_CLASS,
        InheritParentAffinity = INHERIT_PARENT_AFFINITY,
        InheritCallerPriority = INHERIT_CALLER_PRIORITY,
        CreateProtectedProcess = CREATE_PROTECTED_PROCESS,
        ExtendedStartupInfoPresent = EXTENDED_STARTUPINFO_PRESENT,
        ProcessModeBackgroundBegin = PROCESS_MODE_BACKGROUND_BEGIN,
        ProcessModeBackgroundEnd = PROCESS_MODE_BACKGROUND_END,
        CreateSecureProcess = CREATE_SECURE_PROCESS,
        CreateBreakawayFromJob = CREATE_BREAKAWAY_FROM_JOB,
        CreatePreserveCodeAuthzLevel = CREATE_PRESERVE_CODE_AUTHZ_LEVEL,
        CreateDefaultErrorMode = CREATE_DEFAULT_ERROR_MODE,
        CreateNoWindow = CREATE_NO_WINDOW,
        ProfileUser = PROFILE_USER,
        ProfileKernel = PROFILE_KERNEL,
        ProfileServer = PROFILE_SERVER,
        CreateIgnoreSystemDefault = CREATE_IGNORE_SYSTEM_DEFAULT
    };


    class StartupInfo : public STARTUPINFOW
    {
    public:
        using Base = STARTUPINFOW;
        StartupInfo()
            : Base{sizeof(Base),0,}
        {
            
        }

    };

    /// <summary>
    /// Specifies executable, command-line, environment, 
    /// handle-inheritance, and standard-stream settings 
    /// for a new process.
    /// </summary>
    class ProcessOptions
    {
        WideString applicationName_;
        WideString commandLine_;
        SECURITY_ATTRIBUTES* processAttributes_;
        SECURITY_ATTRIBUTES* threadAttributes_;
        bool inheritHandles_;
        ProcessCreationFlags creationFlags_;
        WideString environment_;
        std::vector<std::pair<WideString, WideString>> environmentVariables_;
        std::vector<WideString> arguments_;
        WideString currentDirectory_;
        Core::StartupInfo startupInfo_;
        bool redirectStandardInput_;
        bool redirectStandardOutput_;
        bool redirectStandardError_;
        HANDLE standardInputHandle_ = nullptr;
        HANDLE standardOutputHandle_ = nullptr;
        HANDLE standardErrorHandle_ = nullptr;
    public:
        /// <summary>
        /// Initializes process options with default settings.
        /// </summary>
        ProcessOptions()
            : processAttributes_(nullptr), threadAttributes_(nullptr), inheritHandles_(false), creationFlags_( ProcessCreationFlags::None ), redirectStandardInput_( false ), redirectStandardOutput_( false ), redirectStandardError_( false )
        { }

        /// <summary>
        /// Initializes process options with an executable name, 
        /// raw command line, and creation flags.
        /// </summary>
        /// <param name="applicationName">
        /// The path of the executable to start.
        /// </param>
        /// <param name="commandLine">
        /// The raw command line passed to the new process.
        /// </param>
        /// <param name="creationFlags">
        /// Flags controlling process creation.
        /// </param>
        ProcessOptions( const WideString& applicationName, const WideString& commandLine, ProcessCreationFlags creationFlags = ProcessCreationFlags::None )
            :applicationName_( applicationName ), commandLine_( commandLine ), processAttributes_( nullptr ), threadAttributes_( nullptr ), inheritHandles_( false ), creationFlags_( creationFlags ), redirectStandardInput_( false ), redirectStandardOutput_( false ), redirectStandardError_( false )
        {
        }

        /// <summary>
        /// Initializes process options with a null-terminated executable 
        /// name, raw command line, and creation flags.
        /// </summary>
        /// <param name="applicationName">
        /// The path of the executable to start.
        /// </param>
        /// <param name="commandLine">
        /// The raw command line passed to the new process.
        /// </param>
        /// <param name="creationFlags">
        /// Flags controlling process creation.
        /// </param>
        ProcessOptions( const wchar_t* applicationName, const wchar_t* commandLine, ProcessCreationFlags creationFlags = ProcessCreationFlags::None )
            :applicationName_( applicationName ), commandLine_( commandLine ), processAttributes_( nullptr ), threadAttributes_( nullptr ), inheritHandles_( false ), creationFlags_( creationFlags ), redirectStandardInput_( false ), redirectStandardOutput_( false ), redirectStandardError_( false )
        { }

        /// <summary>
        /// Gets the application name used to identify the executable.
        /// </summary>
        /// <returns>
        /// The executable path, or an empty string when not specified.
        /// </returns>
        const WideString& ApplicationName( ) const noexcept
        {
            return applicationName_;
        }
        /// <summary>
        /// Sets the application name used to identify the executable.
        /// </summary>
        /// <param name="applicationName">
        /// The path of the executable to start.
        /// </param>
        void SetApplicationName( const WideString& applicationName )
        {
            applicationName_ = applicationName;
        }

        /// <summary>
        /// Gets the raw command line used to start the process.
        /// </summary>
        /// <returns>
        /// The raw command line, or an empty string when structured 
        /// arguments are used.
        /// </returns>
        const WideString& CommandLine( ) const noexcept
        {
            return commandLine_;
        }
        /// <summary>
        /// Sets the raw command line and clears any 
        /// structured arguments.
        /// </summary>
        /// <param name="commandLine">
        /// The complete raw command line.
        /// </param>
        void SetCommandLine( const WideString& commandLine )
        {
            commandLine_ = commandLine;
            arguments_.clear( );
        }

        /// <summary>
        /// Gets the structured arguments supplied for 
        /// the new process.
        /// </summary>
        /// <returns>
        /// The arguments, in order.
        /// </returns>
        const std::vector<WideString>& Arguments( ) const noexcept 
        { 
            return arguments_; 
        }
        /// <summary>
        /// Replaces the structured arguments and clears the 
        /// raw command line.
        /// </summary>
        /// <param name="arguments">
        /// The arguments to pass to the process, in order.
        /// </param>
        void SetArguments( std::vector<WideString> arguments )
        {
            arguments_ = std::move( arguments );
            commandLine_.clear( );
        }
        /// <summary>
        /// Enables or disables redirection of the child's standard input.
        /// </summary>
        /// <param name="value">
        /// True to redirect standard input.
        /// </param>
        void SetRedirectStandardInput( bool value = true ) noexcept 
        { 
            redirectStandardInput_ = value; 
        }
        /// <summary>
        /// Enables or disables redirection of the child's standard output.
        /// </summary>
        /// <param name="value">
        /// True to redirect standard output.
        /// </param>
        void SetRedirectStandardOutput( bool value = true ) noexcept 
        { 
            redirectStandardOutput_ = value; 
        }
        /// <summary>
        /// Enables or disables redirection of the child's standard error.
        /// </summary>
        /// <param name="value">
        /// True to redirect standard error.
        /// </param>
        void SetRedirectStandardError( bool value = true ) noexcept 
        { 
            redirectStandardError_ = value; 
        }
        /// <summary>
        /// Indicates whether the child's standard input is redirected.
        /// </summary>
        /// <returns>
        /// True when standard input redirection is enabled.
        /// </returns>
        bool RedirectStandardInput( ) const noexcept 
        { 
            return redirectStandardInput_; 
        }
        /// <summary>
        /// Indicates whether the child's standard output is redirected.
        /// </summary>
        /// <returns>
        /// True when standard output redirection is enabled.
        /// </returns>
        bool RedirectStandardOutput( ) const noexcept 
        { 
            return redirectStandardOutput_; 
        }
        /// <summary>
        /// Indicates whether the child's standard error is redirected.
        /// </summary>
        /// <returns>
        /// True when standard error redirection is enabled.
        /// </returns>
        bool RedirectStandardError( ) const noexcept 
        { 
            return redirectStandardError_; 
        }
        /// <summary>
        /// Binds a caller-owned SystemStream-compatible handle as the 
        /// child's standard input.
        /// </summary>
        /// <typeparam name="StreamT">
        /// A stream type exposing a native HANDLE through Handle().
        /// </typeparam>
        /// <param name="stream">
        /// The open stream whose handle is duplicated during process startup.
        /// </param>
        /// <remarks>
        /// The stream remains caller-owned and must remain valid until 
        /// process startup completes.
        /// </remarks>
        template<typename StreamT> requires requires( const StreamT& stream ) 
        { 
            { stream.Handle( ) } -> std::convertible_to<HANDLE>; 
        }
        void SetStandardInput( const StreamT& stream )
        {
            auto handle = stream.Handle( );
            if ( !handle || handle == INVALID_HANDLE_VALUE ) throw InvalidOperationException( L"The supplied standard-input stream is not open." );
            standardInputHandle_ = handle;
            redirectStandardInput_ = true;
        }

        /// <summary>
        /// Binds a caller-owned SystemStream-compatible handle as the 
        /// child's standard output.
        /// </summary>
        /// <typeparam name="StreamT">
        /// A stream type exposing a native HANDLE through Handle().
        /// </typeparam>
        /// <param name="stream">
        /// The open stream whose handle is duplicated during process startup.
        /// </param>
        /// <remarks>
        /// The stream remains caller-owned and must remain valid until 
        /// process startup completes.
        /// </remarks>
        template<typename StreamT> requires requires( const StreamT& stream ) 
        { 
            { stream.Handle( ) } -> std::convertible_to<HANDLE>; 
        }
        void SetStandardOutput( const StreamT& stream )
        {
            auto handle = stream.Handle( );
            if ( !handle || handle == INVALID_HANDLE_VALUE ) throw InvalidOperationException( L"The supplied standard-output stream is not open." );
            standardOutputHandle_ = handle;
            redirectStandardOutput_ = true;
        }
        /// <summary>
        /// Binds a caller-owned SystemStream-compatible handle as the 
        /// child's standard error.
        /// </summary>
        /// <typeparam name="StreamT">
        /// A stream type exposing a native HANDLE through Handle().
        /// </typeparam>
        /// <param name="stream">
        /// The open stream whose handle is duplicated during process startup.
        /// </param>
        /// <remarks>
        /// The stream remains caller-owned and must remain valid until 
        /// process startup completes.
        /// </remarks>
        template<typename StreamT> requires requires( const StreamT& stream ) 
        { 
            { stream.Handle( ) } -> std::convertible_to<HANDLE>; 
        }
        void SetStandardError( const StreamT& stream )
        {
            auto handle = stream.Handle( );
            if ( !handle || handle == INVALID_HANDLE_VALUE ) throw InvalidOperationException( L"The supplied standard-error stream is not open." );
            standardErrorHandle_ = handle;
            redirectStandardError_ = true;
        }
        /// <summary>
        /// Gets the handle bound as the child's standard input.
        /// </summary>
        /// <returns>
        /// The bound handle, or nullptr if no handle was supplied.
        /// </returns>
        HANDLE StandardInputHandle( ) const noexcept 
        { 
            return standardInputHandle_; 
        }
        /// <summary>
        /// Gets the handle bound as the child's standard output.
        /// </summary>
        /// <returns>
        /// The bound handle, or nullptr if no handle was supplied.
        /// </returns>
        HANDLE StandardOutputHandle( ) const noexcept 
        { 
            return standardOutputHandle_; 
        }
        /// <summary>
        /// Gets the handle bound as the child's standard error.
        /// </summary>
        /// <returns>
        /// The bound handle, or nullptr if no handle was supplied.
        /// </returns>
        HANDLE StandardErrorHandle( ) const noexcept 
        { 
            return standardErrorHandle_; 
        }

        /// <summary>
        /// Adds or replaces a Unicode environment variable override.
        /// </summary>
        /// <param name="name">
        /// A non-empty name without an equals sign or embedded NUL.
        /// </param>
        /// <param name="value">
        /// The value, which must not contain an embedded NUL.
        /// </param>
        /// <remarks>
        /// Names are matched using ordinal case-insensitive comparison. An 
        /// override replaces an existing entry with the same name.
        /// </remarks>
        void SetEnvironmentVariable( WideString name, WideString value )
        {
            if ( name.empty( ) || name.find( L'=' ) != WideString::npos || name.find( L'\0' ) != WideString::npos || value.find( L'\0' ) != WideString::npos )
            {
                throw ArgumentException( L"Invalid process environment variable.", L"name" );
            }
            for ( auto& entry : environmentVariables_ )
            {
                if ( CompareStringOrdinal( entry.first.c_str( ), -1, name.c_str( ), -1, TRUE ) == CSTR_EQUAL )
                {
                    entry.second = std::move( value );
                    return;
                }
            }
            environmentVariables_.emplace_back( std::move( name ), std::move( value ) );
        }
        /// <summary>
        /// Gets the environment variable overrides configured for the child process.
        /// </summary>
        /// <returns>
        /// Name and value pairs in insertion order.
        /// </returns>
        const std::vector<std::pair<WideString, WideString>>& EnvironmentVariables( ) const noexcept 
        { 
            return environmentVariables_; 
        }

        /// <summary>
        /// Gets the process object's security attributes.
        /// </summary>
        /// <returns>
        /// A non-owning pointer to the attributes, or nullptr to use the default.
        /// </returns>
        SECURITY_ATTRIBUTES* ProcessAttributes( ) const noexcept
        {
            return processAttributes_;
        }
        /// <summary>
        /// Sets the process object's security attributes.
        /// </summary>
        /// <param name="processAttributes">
        /// A pointer to security attributes, or nullptr to use the default.
        /// </param>
        void SetProcessAttributes( SECURITY_ATTRIBUTES* processAttributes )
        {
            processAttributes_ = processAttributes;
        }

        /// <summary>
        /// Gets the primary thread's security attributes.
        /// </summary>
        /// <returns>
        /// A non-owning pointer to the attributes, or nullptr to use the default.
        /// </returns>
        SECURITY_ATTRIBUTES* ThreadAttributes( ) const noexcept
        {
            return threadAttributes_;
        }
        /// <summary>
        /// Sets the primary thread's security attributes.
        /// </summary>
        /// <param name="threadAttributes">
        /// A pointer to security attributes, or nullptr to use the default.
        /// </param>
        void SetThreadAttributes( SECURITY_ATTRIBUTES* threadAttributes )
        {
            threadAttributes_ = threadAttributes;
        }

        /// <summary>
        /// Indicates whether inheritable handles are inherited by the child process.
        /// </summary>
        /// <returns>
        /// True when handle inheritance is enabled.
        /// </returns>
        bool InheritHandles( ) const noexcept
        {
            return inheritHandles_;
        }
        /// <summary>
        /// Enables or disables inheritance of inheritable handles by the child process.
        /// </summary>
        /// <param name="inheritHandles">
        /// True to enable handle inheritance.
        /// </param>
        void SetInheritHandles( bool inheritHandles )
        {
            inheritHandles_ = inheritHandles;
        }

        /// <summary>
        /// Gets the process creation flags.
        /// </summary>
        /// <returns>
        /// The flags used when creating the process.
        /// </returns>
        ProcessCreationFlags CreationFlags( ) const noexcept
        {
            return creationFlags_;
        }
        /// <summary>
        /// Sets the process creation flags.
        /// </summary>
        /// <param name="creationFlags">
        /// The flags to use when creating the process.
        /// </param>
        void SetCreationFlags( ProcessCreationFlags creationFlags )
        {
            creationFlags_ = creationFlags;
        }

        /// <summary>
        /// Gets the raw UTF-16 environment block.
        /// </summary>
        /// <returns>
        /// The environment block, or an empty string when the 
        /// child inherits the parent environment.
        /// </returns>
        const WideString& Environment( ) const noexcept
        {
            return environment_;
        }
        /// <summary>
        /// Sets a raw UTF-16 environment block.
        /// </summary>
        /// <param name="environment">
        /// A sequence of NUL-terminated name-value entries ending with two NUL characters.
        /// </param>
        /// <remarks>
        /// When no raw block is supplied, the child inherits the parent environment. 
        /// Individual overrides can be added with SetEnvironmentVariable.
        /// </remarks>
        void SetEnvironment( const WideString& environment )
        {
            environment_ = environment;
        }

        /// <summary>
        /// Gets the child's working directory.
        /// </summary>
        /// <returns>
        /// The working directory, or an empty string to use the parent's current directory.
        /// </returns>
        const WideString& CurrentDirectory( )  const noexcept
        {
            return currentDirectory_;
        }
        /// <summary>
        /// Sets the child's working directory.
        /// </summary>
        /// <param name="currentDirectory">
        /// The working directory path.
        /// </param>
        void SetCurrentDirectory( const WideString& currentDirectory )
        {
            currentDirectory_ = currentDirectory;
        }

        /// <summary>
        /// Gets the startup information used to create the process.
        /// </summary>
        /// <returns>
        /// A constant reference to the startup information.
        /// </returns>
        const Core::StartupInfo& StartupInfo( ) const noexcept
        {
            return startupInfo_;
        }
        /// <summary>
        /// Sets the startup information used to create the process.
        /// </summary>
        /// <param name="startupInfo">
        /// The startup information to copy.
        /// </param>
        void SetStartupInfo( const Core::StartupInfo& startupInfo )
        {
            startupInfo_ = startupInfo;
        }
    };


    /// <summary>
    /// Specifies the scheduling priority class of a process.
    /// </summary>
    /// <remarks>
    /// The priority class influences the base priority of the process's 
    /// threads and should be selected with care.
    /// 
    /// Realtime priority can interfere with system responsiveness.
    /// </remarks>
    enum class ProcessPriorityClass
    {
        /// <summary>
        /// Specifies the standard process priority class.
        /// </summary>
        Normal = NORMAL_PRIORITY_CLASS,
        /// <summary>
        /// Specifies the lowest process priority class, intended for 
        /// work performed only when the system is idle.
        /// </summary>
        Idle = IDLE_PRIORITY_CLASS,
        /// <summary>
        /// Specifies a higher-than-normal process priority class.
        /// </summary>
        High = HIGH_PRIORITY_CLASS,
        /// <summary>
        /// Specifies the highest process priority class.
        /// </summary>
        /// <remarks>
        /// Use with caution because this class can interfere with 
        /// system responsiveness.
        /// </remarks>
        Realtime = REALTIME_PRIORITY_CLASS,
        /// <summary>
        /// Specifies a lower-than-normal process priority class.
        /// </summary>
        BelowNormal = BELOW_NORMAL_PRIORITY_CLASS,
        /// <summary>
        /// Specifies a higher-than-normal process priority class 
        /// that is below High.
        /// </summary>
        AboveNormal = ABOVE_NORMAL_PRIORITY_CLASS
    };


    /// <summary>
    /// Provides accessors and operations for the calling process.
    /// </summary>
    namespace CurrentProcess
    {
        /// <summary>
        /// Gets the identifier of the calling process.
        /// </summary>
        /// <returns>
        /// The local process identifier.
        /// </returns>
        inline UInt32 Id( )
        {
            return GetCurrentProcessId( );
        }
        /// <summary>
        /// Gets a pseudo-handle for the calling process.
        /// </summary>
        /// <returns>
        /// The current-process pseudo-handle, which is not an owned handle.
        /// </returns>
        inline HANDLE Handle( )
        {
            return GetCurrentProcess( );
        }

        /// <summary>
        /// Opens the access token associated with the calling process.
        /// </summary>
        /// <param name="desiredAccess">
        /// The access rights requested for the token.
        /// </param>
        /// <returns>
        /// The opened process token.
        /// </returns>
        /// <remarks>
        /// Throws the last operating-system error if the token cannot be opened.
        /// </remarks>
        inline Security::Token OpenToken( Security::TokenAccessMask desiredAccess )
        {
            HANDLE processTokenHandle = 0;
            HANDLE currentProcessHandle = Handle( );
            auto rc = OpenProcessToken( currentProcessHandle, desiredAccess.Value( ), &processTokenHandle );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return Security::Token( processTokenHandle );
        }

        /// <summary>
        /// Opens the access token associated with the calling process.
        /// </summary>
        /// <param name="desiredAccess">
        /// The token access rights to request.
        /// </param>
        /// <returns>
        /// The opened process token.
        /// </returns>
        /// <remarks>
        /// Throws the last operating-system error if the token cannot be opened.
        /// </remarks>
        inline Security::Token OpenToken( Security::TokenAccessRights desiredAccess )
        {
            Security::TokenAccessMask mask( desiredAccess );
            return OpenToken( mask );
        }

        /// <summary>
        /// Gets the priority class of the calling process.
        /// </summary>
        /// <returns>
        /// The current process priority class.
        /// </returns>
        /// <remarks>
        /// Throws the last operating-system error if the priority class cannot be retrieved.
        /// </remarks>
        inline ProcessPriorityClass PriorityClass( )
        {
            auto rc = GetPriorityClass( Handle( ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return static_cast<ProcessPriorityClass>( rc );
        }

        /// <summary>
        /// Sets the priority class of the calling process.
        /// </summary>
        /// <param name="processPriorityClass">
        /// The priority class to apply.
        /// </param>
        /// <remarks>
        /// Throws the last operating-system error if the priority class cannot be changed.
        /// </remarks>
        inline void SetPriorityClass( ProcessPriorityClass processPriorityClass )
        {
            auto rc = ::SetPriorityClass( Handle( ), static_cast<DWORD>( processPriorityClass ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }


        /// <summary>
        /// Gets the fully qualified path of the calling process's executable.
        /// </summary>
        /// <returns>
        /// The executable image path.
        /// </returns>
        /// <remarks>
        /// Throws the last operating-system error if the path cannot be retrieved.
        /// </remarks>
        inline WideString ExecutableFilename( )
        {
            wchar_t buffer[4096];
            auto rc = GetModuleFileNameW( 0, buffer, sizeof( buffer ) / sizeof( wchar_t ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return WideString( buffer, static_cast<size_t>(rc) );
        }

        /// <summary>
        /// Gets the creation time of the calling process.
        /// </summary>
        /// <returns>
        /// The process creation time.
        /// </returns>
        /// <remarks>
        /// Throws the last operating-system error if the process times cannot be retrieved.
        /// </remarks>
        inline DateTime CreationTime( )
        {
            Int64 creationTime = 0;
            Int64 exitTime = 0;
            Int64 kernelTime = 0;
            Int64 userTime = 0;
            auto rc = GetProcessTimes( GetCurrentProcess( ), reinterpret_cast< FILETIME* >( &creationTime ), reinterpret_cast< FILETIME* >( &exitTime ), reinterpret_cast< FILETIME* >( &kernelTime ), reinterpret_cast< FILETIME* >( &userTime ) );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
            return DateTime( creationTime + DateTime::FileTimeOffset );
        }


    }


    /// <summary>Contains selected memory counters for a process.</summary>
    struct ProcessMemoryInfo
    {
        /// <summary>
        /// Maximum resident working set in bytes.
        /// </summary>
        SIZE_T PeakWorkingSetSize = 0;
        /// <summary>
        /// Current resident working set in bytes.
        /// </summary>
        SIZE_T WorkingSetSize = 0;
        /// <summary>
        /// Current pagefile usage in bytes.
        /// </summary>
        SIZE_T PagefileUsage = 0;
        /// <summary>
        /// Maximum pagefile usage in bytes.
        /// </summary>
        SIZE_T PeakPagefileUsage = 0;
        /// <summary>
        /// Private committed memory usage in bytes.
        /// </summary>
        SIZE_T PrivateUsage = 0;
    };

    /// <summary>
    /// Contains the result of an asynchronous process standard-stream operation.
    /// </summary>
    struct ProcessIOResult
    {
        /// <summary>
        /// The shared byte buffer used by the operation.
        /// </summary>
        std::shared_ptr<std::vector<Byte>> Buffer;
        /// <summary>
        /// The number of bytes read or written.
        /// </summary>
        DWORD BytesTransferred = 0;
        /// <summary>
        /// The requested number of bytes.
        /// </summary>
        DWORD BytesRequested = 0;
        /// <summary>
        /// Win32 error code, or ERROR_SUCCESS on success.
        /// </summary>
        DWORD ErrorCode = ERROR_SUCCESS;

        /// <summary>
        /// Indicates whether the operation completed without a Win32 error.
        /// </summary>
        /// <returns>
        /// True when ErrorCode is ERROR_SUCCESS.
        /// </returns>
        bool Succeeded( ) const noexcept { return ErrorCode == ERROR_SUCCESS; }

        /// <summary>
        /// Indicates whether a read reached end of stream.
        /// </summary>
        /// <returns>
        /// True for a broken pipe or a successful zero-byte read of a non-empty buffer.
        /// </returns>
        bool EndOfStream( ) const noexcept
        {
            return ErrorCode == ERROR_BROKEN_PIPE || ( ErrorCode == ERROR_SUCCESS && BytesRequested != 0 && BytesTransferred == 0 );
        }
    };

    /// <summary>
    /// Represents a Windows process and its associated native handles.
    /// </summary>
    /// <remarks>
    /// Closing the wrapper never terminates the process. This implementation 
    /// is local-process and synchronous-first; it does not yet provide .NET 
    /// shell execution, credential launch, asynchronous text output events, 
    /// process/module/thread object collections, or automatic exit watching. 
    /// Exited is raised once only when a wait method observes termination.
    /// Standard streams are byte-oriented IO::FileStream objects for internally
    /// created pipes; templated accessors expose their common SystemStream operations
    /// through borrowed views for any CRTP SystemStream-derived type. Asynchronous
    /// stream operations are dispatched through IO::Context workers and use blocking
    /// handle I/O. Externally bound SystemStream-compatible handles remain owned and
    /// accessed by the caller. Process information can be unavailable
    /// due to Windows security or process lifetime races.
    /// </remarks>
    class Process : public WaitableHandle
    {
    public:
        /// <summary>
        /// A non-owning SystemStream view over one of this Process object's redirected standard handles.
        /// </summary>
        /// <typeparam name="StreamT">
        /// A stream class derived from IO::SystemStream&lt;StreamT&gt;.
        /// </typeparam>
        /// <remarks>
        /// The type parameter selects a compatible CRTP stream family. The view provides the common
        /// SystemStream operations, but not StreamT-specific extensions.
        /// </remarks>
        template<typename StreamT>
        requires std::derived_from<StreamT, IO::SystemStream<StreamT>>
        class StreamView final : public IO::SystemStream<StreamView<StreamT>>
        {
            using Base = IO::SystemStream<StreamView<StreamT>>;
            friend class Process;
            bool ownsHandle_;

            explicit StreamView( HANDLE handle, bool ownsHandle ) noexcept
                : Base( handle ), ownsHandle_( ownsHandle )
            {
            }
        public:
            /// <summary>
            /// Constructs an owning stream view from a native handle.
            /// </summary>
            /// <param name="handle">
            /// An open handle whose ownership is transferred to the view.
            /// </param>
            explicit StreamView( HANDLE handle ) noexcept
                : Base( handle ), ownsHandle_( true )
            {
            }

            /// <summary>
            /// Gets the CRTP stream type used to select this common SystemStream view.</summary>
            using StreamType = StreamT;

            /// <summary>
            /// Moves a borrowed or owning standard-stream view.
            /// </summary>
            /// <param name="other">
            /// The view to move from.
            /// </param>
            StreamView( StreamView&& other ) noexcept
                : Base( std::move( other ) ), ownsHandle_( std::exchange( other.ownsHandle_, false ) )
            {
            }

            /// <summary>
            /// Closes this view's handle only when it owns the handle.
            /// </summary>
            ~StreamView( )
            {
                if ( ownsHandle_ )
                {
                    auto handle = this->DetachHandle( );
                    if ( handle && handle != INVALID_HANDLE_VALUE ) CloseHandle( handle );
                }
                else
                {
                    this->AbandonHandle( );
                }
            }
            /// <summary>
            /// Move-assigns a borrowed or owning standard-stream view.
            /// </summary>
            /// <param name="other">
            /// The view to move from.
            /// </param>
            /// <returns>
            /// This view.
            /// </returns>
            StreamView& operator=( StreamView&& other ) noexcept
            {
                Base::operator=( std::move( other ) );
                std::swap( ownsHandle_, other.ownsHandle_ );
                return *this;
            }

        };

    private:
        DWORD processId_;
        Core::Thread primaryThread_;
        IO::FileStream standardInput_;
        IO::FileStream standardOutput_;
        IO::FileStream standardError_;
        mutable std::atomic<bool> exitEventRaised_;
        void RaiseExited( ) const;
        void EnsureProcessHandle( ) const;
        HCC_EXPORT void QueueAsyncStreamOperation( const std::shared_ptr<IO::Context>& context, const IO::FileStream& stream, std::shared_ptr<std::vector<Byte>> buffer, std::function<void( ProcessIOResult )> completion, bool read ) const;

        /// <summary>
        /// Attaches a standard stream to this process.
        /// </summary>
        /// <param name="stream">
        /// The file stream to attach.
        /// </param>
        /// <returns>
        /// A view of the attached stream.
        /// </returns>
        template<typename StreamT>
        requires std::derived_from<StreamT, IO::SystemStream<StreamT>>
        static StreamView<StreamT> AttachStream( const IO::FileStream& stream )
        {
            if ( !stream )
            {
                throw InvalidOperationException( L"The requested standard stream was not redirected." );
            }
            return StreamView<StreamT>( stream.Handle( ), false );
        }
    public:
        using Base = WaitableHandle;

        /// <summary>
        /// Callback receiving the result of an asynchronous standard-stream operation.
        /// </summary>
        using AsyncIOCallback = std::function<void( ProcessIOResult )>;

        /// <summary>
        /// Raised when the process exits.
        /// </summary>
        Signal<void( Process& )> Exited;

        Process( ) noexcept
            : processId_( 0 ), exitEventRaised_( false )
        { }

        /// <summary>
        /// Starts a process using the supplied options.
        /// </summary>
        /// <param name="options">
        /// Executable, arguments, environment, and redirection settings.
        /// </param>
        explicit HCC_EXPORT Process( const ProcessOptions& options );
        
        /// <summary>
        /// Opens a process by identifier.
        /// </summary>
        /// <param name="processId">
        /// The local process identifier.
        /// </param>
        /// <param name="desiredAccess">
        /// Requested Windows process access rights.
        /// </param>
        HCC_EXPORT explicit Process( DWORD processId, ProcessAccessRights desiredAccess = ProcessAccessRights::ReadLimitedInformation | ProcessAccessRights::Terminate | ProcessAccessRights::Synchronize );

        HCC_EXPORT Process( Process&& other ) noexcept;
        HCC_EXPORT Process& operator = ( Process&& other ) noexcept;

        /// <summary>
        /// Starts a process and returns its wrapper.
        /// </summary>
        /// <param name="options">
        /// Process startup options.
        /// </param>
        /// <returns>
        /// The started process.
        /// </returns>
        static Process Start( const ProcessOptions& options ) 
        { 
            return Process( options ); 
        }
        
        /// <summary>
        /// Opens a process by identifier.
        /// </summary>
        /// <param name="processId">
        /// The local process identifier.
        /// </param>
        /// <returns>
        /// An opened process wrapper.
        /// </returns>
        static Process GetProcessById( DWORD processId ) 
        { 
            return Process( processId ); 
        }
        
        /// <summary>
        /// Enumerates processes accessible through the default query rights.
        /// </summary>
        /// <returns>
        /// Process wrappers for processes successfully opened from the snapshot.
        /// </returns>
        HCC_EXPORT static std::vector<Process> GetProcesses( );

        /// <summary>
        /// Gets the primary thread.    
        /// </summary>
        /// <returns>
        /// A constant reference to the primary thread.
        /// </returns>
        const Core::Thread& PrimaryThread( ) const noexcept 
        { 
            return primaryThread_; 
        }
        
        /// <summary>
        /// Gets the local process identifier.
        /// </summary>
        /// <returns>
        /// The local process identifier.
        /// </returns>
        DWORD ProcessId( ) const noexcept 
        { 
            return processId_; 
        }
        
        /// <summary>
        /// Gets the fully qualified executable image path.
        /// </summary>
        HCC_EXPORT WideString ExecutableFilename( ) const;

        /// <summary>
        /// Gets the executable base name without its extension.
        /// </summary>
        HCC_EXPORT WideString ProcessName( ) const;
        
        /// <summary>
        /// Indicates whether the process handle is signaled.
        /// </summary>
        HCC_EXPORT bool HasExited( ) const;
        
        /// <summary>
        /// Gets the process exit code.
        /// </summary>
        HCC_EXPORT DWORD ExitCode( ) const;
        
        /// <summary>
        /// Waits for process termination up to a millisecond timeout.
        /// </summary>
        /// <param name="timeoutInMillis">
        /// Timeout in milliseconds, or INFINITE.
        /// </param>
        /// <returns>
        /// True if the process exited before the timeout.
        /// </returns>
        HCC_EXPORT bool WaitForExit( UInt32 timeoutInMillis = INFINITE ) const;
        
        /// <summary>
        /// Waits for process termination up to a duration.
        /// </summary>
        /// <param name="timeout">
        /// Maximum wait duration.
        /// </param>
        /// <returns>
        /// True if the process exited before the timeout.
        /// </returns>
        bool WaitForExit( const TimeSpan& timeout ) const;
        
        /// <summary>
        /// Terminates this process, optionally terminating descendants 
        /// found in a process snapshot.
        /// </summary>
        /// <param name="entireProcessTree">
        /// True to terminate snapshotted descendants before this process.
        /// </param>
        HCC_EXPORT void Kill( bool entireProcessTree = false ) const;
        
        /// <summary>
        /// Gets the first visible top-level window owned by the process.
        /// </summary>
        HCC_EXPORT HWND MainWindowHandle( ) const;
        
        /// <summary>
        /// Posts WM_CLOSE to the process main window when one is found.
        /// </summary>
        /// <returns>
        /// True if a close message was posted; otherwise false.
        /// </returns>
        HCC_EXPORT bool CloseMainWindow( ) const;

        /// <summary>
        /// Waits for a GUI process to become idle.
        /// </summary>
        /// <param name="timeoutInMillis">
        /// Timeout in milliseconds, or INFINITE.
        /// </param>
        /// <returns>
        /// True if input becomes idle before the timeout.
        /// </returns>
        HCC_EXPORT bool WaitForInputIdle( UInt32 timeoutInMillis = INFINITE ) const;
        
        /// <summary>
        /// Gets selected working-set and pagefile counters.
        /// </summary>
        HCC_EXPORT ProcessMemoryInfo MemoryInfo( ) const;
        
        /// <summary>
        /// Gets accessible local processes whose process name matches the supplied name.
        /// </summary>
        /// <param name="processName">
        /// The process name without its executable extension.
        /// </param>
        /// <returns>
        /// Matching process wrappers.
        /// </returns>
        HCC_EXPORT static std::vector<Process> GetProcessesByName( const WideString& processName );
        
        /// <summary>
        /// Gets the process priority class.
        /// </summary>
        HCC_EXPORT ProcessPriorityClass PriorityClass( ) const;
        
        /// <summary>
        /// Sets the process priority class.
        /// </summary>
        /// <param name="priorityClass">
        /// The desired Windows priority class.
        /// </param>
        HCC_EXPORT void SetPriorityClass( ProcessPriorityClass priorityClass ) const;
        
        /// <summary>
        /// Gets the process creation time.
        /// </summary>
        HCC_EXPORT DateTime StartTime( ) const;
        
        /// <summary>
        /// Gets the process exit time, or throws while it is running.
        /// </summary>
        HCC_EXPORT DateTime ExitTime( ) const;
        
        /// <summary>
        /// Gets accumulated kernel execution time.
        /// </summary>
        HCC_EXPORT TimeSpan KernelTime( ) const;
        
        /// <summary>
        /// Gets accumulated user execution time.
        /// </summary>
        HCC_EXPORT TimeSpan UserTime( ) const;
        
        /// <summary>
        /// Gets accumulated kernel and user execution time.
        /// </summary>
        HCC_EXPORT TimeSpan TotalProcessorTime( ) const;
        
        /// <summary>
        /// Gets the process session identifier.
        /// </summary>
        HCC_EXPORT UInt32 SessionId( ) const;
        
        /// <summary>
        /// Gets the process affinity mask.
        /// </summary>
        HCC_EXPORT DWORD_PTR ProcessorAffinity( ) const;
        
        /// <summary>
        /// Sets the process affinity mask.
        /// </summary>
        /// <param name="affinity">
        /// A nonzero subset of the available system processor mask.
        /// </param>
        HCC_EXPORT void SetProcessorAffinity( DWORD_PTR affinity ) const;
        
        /// <summary>
        /// Gets thread identifiers from a Tool Help snapshot.
        /// </summary>
        HCC_EXPORT std::vector<DWORD> ThreadIds( ) const;
        
        /// <summary>
        /// Gets module image paths from a Tool Help snapshot.
        /// </summary>
        HCC_EXPORT std::vector<WideString> ModuleFilenames( ) const;
        
        /// <summary>
        /// Gets the internally created redirected standard-input stream as a borrowed SystemStream view.
        /// </summary>
        /// <typeparam name="StreamT">A stream class derived from IO::SystemStream&lt;StreamT&gt;.</typeparam>
        /// <returns>A non-owning stream view valid only while this Process retains its redirected handle.</returns>
        /// <remarks>
        /// Destroying the returned view does not close the process handle. Do not detach its handle or use it after Process::Close.
        /// </remarks>
        template<typename StreamT>
        requires std::derived_from<StreamT, IO::SystemStream<StreamT>>
        StreamView<StreamT> StandardInput( ) const
        {
            return AttachStream<StreamT>( standardInput_ );
        }

        /// <summary>
        /// Gets the internally created redirected standard-output stream as a borrowed SystemStream view.
        /// </summary>
        /// <typeparam name="StreamT">A stream class derived from IO::SystemStream&lt;StreamT&gt;.</typeparam>
        /// <returns>A non-owning stream view valid only while this Process retains its redirected handle.</returns>
        /// <remarks>
        /// Destroying the returned view does not close the process handle. Do not detach its handle or use it after Process::Close.
        /// </remarks>
        template<typename StreamT>
        requires std::derived_from<StreamT, IO::SystemStream<StreamT>>
        StreamView<StreamT> StandardOutput( ) const
        {
            return AttachStream<StreamT>( standardOutput_ );
        }

        /// <summary>
        /// Gets the internally created redirected standard-error stream as a borrowed SystemStream view.
        /// </summary>
        /// <typeparam name="StreamT">A stream class derived from IO::SystemStream&lt;StreamT&gt;.</typeparam>
        /// <returns>A non-owning stream view valid only while this Process retains its redirected handle.</returns>
        /// <remarks>
        /// Destroying the returned view does not close the process handle. Do not detach its handle or use it after Process::Close.
        /// </remarks>
        template<typename StreamT>
        requires std::derived_from<StreamT, IO::SystemStream<StreamT>>
        StreamView<StreamT> StandardError( ) const
        {
            return AttachStream<StreamT>( standardError_ );
        }

        /// <summary>
        /// Gets the internally created redirected standard-input stream.
        /// </summary>
        HCC_EXPORT IO::FileStream& StandardInput( );

        /// <summary>
        /// Gets the internally created redirected standard-output stream.
        /// </summary>
        HCC_EXPORT IO::FileStream& StandardOutput( );

        /// <summary>
        /// Gets the internally created redirected standard-error stream.
        /// </summary>
        HCC_EXPORT IO::FileStream& StandardError( );

        /// <summary>Schedules a read from redirected standard output on an IO::Context worker.</summary>
        /// <param name="context">A started I/O context that will execute the blocking read and callback.</param>
        /// <param name="buffer">Shared storage for the bytes read; its size must not exceed MAXDWORD.</param>
        /// <param name="completion">Callback invoked on a context worker with the byte count or Win32 error.</param>
        /// <remarks>
        /// The callback runs on a context worker. The operation retains a duplicate handle and the buffer until completion.
        /// A partial transfer is reported as-is. This uses synchronous Win32 I/O inside Context::Async, so a pending read
        /// occupies one context worker until data or EOF arrives; it cannot be cancelled independently. The context must
        /// have available workers for all pending operations and must not be stopped while a blocking operation is outstanding.
        /// An empty context, buffer, or callback is rejected before scheduling.
        /// </remarks>
        HCC_EXPORT void AsyncReadStandardOutput( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const;

        /// <summary>Schedules a read from redirected standard error on an IO::Context worker.</summary>
        /// <param name="context">A started I/O context that will execute the blocking read and callback.</param>
        /// <param name="buffer">Shared storage for the bytes read; its size must not exceed MAXDWORD.</param>
        /// <param name="completion">Callback invoked on a context worker with the byte count or Win32 error.</param>
        /// <remarks>
        /// The callback runs on a context worker. The operation retains a duplicate handle and the buffer until completion.
        /// A partial transfer is reported as-is. This uses synchronous Win32 I/O inside Context::Async, so a pending read
        /// occupies one context worker until data or EOF arrives; it cannot be cancelled independently. The context must
        /// have available workers for all pending operations and must not be stopped while a blocking operation is outstanding.
        /// An empty context, buffer, or callback is rejected before scheduling.
        /// </remarks>
        HCC_EXPORT void AsyncReadStandardError( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const;

        /// <summary>Schedules a write to redirected standard input on an IO::Context worker.</summary>
        /// <param name="context">A started I/O context that will execute the blocking write and callback.</param>
        /// <param name="buffer">Shared storage containing bytes to write; its size must not exceed MAXDWORD.</param>
        /// <param name="completion">Callback invoked on a context worker with the byte count or Win32 error.</param>
        /// <remarks>
        /// The callback runs on a context worker. The operation retains a duplicate handle and the buffer until completion.
        /// A partial transfer is reported as-is. This uses synchronous Win32 I/O inside Context::Async, so a pending write
        /// occupies one context worker until the child reads or closes its input; it cannot be cancelled independently. The
        /// context must have available workers for all pending operations and must not be stopped while an operation is outstanding.
        /// An empty context, buffer, or callback is rejected before scheduling.
        /// </remarks>
        HCC_EXPORT void AsyncWriteStandardInput( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const;

        /// <summary>
        /// Closes the process and releases all associated resources.
        /// </summary>
        HCC_EXPORT void Close( ) noexcept;
    };
}

#endif
