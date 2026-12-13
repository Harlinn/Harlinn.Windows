#pragma once
#ifndef HARLINN_COMMON_CORE_HCCBITS_H_
#define HARLINN_COMMON_CORE_HCCBITS_H_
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
#include <Harlinn/Common/Utils.h>

#include <array>
#include <bit>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

namespace Harlinn::Common::Core
{

    /// <summary>
    /// Extracts the value of a bit at a bit index from an integer value.
    /// </summary>
    /// <typeparam name="BitsT">
    /// A signed or unsigned integer type.
    /// </typeparam>
    /// <param name="bits">
    /// The integer value
    /// </param>
    /// <param name="startIndex">
    /// 0 based index of the bit to extract, where 0 is the index of the least significant bit.
    /// </param>
    /// <returns>true if the bit was set, otherwise false.</returns>
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr bool BitsToBool( const BitsT bits, const UInt32 startIndex )
    {
        if constexpr ( std::is_same_v<BitsT, bool> )
        {
            return startIndex == 0 && bits;
        }
        else
        {
            using UnsignedType = std::make_unsigned_t<BitsT>;
            if constexpr ( sizeof( BitsT ) <= 4 )
            {
                return static_cast<bool>( ExtractBits32( static_cast<UInt32>( std::bit_cast<UnsignedType>( bits ) ), startIndex, 1 ) );
            }
            else
            {
                return static_cast<bool>( ExtractBits64( static_cast<UInt64>( std::bit_cast<UnsignedType>( bits ) ), startIndex, 1 ) );
            }
        }
    }

    template<typename ResultT, typename BitsT>
        requires ( std::is_integral_v<BitsT> && std::is_enum_v<ResultT> )
    inline constexpr ResultT BitsToEnum( const BitsT bits, const UInt32 startIndex, const UInt32 bitCount )
    {
        if constexpr ( std::is_same_v<BitsT, bool> )
        {
            return static_cast<ResultT>( ExtractBits32( bits ? 1U : 0U, startIndex, bitCount ) );
        }
        else
        {
            using UnsignedType = std::make_unsigned_t<BitsT>;
            if constexpr ( sizeof( BitsT ) <= 4 )
            {
                return static_cast<ResultT>( ExtractBits32( static_cast<UInt32>( std::bit_cast<UnsignedType>( bits ) ), startIndex, bitCount ) );
            }
            else
            {
                return static_cast<ResultT>( ExtractBits64( static_cast<UInt64>( std::bit_cast<UnsignedType>( bits ) ), startIndex, bitCount ) );
            }
        }
    }


    template<typename ResultT, typename BitsT>
        requires ( std::is_integral_v<BitsT>&& std::is_integral_v<ResultT>&& std::is_unsigned_v<ResultT> )
    inline constexpr ResultT BitsToUnsigned( const BitsT bits, const UInt32 startIndex, const UInt32 bitCount )
    {
        if constexpr ( std::is_same_v<BitsT, bool> )
        {
            return static_cast<ResultT>( ExtractBits32( bits ? 1U : 0U, startIndex, bitCount ) );
        }
        else
        {
            using UnsignedType = std::make_unsigned_t<BitsT>;
            if constexpr ( sizeof( BitsT ) <= 4 )
            {
                return static_cast<ResultT>( ExtractBits32( static_cast<UInt32>( std::bit_cast<UnsignedType>( bits ) ), startIndex, bitCount ) );
            }
            else
            {
                return static_cast<ResultT>( ExtractBits64( static_cast<UInt64>( std::bit_cast<UnsignedType>( bits ) ), startIndex, bitCount ) );
            }
        }
    }

    /// <summary>Extracts a sign-magnitude field into a signed integer.</summary>
    /// <typeparam name="ResultT">The signed result type.</typeparam>
    /// <typeparam name="BitsT">The integral source type.</typeparam>
    /// <param name="bits">The source value.</param>
    /// <param name="startIndex">The index of the least significant field bit.</param>
    /// <param name="bitCount">The field width; widths exceeding the result width are truncated.</param>
    /// <returns>The decoded value. A one-bit field is interpreted as zero or one.</returns>
    template<typename ResultT, typename BitsT>
        requires ( std::is_integral_v<BitsT>&& std::is_integral_v<ResultT>&& std::is_signed_v<ResultT> )
    inline constexpr ResultT BitsToSigned( const BitsT bits, const UInt32 startIndex, const UInt32 bitCount )
    {
        using UnsignedType = std::make_unsigned_t<ResultT>;
        constexpr UInt32 width = sizeof( ResultT ) * CHAR_BIT;
        const UInt32 effectiveCount = ( std::min )( bitCount, width );
        const auto value = BitsToUnsigned<UnsignedType>( bits, startIndex, bitCount );
        if ( effectiveCount > 1 )
        {
            const auto signMask = static_cast<UnsignedType>( UnsignedType( 1 ) << ( effectiveCount - 1 ) );
            if ( value & signMask )
            {
                return static_cast<ResultT>( -static_cast<ResultT>( value & static_cast<UnsignedType>( ~signMask ) ) );
            }
        }
        return static_cast<ResultT>( value );
    }

    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr Byte BitsToByte( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToUnsigned<Byte>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr SByte BitsToSByte( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToSigned<SByte>( bits, startIndex, bitCount );
        
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr UInt16 BitsToUInt16( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToUnsigned<UInt16>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr Int16 BitsToInt16( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToSigned<Int16>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr UInt32 BitsToUInt32( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToUnsigned<UInt32>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr Int32 BitsToInt32( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToSigned<Int32>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr UInt64 BitsToUInt64( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToUnsigned<UInt64>( bits, startIndex, bitCount );
    }
    template<typename BitsT>
        requires std::is_integral_v<BitsT>
    inline constexpr Int64 BitsToInt64( const BitsT bits, UInt32 startIndex, UInt32 bitCount )
    {
        return BitsToSigned<Int64>( bits, startIndex, bitCount );
    }

    template<typename T>
        requires (std::is_integral_v<T> && std::is_unsigned_v<T>)
    inline constexpr T GrayEncode( T value )
    {
        return value ^ ( value >> 1 );
    }

    template<typename T>
        requires ( std::is_integral_v<T>&& std::is_signed_v<T> )
    inline constexpr T GrayEncode( T value )
    {
        using UnsignedType = std::make_unsigned_t<T>;
        return std::bit_cast<T>( GrayEncode( std::bit_cast< UnsignedType >( value ) ) );
    }


    template<typename T>
        requires ( std::is_integral_v<T>&& std::is_unsigned_v<T> )
    inline constexpr T GrayDecode( T value )
    {
        constexpr auto InitialShift = (sizeof( T ) * CHAR_BIT) - 1; 
        for ( T bit = static_cast<T>(1U) << InitialShift; bit > 1; bit >>= 1 )
        {
            if ( value & bit )
            {
                value ^= bit >> 1;
            }
        }
        return value;
    }

    template<typename T>
        requires ( std::is_integral_v<T>&& std::is_signed_v<T> )
    inline constexpr T GrayDecode( T value )
    {
        using UnsignedType = std::make_unsigned_t<T>;
        return std::bit_cast< T >( GrayDecode( std::bit_cast< UnsignedType >( value ) ) );
    }

    /// <summary>
    /// A type that holds a fixed number of bits
    /// </summary>
    /// <remarks>
    /// This template was intentionally designed for a little-endian architecture.
    /// Indices must be less than bitCount. Negative shifts and shifts at least
    /// as large as bitCount produce zero.
    /// </remarks>
    template<size_t bitCount>
    class Bits
    {
        static_assert( bitCount <= 64, "bitCount > 64 is not supported." );
    public:
        static constexpr size_t Size = bitCount;
        using word_type = typename BitMask<Size>::type;
        static constexpr word_type Mask = BitMask<Size>::value;
        using value_type = bool;
        static constexpr size_t BytesPerWord = sizeof( word_type );
        static constexpr size_t BitsPerByte = CHAR_BIT;
        static constexpr size_t BitsPerWord = sizeof( word_type ) * BitsPerByte;
        static constexpr size_t UnusedBits = BitsPerWord - Size;
        static constexpr word_type One = static_cast<word_type>( 1 );
    private:
        word_type value_ = 0;
    public:
        constexpr Bits( ) noexcept = default;
        constexpr explicit Bits( word_type value ) noexcept
            : value_( value & Mask )
        { }

        constexpr size_t size( ) const noexcept
        {
            return Size;
        }
        class reference
        {
            Bits& bits_;
            word_type mask_;
        public:
            constexpr reference( Bits& bits, size_t index ) noexcept
                : bits_( bits ), mask_( static_cast<word_type>(One << index) )
            {
            }

            reference( ) = delete;
            reference( const reference& ) = default;

            constexpr reference& operator=( const reference& other ) noexcept
            {
                return *this = static_cast<bool>( other );
            }

            template<size_t N>
            constexpr reference& operator=( const typename Bits<N>::reference& other ) noexcept
            {
                if ( other.bits_.value_ & other.mask_ )
                {
                    bits_.value_ |= mask_;
                }
                else
                {
                    bits_.value_ &= ~mask_;
                }
                return *this;
            }

            constexpr reference& operator=( bool value ) noexcept
            {
                /*
#pragma warning(push)
#pragma warning(disable:4804)
                bits_.value_ = ( bits_.value_ & ~mask_ ) | ( -value & mask_ );
#pragma warning(pop)
                */
                
                if ( value )
                {
                    bits_.value_ |= mask_;
                }
                else
                {
                    bits_.value_ &= ~mask_;
                }
                
                return *this;
            }

            constexpr __forceinline operator bool( ) const noexcept
            {
                return bits_.value_ & mask_;
            }
        };


        constexpr word_type Value( ) const noexcept
        {
            return value_;
        }


        // Indexing.
        constexpr reference operator[]( size_t index ) noexcept
        {
            return reference( *this, index );
        }

        constexpr bool __forceinline operator[]( size_t index ) const noexcept
        {
            return value_ & ( static_cast<word_type>(One << index) );
        }

        constexpr explicit operator bool( ) const noexcept
        {
            return any( );
        }

        constexpr auto operator <=> ( const Bits& other ) const noexcept = default;

        constexpr Bits operator~( ) const noexcept
        {
            return Bits( ~value_ );
        }

        constexpr Bits& operator|=( const Bits& other ) noexcept
        {
            value_ |= other.value_;
            return *this;
        }
        constexpr Bits& operator&=( const Bits& other ) noexcept
        {
            value_ &= other.value_;
            return *this;
        }
        constexpr Bits& operator^=( const Bits& other ) noexcept
        {
            value_ ^= other.value_;
            return *this;
        }
        template<typename T>
            requires std::is_integral_v<T>
        constexpr Bits& operator<<=( const T& val ) noexcept
        {
            if ( val < 0 || static_cast<UInt64>( val ) >= Size )
            {
                value_ = 0;
            }
            else
            {
                value_ = static_cast<word_type>( static_cast<UInt64>( value_ ) << val ) & Mask;
            }
            return *this;
        }
        template<typename T>
            requires std::is_integral_v<T>
        constexpr Bits& operator>>=( const T& val ) noexcept
        {
            if ( val < 0 || static_cast<UInt64>( val ) >= Size )
            {
                value_ = 0;
            }
            else
            {
                value_ >>= val;
            }
            return *this;
        }



        constexpr void reverse( ) noexcept
        {
            UInt64 source = static_cast<UInt64>( value_ ) << ( BitsPerWord - Size );
            UInt64 result = 0;
            for ( size_t i = 0; i < BytesPerWord; ++i )
            {
                result = ( result << BitsPerByte ) | ReverseBits( static_cast<Byte>( source ) );
                source >>= BitsPerByte;
            }
            value_ = static_cast<word_type>( result );
        }
        constexpr Bits reversed( ) const noexcept
        {
            Bits bits( value_ );
            bits.reverse( );
            return bits;
        }

        constexpr void flip( ) noexcept
        {
            value_ = ( ~value_ ) & Mask;
        }
        constexpr Bits flipped( ) const noexcept
        {
            return Bits( ~value_ );
        }


        constexpr bool all( ) const noexcept
        {
            return value_ == Mask;
        }
        constexpr bool any( ) const noexcept
        {
            return (value_ & Mask) != 0;
        }
        constexpr bool none( ) const noexcept
        {
            return value_ == 0;
        }

        constexpr bool test( size_t index ) const noexcept
        {
            return value_ & ( One << index );
        }

        template<size_t N>
        constexpr bool test( ) const noexcept
        {
            static_assert( N < Size, "N must be less than the bitCount template parameter for this Bits<bitCount> type" );
            constexpr word_type mask = static_cast<word_type>( One << N );
            return value_ & mask;
        }


        constexpr size_t count( ) const noexcept
        {
            return static_cast<size_t>( std::popcount( value_ ) );
        }

        constexpr void set( ) noexcept
        {
            value_ = Mask;
        }

        constexpr void set( size_t index ) noexcept
        {
            value_ |= One << index;
        }

        constexpr void set( size_t index, bool val ) noexcept
        {
            if ( val )
            {
                value_ |= One << index;
            }
            else
            {
                value_ &= ~( One << index );
            }
        }
        constexpr void reset( ) noexcept
        {
            value_ = 0;
        }
        constexpr void reset( size_t index ) noexcept
        {
            value_ &= ~( One << index );
        }

        //word_type extract( size_t index )

    };

    template<size_t N>
    constexpr Bits<N> operator | ( const Bits<N>& lhs, const Bits<N>& rhs ) noexcept
    {
        return Bits<N>( lhs.Value() | rhs.Value() );
    }
    template<size_t N>
    constexpr Bits<N> operator & ( const Bits<N>& lhs, const Bits<N>& rhs ) noexcept
    {
        return Bits<N>( lhs.Value( ) & rhs.Value( ) );
    }
    template<size_t N>
    constexpr Bits<N> operator ^ ( const Bits<N>& lhs, const Bits<N>& rhs ) noexcept
    {
        return Bits<N>( lhs.Value( ) ^ rhs.Value( ) );
    }
    template<typename T, size_t N>
        requires std::is_integral_v<T>
    constexpr Bits<N> operator << ( const Bits<N>& lhs, const T& rhs ) noexcept
    {
        Bits<N> result( lhs );
        result <<= rhs;
        return result;
    }
    template<typename T, size_t N>
        requires std::is_integral_v<T>
    constexpr Bits<N> operator >> ( const Bits<N>& lhs, const T& rhs ) noexcept
    {
        Bits<N> result( lhs );
        result >>= rhs;
        return result;
    }

    namespace Internal
    {
        template<typename BitVectorT, typename BitVectorU>
        struct BitVectorLogicalResult
        {
            using type = std::conditional_t<sizeof( typename BitVectorT::word_type ) >= sizeof( typename BitVectorU::word_type ), BitVectorT, BitVectorU>;
        };
    }

    /// <summary>
    /// A resizeable bit-vector
    /// </summary>
    /// <typeparam name="VectorT">
    /// A std::vector like type that will be used as storage 
    /// for the bits
    /// </typeparam>
    /// <remarks>
    /// This template was intentionally designed for a little-endian architecture.
    /// Bit indices passed to indexing and test must be less than size().
    /// Logical operations zero-extend the shorter operand to the longer size.
    /// Pointer inputs must contain at least ceil(bitCount / CHAR_BIT) readable bytes.
    /// </remarks>
    template<typename VectorT>
        requires requires( VectorT vec )
    {
        {
            vec.size( )
        } ->std::convertible_to<size_t>;
        {
            vec.data( )
        } ->std::convertible_to<typename VectorT::value_type*>;
        {
            vec[0]
        } ->std::convertible_to<typename VectorT::value_type>;
        {
            vec[0] = static_cast<typename VectorT::value_type>( 0 )
        };
        {
            vec.emplace_back( static_cast<typename VectorT::value_type>( 0 ) )
        };
        {
            vec.resize( static_cast<typename VectorT::size_type>( 0 ) )
        };
    } && IsInteger<typename VectorT::value_type>
    class BitVector
    {
    public:
        using VectorType = VectorT;
        using size_type = typename VectorType::size_type;
        using word_type = typename VectorType::value_type;
        static_assert( std::is_integral_v<word_type>, "Template argument must be a vector like type of an integral type." );

        static constexpr size_t BytesPerWord = sizeof( word_type );
        static constexpr size_t BitsPerByte = CHAR_BIT;
        static constexpr size_t BitsPerWord = sizeof( word_type ) * BitsPerByte;
        static constexpr std::make_unsigned_t<word_type> One = 1;
    private:
        /// <summary>
        /// Number of bits in the bit-vector
        /// </summary>
        size_t size_ = 0;
        VectorType data_;
    public:
        BitVector( ) = default;
        BitVector( const BitVector& ) = default;
        BitVector& operator=( const BitVector& ) = default;

        /// <summary>Moves the bits and leaves the source empty.</summary>
        /// <param name="other">The vector to move from.</param>
        BitVector( BitVector&& other ) noexcept( std::is_nothrow_move_constructible_v<VectorType> && noexcept( std::declval<VectorType&>( ).clear( ) ) )
            : size_( other.size_ ), data_( std::move( other.data_ ) )
        {
            other.data_.clear( );
            other.size_ = 0;
        }

        /// <summary>Moves the bits and leaves the source empty.</summary>
        /// <param name="other">The vector to move from.</param>
        /// <returns>This vector.</returns>
        BitVector& operator=( BitVector&& other ) noexcept( std::is_nothrow_move_assignable_v<VectorType> && noexcept( std::declval<VectorType&>( ).clear( ) ) )
        {
            if ( this != &other )
            {
                data_ = std::move( other.data_ );
                size_ = other.size_;
                other.data_.clear( );
                other.size_ = 0;
            }
            return *this;
        }

        explicit BitVector( bool value )
        {
            emplace_back( value );
        }

        template<typename T>
            requires std::is_integral_v<T>
        explicit BitVector( const T bits, size_t bitCount )
        {
            append( bits, bitCount );
        }

        template<typename T>
            requires std::is_integral_v<T>
        explicit BitVector( const T* bits, size_t bitCount )
        {
            append( bits, bitCount );
        }

        explicit BitVector( const VectorType& bits, size_t bitCount )
        {
            const size_t words = bitCount / BitsPerWord + ( bitCount % BitsPerWord != 0 );
            if ( words > bits.size( ) )
            {
                throw std::invalid_argument( "BitVector input is too small" );
            }
            data_ = bits;
            data_.resize( words );
            size_ = bitCount;
            const size_t remainingBits = bitCount % BitsPerWord;
            if ( remainingBits )
            {
                data_[words - 1] &= CreateMask( remainingBits );
            }
        }


        class reference
        {
            word_type& word_;
            word_type mask_;
        public:

            reference( BitVector& bitVector, size_t index )  noexcept
                : word_( bitVector.data_[index / BitsPerWord] ), mask_( static_cast<word_type>( One << (index% BitsPerWord) ) )
            {
            }

            reference( ) = delete;
            reference( const reference& ) noexcept = default;

            reference& operator=( reference other ) noexcept
            {
                if ( other.word_ & other.mask_ )
                {
                    word_ |= mask_;
                }
                else
                {
                    word_ &= ~mask_;
                }
                return *this;
            }

            reference& operator=( bool value ) noexcept
            {
                if ( value )
                {
                    word_ |= mask_;
                }
                else
                {
                    word_ &= ~mask_;
                }
                return *this;
            }

            operator bool( ) const noexcept
            {
                return word_ & mask_;
            }
        };


        explicit operator bool( ) const noexcept
        {
            return any( );
        }

        constexpr bool empty( ) const noexcept
        {
            return size_ == 0;
        }

        // Indexing.
        reference operator[]( size_t index ) noexcept
        {
            return reference( *this, index );
        }

        bool operator[]( size_t index ) const noexcept
        {
            return ( data_[index / BitsPerWord] & ( One << ( index % BitsPerWord ) ) );
        }

        

        template<typename VectorU>
        bool EqualTo( const BitVector<VectorU>& other ) const noexcept
        {
            if ( size_ == other.size( ) )
            {
                size_t fullByteSize = size_ / BitsPerByte;
                if ( fullByteSize )
                {
                    if ( MemCmp( reinterpret_cast<const char*>( data_.data( ) ), reinterpret_cast<const char*>( other.Vector( ).data( ) ), fullByteSize ) != 0 )
                    {
                        return false;
                    }
                }
                size_t remainingBitCount = size_ % BitsPerByte;
                if ( remainingBitCount != 0 )
                {
                    const Byte* thisPtr = reinterpret_cast<const Byte*>( data_.data( ) );
                    const Byte* otherPtr = reinterpret_cast<const Byte*>( other.Vector( ).data( ) );
                    Byte thisByte = thisPtr[fullByteSize];
                    Byte otherByte = otherPtr[fullByteSize];
                    Byte bitsMask = static_cast<Byte>( CreateMask( remainingBitCount ) );
                    return ( thisByte & bitsMask ) == ( otherByte & bitsMask );
                }
                return true;
            }
            else
            {
                return false;
            }
        }

        template<typename VectorU>
        bool operator == ( const BitVector<VectorU>& other ) const noexcept
        {
            return EqualTo( other );
        }
        template<typename VectorU>
        bool operator != ( const BitVector<VectorU>& other ) const noexcept
        {
            return EqualTo( other ) == false;
        }

        const VectorType& Vector( ) const noexcept
        {
            return data_;
        }

        word_type* data( ) noexcept
        {
            return data_.data( );
        }
        const word_type* data( ) const noexcept
        {
            return data_.data( );
        }

        constexpr size_t size( ) const noexcept
        {
            return size_;
        }

        constexpr size_t DataSize( ) const noexcept
        {
            return data_.size();
        }


        bool test( size_t index ) const noexcept
        {
            return ( data_[index / BitsPerWord] & ( One << ( index % BitsPerWord ) ) );
        }

        constexpr size_t count( ) const noexcept
        {
            using UnsignedWord = std::make_unsigned_t<word_type>;
            const size_t fullWords = size_ / BitsPerWord;
            size_t result = 0;
            for ( size_t i = 0; i < fullWords; ++i )
            {
                result += static_cast<size_t>( std::popcount( static_cast<UnsignedWord>( data_[i] ) ) );
            }
            const size_t remaining = size_ % BitsPerWord;
            if ( remaining )
            {
                const auto value = static_cast<UnsignedWord>( data_[fullWords] ) & static_cast<UnsignedWord>( CreateMask( remaining ) );
                result += static_cast<size_t>( std::popcount( static_cast<UnsignedWord>( value ) ) );
            }
            return result;
        }


    private:
        static constexpr word_type CreateMask( size_t size ) noexcept
        {
            if constexpr ( sizeof( word_type ) == 8 )
            {
                return static_cast<word_type>( CreateBitMask64( static_cast<UInt32>( size ) ) );
            }
            else
            {
                return static_cast<word_type>( CreateBitMask32( static_cast<UInt32>( size ) ) );
            }
        }
    public:
        

        bool all( ) const noexcept
        {
            using UnsignedWord = std::make_unsigned_t<word_type>;
            const size_t fullWords = size_ / BitsPerWord;
            for ( size_t i = 0; i < fullWords; ++i )
            {
                if ( static_cast<UnsignedWord>( data_[i] ) != ( std::numeric_limits<UnsignedWord>::max )( ) )
                {
                    return false;
                }
            }
            const size_t remaining = size_ % BitsPerWord;
            if ( remaining )
            {
                const auto mask = static_cast<UnsignedWord>( CreateMask( remaining ) );
                return ( static_cast<UnsignedWord>( data_[fullWords] ) & mask ) == mask;
            }
            return true;
        }
        bool none( ) const noexcept
        {
            const size_t fullWords = size_ / BitsPerWord;
            for ( size_t i = 0; i < fullWords; ++i )
            {
                if ( data_[i] != 0 )
                {
                    return false;
                }
            }
            const size_t remaining = size_ % BitsPerWord;
            return remaining == 0 || ( data_[fullWords] & CreateMask( remaining ) ) == 0;
        }

        bool any( ) const
        {
            return none( ) == false;
        }

    private:
        
    public:
        constexpr size_t capacity( ) const noexcept
        {
            return data_.capacity( ) * BitsPerWord;
        }
        void reserve( size_t numberOfBits )
        {
            size_t fullWordSize = numberOfBits / BitsPerWord;
            size_t remainder = numberOfBits % BitsPerWord;
            data_.reserve( remainder ? fullWordSize + 1 : fullWordSize );
        }
    public:
        void clear( )
        {
            data_.clear( );
            size_ = 0;
        }

        void swap( BitVector& other ) noexcept
        {
            data_.swap( other.data_ );
            std::swap( size_, other.size_ );
        }

        void resize( size_t newSize, bool value = false )
        {
            if ( newSize > size_ )
            {
                size_t newFullWordSize = newSize / BitsPerWord;
                size_t newRemainingBits = newSize % BitsPerWord;
                size_t currentFullWordSize = size_ / BitsPerWord;
                size_t currentRemainingBits = size_ % BitsPerWord;
                data_.resize( newRemainingBits ? newFullWordSize + 1 : newFullWordSize, value ? ~word_type( 0 ) : word_type( 0 ) );
                word_type* dataPtr = data_.data( );
                if ( value )
                {
                    if ( currentRemainingBits )
                    {
                        auto mask = CreateMask( currentRemainingBits );
                        dataPtr[currentFullWordSize] |= static_cast<word_type>( ~mask );
                    }
                    if ( newRemainingBits )
                    {
                        auto mask = CreateMask( newRemainingBits );
                        dataPtr[newFullWordSize] &= mask;
                    }
                }
                else
                {
                    if ( currentRemainingBits )
                    {
                        auto mask = CreateMask( currentRemainingBits );
                        dataPtr[currentFullWordSize] &= mask;
                    }
                }
                size_ = newSize;
            }
            else if ( newSize < size_ )
            {
                if ( newSize )
                {
                    size_t newFullWordSize = newSize / BitsPerWord;
                    size_t newRemainingBits = newSize % BitsPerWord;
                    if ( newRemainingBits )
                    {
                        data_.resize( newFullWordSize + 1 );
                        word_type mask = CreateMask( newRemainingBits );
                        data_[newFullWordSize] = data_[newFullWordSize] & mask;
                    }
                    else
                    {
                        data_.resize( newFullWordSize );
                    }
                    size_ = newSize;
                }
                else
                {
                    data_.clear( );
                    size_ = 0;
                }
            }
        }
        void emplace_back( bool value )
        {
            if ( size_ < data_.size( ) * BitsPerWord )
            {
                word_type bitMask = One << ( size_ % BitsPerWord );
                if ( value )
                {
                    data_[size_ / BitsPerWord] |= bitMask;
                }
                else
                {
                    data_[size_ / BitsPerWord] &= ~bitMask;
                }
            }
            else
            {
                data_.emplace_back( value ? 1 : 0 );
            }
            size_++;
        }
        void push_back( bool value )
        {
            emplace_back( value );
        }

        
        template<size_t N>
        void append( const Bits<N> values )
        {
            append( values.Value(), Bits<N>::Size );
        }

        /// <summary>Appends low-order bits from an integral value.</summary>
        /// <typeparam name="T">The integral source type.</typeparam>
        /// <param name="value">The value whose bits are appended.</param>
        /// <param name="bitCount">The number of bits, at most the source width.</param>
        /// <exception cref="std::invalid_argument">The count exceeds the source width.</exception>
        template<typename T>
            requires std::is_integral_v<T>
        void append( const T value, size_t bitCount = sizeof(T) * BitsPerByte )
        {
            if ( bitCount > sizeof( T ) * BitsPerByte )
            {
                throw std::invalid_argument( "Bit count exceeds the value width" );
            }
            const auto bytes = std::bit_cast<std::array<Byte, sizeof( T )>>( value );
            append( bytes.data( ), bitCount );
        }

        /*
        template<typename T>
            requires std::is_integral_v<T>
        void append( const T* bits, size_t bitCount )
        {
            assert( ( bits || bitCount == 0 ) );
            if ( bitCount )
            {
                const size_t size = size_;
                const size_t newSize = size + bitCount;
                resize( newSize );
                const size_t currentFullByteCount = size / BitsPerByte;
                const size_t currentFullByteOverflowBitCount = size % BitsPerByte;
                if ( currentFullByteOverflowBitCount )
                {
                    const size_t bitsFullByteCount = bitCount / BitsPerByte;
                    const size_t bitsFullByteOverflowBitCount = bitCount % BitsPerByte;
                    const size_t srcUInt64Count = bitsFullByteCount / sizeof( UInt64 );
                    const size_t srcUInt64ByteOverflowCount = bitsFullByteCount % sizeof( UInt64 );
                    
                    word_type* wordDestPtr = data( ) + (currentFullByteCount/sizeof( word_type ));
                    UInt64* destUInt64Ptr = reinterpret_cast< UInt64* >( wordDestPtr );
                    const UInt64* srcUInt64Ptr = reinterpret_cast< const UInt64* >( bits );
                    const UInt64* srcUInt64EndPtr = srcUInt64Ptr + srcUInt64Count;
                    
                    
                    const UInt64 mask = CreateBitMask64( static_cast< UInt32 >( currentFullByteOverflowBitCount ) );
                    word_type overflowWordValue = *wordDestPtr;
                    UInt64 overflowValue = static_cast<UInt64>( overflowWordValue ) & mask;
                    const UInt64 overflowValueUInt64RightShift = 64ULL - currentFullByteOverflowBitCount;
                    while ( srcUInt64Ptr < srcUInt64EndPtr )
                    {
                        const UInt64 value = *srcUInt64Ptr;
                        *destUInt64Ptr = overflowValue | ( value << currentFullByteOverflowBitCount );
                        overflowValue = value >> overflowValueUInt64RightShift;
                        destUInt64Ptr++;
                        srcUInt64Ptr++;
                    }
                    
                    const Byte* srcPtr = reinterpret_cast<const Byte*>( srcUInt64Ptr );
                    Byte* destPtr = reinterpret_cast<Byte*>( destUInt64Ptr );
                    Byte overflowByteValue = static_cast<Byte>( overflowValue );
                    const UInt64 overflowValueByteRightShift = 8ULL - currentFullByteOverflowBitCount;
                    if ( srcUInt64ByteOverflowCount )
                    {
                        const Byte* srcEndPtr = srcPtr + srcUInt64ByteOverflowCount;
                        while ( srcPtr < srcEndPtr )
                        {
                            const Byte value = *srcPtr;
                            *destPtr = overflowByteValue | ( value << currentFullByteOverflowBitCount );
                            overflowByteValue = value >> overflowValueByteRightShift;
                            destPtr++;
                            srcPtr++;
                        }
                    }
                    if ( bitsFullByteOverflowBitCount )
                    {
                        const Byte srcMask = static_cast<Byte>(CreateBitMask32( static_cast<UInt32>( bitsFullByteOverflowBitCount ) ));
                        const Byte value = ( *srcPtr ) & srcMask;
                        if ( ( bitsFullByteOverflowBitCount + currentFullByteOverflowBitCount ) <= BitsPerByte )
                        {
                            *destPtr = overflowByteValue | ( value << currentFullByteOverflowBitCount );
                        }
                        else
                        {
                            *destPtr = overflowByteValue | ( value << currentFullByteOverflowBitCount );
                            destPtr++;
                            *destPtr = value >> overflowValueByteRightShift;
                        }
                    }
                    else
                    {
                        *destPtr = overflowByteValue;
                    }
                }
                else
                {
                    // The trivial case 
                    Byte* destPtr = reinterpret_cast<Byte*>( data( ) ) + currentFullByteCount;
                    const size_t bitsFullByteCount = bitCount / BitsPerByte;
                    const size_t bitsFullByteOwerflowBitCount = bitCount % BitsPerByte;
                    memcpy( destPtr, bits, bitsFullByteOwerflowBitCount ? bitsFullByteCount + 1 : bitsFullByteCount );
                    if ( bitsFullByteOwerflowBitCount )
                    {
                        const Byte mask = static_cast<Byte>( CreateBitMask32( static_cast<UInt32>( bitsFullByteOwerflowBitCount ) ) );
                        destPtr[bitsFullByteCount] &= mask;
                    }
                }
            }
        }
        */

        /// <summary>Appends bits from a contiguous source, including overlapping storage.</summary>
        /// <typeparam name="T">The integral source element type.</typeparam>
        /// <param name="bits">The source buffer, or null when the count is zero.</param>
        /// <param name="bitCount">The number of source bits to append.</param>
        /// <exception cref="std::invalid_argument">The buffer is null for a nonzero count.</exception>
        /// <exception cref="std::length_error">The resulting bit count overflows.</exception>
        template<typename T>
            requires std::is_integral_v<T>
        void append( const T* bits, size_t bitCount )
        {
            if ( bitCount )
            {
                if ( !bits )
                {
                    throw std::invalid_argument( "BitVector input is null" );
                }
                if ( bitCount > ( std::numeric_limits<size_t>::max )( ) - size_ )
                {
                    throw std::length_error( "BitVector size overflow" );
                }
                const size_t sourceBytes = bitCount / BitsPerByte + ( bitCount % BitsPerByte != 0 );
                const Byte* source = reinterpret_cast<const Byte*>( bits );
                std::vector<Byte> snapshot;
                if ( !data_.empty( ) )
                {
                    const Byte* dataBegin = reinterpret_cast<const Byte*>( data_.data( ) );
                    const Byte* dataEnd = dataBegin + data_.size( ) * sizeof( word_type );
                    const std::less<const Byte*> less;
                    if ( less( source, dataEnd ) && less( dataBegin, source + sourceBytes ) )
                    {
                        snapshot.assign( source, source + sourceBytes );
                        source = snapshot.data( );
                    }
                }
                const size_t size = size_;
                const size_t newSize = size + bitCount;
                resize( newSize );

                const size_t destinationFullByteCount = size / BitsPerByte;
                const size_t destinationOverflowBitCount = size % BitsPerByte;

                const size_t sourceFullByteCount = bitCount / BitsPerByte;
                const size_t sourceFullByteOverflowBitCount = bitCount % BitsPerByte;

                if ( destinationOverflowBitCount )
                {
                    const Byte destinationMask = static_cast<Byte>(CreateMask( destinationOverflowBitCount ));

                    const Byte* sourcePtr = source;
                    Byte* destPtr = reinterpret_cast< Byte* >( data() ) + destinationFullByteCount;
                    Byte overflowByteValue = (*destPtr) & destinationMask;
                    const size_t overflowValueByteRightShift = 8ULL - destinationOverflowBitCount;

                    const Byte* sourceEndPtr = sourcePtr + sourceFullByteCount;
                    while ( sourcePtr < sourceEndPtr )
                    {
                        const Byte value = *sourcePtr;
                        *destPtr = overflowByteValue | ( value << destinationOverflowBitCount );
                        overflowByteValue = value >> overflowValueByteRightShift;
                        destPtr++;
                        sourcePtr++;
                    }
                    
                    if ( sourceFullByteOverflowBitCount )
                    {
                        const Byte sourceMask = static_cast< Byte >( CreateBitMask32( static_cast< UInt32 >( sourceFullByteOverflowBitCount ) ) );
                        const Byte value = ( *sourcePtr ) & sourceMask;
                        if ( ( sourceFullByteOverflowBitCount + destinationOverflowBitCount ) <= BitsPerByte )
                        {
                            *destPtr = overflowByteValue | ( value << destinationOverflowBitCount );
                        }
                        else
                        {
                            *destPtr = overflowByteValue | ( value << destinationOverflowBitCount );
                            destPtr++;
                            *destPtr = value >> overflowValueByteRightShift;
                        }
                    }
                    else
                    {
                        *destPtr = overflowByteValue;
                    }


                }
                else
                {
                    // The trivial case 
                    Byte* destPtr = reinterpret_cast< Byte* >( data( ) ) + destinationFullByteCount;

                    MemCopy( reinterpret_cast<char*>( destPtr ), reinterpret_cast<const char*>( source ), sourceFullByteOverflowBitCount ? sourceFullByteCount + 1 : sourceFullByteCount );
                    if ( sourceFullByteOverflowBitCount )
                    {
                        const Byte mask = static_cast< Byte >( CreateMask( static_cast< UInt32 >( sourceFullByteOverflowBitCount ) ) );
                        destPtr[ sourceFullByteCount ] &= mask;
                    }
                }
            }
        }


        template<typename VectorU>
        void append( const BitVector<VectorU>& other )
        {
            append( other.data( ), other.size( ) );
        }
        void append( bool value )
        {
            emplace_back( value );
        }


        void flip( ) noexcept
        {
            const size_t fullWords = size_ / BitsPerWord;
            for ( size_t i = 0; i < fullWords; ++i )
            {
                data_[i] = static_cast<word_type>( ~data_[i] );
            }
            const size_t remaining = size_ % BitsPerWord;
            if ( remaining )
            {
                data_[fullWords] = static_cast<word_type>( ~data_[fullWords] ) & CreateMask( remaining );
            }
        }

        BitVector flipped( ) const
        {
            BitVector result(*this);
            result.flip();
            return result;
        }
        BitVector operator~( ) const
        {
            return flipped( );
        }

        private:
            template<typename VectorU, typename Operation>
            void ApplyLogical( const BitVector<VectorU>& other, Operation operation )
            {
                const size_t leftSize = size_;
                const size_t rightSize = other.size( );
                const size_t resultSize = ( std::max )( leftSize, rightSize );
                if ( resultSize > size_ )
                {
                    resize( resultSize );
                }
                auto* left = reinterpret_cast<Byte*>( data( ) );
                const auto* right = reinterpret_cast<const Byte*>( other.data( ) );
                const size_t commonBytes = ( std::min )( leftSize, rightSize ) / BitsPerByte;
                size_t i = 0;
                for ( ; commonBytes - i >= sizeof( UInt64 ); i += sizeof( UInt64 ) )
                {
                    UInt64 lhs, rhs;
                    MemCopy( reinterpret_cast<char*>( &lhs ), reinterpret_cast<const char*>( left + i ), sizeof( lhs ) );
                    MemCopy( reinterpret_cast<char*>( &rhs ), reinterpret_cast<const char*>( right + i ), sizeof( rhs ) );
                    const UInt64 result = operation( lhs, rhs );
                    MemCopy( reinterpret_cast<char*>( left + i ), reinterpret_cast<const char*>( &result ), sizeof( result ) );
                }
                for ( ; i < commonBytes; ++i )
                {
                    left[i] = static_cast<Byte>( operation( left[i], right[i] ) );
                }
                const size_t resultBytes = resultSize / BitsPerByte + ( resultSize % BitsPerByte != 0 );
                for ( ; i < resultBytes; ++i )
                {
                    const size_t offset = i * BitsPerByte;
                    const size_t leftBits = offset < leftSize ? ( std::min )( BitsPerByte, leftSize - offset ) : 0;
                    const size_t rightBits = offset < rightSize ? ( std::min )( BitsPerByte, rightSize - offset ) : 0;
                    const Byte lhs = leftBits ? left[i] & static_cast<Byte>( CreateBitMask32( static_cast<UInt32>( leftBits ) ) ) : 0;
                    const Byte rhs = rightBits ? right[i] & static_cast<Byte>( CreateBitMask32( static_cast<UInt32>( rightBits ) ) ) : 0;
                    left[i] = static_cast<Byte>( operation( lhs, rhs ) );
                }
            }

        public:
            template<typename VectorU>
            void And( const BitVector<VectorU>& other )
            {
                ApplyLogical( other, []( auto lhs, auto rhs ) { return lhs & rhs; } );
            }

        template<typename VectorU>
        BitVector& operator &= ( const BitVector<VectorU>& other )
        {
            And( other );
            return *this;
        }

        template<typename VectorU>
        void Or( const BitVector<VectorU>& other )
        {
            ApplyLogical( other, []( auto lhs, auto rhs ) { return lhs | rhs; } );
        }

        template<typename VectorU>
        BitVector& operator |= ( const BitVector<VectorU>& other )
        {
            Or( other );
            return *this;
        }

        template<typename VectorU>
        void Xor( const BitVector<VectorU>& other )
        {
            ApplyLogical( other, []( auto lhs, auto rhs ) { return lhs ^ rhs; } );
        }

        template<typename VectorU>
        BitVector& operator ^= ( const BitVector<VectorU>& other )
        {
            Xor( other );
            return *this;
        }

    };



    template<typename VectorT, typename VectorU>
    inline typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type operator & ( const BitVector<VectorT>& lhs, const BitVector<VectorU>& rhs )
    {
        using ResultType = typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type;
        ResultType result;
        result.append( lhs );
        result &= rhs;
        return result;
    }

    template<typename VectorT, typename VectorU>
    inline typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type operator | ( const BitVector<VectorT>& lhs, const BitVector<VectorU>& rhs )
    {
        using ResultType = typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type;
        ResultType result;
        result.append( lhs );
        result |= rhs;
        return result;
    }


    template<typename VectorT, typename VectorU>
    inline typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type operator ^ ( const BitVector<VectorT>& lhs, const BitVector<VectorU>& rhs )
    {
        using ResultType = typename Core::Internal::BitVectorLogicalResult<BitVector<VectorT>, BitVector<VectorU>>::type;
        ResultType result;
        result.append( lhs );
        result ^= rhs;
        return result;
    }
    


}


#endif
