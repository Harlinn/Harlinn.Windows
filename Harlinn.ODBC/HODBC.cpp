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
#include <HODBC.h>
#include <HCCError.h>
#include <HCCString.h>

namespace Harlinn::ODBC
{
    namespace
    {
        class OdbcCategory final : public std::error_category
        {
        public:
            const char* name( ) const noexcept override
            {
                return "odbc";
            }

            std::string message( int value ) const override
            {
                return "ODBC error " + std::to_string( value );
            }
        };

        std::vector<OdbcDiagnosticRecord> ReadDiagnostics( ODBC::HandleType handleType, SQLHANDLE sqlHandle )
        {
            std::vector<OdbcDiagnosticRecord> result;
            for ( SQLSMALLINT recordNumber = 1; ; ++recordNumber )
            {
                SQLWCHAR sqlState[6]{};
                SQLWCHAR message[SQL_MAX_MESSAGE_LENGTH + 1]{};
                SQLSMALLINT actualMessageLength = 0;
                SQLINTEGER nativeError = 0;
                const auto status = SQLGetDiagRecW( static_cast<SQLSMALLINT>( handleType ), sqlHandle, recordNumber,
                    sqlState, &nativeError, message, SQL_MAX_MESSAGE_LENGTH, &actualMessageLength );
                if ( status == SQL_NO_DATA )
                {
                    break;
                }
                if ( !SQL_SUCCEEDED( status ) )
                {
                    break;
                }
                result.push_back( OdbcDiagnosticRecord{
                    WideString( reinterpret_cast<const wchar_t*>( sqlState ) ), nativeError,
                    WideString( reinterpret_cast<const wchar_t*>( message ), static_cast<size_t>( actualMessageLength ) ) } );
            }
            return result;
        }

        int OdbcErrorValue( SQLRETURN returnCode, const std::vector<OdbcDiagnosticRecord>& diagnostics ) noexcept
        {
            return diagnostics.empty( ) ? static_cast<int>( returnCode ) : diagnostics.front( ).nativeError;
        }

        std::string OdbcMessage( const std::vector<OdbcDiagnosticRecord>& diagnostics )
        {
            if ( diagnostics.empty( ) )
            {
                return "ODBC operation failed";
            }
            const auto& diagnostic = diagnostics.front( );
            return ExceptionMessage( Format( L"{}: {}", diagnostic.sqlState, diagnostic.message ) );
        }
    }

    const std::error_category& OdbcErrorCategory( ) noexcept
    {
        static OdbcCategory category;
        return category;
    }

    OdbcException::OdbcException( SQLRETURN returnCode, std::vector<OdbcDiagnosticRecord> diagnostics )
        : std::system_error( std::error_code( OdbcErrorValue( returnCode, diagnostics ), OdbcErrorCategory( ) ), OdbcMessage( diagnostics ) ),
          returnCode_( returnCode ), diagnostics_( std::move( diagnostics ) )
    {
    }

    namespace Internal
    {
        HODBC_EXPORT void ThrowColumnNullException( SQLSMALLINT columnNumber, const wchar_t* function, const wchar_t* file, int line )
        {
            std::vector<OdbcDiagnosticRecord> diagnostics;
            diagnostics.push_back( { L"22002", -1, Format( L"Column {} is NULL at {} ({}:{})", columnNumber, function, file, line ) } );
            throw OdbcException( SQL_ERROR, std::move( diagnostics ) );
        }

        HODBC_EXPORT void ThrowException( SQLRETURN sqlReturn, ODBC::HandleType handleType, SQLHANDLE sqlHandle, const wchar_t* function, const wchar_t* file, int line )
        {
            auto diagnostics = ReadDiagnostics( handleType, sqlHandle );
            if ( diagnostics.empty( ) )
            {
                diagnostics.push_back( { {}, static_cast<Int32>( sqlReturn ), Format( L"ODBC operation failed at {} ({}:{})", function, file, line ) } );
            }
            throw OdbcException( sqlReturn, std::move( diagnostics ) );
        }

        HODBC_EXPORT void ThrowException( SQLRETURN sqlReturn, ODBC::HandleType handleType, SQLHANDLE sqlHandle )
        {
            throw OdbcException( sqlReturn, ReadDiagnostics( handleType, sqlHandle ) );
        }

        HODBC_EXPORT void ThrowExceptionNoDiagnostic( SQLRETURN sqlReturn, ODBC::HandleType, SQLHANDLE, const wchar_t* function, const wchar_t* file, int line )
        {
            std::vector<OdbcDiagnosticRecord> diagnostics;
            diagnostics.push_back( { {}, static_cast<Int32>( sqlReturn ), Format( L"ODBC operation failed at {} ({}:{})", function, file, line ) } );
            throw OdbcException( sqlReturn, std::move( diagnostics ) );
        }

        HODBC_EXPORT void ThrowExceptionNoDiagnostic( SQLRETURN sqlReturn, ODBC::HandleType, SQLHANDLE )
        {
            throw OdbcException( sqlReturn, {} );
        }

    }
}