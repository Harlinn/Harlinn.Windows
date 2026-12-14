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
#include <HCCCRC.h>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( CRCTests )

BOOST_AUTO_TEST_CASE( Crc32StandardVectorTest )
{
    constexpr const uint8_t input[] = "123456789";
    const uint32_t result = crc32( input, sizeof( input ) - 1 );
    const bool matchesCheckVector = result == 0xcbf43926u;
    BOOST_TEST( matchesCheckVector );
}

BOOST_AUTO_TEST_CASE( Crc32EmptyAndChainingTest )
{
    const uint32_t emptyResult = crc32( nullptr, 0 );
    BOOST_TEST( emptyResult == 0u );

    constexpr const uint8_t first[] = "1234";
    constexpr const uint8_t second[] = "56789";
    const uint32_t combined = crc32( second, sizeof( second ) - 1, crc32( first, sizeof( first ) - 1 ) );
    const uint32_t whole = crc32( reinterpret_cast<const uint8_t*>( "123456789" ), 9 );
    const bool chainingMatches = combined == whole;
    BOOST_TEST( chainingMatches );
}

BOOST_AUTO_TEST_CASE( Crc32NullBufferTest )
{
    BOOST_CHECK_THROW( crc32( nullptr, 1 ), ArgumentNullException );
}

BOOST_AUTO_TEST_CASE( Crc32CStandardVectorTest )
{
    constexpr const uint8_t input[] = "123456789";
    const uint32_t softwareResult = crc32c_sw( input, sizeof( input ) - 1 );
    const uint32_t selectedResult = crc32c( input, sizeof( input ) - 1 );

    const bool softwareMatchesCheckVector = softwareResult == 0xe3069283u;
    const bool selectedMatchesCheckVector = selectedResult == 0xe3069283u;
    BOOST_TEST( softwareMatchesCheckVector );
    BOOST_TEST( selectedMatchesCheckVector );
}

BOOST_AUTO_TEST_CASE( Crc32CEmptyAndChainingTest )
{
    constexpr const uint8_t first[] = "1234";
    constexpr const uint8_t second[] = "56789";
    const uint32_t combined = crc32c( second, sizeof( second ) - 1, crc32c( first, sizeof( first ) - 1 ) );
    const uint32_t whole = crc32c( reinterpret_cast<const uint8_t*>( "123456789" ), 9 );
    const bool chainingMatches = combined == whole;
    BOOST_TEST( chainingMatches );
}

BOOST_AUTO_TEST_CASE( Crc32CNullBufferTest )
{
    BOOST_CHECK_THROW( crc32c( nullptr, 1 ), ArgumentNullException );
    BOOST_CHECK_THROW( crc32c_sw( nullptr, 1 ), ArgumentNullException );
    BOOST_CHECK_THROW( crc32c_hw( nullptr, 1 ), ArgumentNullException );
}

BOOST_AUTO_TEST_CASE( Crc24QEmptyAndNullTest )
{
    const uint32_t emptyResult = crc24q( nullptr, 0 );
    BOOST_TEST( emptyResult == 0u );
    BOOST_CHECK_THROW( crc24q( nullptr, 1 ), ArgumentNullException );
}

BOOST_AUTO_TEST_SUITE_END()
