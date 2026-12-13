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
using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    struct PartialWriteStream
    {
        mutable std::vector<Byte> bytes;
        mutable bool stalled = false;

        long long Write( const void* data, size_t count ) const
        {
            if ( stalled )
            {
                return 0;
            }
            count = ( std::min )( count, size_t( 2 ) );
            auto begin = static_cast<const Byte*>( data );
            bytes.insert( bytes.end( ), begin, begin + count );
            return static_cast<long long>( count );
        }
    };
}

BOOST_FIXTURE_TEST_SUITE( FileTests, LocalFixture )

// --run_test=FileTests/WriteReadTest1
BOOST_AUTO_TEST_CASE( WriteReadTest1 )
{
    auto filename = IO::Directory::GetTemporary( ) + L"WriteReadTest1.txt";

    IO::FileStream fileStream( filename,
        IO::FileAccess::Default,
        IO::FileShare::ReadWrite,
        IO::FileMode::OpenOrCreate,
        IO::FileAttributes::Normal,
        IO::FileOptions::DeleteOnClose );

    std::vector<AnsiString> lines1(
        {
            { AnsiString("line1") },
            { AnsiString("line2") },
            { AnsiString("line3") },
            { AnsiString("line4") },
            { AnsiString("line5") }
        } );

    fileStream.WriteFile( lines1 );

    std::vector<AnsiString> lines2;
    fileStream.ReadFile( lines2 );

    auto linesAreEqual = lines1 == lines2;

    BOOST_CHECK( linesAreEqual );
}

// --run_test=FileTests/WriteReadTest2
BOOST_AUTO_TEST_CASE( WriteReadTest2 )
{
    auto filename = IO::Directory::GetTemporaryA( ) + "WriteReadTest2.txt";

    std::vector<AnsiString> lines1(
        {
            { AnsiString("line1") },
            { AnsiString("line2") },
            { AnsiString("line3") },
            { AnsiString("line4") },
            { AnsiString("line5") }
        } );

    IO::File::WriteAllLines( filename, lines1 );

    std::vector<AnsiString> lines2;
    IO::File::ReadAllLines( filename, lines2 );

    IO::File::Delete( filename );

    auto linesAreEqual = lines1 == lines2;

    BOOST_CHECK( linesAreEqual );
}

// --run_test=FileTests/WriteReadTest3
BOOST_AUTO_TEST_CASE( WriteReadTest3 )
{
    auto filename = IO::Directory::GetTemporaryA( ) + "WriteReadTest3.txt";

    AnsiString lines1( "line1\r\nline2\r\nline3\r\nline4\r\nline5");

    IO::File::WriteAllText( filename, lines1 );

    auto filesize = IO::File::Size( filename );

    AnsiString lines2;
    IO::File::ReadAllText( filename, lines2 );

    IO::File::Delete( filename );

    auto linesAreEqual = lines1 == lines2;

    BOOST_CHECK( linesAreEqual );
}

// --run_test=FileTests/WriteReadTest4
BOOST_AUTO_TEST_CASE( WriteReadTest4 )
{
    auto filename = IO::Directory::GetTemporaryA( ) + "WriteReadTest4.txt";

    std::vector<AnsiString> expectedLines(
        {
            { AnsiString("line1") },
            { AnsiString("line2") },
            { AnsiString("line3") },
            { AnsiString("line4") },
            { AnsiString("line5") }
        } );

    AnsiString lines1( "line1\r\nline2\r\nline3\r\nline4\r\nline5" );

    IO::File::WriteAllText( filename, lines1 );
    

    std::vector<AnsiString> lines2;
    IO::File::ReadAllLines( filename, lines2 );

    IO::File::Delete( filename );

    auto linesAreEqual = lines2 == expectedLines;

    BOOST_CHECK( linesAreEqual );
}

BOOST_AUTO_TEST_CASE( FileStreamReportsCloseAndResizeFailures )
{
    auto filename = IO::Directory::GetTemporary( ) + L"FileStreamReportsCloseAndResizeFailures.txt";
    IO::FileStream writable( filename, IO::FileAccess::Default, IO::FileShare::ReadWrite | IO::FileShare::Delete,
        IO::FileMode::Create, IO::FileAttributes::Normal, IO::FileOptions::DeleteOnClose );
    auto canClose = writable.CanClose( );
    BOOST_CHECK( canClose );
    IO::FileStream readOnly( filename, IO::FileAccess::Read, IO::FileShare::ReadWrite | IO::FileShare::Delete, IO::FileMode::Open );
    BOOST_CHECK_THROW( readOnly.SetSize( 1 ), std::exception );
}

BOOST_AUTO_TEST_CASE( EnumerateVolumesWithStringAndBuffer )
{
    WideString wideName;
    auto wideHandle = IO::FindFirstVolumeEntry( wideName );
    BOOST_REQUIRE( wideHandle != INVALID_HANDLE_VALUE );
    auto validWide = wideName.size( ) > 20 && wideName.starts_with( L"\\\\?\\Volume{" );
    BOOST_CHECK( validWide );
    FindVolumeClose( wideHandle );

    char name[ MAX_PATH + 1 ] = {};
    auto ansiHandle = IO::FindFirstVolumeEntry( name, ARRAYSIZE( name ) );
    BOOST_REQUIRE( ansiHandle != INVALID_HANDLE_VALUE );
    auto validAnsi = std::string_view( name ).starts_with( "\\\\?\\Volume{" );
    BOOST_CHECK( validAnsi );
    AnsiString current( name );
    AnsiString previous;
    bool next = false;
    do
    {
        previous = current;
        next = IO::FindNextVolumeEntry( ansiHandle, current );
    } while ( next );
    auto noMoreFiles = GetLastError( ) == ERROR_NO_MORE_FILES;
    auto failurePreservesValue = current == previous;
    FindVolumeClose( ansiHandle );
    BOOST_CHECK( noMoreFiles );
    BOOST_CHECK( failurePreservesValue );
}

BOOST_AUTO_TEST_CASE( FindFirstFileAcceptsStringPattern )
{
    auto executable = IO::File::GetExecutableFilename<WideString>( );
    WIN32_FIND_DATAW data{};
    auto handle = IO::FindFirstFileEntry( executable, FindExInfoBasic, &data, FindExSearchNameMatch, 0 );
    BOOST_REQUIRE( handle != INVALID_HANDLE_VALUE );
    auto hasName = data.cFileName[0] != 0;
    BOOST_CHECK( hasName );
    FindClose( handle );
    static_assert( !std::is_copy_constructible_v<IO::FileSystemEntries<WideString>> );
}

BOOST_AUTO_TEST_CASE( BufferedWritesHandlePartialProgress )
{
    PartialWriteStream stream;
    IO::WriteBuffer<PartialWriteStream, 4> buffer( stream );
    const Byte values[] = { 1, 2, 3, 4, 5, 6, 7 };
    auto count = buffer.Write( values, sizeof( values ) );
    stream.stalled = true;
    BOOST_CHECK_THROW( buffer.Flush( ), InvalidOperationException );
    stream.stalled = false;
    buffer.Flush( );
    auto correct = count == sizeof( values ) && stream.bytes == std::vector<Byte>( std::begin( values ), std::end( values ) );
    BOOST_CHECK( correct );
}

BOOST_AUTO_TEST_CASE( TemporaryDirectoryOverloadsAgree )
{
    auto wide = IO::Directory::GetTemporaryDirectory<WideString>( );
    auto ansi = IO::Directory::GetTemporaryDirectory<AnsiString>( );
    auto wideMatches = wide == IO::Directory::GetTemporary( ) && !wide.empty( );
    auto ansiMatches = ansi == IO::Directory::GetTemporaryA( ) && !ansi.empty( );
    BOOST_CHECK( wideMatches );
    BOOST_CHECK( ansiMatches );
    auto executable = IO::File::GetExecutableFilename<WideString>( );
    auto exists = IO::File::Exist( executable );
    BOOST_CHECK( exists );
}

BOOST_AUTO_TEST_SUITE_END( )