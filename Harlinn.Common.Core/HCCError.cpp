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
#include <HCCError.h>
#include <HCCString.h>
#include <HCCThread.h>

namespace Harlinn::Common::Core
{
    namespace
    {
        WideString FormatWindowsMessageW( DWORD messageId )
        {
            LPWSTR messageBuffer = nullptr;
            const DWORD length = FormatMessageW(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr, messageId, 0, reinterpret_cast<LPWSTR>( &messageBuffer ), 0, nullptr );
            if ( length == 0 || messageBuffer == nullptr )
            {
                return {};
            }

            WideString result( messageBuffer, static_cast<size_t>( length ) );
            LocalFree( messageBuffer );
            while ( !result.empty( ) && ( result.back( ) == L'\r' || result.back( ) == L'\n' ) )
            {
                result.pop_back( );
            }
            return result;
        }

        AnsiString FormatWindowsMessageA( DWORD messageId )
        {
            LPSTR messageBuffer = nullptr;
            const DWORD length = FormatMessageA(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr, messageId, 0, reinterpret_cast<LPSTR>( &messageBuffer ), 0, nullptr );
            if ( length == 0 || messageBuffer == nullptr )
            {
                return {};
            }

            AnsiString result( messageBuffer, static_cast<size_t>( length ) );
            LocalFree( messageBuffer );
            while ( !result.empty( ) && ( result.back( ) == '\r' || result.back( ) == '\n' ) )
            {
                result.pop_back( );
            }
            return result;
        }

        std::string ToUtf8( const WideString& value )
        {
            std::string result;
            ToAnsiString( value.c_str( ), value.size( ), CP_UTF8, WC_ERR_INVALID_CHARS, result );
            return result;
        }

        bool IsSystemCategory( const std::error_category& category ) noexcept
        {
            const auto& systemCategory = std::system_category( );
            return &category == &systemCategory || std::string_view( category.name( ) ) == systemCategory.name( );
        }

        class HResultCategory final : public std::error_category
        {
        public:
            const char* name( ) const noexcept override
            {
                return "hresult";
            }

            std::string message( int value ) const override
            {
                const auto hresult = static_cast<HRESULT>( value );
                auto message = FormatWindowsMessageW( static_cast<DWORD>( hresult ) );
                if ( message.empty( ) && HRESULT_FACILITY( hresult ) == FACILITY_WIN32 )
                {
                    message = FormatWindowsMessageW( HRESULT_CODE( hresult ) );
                }
                if ( !message.empty( ) )
                {
                    return ToUtf8( message );
                }

                char buffer[32]{};
                sprintf_s( buffer, "HRESULT 0x%08X", static_cast<unsigned>( hresult ) );
                return buffer;
            }
        };

        class WinsockCategory final : public std::error_category
        {
        public:
            const char* name( ) const noexcept override
            {
                return "winsock";
            }

            std::string message( int value ) const override
            {
                auto message = FormatWindowsMessageA( static_cast<DWORD>( value ) );
                if ( !message.empty( ) )
                {
                    return std::string( message.c_str( ), message.size( ) );
                }

                char buffer[32]{};
                sprintf_s( buffer, "Winsock error %d", value );
                return buffer;
            }
        };

        std::string ComErrorDescription( IUnknown* interfacePointer )
        {
            IErrorInfo* errorInfo = nullptr;
            if ( interfacePointer )
            {
                ISupportErrorInfo* support = nullptr;
                if ( SUCCEEDED( interfacePointer->QueryInterface( IID_ISupportErrorInfo, reinterpret_cast<void**>( &support ) ) ) && support )
                {
                    support->Release( );
                }
            }

            if ( FAILED( GetErrorInfo( 0, &errorInfo ) ) || !errorInfo )
            {
                return {};
            }

            BSTR description = nullptr;
            const HRESULT result = errorInfo->GetDescription( &description );
            errorInfo->Release( );
            if ( FAILED( result ) || !description )
            {
                return {};
            }

            WideString wideDescription( description, SysStringLen( description ) );
            SysFreeString( description );
            return ToUtf8( wideDescription );
        }

        std::string SourceContext( const std::source_location& location )
        {
            std::string result( location.function_name( ) );
            result.append( " (" );
            result.append( location.file_name( ) );
            result.push_back( ':' );
            result.append( std::to_string( location.line( ) ) );
            result.push_back( ')' );
            return result;
        }
    }

    const std::error_category& HResultErrorCategory( ) noexcept
    {
        static HResultCategory category;
        return category;
    }

    const std::error_category& WinsockErrorCategory( ) noexcept
    {
        static WinsockCategory category;
        return category;
    }

    std::error_code MakeHResultErrorCode( HRESULT hresult ) noexcept
    {
        return { static_cast<int>( hresult ), HResultErrorCategory( ) };
    }

    std::error_code MakeWin32ErrorCode( DWORD errorId ) noexcept
    {
        return { static_cast<int>( errorId ), std::system_category( ) };
    }

    std::error_code MakeWinsockErrorCode( int errorId ) noexcept
    {
        return { errorId, WinsockErrorCategory( ) };
    }

    std::string ExceptionMessage( const char* message )
    {
        return message ? std::string( message ) : std::string( );
    }

    std::string ExceptionMessage( const wchar_t* message )
    {
        return message ? ToUtf8( WideString( message ) ) : std::string( );
    }

    std::string ExceptionMessage( const AnsiString& message )
    {
        return std::string( message.c_str( ), message.size( ) );
    }

    std::string ExceptionMessage( const WideString& message )
    {
        return ToUtf8( message );
    }

    void CheckHRESULT( HRESULT hresult, IUnknown* interfacePointer, std::source_location location )
    {
        if ( SUCCEEDED( hresult ) )
        {
            return;
        }

        auto description = ComErrorDescription( interfacePointer );
        auto context = SourceContext( location );
        if ( !description.empty( ) )
        {
            context.append( ": " );
            context.append( description );
        }
        throw std::system_error( MakeHResultErrorCode( hresult ), context );
    }

    WideString FormatHRESULT( HRESULT hresult )
    {
        if ( hresult == S_OK )
        {
            return L"No error";
        }
        const auto message = ToWideString( MakeHResultErrorCode( hresult ).message( ) );
        return Format( L"{} (0x{:08X})", message, static_cast<UInt32>( hresult ) );
    }

    [[noreturn]] void ThrowHRESULT( HRESULT hresult )
    {
        throw std::system_error( MakeHResultErrorCode( hresult ) );
    }

    WideString FormatError( DWORD errorId )
    {
        return errorId == ERROR_SUCCESS ? WideString( ) : FormatWindowsMessageW( errorId );
    }

    AnsiString FormatErrorA( DWORD errorId )
    {
        return errorId == ERROR_SUCCESS ? AnsiString( ) : FormatWindowsMessageA( errorId );
    }

    WideString FormatLastOSError( )
    {
        return FormatError( GetLastError( ) );
    }

    AnsiString FormatLastOSErrorA( )
    {
        return FormatErrorA( GetLastError( ) );
    }

    void ThrowLastOSError( )
    {
        ThrowOSError( GetLastError( ) );
    }

    void ThrowOSError( DWORD errorId )
    {
        if ( errorId != ERROR_SUCCESS )
        {
            throw std::system_error( MakeWin32ErrorCode( errorId ) );
        }
    }

    void ThrowNoInterface( )
    {
        throw std::system_error( MakeHResultErrorCode( E_NOINTERFACE ) );
    }

    void ThrowPointerIsNULL( )
    {
        throw std::invalid_argument( "pointer is null" );
    }

    void ThrowInvalidHandle( )
    {
        throw std::system_error( MakeWin32ErrorCode( ERROR_INVALID_HANDLE ) );
    }

    void ThrowNullReferenceException( )
    {
        throw std::invalid_argument( "pointer is null" );
    }

    void ThrowNullReferenceException( const char* message )
    {
        throw std::invalid_argument( message ? message : "pointer is null" );
    }

    void ThrowNullReferenceException( const wchar_t* message )
    {
        throw std::invalid_argument( message ? ToUtf8( WideString( message ) ) : "pointer is null" );
    }

    HRESULT HRESULTFromException( const std::exception& exception )
    {
        if ( const auto* systemError = dynamic_cast<const std::system_error*>( &exception ) )
        {
            const auto& code = systemError->code( );
            if ( &code.category( ) == &HResultErrorCategory( ) )
            {
                return static_cast<HRESULT>( code.value( ) );
            }
            if ( IsSystemCategory( code.category( ) ) || &code.category( ) == &WinsockErrorCategory( ) )
            {
                return HRESULT_FROM_WIN32( static_cast<unsigned long>( code.value( ) ) );
            }
            if ( code == std::errc::permission_denied )
            {
                return E_ACCESSDENIED;
            }
            if ( code == std::errc::operation_canceled )
            {
                return E_ABORT;
            }
        }
        if ( dynamic_cast<const std::bad_alloc*>( &exception ) )
        {
            return E_OUTOFMEMORY;
        }
        if ( dynamic_cast<const std::invalid_argument*>( &exception ) || dynamic_cast<const std::out_of_range*>( &exception ) )
        {
            return E_INVALIDARG;
        }
        if ( dynamic_cast<const ThreadExitException*>( &exception ) )
        {
            return E_ABORT;
        }
        return E_FAIL;
    }

    void ReportException( const std::exception& exception, const wchar_t* function, const wchar_t* filename, int lineNumber ) noexcept
    {
        try
        {
            const auto threadId = CurrentThread::Id( );
            const auto threadDescription = CurrentThread::Description( );
            const auto message = ToWideString( exception.what( ) );
            if ( threadDescription.empty( ) )
            {
                wprintf_s( L"Exception caught in %s. Location: %s(%d), Thread: Id=%lu\n\t%s\n",
                    function ? function : L"", filename ? filename : L"", lineNumber,
                    static_cast<unsigned long>( threadId ), message.c_str( ) );
            }
            else
            {
                wprintf_s( L"Exception caught in %s. Location: %s(%d), Thread: Id=%lu, Description=%s\n\t%s\n",
                    function ? function : L"", filename ? filename : L"", lineNumber,
                    static_cast<unsigned long>( threadId ), threadDescription.c_str( ), message.c_str( ) );
            }
        }
        catch ( ... )
        {
        }
    }

    void ReportUnknownException( const wchar_t* function, const wchar_t* filename, int lineNumber ) noexcept
    {
        try
        {
            wprintf_s( L"Unknown exception caught in %s. Location: %s(%d)\n",
                function ? function : L"", filename ? filename : L"", lineNumber );
        }
        catch ( ... )
        {
        }
    }

    void ReportCurrentException( ) noexcept
    {
        const auto current = std::current_exception( );
        if ( !current )
        {
            return;
        }
        try
        {
            std::rethrow_exception( current );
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

    HRESULT CurrentExceptionToHRESULT( ) noexcept
    {
        const auto current = std::current_exception( );
        if ( !current )
        {
            return E_FAIL;
        }
        try
        {
            std::rethrow_exception( current );
        }
        catch ( const std::exception& exception )
        {
            ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            return HRESULTFromException( exception );
        }
        catch ( ... )
        {
            ReportUnknownException( CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            return E_FAIL;
        }
    }
}
