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

    // The access granted to a handle, read through NtQueryObject using the layout
    // that winternl.h documents as PUBLIC_OBJECT_BASIC_INFORMATION.
    ACCESS_MASK GrantedAccess( HANDLE handle )
    {
        struct BasicInformation
        {
            ULONG Attributes;
            ACCESS_MASK GrantedAccess;
            ULONG HandleCount;
            ULONG PointerCount;
            ULONG Reserved[ 10 ];
        };
        using QueryObject = LONG( __stdcall* )( HANDLE, int, void*, ULONG, ULONG* );
        auto queryObject = reinterpret_cast<QueryObject>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "NtQueryObject" ) );
        BasicInformation information{ };
        if ( !queryObject || queryObject( handle, 0, &information, sizeof( information ), nullptr ) < 0 )
        {
            throw std::runtime_error( "NtQueryObject failed" );
        }
        return information.GrantedAccess;
    }

    void __stdcall CountProcedureCall( ULONG_PTR parameter )
    {
        ++*reinterpret_cast<int*>( parameter );
    }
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

// --run_test=EventWaitHandleTests/AccessMasksMapGenericRights
BOOST_AUTO_TEST_CASE( AccessMasksMapGenericRights )
{
    const ACCESS_MASK genericRights[] = { GENERIC_READ, GENERIC_WRITE, GENERIC_EXECUTE, GENERIC_ALL };
    for ( const auto generic : genericRights )
    {
        // Each mapping must describe what the system really grants for the generic right
        EventWaitHandle event( true, false, static_cast<EventWaitHandleRights>( generic ) );
        const bool eventMatches = GrantedAccess( event.GetHandle( ) ) == EventWaitHandleAccessMask( generic, EventWaitHandleAccessMask::Mapping ).Value( );
        BOOST_TEST( eventMatches );

        Mutex mutex( false, static_cast<MutexRights>( generic ) );
        const bool mutexMatches = GrantedAccess( mutex.GetHandle( ) ) == MutexAccessMask( generic, MutexAccessMask::Mapping ).Value( );
        BOOST_TEST( mutexMatches );

        Semaphore semaphore( 0, 1, static_cast<SemaphoreRights>( generic ) );
        const bool semaphoreMatches = GrantedAccess( semaphore.GetHandle( ) ) == SemaphoreAccessMask( generic, SemaphoreAccessMask::Mapping ).Value( );
        BOOST_TEST( semaphoreMatches );

        WaitableTimer timer( true, false, static_cast<WaitableTimerRights>( generic ) );
        const bool timerMatches = GrantedAccess( timer.GetHandle( ) ) == WaitableTimerAccessMask( generic, WaitableTimerAccessMask::Mapping ).Value( );
        BOOST_TEST( timerMatches );
    }

    const bool readGrantsQuery = EventWaitHandleAccessMask( GENERIC_READ, EventWaitHandleAccessMask::Mapping ).CanQuery( ) &&
        SemaphoreAccessMask( GENERIC_READ, SemaphoreAccessMask::Mapping ).CanQuery( ) &&
        WaitableTimerAccessMask( GENERIC_READ, WaitableTimerAccessMask::Mapping ).CanQuery( );
    BOOST_TEST( readGrantsQuery );
    const bool writeGrantsModify = EventWaitHandleAccessMask( GENERIC_WRITE, EventWaitHandleAccessMask::Mapping ).CanModify( ) &&
        SemaphoreAccessMask( GENERIC_WRITE, SemaphoreAccessMask::Mapping ).CanModify( ) &&
        WaitableTimerAccessMask( GENERIC_WRITE, WaitableTimerAccessMask::Mapping ).CanModify( );
    BOOST_TEST( writeGrantsModify );

    EventWaitHandleAccessMask eventMask;
    const bool eventQueryInitiallyDenied = !eventMask.CanQuery( );
    BOOST_TEST( eventQueryInitiallyDenied );
    eventMask.SetQuery( );
    const bool eventQueryGranted = eventMask.CanQuery( ) && !eventMask.CanModify( ) && eventMask.Value( ) == 0x0001;
    BOOST_TEST( eventQueryGranted );
    SemaphoreAccessMask semaphoreMask;
    semaphoreMask.SetQuery( );
    const bool semaphoreQueryGranted = semaphoreMask.CanQuery( ) && !semaphoreMask.CanModify( ) && semaphoreMask.Value( ) == 0x0001;
    BOOST_TEST( semaphoreQueryGranted );
}

// --run_test=EventWaitHandleTests/BoolConversionIsExplicit
BOOST_AUTO_TEST_CASE( BoolConversionIsExplicit )
{
    // An implicit conversion made two different handles compare equal by way of bool
    static_assert( !std::is_convertible_v<EventWaitHandle, bool> );
    static_assert( !std::is_convertible_v<Mutex, bool> );
    static_assert( !std::is_convertible_v<Thread, bool> );
    static_assert( std::is_constructible_v<bool, EventWaitHandle> );
    static_assert( !std::equality_comparable<EventWaitHandle> );

    EventWaitHandle empty;
    EventWaitHandle event( true );
    const bool usableInConditions = !empty && event;
    BOOST_TEST( usableInConditions );
}

// --run_test=EventWaitHandleTests/WaitExReportsWhyTheWaitEnded
BOOST_AUTO_TEST_CASE( WaitExReportsWhyTheWaitEnded )
{
    using WaitResult = WaitableHandle::WaitResult;
    EventWaitHandle event( true );
    const bool timedOut = event.WaitEx( 0 ) == WaitResult::Timeout;
    BOOST_TEST( timedOut );
    event.Signal( );
    const bool signaled = event.WaitEx( 0 ) == WaitResult::Signaled && event.WaitEx( ) == WaitResult::Signaled;
    BOOST_TEST( signaled );
    event.Reset( );

    // A queued procedure call only runs, and ends the wait, when the wait is alertable
    int calls = 0;
    const bool queued = QueueUserAPC( CountProcedureCall, GetCurrentThread( ), reinterpret_cast<ULONG_PTR>( &calls ) ) != 0;
    BOOST_REQUIRE( queued );
    const bool ignoredWhenNotAlertable = event.WaitEx( 0, false ) == WaitResult::Timeout && calls == 0;
    BOOST_TEST( ignoredWhenNotAlertable );
    const bool alerted = event.WaitEx( 10000, true ) == WaitResult::IoCompletion && calls == 1;
    BOOST_TEST( alerted );

    EventWaitHandle invalid;
    BOOST_CHECK_THROW( (void)invalid.WaitEx( 0 ), std::system_error );
}

// --run_test=EventWaitHandleTests/WaitAnyAndWaitAll
BOOST_AUTO_TEST_CASE( WaitAnyAndWaitAll )
{
    EventWaitHandle first( true );
    EventWaitHandle second( true );
    EventWaitHandle third( true );
    const bool noneSignaled = !WaitableHandle::WaitAny( 0, first, second, third ).has_value( ) &&
        !WaitableHandle::WaitAll( 0, first, second, third );
    BOOST_TEST( noneSignaled );

    second.Signal( );
    const bool secondFound = WaitableHandle::WaitAny( 0, first, second, third ) == std::optional<size_t>( 1 );
    BOOST_TEST( secondFound );
    const bool notAllSignaled = !WaitableHandle::WaitAll( 0, first, second, third );
    BOOST_TEST( notAllSignaled );

    first.Signal( );
    third.Signal( );
    const bool lowestIndexReported = WaitableHandle::WaitAny( 0, first, second, third ) == std::optional<size_t>( 0 );
    BOOST_TEST( lowestIndexReported );
    const bool allSignaled = WaitableHandle::WaitAll( 0, first, second, third ) && EventWaitHandle::WaitAll( 0, third );
    BOOST_TEST( allSignaled );

    // Objects of different kinds, by handle. A successful wait acquires them.
    first.Reset( );
    Semaphore semaphore( 1, 1 );
    Mutex mutex( false );
    const HANDLE handles[] = { first.GetHandle( ), semaphore.GetHandle( ), mutex.GetHandle( ) };
    const bool semaphoreAcquired = WaitableHandle::WaitAny( handles, 0 ) == std::optional<size_t>( 1 ) && !semaphore.TryWait( );
    BOOST_TEST( semaphoreAcquired );
    const bool mutexAcquired = WaitableHandle::WaitAny( handles, 0 ) == std::optional<size_t>( 2 );
    BOOST_TEST( mutexAcquired );
    mutex.Release( );

    // A wait that has to block
    EventWaitHandle late( true );
    Thread signaler( [&late]( )
    {
        CurrentThread::Sleep( 20 );
        late.Signal( );
    } );
    const bool awakened = WaitableHandle::WaitAny( 10000, first, late ) == std::optional<size_t>( 1 );
    BOOST_TEST( awakened );
    signaler.join( );

    BOOST_CHECK_THROW( (void)WaitableHandle::WaitAny( std::span<const HANDLE>{ } ), std::invalid_argument );
    std::vector<HANDLE> tooMany( MAXIMUM_WAIT_OBJECTS + 1, late.GetHandle( ) );
    BOOST_CHECK_THROW( (void)WaitableHandle::WaitAll( tooMany, 0 ), std::invalid_argument );
    EventWaitHandle invalid;
    BOOST_CHECK_THROW( (void)WaitableHandle::WaitAny( 0, late, invalid ), std::system_error );
}

// --run_test=EventWaitHandleTests/DurationsRoundUpToWholeMilliseconds
BOOST_AUTO_TEST_CASE( DurationsRoundUpToWholeMilliseconds )
{
    using Harlinn::Common::Core::Internal::FiniteMilliseconds;
    constexpr long long PerMillisecond = TimeSpan::TicksPerMillisecond;
    const bool zeroStaysZero = FiniteMilliseconds( TimeSpan( 0 ), 10 ) == 0;
    BOOST_TEST( zeroStaysZero );
    // A positive duration must not become zero, which Windows treats as "do not wait"
    const bool fractionsRoundUp = FiniteMilliseconds( TimeSpan( 1 ), 10 ) == 1 &&
        FiniteMilliseconds( TimeSpan( PerMillisecond - 1 ), 10 ) == 1 &&
        FiniteMilliseconds( TimeSpan( PerMillisecond + 1 ), 10 ) == 2;
    BOOST_TEST( fractionsRoundUp );
    const bool wholeMillisecondsUnchanged = FiniteMilliseconds( TimeSpan( PerMillisecond ), 10 ) == 1 &&
        FiniteMilliseconds( TimeSpan( 10 * PerMillisecond ), 10 ) == 10;
    BOOST_TEST( wholeMillisecondsUnchanged );
    BOOST_CHECK_THROW( FiniteMilliseconds( TimeSpan( 10 * PerMillisecond + 1 ), 10 ), std::out_of_range );
    BOOST_CHECK_THROW( FiniteMilliseconds( TimeSpan( -1 ), 10 ), std::out_of_range );

    // A wait for half a millisecond used to return at once
    EventWaitHandle event( true );
    const auto start = std::chrono::steady_clock::now( );
    const bool timedOut = !event.Wait( TimeSpan( PerMillisecond / 2 ) );
    const auto elapsed = std::chrono::steady_clock::now( ) - start;
    BOOST_TEST( timedOut );
    const bool waited = elapsed >= std::chrono::microseconds( 250 );
    BOOST_TEST( waited );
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