#pragma once
#ifndef __HCCGUID_H__
#define __HCCGUID_H__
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
#include <HCCExport.h>
#include <bit>
#include <string_view>

namespace Harlinn::Common::Core
{
    class Guid;
    template<typename T>
    concept GuidType = std::is_same_v<GUID, T> || std::is_same_v<Guid, T> || std::is_same_v<boost::uuids::uuid, T>;
    /// <summary>
    /// Represents a globally unique identifier (GUID).
    /// </summary>
    /// <remarks>
    /// A GUID is a 128-bit integer (16 bytes) that can be used across all computers and networks wherever
    /// a unique identifier is required. Comparisons and byte-array and Boost UUID conversions use the
    /// Windows GUID memory representation, not RFC 4122 wire order. Use FromRfc4122Bytes and
    /// ToRfc4122Bytes for interchange in UUID text or network byte order.
    /// </remarks>
    class Guid
    {
    public:
        using Bytes = std::array<Byte, 16>;
    private:
        struct DataT : GUID
        {
            using Base = GUID;
            constexpr DataT( ) noexcept
                : Base{}
            {
            }

            constexpr DataT( const GUID& g ) noexcept
                : Base( g )
            {
            }

            constexpr DataT( const boost::uuids::uuid& g ) noexcept
                : Base( std::bit_cast<GUID>(g) )
            {
            }

            constexpr DataT( uint64_t lo, uint64_t hi ) noexcept
                : Base{ static_cast<decltype( GUID::Data1 )>( lo ), static_cast<decltype( GUID::Data2 )>( lo >> 32 ), static_cast<decltype( GUID::Data3 )>( lo >> 48 ),
                    { static_cast<Byte>( hi ), static_cast<Byte>( hi >> 8 ), static_cast<Byte>( hi >> 16 ), static_cast<Byte>( hi >> 24 ),
                      static_cast<Byte>( hi >> 32 ), static_cast<Byte>( hi >> 40 ), static_cast<Byte>( hi >> 48 ), static_cast<Byte>( hi >> 56 ) } }
            {
            }

            constexpr DataT( const uint64_t values[ 2 ] ) noexcept
                : DataT( values[ 0 ], values[ 1 ] )
            { }

            constexpr DataT( UInt32 d1, UInt16 d2, UInt16 d3, Byte d4, Byte d5, Byte d6, Byte d7, Byte d8, Byte d9, Byte d10, Byte d11 ) noexcept
                : Base{ d1, d2, d3, {d4, d5, d6, d7, d8, d9, d10, d11 } }
            {
            }

            constexpr DataT( const Bytes& bytes ) noexcept
                : Base{ std::bit_cast<GUID>( bytes )}
            {
            }

            constexpr DataT( Byte b1, Byte b2, Byte b3, Byte b4, Byte b5, Byte b6, Byte b7, Byte b8, Byte b9, Byte b10, Byte b11, Byte b12, Byte b13, Byte b14, Byte b15, Byte b16 ) noexcept
                : DataT{ Bytes{b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13, b14, b15, b16} }
            {
            }

            constexpr DataT( const Byte values[ 16 ] ) noexcept
                : DataT( values[ 0 ], values[ 1 ], values[ 2 ], values[ 3 ], values[ 4 ], values[ 5 ], values[ 6 ], values[ 7 ], values[ 8 ], values[ 9 ], values[ 10 ], values[ 11 ], values[ 12 ], values[ 13 ], values[ 14 ], values[ 15 ] )
            {
            }



            constexpr UInt64 Lo( ) const
            {
                return static_cast< UInt64 >( Base::Data1 ) | ( static_cast< UInt64 >( Base::Data2 ) << 32 ) | ( static_cast< UInt64 >( Base::Data3 ) << 48 );
            }

            constexpr UInt64 Hi( ) const noexcept
            {
                return std::bit_cast< UInt64 >( Base::Data4 );
            }

            constexpr Byte ByteAt( size_t index ) const noexcept
            {
                if ( index < 4 ) return static_cast<Byte>( Base::Data1 >> ( index * 8 ) );
                if ( index < 6 ) return static_cast<Byte>( Base::Data2 >> ( ( index - 4 ) * 8 ) );
                if ( index < 8 ) return static_cast<Byte>( Base::Data3 >> ( ( index - 6 ) * 8 ) );
                return Base::Data4[index - 8];
            }
        };
        
        DataT data_;
    public:
        constexpr Guid() noexcept
            : data_()
        { }

        constexpr Guid( const GUID& other ) noexcept
            : data_( other )
        {
        }

        constexpr Guid( const std::array<Byte,16>& other ) noexcept
            : data_( other )
        {
        }

        constexpr Guid( const boost::uuids::uuid& other ) noexcept
            : data_( other )
        {
        }

        constexpr Guid( uint64_t lo, uint64_t hi ) noexcept
            : data_( lo, hi )
        {
        }

        constexpr Guid( const uint64_t values[ 2 ] ) noexcept
            : data_( values )
        {
        }



        constexpr Guid( UInt32 d1, UInt16 d2, UInt16 d3, Byte d4, Byte d5, Byte d6, Byte d7, Byte d8, Byte d9, Byte d10, Byte d11 ) noexcept
            : data_( d1, d2, d3, d4, d5, d6, d7, d8, d9, d10, d11 )
        {
            
        }

        constexpr Guid( Byte b1, Byte b2, Byte b3, Byte b4, Byte b5, Byte b6, Byte b7, Byte b8, Byte b9, Byte b10, Byte b11, Byte b12, Byte b13, Byte b14, Byte b15, Byte b16 ) noexcept
            : data_( b1, b2, b3, b4, b5, b6, b7, b8, b9, b10, b11, b12, b13, b14, b15, b16 )
        {

        }

        constexpr Guid( const Byte values[ 16 ] ) noexcept
            : data_( values )
        {
        }


        /// <summary>
        /// <para>
        /// Creates a new Guid by incrementing Hi as the low-order word and carrying into Lo.
        /// The value wraps to zero on overflow; this is not the same as comparison order.
        /// </para>
        /// <para>
        /// This can be useful when writing tests that are easier 
        /// to implement with predictable values for the Guids.
        /// </para>
        /// </summary>
        /// <returns>
        /// The 'next' Guid value.
        /// </returns>
        constexpr Guid Next( ) const noexcept
        {
            if ( data_.Hi() != MAXUINT64 )
            {
                return Guid( data_.Lo( ), data_.Hi( ) + 1 );
            }
            else
            {
                return Guid( data_.Lo( ) + 1, 0 );
            }
        }

        /// <summary>
        /// Compares the unsigned bytes of two GUIDs lexicographically in Windows memory order.
        /// </summary>
        /// <param name="other">
        /// 
        /// </param>
        /// <returns>
        /// <list>
        ///   <item><c>result &gt; 0</c> when this Guid is greater than the other Guid</item>
        ///   <item><c>result == 0</c> when this Guid is equal to the other Guid</item>
        ///   <item><c>result &lt; 0</c> when this Guid is less than the other Guid</item>
        /// </list>
        /// </returns>
        constexpr int CompareTo( const Guid& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) )
            {
                for ( size_t i = 0; i < 16; ++i )
                {
                    const auto left = data_.ByteAt( i );
                    const auto right = other.data_.ByteAt( i );
                    if ( left != right ) return left < right ? -1 : 1;
                }
                return 0;
            }
            const auto self = _mm_loadu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            const auto rhs = _mm_loadu_si128( reinterpret_cast<const __m128i*>( &other.data_ ) );
            const unsigned differences = static_cast<unsigned>( ~_mm_movemask_epi8( _mm_cmpeq_epi8( self, rhs ) ) ) & 0xffffu;
            if ( !differences ) return 0;
            const auto index = std::countr_zero( differences );
            const auto* left = reinterpret_cast<const unsigned char*>( &data_ );
            const auto* right = reinterpret_cast<const unsigned char*>( &other.data_ );
            return left[index] < right[index] ? -1 : 1;
        }

        /// <summary>
        /// Test if this Guid is empty, meaning every byte of the Guid is 0.
        /// </summary>
        /// <returns>
        /// true if the Guid is empty.
        /// </returns>
        constexpr bool empty( ) const noexcept
        {
            return data_.Lo( ) == 0 && data_.Hi( ) == 0;
        }

        /// <summary>
        /// Test if this Guid is empty, meaning every byte of the Guid is 0.
        /// </summary>
        /// <returns>
        /// true if the Guid is empty.
        /// </returns>
        constexpr bool IsEmpty( ) const noexcept
        {
            return empty( );
        }

        /// <summary>
        /// Test if the Guid is not empty.
        /// </summary>
        constexpr explicit operator bool( ) const noexcept
        {
            return !empty( );
        }
        /// <summary>
        /// Constructs a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style character string.
        /// </param>
        HCC_EXPORT explicit Guid( const char* uuid );
        /// <summary>
        /// Constructs a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style wide character string.
        /// </param>
        HCC_EXPORT explicit Guid( const wchar_t* uuid );
        /// <summary>
        /// Constructs a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to an AnsiString.
        /// </param>
        HCC_EXPORT explicit Guid( const AnsiString& uuid );
        /// <summary>
        /// Constructs a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to a WideString.
        /// </param>
        HCC_EXPORT explicit Guid( const WideString& uuid );

        /// <summary>
        /// Tries to parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// The result is cleared on failure.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style character string.
        /// </param>
        /// <returns>
        /// true if the successfully parsed a Guid, otherwise false.
        /// </returns>
        HCC_EXPORT static bool TryParse( const char* uuid, Guid& result );
        /// <summary>
        /// Tries to parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// The result is cleared on failure.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style wide character string.
        /// </param>
        /// <returns>
        /// true if the successfully parsed a Guid, otherwise false.
        /// </returns>
        HCC_EXPORT static bool TryParse( const wchar_t* uuid, Guid& result ) noexcept;
        /// <summary>
        /// Tries to parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// The result is cleared on failure.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to an AnsiString.
        /// </param>
        /// <returns>
        /// true if the successfully parsed a Guid, otherwise false.
        /// </returns>
        HCC_EXPORT static bool TryParse( const AnsiString& uuid, Guid& result );
        /// <summary>
        /// Tries to parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// The result is cleared on failure.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to a WideString.
        /// </param>
        /// <returns>
        /// true if the successfully parsed a Guid, otherwise false.
        /// </returns>
        HCC_EXPORT static bool TryParse( const WideString& uuid, Guid& result ) noexcept;

        /// <summary>Parses a bounded ASCII GUID string, with or without braces.</summary>
        /// <param name="uuid">The complete input, which need not be null terminated.</param>
        /// <param name="result">Receives the parsed GUID, or an empty GUID on failure.</param>
        /// <returns>True if the entire input is a valid GUID.</returns>
        HCC_EXPORT static bool TryParse( std::string_view uuid, Guid& result ) noexcept;
        /// <summary>Parses a bounded wide GUID string, with or without braces.</summary>
        /// <param name="uuid">The complete input, which need not be null terminated.</param>
        /// <param name="result">Receives the parsed GUID, or an empty GUID on failure.</param>
        /// <returns>True if the entire input is a valid GUID.</returns>
        HCC_EXPORT static bool TryParse( std::wstring_view uuid, Guid& result ) noexcept;

        /// <summary>Parses an entire string-like GUID value, with or without braces.</summary>
        /// <typeparam name="StringT">A string-like type containing char or wchar_t characters.</typeparam>
        /// <param name="uuid">The complete input.</param>
        /// <param name="result">Receives the parsed GUID, or an empty GUID on failure.</param>
        /// <returns>True if the entire input is a valid GUID.</returns>
        template<SimpleStringLike StringT>
            requires ( std::is_same_v<StringT, AnsiString> == false && std::is_same_v<StringT, WideString> == false )
        static bool TryParse( const StringT& uuid, Guid& result )
        {
            return TryParse( std::basic_string_view<typename StringT::value_type>( uuid.c_str( ), uuid.size( ) ), result );
        }

        /// <summary>
        /// Parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style character string.
        /// </param>
        /// <returns>
        /// The parsed Guid.
        /// </returns>
        HCC_EXPORT static Guid Parse( const char* uuid );
        /// <summary>
        /// Parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A zero terminated c-style wide character string.
        /// </param>
        /// <returns>
        /// The parsed Guid.
        /// </returns>
        HCC_EXPORT static Guid Parse( const wchar_t* uuid );
        /// <summary>
        /// Parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to an AnsiString.
        /// </param>
        /// <returns>
        /// The parsed Guid.
        /// </returns>
        HCC_EXPORT static Guid Parse( const AnsiString& uuid );
        /// <summary>
        /// Parse a Guid from its string representation.
        /// The format is xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx, optionally enclosed in braces.
        /// </summary>
        /// <param name="uuid">
        /// A const reference to a WideString.
        /// </param>
        /// <returns>
        /// The parsed Guid.
        /// </returns>
        HCC_EXPORT static Guid Parse( const WideString& uuid );

        /// <summary>Parses a bounded ASCII GUID string, with or without braces.</summary>
        /// <param name="uuid">The complete input.</param>
        /// <returns>The parsed GUID.</returns>
        /// <exception cref="std::invalid_argument">The input is not a valid GUID.</exception>
        HCC_EXPORT static Guid Parse( std::string_view uuid );
        /// <summary>Parses a bounded wide GUID string, with or without braces.</summary>
        /// <param name="uuid">The complete input.</param>
        /// <returns>The parsed GUID.</returns>
        /// <exception cref="std::invalid_argument">The input is not a valid GUID.</exception>
        HCC_EXPORT static Guid Parse( std::wstring_view uuid );

        /// <summary>Parses an entire string-like GUID value, with or without braces.</summary>
        /// <typeparam name="StringT">A string-like type containing char or wchar_t characters.</typeparam>
        /// <param name="uuid">The complete input.</param>
        /// <returns>The parsed GUID.</returns>
        /// <exception cref="std::invalid_argument">The input is not a valid GUID.</exception>
        template<SimpleStringLike StringT>
            requires ( std::is_same_v<StringT,AnsiString> == false && std::is_same_v<StringT, WideString> == false )
        static Guid Parse( const StringT& uuid )
        {
            return Parse( std::basic_string_view<typename StringT::value_type>( uuid.c_str( ), uuid.size( ) ) );
        }

        HCC_EXPORT WideString ToWideString( ) const;
        HCC_EXPORT AnsiString ToAnsiString( ) const;

        HCC_EXPORT const GUID& AsGuid( ) const
        {
            return data_;
        }

        HCC_EXPORT static bool IsGuid( const WideString& uuid );

        HCC_EXPORT friend std::ostream& operator << ( std::ostream& stream, const Guid& guid );

        /// <summary>
        /// Creates a new Guid value.
        /// </summary>
        /// <returns>
        /// The Guid containing the new Guid value.
        /// </returns>
        HCC_EXPORT static Guid NewGuid( );

        /// <summary>
        /// Creates a new Guid value.
        /// </summary>
        /// <returns>
        /// The Guid containing the new Guid value.
        /// </returns>
        static Guid New( )
        {
            return NewGuid( );
        }

        /// <summary>
        /// Retrieves the last eight Windows GUID memory bytes as a little-endian integer.
        /// </summary>
        /// <returns>
        /// The last eight bytes as an unsigned 64-bit integer.
        /// </returns>
        constexpr uint64_t Hi( ) const noexcept
        {
            return data_.Hi( );
        }
        /// <summary>
        /// Retrieves the first eight Windows GUID memory bytes as a little-endian integer.
        /// </summary>
        /// <returns>
        /// The first eight bytes as an unsigned 64-bit integer.
        /// </returns>

        constexpr uint64_t Lo( ) const noexcept
        {
            return data_.Lo( );
        }

        /// <summary>
        /// Retrieves the data of this Guid as a std::array&lt;Byte, 16&gt;.
        /// </summary>
        /// <returns>
        /// The data of this Guid as a std::array&lt;Byte, 16&gt;.
        /// </returns>
        constexpr std::array<Byte, 16> ToArray( ) const noexcept
        {
            Bytes result{};
            for ( size_t i = 0; i < result.size( ); ++i ) result[i] = data_.ByteAt( i );
            return result;
        }

        /// <summary>Constructs a GUID from RFC 4122 network-order bytes.</summary>
        /// <param name="bytes">The 16 bytes in UUID text order.</param>
        /// <returns>The corresponding GUID.</returns>
        static constexpr Guid FromRfc4122Bytes( const Bytes& bytes ) noexcept
        {
            return Guid( ( static_cast<UInt32>( bytes[0] ) << 24 ) | ( static_cast<UInt32>( bytes[1] ) << 16 ) | ( static_cast<UInt32>( bytes[2] ) << 8 ) | bytes[3],
                static_cast<UInt16>( ( bytes[4] << 8 ) | bytes[5] ), static_cast<UInt16>( ( bytes[6] << 8 ) | bytes[7] ),
                bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15] );
        }

        /// <summary>Returns the GUID as RFC 4122 network-order bytes.</summary>
        /// <returns>The 16 bytes in UUID text order.</returns>
        constexpr Bytes ToRfc4122Bytes( ) const noexcept
        {
            auto result = ToArray( );
            std::swap( result[0], result[3] );
            std::swap( result[1], result[2] );
            std::swap( result[4], result[5] );
            std::swap( result[6], result[7] );
            return result;
        }

        /// <summary>
        /// Retrieves the data of this Guid as a std::array&lt;Byte, 16&gt;.
        /// </summary>
        /// <returns>
        /// The data of this Guid as a std::array&lt;Byte, 16&gt;.
        /// </returns>
        constexpr std::array<Byte, 16> ToBytes( ) const
        {
            return ToArray( );
        }

        /// <summary>
        /// Retrieves a const reference to the data of this Guid as a GUID.
        /// </summary>
        constexpr operator const GUID& ( ) const noexcept
        {
            return data_;
        }

        /// <summary>
        /// Retrieves a const reference to the data of this Guid as a GUID.
        /// </summary>
        /// <returns>
        /// A const reference to the data of this Guid as a GUID.
        /// </returns>
        constexpr const GUID& Value( ) const noexcept
        {
            return data_;
        }
        /// <summary>
        /// Retrieves a reference to the data of this Guid as a GUID.
        /// </summary>
        /// <returns>
        /// A reference to the data of this Guid as a GUID.
        /// </returns>
        constexpr GUID& Value( ) noexcept
        {
            return data_;
        }

        /// <summary>
        /// Tests if this Guid is equal to another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is equal to other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator == ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) == 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast< const __m128i* >( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast< const __m128i* >( &other ) );
            __m128i mask = _mm_xor_si128( self, othr );
            return _mm_test_all_zeros( mask, mask ) != 0;
        }

        /// <summary>
        /// Tests if this Guid is not equal to another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is not equal to other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator != ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) != 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &other ) );
            __m128i mask = _mm_xor_si128( self, othr );
            return _mm_test_all_zeros( mask, mask ) == 0;
        }

        /// <summary>
        /// Tests if this Guid is less or equal to another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is less or equal to other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator <= ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) <= 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &other ) );

            const __m128i signsMask = _mm_xor_si128( self, othr );

            __m128i compareResult = _mm_cmpgt_epi8( othr, self );
            __m128i reverseCompareResult = _mm_cmpgt_epi8( self, othr );

            // Flip sign-bits
            compareResult = _mm_xor_si128( signsMask, compareResult );
            reverseCompareResult = _mm_xor_si128( signsMask, reverseCompareResult );

            UInt32 cmp = static_cast<UInt32>( _mm_movemask_epi8( compareResult ) );
            UInt32 rcmp = static_cast<UInt32>( _mm_movemask_epi8( reverseCompareResult ) );

            cmp = ( cmp - 1u ) ^ cmp;
            rcmp = ( rcmp - 1u ) ^ rcmp;

            return cmp <= rcmp;
        }

        /// <summary>
        /// Tests if this Guid is less than another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is less than other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator < ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) < 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &other ) );

            const __m128i signsMask = _mm_xor_si128( self, othr );

            __m128i compareResult = _mm_cmpgt_epi8( othr, self );
            __m128i reverseCompareResult = _mm_cmpgt_epi8( self, othr );

            // Flip sign-bits
            compareResult = _mm_xor_si128( signsMask, compareResult );
            reverseCompareResult = _mm_xor_si128( signsMask, reverseCompareResult );

            UInt32 cmp = static_cast<UInt32>( _mm_movemask_epi8( compareResult ) );
            UInt32 rcmp = static_cast<UInt32>( _mm_movemask_epi8( reverseCompareResult ) );

            cmp = ( cmp - 1u ) ^ cmp;
            rcmp = ( rcmp - 1u ) ^ rcmp;

            return cmp < rcmp;

        }

        /// <summary>
        /// Tests if this Guid is greater or equal to another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is greater or equal to other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator >= ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) >= 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &other ) );

            const __m128i signsMask = _mm_xor_si128( self, othr );

            __m128i compareResult = _mm_cmpgt_epi8( othr, self );
            __m128i reverseCompareResult = _mm_cmpgt_epi8( self, othr );

            // Flip sign-bits
            compareResult = _mm_xor_si128( signsMask, compareResult );
            reverseCompareResult = _mm_xor_si128( signsMask, reverseCompareResult );

            UInt32 cmp = static_cast<UInt32>( _mm_movemask_epi8( compareResult ) );
            UInt32 rcmp = static_cast<UInt32>( _mm_movemask_epi8( reverseCompareResult ) );

            cmp = ( cmp - 1u ) ^ cmp;
            rcmp = ( rcmp - 1u ) ^ rcmp;

            return cmp >= rcmp;
        }

        /// <summary>
        /// Tests if this Guid is grater than another Guid, GUID or boost::uuids::uuid.
        /// </summary>
        /// <typeparam name="T">
        /// Must be Guid, GUID or boost::uuids::uuid.
        /// </typeparam>
        /// <param name="other">
        /// The other guid. 
        /// </param>
        /// <returns>
        /// true if this Guid is grater than other, otherwise false.
        /// </returns>
        template<GuidType T>
        constexpr bool operator > ( const T& other ) const noexcept
        {
            if ( std::is_constant_evaluated( ) ) return CompareTo( Guid( other ) ) > 0;
            __m128i self = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &data_ ) );
            __m128i othr = _mm_lddqu_si128( reinterpret_cast<const __m128i*>( &other ) );

            const __m128i signsMask = _mm_xor_si128( self, othr );

            __m128i compareResult = _mm_cmpgt_epi8( othr, self );
            __m128i reverseCompareResult = _mm_cmpgt_epi8( self, othr );

            // Flip sign-bits
            compareResult = _mm_xor_si128( signsMask, compareResult );
            reverseCompareResult = _mm_xor_si128( signsMask, reverseCompareResult );

            UInt32 cmp = static_cast<UInt32>( _mm_movemask_epi8( compareResult ) );
            UInt32 rcmp = static_cast<UInt32>( _mm_movemask_epi8( reverseCompareResult ) );

            cmp = ( cmp - 1u ) ^ cmp;
            rcmp = ( rcmp - 1u ) ^ rcmp;

            return cmp > rcmp;
        }
    };

    namespace Test
    {
        HCC_EXPORT extern GUID Ids[10000];
    }

    template<typename T>
    inline constexpr bool IsGuid = std::is_same_v<std::remove_cv_t<T>, Guid>;

    /// <summary>
    /// Implements ByteSwap for a Guid.
    /// </summary>
    /// <typeparam name="T">
    /// Must be Guid.
    /// </typeparam>
    /// <param name="guid">
    /// The Guid value.
    /// </param>
    /// <returns>
    /// A Guid with the bytes swapped for the Data1, Data2 and Data3 fields.
    /// </returns>
    template<typename T>
        requires IsGuid<T>
    inline constexpr T ByteSwap( const T& guid ) noexcept
    {
        const GUID& src = guid.Value( );
        return Guid( ByteSwap( src.Data1 ), ByteSwap( src.Data2 ), ByteSwap( src.Data3 ), src.Data4[0], src.Data4[1], src.Data4[2], src.Data4[3], src.Data4[4], src.Data4[5], src.Data4[6], src.Data4[7] );
    }


}

namespace std
{
    /// <summary>
    /// This specialization of std::hash for Harlinn::Common::Core::Guid
    /// mixes both 64-bit words of the GUID.
    /// </summary>
    template<> struct hash<Harlinn::Common::Core::Guid>
    {
        constexpr std::size_t operator()( const Harlinn::Common::Core::Guid& guid ) const noexcept
        {
            auto value = guid.Lo( ) ^ std::rotl( guid.Hi( ), 1 );
            value = ( value ^ ( value >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
            value = ( value ^ ( value >> 27 ) ) * 0x94d049bb133111ebULL;
            return static_cast<std::size_t>( value ^ ( value >> 31 ) );
        }
    };
}


#endif
