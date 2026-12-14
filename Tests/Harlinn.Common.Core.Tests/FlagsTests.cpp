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
#include <HCCFlags.h>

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

BOOST_FIXTURE_TEST_SUITE( FlagsTests, LocalFixture )

// --run_test=FlagsTests/EseColumnTypeToWideStringTest
BOOST_AUTO_TEST_CASE( EseColumnTypeToWideStringTest )
{
    WideString expected( L"DateTime" );
    auto str1 = ToWideString( Ese::ColumnType::DateTime );
    auto str2 = Format(L"{}", Ese::ColumnType::DateTime );
    bool equals = str1 == expected;
    BOOST_CHECK( equals );
    equals = str2 == expected;
    BOOST_CHECK( equals );
}

// --run_test=FlagsTests/TryParseEseColumnTypeTest
BOOST_AUTO_TEST_CASE( TryParseEseColumnTypeTest )
{
    WideString str( L" DateTime " );
    auto expected = Ese::ColumnType::DateTime;
    Ese::ColumnType value{};
    auto succeeded = TryParse( str, value );
    BOOST_CHECK( succeeded );
    bool equals = value == expected;
    BOOST_CHECK( equals );
}

// --run_test=FlagsTests/EseColumnFlagsToWideStringTest
BOOST_AUTO_TEST_CASE( EseColumnFlagsToWideStringTest )
{
    WideString expected( L"Fixed|NotNULL" );
    auto str1 = ToWideString( Ese::ColumnFlags::Fixed | Ese::ColumnFlags::NotNULL );
    auto str2 = Format( L"{}", Ese::ColumnFlags::Fixed | Ese::ColumnFlags::NotNULL );
    bool equals = str1 == expected;
    BOOST_CHECK( equals );
    equals = str2 == expected;
    BOOST_CHECK( equals );
}

// --run_test=FlagsTests/TryParseEseColumnFlagsTest
BOOST_AUTO_TEST_CASE( TryParseEseColumnFlagsTest )
{
    WideString str( L" NotNULL | Fixed ");
    auto expected = Ese::ColumnFlags::Fixed | Ese::ColumnFlags::NotNULL;
    Ese::ColumnFlags value{};
    auto succeeded = TryParse( str, value );
    BOOST_CHECK( succeeded );
    bool equals = value == expected;
    BOOST_CHECK( equals );
}

BOOST_AUTO_TEST_CASE( CompositeMasksAndUnknownBitsTest )
{
    Flags<unsigned int> flags;
    flags.Add( WideString( L"None" ), 0 );
    flags.Add( WideString( L"AB" ), 3 );
    flags.Add( WideString( L"A" ), 1 );
    flags.Add( WideString( L"B" ), 2 );
    flags.Add( WideString( L"C" ), 4 );

    const bool single = flags.ToString( 1 ) == L"A";
    const bool combined = flags.ToString( 5 ) == L"A|C";
    const bool composite = flags.ToString( 7 ) == L"AB|C";
    const bool zero = flags.ToString( 0 ) == L"None";
    BOOST_TEST( single );
    BOOST_TEST( combined );
    BOOST_TEST( composite );
    BOOST_TEST( zero );

    WideString result( L"unchanged" );
    const bool found = flags.TryToString( 9, result );
    const bool unchanged = result == L"unchanged";
    const bool fallback = flags.ToString( 9, WideString( L"fallback" ) ) == L"fallback";
    BOOST_TEST( !found );
    BOOST_TEST( unchanged );
    BOOST_TEST( fallback );
    BOOST_CHECK_THROW( flags.ToString( 9 ), ArgumentException );
    unsigned int parsed = 0;
    const bool parsedOk = flags.TryParse( flags.ToString( 7 ), parsed );
    const bool roundTrip = parsed == 7;
    BOOST_TEST( parsedOk );
    BOOST_TEST( roundTrip );

    Flags<unsigned int> overlapping;
    overlapping.Add( WideString( L"AB" ), 3 );
    overlapping.Add( WideString( L"BC" ), 6 );
    const bool overlappingText = overlapping.ToString( 7 ) == L"AB|BC";
    const bool partialRejected = !overlapping.TryToString( 1, result );
    BOOST_TEST( overlappingText );
    BOOST_TEST( partialRejected );
}

BOOST_AUTO_TEST_CASE( StandardStringAndIntegralTest )
{
    Flags<int, std::string> flags( ',' );
    flags.Add( std::string( "None" ), 0 );
    flags.Add( std::string( "One" ), 1 );
    flags.Add( std::string( "Two" ), 2 );
    std::string result( "old" );
    const bool formatted = flags.TryToString( 3, result );
    const bool textCorrect = result == "One,Two";
    BOOST_TEST( formatted );
    BOOST_TEST( textCorrect );
    int value = 99;
    const bool parsed = flags.TryParse( std::string( " One,,Two " ), value );
    const bool valueCorrect = value == 3;
    BOOST_TEST( parsed );
    BOOST_TEST( valueCorrect );
    const bool rejected = flags.TryParse( std::string( "One,Unknown" ), value );
    const bool unchanged = value == 3;
    BOOST_TEST( !rejected );
    BOOST_TEST( unchanged );

    Enum<int, std::string> enumeration;
    enumeration.Add( std::string( "One" ), 1 );
    const bool enumFormatted = enumeration.TryToString( 1, result );
    const bool enumTextCorrect = result == "One";
    const bool enumRejected = enumeration.TryToString( 2, result );
    const bool enumUnchanged = result == "One";
    BOOST_TEST( enumFormatted );
    BOOST_TEST( enumTextCorrect );
    BOOST_TEST( !enumRejected );
    BOOST_TEST( enumUnchanged );
    const bool enumParsed = enumeration.TryParse( std::string( " One " ), value );
    const bool enumValueCorrect = value == 1;
    BOOST_TEST( enumParsed );
    BOOST_TEST( enumValueCorrect );
}

BOOST_AUTO_TEST_CASE( EmptyAndSignedMasksTest )
{
    Flags<int> flags;
    WideString result( L"unchanged" );
    const bool empty = flags.TryToString( 0, result );
    const bool unchanged = result == L"unchanged";
    BOOST_TEST( !empty );
    BOOST_TEST( unchanged );
    BOOST_CHECK_THROW( flags.ToString( 0 ), InvalidOperationException );
    flags.Add( WideString( L"High" ), std::numeric_limits<int>::min( ) );
    flags.Add( WideString( L"Low" ), 1 );
    const int mask = std::numeric_limits<int>::min( ) | 1;
    const bool signedFormatted = flags.TryToString( mask, result );
    const bool signedText = result == L"High|Low";
    BOOST_TEST( signedFormatted );
    BOOST_TEST( signedText );
    int parsed = 0;
    const bool signedParsed = flags.TryParse( result, parsed );
    const bool signedRoundTrip = parsed == mask;
    BOOST_TEST( signedParsed );
    BOOST_TEST( signedRoundTrip );
}

BOOST_AUTO_TEST_SUITE_END( )