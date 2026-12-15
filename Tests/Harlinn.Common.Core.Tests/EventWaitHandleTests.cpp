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
#include <HCCHandle.h>
#include <HCCRegistry.h>
#include <filesystem>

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

BOOST_FIXTURE_TEST_SUITE( EventWaitHandleTests, LocalFixture )

// --run_test=EventWaitHandleTests/DefaultConstructorTest1
BOOST_AUTO_TEST_CASE( DefaultConstructorTest1 )
{
    EventWaitHandle event1;
    BOOST_CHECK( event1.GetHandle() == 0 );
}


// --run_test=EventWaitHandleTests/MoveTest1
BOOST_AUTO_TEST_CASE( MoveTest1 )
{
    EventWaitHandle event1;
    BOOST_CHECK( event1.GetHandle( ) == 0 );
    EventWaitHandle event2( true );
    BOOST_CHECK( event2.GetHandle( ) != 0 );
    event1 = std::move( event2 );
    BOOST_CHECK( event1.GetHandle( ) != 0 );
    BOOST_CHECK( event2.GetHandle( ) == 0 );

    Thread thread( [&event1]( )
    {
        event1.Signal( );
    } );

    BOOST_CHECK( event1.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}



// --run_test=EventWaitHandleTests/WaitTest1
BOOST_AUTO_TEST_CASE( WaitTest1 )
{
    EventWaitHandle event1( true );

    Thread thread( [&event1]( )
    {
        event1.Signal( );
    } );

    BOOST_CHECK( event1.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=EventWaitHandleTests/WaitWithTimeoutTest1
BOOST_AUTO_TEST_CASE( WaitWithTimeoutTest1 )
{
    EventWaitHandle event1( true );
    EventWaitHandle event2( true );

    Thread thread( [&event1,&event2]( )
    {
        event1.Wait( );
        event2.Signal( );
    } );

    BOOST_CHECK( event2.Wait( 500 ) == false );
    event1.Signal( );
    BOOST_CHECK( event2.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=EventWaitHandleTests/OpenTest1
BOOST_AUTO_TEST_CASE( OpenTest1 )
{
    WideString eventName(L"OpenTest1EventName" );
    EventWaitHandle event1( eventName, true );

    Thread thread( [&eventName]( )
    {
        try
        {
            auto event = EventWaitHandle::OpenExisting( eventName );
            event.Signal( );
        }
        catch ( std::exception& exc )
        {
            printf("Exception:%s\n", exc.what( ));
        }
    } );

    BOOST_CHECK( event1.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}


// --run_test=EventWaitHandleTests/TryOpenTest1
BOOST_AUTO_TEST_CASE( TryOpenTest1 )
{
    WideString eventName( L"TryOpenTest1EventName" );
    EventWaitHandle event1( eventName, true );

    Thread thread( [&eventName]( )
    {
        try
        {
            auto event = EventWaitHandle::TryOpenExisting( eventName );
            event.Signal( );
        }
        catch ( std::exception& exc )
        {
            printf( "Exception:%s\n", exc.what( ) );
        }
    } );

    BOOST_CHECK( event1.Wait( ) );
    BOOST_CHECK( thread.Wait( ) );
}


BOOST_AUTO_TEST_SUITE_END( )

namespace
{
    class TrackingHandle final : public Handle<TrackingHandle, int*>
    {
    public:
        using Base = Handle<TrackingHandle, int*>;
        explicit TrackingHandle( int* value = nullptr, bool owns = true ) : Base( value, owns ) { }
        TrackingHandle( TrackingHandle&& ) noexcept = default;
        TrackingHandle& operator = ( TrackingHandle&& ) noexcept = default;
        ~TrackingHandle( ) noexcept override { Close( ); }
        using Base::SetValue;
        void Close( ) noexcept
        {
            const bool shouldClose = OwnsHandle( ) && IsValid( );
            auto value = Detach( );
            if ( shouldClose ) ++*value;
        }
    };

    class SentinelHandle final : public Handle<SentinelHandle, int>
    {
    public:
        using Base = Handle<SentinelHandle, int>;
        SentinelHandle( ) : Base( ) { }
        ~SentinelHandle( ) noexcept override { Close( ); }
        static constexpr int InvalidHandleValue( ) noexcept { return -1; }
        void Close( ) noexcept { Detach( ); }
    };
}

BOOST_AUTO_TEST_SUITE( HandleTests )

BOOST_AUTO_TEST_CASE( OwnershipMoveAndDetach )
{
    int first = 0;
    int second = 0;
    SentinelHandle sentinel;
    BOOST_CHECK( !sentinel.IsValid( ) && sentinel.Value( ) == -1 );
    {
        TrackingHandle owned( &first );
        TrackingHandle borrowed( &second, false );
        owned = std::move( borrowed );
        BOOST_CHECK_EQUAL( first, 1 );
        BOOST_CHECK( !owned.OwnsHandle( ) && owned.Value( ) == &second );
        BOOST_CHECK( !borrowed.IsValid( ) && !borrowed.OwnsHandle( ) );
        owned.SetValue( &second, true );
        TrackingHandle moved( std::move( owned ) );
        BOOST_CHECK( !owned.IsValid( ) && moved.OwnsHandle( ) );
        BOOST_CHECK( moved.Detach( ) == &second );
        BOOST_CHECK( !moved.IsValid( ) && !moved.OwnsHandle( ) );
    }
    BOOST_CHECK_EQUAL( second, 0 );
    {
        TrackingHandle owner( &first );
        TrackingHandle alias( &first, false );
        owner = std::move( alias );
        BOOST_CHECK( owner.OwnsHandle( ) && owner.IsValid( ) );
        BOOST_CHECK_EQUAL( first, 1 );
        owner.Close( );
        owner.Close( );
        BOOST_CHECK( !owner.IsValid( ) && !owner.OwnsHandle( ) );
    }
    BOOST_CHECK_EQUAL( first, 2 );
    {
        TrackingHandle owner( &second );
        owner.SetValue( &first );
        BOOST_CHECK_EQUAL( second, 1 );
    }
    BOOST_CHECK_EQUAL( first, 3 );
}

BOOST_AUTO_TEST_CASE( ModuleOwnershipAndLookup )
{
    auto current = ModuleHandle::Current( );
    BOOST_REQUIRE( current.IsValid( ) );
    BOOST_CHECK( !current.OwnsHandle( ) );
    BOOST_CHECK( !current.ModuleFileName( ).empty( ) );
    HMODULE currentValue = current.Value( );
    current.Close( );
    current.Close( );
    BOOST_CHECK( !current.IsValid( ) && !current.OwnsHandle( ) );
    BOOST_CHECK( GetModuleHandleW( nullptr ) == currentValue );

    ModuleHandle module( L"kernel32.dll" );
    BOOST_REQUIRE( module.IsValid( ) );
    BOOST_CHECK( module.OwnsHandle( ) );
    BOOST_CHECK( module.GetSymbol( "GetCurrentProcessId" ) != nullptr );
    BOOST_CHECK( module.GetSymbol( "HarlinnMissingExportName" ) == nullptr );
    auto raw = module.Detach( );
    BOOST_CHECK( !module.IsValid( ) && !module.OwnsHandle( ) );
    module.Reset( raw );
    ModuleHandle moved( std::move( module ) );
    BOOST_CHECK( !module.IsValid( ) && moved.OwnsHandle( ) );
    moved.Reset( );
    BOOST_CHECK( !moved.IsValid( ) && !moved.OwnsHandle( ) );
}

BOOST_AUTO_TEST_CASE( LongModuleFileName )
{
    namespace fs = std::filesystem;
    struct Cleanup
    {
        std::vector<fs::path> directories;
        fs::path file;
        ~Cleanup( )
        {
            std::error_code error;
            if ( !file.empty( ) )
            {
                fs::remove( file, error );
                BOOST_CHECK_MESSAGE( !error, error.message( ) );
            }
            for ( auto it = directories.rbegin( ); it != directories.rend( ); ++it )
            {
                fs::remove( *it, error );
                BOOST_CHECK_MESSAGE( !error, error.message( ) );
            }
        }
    } cleanup;
    cleanup.directories.reserve( 4 );

    auto root = fs::temp_directory_path( ) / Guid::NewGuid( ).ToWideString( ).c_str( );
    const auto normalRoot = root.native( );
    if ( normalRoot.starts_with( L"\\\\" ) )
    {
        root = fs::path( L"\\\\?\\UNC\\" + normalRoot.substr( 2 ) );
    }
    else
    {
        root = fs::path( L"\\\\?\\" + normalRoot );
    }
    BOOST_REQUIRE( fs::create_directory( root ) );
    cleanup.directories.push_back( root );
    for ( int i = 0; i < 3; ++i )
    {
        root /= std::wstring( 180, static_cast<wchar_t>( L'a' + i ) );
        BOOST_REQUIRE( fs::create_directory( root ) );
        cleanup.directories.push_back( root );
    }
    wchar_t systemDirectory[MAX_PATH];
    const auto length = GetSystemDirectoryW( systemDirectory, MAX_PATH );
    BOOST_REQUIRE( length > 0 && length < MAX_PATH );
    cleanup.file = root / L"HarlinnHandleLongPathTest.dll";
    BOOST_REQUIRE( fs::copy_file( fs::path( systemDirectory ) / L"version.dll", cleanup.file ) );
    {
        ModuleHandle module( cleanup.file.c_str( ) );
        auto name = module.ModuleFileName( );
        BOOST_CHECK_GT( name.size( ), 512u );
        BOOST_CHECK_EQUAL( _wcsicmp( name.c_str( ), cleanup.file.c_str( ) ), 0 );
        BOOST_CHECK( module.GetSymbol( "GetFileVersionInfoW" ) != nullptr );
    }
}

BOOST_AUTO_TEST_CASE( RegistryHandleClosesAndMoves )
{
    HKEY raw = nullptr;
    BOOST_REQUIRE_EQUAL( RegOpenKeyExW( HKEY_CURRENT_USER, L"Software", 0, KEY_READ, &raw ), ERROR_SUCCESS );
    {
        RegistryHandle handle( raw );
        RegistryHandle moved( std::move( handle ) );
        BOOST_CHECK( !handle.IsValid( ) && moved.IsValid( ) && moved.OwnsHandle( ) );
        moved.Close( );
        moved.Close( );
        BOOST_CHECK( !moved.IsValid( ) && !moved.OwnsHandle( ) );
    }
    BOOST_CHECK_EQUAL( RegQueryValueExW( raw, L"", nullptr, nullptr, nullptr, nullptr ), ERROR_INVALID_HANDLE );
    auto borrowed = RegistryHandle::CurrentUser( );
    borrowed.Close( );
    BOOST_CHECK( !borrowed.IsValid( ) && !borrowed.OwnsHandle( ) );
    BOOST_CHECK_EQUAL( RegOpenKeyExW( HKEY_CURRENT_USER, L"Software", 0, KEY_READ, &raw ), ERROR_SUCCESS );
    RegCloseKey( raw );
}

BOOST_AUTO_TEST_SUITE_END( )