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
#include "HCCEseOptions.h"
using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( EseOptionsTests )

// --run_test=EseOptionsTests/LoadOptionsTest
BOOST_AUTO_TEST_CASE( LoadOptionsTest )
{
    auto options = Ese::Options::LoadFromFile( L"EseOptionsTests.xml" );
    bool loaded = options != nullptr;
    BOOST_TEST( loaded );
    BOOST_REQUIRE( options );
    BOOST_CHECK( options->InstanceOptions( )->Name( ) == L"TestInstance" );
    BOOST_CHECK( options->InstanceOptions( )->EnableBackup( ).value_or( false ) );
    auto database = options->Find( WideString( L"Test" ) );
    BOOST_REQUIRE( database );
    BOOST_CHECK( database->DatabaseSizeMax( ).has_value( ) );
    BOOST_CHECK_EQUAL( database->DatabaseSizeMax( ).value( ), 0 );
    BOOST_CHECK( database->CreateDatabaseFlags( ) == Ese::CreateDatabaseFlags::OverwriteExisting );
}

BOOST_AUTO_TEST_CASE( LoadsNestedOptionsAndReportsErrors )
{
    wchar_t temporaryDirectory[MAX_PATH + 1] = {};
    wchar_t temporaryFile[MAX_PATH + 1] = {};
    BOOST_REQUIRE( GetTempPathW( MAX_PATH, temporaryDirectory ) );
    BOOST_REQUIRE( GetTempFileNameW( temporaryDirectory, L"ese", 0, temporaryFile ) );
    struct FileCleanup
    {
        const wchar_t* path;
        ~FileCleanup( ) { DeleteFileW( path ); }
    } cleanup{ temporaryFile };
    const std::wstring standardPath( temporaryFile );
    const WideString path( standardPath.data( ), standardPath.size( ) );
    IO::File::WriteAllText( path, AnsiString(
        "<configuration><wrapper><StorageEngine Name=\"caf\xC3\xA9\" EnableBackup=\"True\" "
        "SnapshotTimeout=\"00:01:30\" DbExtensionSize=\"123\" CacheSize=\"4294967296\" InitFlags=\"None\">"
        "<Databases CurrentDatabaseName=\"Second\"><group><Database Name=\"First\" Filename=\"first.edb\" "
        "DatabaseSizeMax=\"10\" CreateDatabaseFlags=\"OverwriteExisting\"/></group>"
        "<Database Name=\"Second\" Filename=\"second.edb\"/><Database Name=\"First\" Filename=\"ignored.edb\"/>"
        "</Databases></StorageEngine></wrapper></configuration>" ) );
    auto options = Ese::Options::LoadFromFile( path );
    BOOST_REQUIRE( options );
    auto instance = options->InstanceOptions( );
    BOOST_CHECK( instance->Name( ) == L"caf\u00e9" );
    BOOST_CHECK( instance->EnableBackup( ).value_or( false ) );
    BOOST_CHECK( instance->InitFlags( ) == Ese::InitFlags::None );
    auto initialized = instance->InitializedInstanceOptions( );
    BOOST_REQUIRE( initialized->SnapshotTimeout( ) );
    BOOST_CHECK_EQUAL( initialized->SnapshotTimeout( )->Ticks( ), TimeSpan::FromSeconds( 90 ).Ticks( ) );
    BOOST_CHECK_EQUAL( initialized->DbExtensionSize( ).value( ), 123 );
    BOOST_CHECK_EQUAL( initialized->CacheSize( ).value( ), 4294967296ULL );
    BOOST_CHECK_EQUAL( options->Databases( ).size( ), 2 );
    BOOST_CHECK( options->CurrentDatabaseName( ) == L"Second" );
    BOOST_REQUIRE( options->CurrentDatabase( ) );
    BOOST_CHECK( options->CurrentDatabase( )->Filename( ) == L"second.edb" );
    auto first = options->Find( WideString( L"First" ) );
    BOOST_REQUIRE( first );
    BOOST_CHECK( first->Filename( ) == L"first.edb" );
    BOOST_CHECK_EQUAL( first->DatabaseSizeMax( ).value( ), 10 );
    BOOST_CHECK( first->CreateDatabaseFlags( ) == Ese::CreateDatabaseFlags::OverwriteExisting );
    BOOST_CHECK( !Ese::Options::LoadFromFile( path, WideString( L"Missing" ) ) );
    IO::File::WriteAllText( path, AnsiString( "<configuration></wrong>" ) );
    BOOST_CHECK_THROW( Ese::Options::LoadFromFile( path ), RapidXml::rapidxml::parse_error );
    IO::File::WriteAllText( path, AnsiString( "" ) );
    BOOST_CHECK_THROW( Ese::Options::LoadFromFile( path ), std::invalid_argument );
}

BOOST_AUTO_TEST_SUITE_END( )