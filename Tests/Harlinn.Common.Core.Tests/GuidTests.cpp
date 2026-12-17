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
#include <unordered_set>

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

BOOST_FIXTURE_TEST_SUITE( GuidTests, LocalFixture )

// --run_test=GuidTests/ConstructorTest1
BOOST_AUTO_TEST_CASE( ConstructorTest1 )
{
    Guid guid;
    BOOST_CHECK( guid.empty( ) );
    BOOST_CHECK( guid ? false : true );
}

// --run_test=GuidTests/ConstructorTest2
BOOST_AUTO_TEST_CASE( ConstructorTest2 )
{
    // {8D544315-5A2F-4807-93D5-F66E5D690197}
    static const GUID expectedGuid = { 0x8d544315, 0x5a2f, 0x4807, { 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 } };
    constexpr unsigned char bytes[ ] = { 0x15, 0x43, 0x54, 0x8D, 0x2F, 0x5A, 0x07, 0x48, 0x93, 0xD5, 0xF6, 0x6E, 0x5D, 0x69, 0x01, 0x97 };
    constexpr unsigned long long uint64s[ ] = { 0x48075A2F8D544315, 0x9701695D6EF6D593 };

    Guid guid1( expectedGuid );
    BOOST_CHECK( guid1 == expectedGuid );
    BOOST_CHECK( guid1 ? true : false );

    Guid guid2( uint64s[0], uint64s[ 1 ] );
    BOOST_CHECK( guid2 == expectedGuid );

    Guid guid3( uint64s );
    BOOST_CHECK( guid3 == expectedGuid );

    Guid guid4( bytes );
    BOOST_CHECK( guid4 == expectedGuid );

    Guid guid5( { 0x15, 0x43, 0x54, 0x8D, 0x2F, 0x5A, 0x07, 0x48, 0x93, 0xD5, 0xF6, 0x6E, 0x5D, 0x69, 0x01, 0x97 } );
    BOOST_CHECK( guid5 == expectedGuid );

    Guid guid6( 0x15, 0x43, 0x54, 0x8D, 0x2F, 0x5A, 0x07, 0x48, 0x93, 0xD5, 0xF6, 0x6E, 0x5D, 0x69, 0x01, 0x97);
    BOOST_CHECK( guid6 == expectedGuid );

}

// --run_test=GuidTests/ConstructorTest3
BOOST_AUTO_TEST_CASE( ConstructorTest3 )
{
    // {8D544315-5A2F-4807-93D5-F66E5D690197}
    static const GUID expectedGuid = { 0x8d544315, 0x5a2f, 0x4807, { 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 } };

    Guid guid( L"{8D544315-5A2F-4807-93D5-F66E5D690197}" );
    BOOST_CHECK( guid == expectedGuid );
}

// --run_test=GuidTests/ConstructorTest4
BOOST_AUTO_TEST_CASE( ConstructorTest4 )
{
    // {8D544315-5A2F-4807-93D5-F66E5D690197}
    static const GUID expectedGuid = { 0x8d544315, 0x5a2f, 0x4807, { 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 } };

    Guid guid( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    BOOST_CHECK( guid == expectedGuid );
}

// --run_test=GuidTests/ToStringTest1
BOOST_AUTO_TEST_CASE( ToStringTest1 )
{
    // {8D544315-5A2F-4807-93D5-F66E5D690197}
    static const GUID expectedGuid = { 0x8d544315, 0x5a2f, 0x4807, { 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 } };

    Guid guid( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    BOOST_CHECK( guid == expectedGuid );
    auto str = guid.ToWideString( );
    BOOST_CHECK( str == L"{8D544315-5A2F-4807-93D5-F66E5D690197}" );

}

// --run_test=GuidTests/EqTest1
BOOST_AUTO_TEST_CASE( EqTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid1a == guid1b );
    BOOST_CHECK( (guid1a == guid2a) == false );
}

// --run_test=GuidTests/NotEqTest1
BOOST_AUTO_TEST_CASE( NotEqTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid1a != guid2a );
    BOOST_CHECK( ( guid1a != guid1b ) == false );
}

// --run_test=GuidTests/LtTest1
BOOST_AUTO_TEST_CASE( LtTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid1a < guid2a );
    BOOST_CHECK( ( guid1a < guid1b ) == false );
}

// --run_test=GuidTests/LtEqTest1
BOOST_AUTO_TEST_CASE( LtEqTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid1a < guid2a );
    BOOST_CHECK( guid1a <= guid1b );
}


// --run_test=GuidTests/GtTest1
BOOST_AUTO_TEST_CASE( GtTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid2a > guid1a );
    BOOST_CHECK( ( guid1a > guid1b ) == false );
}

// --run_test=GuidTests/GtEqTest1
BOOST_AUTO_TEST_CASE( GtEqTest1 )
{
    Guid guid1a( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid1b( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x1, 0x97 );
    Guid guid2a( 0xa46d5eb1, 0x7606, 0x4418, 0x90, 0x68, 0xf8, 0x36, 0x98, 0x28, 0xe6, 0xc9 );

    BOOST_CHECK( guid2a >= guid1a );
    BOOST_CHECK( guid1a >= guid1b );
}

namespace
{
    constexpr Guid ConstZero;
    constexpr Guid ConstLow( 0x80, 0 );
    constexpr Guid ConstHigh( 0xff, 0 );
    static_assert( ConstZero.empty( ) && !static_cast<bool>( ConstZero ) );
    static_assert( ConstLow < ConstHigh && ConstHigh > ConstLow );
    static_assert( ConstLow <= ConstLow && ConstLow >= ConstLow && ConstLow == ConstLow );
    static_assert( ConstLow != ConstHigh && ConstLow.CompareTo( ConstHigh ) < 0 );
    static_assert( ConstLow.ToArray( )[0] == 0x80 );
    constexpr auto ConstRfc = ConstLow.ToRfc4122Bytes( );
    static_assert( Guid::FromRfc4122Bytes( ConstRfc ) == ConstLow );
    static_assert( Guid( 7, MAXUINT64 ).Next( ).Lo( ) == 8 );
    static_assert( Guid( MAXUINT64, MAXUINT64 ).Next( ).empty( ) );
}

BOOST_AUTO_TEST_CASE( ParseBoundedAndInvalidInputs )
{
    const Guid expected( 0x8d544315, 0x5a2f, 0x4807, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x01, 0x97 );
    Guid result;
    BOOST_CHECK( Guid::TryParse( "{8d544315-5a2f-4807-93d5-f66e5d690197}", result ) );
    BOOST_CHECK( result == expected );
    BOOST_CHECK( Guid::TryParse( L"8D544315-5A2F-4807-93D5-F66E5D690197", result ) );
    BOOST_CHECK( result == expected );
    BOOST_CHECK( Guid::IsGuid( L"8D544315-5A2F-4807-93D5-F66E5D690197" ) );
    const std::string buffer = "x8D544315-5A2F-4807-93D5-F66E5D690197y";
    BOOST_CHECK( Guid::Parse( std::string_view( buffer.data( ) + 1, 36 ) ) == expected );
    const std::wstring wideBuffer = L"x{8D544315-5A2F-4807-93D5-F66E5D690197}y";
    BOOST_CHECK( Guid::Parse( std::wstring_view( wideBuffer.data( ) + 1, 38 ) ) == expected );
    BOOST_CHECK( Guid::TryParse( buffer.substr( 1, 36 ), result ) );
    BOOST_CHECK( result == expected );
    BOOST_CHECK( Guid::TryParse( wideBuffer.substr( 1, 38 ), result ) );
    BOOST_CHECK( result == expected );
    const std::string withNul( "{8D544315-5A2F-4807-93D5-F66E5D690197}\0junk", 43 );
    BOOST_CHECK_THROW( Guid::Parse( withNul ), std::invalid_argument );
    BOOST_CHECK( !Guid::TryParse( std::string_view( withNul ), result ) );
    BOOST_CHECK( result.empty( ) );
    BOOST_CHECK( !Guid::TryParse( withNul, result ) );
    const AnsiString ansiWithNul( withNul.data( ), withNul.size( ) );
    BOOST_CHECK( !Guid::TryParse( ansiWithNul, result ) );
    const wchar_t wideWithNul[] = L"{8D544315-5A2F-4807-93D5-F66E5D690197}\0junk";
    const WideString ownedWideWithNul( wideWithNul, std::size( wideWithNul ) - 1 );
    BOOST_CHECK( !Guid::TryParse( ownedWideWithNul, result ) );
    BOOST_CHECK( !Guid::IsGuid( ownedWideWithNul ) );
    BOOST_CHECK_THROW( static_cast<void>( Guid{ ownedWideWithNul } ), std::invalid_argument );
    result = expected;
    BOOST_CHECK( !Guid::TryParse( static_cast<const wchar_t*>( nullptr ), result ) );
    BOOST_CHECK( result.empty( ) );
    BOOST_CHECK( !Guid::TryParse( static_cast<const char*>( nullptr ), result ) );
    BOOST_CHECK_THROW( Guid( static_cast<const wchar_t*>( nullptr ) ), std::invalid_argument );
    const char* invalid[] = { "", "{8D544315-5A2F-4807-93D5-F66E5D690197", "8D544315-5A2F-4807-93D5-F66E5D69019G", "8D544315_5A2F-4807-93D5-F66E5D690197", "{8D544315-5A2F-4807-93D5-F66E5D690197}x" };
    for ( const auto text : invalid )
    {
        result = expected;
        BOOST_CHECK( !Guid::TryParse( text, result ) );
        BOOST_CHECK( result.empty( ) );
        BOOST_CHECK_THROW( Guid::Parse( text ), std::invalid_argument );
    }
}

BOOST_AUTO_TEST_CASE( ByteOrderAndNext )
{
    const Guid expected( L"{8D544315-5A2F-4807-93D5-F66E5D690197}" );
    const Guid::Bytes rfc{ 0x8d, 0x54, 0x43, 0x15, 0x5a, 0x2f, 0x48, 0x07, 0x93, 0xd5, 0xf6, 0x6e, 0x5d, 0x69, 0x01, 0x97 };
    BOOST_CHECK( expected.ToRfc4122Bytes( ) == rfc );
    BOOST_CHECK( Guid::FromRfc4122Bytes( rfc ) == expected );
    BOOST_CHECK( expected.ToArray( )[0] == 0x15 );
    BOOST_CHECK( Guid( expected.ToArray( ) ) == expected );
    BOOST_CHECK( Guid( 7, 9 ).Next( ) == Guid( 7, 10 ) );
    BOOST_CHECK( Guid( 7, MAXUINT64 ).Next( ) == Guid( 8, 0 ) );
    BOOST_CHECK( Guid( MAXUINT64, MAXUINT64 ).Next( ).empty( ) );
    BOOST_CHECK( Guid::Parse( expected.ToAnsiString( ) ) == expected );
    BOOST_CHECK( Guid::Parse( expected.ToWideString( ) ) == expected );
}

BOOST_AUTO_TEST_CASE( HashUsesBothWords )
{
    std::unordered_set<size_t> hashes;
    Guid value( 123, 0 );
    const std::hash<Guid> hasher;
    for ( size_t i = 0; i < 1024; ++i )
    {
        hashes.insert( hasher( value ) );
        value = value.Next( );
    }
    BOOST_CHECK_GE( hashes.size( ), 1000u );
    BOOST_CHECK_NE( hasher( Guid( 123, 456 ) ), hasher( Guid( 124, 456 ) ) );
    BOOST_CHECK_EQUAL( hasher( Guid( 123, 456 ) ), hasher( Guid( 123, 456 ) ) );
}

BOOST_AUTO_TEST_CASE( CompareAllBytePositions )
{
    for ( size_t i = 0; i < 16; ++i )
    {
        for ( unsigned a : { 0u, 0x7fu, 0x80u, 0xffu } )
        {
            for ( unsigned b : { 0u, 0x7fu, 0x80u, 0xffu } )
            {
                Guid::Bytes leftBytes{};
                Guid::Bytes rightBytes{};
                leftBytes[i] = static_cast<Guid::Bytes::value_type>( a );
                rightBytes[i] = static_cast<Guid::Bytes::value_type>( b );
                if ( i < 15 ) { leftBytes[i + 1] = 0xff; rightBytes[i + 1] = 0; }
                const Guid left( leftBytes ), right( rightBytes );
                const int expected = leftBytes < rightBytes ? -1 : ( rightBytes < leftBytes ? 1 : 0 );
                const GUID native = right.Value( );
                const auto boostUuid = std::bit_cast<boost::uuids::uuid>( rightBytes );
                BOOST_CHECK_EQUAL( left.CompareTo( right ), expected );
                BOOST_CHECK_EQUAL( left < right, expected < 0 );
                BOOST_CHECK_EQUAL( left <= native, expected <= 0 );
                BOOST_CHECK_EQUAL( left > boostUuid, expected > 0 );
                BOOST_CHECK_EQUAL( left >= right, expected >= 0 );
                BOOST_CHECK_EQUAL( left == native, expected == 0 );
                BOOST_CHECK_EQUAL( left != boostUuid, expected != 0 );
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END( )