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
#include <HCCGuid.h>
#include <HCCString.h>
#include <HCCLogging.h>

namespace Harlinn::Common::Core
{
    namespace
    {
        template<typename CharT>
        bool TryParseGuid( std::basic_string_view<CharT> text, Guid& result ) noexcept
        {
            result = Guid( );
            if ( text.size( ) == 38 && text.front( ) == '{' && text.back( ) == '}' )
            {
                text = text.substr( 1, 36 );
            }
            if ( text.size( ) != 36 || text[8] != '-' || text[13] != '-' || text[18] != '-' || text[23] != '-' )
            {
                return false;
            }
            Guid::Bytes bytes{};
            size_t byteIndex = 0;
            int high = -1;
            for ( size_t i = 0; i < text.size( ); ++i )
            {
                if ( i == 8 || i == 13 || i == 18 || i == 23 ) continue;
                const auto ch = text[i];
                int value;
                if ( ch >= '0' && ch <= '9' ) value = ch - '0';
                else if ( ch >= 'a' && ch <= 'f' ) value = ch - 'a' + 10;
                else if ( ch >= 'A' && ch <= 'F' ) value = ch - 'A' + 10;
                else return false;
                if ( high < 0 ) high = value;
                else
                {
                    bytes[byteIndex++] = static_cast<Byte>( ( high << 4 ) | value );
                    high = -1;
                }
            }
            result = Guid::FromRfc4122Bytes( bytes );
            return true;
        }
    }

    Guid::Guid( const char* uuid ) : Guid( Parse( uuid ) ) { }
    Guid::Guid( const wchar_t* uuid ) : Guid( Parse( uuid ) ) { }
    Guid::Guid( const AnsiString& uuid ) : Guid( Parse( uuid ) ) { }
    Guid::Guid( const WideString& uuid ) : Guid( Parse( uuid ) ) { }

    bool Guid::TryParse( const char* uuid, Guid& result )
    {
        return TryParseGuid( uuid ? std::string_view( uuid ) : std::string_view( ), result );
    }
    bool Guid::TryParse( const wchar_t* uuid, Guid& result ) noexcept
    {
        return TryParseGuid( uuid ? std::wstring_view( uuid ) : std::wstring_view( ), result );
    }
    bool Guid::TryParse( const AnsiString& uuid, Guid& result )
    {
        return TryParseGuid( std::string_view( uuid.c_str( ), uuid.size( ) ), result );
    }
    bool Guid::TryParse( const WideString& uuid, Guid& result ) noexcept
    {
        return TryParseGuid( std::wstring_view( uuid.c_str( ), uuid.size( ) ), result );
    }
    bool Guid::TryParse( std::string_view uuid, Guid& result ) noexcept
    {
        return TryParseGuid( uuid, result );
    }
    bool Guid::TryParse( std::wstring_view uuid, Guid& result ) noexcept
    {
        return TryParseGuid( uuid, result );
    }

    Guid Guid::Parse( const char* uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) )
        {
            return guid;
        }
        else
        {
            HCC_THROW( ArgumentException, L"Invalid GUID" );
        }
    }
    Guid Guid::Parse( const wchar_t* uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) )
        {
            return guid;
        }
        else
        {
            HCC_THROW( ArgumentException, L"Invalid GUID" );
        }
    }
    Guid Guid::Parse( const AnsiString& uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) )
        {
            return guid;
        }
        else
        {
            HCC_THROW( ArgumentException, L"Invalid GUID" );
        }
    }
    Guid Guid::Parse( const WideString& uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) )
        {
            return guid;
        }
        else
        {
            HCC_THROW( ArgumentException, L"Invalid GUID" );
        }
    }
    Guid Guid::Parse( std::string_view uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) ) return guid;
        HCC_THROW( ArgumentException, L"Invalid GUID" );
    }
    Guid Guid::Parse( std::wstring_view uuid )
    {
        Guid guid;
        if ( TryParse( uuid, guid ) ) return guid;
        HCC_THROW( ArgumentException, L"Invalid GUID" );
    }

    WideString Guid::ToWideString( ) const
    {
        wchar_t buffer[39];
        if ( StringFromGUID2( data_, buffer, static_cast<int>( std::size( buffer ) ) ) == 0 )
        {
            HCC_THROW( InvalidOperationException, L"Failed to format GUID" );
        }
        return WideString( buffer, 38 );
    }

    AnsiString Guid::ToAnsiString( ) const
    {
        return Core::ToAnsiString( ToWideString( ) );
    }

    bool Guid::IsGuid( const WideString& uuid )
    {
        Guid result;
        return TryParse( uuid, result );
    }


    Guid Guid::NewGuid( )
    {
        Guid result;
        auto hr = CoCreateGuid( &result.Value( ) );
        CheckHRESULT( hr );
        return result;
    }

    HCC_EXPORT std::ostream& operator << ( std::ostream& stream, const Guid& guid )
    {
        auto str = guid.ToAnsiString( );
        stream << str;
        return stream;
    }

}