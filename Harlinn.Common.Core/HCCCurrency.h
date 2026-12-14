#pragma once
#ifndef __HCCCURRENCY_H__
#define __HCCCURRENCY_H__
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
#include <HCCException.h>

namespace Harlinn::Common::Core
{
    /// <summary>
    /// Currency are stored as 64-bit integer, scaled by 10,000 to 
    /// give a fixed-point number with 15 digits to the left of the 
    /// decimal point and 4 digits to the right.
    /// 
    /// This representation provides a range of 
    /// -922,337,203,685,477.5808 to 922,337,203,685,477.5807.
    /// 
    /// The Currency type is useful for calculations involving money and 
    /// for fixed-point calculations in which accuracy is important.
    /// </summary>
    class Currency
    {
    public:
        using value_type = Int64;
        static constexpr value_type Scale = 10000;
    private:
        value_type value_;

        static constexpr value_type CheckedFromFloating( long double value )
        {
            constexpr auto lower = static_cast<long double>( std::numeric_limits<value_type>::lowest( ) );
            constexpr auto upper = -lower;
            if ( !( value >= lower && value < upper ) )
            {
                throw OverflowException( "value" );
            }
            return static_cast<value_type>( value );
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        static constexpr value_type CheckedFromArithmetic( T value )
        {
            if constexpr ( std::is_integral_v<T> )
            {
                using comparison_type = std::conditional_t<std::is_signed_v<T>, value_type, std::make_unsigned_t<value_type>>;
                const auto comparable = static_cast<comparison_type>( value );
                if ( std::cmp_less( comparable, std::numeric_limits<value_type>::lowest( ) / Scale ) ||
                    std::cmp_greater( comparable, std::numeric_limits<value_type>::max( ) / Scale ) )
                {
                    throw OverflowException( "value" );
                }
                return static_cast<value_type>( value ) * Scale;
            }
            else
            {
                return CheckedFromFloating( static_cast<long double>( value ) * Scale );
            }
        }

        static constexpr value_type CheckedAdd( value_type first, value_type second )
        {
            if ( ( second > 0 && first > std::numeric_limits<value_type>::max( ) - second ) ||
                ( second < 0 && first < std::numeric_limits<value_type>::lowest( ) - second ) )
            {
                throw OverflowException( "value" );
            }
            return first + second;
        }

        static constexpr value_type CheckedSubtract( value_type first, value_type second )
        {
            if ( ( second > 0 && first < std::numeric_limits<value_type>::lowest( ) + second ) ||
                ( second < 0 && first > std::numeric_limits<value_type>::max( ) + second ) )
            {
                throw OverflowException( "value" );
            }
            return first - second;
        }

        using unsigned_value_type = std::make_unsigned_t<value_type>;

        template<typename T>
        static constexpr unsigned_value_type Magnitude( T value )
        {
            auto result = static_cast<unsigned_value_type>( value );
            if constexpr ( std::is_signed_v<T> )
            {
                if ( value < 0 )
                {
                    result = unsigned_value_type( 0 ) - result;
                }
            }
            return result;
        }

        static constexpr value_type FromMagnitude( unsigned_value_type magnitude, bool negative )
        {
            constexpr auto minMagnitude = unsigned_value_type( std::numeric_limits<value_type>::max( ) ) + 1;
            if ( negative && magnitude == minMagnitude )
            {
                return std::numeric_limits<value_type>::lowest( );
            }
            auto result = static_cast<value_type>( magnitude );
            return negative ? -result : result;
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        static constexpr value_type CheckedMultiply( value_type first, T second )
        {
            if constexpr ( std::is_integral_v<T> )
            {
                const bool negative = ( first < 0 ) != ( std::is_signed_v<T> && second < 0 );
                const auto left = Magnitude( first );
                const auto right = Magnitude( second );
                const auto limit = unsigned_value_type( std::numeric_limits<value_type>::max( ) ) + ( negative ? 1 : 0 );
                if ( right && left > limit / right )
                {
                    throw OverflowException( "value" );
                }
                return FromMagnitude( left * right, negative );
            }
            else
            {
                return CheckedFromFloating( static_cast<long double>( first ) * static_cast<long double>( second ) );
            }
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        static constexpr value_type CheckedDivide( value_type first, T second )
        {
            if ( second == 0 )
            {
                throw DivideByZeroException( "value" );
            }
            if constexpr ( std::is_integral_v<T> )
            {
                const bool negative = ( first < 0 ) != ( std::is_signed_v<T> && second < 0 );
                const auto magnitude = Magnitude( first ) / Magnitude( second );
                const auto limit = unsigned_value_type( std::numeric_limits<value_type>::max( ) ) + ( negative ? 1 : 0 );
                if ( magnitude > limit )
                {
                    throw OverflowException( "value" );
                }
                return FromMagnitude( magnitude, negative );
            }
            else
            {
                return CheckedFromFloating( static_cast<long double>( first ) / static_cast<long double>( second ) );
            }
        }

        constexpr explicit Currency( value_type value, bool ) noexcept
            : value_( value )
        {
        }
    public:
        constexpr Currency( ) noexcept
            : value_( 0 )
        {
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency( T value )
            : value_( CheckedFromArithmetic( value ) )
        {
        }
        constexpr explicit Currency( CY value ) noexcept
            : value_( value.int64 )
        {
        }

        constexpr value_type Value( ) const noexcept
        {
            return value_;
        }

        /// <summary>
        /// Creates a Currency from its scaled internal 64-bit representation.
        /// </summary>
        /// <param name="value">The scaled fixed-point value.</param>
        /// <returns>A Currency containing value.</returns>
        constexpr static Currency FromValue( value_type value ) noexcept
        {
            return Currency( value, false );
        }

        constexpr static Currency fromValue( value_type value ) noexcept
        {
            return FromValue( value );
        }

        constexpr Currency& operator++( )
        {
            value_ = CheckedAdd( value_, Scale );
            return *this;
        }

        constexpr Currency operator++( int )
        {
            Currency result( value_, false );
            value_ = CheckedAdd( value_, Scale );
            return result;
        }

        constexpr Currency& operator--( )
        {
            value_ = CheckedSubtract( value_, Scale );
            return *this;
        }

        constexpr Currency operator--( int )
        {
            Currency result( value_, false );
            value_ = CheckedSubtract( value_, Scale );
            return result;
        }

        constexpr Currency& operator = ( const CY value ) noexcept
        {
            value_ = value.int64;
            return *this;
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency& operator = ( const T value )
        {
            value_ = CheckedFromArithmetic( value );
            return *this;
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency& operator += ( const T value )
        {
            value_ = CheckedAdd( value_, CheckedFromArithmetic( value ) );
            return *this;
        }
        constexpr Currency& operator += ( const Currency& other )
        {
            value_ = CheckedAdd( value_, other.value_ );
            return *this;
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency operator + ( const T value ) const
        {
            return Currency( CheckedAdd( value_, CheckedFromArithmetic( value ) ), false );
        }
        constexpr Currency operator + ( const Currency& other ) const
        {
            return Currency( CheckedAdd( value_, other.value_ ), false );
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        friend constexpr Currency operator + ( const T first, const Currency& second )
        {
            return Currency( CheckedAdd( CheckedFromArithmetic( first ), second.value_ ), false );
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency& operator -= ( const T value )
        {
            value_ = CheckedSubtract( value_, CheckedFromArithmetic( value ) );
            return *this;
        }
        constexpr Currency& operator -= ( const Currency& other )
        {
            value_ = CheckedSubtract( value_, other.value_ );
            return *this;
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency operator - ( const T value ) const
        {
            return Currency( CheckedSubtract( value_, CheckedFromArithmetic( value ) ), false );
        }
        constexpr Currency operator - ( const Currency& other ) const
        {
            return Currency( CheckedSubtract( value_, other.value_ ), false );
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        friend constexpr Currency operator - ( const T first, const Currency& second )
        {
            return Currency( CheckedSubtract( CheckedFromArithmetic( first ), second.value_ ), false );
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency& operator *= ( const T value )
        {
            value_ = CheckedMultiply( value_, value );
            return *this;
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency operator * ( const T value ) const
        {
            return Currency( CheckedMultiply( value_, value ), false );
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        friend constexpr Currency operator * ( const T first, const Currency& second )
        {
            return Currency( CheckedMultiply( second.value_, first ), false );
        }

        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency& operator /= ( const T value )
        {
            value_ = CheckedDivide( value_, value );
            return *this;
        }
        template<typename T>
            requires std::is_arithmetic_v<T> && (!std::is_same_v<T, bool>)
        constexpr Currency operator / ( const T value ) const
        {
            return Currency( CheckedDivide( value_, value ), false );
        }


        explicit constexpr operator bool( ) const noexcept
        {
            return value_ != 0;
        }

        constexpr bool operator == ( const Currency& other ) const noexcept
        {
            return value_ == other.value_;
        }
        constexpr bool operator != ( const Currency& other ) const noexcept
        {
            return value_ != other.value_;
        }
        constexpr bool operator <  ( const Currency& other ) const noexcept
        {
            return value_ < other.value_;
        }
        constexpr bool operator <= ( const Currency& other ) const noexcept
        {
            return value_ <= other.value_;
        }
        constexpr bool operator >  ( const Currency& other ) const noexcept
        {
            return value_ > other.value_;
        }
        constexpr bool operator >= ( const Currency& other ) const noexcept
        {
            return value_ >= other.value_;
        }

        constexpr int CompareTo( const Currency& other ) const noexcept
        {
            if ( value_ > other.value_ )
            {
                return 1;
            }
            if ( value_ < other.value_ )
            {
                return -1;
            }
            return 0;
        }


        friend std::ostream& operator << ( std::ostream& stream, const Currency& currency )
        {
            stream << currency.Value();
            return stream;
        }

        template<typename T>
        constexpr T As( ) const noexcept
        {
            return static_cast<T>( value_ / Scale );
        }

        template<>
        constexpr CY As<CY>( ) const noexcept
        {
            return CY{ .int64 = value_ };
        }


        HCC_EXPORT WideString ToWideString( ) const;
        HCC_EXPORT AnsiString ToAnsiString( ) const;

        template<>
        HCC_EXPORT WideString As<WideString>( ) const;
        template<>
        HCC_EXPORT AnsiString As<AnsiString>( ) const;

        HCC_EXPORT static bool TryParse( const wchar_t* text, Currency& result );
        HCC_EXPORT static bool TryParse( const char* text, Currency& result );
        HCC_EXPORT static Currency Parse( const wchar_t* text );
        HCC_EXPORT static Currency Parse( const char* text );
    };

    template<typename T>
    inline constexpr bool IsCurrency = std::is_same_v<std::remove_cv_t<T>, Currency>;

    template<typename T>
        requires IsCurrency<T>
    inline constexpr T ByteSwap( const T value ) noexcept
    {
        return std::bit_cast<Currency>( ByteSwap( std::bit_cast<UInt64>( value ) ) );
    }

}

#endif
