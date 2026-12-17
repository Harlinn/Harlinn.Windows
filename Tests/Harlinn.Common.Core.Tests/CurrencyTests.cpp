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

BOOST_FIXTURE_TEST_SUITE( CurrencyTests, LocalFixture )


// --run_test=CurrencyTests/CurrencyConstructorTest
BOOST_AUTO_TEST_CASE( CurrencyConstructorTest )
{
    Currency currency1;
    BOOST_TEST( currency1.Value( ) == 0 );
    Currency currency2(2);
    BOOST_TEST( currency2.Value( ) == 20000 );
}

// --run_test=CurrencyTests/AssignTest
BOOST_AUTO_TEST_CASE( AssignTest )
{
    Currency currency1;
    BOOST_TEST( currency1.Value( ) == 0 );
    Currency currency2( 2 );
    BOOST_TEST( currency2.Value( ) == 20000 );

    currency2 = currency1;
    BOOST_TEST( currency2.Value( ) == 0 );
    currency1 = 1;
    BOOST_TEST( currency1.Value( ) == 10000 );
    currency2 = currency1;
    BOOST_TEST( currency2.Value( ) == 10000 );

    currency2 = 3.0;
    BOOST_TEST( currency2.Value( ) == 30000 );
    currency2 = 4ULL;
    BOOST_TEST( currency2.Value( ) == 40000 );
}

// --run_test=CurrencyTests/AddTest
BOOST_AUTO_TEST_CASE( AddTest )
{
    Currency currency1;
    BOOST_TEST( currency1.Value( ) == 0 );
    currency1++;
    BOOST_TEST( currency1.Value( ) == 10000 );
    currency1 = 0;
    BOOST_TEST( currency1.Value( ) == 0 );
    ++currency1;
    BOOST_TEST( currency1.Value( ) == 10000 );

    Currency currency2( 2 );
    BOOST_TEST( currency2.Value( ) == 20000 );

    Currency currency3 = currency1 + currency2;
    BOOST_TEST( currency3.Value( ) == 30000 );

    currency3 = 1 + currency2;
    BOOST_TEST( currency3.Value( ) == 30000 );

    currency3 = currency1 + 2;
    BOOST_TEST( currency3.Value( ) == 30000 );

    currency3 += currency1;
    BOOST_TEST( currency3.Value( ) == 40000 );

    currency3 += 1;
    BOOST_TEST( currency3.Value( ) == 50000 );

    currency3 += 1.0;
    BOOST_TEST( currency3.Value( ) == 60000 );
}

// --run_test=CurrencyTests/SubtractTest
BOOST_AUTO_TEST_CASE( SubtractTest )
{
    Currency currency1(1);
    BOOST_TEST( currency1.Value( ) == 10000 );
    currency1--;
    BOOST_TEST( currency1.Value( ) == 0 );
    currency1 = 1;
    BOOST_TEST( currency1.Value( ) == 10000 );
    --currency1;
    BOOST_TEST( currency1.Value( ) == 0 );

    currency1 = 1;
    Currency currency2( 2 );
    BOOST_TEST( currency2.Value( ) == 20000 );

    Currency currency3 = currency2 - currency1 ;
    BOOST_TEST( currency3.Value( ) == 10000 );

    currency3 = 1 - currency2;
    BOOST_TEST( currency3.Value( ) == -10000 );

    currency3 = currency1 - 2;
    BOOST_TEST( currency3.Value( ) == -10000 );

    currency3 -= currency1;
    BOOST_TEST( currency3.Value( ) == -20000 );

    currency3 -= 1;
    BOOST_TEST( currency3.Value( ) == -30000 );

    currency3 -= 1.0;
    BOOST_TEST( currency3.Value( ) == -40000 );
}

// --run_test=CurrencyTests/MultiplyTest
BOOST_AUTO_TEST_CASE( MultiplyTest )
{
    Currency currency1( 1 );

    Currency currency2 = 2 * currency1;
    BOOST_TEST( currency2.Value( ) == 20000 );
    currency2 = currency1 * 2;
    BOOST_TEST( currency2.Value( ) == 20000 );

    currency2 = currency1 * 0.5;
    BOOST_TEST( currency2.Value( ) == 5000 );
    currency2 *= 0.5;
    BOOST_TEST( currency2.Value( ) == 2500 );

    currency2 *= 4;
    BOOST_TEST( currency2.Value( ) == 10000 );
}

// --run_test=CurrencyTests/RangeTest
BOOST_AUTO_TEST_CASE( RangeTest )
{
    using ValueType = Currency::value_type;
    constexpr auto max = std::numeric_limits<ValueType>::max( );
    constexpr auto min = std::numeric_limits<ValueType>::lowest( );
    constexpr auto minMagnitude = static_cast<std::make_unsigned_t<ValueType>>( max ) + 1;
    static_assert( Currency( 2 ).Value( ) == 20000 );
    static_assert( ( Currency::FromValue( max ) * 1 ).Value( ) == max );
    static_assert( ( Currency::FromValue( min ) / 1 ).Value( ) == min );
    static_assert( ( Currency::FromValue( -1 ) * minMagnitude ).Value( ) == min );
    static_assert( ( Currency::FromValue( min ) / minMagnitude ).Value( ) == -1 );
    BOOST_CHECK_THROW( Currency( static_cast<double>( max ) ), std::overflow_error );
    BOOST_CHECK_THROW( static_cast<void>( Currency{ std::numeric_limits<double>::infinity( ) } ), std::overflow_error );
    BOOST_CHECK_THROW( static_cast<void>( Currency{ minMagnitude } ), std::overflow_error );

    Currency maximum = Currency::FromValue( max - 1 );
    BOOST_CHECK_THROW( ++maximum, std::overflow_error );
    const bool exactMultiply = ( Currency::FromValue( max ) * 1 ).Value( ) == max;
    const bool exactDivide = ( Currency::FromValue( min ) / 1 ).Value( ) == min;
    const bool truncates = ( Currency::FromValue( 3 ) / 2 ).Value( ) == 1;
    BOOST_TEST( exactMultiply );
    BOOST_TEST( exactDivide );
    BOOST_TEST( truncates );
    BOOST_CHECK_THROW( Currency::FromValue( max ) * 2, std::overflow_error );
    BOOST_CHECK_THROW( Currency::FromValue( min ) / -1, std::overflow_error );
    BOOST_CHECK_THROW( Currency::FromValue( max ) * 1.0, std::overflow_error );

    Currency currency( 1 );
    BOOST_CHECK_THROW( currency / 0.0, std::domain_error );
    BOOST_CHECK_THROW( currency / 0, std::domain_error );
}

// --run_test=CurrencyTests/ParseTest
BOOST_AUTO_TEST_CASE( ParseTest )
{
    Currency parsed = Currency::Parse( L"12.3456" );
    BOOST_CHECK( parsed.Value( ) == 123456 );

    Currency result;
    const bool parsedAnsi = Currency::TryParse( "12.3456", result );
    BOOST_CHECK( parsedAnsi );
    BOOST_CHECK( result == parsed );

    BOOST_CHECK_THROW( Currency::TryParse( static_cast<const wchar_t*>( nullptr ), result ), std::invalid_argument );
    BOOST_CHECK_THROW( Currency::Parse( static_cast<const char*>( nullptr ) ), std::invalid_argument );
}

// --run_test=CurrencyTests/DivisionTest
BOOST_AUTO_TEST_CASE( DivisionTest )
{
    Currency currency1( 1 );

    Currency currency2 = currency1 / 2;
    BOOST_TEST( currency2.Value( ) == 5000 );
    currency2 = currency1 / 0.5;
    BOOST_TEST( currency2.Value( ) == 20000 );

    currency2 /= 0.5;
    BOOST_TEST( currency2.Value( ) == 40000 );

    currency2 /= 4;
    BOOST_TEST( currency2.Value( ) == 10000 );


}



BOOST_AUTO_TEST_SUITE_END( )
