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
#include <HCCXml.h>
#include <HCCIO.h>
#include <oci.h>
#pragma comment(lib, "oci.lib")

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

#include <OCITestFixture.h>

using namespace Harlinn::Common;
using namespace Harlinn::OCI;
using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( BindBufferTests )

BOOST_AUTO_TEST_CASE( CStringReplacementAndCapacity )
{
    CStringBind bind;
    bind.Assign( L"longer value" );
    bind.Assign( L"short" );
    BOOST_CHECK( bind.AsString( ) == L"short" );
    bind.Reserve( 12 );
    BOOST_CHECK( bind.AsString( ) == L"short" );
    bind.Reserve( 100 );
    BOOST_CHECK( bind.AsString( ) == L"short" );
    bind.Reserve( 1 );
    BOOST_CHECK( bind.AsString( ) == L"short" );
    bind.Assign( L"" );
    BOOST_CHECK( bind.AsString( ).empty( ) );
    BOOST_CHECK_EQUAL( bind.Indicator( ), 0 );
    BOOST_CHECK_THROW( bind.Assign( static_cast<const wchar_t*>( nullptr ) ), ArgumentNullException );
    BOOST_CHECK_THROW( bind.Reserve( std::numeric_limits<size_t>::max( ) ), ArgumentOutOfRangeException );
}

BOOST_AUTO_TEST_CASE( CStringArrayValidationAndContents )
{
    CStringArrayBind bind;
    bind.Resize( 2, 2, 5 );
    bind.Assign( 0, L"hello" );
    bind.Assign( 1, L"xyz" );
    BOOST_CHECK( bind.AsString( 0 ) == L"hello" );
    BOOST_CHECK( bind.AsString( 1 ) == L"xyz" );
    bind.Assign( 0, L"a" );
    BOOST_CHECK( bind.AsString( 0 ) == L"a" );
    BOOST_CHECK_THROW( bind.Assign( 0, L"123456" ), ArgumentOutOfRangeException );
    BOOST_CHECK_THROW( bind.AsString( 2 ), ArgumentOutOfRangeException );
    BOOST_CHECK_THROW( bind.Assign( 0, static_cast<const wchar_t*>( nullptr ) ), ArgumentNullException );
    BOOST_CHECK_THROW( bind.Resize( 3, 2, 5 ), ArgumentOutOfRangeException );
    BOOST_CHECK_THROW( bind.Resize( 1, 1, std::numeric_limits<size_t>::max( ) ), ArgumentOutOfRangeException );
    BOOST_CHECK( bind.AsString( 0 ) == L"a" );
    bind.Resize( 1, 1, 0 );
    bind.Assign( 0, L"" );
    BOOST_CHECK( bind.AsString( 0 ).empty( ) );
    bind.Resize( 0, 0, 0 );
    BOOST_CHECK_THROW( bind.Data( 0 ), ArgumentOutOfRangeException );
    bind.Resize( 1, 1, 40000 );
    const WideString large( 40000, L'x' );
    bind.Assign( 0, large );
    BOOST_CHECK( bind.AsString( 0 ) == large );
}

BOOST_AUTO_TEST_CASE( StatementSwapAndRebindWithoutServer )
{
    EnvironmentOptions options;
    Harlinn::OCI::Environment environment( options );
    auto serviceContext = environment.CreateServiceContext( );
    auto error = static_cast<OCIError*>( serviceContext.Error( ).Handle( ) );
    OCIStmt* handles[2] = {};
    for ( auto& handle : handles )
    {
        BOOST_REQUIRE_EQUAL( OCIHandleAlloc( environment.Handle( ), reinterpret_cast<void**>( &handle ), OCI_HTYPE_STMT, 0, nullptr ), OCI_SUCCESS );
        constexpr wchar_t sql[] = L"SELECT :value FROM dual";
        BOOST_REQUIRE_EQUAL( OCIStmtPrepare( handle, error, reinterpret_cast<const OraText*>( sql ),
            static_cast<ub4>( ( std::size( sql ) - 1 ) * sizeof( wchar_t ) ), OCI_NTV_SYNTAX, OCI_DEFAULT ), OCI_SUCCESS );
    }
    {
        Statement first( serviceContext, handles[0], false );
        Statement second( serviceContext, handles[1], false );
        BinaryDefine largeBinary( first, 65537 );
        BinaryArrayDefine largeBinaryArray( first, 2, 65537 );
        BOOST_CHECK( !largeBinary.AsBoolean( ) );
        BOOST_CHECK( !largeBinaryArray.AsBoolean( 1 ) );
        StringBind positional( first, 1, WideString( L"initial" ) );
        StringBind named( second, WideString( L":value" ), WideString( L"named" ) );
        BOOST_CHECK( positional.AsString( ) == L"initial" );
        BOOST_CHECK( named.AsString( ) == L"named" );
        positional.Assign( WideString( ) );
        BOOST_CHECK_EQUAL( positional.Indicator( ), -1 );
        positional.Assign( WideString( L"restored" ) );
        BOOST_CHECK_EQUAL( positional.Indicator( ), 0 );
        BOOST_CHECK( positional.AsString( ) == L"restored" );
        CStringArrayBind array( first, 1, 2, 2, 5 );
        array.Assign( 1, L"hello" );
        BOOST_CHECK( array.AsString( 1 ) == L"hello" );
        auto firstBind = first.Bind<CStringBind>( 1 );
        auto secondBind = second.Bind<CStringBind>( WideString( L":value" ) );
        first.swap( second );
        BOOST_CHECK( &firstBind->Statement( ) == &second );
        BOOST_CHECK( &secondBind->Statement( ) == &first );
        wchar_t value[] = L"x";
        Int16 indicator = 0;
        BOOST_CHECK_NO_THROW( firstBind->BindByPos( 1, OraType::STR, value, sizeof( value ), &indicator ) );
        BOOST_CHECK_NO_THROW( firstBind->BindByPos( 1, OraType::STR, value, sizeof( value ), &indicator ) );
        BOOST_CHECK_NO_THROW( secondBind->BindByName( L":value", OraType::STR, value, sizeof( value ), &indicator ) );
        BOOST_CHECK_NO_THROW( secondBind->BindByName( L":value", OraType::STR, value, sizeof( value ), &indicator ) );
    }
    for ( auto handle : handles )
    {
        BOOST_CHECK_EQUAL( OCIHandleFree( handle, OCI_HTYPE_STMT ), OCI_SUCCESS );
    }
}

BOOST_AUTO_TEST_CASE( BinaryWriteAndResizeValidation )
{
    BinaryBind bind;
    const Byte bytes[] = { 1, 2, 3, 4 };
    bind.Write( bytes, sizeof( bytes ) );
    BOOST_CHECK_EQUAL( bind.Size( ), 4 );
    BOOST_CHECK_EQUAL( bind.Indicator( ), 0 );
    bind.Write( static_cast<const Byte*>( bind.Data( ) ) + 1, 3 );
    auto result = static_cast<const Byte*>( bind.Data( ) );
    BOOST_CHECK_EQUAL( result[0], 2 );
    BOOST_CHECK_EQUAL( result[1], 3 );
    BOOST_CHECK_EQUAL( result[2], 4 );
    BOOST_CHECK_THROW( bind.Write( static_cast<const void*>( nullptr ), 1 ), ArgumentNullException );
    BOOST_CHECK_THROW( bind.Resize( std::numeric_limits<size_t>::max( ) ), ArgumentOutOfRangeException );
    BOOST_CHECK_EQUAL( bind.Size( ), 3 );
    bind.Write( nullptr, 0 );
    BOOST_CHECK_EQUAL( bind.Size( ), 0 );
    BOOST_CHECK_EQUAL( bind.Indicator( ), -1 );
}

BOOST_AUTO_TEST_SUITE_END( )

BOOST_FIXTURE_TEST_SUITE( BindTests, LocalFixture )

// --run_test=BindTests/ExecuteTest1
BOOST_AUTO_TEST_CASE( ExecuteTest1 )
{

}

BOOST_AUTO_TEST_SUITE_END( )