#pragma once
#ifndef __HCCBINARYWRITER_H__
#define __HCCBINARYWRITER_H__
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

#include <HCCLib.h>
#include <HCCIOBase.h>
#include <HCCGuid.h>
#include <HCCCurrency.h>
#include <HCCString.h>
#include <HCCBinary.h>
#include <HCCException.h>
#include <HCCArray.h>
#include <HCCVector.h>
#include <HCCLogging.h>
#include <HCC7BitEncoding.h>
#include <limits>
#include <stdexcept>

namespace Harlinn::Common::Core::IO
{
    namespace Internal
    {
        template<IO::StreamWriter StreamT>
        size_t WriteStreamChunk( StreamT& stream, const Byte* data, size_t size )
        {
            const auto request = ( std::min )( size, static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) );
            const auto written = static_cast<long long>( stream.Write( data, request ) );
            if ( written <= 0 || static_cast<unsigned long long>( written ) > request )
            {
                HCC_THROW( IO::IOException, L"Invalid stream write result" );
            }
            return static_cast<size_t>( written );
        }

        template<IO::StreamWriter StreamT>
        void WriteStreamAll( StreamT& stream, const void* data, size_t size )
        {
            if ( size && !data )
            {
                throw std::invalid_argument( "Binary write data cannot be null" );
            }
            auto* source = static_cast<const Byte*>( data );
            while ( size )
            {
                const auto written = WriteStreamChunk( stream, source, size );
                source += written;
                size -= written;
            }
        }
    }

    /// <summary>
    /// <para>
    /// This template is used to implement serialization
    /// of binary data using a Write function implemented by the 
    /// derived class with the following signature:
    /// </para>
    /// <code>
    /// void Write( const void* data, size_t dataSize );
    /// </code>
    /// </summary>
    /// <typeparam name="Derived">
    /// The type of the derived class.
    /// </typeparam>
    /// <typeparam name="networkByteOrder">
    /// If true the template will convert data to network byte order 
    /// from little endian format, otherwise false.
    /// </typeparam>
    /// <typeparam name="use7BitEncodedSize">
    /// If true size information will written as 7-bit encoded unsigned numbers, otherwise false.
    /// </typeparam>
    /// <remarks>
    /// This class supports writing the following types from the underlying stream:
    /// <list type="bullet">
    /// <item>bool</item>
    /// <item>char</item>
    /// <item>SByte</item>
    /// <item>Byte</item>
    /// <item>wchar_t</item>
    /// <item>Int16</item>
    /// <item>UInt16</item>
    /// <item>Int32</item>
    /// <item>long</item>
    /// <item>UInt32</item>
    /// <item>unsigned long</item>
    /// <item>Int64</item>
    /// <item>UInt64</item>
    /// <item>float</item>
    /// <item>double</item>
    /// <item>TimeSpan</item>
    /// <item>DateTime</item>
    /// <item>Currency</item>
    /// <item>Guid</item>
    /// <item>std::string, std::string_view, AnsiString, std::wstring, WideString or anything else that satisfies the SimpleSpanLike concept with a value type of char or wchar_t.</item>
    /// <item>zero terminated c strings of char or wchar_t.
    /// <item>Binary</item>
    /// <item>enum types</item>
    /// <item>std::optional&lt;T&gt; containing any of the above. </item>
    /// </list>
    /// The template can also write length prefixed data to the underlying stream 
    /// from std::vector, std::array and c-style arrays, where the value type
    /// is any of the above. A write failure may leave a partially written value in the stream.
    /// Fixed-width collection sizes that do not fit in UInt32 and byte counts that overflow
    /// size_t are rejected with length_error before the length prefix is written.
    /// Read typed values in the same order with matching networkByteOrder and use7BitEncodedSize
    /// settings. Strings, including views and zero-terminated pointers, use a 7-bit byte length
    /// regardless of use7BitEncodedSize and can be read into an owning string of the same character
    /// type. Other collections use an element count. Raw writes carry no type or length information.
    /// </remarks>
    template<typename Derived, bool networkByteOrder, bool use7BitEncodedSize>
    class BinaryWriterBase
    {
        template<typename T>
        static size_t CheckedByteCount( size_t count )
        {
            if ( count > ( std::numeric_limits<size_t>::max )( ) / sizeof( T ) )
            {
                throw std::length_error( "Binary element count exceeds the supported size" );
            }
            return count * sizeof( T );
        }
    public:
        static constexpr bool NetworkByteOrder = networkByteOrder;
        static constexpr bool Use7BitEncodedSize = use7BitEncodedSize;
        using PersistedSizeType = UInt32;
    public:
        /// <summary>
        /// Writes the unsigned 64-bit value to the stream as a 7-bit encoded number.
        /// </summary>
        /// <param name="value">
        /// </param>
        constexpr void Write7BitEncoded( UInt64 value )
        {
            std::array<Byte, 9> buffer;
            auto size = Write7BitEncodedValue( value, buffer.data( ) );
            static_cast< Derived& >( *this ).Write( buffer.data( ), size );
        }

    protected:
        /// <summary>
        /// Writes values to the underlying stream in network byte order.
        /// </summary>
        /// <typeparam name="T">
        /// The type of the data to write
        /// </typeparam>
        /// <param name="data">
        /// A pointer to a buffer containing the elements to write to the stream.
        /// </param>
        /// <param name="dataSize">
        /// The number of elements to write to the stream.
        /// </param>
        template<typename T>
        void WriteInNetworkByteOrder( const T* data, size_t dataSize )
        {
            using ValueType = std::remove_cvref_t<T>;
            if constexpr ( sizeof( ValueType ) > 1 )
            {
                using DestType = ValueType;
                constexpr size_t BufferSize = 128;
                std::array<DestType, BufferSize> buffer;
                size_t numberOfFullWrites = dataSize / BufferSize;
                size_t remainingElements = dataSize % BufferSize;
                const ValueType* source = data;
                for ( size_t i = 0; i < numberOfFullWrites; ++i )
                {
                    for ( size_t j = 0; j < BufferSize; ++j )
                    {
                        buffer[j] = ByteSwap( source[j] );
                    }
                    static_cast<Derived&>( *this ).Write( reinterpret_cast<const Byte*>( buffer.data( ) ), BufferSize * sizeof( DestType ) );
                    source += BufferSize;
                }
                if ( remainingElements )
                {
                    for ( size_t j = 0; j < remainingElements; ++j )
                    {
                        buffer[j] = ByteSwap( source[j] );
                    }
                    static_cast<Derived&>( *this ).Write( reinterpret_cast<const Byte*>( buffer.data( ) ), remainingElements * sizeof( DestType ) );
                }
            }
            else if ( dataSize )
            {
                static_cast<Derived&>( *this ).Write( reinterpret_cast<const Byte*>( data ), size_t( dataSize ) );
            }
        }
    public:

        /// <summary>
        /// <para>
        /// Writes a span of characters to a stream.
        /// </para>
        /// <para>
        /// First the length of the span, in bytes, is written to the stream as a 7-bit encoded number.
        /// Followed by the characters of the argument span.
        /// </para>
        /// </summary>
        /// <typeparam name="T">
        /// std::string, std::string_view, AnsiString, std::wstring, WideString or anything else that satisfies the SimpleSpanLike concept with a value type of char or wchar_t.
        /// </typeparam>
        /// <param name="value">
        /// The span of characters to write to the stream.
        /// </param>
        template<typename SpanT>
            requires SimpleStringLike<SpanT> || IsStdBasicStringView<SpanT> || IsBasicStringView<SpanT>
        void Write( const SpanT& value )
        {
            using ValueType = typename SpanT::value_type;
            size_t count = value.size( );
            auto len = CheckedByteCount<ValueType>( count );
            if ( len && !value.data( ) )
            {
                throw std::invalid_argument( "Binary write data cannot be null" );
            }
            Write7BitEncoded( len );
            if ( len )
            {
                if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                {
                    WriteInNetworkByteOrder( value.data( ), value.size( ) );
                }
                else
                {
                    static_cast<Derived&>( *this ).Write( reinterpret_cast<const Byte*>( value.data( ) ), size_t( len ) );
                }
            }
        }
        /// <summary>
        /// Writes a zero teminated string of characters to the stream as a span of characters.
        /// </summary>
        /// <typeparam name="T">
        /// The character type of the string, either char or wchar_t.
        /// </typeparam>
        /// <param name="str">
        /// The zero terminated string.
        /// </param>
        template<typename T>
            requires ( std::is_same_v<char,T> || std::is_same_v<wchar_t, T> )
        void Write( const T* str )
        {
            if ( !str )
            {
                throw std::invalid_argument( "Binary string cannot be null" );
            }
            std::basic_string_view stringView( str );
            Write( stringView );
        }

        /// <summary>
        /// Writes size information to the stream.
        /// </summary>
        /// <param name="size">The number of elements to encode.</param>
        /// <exception cref="std::length_error">The size does not fit the selected representation.</exception>
        void WriteSize( size_t size )
        {
            if constexpr ( !Use7BitEncodedSize )
            {
                if ( size > ( std::numeric_limits<PersistedSizeType>::max )( ) )
                {
                    throw std::length_error( "Binary element count exceeds the persisted size" );
                }
            }
            if constexpr ( Use7BitEncodedSize )
            {
                Write7BitEncoded( size );
            }
            else if constexpr ( NetworkByteOrder )
            {
                UInt32 sz = ByteSwap( static_cast<UInt32>( size ) );
                static_cast<Derived&>( *this ).Write( &sz, sizeof( UInt32 ) );
            }
            else
            {
                UInt32 sz = static_cast<UInt32>( size );
                static_cast<Derived&>( *this ).Write( &sz, sizeof( UInt32 ) );
            }
        }

        /// <summary>
        /// Writes a boolean value to the stream.
        /// </summary>
        /// <typeparam name="T">
        /// Must be bool.
        /// </typeparam>
        /// <param name="value">
        /// The value to write to the stream.
        /// </param>
        template<typename T>
            requires IsBoolean<T>
        constexpr void Write( const T value )
        {
            Byte buffer = (Byte)( value ? 1 : 0 );
            static_cast<Derived&>( *this ).Write( &buffer, 1 );
        }

        /// <summary>
        /// Writes a byte sized value to the stream.
        /// </summary>
        /// <typeparam name="T">
        /// Must be char, SByte or Byte..
        /// </typeparam>
        /// <param name="value">
        /// The value to write to the stream.
        /// </param>
        template<typename T>
            requires (( IsBasicType<T> && sizeof( std::remove_cvref_t<T> ) == 1 ) && IsNotBoolean<T> && (std::is_enum_v<std::remove_cvref_t<T>> == false) )
        constexpr void Write( const T value )
        {
            static_cast<Derived&>( *this ).Write( &value, 1 );
        }

        /// <summary>
        /// Writes a value with a size larger than 1 byte to the stream.
        /// </summary>
        /// <typeparam name="T">
        /// Must be wchar_t, Int16, UInt16, Int32, long, UInt32, unsigned long, 
        /// Int64, UInt64, float, double, TimeSpan, DateTime, Currency, Guid or 
        /// an enum with a size greater than 1.
        /// </typeparam>
        /// <param name="value">
        /// The value to write to the stream.
        /// </param>
        template<typename T>
            requires ( IsBasicType<T> && sizeof( std::remove_cvref_t<T> ) > 1 && (std::is_enum_v<std::remove_cvref_t<T>> == false))
        constexpr void Write( const T value )
        {
            if constexpr ( NetworkByteOrder )
            {
                auto val = ByteSwap( value );
                static_cast<Derived&>( *this ).Write( &val, sizeof( std::remove_cvref_t<T> ) );
            }
            else
            {
                static_cast<Derived&>( *this ).Write( &value, sizeof( std::remove_cvref_t<T> ) );
            }
        }

        /// <summary>
        /// Writes an enum value to a stream.
        /// </summary>
        /// <typeparam name="T"></typeparam>
        /// <param name="value">
        /// The enum value.
        /// </param>
        template<typename T>
            requires std::is_enum_v<std::remove_cvref_t<T>>
        void Write(const T value)
        {
            Write(static_cast<std::underlying_type_t<T>>(value));
        }


        /// <summary>
        /// Writes an optional to a stream.
        /// </summary>
        /// <typeparam name="T">
        /// One of the basic data types. 
        /// </typeparam>
        /// <param name="value">
        /// A const reference to a std::optional for one of the basic types.
        /// </param>
        template<typename T>
            requires IsStdOptional<T>
        void Write( const T& value )
        {
            bool hasValue = value.has_value( );
            Write( hasValue );
            if ( hasValue )
            {
                Write( value.value( ) );
            }
        }

        /// <summary>
        /// Writes a std::vector&lt;bool&gt; or another container that matches 
        /// the SimpleSpanLike concept with a value type of bool to a stream.
        /// </summary>
        /// <typeparam name="T">
        /// Must be std::vector&lt;bool&gt; or another container that matches 
        /// the SimpleSpanLike concept with a value type of bool
        /// </typeparam>
        /// <param name="values"></param>
        template<typename T>
            requires IsBoolean<typename T::value_type> && requires ( const T& t)
            { 
                { t.size( ) }->std::same_as<typename T::size_type>;
                { t.begin( ) }->std::same_as<typename T::const_iterator>;
                { t.end( ) }->std::same_as<typename T::const_iterator>;
            }
        void Write( const T& values )
        {
            WriteSize( values.size( ) );
            for ( auto value : values )
            {
                Byte buffer = (Byte)( value ? 1 : 0 );
                static_cast<Derived&>( *this ).Write( &buffer, 1 );
            }
        }

        /// <summary>
        /// Writes a container that satisfies the SimpleSpanLike concept, but not 
        /// the SimpleStringLike concept or IsStdBasicStringView<T> and IsBasicStringView<T>; to a stream if the value type is not bool.
        /// </summary>
        /// <typeparam name="T">
        /// A container that satisfies the SimpleSpanLike concept, but not 
        /// the SimpleStringLike concept or IsStdBasicStringView<T> and IsBasicStringView<T>.
        /// The value type of the container cannot be bool.
        /// </typeparam>
        /// <param name="values"></param>
        template<SimpleSpanLike T>
            requires IsBasicType<typename T::value_type> && 
                        IsNotBoolean<typename T::value_type> && ( SimpleStringLike<T> == false && IsStdBasicStringView<T> == false && IsBasicStringView<T> == false )
        void Write( const T& values )
        {
            using ValueType = typename T::value_type;
            auto count = static_cast<size_t>( values.size( ) );
            const auto byteCount = CheckedByteCount<ValueType>( count );
            if ( byteCount && !values.data( ) )
            {
                throw std::invalid_argument( "Binary write data cannot be null" );
            }
            WriteSize( count );
            if ( byteCount )
            {
                if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                {
                    WriteInNetworkByteOrder( values.data( ), count );
                }
                else
                {
                    static_cast<Derived&>( *this ).Write( values.data( ), byteCount );
                }
            }
        }

        /// <summary>
        /// Writes a c-style array of any of the basic types to a stream.
        /// </summary>
        /// <typeparam name="T">
        /// The array element type.
        /// </typeparam>
        /// <typeparam name="N">
        /// The number of elements in the array.
        /// </typeparam>
        /// <param name="values">
        /// A reference to a c-style array. 
        /// </param>
        template<typename T, size_t N>
            requires IsBasicType<T> 
        void Write( const T (&values)[N] )
        {
            constexpr auto count = N; 
            using ValueType = std::remove_cvref_t<T>;
            WriteSize( count );
            if constexpr ( IsBoolean<ValueType> )
            {
                for ( const auto value : values )
                {
                    Write( value );
                }
            }
            else if constexpr ( NetworkByteOrder )
            {
                WriteInNetworkByteOrder( values, count );
            }
            else
            {
                static_cast<Derived&>( *this ).Write( values, CheckedByteCount<ValueType>( count ) );
            }
        }






    };


    /// <summary>A buffered binary writer for a stream.</summary>
    /// <typeparam name="StreamWriterT">The underlying stream type.</typeparam>
    /// <typeparam name="BufferSizeValue">The nonzero buffer capacity in bytes.</typeparam>
    /// <typeparam name="networkByteOrder">Whether multi-byte values use network byte order.</typeparam>
    /// <typeparam name="use7BitEncodedSize">Whether collection sizes use 7-bit encoding.</typeparam>
    /// <remarks>
    /// Flush explicitly to observe errors before destruction. Destruction flushes pending data and
    /// can throw; a failed explicit flush is not retried by the destructor. A destructor flush that
    /// throws during stack unwinding terminates the process. After a failed flush, call Flush again
    /// to retry the unwritten buffered bytes before issuing further writes. A failed Write can also
    /// leave part of its input unaccepted, including data sent directly to the stream; Flush only
    /// retries bytes retained in the buffer. The stream must report the exact number of bytes accepted
    /// by each successful write and must not accept unreported bytes when it throws.
    /// </remarks>
    template<IO::StreamWriter StreamWriterT, size_t BufferSizeValue, bool networkByteOrder = false, bool use7BitEncodedSize = true >
    class BufferedBinaryWriter : public BinaryWriterBase< BufferedBinaryWriter<StreamWriterT, BufferSizeValue, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize >
    {
    public:
        using Base = BinaryWriterBase< BufferedBinaryWriter<StreamWriterT, BufferSizeValue, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize >;

        static constexpr size_t BufferSize = BufferSizeValue;
        static_assert( BufferSize > 0 && BufferSize <= static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) );
    private:
        Byte buffer_[BufferSize];
        size_t bufferPosition_;
        StreamWriterT& outStream_;
        bool flushFailed_ = false;
    public:
        /// <summary>Constructs a buffered writer for a stream.</summary>
        /// <param name="output">The output stream, which must outlive the writer.</param>
        BufferedBinaryWriter( StreamWriterT& output )
            : bufferPosition_( 0 ), outStream_( output )
        {
        }

        BufferedBinaryWriter( const BufferedBinaryWriter& ) = delete;
        BufferedBinaryWriter& operator=( const BufferedBinaryWriter& ) = delete;
        BufferedBinaryWriter( BufferedBinaryWriter&& ) = delete;
        BufferedBinaryWriter& operator=( BufferedBinaryWriter&& ) = delete;

        ~BufferedBinaryWriter( ) noexcept( false )
        {
            if ( !flushFailed_ )
            {
                Flush( );
            }
        }

        using Base::Write;
        /// <summary>Writes data to the buffer and underlying stream.</summary>
        /// <param name="data">The bytes to write, or null when dataSize is zero.</param>
        /// <param name="dataSize">The number of bytes to write.</param>
        void Write( const void* data, size_t dataSize )
        {
            if ( flushFailed_ )
            {
                HCC_THROW( IO::IOException, L"Retry the failed buffered flush before writing" );
            }
            if ( !dataSize )
            {
                return;
            }
            if ( !data )
            {
                throw std::invalid_argument( "Binary write data cannot be null" );
            }
            auto* source = static_cast<const Byte*>( data );
            const auto available = BufferSize - bufferPosition_;
            if ( dataSize <= available )
            {
                memcpy( buffer_ + bufferPosition_, source, dataSize );
                bufferPosition_ += dataSize;
                return;
            }
            if ( available )
            {
                memcpy( buffer_ + bufferPosition_, source, available );
                source += available;
                dataSize -= available;
                bufferPosition_ += available;
            }
            Flush( );
            if ( dataSize >= BufferSize )
            {
                Internal::WriteStreamAll( outStream_, source, dataSize );
            }
            else if ( dataSize )
            {
                memcpy( buffer_, source, dataSize );
                bufferPosition_ = dataSize;
            }
        }

        /// <summary>Writes all pending buffered bytes to the underlying stream.</summary>
        /// <remarks>On failure, successfully written bytes are removed and the remaining bytes can be retried.</remarks>
        void Flush( )
        {
            size_t written = 0;
            try
            {
                while ( written < bufferPosition_ )
                {
                    written += Internal::WriteStreamChunk( outStream_, buffer_ + written, bufferPosition_ - written );
                }
            }
            catch ( ... )
            {
                if ( written )
                {
                    bufferPosition_ -= written;
                    memmove( buffer_, buffer_ + written, bufferPosition_ );
                }
                flushFailed_ = true;
                throw;
            }
            bufferPosition_ = 0;
            flushFailed_ = false;
        }
    };

    /// <summary>
    /// This template is used to implement serialization
    /// of binary data to stream objects that satisfies the
    /// IO::StreamWriter concept.
    /// </summary>
    /// <typeparam name="StreamT">
    /// A type that satisfies the IO::StreamWriter concept.
    /// </typeparam>
    /// <typeparam name="networkByteOrder">
    /// If true the template will convert data to network byte order 
    /// from little endian format, otherwise false.
    /// </typeparam>
    /// <typeparam name="use7BitEncodedSize">
    /// If true size information will written as 7-bit encoded unsigned numbers, otherwise false.
    /// </typeparam>
    template<IO::StreamWriter StreamT, bool networkByteOrder = false, bool use7BitEncodedSize = true>
    class BinaryWriter : public BinaryWriterBase<BinaryWriter<StreamT, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize>
    {
    public:
        using Base = BinaryWriterBase<BinaryWriter<StreamT, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize>;
        using StreamType = StreamT;
    protected:
        StreamType& outStream_;
    public:
        /// <summary>
        /// Constructs a BinaryWriter for the output stream.
        /// </summary>
        /// <param name="output">
        /// The output stream.
        /// </param>
        BinaryWriter( StreamType& output )
            : outStream_( output )
        {
        }


        /// <summary>
        /// Returns the stream associated with the writer. 
        /// </summary>
        /// <returns>the stream associated with the writer</returns>
        StreamType& BaseStream( )
        {
            return outStream_;
        }
        /// <summary>
        /// Avoids hiding the Write functions implemented by the base class.
        /// </summary>
        using Base::Write;
        /// <summary>
        /// Writes data to the underlying stream.
        /// </summary>
        /// <param name="data">
        /// A pointer to the data to write. The size of this buffer must be 
        /// greater of equal to the dataSize parameter.
        /// </param>
        /// <param name="dataSize">
        /// The number of bytes to write to the underlying stream.
        /// </param>
        void Write( const void* data, size_t dataSize )
        {
            Internal::WriteStreamAll( outStream_, data, dataSize );
        }

    };

}

#endif