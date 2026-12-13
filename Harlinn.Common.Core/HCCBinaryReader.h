#pragma once
#ifndef __HCCBINARYREADER_H__
#define __HCCBINARYREADER_H__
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


    /// <summary>
    /// <para>
    /// This template is used to implement deserialization
    /// of binary data using a Read function implemented by the 
    /// derived class with the following signature:
    /// </para>
    /// <code>
    /// long long Read( void* buffer, size_t bufferSize );
    /// </code>
    /// </summary>
    /// <typeparam name="Derived">
    /// The type of the derived class.
    /// </typeparam>
    /// <typeparam name="networkByteOrder">
    /// If true the template will convert data from network byte order 
    /// to little endian format, otherwise false.
    /// </typeparam>
    /// <typeparam name="use7BitEncodedSize">
    /// If true size information is expected to be 7-bit encoded, otherwise false.
    /// </typeparam>
    /// <remarks>
    /// This class supports reading of the following types from the underlying stream:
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
    /// <item>std::string</item>
    /// <item>std::wstring</item>
    /// <item>AnsiString</item>
    /// <item>WideString</item>
    /// <item>Binary</item>
    /// <item>enum types</item>
    /// <item>std::optional&lt;T&gt; containing any of the above. </item>
    /// </list>
    /// The template can also read length prefixed data from the underlying stream 
    /// into std::vector, std::array and c-style arrays, where the value type
    /// is any of the above.
    /// Typed reads accumulate partial reads and throw EndOfStreamException if the stream ends early.
    /// Invalid byte counts and misaligned string lengths cause an IOException. Excessive lengths
    /// cause a length_error. Collection destinations other than strings can be partially modified
    /// if reading fails. String destinations are replaced only after a complete read.
    /// Read values in the order written with matching networkByteOrder and use7BitEncodedSize
    /// settings. String views and zero-terminated string pointers are read into owning strings of
    /// the same character type. Raw data must be read with its externally supplied length.
    /// </remarks>
    template<typename Derived, bool networkByteOrder, bool use7BitEncodedSize>
    class BinaryReaderBase
    {
        constexpr void ReadExact( void* buffer, size_t size )
        {
            auto* destination = static_cast<Byte*>( buffer );
            while ( size )
            {
                const auto request = ( std::min )( size, static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) );
                const auto bytesRead = static_cast<Derived&>( *this ).Read( destination, request );
                if ( bytesRead < 0 || static_cast<unsigned long long>( bytesRead ) > request )
                {
                    HCC_THROW( IO::IOException, L"Invalid stream read result" );
                }
                if ( bytesRead == 0 )
                {
                    HCC_THROW( IO::EndOfStreamException );
                }
                destination += static_cast<size_t>( bytesRead );
                size -= static_cast<size_t>( bytesRead );
            }
        }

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
        /// Reads and decodes a 7-bit encoded unsigned 64-bit integer.
        /// </summary>
        /// <returns>
        /// The decoded unsigned 64-bit integer.
        /// </returns>
        constexpr UInt64 Read7BitEncoded( )
        {
            return Read7BitEncodedUInt64( *this );
        }

        /// <summary>
        /// Reads size information from the underlying stream. This is usually
        /// the count of elements that comes next in the stream.
        /// </summary>
        /// <returns>
        /// The size retrieved from the stream.
        /// </returns>
        size_t ReadSize( )
        {
            if constexpr ( Use7BitEncodedSize )
            {
                const auto size = Read7BitEncoded( );
                if ( size > ( std::numeric_limits<size_t>::max )( ) )
                {
                    throw std::length_error( "Binary size exceeds the supported size" );
                }
                return static_cast<size_t>( size );
            }
            else
            {
                auto size = static_cast<size_t>( Read<UInt32>( ) );
                return size;
            }
        }

        /// <summary>
        /// Reads a boolean value from the stream. 
        /// </summary>
        /// <typeparam name="T">
        /// Must be bool.
        /// </typeparam>
        /// <returns>The boolean value.</returns>
        template<typename T>
            requires IsBoolean<T>
        T Read( )
        {
            Byte value;
            ReadExact( &value, 1 );
            return value != 0;
        }
        /// <summary>
        /// Reads a boolean value from the stream and writes it to the 
        /// bool variable referenced by the value parameter. 
        /// </summary>
        /// <typeparam name="T">
        /// Must be bool.
        /// </typeparam>
        /// <param name="value">
        /// A reference to the variable that will receive the value read 
        /// by the function.
        /// </param>
        template<typename T>
            requires IsBoolean<T>
        void Read( T& value )
        {
            value = Read<bool>( );
        }

        /// <summary>
        /// Reads a non-boolean byte sized value from the stream and writes
        /// it to the byte sized variable referenced by the value parameter. 
        /// </summary>
        /// <typeparam name="T">
        /// Must be char, SByte, Byte or a byte sized enum.
        /// </typeparam>
        /// <param name="value">
        /// A reference to the variable that will receive the value read 
        /// by the function.
        /// </param>
        template<typename T>
            requires ( ( IsBasicType<T> && sizeof( std::remove_cvref_t<T> ) == 1 ) && IsNotBoolean<T> )
        constexpr void Read( T& value )
        {
            ReadExact( &value, 1 );
        }

        /// <summary>
        /// Reads a non-boolean byte sized value from the stream
        /// and returns the value.
        /// </summary>
        /// <typeparam name="T">
        /// Must be char, SByte, Byte or a byte sized enum.
        /// </typeparam>
        /// <returns>The value read from the stream.</returns>
        template<typename T>
            requires ( ( IsBasicType<T> && sizeof( std::remove_cvref_t<T> ) == 1 ) && IsNotBoolean<T> )
        constexpr std::remove_cvref_t<T> Read( )
        {
            std::remove_cvref_t<T> value;
            Read( value );
            return value;
        }

        /// <summary>
        /// Reads a value with size greater than 1 from the stream and writes
        /// it to the variable referenced by the value parameter. 
        /// </summary>
        /// <typeparam name="T">
        /// Must be wchar_t, Int16, UInt16, Int32, long, UInt32, unsigned long, 
        /// Int64, UInt64, float, double, TimeSpan, DateTime, Currency, Guid or 
        /// an enum with a size greater than 1.
        /// </typeparam>
        /// <param name="value">
        /// A reference to the variable that will receive the value read 
        /// by the function.
        /// </param>
        template<typename T>
            requires ( (IsBasicType<T> || std::is_enum_v<T> ) && sizeof( std::remove_cvref_t<T> ) > 1 )
        constexpr void Read( T& value )
        {
            using Type = std::remove_cvref_t<T>;
            if constexpr ( std::is_enum_v<Type> )
            {
                std::underlying_type_t<Type> v = 0;
                Read( v );
                value = static_cast<Type>( v );
            }
            else
            {
                Type readValue;
                ReadExact( &readValue, sizeof( Type ) );
                if constexpr ( NetworkByteOrder )
                {
                    value = ByteSwap( readValue );
                }
                else
                {
                    value = readValue;
                }
            }
        }
        /// <summary>
        /// Reads a value with size greater than 1 from the stream
        /// and returns the value.
        /// </summary>
        /// <typeparam name="T">
        /// Must be wchar_t, Int16, UInt16, Int32, long, UInt32, unsigned long, 
        /// Int64, UInt64, float, double, TimeSpan, DateTime, Currency, Guid or 
        /// an enum with a size greater than 1.
        /// </typeparam>
        /// <returns>The value read from the stream.</returns>
        template<typename T>
            requires ( (IsBasicType<T> || std::is_enum_v<T>) && sizeof( std::remove_cvref_t<T> ) > 1 )
        constexpr std::remove_cvref_t<T> Read( )
        {
            std::remove_cvref_t<T> value;
            Read( value );
            return value;
        }

        /// <summary>
        /// Reads a std::optional from the stream and places the result
        /// in the variable referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// An optional containing a default-constructible type supported by Read.
        /// </typeparam>
        /// <param name="value">
        /// A reference to the variable that will receive the value read from the stream.
        /// </param>
        template<typename T>
            requires IsStdOptional<T>
        void Read( T& value )
        {
            auto hasValue = Read<bool>( );
            if ( hasValue )
            {
                typename T::value_type replacement{};
                Read( replacement );
                value = std::move( replacement );
            }
            else
            {
                value.reset( );
            }
        }
        /// <summary>
        /// Reads a std::optional from the stream and returns the result.
        /// </summary>
        /// <typeparam name="T">
        /// An optional containing a default-constructible type supported by Read.
        /// </typeparam>
        /// <returns>
        /// The result.
        /// </returns>
        template<typename T>
            requires IsStdOptional<T>
        std::remove_cvref_t<T> Read( )
        {
            std::remove_cvref_t<T> result;
            Read( result );
            return result;
        }


        /// <summary>
        /// Reads a string from the stream and places the result
        /// in the value referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// A string type that satisfies the StringLike concept.
        /// </typeparam>
        /// <param name="result">
        /// A reference to the variable that will receive the result.
        /// </param>
        template<StringLike T>
        void Read( T& result )
        {
            using ValueType = typename T::value_type;
            const auto byteLength = Read7BitEncoded( );
            if ( byteLength % sizeof( ValueType ) != 0 )
            {
                HCC_THROW( IO::IOException, L"Invalid string byte length" );
            }
            if ( byteLength > ( std::numeric_limits<size_t>::max )( ) )
            {
                throw std::length_error( "Binary string length exceeds the supported size" );
            }
            const auto stringLength = static_cast<size_t>( byteLength ) / sizeof( ValueType );
            if ( stringLength > static_cast<size_t>( ( std::numeric_limits<typename T::size_type>::max )( ) ) )
            {
                throw std::length_error( "Binary string length exceeds the destination maximum" );
            }
            if constexpr ( requires { result.max_size( ); } )
            {
                if ( stringLength > static_cast<size_t>( result.max_size( ) ) )
                {
                    throw std::length_error( "Binary string length exceeds the destination maximum" );
                }
            }
            T replacement;
            replacement.resize( static_cast<typename T::size_type>( stringLength ) );
            if ( byteLength )
            {
                ReadExact( replacement.data( ), static_cast<size_t>( byteLength ) );
                if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                {
                    for ( auto& character : replacement )
                    {
                        character = ByteSwap( character );
                    }
                }
            }
            result = std::move( replacement );
        }

        /// <summary>
        /// Reads a string from the stream and returns the result.
        /// </summary>
        /// <typeparam name="T">
        /// A string type that satisfies the StringLike concept.
        /// </typeparam>
        /// <returns>
        /// The result.
        /// </returns>
        template<StringLike T>
        std::remove_cvref_t<T> Read( )
        {
            std::remove_cvref_t<T> result;
            Read( result );
            return result;
        }

        /// <summary>
        /// Reads a sequence of bytes representing boolean values from the stream and places the result
        /// in the value referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// must be std::vector<bool>
        /// </typeparam>
        /// <param name="result">
        /// A reference to the variable that will receive the result.
        /// </param>
        template<typename T>
            requires ( IsStdVector<T>&& IsBoolean<typename T::value_type> )
        void Read( T& result )
        {
            const auto count = ReadSize( );
            if ( count > result.max_size( ) )
            {
                throw std::length_error( "Binary element count exceeds the destination maximum" );
            }
            result.clear( );
            result.reserve( count );
            for ( size_t i = 0; i < count; ++i )
            {
                result.emplace_back( Read<bool>( ) );
            }
        }

        /// <summary>
        /// Reads a sequence of elements representing non-boolean values from the stream and places the result
        /// in the value referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// std::vector or Core::Vector where the value type is one of the basic data types except for bool. 
        /// </typeparam>
        /// <param name="result">
        /// A reference to the variable that will receive the result.
        /// </param>
        template<typename T>
            requires (( (IsStdVector<T> || std::is_same_v<T,Binary> ) && IsBasicType<typename T::value_type> && IsNotBoolean<typename T::value_type> ) ||
                ( IsCoreVector<T> && IsBasicType<typename T::value_type> ) )
        void Read( T& result )
        {
            using ValueType = typename T::value_type;
            const auto count = ReadSize( );
            const auto numberOfBytesToRead = CheckedByteCount<ValueType>( count );
            if ( count > static_cast<size_t>( result.max_size( ) ) ||
                count > static_cast<size_t>( ( std::numeric_limits<typename T::size_type>::max )( ) ) )
            {
                throw std::length_error( "Binary element count exceeds the destination maximum" );
            }
            result.resize( static_cast<typename T::size_type>( count ) );
            if ( count )
            {
                if constexpr ( IsBoolean<ValueType> )
                {
                    for ( size_t i = 0; i < count; ++i )
                    {
                        result[ static_cast<typename T::size_type>( i ) ] = Read<bool>( );
                    }
                }
                else
                {
                    ReadExact( result.data( ), numberOfBytesToRead );
                    if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                    {
                        ValueType* data = result.data( );
                        for ( size_t i = 0; i < count; ++i )
                        {
                            data[i] = ByteSwap( data[i] );
                        }
                    }
                }
            }
        }

        /// <summary>Reads length-prefixed binary data into a fixed-capacity buffer.</summary>
        /// <typeparam name="maxSize">The destination capacity in bytes.</typeparam>
        /// <param name="result">The destination buffer.</param>
        /// <exception cref="std::length_error">The encoded length exceeds the destination capacity.</exception>
        template<size_t maxSize>
        void Read( FixedBinary<maxSize>& result )
        {
            const auto count = ReadSize( );
            if ( count > maxSize )
            {
                throw std::length_error( "Binary element count exceeds the destination maximum" );
            }
            FixedBinary<maxSize> replacement;
            if ( count )
            {
                ReadExact( replacement.data( ), count );
            }
            result = FixedBinary<maxSize>( replacement.data( ), count );
        }

        /// <summary>
        /// Reads a sequence of elements representing values from the stream and places the result
        /// in the value referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// std::array where the value type is one of the basic data types. 
        /// </typeparam>
        /// <param name="result">
        /// A reference to the variable that will receive the result.
        /// </param>
        template<typename T>
            requires ( IsBasicType<typename T::value_type> && IsArrayContainer<T> )
        void Read( T& result )
        {
            using ValueType = typename T::value_type;
            auto count = ReadSize( );
            if ( count != result.size( ) )
            {
                HCC_THROW(ArgumentException, L"Unexpected array size", L"result" );
            }

            if ( count != 0 )
            {
                if constexpr ( IsBoolean<ValueType> )
                {
                    for ( auto& value : result )
                    {
                        value = Read<bool>( );
                    }
                }
                else
                {
                    ReadExact( result.data( ), CheckedByteCount<ValueType>( count ) );
                    if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                    {
                        ValueType* data = result.data( );
                        for ( size_t i = 0; i < count; ++i )
                        {
                            data[i] = ByteSwap( data[i] );
                        }
                    }
                }
            }
        }

        /// <summary>
        /// Reads a sequence of elements representing values from the stream and places the result
        /// in the value referenced by the argument.
        /// </summary>
        /// <typeparam name="T">
        /// a c-style array type where the element type is one of the basic data types. 
        /// </typeparam>
        /// <param name="result">
        /// A reference to the variable that will receive the result.
        /// </param>
        template<typename T, size_t N>
            requires IsBasicType<T>
        void Read( T ( &result )[N] )
        {
            constexpr auto arraySize = N;
            using ValueType = T;
            auto count = ReadSize( );
            if ( count != arraySize )
            {
                HCC_THROW(ArgumentException, L"Unexpected array size", L"result" );
            }

            if ( arraySize != 0 )
            {
                if constexpr ( IsBoolean<ValueType> )
                {
                    for ( auto& value : result )
                    {
                        value = Read<bool>( );
                    }
                }
                else
                {
                    ReadExact( result, CheckedByteCount<ValueType>( arraySize ) );
                    if constexpr ( NetworkByteOrder && sizeof( ValueType ) > 1 )
                    {
                        for ( size_t i = 0; i < arraySize; ++i )
                        {
                            result[i] = ByteSwap( result[i] );
                        }
                    }
                }
            }
        }

    };


    /// <summary>A buffered binary reader for a stream.</summary>
    /// <typeparam name="StreamT">The underlying stream type.</typeparam>
    /// <typeparam name="BufferSizeValue">The nonzero buffer capacity in bytes.</typeparam>
    /// <typeparam name="networkByteOrder">Whether multi-byte values use network byte order.</typeparam>
    /// <typeparam name="use7BitEncodedSize">Whether collection sizes use 7-bit encoding.</typeparam>
    /// <remarks>Reading from the underlying stream directly can skip bytes already buffered by this reader.</remarks>
    template<typename StreamT, size_t BufferSizeValue, bool networkByteOrder = false, bool use7BitEncodedSize = true>
    class BufferedBinaryReader : public BinaryReaderBase<BufferedBinaryReader<StreamT, BufferSizeValue, networkByteOrder, use7BitEncodedSize >, networkByteOrder, use7BitEncodedSize >
    {
    public:
        using Base = BinaryReaderBase<BufferedBinaryReader<StreamT, BufferSizeValue, networkByteOrder, use7BitEncodedSize >, networkByteOrder, use7BitEncodedSize >;
        using StreamType = StreamT;
        static constexpr size_t BufferSize = BufferSizeValue;
        static_assert( BufferSize > 0 && BufferSize <= static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) );
    protected:
        Byte buffer_[BufferSize];
        size_t bufferPosition_;
        size_t bytesInBuffer_;
        StreamType& inStream_;
    public:
        /// <summary>Constructs a buffered reader for the specified stream.</summary>
        /// <param name="stream">The underlying stream, which must outlive the reader.</param>
        BufferedBinaryReader( StreamType& stream )
            : bufferPosition_( 0 ), bytesInBuffer_( 0 ), inStream_( stream )
        {
        }

        /// <summary>Returns the underlying stream.</summary>
        /// <returns>The underlying stream.</returns>
        StreamType& BaseStream( )
        {
            return inStream_;
        }
        using Base::Read;
        /// <summary>Reads up to the requested number of bytes, including any buffered bytes.</summary>
        /// <param name="buffer">The destination buffer, or null when bufferSize is zero.</param>
        /// <param name="bufferSize">The maximum number of bytes to read.</param>
        /// <returns>The number of bytes read; zero indicates end of stream.</returns>
        long long Read( void* buffer, size_t bufferSize )
        {
            if ( bufferSize > static_cast<size_t>( ( std::numeric_limits<long long>::max )( ) ) )
            {
                throw std::length_error( "Binary read size exceeds the supported size" );
            }
            if ( !bufferSize )
            {
                return 0;
            }
            if ( !buffer )
            {
                throw std::invalid_argument( "Binary read buffer cannot be null" );
            }
            auto* destination = static_cast<Byte*>( buffer );
            const auto available = bytesInBuffer_ - bufferPosition_;
            const auto buffered = ( std::min )( available, bufferSize );
            if ( buffered )
            {
                memcpy( destination, buffer_ + bufferPosition_, buffered );
                bufferPosition_ += buffered;
            }
            if ( buffered == bufferSize )
            {
                return static_cast<long long>( buffered );
            }
            destination += buffered;
            const auto remaining = bufferSize - buffered;
            bufferPosition_ = 0;
            bytesInBuffer_ = 0;
            const bool direct = remaining >= BufferSize;
            const auto request = direct ? remaining : BufferSize;
            const auto received = static_cast<long long>( inStream_.Read( direct ? destination : buffer_, request ) );
            if ( received < 0 || static_cast<unsigned long long>( received ) > request )
            {
                HCC_THROW( IO::IOException, L"Invalid stream read result" );
            }
            const auto count = static_cast<size_t>( received );
            if ( direct )
            {
                return static_cast<long long>( buffered + count );
            }
            bytesInBuffer_ = count;
            const auto copied = ( std::min )( count, remaining );
            if ( copied )
            {
                memcpy( destination, buffer_, copied );
                bufferPosition_ = copied;
            }
            return static_cast<long long>( buffered + copied );
        }
    };

    /// <summary>
    /// This template is used to implement deserialization
    /// of binary data from stream objects that satisfies the
    /// IO::StreamReader concept.
    /// </summary>
    /// <typeparam name="StreamT">
    /// A type that satisfies the IO::StreamReader concept.
    /// </typeparam>
    /// <typeparam name="networkByteOrder">
    /// If true the template will convert data from network byte order 
    /// to little endian format, otherwise false.
    /// </typeparam>
    /// <typeparam name="use7BitEncodedSize">
    /// If true size information is expected to be 7-bit encoded, otherwise false.
    /// </typeparam>
    template< IO::StreamReader StreamT, bool networkByteOrder = false, bool use7BitEncodedSize = true >
    class BinaryReader : public BinaryReaderBase<BinaryReader<StreamT, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize>
    {
    public:
        using Base = BinaryReaderBase<BinaryReader<StreamT, networkByteOrder, use7BitEncodedSize>, networkByteOrder, use7BitEncodedSize>;
        using StreamType = StreamT;
    protected:
        StreamType& inStream_;
    public:
        /// <summary>
        /// Constructs a BinaryReader for the stream.
        /// </summary>
        /// <param name="stream">
        /// The input stream.
        /// </param>
        BinaryReader( StreamType& stream )
            : inStream_( stream )
        {
        }

        /// <summary>
        /// Provides access to the underlying stream.
        /// </summary>
        /// <returns>
        /// </returns>
        StreamType& BaseStream( )
        {
            return inStream_;
        }
        /// <summary>
        /// Avoids hiding the various Read implementations implemented 
        /// in the base template class.
        /// </summary>
        using Base::Read;

        /// <summary>
        /// Reads data from the underlying stream.
        /// </summary>
        /// <param name="buffer">
        /// A pointer to the buffer that will receive the data. The size 
        /// of the buffer must be greater or equal to the value passed in 
        /// the bufferSize argument.
        /// </param>
        /// <param name="bufferSize">
        /// The number bytes to read from the stream.
        /// </param>
        /// <returns>
        /// The number of bytes placed in the buffer by this function.
        /// </returns>
        long long Read( void* buffer, size_t bufferSize )
        {
            return inStream_.Read( buffer, bufferSize );
        }
    };


}


#endif
