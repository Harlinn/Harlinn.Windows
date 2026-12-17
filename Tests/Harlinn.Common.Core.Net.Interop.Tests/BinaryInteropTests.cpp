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

// Verifies that data written by HCCBinaryWriter.h can be read by .NET using
// System.IO.BinaryReader and BinaryReaderExtensions, and that data written by
// System.IO.BinaryWriter and BinaryWriterExtensions can be read by HCCBinaryReader.h.
//
// Standard payload (C++: networkByteOrder = false, use7BitEncodedSize = false):
//   bool true, bool false, SByte, Byte, Int16, UInt16, Int32, UInt32, Int64, UInt64,
//   float, double, wchar_t, Int32 enum, Byte enum, DateTime, DateTime with sub-second
//   ticks, TimeSpan, Currency, Guid, UTF-8 std::string, empty std::string,
//   std::wstring, std::wstring with a lone surrogate, empty std::wstring,
//   optional<Int32> 42, empty optional<Int32>, optional<double>, empty optional<DateTime>,
//   optional<Guid>, optional<enum>, vector<Byte>, vector<bool>, vector<Int32>,
//   vector<UInt64>, vector<double>, vector<Guid>, vector<DateTime>, vector<TimeSpan>,
//   vector<Currency>, empty vector<Int16>, vector<enum>.
//
// Seven-bit payload (C++: networkByteOrder = false, use7BitEncodedSize = true):
//   7-bit encoded UInt64 values, Int64::MaxValue written/read with the .NET built-in
//   7-bit methods, vector<Int32>, vector<Byte> with a multi-byte size, vector<bool>,
//   a 200 byte std::string, a 200 byte std::wstring and an empty optional<vector<Int32>>.
//
// The .NET side of the payloads is in Tests\Harlinn.Common.Core.Net.Interop.Bridge\DotNetBridge.cpp,
// a C++/CLI DLL targeting .NET 10; both files must be kept in sync.

#include <HCCBinaryReader.h>
#include <HCCBinaryWriter.h>
#include <HCCCurrency.h>
#include <HCCDateTime.h>
#include <HCCGuid.h>
#include <HCCIO.h>

#include <DotNetBridge.h>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;

namespace
{
    enum class TestEnum : Int32
    {
        First = 1,
        Second = 2
    };

    enum class ByteEnum : Byte
    {
        Value = 0xA5
    };

    using StandardWriter = IO::BinaryWriter<IO::MemoryStream, false, false>;
    using StandardReader = IO::BinaryReader<IO::MemoryStream, false, false>;
    using SevenBitWriter = IO::BinaryWriter<IO::MemoryStream, false, true>;
    using SevenBitReader = IO::BinaryReader<IO::MemoryStream, false, true>;

    constexpr Int64 TimeSpanTicks = 1234567890123LL;
    constexpr Int64 CurrencyScaled = 1234567LL;
    constexpr Int64 PreciseTicksOffset = 1234567LL;

    DateTime ExpectedDate( )
    {
        return DateTime( 2024, 2, 29, 13, 45, 30 );
    }

    DateTime ExpectedPreciseDate( )
    {
        return DateTime( ExpectedDate( ).Ticks( ) + PreciseTicksOffset );
    }

    constexpr Guid ExpectedGuid( )
    {
        return Guid( 0xA69ED24E, 0xE20D, 0x4A5A, 0x93, 0xAF, 0x82, 0x8E, 0xD3, 0xD4, 0x61, 0x19 );
    }

    std::string Utf8Text( )
    {
        return std::string( "Hello, \xC3\xA6\xC3\xB8\xC3\xA5 \xE2\x82\xAC \xF0\x9F\x98\x80" );
    }

    std::wstring WideText( )
    {
        return std::wstring( L"Wide \u00E6\u00F8\u00E5 \u20AC \U0001F600" );
    }

    std::wstring LoneSurrogateText( )
    {
        return std::wstring{ L'A', static_cast<wchar_t>( 0xD800 ), L'B' };
    }

    std::vector<UInt64> SevenBitValues( )
    {
        return { 0ULL, 127ULL, 128ULL, 300ULL, ( 1ULL << 56 ) - 1, 1ULL << 56, ( 1ULL << 63 ) - 1, 1ULL << 63,
            ( std::numeric_limits<UInt64>::max )( ) };
    }

    std::vector<Byte> SevenBitBytes( )
    {
        std::vector<Byte> result( 200 );
        for ( size_t i = 0; i < result.size( ); ++i )
        {
            result[i] = static_cast<Byte>( i );
        }
        return result;
    }

    std::vector<unsigned char> ToBytes( const IO::MemoryStream& stream )
    {
        const auto size = static_cast<size_t>( stream.Size( ) );
        const Byte* data = stream.Buffer( );
        return size ? std::vector<unsigned char>( data, data + size ) : std::vector<unsigned char>( );
    }

    void Load( IO::MemoryStream& stream, const std::vector<unsigned char>& payload )
    {
        if ( !payload.empty( ) )
        {
            stream.Write( payload.data( ), payload.size( ) );
        }
        stream.SetPosition( 0 );
    }

    std::vector<unsigned char> WriteStandardPayload( )
    {
        IO::MemoryStream stream;
        StandardWriter writer( stream );
        writer.Write( true );
        writer.Write( false );
        writer.Write( SByte( -42 ) );
        writer.Write( Byte( 0xA5 ) );
        writer.Write( Int16( -1234 ) );
        writer.Write( UInt16( 0xABCD ) );
        writer.Write( Int32( -1234567 ) );
        writer.Write( UInt32( 0x89ABCDEF ) );
        writer.Write( ( std::numeric_limits<Int64>::min )( ) );
        writer.Write( ( std::numeric_limits<UInt64>::max )( ) );
        writer.Write( 3.25f );
        writer.Write( -123.5 );
        writer.Write( static_cast<wchar_t>( 0x20AC ) );
        writer.Write( TestEnum::Second );
        writer.Write( ByteEnum::Value );
        writer.Write( ExpectedDate( ) );
        writer.Write( ExpectedPreciseDate( ) );
        writer.Write( TimeSpan( TimeSpanTicks ) );
        writer.Write( Currency::fromValue( CurrencyScaled ) );
        writer.Write( ExpectedGuid( ) );
        writer.Write( Utf8Text( ) );
        writer.Write( std::string( ) );
        writer.Write( WideText( ) );
        writer.Write( LoneSurrogateText( ) );
        writer.Write( std::wstring( ) );
        writer.Write( std::optional<Int32>( 42 ) );
        writer.Write( std::optional<Int32>( ) );
        writer.Write( std::optional<double>( 1.5 ) );
        writer.Write( std::optional<DateTime>( ) );
        writer.Write( std::optional<Guid>( ExpectedGuid( ) ) );
        writer.Write( std::optional<TestEnum>( TestEnum::First ) );
        writer.Write( std::vector<Byte>{ 0, 1, 127, 128, 255 } );
        writer.Write( std::vector<bool>{ true, false, true } );
        writer.Write( std::vector<Int32>{ -1, 0, ( std::numeric_limits<Int32>::max )( ) } );
        writer.Write( std::vector<UInt64>{ 0ULL, ( std::numeric_limits<UInt64>::max )( ) } );
        writer.Write( std::vector<double>{ 1.25, -2.5 } );
        writer.Write( std::vector<Guid>{ ExpectedGuid( ) } );
        writer.Write( std::vector<DateTime>{ ExpectedDate( ), ExpectedPreciseDate( ) } );
        writer.Write( std::vector<TimeSpan>{ TimeSpan( TimeSpanTicks ) } );
        writer.Write( std::vector<Currency>{ Currency::fromValue( CurrencyScaled ) } );
        writer.Write( std::vector<Int16>( ) );
        writer.Write( std::vector<TestEnum>{ TestEnum::First, TestEnum::Second } );
        return ToBytes( stream );
    }

    std::vector<unsigned char> WriteSevenBitPayload( )
    {
        IO::MemoryStream stream;
        SevenBitWriter writer( stream );
        for ( auto value : SevenBitValues( ) )
        {
            writer.Write7BitEncoded( value );
        }
        writer.Write7BitEncoded( static_cast<UInt64>( ( std::numeric_limits<Int64>::max )( ) ) );
        writer.Write( std::vector<Int32>{ 1, -2, 3 } );
        writer.Write( SevenBitBytes( ) );
        writer.Write( std::vector<bool>{ true, false } );
        writer.Write( std::string( 200, 'x' ) );
        writer.Write( std::wstring( 100, static_cast<wchar_t>( 0x00E6 ) ) );
        writer.Write( std::optional<std::vector<Int32>>( ) );
        return ToBytes( stream );
    }
}

BOOST_AUTO_TEST_SUITE( BinaryInteropTests )

// --run_test=BinaryInteropTests/HostedRuntimeIsDotNet10Test
BOOST_AUTO_TEST_CASE( HostedRuntimeIsDotNet10Test )
{
    const auto version = InteropTests::DotNetRuntimeVersion( );
    BOOST_TEST_MESSAGE( "Hosted runtime: " << version );
    bool result = version.starts_with( ".NET 10." );
    BOOST_TEST( result );
}

// --run_test=BinaryInteropTests/CppWriterToDotNetReaderTest
BOOST_AUTO_TEST_CASE( CppWriterToDotNetReaderTest )
{
    const auto payload = WriteStandardPayload( );
    const auto error = InteropTests::VerifyStandardPayloadWithDotNet( payload );
    BOOST_TEST( error.empty( ), error );
}

// --run_test=BinaryInteropTests/DotNetWriterToCppReaderTest
BOOST_AUTO_TEST_CASE( DotNetWriterToCppReaderTest )
{
    std::vector<unsigned char> payload;
    const auto error = InteropTests::WriteStandardPayloadWithDotNet( payload );
    BOOST_TEST_REQUIRE( error.empty( ), error );

    IO::MemoryStream stream;
    Load( stream, payload );
    StandardReader reader( stream );

    bool result = reader.Read<bool>( ) == true;
    BOOST_TEST( result );
    result = reader.Read<bool>( ) == false;
    BOOST_TEST( result );
    result = reader.Read<SByte>( ) == -42;
    BOOST_TEST( result );
    result = reader.Read<Byte>( ) == 0xA5;
    BOOST_TEST( result );
    result = reader.Read<Int16>( ) == -1234;
    BOOST_TEST( result );
    result = reader.Read<UInt16>( ) == 0xABCD;
    BOOST_TEST( result );
    result = reader.Read<Int32>( ) == -1234567;
    BOOST_TEST( result );
    result = reader.Read<UInt32>( ) == 0x89ABCDEF;
    BOOST_TEST( result );
    result = reader.Read<Int64>( ) == ( std::numeric_limits<Int64>::min )( );
    BOOST_TEST( result );
    result = reader.Read<UInt64>( ) == ( std::numeric_limits<UInt64>::max )( );
    BOOST_TEST( result );
    result = reader.Read<float>( ) == 3.25f;
    BOOST_TEST( result );
    result = reader.Read<double>( ) == -123.5;
    BOOST_TEST( result );
    result = reader.Read<wchar_t>( ) == static_cast<wchar_t>( 0x20AC );
    BOOST_TEST( result );
    result = reader.Read<TestEnum>( ) == TestEnum::Second;
    BOOST_TEST( result );
    result = reader.Read<ByteEnum>( ) == ByteEnum::Value;
    BOOST_TEST( result );
    result = reader.Read<DateTime>( ) == ExpectedDate( );
    BOOST_TEST( result );
    result = reader.Read<DateTime>( ) == ExpectedPreciseDate( );
    BOOST_TEST( result );
    result = reader.Read<TimeSpan>( ).Ticks( ) == TimeSpanTicks;
    BOOST_TEST( result );
    result = reader.Read<Currency>( ).Value( ) == CurrencyScaled;
    BOOST_TEST( result );
    result = reader.Read<Guid>( ) == ExpectedGuid( );
    BOOST_TEST( result );
    result = reader.Read<std::string>( ) == Utf8Text( );
    BOOST_TEST( result );
    result = reader.Read<std::string>( ).empty( );
    BOOST_TEST( result );
    result = reader.Read<std::wstring>( ) == WideText( );
    BOOST_TEST( result );
    result = reader.Read<std::wstring>( ) == LoneSurrogateText( );
    BOOST_TEST( result );
    result = reader.Read<std::wstring>( ).empty( );
    BOOST_TEST( result );
    result = reader.Read<std::optional<Int32>>( ) == std::optional<Int32>( 42 );
    BOOST_TEST( result );
    result = !reader.Read<std::optional<Int32>>( ).has_value( );
    BOOST_TEST( result );
    result = reader.Read<std::optional<double>>( ) == std::optional<double>( 1.5 );
    BOOST_TEST( result );
    result = !reader.Read<std::optional<DateTime>>( ).has_value( );
    BOOST_TEST( result );
    result = reader.Read<std::optional<Guid>>( ) == std::optional<Guid>( ExpectedGuid( ) );
    BOOST_TEST( result );
    result = reader.Read<std::optional<TestEnum>>( ) == std::optional<TestEnum>( TestEnum::First );
    BOOST_TEST( result );

    std::vector<Byte> bytes;
    std::vector<bool> bits;
    std::vector<Int32> int32s;
    std::vector<UInt64> uint64s;
    std::vector<double> doubles;
    std::vector<Guid> guids;
    std::vector<DateTime> dates;
    std::vector<TimeSpan> durations;
    std::vector<Currency> currencies;
    std::vector<Int16> int16s{ 1 };
    std::vector<TestEnum> enums;
    reader.Read( bytes );
    reader.Read( bits );
    reader.Read( int32s );
    reader.Read( uint64s );
    reader.Read( doubles );
    reader.Read( guids );
    reader.Read( dates );
    reader.Read( durations );
    reader.Read( currencies );
    reader.Read( int16s );
    reader.Read( enums );
    result = bytes == std::vector<Byte>{ 0, 1, 127, 128, 255 };
    BOOST_TEST( result );
    result = bits == std::vector<bool>{ true, false, true };
    BOOST_TEST( result );
    result = int32s == std::vector<Int32>{ -1, 0, ( std::numeric_limits<Int32>::max )( ) };
    BOOST_TEST( result );
    result = uint64s == std::vector<UInt64>{ 0ULL, ( std::numeric_limits<UInt64>::max )( ) };
    BOOST_TEST( result );
    result = doubles == std::vector<double>{ 1.25, -2.5 };
    BOOST_TEST( result );
    result = guids == std::vector<Guid>{ ExpectedGuid( ) };
    BOOST_TEST( result );
    result = dates == std::vector<DateTime>{ ExpectedDate( ), ExpectedPreciseDate( ) };
    BOOST_TEST( result );
    result = durations.size( ) == 1 && durations[0].Ticks( ) == TimeSpanTicks;
    BOOST_TEST( result );
    result = currencies.size( ) == 1 && currencies[0].Value( ) == CurrencyScaled;
    BOOST_TEST( result );
    result = int16s.empty( );
    BOOST_TEST( result );
    result = enums == std::vector<TestEnum>{ TestEnum::First, TestEnum::Second };
    BOOST_TEST( result );
    result = stream.Position( ) == stream.Size( );
    BOOST_TEST( result );
}

// --run_test=BinaryInteropTests/CppSevenBitWriterToDotNetReaderTest
BOOST_AUTO_TEST_CASE( CppSevenBitWriterToDotNetReaderTest )
{
    const auto payload = WriteSevenBitPayload( );
    const auto error = InteropTests::VerifySevenBitPayloadWithDotNet( payload );
    BOOST_TEST( error.empty( ), error );
}

// --run_test=BinaryInteropTests/DotNetWriterToCppSevenBitReaderTest
BOOST_AUTO_TEST_CASE( DotNetWriterToCppSevenBitReaderTest )
{
    std::vector<unsigned char> payload;
    const auto error = InteropTests::WriteSevenBitPayloadWithDotNet( payload );
    BOOST_TEST_REQUIRE( error.empty( ), error );

    IO::MemoryStream stream;
    Load( stream, payload );
    SevenBitReader reader( stream );

    for ( auto value : SevenBitValues( ) )
    {
        bool result = reader.Read7BitEncoded( ) == value;
        BOOST_TEST( result );
    }
    bool result = reader.Read7BitEncoded( ) == static_cast<UInt64>( ( std::numeric_limits<Int64>::max )( ) );
    BOOST_TEST( result );
    std::vector<Int32> int32s;
    std::vector<Byte> bytes;
    std::vector<bool> bits;
    reader.Read( int32s );
    reader.Read( bytes );
    reader.Read( bits );
    result = int32s == std::vector<Int32>{ 1, -2, 3 } && bytes == SevenBitBytes( ) && bits == std::vector<bool>{ true, false };
    BOOST_TEST( result );
    result = reader.Read<std::string>( ) == std::string( 200, 'x' );
    BOOST_TEST( result );
    result = reader.Read<std::wstring>( ) == std::wstring( 100, static_cast<wchar_t>( 0x00E6 ) );
    BOOST_TEST( result );
    result = !reader.Read<std::optional<std::vector<Int32>>>( ).has_value( );
    BOOST_TEST( result );
    result = stream.Position( ) == stream.Size( );
    BOOST_TEST( result );
}

// --run_test=BinaryInteropTests/DotNetReaderRejectsTruncatedCppPayloadTest
BOOST_AUTO_TEST_CASE( DotNetReaderRejectsTruncatedCppPayloadTest )
{
    auto payload = WriteStandardPayload( );
    payload.resize( payload.size( ) - 1 );
    const auto error = InteropTests::VerifyStandardPayloadWithDotNet( payload );
    bool result = error.find( "std::ios_base::failure" ) != std::string::npos;
    BOOST_TEST( result, error );
}

BOOST_AUTO_TEST_SUITE_END( )
