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
#include "HCCProcess.h"
#include <tlhelp32.h>
#include <psapi.h>
#include <map>

#pragma comment(lib, "Psapi.lib")

namespace Harlinn::Common::Core
{
    namespace
    {
        class ScopedHandle
        {
            HANDLE handle_;
        public:
            explicit ScopedHandle( HANDLE handle = nullptr ) noexcept 
                : handle_( handle ) 
            { }

            ~ScopedHandle( ) 
            { 
                if ( handle_ && handle_ != INVALID_HANDLE_VALUE )
                {
                    CloseHandle( handle_ );
                }
            }
            ScopedHandle( const ScopedHandle& ) = delete;
            ScopedHandle& operator=( const ScopedHandle& ) = delete;
            ScopedHandle( ScopedHandle&& other ) noexcept 
                : handle_( other.Release( ) ) 
            { }

            ScopedHandle& operator=( ScopedHandle&& other ) noexcept
            {
                if ( this != &other )
                {
                    if ( handle_ && handle_ != INVALID_HANDLE_VALUE ) 
                    {
                        CloseHandle( handle_ );
                    }
                    handle_ = other.Release( );
                }
                return *this;
            }
            HANDLE Get( ) const noexcept 
            { 
                return handle_; 
            }
            HANDLE Release( ) noexcept 
            { 
                auto result = handle_; 
                handle_ = nullptr; 
                return result; 
            }
        };

        bool ContainsNul( const WideString& value )
        {
            return value.Contains( L'\0' );
        }

        WideString QuoteArgument( const WideString& argument )
        {
            if ( !argument.empty( ) && argument.find_first_of( L" \t\n\v\"" ) == WideString::npos ) return argument;
            WideString result( L"\"" );
            size_t backslashes = 0;
            for ( wchar_t character : argument )
            {
                if ( character == L'\\' )
                {
                    ++backslashes;
                }
                else if ( character == L'"' )
                {
                    result.append( backslashes * 2 + 1, L'\\' );
                    result.push_back( L'"' );
                    backslashes = 0;
                }
                else
                {
                    result.append( backslashes, L'\\' );
                    backslashes = 0;
                    result.push_back( character );
                }
            }
            result.append( backslashes * 2, L'\\' );
            result.push_back( L'"' );
            return result;
        }

        WideString MakeCommandLine( const ProcessOptions& options )
        {
            WideString result;
            if ( !options.ApplicationName( ).empty( ) ) result = QuoteArgument( options.ApplicationName( ) );
            if ( !options.CommandLine( ).empty( ) )
            {
                if ( !result.empty( ) ) 
                {
                    result.push_back( L' ' );
                }
                result.append( options.CommandLine( ) );
                return result;
            }
            for ( const auto& argument : options.Arguments( ) )
            {
                if ( ContainsNul( argument ) )
                {
                    throw ArgumentException( L"An argument contains an embedded NUL.", L"arguments" );
                }
                if ( !result.empty( ) )
                {
                    result.push_back( L' ' );
                }
                result.append( QuoteArgument( argument ) );
            }
            if ( result.empty( ) )
            {
                throw ArgumentException( L"A command line or executable name is required.", L"options" );
            }
            return result;
        }

        std::vector<wchar_t> MakeEnvironmentBlock( const ProcessOptions& options )
        {
            if ( options.EnvironmentVariables( ).empty( ) && options.Environment( ).empty( ) )
            {
                return {};
            }
            if ( options.EnvironmentVariables( ).empty( ) && !options.Environment( ).empty( ) )
            {
                const auto& raw = options.Environment( );
                auto last = raw.size( );
                if ( last < 2 || raw[ last - 1 ] != L'\0' || raw[ last - 2 ] != L'\0' )
                {
                    throw ArgumentException( L"A raw Unicode environment block must end with two NUL characters.", L"environment" );
                }
                return std::vector<wchar_t>( raw.begin( ), raw.end( ) );
            }

            std::map<WideString, WideString, decltype( []( const WideString& left, const WideString& right )
            {
                return CompareStringOrdinal( left.c_str( ), -1, right.c_str( ), -1, TRUE ) == CSTR_LESS_THAN;
            } )> variables;

            if ( options.Environment( ).empty( ) )
            {
                LPWCH environment = GetEnvironmentStringsW( );
                if ( !environment )
                {
                    ThrowLastOSError( );
                }
                for ( const wchar_t* item = environment; *item; item += wcslen( item ) + 1 )
                {
                    const wchar_t* separator = wcschr( item + ( item[0] == L'=' ? 1 : 0 ), L'=' );
                    if ( separator )
                    {
                        variables[ WideString( item, separator ) ] = WideString( separator + 1 );
                    }
                }
                FreeEnvironmentStringsW( environment );
            }
            else
            {
                const auto& raw = options.Environment( );
                if ( raw.size( ) < 2 || raw[ raw.size( ) - 1 ] != L'\0' || raw[ raw.size( ) - 2 ] != L'\0' )
                {
                    throw ArgumentException( L"A raw Unicode environment block must end with two NUL characters.", L"environment" );
                }
                for ( size_t offset = 0; offset + 1 < raw.size( ) && raw[offset]; )
                {
                    const auto end = raw.find( L'\0', offset );
                    if ( end == WideString::npos )
                    {
                        break;
                    }
                    auto entry = raw.substr( offset, end - offset );
                    const auto separator = entry.find( L'=', entry.size( ) && entry[0] == L'=' ? 1 : 0 );
                    if ( separator != WideString::npos ) 
                    {
                        variables[entry.substr( 0, separator )] = entry.substr( separator + 1 );
                    }
                    offset = end + 1;
                }
            }
            for ( const auto& [name, value] : options.EnvironmentVariables( ) )
            {
                variables[ name ] = value;
            }
            std::vector<wchar_t> result;
            for ( const auto& [name, value] : variables )
            {
                result.insert( result.end( ), name.begin( ), name.end( ) );
                result.push_back( L'=' );
                result.insert( result.end( ), value.begin( ), value.end( ) );
                result.push_back( L'\0' );
            }
            result.push_back( L'\0' );
            if ( result.size( ) == 1 ) 
            {
                result.push_back( L'\0' );
            }
            if ( result.size( ) > 32767 ) 
            {
                throw ArgumentException( L"The Unicode environment block exceeds the Windows process limit.", L"environment" );
            }
            return result;
        }

        HANDLE OpenProcessForId( DWORD processId, ProcessAccessRights rights )
        {
            HANDLE handle = OpenProcess( static_cast<DWORD>( rights ), FALSE, processId );
            if ( !handle ) ThrowLastOSError( );
            return handle;
        }

        DateTime ToDateTime( const FILETIME& time )
        {
            ULARGE_INTEGER value{};
            value.LowPart = time.dwLowDateTime;
            value.HighPart = time.dwHighDateTime;
            return DateTime( static_cast<Int64>( value.QuadPart ) + DateTime::FileTimeOffset );
        }

        TimeSpan ToTimeSpan( const FILETIME& time )
        {
            ULARGE_INTEGER value{};
            value.LowPart = time.dwLowDateTime;
            value.HighPart = time.dwHighDateTime;
            return TimeSpan( static_cast<Int64>( value.QuadPart ) );
        }

        HWND FindMainWindow( DWORD processId )
        {
            struct WindowSearch { DWORD processId; HWND window; } search{ processId, nullptr };
            EnumWindows( []( HWND window, LPARAM parameter ) -> BOOL
            {
                auto* search = reinterpret_cast<WindowSearch*>( parameter );
                DWORD ownerProcess = 0;
                GetWindowThreadProcessId( window, &ownerProcess );
                if ( ownerProcess == search->processId && IsWindowVisible( window ) && !GetWindow( window, GW_OWNER ) )
                {
                    search->window = window;
                    return FALSE;
                }
                return TRUE;
            }, reinterpret_cast<LPARAM>( &search ) );
            return search.window;
        }
    }

    Process::Process( const ProcessOptions& options )
        : processId_( 0 ), exitEventRaised_( false )
    {
        if ( ( options.RedirectStandardInput( ) || options.RedirectStandardOutput( ) || options.RedirectStandardError( ) ) && options.InheritHandles( ) )
        {
            throw ArgumentException( L"Handle inheritance cannot be combined with isolated standard-stream redirection.", L"options" );
        }

        WideString commandLineText = MakeCommandLine( options );
        if ( ContainsNul( commandLineText ) ) 
        {
            throw ArgumentException( L"The command line contains an embedded NUL.", L"commandLine" );
        }
        if ( commandLineText.size( ) >= 32767 )
        {
            throw ArgumentException( L"The command line exceeds the Windows process limit.", L"commandLine" );
        }
        std::vector<wchar_t> commandLine( commandLineText.begin( ), commandLineText.end( ) );
        commandLine.push_back( L'\0' );
        auto environment = MakeEnvironmentBlock( options );
        const auto applicationName = options.ApplicationName( ).empty( ) ? nullptr : options.ApplicationName( ).c_str( );
        const auto currentDirectory = options.CurrentDirectory( ).empty( ) ? nullptr : options.CurrentDirectory( ).c_str( );
        auto creationFlags = static_cast<DWORD>( options.CreationFlags( ) );
        if ( !environment.empty( ) )
        {
            creationFlags |= CREATE_UNICODE_ENVIRONMENT;
        }

        ScopedHandle childInput, parentInput, parentOutput, childOutput, parentError, childError;
        SECURITY_ATTRIBUTES pipeAttributes{ sizeof( SECURITY_ATTRIBUTES ), nullptr, TRUE };
        std::vector<HANDLE> inheritedHandles;
        std::vector<ScopedHandle> duplicatedStandardHandles;
        HANDLE childStandardInput = nullptr, childStandardOutput = nullptr, childStandardError = nullptr;
        auto createPipe = [&]( ScopedHandle& parent, ScopedHandle& child, bool parentReads )
        {
            HANDLE readHandle = nullptr, writeHandle = nullptr;
            if ( !CreatePipe( &readHandle, &writeHandle, &pipeAttributes, 0 ) )
            {
                ThrowLastOSError( );
            }
            ScopedHandle readGuard( readHandle ), writeGuard( writeHandle );
            HANDLE parentHandle = parentReads ? readHandle : writeHandle;
            HANDLE childHandle = parentReads ? writeHandle : readHandle;
            if ( !SetHandleInformation( parentHandle, HANDLE_FLAG_INHERIT, 0 ) )
            {
                ThrowLastOSError( );
            }
            if ( parentReads )
            {
                parent = ScopedHandle( readGuard.Release( ) );
                child = ScopedHandle( writeGuard.Release( ) );
            }
            else
            {
                parent = ScopedHandle( writeGuard.Release( ) );
                child = ScopedHandle( readGuard.Release( ) );
            }
            inheritedHandles.push_back( child.Get( ) );
        };
        if ( options.RedirectStandardInput( ) && !options.StandardInputHandle( ) ) 
        {
            createPipe( parentInput, childInput, false );
        }
        if ( options.RedirectStandardOutput( ) && !options.StandardOutputHandle( ) ) 
        {
            createPipe( parentOutput, childOutput, true );
        }
        if ( options.RedirectStandardError( ) && !options.StandardErrorHandle( ) )
        {
            createPipe( parentError, childError, true );
        }

        auto duplicateForChild = [&]( HANDLE source ) -> HANDLE
        {
            if ( !source || source == INVALID_HANDLE_VALUE )
            {
                return nullptr;
            }
            HANDLE duplicate = nullptr;
            if ( !DuplicateHandle( GetCurrentProcess( ), source, GetCurrentProcess( ), &duplicate, 0, TRUE, DUPLICATE_SAME_ACCESS ) ) 
            {
                ThrowLastOSError( );
            }
            duplicatedStandardHandles.emplace_back( duplicate );
            inheritedHandles.push_back( duplicate );
            return duplicate;
        };
        const bool configureStandardHandles = options.RedirectStandardInput( ) || options.RedirectStandardOutput( ) || options.RedirectStandardError( );
        if ( configureStandardHandles )
        {
            childStandardInput = options.RedirectStandardInput( ) ? ( options.StandardInputHandle( ) ? duplicateForChild( options.StandardInputHandle( ) ) : childInput.Get( ) ) : duplicateForChild( GetStdHandle( STD_INPUT_HANDLE ) );
            childStandardOutput = options.RedirectStandardOutput( ) ? ( options.StandardOutputHandle( ) ? duplicateForChild( options.StandardOutputHandle( ) ) : childOutput.Get( ) ) : duplicateForChild( GetStdHandle( STD_OUTPUT_HANDLE ) );
            childStandardError = options.RedirectStandardError( ) ? ( options.StandardErrorHandle( ) ? duplicateForChild( options.StandardErrorHandle( ) ) : childError.Get( ) ) : duplicateForChild( GetStdHandle( STD_ERROR_HANDLE ) );
        }

        PROCESS_INFORMATION processInformation{};
        BOOL created = FALSE;
        if ( inheritedHandles.empty( ) )
        {
            STARTUPINFOW startupInfo = options.StartupInfo( );
            startupInfo.cb = sizeof( startupInfo );
            created = CreateProcessW( applicationName, commandLine.data( ), options.ProcessAttributes( ), options.ThreadAttributes( ), options.InheritHandles( ), creationFlags, environment.empty( ) ? nullptr : environment.data( ), currentDirectory, &startupInfo, &processInformation );
        }
        else
        {
            SIZE_T attributeListSize = 0;
            InitializeProcThreadAttributeList( nullptr, 1, 0, &attributeListSize );
            std::vector<std::byte> attributeStorage( attributeListSize );
            auto* attributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>( attributeStorage.data( ) );
            if ( !InitializeProcThreadAttributeList( attributeList, 1, 0, &attributeListSize ) ) 
            {
                ThrowLastOSError( );
            }
            struct AttributeListGuard { LPPROC_THREAD_ATTRIBUTE_LIST value; ~AttributeListGuard( ) { DeleteProcThreadAttributeList( value ); } } attributeGuard{ attributeList };
            if ( !UpdateProcThreadAttribute( attributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inheritedHandles.data( ), inheritedHandles.size( ) * sizeof( HANDLE ), nullptr, nullptr ) )
            {
                ThrowLastOSError( );
            }
            STARTUPINFOEXW startupInfo{};
            startupInfo.StartupInfo = options.StartupInfo( );
            startupInfo.StartupInfo.cb = sizeof( startupInfo );
            startupInfo.StartupInfo.dwFlags |= STARTF_USESTDHANDLES;
            startupInfo.StartupInfo.hStdInput = childStandardInput;
            startupInfo.StartupInfo.hStdOutput = childStandardOutput;
            startupInfo.StartupInfo.hStdError = childStandardError;
            startupInfo.lpAttributeList = attributeList;
            created = CreateProcessW( applicationName, commandLine.data( ), options.ProcessAttributes( ), options.ThreadAttributes( ), TRUE, creationFlags | EXTENDED_STARTUPINFO_PRESENT, environment.empty( ) ? nullptr : environment.data( ), currentDirectory, &startupInfo.StartupInfo, &processInformation );
        }
        if ( !created )
        {
            ThrowLastOSError( );
        }
        ScopedHandle processGuard( processInformation.hProcess );
        ScopedHandle threadGuard( processInformation.hThread );
        processId_ = processInformation.dwProcessId;
        SetHandle( processGuard.Release( ) );
        primaryThread_ = Thread( threadGuard.Release( ), static_cast<UInt32>( processInformation.dwThreadId ) );
        if ( parentInput.Get( ) ) 
        {
            standardInput_ = IO::FileStream( parentInput.Release( ) );
        }
        if ( parentOutput.Get( ) ) 
        {
            standardOutput_ = IO::FileStream( parentOutput.Release( ) );
        }
        if ( parentError.Get( ) )
        {
            standardError_ = IO::FileStream( parentError.Release( ) );
        }
    }

    Process::Process( DWORD processId, ProcessAccessRights desiredAccess )
        : processId_( processId ), exitEventRaised_( false )
    {
        if ( processId == 0 )
        {
            throw ArgumentException( L"Process identifier must be nonzero.", L"processId" );
        }
        SetHandle( OpenProcessForId( processId, desiredAccess ) );
    }

    Process::Process( Process&& other ) noexcept
        : Base( std::move( other ) ), processId_( std::exchange( other.processId_, 0 ) ), primaryThread_( std::move( other.primaryThread_ ) ), standardInput_( std::move( other.standardInput_ ) ), standardOutput_( std::move( other.standardOutput_ ) ), standardError_( std::move( other.standardError_ ) ), exitEventRaised_( other.exitEventRaised_.load( std::memory_order_acquire ) )
    {
    }

    Process& Process::operator=( Process&& other ) noexcept
    {
        if ( this != &other )
        {
            Close( );
            Base::operator=( std::move( other ) );
            processId_ = std::exchange( other.processId_, 0 );
            primaryThread_ = std::move( other.primaryThread_ );
            standardInput_ = std::move( other.standardInput_ );
            standardOutput_ = std::move( other.standardOutput_ );
            standardError_ = std::move( other.standardError_ );
            exitEventRaised_.store( other.exitEventRaised_.load( std::memory_order_acquire ), std::memory_order_release );
        }
        return *this;
    }

    void Process::EnsureProcessHandle( ) const
    {
        if ( !GetHandle( ) || !processId_ )
        {
            throw InvalidOperationException( L"The Process object is not associated with an open process." );
        }
    }

    void Process::RaiseExited( ) const
    {
        bool expected = false;
        if ( exitEventRaised_.compare_exchange_strong( expected, true, std::memory_order_acq_rel ) )
        {
            Exited( const_cast< Process& >( *this ) );
        }
    }

    std::vector<Process> Process::GetProcesses( )
    {
        ScopedHandle snapshot( CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 ) );
        if ( snapshot.Get( ) == INVALID_HANDLE_VALUE ) ThrowLastOSError( );
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof( entry );
        std::vector<Process> result;
        if ( !Process32FirstW( snapshot.Get( ), &entry ) )
        {
            if ( GetLastError( ) == ERROR_NO_MORE_FILES )
            {
                return result;
            }
            ThrowLastOSError( );
        }
        do
        {
            HANDLE process = OpenProcess( SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID );
            if ( process )
            {
                Process value;
                value.processId_ = entry.th32ProcessID;
                value.SetHandle( process );
                result.push_back( std::move( value ) );
            }
        } while ( Process32NextW( snapshot.Get( ), &entry ) );
        if ( GetLastError( ) != ERROR_NO_MORE_FILES )
        {
            ThrowLastOSError( );
        }
        return result;
    }

    WideString Process::ExecutableFilename( ) const
    {
        EnsureProcessHandle( );
        std::vector<wchar_t> buffer( 512 );
        for ( ;; )
        {
            DWORD length = static_cast<DWORD>( buffer.size( ) );
            if ( QueryFullProcessImageNameW( GetHandle( ), 0, buffer.data( ), &length ) )
            {
                return WideString( buffer.data( ), length );
            }
            auto error = GetLastError( );
            if ( error != ERROR_INSUFFICIENT_BUFFER || buffer.size( ) >= 32768 )
            {
                SetLastError( error ), ThrowLastOSError( );
            }
            buffer.resize( (std::min)( buffer.size( ) * 2, size_t(32768) ) );
        }
    }

    WideString Process::ProcessName( ) const
    {
        auto path = ExecutableFilename( );
        auto separator = path.find_last_of( L"\\/" );
        auto name = separator == WideString::npos ? path : path.substr( separator + 1 );
        auto extension = name.find_last_of( L"." );
        if ( extension != WideString::npos )
        {
            name.resize( extension );
        }
        return name;
    }

    bool Process::HasExited( ) const
    {
        EnsureProcessHandle( );
        auto result = WaitForSingleObject( GetHandle( ), 0 );
        if ( result == WAIT_FAILED )
        {
            ThrowLastOSError( );
        }
        return result == WAIT_OBJECT_0;
    }

    DWORD Process::ExitCode( ) const
    {
        EnsureProcessHandle( );
        DWORD result = 0;
        if ( !GetExitCodeProcess( GetHandle( ), &result ) )
        {
            ThrowLastOSError( );
        }
        if ( result == STILL_ACTIVE && !HasExited( ) )
        {
            throw InvalidOperationException( L"The process has not exited." );
        }
        return result;
    }

    bool Process::WaitForExit( UInt32 timeoutInMillis ) const
    {
        EnsureProcessHandle( );
        auto result = Wait( timeoutInMillis );
        if ( result ) 
        {
            RaiseExited( );
        }
        return result;
    }

    bool Process::WaitForExit( const TimeSpan& timeout ) const
    {
        EnsureProcessHandle( );
        auto result = Wait( timeout );
        if ( result ) 
        {
            RaiseExited( );
        }
        return result;
    }

    void Process::Kill( bool entireProcessTree ) const
    {
        EnsureProcessHandle( );
        std::vector<DWORD> processIds;
        if ( entireProcessTree )
        {
            ScopedHandle snapshot( CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 ) );
            if ( snapshot.Get( ) == INVALID_HANDLE_VALUE )
            {
                ThrowLastOSError( );
            }
            std::map<DWORD, DWORD> parents;
            PROCESSENTRY32W entry{};
            entry.dwSize = sizeof( entry );
            if ( Process32FirstW( snapshot.Get( ), &entry ) )
            {
                do 
                { 
                    parents[entry.th32ProcessID] = entry.th32ParentProcessID; 
                } while ( Process32NextW( snapshot.Get( ), &entry ) );
            }
            std::vector<DWORD> pending{ processId_ };
            for ( size_t index = 0; index < pending.size( ); ++index )
            {
                for ( const auto& [child, parent] : parents )
                {
                    if ( parent == pending[ index ] )
                    {
                        pending.push_back( child );
                    }
                }
            }
            for ( auto iterator = pending.rbegin( ); iterator != pending.rend( ); ++iterator )
            {
                processIds.push_back( *iterator );
            }
        }
        else
        {
            processIds.push_back( processId_ );
        }
        for ( DWORD id : processIds )
        {
            HANDLE process = id == processId_ ? GetHandle( ) : OpenProcess( PROCESS_TERMINATE, FALSE, id );
            if ( !process )
            {
                auto error = GetLastError( );
                if ( error == ERROR_INVALID_PARAMETER )
                {
                    continue;
                }
                SetLastError( error );
                ThrowLastOSError( );
            }
            const BOOL terminated = TerminateProcess( process, 1 );
            const DWORD error = terminated ? ERROR_SUCCESS : GetLastError( );
            if ( id != processId_ )
            {
                CloseHandle( process );
            }
            if ( !terminated ) 
            { 
                SetLastError( error ); ThrowLastOSError( ); 
            }
        }
    }

    HWND Process::MainWindowHandle( ) const
    {
        EnsureProcessHandle( );
        return FindMainWindow( processId_ );
    }

    bool Process::CloseMainWindow( ) const
    {
        auto window = MainWindowHandle( );
        if ( !window )
        {
            return false;
        }
        if ( !PostMessageW( window, WM_CLOSE, 0, 0 ) )
        {
            ThrowLastOSError( );
        }
        return true;
    }

    bool Process::WaitForInputIdle( UInt32 timeoutInMillis ) const
    {
        EnsureProcessHandle( );
        auto result = ::WaitForInputIdle( GetHandle( ), timeoutInMillis );
        if ( result == 0 )
        {
            return true;
        }
        if ( result == WAIT_TIMEOUT )
        {
            return false;
        }
        ThrowLastOSError( );
    }

    ProcessMemoryInfo Process::MemoryInfo( ) const
    {
        EnsureProcessHandle( );
        PROCESS_MEMORY_COUNTERS_EX counters{};
        counters.cb = sizeof( counters );
        if ( !GetProcessMemoryInfo( GetHandle( ), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>( &counters ), sizeof( counters ) ) ) 
        {
            ThrowLastOSError( );
        }
        return { counters.PeakWorkingSetSize, counters.WorkingSetSize, counters.PagefileUsage, counters.PeakPagefileUsage, counters.PrivateUsage };
    }

    std::vector<Process> Process::GetProcessesByName( const WideString& processName )
    {
        auto processes = GetProcesses( );
        std::vector<Process> result;
        for ( auto& process : processes )
        {
            if ( CompareStringOrdinal( process.ProcessName( ).c_str( ), -1, processName.c_str( ), -1, TRUE ) == CSTR_EQUAL )
            {
                result.push_back( std::move( process ) );
            }
        }
        return result;
    }

    ProcessPriorityClass Process::PriorityClass( ) const
    {
        EnsureProcessHandle( );
        auto result = GetPriorityClass( GetHandle( ) );
        if ( !result )
        {
            ThrowLastOSError( );
        }
        return static_cast<ProcessPriorityClass>( result );
    }

    void Process::SetPriorityClass( ProcessPriorityClass priorityClass ) const
    {
        EnsureProcessHandle( );
        if ( !::SetPriorityClass( GetHandle( ), static_cast< DWORD >( priorityClass ) ) )
        {
            ThrowLastOSError( );
        }
    }

    DateTime Process::StartTime( ) const
    {
        EnsureProcessHandle( );
        FILETIME creation{}, exit{}, kernel{}, user{};
        if ( !GetProcessTimes( GetHandle( ), &creation, &exit, &kernel, &user ) )
        {
            ThrowLastOSError( );
        }
        return ToDateTime( creation );
    }

    DateTime Process::ExitTime( ) const
    {
        EnsureProcessHandle( );
        FILETIME creation{}, exit{}, kernel{}, user{};
        if ( !GetProcessTimes( GetHandle( ), &creation, &exit, &kernel, &user ) )
        {
            ThrowLastOSError( );
        }
        if ( !exit.dwLowDateTime && !exit.dwHighDateTime )
        {
            throw InvalidOperationException( L"The process has not exited." );
        }
        return ToDateTime( exit );
    }

    TimeSpan Process::KernelTime( ) const
    {
        EnsureProcessHandle( );
        FILETIME creation{}, exit{}, kernel{}, user{};
        if ( !GetProcessTimes( GetHandle( ), &creation, &exit, &kernel, &user ) )
        {
            ThrowLastOSError( );
        }
        return ToTimeSpan( kernel );
    }

    TimeSpan Process::UserTime( ) const
    {
        EnsureProcessHandle( );
        FILETIME creation{}, exit{}, kernel{}, user{};
        if ( !GetProcessTimes( GetHandle( ), &creation, &exit, &kernel, &user ) )
        {
            ThrowLastOSError( );
        }
        return ToTimeSpan( user );
    }

    TimeSpan Process::TotalProcessorTime( ) const
    {
        return KernelTime( ) + UserTime( );
    }

    UInt32 Process::SessionId( ) const
    {
        EnsureProcessHandle( );
        DWORD result = 0;
        if ( !ProcessIdToSessionId( processId_, &result ) )
        {
            ThrowLastOSError( );
        }
        return result;
    }

    DWORD_PTR Process::ProcessorAffinity( ) const
    {
        EnsureProcessHandle( );
        DWORD_PTR processMask = 0, systemMask = 0;
        if ( !GetProcessAffinityMask( GetHandle( ), &processMask, &systemMask ) )
        {
            ThrowLastOSError( );
        }
        return processMask;
    }

    void Process::SetProcessorAffinity( DWORD_PTR affinity ) const
    {
        EnsureProcessHandle( );
        if ( !affinity )
        {
            throw ArgumentException( L"Processor affinity cannot be zero.", L"affinity" );
        }
        DWORD_PTR processMask = 0, systemMask = 0;
        if ( !GetProcessAffinityMask( GetHandle( ), &processMask, &systemMask ) )
        {
            ThrowLastOSError( );
        }
        if ( ( affinity & systemMask ) != affinity )
        {
            throw ArgumentException( L"Processor affinity includes unavailable processors.", L"affinity" );
        }
        if ( !SetProcessAffinityMask( GetHandle( ), affinity ) )
        {
            ThrowLastOSError( );
        }
    }

    std::vector<DWORD> Process::ThreadIds( ) const
    {
        EnsureProcessHandle( );
        ScopedHandle snapshot( CreateToolhelp32Snapshot( TH32CS_SNAPTHREAD, 0 ) );
        if ( snapshot.Get( ) == INVALID_HANDLE_VALUE )
        {
            ThrowLastOSError( );
        }
        THREADENTRY32 entry{};
        entry.dwSize = sizeof( entry );
        std::vector<DWORD> result;
        if ( Thread32First( snapshot.Get( ), &entry ) )
        {
            do 
            { 
                if ( entry.th32OwnerProcessID == processId_ )
                {
                    result.push_back( entry.th32ThreadID );
                }
            } while ( Thread32Next( snapshot.Get( ), &entry ) );
        }
        else if ( GetLastError( ) != ERROR_NO_MORE_FILES )
        {
            ThrowLastOSError( );
        }
        return result;
    }

    std::vector<WideString> Process::ModuleFilenames( ) const
    {
        EnsureProcessHandle( );
        ScopedHandle snapshot( CreateToolhelp32Snapshot( TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId_ ) );
        if ( snapshot.Get( ) == INVALID_HANDLE_VALUE )
        {
            ThrowLastOSError( );
        }
        MODULEENTRY32W entry{};
        entry.dwSize = sizeof( entry );
        std::vector<WideString> result;
        if ( Module32FirstW( snapshot.Get( ), &entry ) )
        {
            do 
            { 
                result.emplace_back( entry.szExePath ); 
            } while ( Module32NextW( snapshot.Get( ), &entry ) );
        }
        else if ( GetLastError( ) != ERROR_NO_MORE_FILES )
        {
            ThrowLastOSError( );
        }
        return result;
    }

    void Process::QueueAsyncStreamOperation( const std::shared_ptr<IO::Context>& context, const IO::FileStream& stream, std::shared_ptr<std::vector<Byte>> buffer, std::function<void( ProcessIOResult )> completion, bool read ) const
    {
        if ( !context ) 
        {
            throw std::invalid_argument( "I/O context cannot be null" );
        }
        if ( !buffer ) 
        {
            throw std::invalid_argument( "I/O buffer cannot be null" );
        }
        if ( !completion ) 
        {
            throw std::invalid_argument( "I/O completion callback cannot be empty" );
        }
        if ( buffer->size( ) > MAXDWORD ) 
        {
            throw std::length_error( "Process I/O buffer exceeds the Win32 limit" );
        }
        if ( !stream ) 
        {
            throw InvalidOperationException( L"The requested standard stream was not redirected." );
        }

        HANDLE duplicatedHandle = nullptr;
        if ( !DuplicateHandle( GetCurrentProcess( ), stream.Handle( ), GetCurrentProcess( ), &duplicatedHandle, 0, FALSE, DUPLICATE_SAME_ACCESS ) )
            ThrowLastOSError( );
        IO::FileStream operationStream( duplicatedHandle );
        const auto requested = static_cast<DWORD>( buffer->size( ) );
        context->Async( [stream = std::move( operationStream ), buffer = std::move( buffer ), completion = std::move( completion ), requested, read]( ) mutable
        {
            DWORD transferred = 0;
            const BOOL succeeded = read
                ? ReadFile( stream.Handle( ), buffer->data( ), requested, &transferred, nullptr )
                : WriteFile( stream.Handle( ), buffer->data( ), requested, &transferred, nullptr );
            const DWORD error = succeeded ? ERROR_SUCCESS : GetLastError( );
            completion( ProcessIOResult{ std::move( buffer ), transferred, requested, error } );
        } );
    }

    void Process::AsyncReadStandardOutput( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const
    {
        QueueAsyncStreamOperation( context, standardOutput_, std::move( buffer ), std::move( completion ), true );
    }

    void Process::AsyncReadStandardError( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const
    {
        QueueAsyncStreamOperation( context, standardError_, std::move( buffer ), std::move( completion ), true );
    }

    void Process::AsyncWriteStandardInput( const std::shared_ptr<IO::Context>& context, std::shared_ptr<std::vector<Byte>> buffer, AsyncIOCallback completion ) const
    {
        QueueAsyncStreamOperation( context, standardInput_, std::move( buffer ), std::move( completion ), false );
    }

    IO::FileStream& Process::StandardInput( )
    {
        if ( !standardInput_ ) 
        {
            throw InvalidOperationException( L"Standard input was not redirected." );
        }
        return standardInput_;
    }

    IO::FileStream& Process::StandardOutput( )
    {
        if ( !standardOutput_ ) 
        {
            throw InvalidOperationException( L"Standard output was not redirected." );
        }
        return standardOutput_;
    }

    IO::FileStream& Process::StandardError( )
    {
        if ( !standardError_ )
        {
            throw InvalidOperationException( L"Standard error was not redirected." );
        }
        return standardError_;
    }

    void Process::Close( ) noexcept
    {
        standardInput_ = IO::FileStream( );
        standardOutput_ = IO::FileStream( );
        standardError_ = IO::FileStream( );
        primaryThread_.Close( );
        Base::Close( );
        processId_ = 0;
    }
}
