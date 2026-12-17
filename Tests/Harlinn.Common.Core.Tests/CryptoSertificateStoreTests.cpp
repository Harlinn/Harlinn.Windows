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
using namespace Harlinn::Common::Core::Crypto;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };
}

BOOST_FIXTURE_TEST_SUITE( CryptoSertificateStoreTests, LocalFixture )

// --run_test=CryptoSertificateStoreTests/OpenSystemStoreTest1
BOOST_AUTO_TEST_CASE( OpenSystemStoreTest1 )
{
    auto caStore = CertificateStore::OpenSystemStore( "CA" );
    BOOST_CHECK( caStore.Handle() != 0 );
}

// --run_test=CryptoSertificateStoreTests/GetSystemStoreNamesTest1
BOOST_AUTO_TEST_CASE( GetSystemStoreNamesTest1 )
{
    std::vector<WideString> systemStoreNames;
    CertificateStore::GetSystemStoreNames( CertificateStoreLocation::CurrentUser, systemStoreNames );
    BOOST_CHECK( systemStoreNames.size() != 0 );
}

// --run_test=CryptoSertificateStoreTests/GetCertificatesTest1
BOOST_AUTO_TEST_CASE( GetCertificatesTest1 )
{
    auto caStore = CertificateStore::OpenSystemStore( "CA" );
    std::vector<CertificateContext> certificates;
    caStore.GetCertificates( certificates );

    BOOST_CHECK( certificates.size() != 0 );
}

BOOST_AUTO_TEST_CASE( Base64WideStringRoundTripTest )
{
    const unsigned char input[] = { 'H', 'e', 'l', 'l', 'o' };
    WideString encoded;
    BinaryToString( input, sizeof(input), CryptStringFlags::Base64 | CryptStringFlags::NoCRLF, encoded );

    const bool encodedAsExpected = encoded == L"SGVsbG8=";
    BOOST_CHECK( encodedAsExpected );

    std::vector<unsigned char> decoded;
    StringToBinary( encoded, CryptStringFlags::Base64, decoded );
    const bool roundTripMatches = decoded.size( ) == sizeof(input ) &&
        std::equal( decoded.begin( ), decoded.end( ), input );
    BOOST_CHECK( roundTripMatches );
}

BOOST_AUTO_TEST_CASE( Base64AnsiStringRoundTripTest )
{
    const unsigned char input[] = { 'H', 'e', 'l', 'l', 'o' };
    AnsiString encoded;
    BinaryToString( input, sizeof(input), CryptStringFlags::Base64 | CryptStringFlags::NoCRLF, encoded );

    const bool encodedAsExpected = encoded == "SGVsbG8=";
    BOOST_CHECK( encodedAsExpected );

    std::vector<unsigned char> decoded;
    StringToBinary( encoded, CryptStringFlags::Base64, decoded );
    const bool roundTripMatches = decoded.size( ) == sizeof(input ) &&
        std::equal( decoded.begin( ), decoded.end( ), input );
    BOOST_CHECK( roundTripMatches );
}

BOOST_AUTO_TEST_CASE( BinaryStringNullAndEmptyInputTest )
{
    WideString encoded;
    BOOST_CHECK_THROW( BinaryToString( nullptr, 0, CryptStringFlags::Base64, encoded ), std::system_error );
    BOOST_CHECK_THROW( BinaryToString( nullptr, 1, CryptStringFlags::Base64, encoded ), std::invalid_argument );

    std::vector<unsigned char> decoded;
    BOOST_CHECK_THROW( StringToBinary( static_cast<const wchar_t*>( nullptr ), 0, CryptStringFlags::Base64, decoded ), std::system_error );
    BOOST_CHECK_THROW( StringToBinary( static_cast<const wchar_t*>( nullptr ), 1, CryptStringFlags::Base64, decoded ), std::invalid_argument );
}



BOOST_AUTO_TEST_SUITE_END( )
