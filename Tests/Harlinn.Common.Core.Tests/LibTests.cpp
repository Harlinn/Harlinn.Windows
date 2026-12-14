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
#include <HCCFloatingPoint.h>
#include <boost/interprocess/offset_ptr.hpp>
#include <cmath>
#include <thread>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };
}

namespace
{
    template<typename T>
    void CheckFloatingPoint( )
    {
        using FP = Harlinn::Common::Core::Math::FloatingPoint<T>;
        using Storage = typename FP::StorageType;
        using Normalized = Harlinn::Common::Core::Math::NormalizedFloat<T>;
        constexpr auto minNormal = std::numeric_limits<T>::min( );
        constexpr auto minSubnormal = std::numeric_limits<T>::denorm_min( );
        constexpr auto max = std::numeric_limits<T>::max( );
        constexpr auto infinity = std::numeric_limits<T>::infinity( );
        static_assert( FP::One( ).AsFloatingPoint( ) == T( 1 ) );
        static_assert( FP::MinNormal( ).AsFloatingPoint( ) == minNormal );
        static_assert( FP::MinSubNormal( ).AsFloatingPoint( ) == minSubnormal );
        static_assert( FP::MaxNormal( ).AsFloatingPoint( ) == max );
        static_assert( FP::Inf( ).IsInf( ) );
        static_assert( FP::QuietNaN( ).IsQuietNaN( ) );
        static_assert( FP::SignalingNaN( ).IsSignalingNaN( ) );
        static_assert( FP( FP::QuietNaNValue ).IsQuietNaN( ) );
        static_assert( FP( T( 1 ) ).BiasedExponent( ).Value( ) == FP::ExponentBias );
        static_assert( FP( T( 1 ) ).Exponent( ).Value( ) == 0 );
        static_assert( FP::MakeValue( Storage( 1 ), FP::ExponentBias - 1 ).AsFloatingPoint( ) == T( 1 ) );
        static_assert( FP::MakeValue( Storage( 0 ), 0 ).IsZero( ) );
        static_assert( FP::MakeValue( Storage( 1 ), -FP::FractionWidth ).AsFloatingPoint( ) == minSubnormal );
        static_assert( FP::MakeValue( Storage( 1 ), std::numeric_limits<int>::max( ) ).IsInf( ) );
        static_assert( FP::MakeValue( Storage( 1 ), std::numeric_limits<int>::min( ) ).IsZero( ) );

        FP value( T( -1.5 ) );
        value.SetExponent( 1 );
        const bool exponentPreserved = value.AsFloatingPoint( ) == T( -3 );
        BOOST_TEST( exponentPreserved );
        value.SetFraction( typename FP::SignificandType( Storage( 0 ) ) );
        const bool fractionPreserved = value.AsFloatingPoint( ) == T( -2 );
        BOOST_TEST( fractionPreserved );
        value.SetBiasedExponent( typename FP::BiasedExponentType( FP::ExponentBias ) );
        const bool biasedPreserved = value.AsFloatingPoint( ) == T( -1 );
        BOOST_TEST( biasedPreserved );
        auto biased = value.BiasedExponent( );
        ++biased;
        biased--;
        const bool biasedOperators = biased.Value( ) == FP::ExponentBias;
        BOOST_TEST( biasedOperators );
        typename FP::BiasedExponentType minimumBias( 0 );
        typename FP::BiasedExponentType maximumBias( FP::MaxExponentValue );
        BOOST_CHECK_THROW( --minimumBias, ArgumentOutOfRangeException );
        BOOST_CHECK_THROW( ++maximumBias, ArgumentOutOfRangeException );
        BOOST_CHECK_THROW( static_cast<void>( typename FP::BiasedExponentType{ typename FP::ExponentType{ std::numeric_limits<Int32>::max( ) } } ), ArgumentOutOfRangeException );
        const bool limitsUnchanged = minimumBias.Value( ) == 0 && maximumBias.Value( ) == FP::MaxExponentValue;
        BOOST_TEST( limitsUnchanged );

        const T values[] = { T( 0 ), T( -0.0 ), minSubnormal, -minSubnormal, minNormal, -minNormal,
            T( 0.25 ), T( -0.5 ), T( 1.5 ), T( -2 ), T( -2.75 ), max, -max, infinity, -infinity };
        for ( T input : values )
        {
            FP fp( input );
            const bool classification = fp.IsZero( ) == ( std::fpclassify( input ) == FP_ZERO ) &&
                fp.IsSubNormal( ) == ( std::fpclassify( input ) == FP_SUBNORMAL ) &&
                fp.IsNormal( ) == ( std::fpclassify( input ) == FP_NORMAL ) &&
                fp.IsFinite( ) == std::isfinite( input ) && fp.IsInf( ) == std::isinf( input );
            BOOST_TEST( classification );
            const T next = std::nextafter( input, infinity );
            const bool nextCorrect = fp.NextTowardInf( ).AsUnsigned( ) == FP( next ).AsUnsigned( );
            const T previous = std::nextafter( input, -infinity );
            const bool previousCorrect = fp.NextTowardNegativeInf( ).AsUnsigned( ) == FP( previous ).AsUnsigned( );
            BOOST_TEST( nextCorrect );
            BOOST_TEST( previousCorrect );
            const bool rounding = FP( fp.Trunc( ) ).AsUnsigned( ) == FP( std::trunc( input ) ).AsUnsigned( ) &&
                FP( fp.Ceil( ) ).AsUnsigned( ) == FP( std::ceil( input ) ).AsUnsigned( ) &&
                FP( fp.Floor( ) ).AsUnsigned( ) == FP( std::floor( input ) ).AsUnsigned( ) &&
                FP( fp.Round( ) ).AsUnsigned( ) == FP( std::round( input ) ).AsUnsigned( );
            BOOST_TEST( rounding );
            T integral{};
            T expectedIntegral{};
            const T fraction = fp.ModF( integral );
            const T expectedFraction = std::modf( input, &expectedIntegral );
            const bool modf = FP( fraction ).AsUnsigned( ) == FP( expectedFraction ).AsUnsigned( ) &&
                FP( integral ).AsUnsigned( ) == FP( expectedIntegral ).AsUnsigned( );
            BOOST_TEST( modf );
            if ( std::isfinite( input ) && input != 0 )
            {
                const bool normalized = FP( Normalized( input ).AsFloatingPoint( ) ).AsUnsigned( ) == fp.AsUnsigned( );
                BOOST_TEST( normalized );
            }
        }
        const bool minMax = FP::Min( T( -2 ), T( -1 ) ) == T( -2 ) && FP::Max( T( -2 ), T( -1 ) ) == T( -1 );
        const bool signedZeros = FP( FP::Min( T( 0 ), T( -0.0 ) ) ).Signed( ) && !FP( FP::Max( T( 0 ), T( -0.0 ) ) ).Signed( );
        const bool nanPayload = FP::SignalingNaN( Sign::Negative, ~Storage( 0 ) ).IsSignalingNaN( ) && FP::QuietNaN( ).IsNaN( );
        BOOST_TEST( minMax );
        BOOST_TEST( signedZeros );
        BOOST_TEST( nanPayload );
        BOOST_CHECK_THROW( static_cast<void>( Normalized{ infinity } ), ArgumentException );
        BOOST_CHECK_THROW( static_cast<void>( Normalized{ std::numeric_limits<T>::quiet_NaN( ) } ), ArgumentException );
        const bool normalizedOrder = Normalized( T( 2 ) ).Compare( Normalized( T( -8 ) ) ) > 0 &&
            Normalized( T( -2 ) ).Compare( Normalized( T( -8 ) ) ) > 0;
        BOOST_TEST( normalizedOrder );
        const bool halfRoundsEven = Normalized( minSubnormal ).Mul2( -1 ).AsFloatingPoint( ) == T( 0 );
        BOOST_TEST( halfRoundsEven );
        const bool zeroOrder = Normalized( T( 0 ) ).Compare( Normalized( T( -0.0 ) ) ) == 0 &&
            Normalized( T( 0 ) ).Compare( Normalized( minSubnormal ) ) < 0 &&
            Normalized( T( 0 ) ).Compare( Normalized( -minSubnormal ) ) > 0;
        BOOST_TEST( zeroOrder );
        const bool halfOddRoundsUp = FP::MakeValue( Storage( 3 ), -FP::FractionWidth - 1 ).AsFloatingPoint( ) == 2 * minSubnormal;
        const bool halfEvenRoundsDown = FP::MakeValue( Storage( 5 ), -FP::FractionWidth - 1 ).AsFloatingPoint( ) == 2 * minSubnormal;
        const bool normalBoundary = Normalized( minNormal ).Mul2( -1 ).AsFloatingPoint( ) == minNormal / 2;
        BOOST_TEST( halfOddRoundsUp );
        BOOST_TEST( halfEvenRoundsDown );
        BOOST_TEST( normalBoundary );
        const bool fullWidth = FP::MakeValue( std::numeric_limits<Storage>::max( ), FP::ExponentBias - 1 ).AsFloatingPoint( ) ==
            static_cast<T>( std::numeric_limits<Storage>::max( ) );
        BOOST_TEST( fullWidth );
        const Storage one = Storage( 1 ) << FP::FractionWidth;
        const bool tieToEven = FP::MakeValue( ( one << 1 ) + 1, FP::ExponentBias - 2 ).AsFloatingPoint( ) == T( one ) &&
            FP::MakeValue( ( one << 1 ) + 3, FP::ExponentBias - 2 ).AsFloatingPoint( ) == T( one + 2 );
        const bool transitionToNormal = FP::MakeValue( ( one << 1 ) - 1, -FP::FractionWidth - 1 ).AsFloatingPoint( ) == minNormal;
        BOOST_TEST( tieToEven );
        BOOST_TEST( transitionToNormal );

        Storage state = 0x12345678;
        bool samplesMatch = true;
        for ( int i = 0; i < 10000; ++i )
        {
            state = state * Storage( 1664525 ) + Storage( 1013904223 );
            const FP sample( state );
            if ( sample.IsFinite( ) && !sample.IsZero( ) )
            {
                const Normalized normalized( sample );
                const int scale = ( i % 21 ) - 10;
                const T expected = std::scalbn( sample.AsFloatingPoint( ), scale );
                if ( FP( normalized.AsFloatingPoint( ) ).AsUnsigned( ) != sample.AsUnsigned( ) ||
                    FP( normalized.Mul2( scale ).AsFloatingPoint( ) ).AsUnsigned( ) != FP( expected ).AsUnsigned( ) )
                {
                    samplesMatch = false;
                    break;
                }
            }
        }
        BOOST_TEST( samplesMatch );
    }
}

BOOST_FIXTURE_TEST_SUITE( LibTests, LocalFixture )

BOOST_AUTO_TEST_CASE( FloatingPointFloatTest )
{
    CheckFloatingPoint<float>( );
}

BOOST_AUTO_TEST_CASE( FloatingPointDoubleTest )
{
    CheckFloatingPoint<double>( );
}

// --run_test=LibTests/ByteSwapTest1
BOOST_AUTO_TEST_CASE( ByteSwapTest1 )
{
    constexpr auto result1 = ByteSwap( static_cast< Byte >( 0x1 ) );
    constexpr auto expected1 = static_cast< Byte >( 0x1 );
    constexpr auto success1 = result1 == expected1;
    BOOST_CHECK( success1 );

    constexpr auto result2 = ByteSwap( static_cast< SByte >( 0x1 ) );
    constexpr auto expected2 = static_cast< SByte >( 0x1 );
    constexpr auto success2 = result2 == expected2;
    BOOST_CHECK( success2 );

    constexpr auto result3 = ByteSwap( static_cast< UInt16 >( 0x0201 ) );
    constexpr auto expected3 = static_cast< UInt16 >( 0x0102 );
    constexpr auto success3 = result3 == expected3;
    BOOST_CHECK( success3 );

    constexpr auto result4 = ByteSwap( static_cast< Int16 >( 0x0201 ) );
    constexpr auto expected4 = static_cast< Int16 >( 0x0102 );
    constexpr auto success4 = result4 == expected4;
    BOOST_CHECK( success4 );

    constexpr auto result5 = ByteSwap( static_cast< UInt32 >( 0x04030201 ) );
    constexpr auto expected5 = static_cast< UInt32 >( 0x01020304 );
    constexpr auto success5 = result5 == expected5;
    BOOST_CHECK( success5 );

    constexpr auto result6 = ByteSwap( static_cast< Int32 >( 0x04030201 ) );
    constexpr auto expected6 = static_cast< Int32 >( 0x01020304 );
    constexpr auto success6 = result6 == expected6;
    BOOST_CHECK( success6 );

    constexpr auto result7 = ByteSwap( static_cast< UInt64 >( 0x0807060504030201ULL ) );
    constexpr auto expected7 = static_cast< UInt64 >( 0x0102030405060708ULL );
    constexpr auto success7 = result7 == expected7;
    BOOST_CHECK( success7 );

    constexpr auto result8 = ByteSwap( static_cast< UInt64 >( 0x0807060504030201LL ) );
    constexpr auto expected8 = static_cast< UInt64 >( 0x0102030405060708LL );
    constexpr auto success8 = result8 == expected8;
    BOOST_CHECK( success8 );
}

// --run_test=LibTests/ByteSwapTest2
BOOST_AUTO_TEST_CASE( ByteSwapTest2 )
{
    auto result1 = ByteSwap( static_cast< Byte >( 0x1 ) );
    auto expected1 = static_cast< Byte >( 0x1 );
    auto success1 = result1 == expected1;
    BOOST_CHECK( success1 );

    auto result2 = ByteSwap( static_cast< SByte >( 0x1 ) );
    auto expected2 = static_cast< SByte >( 0x1 );
    auto success2 = result2 == expected2;
    BOOST_CHECK( success2 );

    auto result3 = ByteSwap( static_cast< UInt16 >( 0x0201 ) );
    auto expected3 = static_cast< UInt16 >( 0x0102 );
    auto success3 = result3 == expected3;
    BOOST_CHECK( success3 );

    auto result4 = ByteSwap( static_cast< Int16 >( 0x0201 ) );
    auto expected4 = static_cast< Int16 >( 0x0102 );
    auto success4 = result4 == expected4;
    BOOST_CHECK( success4 );

    auto result5 = ByteSwap( static_cast< UInt32 >( 0x04030201 ) );
    auto expected5 = static_cast< UInt32 >( 0x01020304 );
    auto success5 = result5 == expected5;
    BOOST_CHECK( success5 );

    auto result6 = ByteSwap( static_cast< Int32 >( 0x04030201 ) );
    auto expected6 = static_cast< Int32 >( 0x01020304 );
    auto success6 = result6 == expected6;
    BOOST_CHECK( success6 );

    auto result7 = ByteSwap( static_cast< UInt64 >( 0x0807060504030201ULL ) );
    auto expected7 = static_cast< UInt64 >( 0x0102030405060708ULL );
    auto success7 = result7 == expected7;
    BOOST_CHECK( success7 );

    auto result8 = ByteSwap( static_cast< UInt64 >( 0x0807060504030201LL ) );
    auto expected8 = static_cast< UInt64 >( 0x0102030405060708LL );
    auto success8 = result8 == expected8;
    BOOST_CHECK( success8 );
}

// --run_test=LibTests/BitMaskTest1
BOOST_AUTO_TEST_CASE( BitMaskTest1 )
{
    constexpr auto result1 = MaskTrailingOnes<Byte,2>( );
    constexpr auto expected1 = static_cast< Byte >( 0b11 );
    constexpr auto success1 = result1 == expected1;
    BOOST_CHECK( success1 );
    constexpr auto result2 = MaskLeadingOnes<Byte, 2>( );
    constexpr auto expected2 = static_cast< Byte >( 0b11000000 );
    constexpr auto success2 = result2 == expected2;
    BOOST_CHECK( success2 );

    constexpr auto result3 = MaskTrailingZeros<Byte, 2>( );
    constexpr auto expected3 = static_cast< Byte >( 0b11111100 );
    constexpr auto success3 = result3 == expected3;
    BOOST_CHECK( success3 );
    constexpr auto result4 = MaskLeadingZeros<Byte, 2>( );
    constexpr auto expected4 = static_cast< Byte >( 0b00111111 );
    constexpr auto success4 = result4 == expected4;
    BOOST_CHECK( success4 );

    constexpr auto result5 = MaskTrailingOnes<SByte, 2>( );
    constexpr auto expected5 = static_cast< SByte >( 0b11 );
    constexpr auto success5 = result5 == expected5;
    BOOST_CHECK( success5 );
    constexpr auto result6 = MaskLeadingOnes<SByte, 2>( );
    constexpr auto expected6 = static_cast< SByte >( 0b11000000 );
    constexpr auto success6 = result6 == expected6;
    BOOST_CHECK( success6 );

    constexpr auto result7 = MaskTrailingZeros<SByte, 2>( );
    constexpr auto expected7 = static_cast< SByte >( 0b11111100 );
    constexpr auto success7 = result7 == expected7;
    BOOST_CHECK( success7 );
    constexpr auto result8 = MaskLeadingZeros<SByte, 2>( );
    constexpr auto expected8 = static_cast< SByte >( 0b00111111 );
    constexpr auto success8 = result8 == expected8;
    BOOST_CHECK( success8 );

    constexpr auto result9 = MaskTrailingOnes<UInt16, 2>( );
    constexpr auto expected9 = static_cast< UInt16 >( 0b0000000000000011 );
    constexpr auto success9 = result9 == expected9;
    BOOST_CHECK( success9 );
    constexpr auto result10 = MaskLeadingOnes<UInt16, 2>( );
    constexpr auto expected10 = static_cast< UInt16 >( 0b1100000000000000 );
    constexpr auto success10 = result10 == expected10;
    BOOST_CHECK( success10 );

    constexpr auto result11 = MaskTrailingZeros<UInt16, 2>( );
    constexpr auto expected11 = static_cast< UInt16 >( 0b1111111111111100 );
    constexpr auto success11 = result11 == expected11;
    BOOST_CHECK( success11 );
    constexpr auto result12 = MaskLeadingZeros<UInt16, 2>( );
    constexpr auto expected12 = static_cast< UInt16 >( 0b0011111111111111 );
    constexpr auto success12 = result12 == expected12;
    BOOST_CHECK( success12 );

    constexpr auto result13 = MaskTrailingOnes<Int16, 2>( );
    constexpr auto expected13 = static_cast< Int16 >( 0b0000000000000011 );
    constexpr auto success13 = result13 == expected13;
    BOOST_CHECK( success13 );
    constexpr auto result14 = MaskLeadingOnes<Int16, 2>( );
    constexpr auto expected14 = static_cast< Int16 >( 0b1100000000000000 );
    constexpr auto success14 = result14 == expected14;
    BOOST_CHECK( success14 );

    constexpr auto result15 = MaskTrailingZeros<Int16, 2>( );
    constexpr auto expected15 = static_cast< Int16 >( 0b1111111111111100 );
    constexpr auto success15 = result15 == expected15;
    BOOST_CHECK( success15 );
    constexpr auto result16 = MaskLeadingZeros<Int16, 2>( );
    constexpr auto expected16 = static_cast< Int16 >( 0b0011111111111111 );
    constexpr auto success16 = result16 == expected16;
    BOOST_CHECK( success16 );

    constexpr auto result17 = MaskTrailingOnes<UInt32, 2>( );
    constexpr auto expected17 = static_cast< UInt32 >( 0b00000000000000000000000000000011 );
    constexpr auto success17 = result17 == expected17;
    BOOST_CHECK( success17 );
    constexpr auto result18 = MaskLeadingOnes<UInt32, 2>( );
    constexpr auto expected18 = static_cast< UInt32 >( 0b11000000000000000000000000000000 );
    constexpr auto success18 = result18 == expected18;
    BOOST_CHECK( success18 );

    constexpr auto result19 = MaskTrailingZeros<UInt32, 2>( );
    constexpr auto expected19 = static_cast< UInt32 >( 0b11111111111111111111111111111100 );
    constexpr auto success19 = result19 == expected19;
    BOOST_CHECK( success19 );
    constexpr auto result20 = MaskLeadingZeros<UInt32, 2>( );
    constexpr auto expected20 = static_cast< UInt32 >( 0b00111111111111111111111111111111 );
    constexpr auto success20 = result20 == expected20;
    BOOST_CHECK( success20 );

    constexpr auto result21 = MaskTrailingOnes<Int32, 2>( );
    constexpr auto expected21 = static_cast< Int32 >( 0b00000000000000000000000000000011 );
    constexpr auto success21 = result21 == expected21;
    BOOST_CHECK( success21 );
    constexpr auto result22 = MaskLeadingOnes<Int32, 2>( );
    constexpr auto expected22 = static_cast< Int32 >( 0b11000000000000000000000000000000 );
    constexpr auto success22 = result22 == expected22;
    BOOST_CHECK( success22 );

    constexpr auto result23 = MaskTrailingZeros<Int32, 2>( );
    constexpr auto expected23 = static_cast< Int32 >( 0b11111111111111111111111111111100 );
    constexpr auto success23 = result23 == expected23;
    BOOST_CHECK( success23 );
    constexpr auto result24 = MaskLeadingZeros<Int32, 2>( );
    constexpr auto expected24 = static_cast< Int32 >( 0b00111111111111111111111111111111 );
    constexpr auto success24 = result24 == expected24;
    BOOST_CHECK( success24 );

    constexpr auto result25 = MaskTrailingOnes<UInt64, 2>( );
    constexpr auto expected25 = static_cast< UInt64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    constexpr auto success25 = result25 == expected25;
    BOOST_CHECK( success25 );
    constexpr auto result26 = MaskLeadingOnes<UInt64, 2>( );
    constexpr auto expected26 = static_cast< UInt64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    constexpr auto success26 = result26 == expected26;
    BOOST_CHECK( success26 );

    constexpr auto result27 = MaskTrailingZeros<UInt64, 2>( );
    constexpr auto expected27 = static_cast< UInt64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    constexpr auto success27 = result27 == expected27;
    BOOST_CHECK( success27 );
    constexpr auto result28 = MaskLeadingZeros<UInt64, 2>( );
    constexpr auto expected28 = static_cast< UInt64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    constexpr auto success28 = result28 == expected28;
    BOOST_CHECK( success28 );

    constexpr auto result29 = MaskTrailingOnes<Int64, 2>( );
    constexpr auto expected29 = static_cast< Int64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    constexpr auto success29 = result29 == expected29;
    BOOST_CHECK( success29 );
    constexpr auto result30 = MaskLeadingOnes<Int64, 2>( );
    constexpr auto expected30 = static_cast< Int64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    constexpr auto success30 = result30 == expected30;
    BOOST_CHECK( success30 );

    constexpr auto result31 = MaskTrailingZeros<Int64, 2>( );
    constexpr auto expected31 = static_cast< Int64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    constexpr auto success31 = result31 == expected31;
    BOOST_CHECK( success31 );
    constexpr auto result32 = MaskLeadingZeros<Int64, 2>( );
    constexpr auto expected32 = static_cast< Int64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    constexpr auto success32 = result32 == expected32;
    BOOST_CHECK( success32 );
}

// --run_test=LibTests/ReverseBitsTest1
BOOST_AUTO_TEST_CASE( ReverseBitsTest1 )
{
    constexpr auto result1 = ReverseBits( MaskTrailingOnes<Byte, 2>( ) );
    constexpr auto expected1 = static_cast< Byte >( 0b11000000 );
    constexpr auto success1 = result1 == expected1;
    BOOST_CHECK( success1 );
    constexpr auto result2 = ReverseBits( MaskLeadingOnes<Byte, 2>( ) );
    constexpr auto expected2 = static_cast< Byte >( 0b00000011 );
    constexpr auto success2 = result2 == expected2;
    BOOST_CHECK( success2 );

    constexpr auto result3 = ReverseBits( MaskTrailingZeros<Byte, 2>( ) );
    constexpr auto expected3 = static_cast< Byte >( 0b00111111 );
    constexpr auto success3 = result3 == expected3;
    BOOST_CHECK( success3 );
    constexpr auto result4 = ReverseBits( MaskLeadingZeros<Byte, 2>( ) );
    constexpr auto expected4 = static_cast< Byte >( 0b11111100 );
    constexpr auto success4 = result4 == expected4;
    BOOST_CHECK( success4 );

    constexpr auto result5 = ReverseBits( MaskTrailingOnes<SByte, 2>( ) );
    constexpr auto expected5 = static_cast< SByte >( 0b11000000 );
    constexpr auto success5 = result5 == expected5;
    BOOST_CHECK( success5 );
    constexpr auto result6 = ReverseBits( MaskLeadingOnes<SByte, 2>( ) );
    constexpr auto expected6 = static_cast< SByte >( 0b00000011 );
    constexpr auto success6 = result6 == expected6;
    BOOST_CHECK( success6 );

    constexpr auto result7 = ReverseBits( MaskTrailingZeros<SByte, 2>( ) );
    constexpr auto expected7 = static_cast< SByte >( 0b00111111 );
    constexpr auto success7 = result7 == expected7;
    BOOST_CHECK( success7 );
    constexpr auto result8 = ReverseBits( MaskLeadingZeros<SByte, 2>( ) );
    constexpr auto expected8 = static_cast< SByte >( 0b11111100 );
    constexpr auto success8 = result8 == expected8;
    BOOST_CHECK( success8 );

    constexpr auto result9 = ReverseBits( MaskTrailingOnes<UInt16, 2>( ) );
    constexpr auto expected9 = static_cast< UInt16 >( 0b1100000000000000 );
    constexpr auto success9 = result9 == expected9;
    BOOST_CHECK( success9 );
    constexpr auto result10 = ReverseBits( MaskLeadingOnes<UInt16, 2>( ) );
    constexpr auto expected10 = static_cast< UInt16 >( 0b0000000000000011 );
    constexpr auto success10 = result10 == expected10;
    BOOST_CHECK( success10 );

    constexpr auto result11 = ReverseBits( MaskTrailingZeros<UInt16, 2>( ) );
    constexpr auto expected11 = static_cast< UInt16 >( 0b0011111111111111 );
    constexpr auto success11 = result11 == expected11;
    BOOST_CHECK( success11 );
    constexpr auto result12 = ReverseBits( MaskLeadingZeros<UInt16, 2>( ) );
    constexpr auto expected12 = static_cast< UInt16 >( 0b1111111111111100 );
    constexpr auto success12 = result12 == expected12;
    BOOST_CHECK( success12 );

    constexpr auto result13 = ReverseBits( MaskTrailingOnes<Int16, 2>( ) );
    constexpr auto expected13 = static_cast< Int16 >( 0b1100000000000000 );
    constexpr auto success13 = result13 == expected13;
    BOOST_CHECK( success13 );
    constexpr auto result14 = ReverseBits( MaskLeadingOnes<Int16, 2>( ) );
    constexpr auto expected14 = static_cast< Int16 >( 0b0000000000000011 );
    constexpr auto success14 = result14 == expected14;
    BOOST_CHECK( success14 );

    constexpr auto result15 = ReverseBits( MaskTrailingZeros<Int16, 2>( ) );
    constexpr auto expected15 = static_cast< Int16 >( 0b0011111111111111 );
    constexpr auto success15 = result15 == expected15;
    BOOST_CHECK( success15 );
    constexpr auto result16 = ReverseBits( MaskLeadingZeros<Int16, 2>( ) );
    constexpr auto expected16 = static_cast< Int16 >( 0b1111111111111100 );
    constexpr auto success16 = result16 == expected16;
    BOOST_CHECK( success16 );

    constexpr auto result17 = ReverseBits( MaskTrailingOnes<UInt32, 2>( ) );
    constexpr auto expected17 = static_cast< UInt32 >( 0b11000000000000000000000000000000 );
    constexpr auto success17 = result17 == expected17;
    BOOST_CHECK( success17 );
    constexpr auto result18 = ReverseBits( MaskLeadingOnes<UInt32, 2>( ) );
    constexpr auto expected18 = static_cast< UInt32 >( 0b00000000000000000000000000000011 );
    constexpr auto success18 = result18 == expected18;
    BOOST_CHECK( success18 );

    constexpr auto result19 = ReverseBits( MaskTrailingZeros<UInt32, 2>( ) );
    constexpr auto expected19 = static_cast< UInt32 >( 0b00111111111111111111111111111111 );
    constexpr auto success19 = result19 == expected19;
    BOOST_CHECK( success19 );
    constexpr auto result20 = ReverseBits( MaskLeadingZeros<UInt32, 2>( ) );
    constexpr auto expected20 = static_cast< UInt32 >( 0b11111111111111111111111111111100 );
    constexpr auto success20 = result20 == expected20;
    BOOST_CHECK( success20 );

    constexpr auto result21 = ReverseBits( MaskTrailingOnes<Int32, 2>( ) );
    constexpr auto expected21 = static_cast< Int32 >( 0b11000000000000000000000000000000 );
    constexpr auto success21 = result21 == expected21;
    BOOST_CHECK( success21 );
    constexpr auto result22 = ReverseBits( MaskLeadingOnes<Int32, 2>( ) );
    constexpr auto expected22 = static_cast< Int32 >( 0b00000000000000000000000000000011 );
    constexpr auto success22 = result22 == expected22;
    BOOST_CHECK( success22 );

    constexpr auto result23 = ReverseBits( MaskTrailingZeros<Int32, 2>( ) );
    constexpr auto expected23 = static_cast< Int32 >( 0b00111111111111111111111111111111 );
    constexpr auto success23 = result23 == expected23;
    BOOST_CHECK( success23 );
    constexpr auto result24 = ReverseBits( MaskLeadingZeros<Int32, 2>( ) );
    constexpr auto expected24 = static_cast< Int32 >( 0b11111111111111111111111111111100 );
    constexpr auto success24 = result24 == expected24;
    BOOST_CHECK( success24 );

    constexpr auto result25 = ReverseBits( MaskTrailingOnes<UInt64, 2>( ) );
    constexpr auto expected25 = static_cast< UInt64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    constexpr auto success25 = result25 == expected25;
    BOOST_CHECK( success25 );
    constexpr auto result26 = ReverseBits( MaskLeadingOnes<UInt64, 2>( ) );
    constexpr auto expected26 = static_cast< UInt64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    constexpr auto success26 = result26 == expected26;
    BOOST_CHECK( success26 );

    constexpr auto result27 = ReverseBits( MaskTrailingZeros<UInt64, 2>( ) );
    constexpr auto expected27 = static_cast< UInt64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    constexpr auto success27 = result27 == expected27;
    BOOST_CHECK( success27 );
    constexpr auto result28 = ReverseBits( MaskLeadingZeros<UInt64, 2>( ) );
    constexpr auto expected28 = static_cast< UInt64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    constexpr auto success28 = result28 == expected28;
    BOOST_CHECK( success28 );

    constexpr auto result29 = ReverseBits( MaskTrailingOnes<Int64, 2>( ) );
    constexpr auto expected29 = static_cast< Int64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    constexpr auto success29 = result29 == expected29;
    BOOST_CHECK( success29 );
    constexpr auto result30 = ReverseBits( MaskLeadingOnes<Int64, 2>( ) );
    constexpr auto expected30 = static_cast< Int64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    constexpr auto success30 = result30 == expected30;
    BOOST_CHECK( success30 );

    constexpr auto result31 = ReverseBits( MaskTrailingZeros<Int64, 2>( ) );
    constexpr auto expected31 = static_cast< Int64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    constexpr auto success31 = result31 == expected31;
    BOOST_CHECK( success31 );
    constexpr auto result32 = ReverseBits( MaskLeadingZeros<Int64, 2>( ) );
    constexpr auto expected32 = static_cast< Int64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    constexpr auto success32 = result32 == expected32;
    BOOST_CHECK( success32 );
}


// --run_test=LibTests/ReverseBitsTest2
BOOST_AUTO_TEST_CASE( ReverseBitsTest2 )
{
    auto result1 = ReverseBits( MaskTrailingOnes<Byte, 2>( ) );
    auto expected1 = static_cast< Byte >( 0b11000000 );
    auto success1 = result1 == expected1;
    BOOST_CHECK( success1 );
    auto result2 = ReverseBits( MaskLeadingOnes<Byte, 2>( ) );
    auto expected2 = static_cast< Byte >( 0b00000011 );
    auto success2 = result2 == expected2;
    BOOST_CHECK( success2 );

    auto result3 = ReverseBits( MaskTrailingZeros<Byte, 2>( ) );
    auto expected3 = static_cast< Byte >( 0b00111111 );
    auto success3 = result3 == expected3;
    BOOST_CHECK( success3 );
    auto result4 = ReverseBits( MaskLeadingZeros<Byte, 2>( ) );
    auto expected4 = static_cast< Byte >( 0b11111100 );
    auto success4 = result4 == expected4;
    BOOST_CHECK( success4 );

    auto result5 = ReverseBits( MaskTrailingOnes<SByte, 2>( ) );
    auto expected5 = static_cast< SByte >( 0b11000000 );
    auto success5 = result5 == expected5;
    BOOST_CHECK( success5 );
    auto result6 = ReverseBits( MaskLeadingOnes<SByte, 2>( ) );
    auto expected6 = static_cast< SByte >( 0b00000011 );
    auto success6 = result6 == expected6;
    BOOST_CHECK( success6 );

    auto result7 = ReverseBits( MaskTrailingZeros<SByte, 2>( ) );
    auto expected7 = static_cast< SByte >( 0b00111111 );
    auto success7 = result7 == expected7;
    BOOST_CHECK( success7 );
    auto result8 = ReverseBits( MaskLeadingZeros<SByte, 2>( ) );
    auto expected8 = static_cast< SByte >( 0b11111100 );
    auto success8 = result8 == expected8;
    BOOST_CHECK( success8 );

    auto result9 = ReverseBits( MaskTrailingOnes<UInt16, 2>( ) );
    auto expected9 = static_cast< UInt16 >( 0b1100000000000000 );
    auto success9 = result9 == expected9;
    BOOST_CHECK( success9 );
    auto result10 = ReverseBits( MaskLeadingOnes<UInt16, 2>( ) );
    auto expected10 = static_cast< UInt16 >( 0b0000000000000011 );
    auto success10 = result10 == expected10;
    BOOST_CHECK( success10 );

    auto result11 = ReverseBits( MaskTrailingZeros<UInt16, 2>( ) );
    auto expected11 = static_cast< UInt16 >( 0b0011111111111111 );
    auto success11 = result11 == expected11;
    BOOST_CHECK( success11 );
    auto result12 = ReverseBits( MaskLeadingZeros<UInt16, 2>( ) );
    auto expected12 = static_cast< UInt16 >( 0b1111111111111100 );
    auto success12 = result12 == expected12;
    BOOST_CHECK( success12 );

    auto result13 = ReverseBits( MaskTrailingOnes<Int16, 2>( ) );
    auto expected13 = static_cast< Int16 >( 0b1100000000000000 );
    auto success13 = result13 == expected13;
    BOOST_CHECK( success13 );
    auto result14 = ReverseBits( MaskLeadingOnes<Int16, 2>( ) );
    auto expected14 = static_cast< Int16 >( 0b0000000000000011 );
    auto success14 = result14 == expected14;
    BOOST_CHECK( success14 );

    auto result15 = ReverseBits( MaskTrailingZeros<Int16, 2>( ) );
    auto expected15 = static_cast< Int16 >( 0b0011111111111111 );
    auto success15 = result15 == expected15;
    BOOST_CHECK( success15 );
    auto result16 = ReverseBits( MaskLeadingZeros<Int16, 2>( ) );
    auto expected16 = static_cast< Int16 >( 0b1111111111111100 );
    auto success16 = result16 == expected16;
    BOOST_CHECK( success16 );

    auto result17 = ReverseBits( MaskTrailingOnes<UInt32, 2>( ) );
    auto expected17 = static_cast< UInt32 >( 0b11000000000000000000000000000000 );
    auto success17 = result17 == expected17;
    BOOST_CHECK( success17 );
    auto result18 = ReverseBits( MaskLeadingOnes<UInt32, 2>( ) );
    auto expected18 = static_cast< UInt32 >( 0b00000000000000000000000000000011 );
    auto success18 = result18 == expected18;
    BOOST_CHECK( success18 );

    auto result19 = ReverseBits( MaskTrailingZeros<UInt32, 2>( ) );
    auto expected19 = static_cast< UInt32 >( 0b00111111111111111111111111111111 );
    auto success19 = result19 == expected19;
    BOOST_CHECK( success19 );
    auto result20 = ReverseBits( MaskLeadingZeros<UInt32, 2>( ) );
    auto expected20 = static_cast< UInt32 >( 0b11111111111111111111111111111100 );
    auto success20 = result20 == expected20;
    BOOST_CHECK( success20 );

    auto result21 = ReverseBits( MaskTrailingOnes<Int32, 2>( ) );
    auto expected21 = static_cast< Int32 >( 0b11000000000000000000000000000000 );
    auto success21 = result21 == expected21;
    BOOST_CHECK( success21 );
    auto result22 = ReverseBits( MaskLeadingOnes<Int32, 2>( ) );
    auto expected22 = static_cast< Int32 >( 0b00000000000000000000000000000011 );
    auto success22 = result22 == expected22;
    BOOST_CHECK( success22 );

    auto result23 = ReverseBits( MaskTrailingZeros<Int32, 2>( ) );
    auto expected23 = static_cast< Int32 >( 0b00111111111111111111111111111111 );
    auto success23 = result23 == expected23;
    BOOST_CHECK( success23 );
    auto result24 = ReverseBits( MaskLeadingZeros<Int32, 2>( ) );
    auto expected24 = static_cast< Int32 >( 0b11111111111111111111111111111100 );
    auto success24 = result24 == expected24;
    BOOST_CHECK( success24 );

    auto result25 = ReverseBits( MaskTrailingOnes<UInt64, 2>( ) );
    auto expected25 = static_cast< UInt64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    auto success25 = result25 == expected25;
    BOOST_CHECK( success25 );
    auto result26 = ReverseBits( MaskLeadingOnes<UInt64, 2>( ) );
    auto expected26 = static_cast< UInt64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    auto success26 = result26 == expected26;
    BOOST_CHECK( success26 );

    auto result27 = ReverseBits( MaskTrailingZeros<UInt64, 2>( ) );
    auto expected27 = static_cast< UInt64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    auto success27 = result27 == expected27;
    BOOST_CHECK( success27 );
    auto result28 = ReverseBits( MaskLeadingZeros<UInt64, 2>( ) );
    auto expected28 = static_cast< UInt64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    auto success28 = result28 == expected28;
    BOOST_CHECK( success28 );

    auto result29 = ReverseBits( MaskTrailingOnes<Int64, 2>( ) );
    auto expected29 = static_cast< Int64 >( 0b1100000000000000000000000000000000000000000000000000000000000000 );
    auto success29 = result29 == expected29;
    BOOST_CHECK( success29 );
    auto result30 = ReverseBits( MaskLeadingOnes<Int64, 2>( ) );
    auto expected30 = static_cast< Int64 >( 0b0000000000000000000000000000000000000000000000000000000000000011 );
    auto success30 = result30 == expected30;
    BOOST_CHECK( success30 );

    auto result31 = ReverseBits( MaskTrailingZeros<Int64, 2>( ) );
    auto expected31 = static_cast< Int64 >( 0b0011111111111111111111111111111111111111111111111111111111111111 );
    auto success31 = result31 == expected31;
    BOOST_CHECK( success31 );
    auto result32 = ReverseBits( MaskLeadingZeros<Int64, 2>( ) );
    auto expected32 = static_cast< Int64 >( 0b1111111111111111111111111111111111111111111111111111111111111100 );
    auto success32 = result32 == expected32;
    BOOST_CHECK( success32 );
}


// --run_test=LibTests/IndexOfBitFromLSBTest1
BOOST_AUTO_TEST_CASE( IndexOfBitFromLSBTest1 )
{
    constexpr auto result1 = IndexOfBitFromLSB( static_cast< Byte >( 0b1000 ) );
    BOOST_CHECK( result1 );
    BOOST_CHECK( result1.value() == 3 );

    constexpr auto result2 = IndexOfBitFromLSB( static_cast< SByte >( 0b1000 ) );
    BOOST_CHECK( result2 );
    BOOST_CHECK( result2.value( ) == 3 );

    constexpr auto result3 = IndexOfBitFromLSB( static_cast< UInt16 >( 0b100000000000 ) );
    BOOST_CHECK( result3 );
    BOOST_CHECK( result3.value( ) == 11 );

    constexpr auto result4 = IndexOfBitFromLSB( static_cast< Int16 >( 0b100000000000 ) );
    BOOST_CHECK( result4 );
    BOOST_CHECK( result4.value( ) == 11 );

    constexpr auto result5 = IndexOfBitFromLSB( static_cast< UInt32 >( 0b100000000000000000000000 ) );
    BOOST_CHECK( result5 );
    BOOST_CHECK( result5.value( ) == 23 );

    constexpr auto result6 = IndexOfBitFromLSB( static_cast< Int32 >( 0b100000000000000000000000 ) );
    BOOST_CHECK( result6 );
    BOOST_CHECK( result6.value( ) == 23 );

    constexpr auto result7 = IndexOfBitFromLSB( static_cast< UInt64 >( 0b100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result7 );
    BOOST_CHECK( result7.value( ) == 47 );

    constexpr auto result8 = IndexOfBitFromLSB( static_cast< Int64 >( 0b100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result8 );
    BOOST_CHECK( result8.value( ) == 47 );
}

// --run_test=LibTests/IndexOfBitFromLSBTest2
BOOST_AUTO_TEST_CASE( IndexOfBitFromLSBTest2 )
{
    auto result1 = IndexOfBitFromLSB( static_cast< Byte >( 0b1000 ) );
    BOOST_CHECK( result1 );
    BOOST_CHECK( result1.value( ) == 3 );

    auto result2 = IndexOfBitFromLSB( static_cast< SByte >( 0b1000 ) );
    BOOST_CHECK( result2 );
    BOOST_CHECK( result2.value( ) == 3 );

    auto result3 = IndexOfBitFromLSB( static_cast< UInt16 >( 0b100000000000 ) );
    BOOST_CHECK( result3 );
    BOOST_CHECK( result3.value( ) == 11 );

    auto result4 = IndexOfBitFromLSB( static_cast< Int16 >( 0b100000000000 ) );
    BOOST_CHECK( result4 );
    BOOST_CHECK( result4.value( ) == 11 );

    auto result5 = IndexOfBitFromLSB( static_cast< UInt32 >( 0b100000000000000000000000 ) );
    BOOST_CHECK( result5 );
    BOOST_CHECK( result5.value( ) == 23 );

    auto result6 = IndexOfBitFromLSB( static_cast< Int32 >( 0b100000000000000000000000 ) );
    BOOST_CHECK( result6 );
    BOOST_CHECK( result6.value( ) == 23 );

    auto result7 = IndexOfBitFromLSB( static_cast< UInt64 >( 0b100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result7 );
    BOOST_CHECK( result7.value( ) == 47 );

    auto result8 = IndexOfBitFromLSB( static_cast< Int64 >( 0b100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result8 );
    BOOST_CHECK( result8.value( ) == 47 );
}

// --run_test=LibTests/IndexOfBitFromMSBTest1
BOOST_AUTO_TEST_CASE( IndexOfBitFromMSBTest1 )
{
    constexpr auto result1 = IndexOfBitFromMSB( static_cast< Byte >( 0b101000 ) );
    BOOST_CHECK( result1 );
    BOOST_CHECK( result1.value( ) == 5 );

    constexpr auto result2 = IndexOfBitFromMSB( static_cast< SByte >( 0b101000 ) );
    BOOST_CHECK( result2 );
    BOOST_CHECK( result2.value( ) == 5 );

    constexpr auto result3 = IndexOfBitFromMSB( static_cast< UInt16 >( 0b10100000000000 ) );
    BOOST_CHECK( result3 );
    BOOST_CHECK( result3.value( ) == 13 );

    constexpr auto result4 = IndexOfBitFromMSB( static_cast< Int16 >( 0b10100000000000 ) );
    BOOST_CHECK( result4 );
    BOOST_CHECK( result4.value( ) == 13 );

    constexpr auto result5 = IndexOfBitFromMSB( static_cast< UInt32 >( 0b10100000000000000000000000 ) );
    BOOST_CHECK( result5 );
    BOOST_CHECK( result5.value( ) == 25 );

    constexpr auto result6 = IndexOfBitFromMSB( static_cast< Int32 >( 0b10100000000000000000000000 ) );
    BOOST_CHECK( result6 );
    BOOST_CHECK( result6.value( ) == 25 );

    constexpr auto result7 = IndexOfBitFromMSB( static_cast< UInt64 >( 0b10100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result7 );
    BOOST_CHECK( result7.value( ) == 49 );

    constexpr auto result8 = IndexOfBitFromMSB( static_cast< Int64 >( 0b10100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result8 );
    BOOST_CHECK( result8.value( ) == 49 );
}


// --run_test=LibTests/IndexOfBitFromMSBTest2
BOOST_AUTO_TEST_CASE( IndexOfBitFromMSBTest2 )
{
    auto result1 = IndexOfBitFromMSB( static_cast< Byte >( 0b101000 ) );
    BOOST_CHECK( result1 );
    BOOST_CHECK( result1.value( ) == 5 );

    auto result2 = IndexOfBitFromMSB( static_cast< SByte >( 0b101000 ) );
    BOOST_CHECK( result2 );
    BOOST_CHECK( result2.value( ) == 5 );

    auto result3 = IndexOfBitFromMSB( static_cast< UInt16 >( 0b10100000000000 ) );
    BOOST_CHECK( result3 );
    BOOST_CHECK( result3.value( ) == 13 );

    auto result4 = IndexOfBitFromMSB( static_cast< Int16 >( 0b10100000000000 ) );
    BOOST_CHECK( result4 );
    BOOST_CHECK( result4.value( ) == 13 );

    auto result5 = IndexOfBitFromMSB( static_cast< UInt32 >( 0b10100000000000000000000000 ) );
    BOOST_CHECK( result5 );
    BOOST_CHECK( result5.value( ) == 25 );

    auto result6 = IndexOfBitFromMSB( static_cast< Int32 >( 0b10100000000000000000000000 ) );
    BOOST_CHECK( result6 );
    BOOST_CHECK( result6.value( ) == 25 );

    auto result7 = IndexOfBitFromMSB( static_cast< UInt64 >( 0b10100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result7 );
    BOOST_CHECK( result7.value( ) == 49 );

    auto result8 = IndexOfBitFromMSB( static_cast< Int64 >( 0b10100000000000000000000000000000000000000000000000 ) );
    BOOST_CHECK( result8 );
    BOOST_CHECK( result8.value( ) == 49 );
}



// --run_test=LibTests/CharStrCompareTest
BOOST_AUTO_TEST_CASE( CharStrCompareTest )
{
    constexpr auto result1 = Compare( "A", "B" );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( nullptr, "B" );
    BOOST_CHECK( result2 < 0 );

    constexpr auto result3 = Compare( "B", nullptr );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( nullptr, nullptr );
    BOOST_CHECK( result4 == 0 );

    int result5 = Compare( "B", "A" );
    BOOST_CHECK( result5 > 0 );

    constexpr auto result6 = Compare( "AA", "B" );
    BOOST_CHECK( result6 < 0 );

    constexpr auto result7 = Compare( "AA", "A" );
    BOOST_CHECK( result7 > 0 );

    constexpr auto result8 = Compare( "", nullptr );
    BOOST_CHECK( result8 == 0 );

    constexpr auto result9 = Compare( nullptr, "" );
    BOOST_CHECK( result9 == 0 );
}

// --run_test=LibTests/WideCharStrCompareTest
BOOST_AUTO_TEST_CASE( WideCharStrCompareTest )
{
    constexpr auto result1 = Compare( L"A", L"B" );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( nullptr, L"B" );
    BOOST_CHECK( result2 < 0 );

    constexpr auto result3 = Compare( L"B", nullptr );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( nullptr, nullptr );
    BOOST_CHECK( result4 == 0 );

    int result5 = Compare( L"B", L"A" );
    BOOST_CHECK( result5 > 0 );

    constexpr auto result6 = Compare( L"AA", L"B" );
    BOOST_CHECK( result6 < 0 );

    constexpr auto result7 = Compare( L"AA", L"A" );
    BOOST_CHECK( result7 > 0 );

    constexpr auto result8 = Compare( L"", nullptr );
    BOOST_CHECK( result8 == 0 );

    constexpr auto result9 = Compare( nullptr, L"" );
    BOOST_CHECK( result9 == 0 );
}

// --run_test=LibTests/BooleanCompareTest
BOOST_AUTO_TEST_CASE( BooleanCompareTest )
{
    constexpr auto result1 = Compare( false, true );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( false, false );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( true, true );
    BOOST_CHECK( result3 == 0 );

    constexpr auto result4 = Compare( true, false );
    BOOST_CHECK( result4 > 0 );
}

// --run_test=LibTests/SByteCompareTest
BOOST_AUTO_TEST_CASE( SByteCompareTest )
{
    constexpr auto result1 = Compare( static_cast<SByte>( 1 ), static_cast<SByte>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<SByte>( 1 ), static_cast<SByte>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<SByte>( 2 ), static_cast<SByte>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<SByte>( -2 ), static_cast<SByte>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<SByte>( -1 ), static_cast<SByte>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<SByte>( -1 ), static_cast<SByte>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/ByteCompareTest
BOOST_AUTO_TEST_CASE( ByteCompareTest )
{
    constexpr auto result1 = Compare( static_cast<Byte>( 1 ), static_cast<Byte>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<Byte>( 1 ), static_cast<Byte>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<Byte>( 2 ), static_cast<Byte>( 1 ) );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/Int16CompareTest
BOOST_AUTO_TEST_CASE( Int16CompareTest )
{
    constexpr auto result1 = Compare( static_cast<Int16>( 1 ), static_cast<Int16>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<Int16>( 1 ), static_cast<Int16>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<Int16>( 2 ), static_cast<Int16>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<Int16>( -2 ), static_cast<Int16>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<Int16>( -1 ), static_cast<Int16>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<Int16>( -1 ), static_cast<Int16>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/UInt16CompareTest
BOOST_AUTO_TEST_CASE( UInt16CompareTest )
{
    constexpr auto result1 = Compare( static_cast<UInt16>( 1 ), static_cast<UInt16>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<UInt16>( 1 ), static_cast<UInt16>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<UInt16>( 2 ), static_cast<UInt16>( 1 ) );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/Int32CompareTest
BOOST_AUTO_TEST_CASE( Int32CompareTest )
{
    constexpr auto result1 = Compare( static_cast<Int32>( 1 ), static_cast<Int32>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<Int32>( 1 ), static_cast<Int32>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<Int32>( 2 ), static_cast<Int32>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<Int32>( -2 ), static_cast<Int32>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<Int32>( -1 ), static_cast<Int32>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<Int32>( -1 ), static_cast<Int32>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/UInt32CompareTest
BOOST_AUTO_TEST_CASE( UInt32CompareTest )
{
    constexpr auto result1 = Compare( static_cast<UInt32>( 1 ), static_cast<UInt32>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<UInt32>( 1 ), static_cast<UInt32>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<UInt32>( 2 ), static_cast<UInt32>( 1 ) );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/Int64CompareTest
BOOST_AUTO_TEST_CASE( Int64CompareTest )
{
    constexpr auto result1 = Compare( static_cast<Int64>( 1 ), static_cast<Int64>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<Int64>( 1 ), static_cast<Int64>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<Int64>( 2 ), static_cast<Int64>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<Int64>( -2 ), static_cast<Int64>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<Int64>( -1 ), static_cast<Int64>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<Int64>( -1 ), static_cast<Int64>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/UInt64CompareTest
BOOST_AUTO_TEST_CASE( UInt64CompareTest )
{
    constexpr auto result1 = Compare( static_cast<UInt64>( 1 ), static_cast<UInt64>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<UInt64>( 1 ), static_cast<UInt64>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<UInt64>( 2 ), static_cast<UInt64>( 1 ) );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/SingleCompareTest
BOOST_AUTO_TEST_CASE( SingleCompareTest )
{
    constexpr auto result1 = Compare( static_cast<float>( 1 ), static_cast<float>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<float>( 1 ), static_cast<float>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<float>( 2 ), static_cast<float>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<float>( -2 ), static_cast<float>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<float>( -1 ), static_cast<float>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<float>( -1 ), static_cast<float>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/DoubleCompareTest
BOOST_AUTO_TEST_CASE( DoubleCompareTest )
{
    constexpr auto result1 = Compare( static_cast<Double>( 1 ), static_cast<Double>( 2 ) );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( static_cast<Double>( 1 ), static_cast<Double>( 1 ) );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( static_cast<Double>( 2 ), static_cast<Double>( 1 ) );
    BOOST_CHECK( result3 > 0 );

    constexpr auto result4 = Compare( static_cast<Double>( -2 ), static_cast<Double>( -1 ) );
    BOOST_CHECK( result4 < 0 );

    constexpr auto result5 = Compare( static_cast<Double>( -1 ), static_cast<Double>( -1 ) );
    BOOST_CHECK( result5 == 0 );

    constexpr auto result6 = Compare( static_cast<Double>( -1 ), static_cast<Double>( -2 ) );
    BOOST_CHECK( result6 > 0 );
}

// --run_test=LibTests/GuidCompareTest
BOOST_AUTO_TEST_CASE( GuidCompareTest )
{
    // {555193B3-EF83-4FAB-A951-8E495D2DE506}
    constexpr Guid guid1( 0x555193b3, 0xef83, 0x4fab, 0xa9, 0x51, 0x8e, 0x49, 0x5d, 0x2d, 0xe5, 0x6 );
    // {CF68FF1D-6AD2-4C0E-828E-BAFC15E685AE}
    constexpr Guid guid2(0xcf68ff1d, 0x6ad2, 0x4c0e, 0x82, 0x8e, 0xba, 0xfc, 0x15, 0xe6, 0x85, 0xae );

    Guid guid3 = guid1;
    Guid guid4 = guid2;
    

    constexpr auto result1 = guid1.CompareTo( guid2 );
    BOOST_CHECK( result1 > 0 );

    constexpr auto result2 = guid1.CompareTo( guid1 );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = guid2.CompareTo( guid1 );
    BOOST_CHECK( result3 < 0 );

    auto result4 = Compare( guid3, guid4 );
    BOOST_CHECK( result1 > 0 );

    auto result5 = Compare( guid3, guid3 );
    BOOST_CHECK( result2 == 0 );

    auto result6 = Compare( guid4, guid2 );
    BOOST_CHECK( result3 < 0 );

}

// --run_test=LibTests/DateTimeCompareTest
BOOST_AUTO_TEST_CASE( DateTimeCompareTest )
{
    constexpr DateTime dateTime1( 1LL );
    constexpr DateTime dateTime2( 2LL );

    constexpr auto result1 = Compare( dateTime1, dateTime2 );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( dateTime1, dateTime1 );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( dateTime2, dateTime1 );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/TimeSpanCompareTest
BOOST_AUTO_TEST_CASE( TimeSpanCompareTest )
{
    constexpr TimeSpan timeSpan1( 1LL );
    constexpr TimeSpan timeSpan2( 2LL );

    constexpr auto result1 = Compare( timeSpan1, timeSpan2 );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( timeSpan1, timeSpan1 );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( timeSpan2, timeSpan1 );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/CurrencyCompareTest
BOOST_AUTO_TEST_CASE( CurrencyCompareTest )
{
    constexpr Currency currency1( 1LL );
    constexpr Currency currency2( 2LL );

    constexpr auto result1 = Compare( currency1, currency2 );
    BOOST_CHECK( result1 < 0 );

    constexpr auto result2 = Compare( currency1, currency1 );
    BOOST_CHECK( result2 == 0 );

    constexpr auto result3 = Compare( currency2, currency1 );
    BOOST_CHECK( result3 > 0 );
}

// --run_test=LibTests/SByteByteSwapTest
BOOST_AUTO_TEST_CASE( SByteByteSwapTest )
{
    using ValueType = SByte;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult = ByteSwap( valueMin );
    constexpr ValueType valueM1Result = ByteSwap( valueM1 );
    constexpr ValueType value0Result = ByteSwap( value0 );
    constexpr ValueType valueP1Result = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult = ByteSwap( valueMax );

    BOOST_CHECK( valueMinResult == valueMin );
    BOOST_CHECK( valueM1Result == valueM1 );
    BOOST_CHECK( value0Result == value0 );
    BOOST_CHECK( valueP1Result == valueP1 );
    BOOST_CHECK( valueMaxResult == valueMax );
}

// --run_test=LibTests/ByteByteSwapTest
BOOST_AUTO_TEST_CASE( ByteByteSwapTest )
{
    using ValueType = Byte;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult = ByteSwap( valueMin );
    constexpr ValueType valueM1Result = ByteSwap( valueM1 );
    constexpr ValueType value0Result = ByteSwap( value0 );
    constexpr ValueType valueP1Result = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult = ByteSwap( valueMax );

    BOOST_CHECK( valueMinResult == valueMin );
    BOOST_CHECK( valueM1Result == valueM1 );
    BOOST_CHECK( value0Result == value0 );
    BOOST_CHECK( valueP1Result == valueP1 );
    BOOST_CHECK( valueMaxResult == valueMax );
}


// --run_test=LibTests/Int16ByteSwapTest
BOOST_AUTO_TEST_CASE( Int16ByteSwapTest )
{
    using ValueType = Int16;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_ushort( valueMin );
    ValueType valueM1Result1r = _byteswap_ushort( valueM1 );
    ValueType value0Result1r = _byteswap_ushort( value0 );
    ValueType valueP1Result1r = _byteswap_ushort( valueP1 );
    ValueType valueMaxResult1r = _byteswap_ushort( valueMax );

    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );
}

// --run_test=LibTests/UInt16ByteSwapTest
BOOST_AUTO_TEST_CASE( UInt16ByteSwapTest )
{
    using ValueType = UInt16;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_ushort( valueMin );
    ValueType valueM1Result1r = _byteswap_ushort( valueM1 );
    ValueType value0Result1r = _byteswap_ushort( value0 );
    ValueType valueP1Result1r = _byteswap_ushort( valueP1 );
    ValueType valueMaxResult1r = _byteswap_ushort( valueMax );

    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );
}

// --run_test=LibTests/Int32ByteSwapTest
BOOST_AUTO_TEST_CASE( Int32ByteSwapTest )
{
    using ValueType = Int32;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_ulong( valueMin );
    ValueType valueM1Result1r = _byteswap_ulong( valueM1 );
    ValueType value0Result1r = _byteswap_ulong( value0 );
    ValueType valueP1Result1r = _byteswap_ulong( valueP1 );
    ValueType valueMaxResult1r = _byteswap_ulong( valueMax );

    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );
}

// --run_test=LibTests/UInt32ByteSwapTest
BOOST_AUTO_TEST_CASE( UInt32ByteSwapTest )
{
    using ValueType = UInt32;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_ulong( valueMin );
    ValueType valueM1Result1r = _byteswap_ulong( valueM1 );
    ValueType value0Result1r = _byteswap_ulong( value0 );
    ValueType valueP1Result1r = _byteswap_ulong( valueP1 );
    ValueType valueMaxResult1r = _byteswap_ulong( valueMax );

    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );

}

// --run_test=LibTests/Int64ByteSwapTest
BOOST_AUTO_TEST_CASE( Int64ByteSwapTest )
{
    using ValueType = Int64;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_uint64( valueMin );
    ValueType valueM1Result1r = _byteswap_uint64( valueM1 );
    ValueType value0Result1r = _byteswap_uint64( value0 );
    ValueType valueP1Result1r = _byteswap_uint64( valueP1 );
    ValueType valueMaxResult1r = _byteswap_uint64( valueMax );


    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );

}

// --run_test=LibTests/UInt64ByteSwapTest
BOOST_AUTO_TEST_CASE( UInt64ByteSwapTest )
{
    using ValueType = UInt64;
    constexpr ValueType valueMin = std::numeric_limits<ValueType>::min( );
    constexpr ValueType valueM1 = static_cast<ValueType>( -1 );
    constexpr ValueType value0 = static_cast<ValueType>( 0 );
    constexpr ValueType valueP1 = static_cast<ValueType>( 1 );
    constexpr ValueType valueMax = std::numeric_limits<ValueType>::max( );

    constexpr ValueType valueMinResult1 = ByteSwap( valueMin );
    constexpr ValueType valueM1Result1 = ByteSwap( valueM1 );
    constexpr ValueType value0Result1 = ByteSwap( value0 );
    constexpr ValueType valueP1Result1 = ByteSwap( valueP1 );
    constexpr ValueType valueMaxResult1 = ByteSwap( valueMax );

    ValueType valueMinResult1r = _byteswap_uint64( valueMin );
    ValueType valueM1Result1r = _byteswap_uint64( valueM1 );
    ValueType value0Result1r = _byteswap_uint64( value0 );
    ValueType valueP1Result1r = _byteswap_uint64( valueP1 );
    ValueType valueMaxResult1r = _byteswap_uint64( valueMax );

    constexpr ValueType valueMinResult2 = ByteSwap( valueMinResult1 );
    constexpr ValueType valueM1Result2 = ByteSwap( valueM1Result1 );
    constexpr ValueType value0Result2 = ByteSwap( value0Result1 );
    constexpr ValueType valueP1Result2 = ByteSwap( valueP1Result1 );
    constexpr ValueType valueMaxResult2 = ByteSwap( valueMaxResult1 );

    BOOST_CHECK( valueMinResult2 == valueMin );
    BOOST_CHECK( valueM1Result2 == valueM1 );
    BOOST_CHECK( value0Result2 == value0 );
    BOOST_CHECK( valueP1Result2 == valueP1 );
    BOOST_CHECK( valueMaxResult2 == valueMax );

    BOOST_CHECK( valueMinResult1 == valueMinResult1r );
    BOOST_CHECK( valueM1Result1 == valueM1Result1r );
    BOOST_CHECK( value0Result1 == value0Result1r );
    BOOST_CHECK( valueP1Result1 == valueP1Result1r );
    BOOST_CHECK( valueMaxResult1 == valueMaxResult1r );
}

// --run_test=LibTests/ByteSwapAndNetworkByteorderTest
BOOST_AUTO_TEST_CASE( ByteSwapAndNetworkByteorderTest )
{
    UInt32 initialValue = 0x04030201;
    UInt32 expectedValue = 0x01020304;
    auto htonlResult = htonl( initialValue );
    BOOST_CHECK( htonlResult == expectedValue );
    auto byteSwapUInt32Result = ByteSwap<UInt32>( initialValue );
    BOOST_CHECK( byteSwapUInt32Result == expectedValue );
    BOOST_CHECK( htonlResult == byteSwapUInt32Result );
}


// --run_test=LibTests/SignMaskTest
BOOST_AUTO_TEST_CASE( SignMaskTest )
{
    constexpr SByte signMaskSByte = SignMask<SByte>;
    constexpr SByte valueMaskSByte = ValueMask<SByte>;
    constexpr SByte expectedSignMaskSByte = static_cast<SByte>( 0x80 );
    constexpr SByte expectedValueMaskSByte = static_cast<SByte>( 0x7F );

    BOOST_CHECK( signMaskSByte == expectedSignMaskSByte );
    BOOST_CHECK( valueMaskSByte == expectedValueMaskSByte );

    constexpr Byte signMaskByte = SignMask<Byte>;
    constexpr Byte valueMaskByte = ValueMask<Byte>;
    constexpr Byte expectedSignMaskByte = static_cast<Byte>( 0x80 );
    constexpr Byte expectedValueMaskByte = static_cast<Byte>( 0x7F );

    BOOST_CHECK( signMaskByte == expectedSignMaskByte );
    BOOST_CHECK( valueMaskByte == expectedValueMaskByte );

    constexpr Int16 signMaskInt16 = SignMask<Int16>;
    constexpr Int16 valueMaskInt16 = ValueMask<Int16>;
    constexpr Int16 expectedSignMaskInt16 = static_cast<Int16>( 0x8000 );
    constexpr Int16 expectedValueMaskInt16 = static_cast<Int16>( 0x7FFF );

    BOOST_CHECK( signMaskInt16 == expectedSignMaskInt16 );
    BOOST_CHECK( valueMaskInt16 == expectedValueMaskInt16 );

    constexpr UInt16 signMaskUInt16 = SignMask<UInt16>;
    constexpr UInt16 valueMaskUInt16 = ValueMask<UInt16>;
    constexpr UInt16 expectedSignMaskUInt16 = static_cast<UInt16>( 0x8000 );
    constexpr UInt16 expectedValueMaskUInt16 = static_cast<UInt16>( 0x7FFF );

    BOOST_CHECK( signMaskUInt16 == expectedSignMaskUInt16 );
    BOOST_CHECK( valueMaskUInt16 == expectedValueMaskUInt16 );

    constexpr Int32 signMaskInt32 = SignMask<Int32>;
    constexpr Int32 valueMaskInt32 = ValueMask<Int32>;
    constexpr Int32 expectedSignMaskInt32 = static_cast<Int32>( 0x80000000 );
    constexpr Int32 expectedValueMaskInt32 = static_cast<Int32>( 0x7FFFFFFF );

    BOOST_CHECK( signMaskInt32 == expectedSignMaskInt32 );
    BOOST_CHECK( valueMaskInt32 == expectedValueMaskInt32 );

    constexpr UInt32 signMaskUInt32 = SignMask<UInt32>;
    constexpr UInt32 valueMaskUInt32 = ValueMask<UInt32>;
    constexpr UInt32 expectedSignMaskUInt32 = static_cast<UInt32>( 0x80000000 );
    constexpr UInt32 expectedValueMaskUInt32 = static_cast<UInt32>( 0x7FFFFFFF );

    BOOST_CHECK( signMaskUInt32 == expectedSignMaskUInt32 );
    BOOST_CHECK( valueMaskUInt32 == expectedValueMaskUInt32 );

    constexpr Int64 signMaskInt64 = SignMask<Int64>;
    constexpr Int64 valueMaskInt64 = ValueMask<Int64>;
    constexpr Int64 expectedSignMaskInt64 = static_cast<Int64>( 0x8000000000000000ULL );
    constexpr Int64 expectedValueMaskInt64 = static_cast<Int64>( 0x7FFFFFFFFFFFFFFFULL );

    BOOST_CHECK( signMaskInt64 == expectedSignMaskInt64 );
    BOOST_CHECK( valueMaskInt64 == expectedValueMaskInt64 );

    constexpr UInt64 signMaskUInt64 = SignMask<UInt64>;
    constexpr UInt64 valueMaskUInt64 = ValueMask<UInt64>;
    constexpr UInt64 expectedSignMaskUInt64 = static_cast<UInt64>( 0x8000000000000000ULL );
    constexpr UInt64 expectedValueMaskUInt64 = static_cast<UInt64>( 0x7FFFFFFFFFFFFFFFULL );

    BOOST_CHECK( signMaskUInt64 == expectedSignMaskUInt64 );
    BOOST_CHECK( valueMaskUInt64 == expectedValueMaskUInt64 );

    constexpr UInt32 signMaskSingle = SignMask<float>;
    constexpr UInt32 valueMaskSingle = ValueMask<float>;
    constexpr UInt32 expectedSignMaskSingle = static_cast<UInt32>( 0x80000000 );
    constexpr UInt32 expectedValueMaskSingle = static_cast<UInt32>( 0x7FFFFFFF );

    BOOST_CHECK( signMaskSingle == expectedSignMaskSingle );
    BOOST_CHECK( valueMaskSingle == expectedValueMaskSingle );

    constexpr UInt64 signMaskDouble = SignMask<Double>;
    constexpr UInt64 valueMaskDouble = ValueMask<Double>;
    constexpr UInt64 expectedSignMaskDouble = static_cast<UInt64>( 0x8000000000000000ULL );
    constexpr UInt64 expectedValueMaskDouble = static_cast<UInt64>( 0x7FFFFFFFFFFFFFFFULL );

    BOOST_CHECK( signMaskDouble == expectedSignMaskDouble );
    BOOST_CHECK( valueMaskDouble == expectedValueMaskDouble );
}

// --run_test=LibTests/LengthOfTest1
BOOST_AUTO_TEST_CASE( LengthOfTest1 )
{
    constexpr size_t lengthOfCString = LengthOf( "Hi" );
    BOOST_CHECK( lengthOfCString == 2 );
    constexpr size_t lengthOfWideCString = LengthOf( L"Hi" );
    BOOST_CHECK( lengthOfCString == 2 );

    constexpr bool boolArray[2]{true,true};
    constexpr size_t lengthOfBoolArray = LengthOf( boolArray );
    BOOST_CHECK( lengthOfBoolArray == 2 );

    constexpr std::array<bool,2> boolArray2{ true,true };
    constexpr size_t lengthOfBoolArray2 = LengthOf( boolArray2 );
    BOOST_CHECK( lengthOfBoolArray2 == 2 );


    constexpr SByte sbyteArray[2]{'H','i'};
    constexpr size_t lengthOfSbyteArray = LengthOf( sbyteArray );
    BOOST_CHECK( lengthOfSbyteArray == 2 );

    constexpr std::array<SByte, 2> sbyteArray2{ 'H','i' };
    constexpr size_t lengthOfSbyteArray2 = LengthOf( sbyteArray2 );
    BOOST_CHECK( lengthOfSbyteArray2 == 2 );


    constexpr Byte byteArray[2]{ 'H','i' };
    constexpr size_t lengthOfByteArray = LengthOf( byteArray );
    BOOST_CHECK( lengthOfByteArray == 2 );

    constexpr std::string_view strView("Hi");
    constexpr size_t lengthOfStrView = LengthOf( strView );
    BOOST_CHECK( lengthOfStrView == 2 );


    Int16 Int16Array[2]{ 10,20 };
    constexpr size_t lengthOfInt16Array = LengthOf( Int16Array );
    BOOST_CHECK( lengthOfInt16Array == 2 );
}


// --run_test=LibTests/NextPowerOfTwoTest1
BOOST_AUTO_TEST_CASE( NextPowerOfTwoTest1 )
{
    constexpr Byte val0 = 0;
    constexpr UInt32 result0 = NextPowerOfTwo( val0 );
    BOOST_CHECK( result0 == 0 );


    constexpr Byte val1 = 1 << 0;
    constexpr UInt32 result1 = NextPowerOfTwo( val1 );
    constexpr bool result1IsPowerOfTwo = IsPowerOfTwo( result1 );
    BOOST_CHECK( result1IsPowerOfTwo );

    constexpr Byte val2 = 1 << 1;
    constexpr UInt32 result2 = NextPowerOfTwo( val2 );

    constexpr bool result2IsPowerOfTwo = IsPowerOfTwo( result2 );
    BOOST_CHECK( result2IsPowerOfTwo );

    constexpr Byte val2p1 = val2 + val1;
    constexpr UInt32 result2p1 = NextPowerOfTwo( val2p1 );

    constexpr bool result2p1IsPowerOfTwo = IsPowerOfTwo( result2p1 );
    BOOST_CHECK( result2p1IsPowerOfTwo );

    constexpr Byte val3 = 1 << 2;
    constexpr UInt32 result3 = NextPowerOfTwo( val3 );

    constexpr bool result3IsPowerOfTwo = IsPowerOfTwo( result3 );
    BOOST_CHECK( result3IsPowerOfTwo );

    constexpr Byte val3p2 = val3 + val2;
    constexpr UInt32 result3p2 = NextPowerOfTwo( val3p2 );
    constexpr bool result3p2IsPowerOfTwo = IsPowerOfTwo( result3p2 );
    BOOST_CHECK( result3p2IsPowerOfTwo );


    constexpr Byte val4 = 1 << 3;
    constexpr UInt32 result4 = NextPowerOfTwo( val4 );
    constexpr bool result4IsPowerOfTwo = IsPowerOfTwo( result4 );
    BOOST_CHECK( result4IsPowerOfTwo );
    constexpr Byte val4p3 = val4 + val3;
    constexpr UInt32 result4p3 = NextPowerOfTwo( val4p3 );
    constexpr bool result4p3IsPowerOfTwo = IsPowerOfTwo( result4p3 );
    BOOST_CHECK( result4p3IsPowerOfTwo );

    constexpr Byte val5 = 1 << 4;
    constexpr UInt32 result5 = NextPowerOfTwo( val5 );
    constexpr bool result5IsPowerOfTwo = IsPowerOfTwo( result5 );
    BOOST_CHECK( result5IsPowerOfTwo );
    constexpr Byte val5p4 = val5 + val4;
    constexpr UInt32 result5p4 = NextPowerOfTwo( val5p4 );
    constexpr bool result5p4IsPowerOfTwo = IsPowerOfTwo( result5p4 );
    BOOST_CHECK( result5p4IsPowerOfTwo );

    constexpr Byte val6 = 1 << 5;
    constexpr UInt32 result6 = NextPowerOfTwo( val6 );
    constexpr bool result6IsPowerOfTwo = IsPowerOfTwo( result6 );
    BOOST_CHECK( result6IsPowerOfTwo );

    constexpr Byte val6p5 = val6 + val5;
    constexpr UInt32 result6p4 = NextPowerOfTwo( val6p5 );
    constexpr bool result6p4IsPowerOfTwo = IsPowerOfTwo( result6p4 );
    BOOST_CHECK( result6p4IsPowerOfTwo );

    constexpr Byte val7 = 1 << 6;
    constexpr UInt32 result7 = NextPowerOfTwo( val7 );
    constexpr bool result7IsPowerOfTwo = IsPowerOfTwo( result7 );
    BOOST_CHECK( result7IsPowerOfTwo );

    constexpr Byte val7p6 = val7 + val6;
    constexpr UInt32 result7p4 = NextPowerOfTwo( val7p6 );
    constexpr bool result7p4IsPowerOfTwo = IsPowerOfTwo( result7p4 );
    BOOST_CHECK( result7p4IsPowerOfTwo );

    constexpr Byte val8 = 1 << 7;
    constexpr UInt32 result8 = NextPowerOfTwo( val8 );
    constexpr bool result8IsPowerOfTwo = IsPowerOfTwo( result8 );
    BOOST_CHECK( result8IsPowerOfTwo );

    constexpr Byte val8p7 = val8 + val7;
    constexpr UInt32 result8p4 = NextPowerOfTwo( val8p7 );
    constexpr bool result8p4IsPowerOfTwo = IsPowerOfTwo( result8p4 );
    BOOST_CHECK( result8p4IsPowerOfTwo == false );

    constexpr UInt16 val9 = 1 << 8;
    constexpr UInt32 result9 = NextPowerOfTwo( val9 );
    constexpr bool result9IsPowerOfTwo = IsPowerOfTwo( result9 );
    BOOST_CHECK( result9IsPowerOfTwo );

    constexpr UInt16 val9p8 = val9 + val8;
    constexpr UInt32 result9p8 = NextPowerOfTwo( val9p8 );
    constexpr bool result9p8IsPowerOfTwo = IsPowerOfTwo( result9p8 );
    BOOST_CHECK( result9p8IsPowerOfTwo );

    constexpr UInt16 val15 = 1 << 14;
    constexpr UInt32 result15 = NextPowerOfTwo( val15 );
    constexpr bool result15IsPowerOfTwo = IsPowerOfTwo( result15 );
    BOOST_CHECK( result15IsPowerOfTwo );

    constexpr UInt16 val15p8 = val15 + val8;
    constexpr UInt32 result15p8 = NextPowerOfTwo( val15p8 );
    constexpr bool result15p8IsPowerOfTwo = IsPowerOfTwo( result15p8 );
    BOOST_CHECK( result15p8IsPowerOfTwo );

    constexpr UInt16 val16 = 1 << 15;
    constexpr UInt32 result16 = NextPowerOfTwo( val16 );
    constexpr bool result16IsPowerOfTwo = IsPowerOfTwo( result16 );
    BOOST_CHECK( result16IsPowerOfTwo );

    constexpr UInt16 val16p8 = val16 + val8;
    constexpr UInt32 result16p8 = NextPowerOfTwo( val16p8 );
    constexpr bool result16p8IsPowerOfTwo = IsPowerOfTwo( result16p8 );
    BOOST_CHECK( result16p8IsPowerOfTwo == false );


    constexpr UInt32 val17 = 1 << 16;
    constexpr UInt64 result17 = NextPowerOfTwo( val17 );
    constexpr bool result17IsPowerOfTwo = IsPowerOfTwo( result17 );
    BOOST_CHECK( result17IsPowerOfTwo );
    constexpr UInt32 val17p8 = val17 + val8;
    constexpr UInt64 result17p8 = NextPowerOfTwo( val17p8 );
    constexpr bool result17p8IsPowerOfTwo = IsPowerOfTwo( result17p8 );
    BOOST_CHECK( result17p8IsPowerOfTwo );

    constexpr UInt32 val18 = 1U << 30U;
    constexpr UInt64 result18 = NextPowerOfTwo( val18 );
    constexpr bool result18IsPowerOfTwo = IsPowerOfTwo( result18 );
    BOOST_CHECK( result18IsPowerOfTwo );
    constexpr UInt32 val18p8 = val18 + val8;
    constexpr UInt64 result18p8 = NextPowerOfTwo( val18p8 );
    constexpr bool result18p8IsPowerOfTwo = IsPowerOfTwo( result18p8 );
    BOOST_CHECK( result18p8IsPowerOfTwo );


    constexpr UInt32 val19 = 1U << 31U;
    constexpr UInt64 result19 = NextPowerOfTwo( val19 );
    constexpr bool result19IsPowerOfTwo = IsPowerOfTwo( result19 );
    BOOST_CHECK( result19IsPowerOfTwo );
    constexpr UInt32 val19p8 = val19 + val8;
    constexpr UInt64 result19p8 = NextPowerOfTwo( val19p8 );
    constexpr bool result19p8IsPowerOfTwo = IsPowerOfTwo( result19p8 );
    BOOST_CHECK( result19p8IsPowerOfTwo == false );

    constexpr UInt64 val20 = 1ULL << 31U;
    constexpr UInt64 result20 = NextPowerOfTwo( val20 );
    constexpr bool result20IsPowerOfTwo = IsPowerOfTwo( result20 );
    BOOST_CHECK( result20IsPowerOfTwo );
    constexpr UInt64 val20p8 = val20 + val8;
    constexpr UInt64 result20p8 = NextPowerOfTwo( val20p8 );
    constexpr bool result20p8IsPowerOfTwo = IsPowerOfTwo( result20p8 );
    BOOST_CHECK( result20p8IsPowerOfTwo );

    constexpr UInt64 val21 = 1ULL << 62U;
    constexpr UInt64 result21 = NextPowerOfTwo( val21 );
    constexpr bool result21IsPowerOfTwo = IsPowerOfTwo( result21 );
    BOOST_CHECK( result21IsPowerOfTwo );
    constexpr UInt64 val21p8 = val21 + val8;
    constexpr UInt64 result21p8 = NextPowerOfTwo( val21p8 );
    constexpr bool result21p8IsPowerOfTwo = IsPowerOfTwo( result21p8 );
    BOOST_CHECK( result21p8IsPowerOfTwo );

    constexpr UInt64 val22 = 1ULL << 63U;
    constexpr UInt64 result22 = NextPowerOfTwo( val22 );
    constexpr bool result22IsPowerOfTwo = IsPowerOfTwo( result22 );
    BOOST_CHECK( result22IsPowerOfTwo );
    constexpr UInt64 val22p8 = val22 + val8;
    constexpr UInt64 result22p8 = NextPowerOfTwo( val22p8 );
    constexpr bool result22p8IsPowerOfTwo = IsPowerOfTwo( result22p8 );
    BOOST_CHECK( result22p8IsPowerOfTwo == false );

}

// --run_test=LibTests/MaskBitsTest1
BOOST_AUTO_TEST_CASE( MaskBitsTest1 )
{
    constexpr auto mask1 = CreateBitMask32( 4 );
    constexpr auto mask2 = BitMask<4>::value;
    BOOST_CHECK( mask1 == mask2 );
}

// --run_test=LibTests/ExtractBitsTest1
BOOST_AUTO_TEST_CASE( ExtractBitsTest1 )
{
    constexpr auto extracted1 = ExtractBits32( 0b1011010, 3, 2 );
    auto extracted2 = ExtractBits32( 0b0011000, 3, 2 );
    BOOST_CHECK( extracted1 == extracted2 );
}

namespace
{
    struct ConvertibleValue
    {
        int value;
    };

    class LibReferenceNode : public ReferenceCountedThreadSafe
    {
    public:
        int* destroyed_;
        ReferenceCountedPtr<LibReferenceNode> child_;

        explicit LibReferenceNode( int& destroyed ) : destroyed_( &destroyed ) { }
        ~LibReferenceNode( ) override { ++*destroyed_; }
    };
}

BOOST_AUTO_TEST_CASE( CharacterAndHexEdgeCases )
{
    for ( unsigned int i = 0; i != 256; ++i )
    {
        const char c = static_cast<char>( static_cast<unsigned char>( i ) );
        const auto input = reinterpret_cast<LPSTR>( static_cast<ULONG_PTR>( i ) );
        const char upper = static_cast<char>( reinterpret_cast<ULONG_PTR>( CharUpperA( input ) ) );
        const char lower = static_cast<char>( reinterpret_cast<ULONG_PTR>( CharLowerA( input ) ) );
        const bool matches = ToUpper( c ) == upper && ToLower( c ) == lower;
        BOOST_TEST( matches );
    }
    const bool emptySearches = MemIChr( static_cast<char*>( nullptr ), 'a', 0 ) == nullptr &&
        MemIChr( static_cast<const char*>( nullptr ), 'a', 0 ) == nullptr &&
        MemIChr( static_cast<wchar_t*>( nullptr ), L'a', 0 ) == nullptr &&
        MemIChr( static_cast<const wchar_t*>( nullptr ), L'a', 0 ) == nullptr;
    BOOST_TEST( emptySearches );
    char text[] = { 'a', '\0', 'b' };
    ToUpper( text, 3 );
    const bool converted = text[ 0 ] == 'A' && text[ 1 ] == '\0' && text[ 2 ] == 'B';
    BOOST_TEST( converted );
    ToLower( static_cast<wchar_t*>( nullptr ), 0 );
    BOOST_CHECK_THROW( ToUpper( static_cast<char*>( nullptr ), 1 ), std::invalid_argument );
    BOOST_CHECK_THROW( ToLower( text, static_cast<size_t>( MAXDWORD ) + 1 ), std::length_error );

    std::vector<Byte> bytes{ 9, 8 };
    const bool valid = HexToBinary( "00aF10", 6, bytes );
    const bool decoded = valid && bytes == std::vector<Byte>{ 0, 0xaf, 0x10 };
    BOOST_TEST( decoded );
    const auto previous = bytes;
    const bool invalid = !HexToBinary( L"12x4", 4, bytes ) && bytes == previous &&
        !HexToBinary( "1", 1, bytes ) && bytes == previous &&
        !HexToBinary( static_cast<const char*>( nullptr ), 2, bytes ) && bytes == previous;
    BOOST_TEST( invalid );
    bytes = { '4', '1', '4', '2' };
    const bool alias = HexToBinary( reinterpret_cast<const char*>( bytes.data( ) ), bytes.size( ), bytes ) &&
        bytes == std::vector<Byte>{ 0x41, 0x42 };
    BOOST_TEST( alias );
    const bool empty = HexToBinary( static_cast<const char*>( nullptr ), 0, bytes ) && bytes.empty( );
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( HashAndGuidEdgeCases )
{
    constexpr GUID first{ 1, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } };
    constexpr GUID second{ 2, 2, 3, { 4, 5, 6, 7, 8, 9, 10, 11 } };
    static_assert( Compare( first, first ) == 0 );
    static_assert( Compare( first, second ) < 0 );
    Guid guid( first );
    const bool guidComparison = Compare( guid, first ) == 0 && Compare( first, guid ) == 0 && Compare( first, second ) < 0;
    BOOST_TEST( guidComparison );
    const int integers[]{ 1, 2 };
    const int larger[]{ 1, 3 };
    const ConvertibleValue values[]{ { 1 }, { 3 } };
    const bool sequenceComparison = Compare( integers, 2, larger, 2 ) < 0 && Compare( integers, 1, integers, 2 ) < 0;
    BOOST_TEST( sequenceComparison );
    const bool convertedComparison = Compare( integers, 2, values, 2, []( ConvertibleValue value ) { return value.value; } ) < 0;
    BOOST_TEST( convertedComparison );

    std::string text( "A\0B", 3 );
    std::wstring wide( L"A\0B", 3 );
    XXH64Hasher hasher;
    hasher.Add( text );
    const bool stringHash = hasher.Digest( ) == XXH64( text.data( ), text.size( ), 0 );
    BOOST_TEST( stringHash );
    hasher.Reset( );
    hasher.Add( wide );
    const bool wideHash = hasher.Digest( ) == XXH64( wide.data( ), wide.size( ) * sizeof( wchar_t ), 0 );
    BOOST_TEST( wideHash );
    hasher.Reset( );
    hasher.Add( std::string_view( text ) );
    const bool viewHash = hasher.Digest( ) == XXH64( text.data( ), text.size( ), 0 );
    BOOST_TEST( viewHash );
    const auto before = hasher.Digest( );
    hasher.Update( nullptr, 0 );
    const bool unchanged = before == hasher.Digest( );
    BOOST_TEST( unchanged );
    BOOST_CHECK_THROW( hasher.Update( nullptr, 1 ), std::invalid_argument );
    BOOST_CHECK_THROW( hasher.Add( static_cast<const wchar_t*>( nullptr ), ( std::numeric_limits<size_t>::max )( ) ), std::length_error );
}

BOOST_AUTO_TEST_CASE( AtomicAndReferenceOwnershipEdges )
{
    volatile Byte byte = 255;
    const bool byteWrap = Atomic::Increment( &byte ) == 0 && Atomic::Decrement( &byte ) == 255;
    BOOST_TEST( byteWrap );
    volatile SByte signedByte = 127;
    const bool signedWrap = Atomic::Increment( &signedByte ) == -128 && Atomic::Decrement( &signedByte ) == 127;
    BOOST_TEST( signedWrap );
    volatile UInt32 word = 0;
    const bool wordCounter = Atomic::Increment( &word ) == 1 && Atomic::Decrement( &word ) == 0;
    BOOST_TEST( wordCounter );
    AtomicReferenceCount<Int32> signedCount( ( std::numeric_limits<Int32>::max )( ) );
    const bool signedCountWrap = signedCount.Increment( ) == ( std::numeric_limits<Int32>::min )( ) &&
        signedCount.Decrement( ) == ( std::numeric_limits<Int32>::max )( );
    BOOST_TEST( signedCountWrap );
    AtomicReferenceCount<UInt32> count( 1 );
    std::vector<std::thread> threads;
    for ( int i = 0; i < 4; ++i )
    {
        threads.emplace_back( [&count]( ) { for ( int j = 0; j < 10000; ++j ) { count.Increment( ); count.Decrement( ); } } );
    }
    for ( auto& thread : threads ) thread.join( );
    const bool countIsOne = count.IsOne( );
    BOOST_TEST( countIsOne );

    std::unique_ptr<int> nullPointer;
    const bool unwrappedNull = UnwrapPointer( nullPointer ) == nullptr;
    BOOST_TEST( unwrappedNull );
    int target = 42;
    using FancyPointer = boost::interprocess::offset_ptr<int>;
    auto fancyNull = WrapPointer<FancyPointer>( nullptr );
    auto fancyValue = WrapPointer<FancyPointer>( &target );
    const bool fancyPointers = UnwrapPointer( fancyNull ) == nullptr && UnwrapPointer( fancyValue ) == &target;
    BOOST_TEST( fancyPointers );
    int destroyed = 0;
    {
        auto owner = MakeReferenceCounted<LibReferenceNode>( destroyed );
        owner->child_ = MakeReferenceCounted<LibReferenceNode>( destroyed );
        owner = owner->child_;
        const bool copySafe = destroyed == 1 && owner && owner->HasOneRef( );
        BOOST_TEST( copySafe );
    }
    const bool copyDestroyed = destroyed == 2;
    BOOST_TEST( copyDestroyed );
    destroyed = 0;
    {
        auto owner = MakeReferenceCounted<LibReferenceNode>( destroyed );
        owner->child_ = MakeReferenceCounted<LibReferenceNode>( destroyed );
        owner = std::move( owner->child_ );
        const bool moveSafe = destroyed == 1 && owner && owner->HasOneRef( );
        BOOST_TEST( moveSafe );
    }
    const bool moveDestroyed = destroyed == 2;
    BOOST_TEST( moveDestroyed );
}

BOOST_AUTO_TEST_SUITE_END( )

