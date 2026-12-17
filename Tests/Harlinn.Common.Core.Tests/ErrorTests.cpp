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
#include <HCCRegistry.h>

using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( ErrorTests )

BOOST_AUTO_TEST_CASE( FormatErrorTest )
{
    const WideString noError = FormatError( ERROR_SUCCESS );
    const AnsiString noErrorA = FormatErrorA( ERROR_SUCCESS );
    BOOST_CHECK( noError.empty( ) );
    BOOST_CHECK( noErrorA.empty( ) );

    const WideString fileNotFound = FormatError( ERROR_FILE_NOT_FOUND );
    const AnsiString fileNotFoundA = FormatErrorA( ERROR_FILE_NOT_FOUND );
    BOOST_CHECK( !fileNotFound.empty( ) );
    BOOST_CHECK( !fileNotFoundA.empty( ) );
}

BOOST_AUTO_TEST_CASE( FormatHRESULTTest )
{
    const WideString success = FormatHRESULT( S_OK );
    const bool successMessageMatches = success == L"No error";
    BOOST_CHECK( successMessageMatches );

    const WideString failure = FormatHRESULT( E_FAIL );
    const bool failureContainsCode = failure.find( L"0x80004005" ) != WideString::npos;
    BOOST_CHECK( failureContainsCode );
}

BOOST_AUTO_TEST_CASE( ThrowOSErrorTest )
{
    BOOST_CHECK_NO_THROW( ThrowOSError( ERROR_SUCCESS ) );
    BOOST_CHECK_THROW( ThrowOSError( ERROR_FILE_NOT_FOUND ), std::system_error );
}

BOOST_AUTO_TEST_CASE( NativeErrorCategoryTest )
{
    const auto hresultCode = MakeHResultErrorCode( E_ACCESSDENIED );
    const bool hresultValuePreserved = static_cast<HRESULT>( hresultCode.value( ) ) == E_ACCESSDENIED;
    const bool hresultCategoryPreserved = &hresultCode.category( ) == &HResultErrorCategory( );
    BOOST_TEST( hresultValuePreserved );
    BOOST_TEST( hresultCategoryPreserved );

    const auto win32Code = MakeWin32ErrorCode( ERROR_ACCESS_DENIED );
    const bool win32ValuePreserved = win32Code.value( ) == ERROR_ACCESS_DENIED;
    const bool win32CategoryPreserved = std::string_view( win32Code.category( ).name( ) ) == std::system_category( ).name( );
    BOOST_TEST( win32ValuePreserved );
    BOOST_TEST( win32CategoryPreserved );

    const auto winsockCode = MakeWinsockErrorCode( WSAECONNRESET );
    const bool winsockValuePreserved = winsockCode.value( ) == WSAECONNRESET;
    const bool winsockCategoryPreserved = &winsockCode.category( ) == &WinsockErrorCategory( );
    BOOST_TEST( winsockValuePreserved );
    BOOST_TEST( winsockCategoryPreserved );
}

BOOST_AUTO_TEST_CASE( HRESULTBoundaryConversionTest )
{
    bool threwSystemError = false;
    bool preservedHRESULT = false;
    try
    {
        CheckHRESULT( E_ACCESSDENIED );
    }
    catch ( const std::system_error& exception )
    {
        threwSystemError = true;
        preservedHRESULT = HRESULTFromException( exception ) == E_ACCESSDENIED;
    }
    BOOST_TEST( threwSystemError );
    BOOST_TEST( preservedHRESULT );

    HRESULT boundaryResult = S_OK;
    try
    {
        throw std::system_error( MakeHResultErrorCode( E_NOINTERFACE ) );
    }
    catch ( ... )
    {
        boundaryResult = CurrentExceptionToHRESULT( );
    }
    const bool boundaryPreservedHRESULT = boundaryResult == E_NOINTERFACE;
    BOOST_TEST( boundaryPreservedHRESULT );

    const std::system_error callerWin32Error( ERROR_ACCESS_DENIED, std::system_category( ) );
    const bool callerWin32ErrorConverted = HRESULTFromException( callerWin32Error ) == HRESULT_FROM_WIN32( ERROR_ACCESS_DENIED );
    BOOST_TEST( callerWin32ErrorConverted );
}

BOOST_AUTO_TEST_CASE( ThreadExitExceptionTest )
{
    constexpr DWORD expectedExitCode = 42;
    const ThreadExitException exception( expectedExitCode );
    const bool exitCodePreserved = exception.ExitCode( ) == expectedExitCode;
    const bool hasDiagnosticMessage = std::string_view( exception.what( ) ) == "thread exit requested";
    BOOST_TEST( exitCodePreserved );
    BOOST_TEST( hasDiagnosticMessage );
}

BOOST_AUTO_TEST_SUITE_END( )

namespace
{
    struct RegistryTestKey
    {
        std::wstring path;
        RegistryHandle key;

        RegistryTestKey( )
            : path( L"Software\\HarlinnRegistryTest_" + std::to_wstring( GetCurrentProcessId( ) ) + L"_" + std::to_wstring( GetTickCount64( ) ) )
        {
            HKEY handle = nullptr;
            DWORD disposition = 0;
            const auto rc = RegCreateKeyExW( HKEY_CURRENT_USER, path.c_str( ), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &handle, &disposition );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            if ( disposition != REG_CREATED_NEW_KEY )
            {
                RegCloseKey( handle );
                throw std::runtime_error( "Registry test key already exists" );
            }
            key = RegistryHandle( handle );
        }

        ~RegistryTestKey( )
        {
            key.Close( );
            BOOST_CHECK_EQUAL( RegDeleteTreeW( HKEY_CURRENT_USER, path.c_str( ) ), ERROR_SUCCESS );
        }
    };
}

BOOST_FIXTURE_TEST_SUITE( RegistryTests, RegistryTestKey )

BOOST_AUTO_TEST_CASE( LargeNamedValueAndMissingValue )
{
    const std::vector<char> bytes( 1024, 'x' );
    key.SetValue( L"Large", REG_BINARY, bytes.data( ), static_cast<DWORD>( bytes.size( ) ) );
    const char defaultData[] = "default";
    key.SetValue( REG_BINARY, defaultData, sizeof( defaultData ) );
    DWORD type = 0;
    std::vector<char> actual;
    BOOST_REQUIRE( key.ReadValue( L"Large", type, actual ) );
    BOOST_CHECK_EQUAL( type, REG_BINARY );
    BOOST_CHECK_EQUAL_COLLECTIONS( actual.begin( ), actual.end( ), bytes.begin( ), bytes.end( ) );
    BOOST_CHECK( !key.ReadValue( L"Missing", type, actual ) );
    BOOST_CHECK_EQUAL( type, REG_BINARY );
    BOOST_CHECK_EQUAL_COLLECTIONS( actual.begin( ), actual.end( ), bytes.begin( ), bytes.end( ) );
}

BOOST_AUTO_TEST_CASE( SixteenBitAndMalformedString )
{
    const DWORD value = 0x1234;
    key.SetValue( L"Number", REG_DWORD, &value, sizeof( value ) );
    short signedValue = 0;
    unsigned short unsignedValue = 0;
    BOOST_REQUIRE( key.ReadInt16( L"Number", signedValue ) );
    BOOST_REQUIRE( key.ReadUInt16( L"Number", unsignedValue ) );
    BOOST_CHECK_EQUAL( signedValue, 0x1234 );
    BOOST_CHECK_EQUAL( unsignedValue, 0x1234 );
    key.WriteUInt32( 0x89abcdefU );
    unsigned int defaultValue = 0;
    BOOST_REQUIRE( key.ReadUInt32( nullptr, defaultValue ) );
    BOOST_CHECK_EQUAL( defaultValue, 0x89abcdefU );
    key.WriteUInt64( 0x123456789abcdef0ULL, L"Long" );
    unsigned long long longValue = 0;
    BOOST_REQUIRE( key.ReadUInt64( L"Long", longValue ) );
    BOOST_CHECK_EQUAL( longValue, 0x123456789abcdef0ULL );
    const char invalid[] = { 'x' };
    key.SetValue( L"Invalid", REG_BINARY, invalid, sizeof( invalid ) );
    WideString text;
    BOOST_CHECK_THROW( key.ReadString( L"Invalid", text ), std::system_error );
    const char malformed[] = { 1, 2, 3 };
    key.SetValue( L"Malformed", REG_BINARY, malformed, sizeof( malformed ) );
    int number = 0;
    BOOST_CHECK_THROW( key.ReadInt32( L"Malformed", number ), std::system_error );
    key.SetValue( L"Unsupported", REG_NONE, nullptr, 0 );
    BOOST_CHECK_THROW( key.ReadInt32( L"Unsupported", number ), std::system_error );
    BOOST_REQUIRE( key.ReadString( L"Number", text ) );
    BOOST_CHECK( text == L"4660" );
}

BOOST_AUTO_TEST_CASE( KeyOperations )
{
    auto root = RegistryHandle::CurrentUser( );
    auto sameRoot = root.OpenKey( L"" );
    BOOST_CHECK( !sameRoot.OwnsHandle( ) );
    auto child = key.CreateKey( L"Child" );
    auto grandchild = child.CreateKey( L"Grandchild" );
    const DWORD number = 42;
    key.SetKeyValue( L"Child", L"Number", REG_DWORD, &number, sizeof( number ) );
    unsigned int readNumber = 0;
    BOOST_REQUIRE( child.ReadUInt32( L"Number", readNumber ) );
    BOOST_CHECK_EQUAL( readNumber, number );
    DWORD type = 0;
    DWORD size = sizeof( readNumber );
    readNumber = 0;
    BOOST_CHECK_EQUAL( key.GetValue( type, &readNumber, size, L"Child", L"Number", RRF_RT_REG_DWORD ), ERROR_SUCCESS );
    BOOST_CHECK_EQUAL( type, REG_DWORD );
    BOOST_CHECK_EQUAL( readNumber, number );
    child.SetValue( WideString( L"Name" ), WideString( L"Value" ) );
    auto destination = key.CreateKey( L"Destination" );
    child.CopyTree( destination );
    WideString value;
    BOOST_REQUIRE( destination.ReadString( L"Name", value ) );
    BOOST_CHECK( value == L"Value" );
    BOOST_CHECK( destination.KeyExists( WideString( L"Grandchild" ) ) );
    auto opened = key.OpenKey( L"Child" );
    BOOST_CHECK( opened.IsValid( ) );
    std::vector<WideString> names;
    BOOST_CHECK_EQUAL( key.EnumKeyNames( names ), ERROR_NO_MORE_ITEMS );
    BOOST_CHECK_EQUAL( names.size( ), 2U );
    grandchild.Close( );
    child.Close( );
    opened.Close( );
    key.DeleteTree( L"Child" );
    BOOST_CHECK( !key.KeyExists( WideString( L"Child" ) ) );
    RegistryHandle invalid;
    BOOST_CHECK_THROW( invalid.KeyExists( WideString( L"Child" ) ), std::system_error );
}

BOOST_AUTO_TEST_CASE( LoadMUIString )
{
    wchar_t systemDirectory[ MAX_PATH ] = {};
    const auto directoryLength = GetSystemDirectoryW( systemDirectory, MAX_PATH );
    BOOST_REQUIRE( directoryLength != 0 && directoryLength < MAX_PATH );
    const std::wstring modulePath = std::wstring( systemDirectory, directoryLength ) + L"\\shell32.dll";
    struct ResourceModule
    {
        HMODULE handle;
        ~ResourceModule( ) { if ( handle ) FreeLibrary( handle ); }
    } module{ LoadLibraryExW( modulePath.c_str( ), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE ) };
    BOOST_REQUIRE( module.handle != nullptr );
    const wchar_t* resourceText = nullptr;
    UINT resourceId = 0;
    int resourceLength = 0;
    for ( UINT id = 1; id <= 65535; ++id )
    {
        const wchar_t* text = nullptr;
        const auto length = LoadStringW( module.handle, id, reinterpret_cast<LPWSTR>( &text ), 0 );
        if ( length > 128 )
        {
            resourceId = id;
            resourceLength = length;
            resourceText = text;
            break;
        }
    }
    BOOST_REQUIRE( resourceId != 0 );
    const std::wstring expected( resourceText, resourceLength );
    const std::wstring indirect = L"@" + modulePath + L",-" + std::to_wstring( resourceId );
    key.SetValue( L"Localized", REG_SZ, indirect.c_str( ), static_cast<DWORD>( ( indirect.size( ) + 1 ) * sizeof( wchar_t ) ) );
    const auto loaded = key.LoadMUIString( L"Localized" );
    BOOST_CHECK( std::wstring( loaded.data( ), loaded.size( ) ) == expected );

    DWORD required = 0;
    const auto queryResult = key.LoadMUIString( L"Localized", nullptr, 0, &required );
    BOOST_CHECK( queryResult == ERROR_SUCCESS || queryResult == ERROR_MORE_DATA );
    BOOST_CHECK_EQUAL( required, ( expected.size( ) + 1 ) * sizeof( wchar_t ) );
    wchar_t shortBuffer[ 8 ] = {};
    DWORD reported = 0;
    BOOST_CHECK_EQUAL( key.LoadMUIString( L"Localized", shortBuffer, sizeof( shortBuffer ), &reported ), ERROR_MORE_DATA );
    BOOST_CHECK_EQUAL( reported, required );
    BOOST_CHECK_EQUAL( key.LoadMUIString( L"Localized", shortBuffer, sizeof( shortBuffer ), nullptr, REG_MUI_STRING_TRUNCATE ), ERROR_SUCCESS );
    BOOST_CHECK( std::wstring( shortBuffer ) == expected.substr( 0, 7 ) );

    key.SetValue( REG_SZ, indirect.c_str( ), static_cast<DWORD>( ( indirect.size( ) + 1 ) * sizeof( wchar_t ) ) );
    BOOST_CHECK( std::wstring( key.LoadMUIString( ).c_str( ) ) == expected );
    const std::wstring relative = L"@shell32.dll,-" + std::to_wstring( resourceId );
    key.SetValue( L"Relative", REG_SZ, relative.c_str( ), static_cast<DWORD>( ( relative.size( ) + 1 ) * sizeof( wchar_t ) ) );
    BOOST_CHECK( std::wstring( key.LoadMUIString( L"Relative", systemDirectory ).c_str( ) ) == expected );
    BOOST_CHECK_THROW( key.LoadMUIString( L"Missing" ), std::system_error );
    key.SetValue( WideString( L"Plain" ), WideString( L"Not a resource reference" ) );
    BOOST_CHECK_THROW( key.LoadMUIString( L"Plain" ), std::system_error );
    key.WriteUInt32( 42, L"Number" );
    BOOST_CHECK_THROW( key.LoadMUIString( L"Number" ), std::system_error );
}

BOOST_AUTO_TEST_CASE( SystemRegistryQuota )
{
    DWORD allowed = 0;
    DWORD used = 0;
    BOOST_CHECK_NO_THROW( RegistryHandle::GetSystemRegistryQuota( allowed, used ) );
    DWORD nativeAllowed = 0;
    DWORD nativeUsed = 0;
    BOOST_REQUIRE( ::GetSystemRegistryQuota( &nativeAllowed, &nativeUsed ) != FALSE );
    BOOST_CHECK_EQUAL( allowed, nativeAllowed );
}

BOOST_AUTO_TEST_SUITE_END( )
