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

#include <HOCI.h>
#include <HCCIO.h>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>
#include <OCITestFixture.h>

using namespace Harlinn::Common;
using namespace Harlinn::OCI;
using namespace Harlinn;

BOOST_AUTO_TEST_SUITE( FixtureConfigurationTests )

BOOST_AUTO_TEST_CASE( OracleExceptionPreservesDiagnostics )
{
    constexpr Int32 expectedErrorCode = 942;
    const Core::WideString expectedMessage( L"table or view does not exist" );
    const OracleException exception( expectedErrorCode, expectedMessage );
    const bool errorCodePreserved = exception.code( ).value( ) == expectedErrorCode;
    const bool categoryPreserved = &exception.code( ).category( ) == &OracleErrorCategory( );
    const bool messagePreserved = std::string_view( exception.what( ) ).find( "table or view does not exist" ) != std::string_view::npos;
    BOOST_TEST( errorCodePreserved );
    BOOST_TEST( categoryPreserved );
    BOOST_TEST( messagePreserved );
}

BOOST_AUTO_TEST_CASE( LoadsAndValidatesOracleConfiguration )
{
    wchar_t temporaryDirectory[MAX_PATH + 1] = {};
    wchar_t temporaryFile[MAX_PATH + 1] = {};
    BOOST_REQUIRE( GetTempPathW( MAX_PATH, temporaryDirectory ) );
    BOOST_REQUIRE( GetTempFileNameW( temporaryDirectory, L"oci", 0, temporaryFile ) );
    struct FileCleanup
    {
        const wchar_t* path;
        ~FileCleanup( ) { DeleteFileW( path ); }
    } cleanup{ temporaryFile };
    const std::wstring standardPath( temporaryFile );
    const Core::WideString path( standardPath.data( ), standardPath.size( ) );
    Core::IO::File::WriteAllText( path, Core::AnsiString( "<settings><group><Oracle Username=\"caf\xC3\xA9\" Password=\"p&amp;q\" Alias=\"local\"/></group></settings>" ) );
    LocalFixture fixture( path );
    BOOST_CHECK( fixture.Username == L"caf\u00e9" );
    BOOST_CHECK( fixture.Password == L"p&q" );
    BOOST_CHECK( fixture.Alias == L"local" );
    Core::IO::File::WriteAllText( path, Core::AnsiString( "<settings><Oracle Username=\"u\" Password=\"p\"/></settings>" ) );
    BOOST_CHECK_THROW( LocalFixture{ path }, std::invalid_argument );
    Core::IO::File::WriteAllText( path, Core::AnsiString( "<settings/>" ) );
    BOOST_CHECK_THROW( LocalFixture{ path }, std::invalid_argument );
    Core::IO::File::WriteAllText( path, Core::AnsiString( "<settings></bad>" ) );
    BOOST_CHECK_THROW( LocalFixture{ path }, Core::RapidXml::rapidxml::parse_error );
    const std::wstring missingPath = standardPath + L".missing";
    const Core::WideString missing( missingPath.data( ), missingPath.size( ) );
    BOOST_CHECK_THROW( LocalFixture{ missing }, std::system_error );
}

BOOST_AUTO_TEST_SUITE_END( )

BOOST_FIXTURE_TEST_SUITE( EnvironmentTests, LocalFixture )

// --run_test=EnvironmentTests/ConstructorTest1
BOOST_AUTO_TEST_CASE( ConstructorTest1 )
{
    OCI::Environment environment;
    BOOST_CHECK( environment.Handle( ) == nullptr );
}

// --run_test=EnvironmentTests/ConstructorTest2
BOOST_AUTO_TEST_CASE( ConstructorTest2 )
{
    OCI::EnvironmentOptions options;
    OCI::Environment environment( options );
    BOOST_CHECK( environment.Handle( ) != nullptr );
}



BOOST_AUTO_TEST_SUITE_END( )