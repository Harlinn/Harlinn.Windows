#pragma once
#ifndef HCCSTRINGBUILDER_H_
#define HCCSTRINGBUILDER_H_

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

#include "HCCBlocks.h"
#include "HCCString.h"
#include <algorithm>
#include <array>
#include <limits>

namespace Harlinn::Common::Core
{
    /// <summary>Builds a string in blocks, preserving embedded null characters.</summary>
    /// <typeparam name="T">The output character type, char or wchar_t.</typeparam>
    /// <remarks>Cross-character appends use the system ANSI code page. Instances are not thread-safe.</remarks>
    template<typename T>
        requires std::is_same_v<T,char> || std::is_same_v<T, wchar_t>
    class StringBuilder
    {
        IO::Blocks::Stream stream_;
        static constexpr bool isWide = std::is_same_v<T, wchar_t>;

        void CheckAppendSize( size_t characterCount ) const
        {
            constexpr auto maxBytes = ( std::min )( static_cast<unsigned long long>( ( std::numeric_limits<size_t>::max )( ) ),
                static_cast<unsigned long long>( ( std::numeric_limits<long long>::max )( ) ) );
            if ( characterCount > ( maxBytes - stream_.size( ) ) / sizeof( T ) )
            {
                throw ArgumentOutOfRangeException( "characterCount" );
            }
        }

        void WriteCharacters( const T* data, size_t count )
        {
            CheckAppendSize( count );
            stream_.Write( data, count * sizeof( T ) );
        }

        void WriteRepeated( const T* data, size_t length, size_t count )
        {
            if ( !count || !length )
            {
                return;
            }
            constexpr size_t maxCharacters = static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) / sizeof( T );
            if ( count > maxCharacters / length )
            {
                throw ArgumentOutOfRangeException( "count" );
            }
            CheckAppendSize( count * length );
            std::array<T, 256> buffer;
            const size_t copiesPerBatch = buffer.size( ) / length;
            if ( !copiesPerBatch )
            {
                while ( count-- )
                {
                    WriteCharacters( data, length );
                }
                return;
            }
            const size_t initializedCopies = ( std::min )( count, copiesPerBatch );
            for ( size_t i = 0; i < initializedCopies; ++i )
            {
                std::copy_n( data, length, buffer.data( ) + i * length );
            }
            while ( count )
            {
                const size_t copies = ( std::min )( count, copiesPerBatch );
                WriteCharacters( buffer.data( ), copies * length );
                count -= copies;
            }
        }
    public:
        using value_type = T;
        using string_type = std::conditional_t<std::is_same_v<T, wchar_t>, WideString, AnsiString>;

        StringBuilder( ) = default;

        /// <summary>Returns the number of output characters currently stored.</summary>
        /// <returns>The number of output characters, including embedded nulls.</returns>
        [[nodiscard]] size_t Size( ) const noexcept
        {
            return stream_.size( ) / sizeof( value_type );
        }

        /// <summary>Tests whether the builder contains any characters.</summary>
        /// <returns>True when the builder is empty.</returns>
        [[nodiscard]] bool Empty( ) const noexcept
        {
            return stream_.size( ) == 0;
        }

        /// <summary>Removes all characters and releases the stored blocks.</summary>
        void Clear( )
        {
            stream_.Clear( );
        }

        /// <summary>Copies the builder contents into its native string type.</summary>
        /// <returns>A string containing all output characters.</returns>
        [[nodiscard]] string_type ToString( ) const
        {
            if constexpr ( isWide )
            {
                return stream_.ToWideString();
            }
            else
            {
                return stream_.ToAnsiString( );
            }
        }

        /// <summary>Copies the builder contents into a compatible string type.</summary>
        /// <typeparam name="StringT">A mutable string type with the builder's character type.</typeparam>
        /// <returns>A string containing all output characters.</returns>
        template<StringLike StringT>
            requires std::is_same_v<typename StringT::value_type, value_type>
        [[nodiscard]] StringT ToString( ) const
        {
            return stream_.ToString<StringT>( );
        }




        /// <summary>Appends a CRLF line terminator.</summary>
        void AppendLine( )
        {
            if constexpr ( isWide )
            {
                WriteCharacters( L"\r\n", 2 );
            }
            else
            {
                WriteCharacters( "\r\n", 2 );
            }
        }

        /// <summary>Formats and appends wide text.</summary>
        /// <typeparam name="Types">The format argument types.</typeparam>
        /// <param name="fmt">The format string.</param>
        /// <param name="args">The format arguments.</param>
        template <class... Types>
        void Append( const std::wformat_string<Types...> fmt, Types&&... args )
        {
            Append( FormatV( fmt.get( ), std::make_wformat_args( args... ) ) );
        }
        /// <summary>Formats wide text and appends a CRLF terminator.</summary>
        /// <typeparam name="Types">The format argument types.</typeparam>
        /// <param name="fmt">The format string.</param>
        /// <param name="args">The format arguments.</param>
        template <class... Types>
        void AppendLine( const std::wformat_string<Types...> fmt, Types&&... args )
        {
            Append( FormatV( fmt.get( ), std::make_wformat_args( args... ) ) );
            AppendLine( );
        }

        /// <summary>Formats and appends narrow text.</summary>
        /// <typeparam name="Types">The format argument types.</typeparam>
        /// <param name="fmt">The format string.</param>
        /// <param name="args">The format arguments.</param>
        template <class... Types>
        void Append( const std::format_string<Types...> fmt, Types&&... args )
        {
            Append( FormatV( fmt.get( ), std::make_format_args( args... ) ) );
        }

        /// <summary>Formats narrow text and appends a CRLF terminator.</summary>
        /// <typeparam name="Types">The format argument types.</typeparam>
        /// <param name="fmt">The format string.</param>
        /// <param name="args">The format arguments.</param>
        template <class... Types>
        void AppendLine( const std::format_string<Types...> fmt, Types&&... args )
        {
            Append( FormatV( fmt.get( ), std::make_format_args( args... ) ) );
            AppendLine( );
        }

        /// <summary>Appends null-terminated narrow text.</summary>
        /// <param name="str">The source text; null has no effect.</param>
        void Append( const char* str )
        {
            if ( str )
            {
                AppendRange( str, LengthOf( str ) );
            }
        }

        /// <summary>Appends null-terminated wide text.</summary>
        /// <param name="wstr">The source text; null has no effect.</param>
        void Append( const wchar_t* wstr )
        {
            if ( wstr )
            {
                AppendRange( wstr, LengthOf( wstr ) );
            }
        }

        /// <summary>Appends a specified number of narrow characters, including embedded nulls.</summary>
        /// <param name="data">Source characters, or null when count is zero.</param>
        /// <param name="count">Number of source characters.</param>
        /// <exception cref="ArgumentNullException">The source is null and count is nonzero.</exception>
        /// <exception cref="ArgumentOutOfRangeException">The length exceeds the stream or conversion limit.</exception>
        void AppendRange( const char* data, size_t count )
        {
            if ( !data && count )
            {
                throw ArgumentNullException( "data" );
            }
            if ( !count )
            {
                return;
            }
            if constexpr ( isWide )
            {
                if ( count > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) )
                {
                    throw ArgumentOutOfRangeException( "count" );
                }
                auto converted = WideString::From( std::string_view( data, count ) );
                WriteCharacters( converted.data( ), converted.size( ) );
            }
            else
            {
                WriteCharacters( data, count );
            }
        }

        /// <summary>Appends a specified number of wide characters, including embedded nulls.</summary>
        /// <param name="data">Source characters, or null when count is zero.</param>
        /// <param name="count">Number of source characters.</param>
        /// <exception cref="ArgumentNullException">The source is null and count is nonzero.</exception>
        /// <exception cref="ArgumentOutOfRangeException">The length exceeds the stream or conversion limit.</exception>
        void AppendRange( const wchar_t* data, size_t count )
        {
            if ( !data && count )
            {
                throw ArgumentNullException( "data" );
            }
            if ( !count )
            {
                return;
            }
            if constexpr ( isWide )
            {
                WriteCharacters( data, count );
            }
            else
            {
                if ( count > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) )
                {
                    throw ArgumentOutOfRangeException( "count" );
                }
                auto converted = AnsiString::From( std::wstring_view( data, count ) );
                WriteCharacters( converted.data( ), converted.size( ) );
            }
        }

        /// <summary>Appends narrow string contents, including embedded nulls.</summary>
        /// <typeparam name="StringT">A supported narrow string or string view.</typeparam>
        /// <param name="str">The source string.</param>
        template<typename StringT>
            requires std::is_same_v<StringT, std::string_view> || std::is_same_v<StringT, std::string> || std::is_same_v<StringT, AnsiString>
        void Append( const StringT& str )
        {
            AppendRange( str.data( ), str.size( ) );
        }

        /// <summary>Appends wide string contents, including embedded nulls.</summary>
        /// <typeparam name="StringT">A supported wide string or string view.</typeparam>
        /// <param name="str">The source string.</param>
        template<typename StringT>
            requires std::is_same_v<StringT, std::wstring_view> || std::is_same_v<StringT, std::wstring> || std::is_same_v<StringT, WideString>
        void Append( const StringT& str )
        {
            AppendRange( str.data( ), str.size( ) );
        }

        template<typename StringT>
            requires std::is_same_v<StringT, std::string_view> || std::is_same_v<StringT, std::string> || std::is_same_v<StringT, AnsiString> ||
                    std::is_same_v<StringT, std::wstring_view> || std::is_same_v<StringT, std::wstring> || std::is_same_v<StringT, WideString>
        void AppendLine( const StringT& str )
        {
            Append( str );
            AppendLine( );
        }


        /// <summary>Appends one narrow character.</summary>
        /// <param name="c">The source character.</param>
        void Append( char c )
        {
            AppendRange( &c, 1 );
        }

        /// <summary>Appends repeated copies of a narrow character.</summary>
        /// <param name="c">The source character.</param>
        /// <param name="count">The number of copies.</param>
        void Append( char c, size_t count )
        {
            if ( !count )
            {
                return;
            }
            if constexpr ( isWide )
            {
                auto converted = WideString::From( std::string_view( &c, 1 ) );
                WriteRepeated( converted.data( ), converted.size( ), count );
            }
            else
            {
                WriteRepeated( &c, 1, count );
            }
        }

        /// <summary>Appends one wide character.</summary>
        /// <param name="c">The source character.</param>
        void Append( wchar_t c )
        {
            AppendRange( &c, 1 );
        }

        /// <summary>Appends repeated copies of a wide character.</summary>
        /// <param name="c">The source character.</param>
        /// <param name="count">The number of copies.</param>
        void Append( wchar_t c, size_t count )
        {
            if ( !count )
            {
                return;
            }
            if constexpr ( isWide )
            {
                WriteRepeated( &c, 1, count );
            }
            else
            {
                auto converted = AnsiString::From( std::wstring_view( &c, 1 ) );
                WriteRepeated( converted.data( ), converted.size( ), count );
            }
        }


        void AppendLine( const char* str )
        {
            Append( str );
            AppendLine( );
        }
        void AppendLine( const wchar_t* wstr )
        {
            Append( wstr );
            AppendLine( );
        }

    };
}


#endif