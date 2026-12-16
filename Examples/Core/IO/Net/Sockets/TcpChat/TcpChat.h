#pragma once
#ifndef __TCPCHAT_H__
#define __TCPCHAT_H__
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

// Shared by the TcpChatServer and TcpChatClient examples.
//
// The chat protocol is plain text, so the server can also be tried with any
// program that opens a TCP connection and exchanges lines of text:
//
//   - Both directions carry UTF-8 encoded lines. A line ends with "\n", and
//     an optional "\r" before it is ignored.
//   - A line is at most MaxLineLength bytes, not counting its terminator.
//   - A line from the client that starts with '/' is a command:
//       /nick <name>   choose a name
//       /who           list the users that are online
//       /help          list the commands
//       /quit          leave the chat
//     Any other line is a message, which the server relays to the other users.
//   - A line from the server that starts with "* " is a notice from the server.
//     A relayed message has the form "<name> text".

#include <HCCDef.h>
#include <HCCString.h>
#include <HCCSync.h>
#include <mutex>

namespace TcpChat
{
    using namespace Harlinn::Common;
    using namespace Harlinn::Common::Core;

    /// <summary>The TCP port the server listens on unless another one is given on the command line.</summary>
    constexpr UInt16 DefaultPort = 42100;

    /// <summary>The largest line, in bytes and without its terminator, that either side accepts.</summary>
    constexpr size_t MaxLineLength = 1024;

    /// <summary>The largest user name, in bytes.</summary>
    constexpr size_t MaxNameLength = 32;

    /// <summary>
    /// Converts UTF-16 text to UTF-8.
    /// </summary>
    /// <param name="text">The text to convert.</param>
    /// <returns>The text encoded as UTF-8.</returns>
    inline AnsiString ToUtf8( const WideString& text )
    {
        AnsiString result;
        ToAnsiString( text.c_str( ), text.size( ), CP_UTF8, 0, result );
        return result;
    }

    /// <summary>
    /// Converts UTF-8 text to UTF-16.
    /// </summary>
    /// <param name="text">The text to convert. Invalid sequences become the replacement character U+FFFD.</param>
    /// <returns>The text encoded as UTF-16.</returns>
    inline WideString FromUtf8( const AnsiString& text )
    {
        WideString result;
        ToWideString( text.c_str( ), text.size( ), CP_UTF8, 0, result );
        return result;
    }

    /// <summary>
    /// Reassembles lines of text from a stream of bytes.
    /// </summary>
    /// <remarks>
    /// TCP delivers a stream of bytes, not messages: one receive can return half a line,
    /// or several lines at once. Append what was received, then call TryGetLine until it
    /// returns false. Not synchronized: use an instance from one thread at a time.
    /// </remarks>
    class LineBuffer
    {
        AnsiString data_;
        // The offset in data_ of the first byte that TryGetLine has not returned yet.
        size_t position_ = 0;
    public:
        /// <summary>Adds received bytes to the buffer.</summary>
        /// <param name="bytes">The received bytes.</param>
        /// <param name="size">The number of bytes.</param>
        void Append( const void* bytes, size_t size )
        {
            data_.Append( static_cast<const char*>( bytes ), size );
        }

        /// <summary>Extracts the next complete line.</summary>
        /// <param name="line">Receives the line without its terminator.</param>
        /// <returns>True when a complete line was available.</returns>
        bool TryGetLine( AnsiString& line )
        {
            const auto end = data_.find( '\n', position_ );
            if ( end == AnsiString::npos )
            {
                // Only an incomplete line is left. Discard what has been returned.
                if ( position_ )
                {
                    data_.erase( 0, position_ );
                    position_ = 0;
                }
                return false;
            }
            auto length = end - position_;
            if ( length && data_[ end - 1 ] == '\r' )
            {
                --length;
            }
            line = data_.SubString( position_, length );
            position_ = end + 1;
            return true;
        }

        /// <summary>Extracts the text after the last line terminator, for use when the stream has ended.</summary>
        /// <param name="line">Receives the remaining text.</param>
        /// <returns>True when there was text that did not end with a line terminator.</returns>
        bool TryGetRemainder( AnsiString& line )
        {
            if ( PendingSize( ) == 0 )
            {
                return false;
            }
            line = data_.SubString( position_ );
            data_.clear( );
            position_ = 0;
            return true;
        }

        /// <summary>Gets the number of buffered bytes that have not been returned as a line.</summary>
        /// <returns>The size of the incomplete line once TryGetLine has returned false.</returns>
        [[nodiscard]] size_t PendingSize( ) const noexcept
        {
            return data_.size( ) - position_;
        }
    };

    /// <summary>
    /// Writes a line of text to standard output.
    /// </summary>
    /// <param name="text">The text to write. A line terminator is added.</param>
    /// <remarks>
    /// Safe to call from several threads: each line is written as a whole. A console
    /// receives UTF-16, and a file or pipe receives UTF-8. Output is best effort, so
    /// a failure to write is ignored.
    /// </remarks>
    inline void WriteLine( const WideString& text )
    {
        static CriticalSection criticalSection;
        const WideString line = text + L"\r\n";
        const HANDLE output = ::GetStdHandle( STD_OUTPUT_HANDLE );
        DWORD mode = 0;
        DWORD written = 0;
        std::lock_guard guard( criticalSection );
        if ( ::GetConsoleMode( output, &mode ) )
        {
            ::WriteConsoleW( output, line.c_str( ), static_cast<DWORD>( line.size( ) ), &written, nullptr );
        }
        else
        {
            const AnsiString utf8 = ToUtf8( line );
            ::WriteFile( output, utf8.c_str( ), static_cast<DWORD>( utf8.size( ) ), &written, nullptr );
        }
    }

    /// <summary>
    /// Reads a line of text from standard input, blocking until one is available.
    /// </summary>
    /// <param name="line">Receives the line without its terminator.</param>
    /// <returns>False when the input has ended: Ctrl+Z on a console, or the end of a file or pipe.</returns>
    /// <remarks>
    /// A console is read as UTF-16, and a file or pipe is read as UTF-8. Call this
    /// function from one thread only.
    /// </remarks>
    inline bool ReadLine( WideString& line )
    {
        static LineBuffer redirected;
        line.clear( );
        const HANDLE input = ::GetStdHandle( STD_INPUT_HANDLE );
        DWORD mode = 0;
        if ( ::GetConsoleMode( input, &mode ) )
        {
            // In line input mode a read returns one edited line, including its "\r\n",
            // or as much of it as fits in the buffer.
            wchar_t buffer[ 512 ];
            for ( ;; )
            {
                DWORD count = 0;
                if ( !::ReadConsoleW( input, buffer, static_cast<DWORD>( std::size( buffer ) ), &count, nullptr ) || count == 0 )
                {
                    return false;
                }
                line.Append( buffer, static_cast<size_t>( count ) );
                if ( buffer[ count - 1 ] == L'\n' )
                {
                    break;
                }
            }
            while ( !line.empty( ) && ( line[ line.size( ) - 1 ] == L'\n' || line[ line.size( ) - 1 ] == L'\r' ) )
            {
                line.pop_back( );
            }
            // Ctrl+Z at the start of a line is the console's way of ending the input.
            return line.empty( ) || line[ 0 ] != L'\x1A';
        }

        AnsiString utf8;
        while ( !redirected.TryGetLine( utf8 ) )
        {
            Byte buffer[ 4096 ];
            DWORD count = 0;
            if ( !::ReadFile( input, buffer, static_cast<DWORD>( sizeof( buffer ) ), &count, nullptr ) || count == 0 )
            {
                if ( !redirected.TryGetRemainder( utf8 ) )
                {
                    return false;
                }
                break;
            }
            redirected.Append( buffer, count );
        }
        line = FromUtf8( utf8 );
        return true;
    }
}

#endif
