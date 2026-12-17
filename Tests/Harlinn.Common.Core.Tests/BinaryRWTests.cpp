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
#include <sstream>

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

    class ChunkedStream
    {
        std::span<const Byte> bytes_;
        size_t position_ = 0;
        size_t chunkSize_;
    public:
        ChunkedStream( std::span<const Byte> bytes, size_t chunkSize )
            : bytes_( bytes ), chunkSize_( chunkSize )
        {
        }

        long long Read( void* buffer, size_t size )
        {
            const auto count = ( std::min )( ( std::min )( size, chunkSize_ ), bytes_.size( ) - position_ );
            if ( count )
            {
                memcpy( buffer, bytes_.data( ) + position_, count );
                position_ += count;
            }
            return static_cast<long long>( count );
        }
    };

    class InvalidReadStream
    {
    public:
        long long Read( void*, size_t ) { return -1; }
    };

    class ChunkedOutput
    {
    public:
        std::vector<Byte> bytes;
        size_t chunkSize = 2;
        size_t limit = ( std::numeric_limits<size_t>::max )( );
        long long errorResult = 0;

        long long Write( const void* data, size_t size )
        {
            if ( bytes.size( ) >= limit )
            {
                return errorResult;
            }
            const auto count = ( std::min )( ( std::min )( size, chunkSize ), limit - bytes.size( ) );
            const auto* source = static_cast<const Byte*>( data );
            bytes.insert( bytes.end( ), source, source + count );
            return static_cast<long long>( count );
        }
    };

    struct OversizedSpan
    {
        using value_type = UInt32;
        using size_type = size_t;
        using const_iterator = const UInt32*;
        using const_reference = const UInt32&;
        using const_pointer = const UInt32*;
        UInt32 value = 0;
        size_t size( ) const { return ( std::numeric_limits<size_t>::max )( ); }
        const_pointer data( ) const { return &value; }
        const_iterator begin( ) const { return &value; }
        const_iterator end( ) const { return &value; }
        const_reference operator[]( size_t ) const { return value; }
    };

    enum class ByteEnum : Byte { Value = 0xa5 };
    enum class WordEnum : UInt32 { First = 0x12345678, Second = 0x89abcdef };

    template<typename Writer, typename Reader>
    void CheckWriterReaderCompatibility( Writer& writer, Reader& reader, IO::MemoryStream& stream )
    {
        const std::string text( "A\0B", 3 );
        const std::wstring wide( L"X\0Y", 3 );
        const std::vector<float> floats{ 1.25f, -23.5f, 0.0f };
        const std::array<double, 2> doubles{ 123.5, -0.125 };
        const std::vector<WordEnum> enums{ WordEnum::First, WordEnum::Second };
        std::vector<UInt16> large( 129 );
        for ( size_t i = 0; i < large.size( ); ++i ) large[i] = static_cast<UInt16>( i * 257 );
        const std::vector<Byte> empty;
        const std::vector<bool> bits{ true, false, false, true };
        const std::array<Byte, 4> bytes{ 0, 3, 0, 255 };
        const Binary binary( bytes.data( ), bytes.size( ) );
        const FixedBinary<8> fixed( bytes.data( ), bytes.size( ) );
        const std::optional<std::vector<UInt16>> optionalVector( std::vector<UInt16>{ 0x1234, 0xabcd } );
        const std::optional<std::array<bool, 3>> optionalArray( std::array<bool, 3>{ true, false, true } );
        const std::optional<FixedBinary<8>> optionalFixed( fixed );
        const std::optional<std::vector<UInt16>> absent;
        const bool flags[]{ true, false, true };
        const DateTime date( 2020, 1, 10 );
        const TimeSpan duration( 2000LL );
        const Currency currency( 123 );
        const Guid guid( L"{A69ED24E-E20D-4A5A-93AF-828ED3D46119}" );
        const UInt64 encoded[]{ 0, 127, 128, 16383, 16384, 0xffffffffULL, 0xffffffffffffffULL, ( std::numeric_limits<UInt64>::max )( ) };

        for ( auto value : encoded ) writer.Write7BitEncoded( value );
        for ( unsigned int bit = 0; bit < 64; ++bit )
        {
            writer.Write7BitEncoded( UInt64( 1 ) << bit );
            writer.Write7BitEncoded( ( UInt64( 1 ) << bit ) - 1 );
        }
        writer.Write( true );
        writer.Write( ByteEnum::Value );
        writer.Write( WordEnum::First );
        writer.Write( SByte( -42 ) );
        writer.Write( wchar_t( 0x1234 ) );
        writer.Write( Int16( -1234 ) );
        writer.Write( UInt16( 0xabcd ) );
        writer.Write( Int32( -1234567 ) );
        writer.Write( UInt32( 0x89abcdef ) );
        writer.Write( Int64( -1234567890123LL ) );
        writer.Write( UInt64( 0x0123456789abcdefULL ) );
        writer.Write( 3.25f );
        writer.Write( -123.5 );
        writer.Write( date );
        writer.Write( duration );
        writer.Write( currency );
        writer.Write( guid );
        writer.Write( text );
        writer.Write( std::wstring_view( wide ) );
        const char* literal = "literal";
        writer.Write( literal );
        writer.Write( floats );
        writer.Write( doubles );
        writer.Write( enums );
        writer.Write( large );
        writer.Write( empty );
        writer.Write( bits );
        writer.Write( flags );
        writer.Write( binary );
        writer.Write( fixed );
        writer.Write( optionalVector );
        writer.Write( optionalArray );
        writer.Write( optionalFixed );
        writer.Write( absent );
        if constexpr ( requires { writer.Flush( ); } )
        {
            writer.Flush( );
        }
        stream.SetPosition( 0 );

        for ( auto value : encoded )
        {
            bool result = reader.Read7BitEncoded( ) == value;
            BOOST_TEST( result );
        }
        for ( unsigned int bit = 0; bit < 64; ++bit )
        {
            const auto power = UInt64( 1 ) << bit;
            const auto actualPower = reader.Read7BitEncoded( );
            const auto actualPrevious = reader.Read7BitEncoded( );
            bool result = actualPower == power && actualPrevious == power - 1;
            BOOST_TEST( result );
        }
        bool result = reader.template Read<bool>( );
        BOOST_TEST( result );
        result = reader.template Read<ByteEnum>( ) == ByteEnum::Value;
        BOOST_TEST( result );
        result = reader.template Read<WordEnum>( ) == WordEnum::First;
        BOOST_TEST( result );
        const auto signedByte = reader.template Read<SByte>( );
        const auto character = reader.template Read<wchar_t>( );
        const auto signed16 = reader.template Read<Int16>( );
        const auto unsigned16 = reader.template Read<UInt16>( );
        const auto signed32 = reader.template Read<Int32>( );
        const auto unsigned32 = reader.template Read<UInt32>( );
        const auto signed64 = reader.template Read<Int64>( );
        const auto unsigned64 = reader.template Read<UInt64>( );
        result = signedByte == -42 && character == 0x1234 && signed16 == -1234 && unsigned16 == 0xabcd &&
            signed32 == -1234567 && unsigned32 == 0x89abcdef && signed64 == -1234567890123LL && unsigned64 == 0x0123456789abcdefULL;
        BOOST_TEST( result );
        const auto actualFloat = reader.template Read<float>( );
        const auto actualDouble = reader.template Read<double>( );
        result = actualFloat == 3.25f && actualDouble == -123.5;
        BOOST_TEST( result );
        const auto actualDate = reader.template Read<DateTime>( );
        const auto actualDuration = reader.template Read<TimeSpan>( );
        const auto actualCurrency = reader.template Read<Currency>( );
        const auto actualGuid = reader.template Read<Guid>( );
        result = actualDate == date && actualDuration == duration && actualCurrency == currency && actualGuid == guid;
        BOOST_TEST( result );
        const auto actualText = reader.template Read<std::string>( );
        const auto actualWide = reader.template Read<std::wstring>( );
        result = actualText == text && actualWide == wide;
        BOOST_TEST( result );
        result = reader.template Read<std::string>( ) == "literal";
        BOOST_TEST( result );
        std::vector<float> actualFloats;
        std::array<double, 2> actualDoubles{};
        std::vector<WordEnum> actualEnums;
        std::vector<UInt16> actualLarge;
        std::vector<Byte> actualEmpty{ 9 };
        std::vector<bool> actualBits;
        bool actualFlags[3]{};
        Binary actualBinary;
        FixedBinary<8> actualFixed;
        reader.Read( actualFloats );
        reader.Read( actualDoubles );
        reader.Read( actualEnums );
        reader.Read( actualLarge );
        reader.Read( actualEmpty );
        reader.Read( actualBits );
        reader.Read( actualFlags );
        reader.Read( actualBinary );
        reader.Read( actualFixed );
        result = actualFloats == floats && actualDoubles == doubles && actualEnums == enums && actualLarge == large;
        BOOST_TEST( result );
        result = actualEmpty.empty( ) && actualBits == bits && actualBinary == binary &&
            actualFlags[0] && !actualFlags[1] && actualFlags[2] && actualFixed == fixed;
        BOOST_TEST( result );
        auto actualOptionalVector = reader.template Read<std::optional<std::vector<UInt16>>>( );
        std::optional<std::array<bool, 3>> actualOptionalArray;
        reader.Read( actualOptionalArray );
        auto actualOptionalFixed = reader.template Read<std::optional<FixedBinary<8>>>( );
        auto actualAbsent = reader.template Read<std::optional<std::vector<UInt16>>>( );
        result = actualOptionalVector == optionalVector && actualOptionalArray == optionalArray &&
            actualOptionalFixed == optionalFixed && actualAbsent == absent;
        BOOST_TEST( result );
        result = stream.Position( ) == stream.Size( );
        BOOST_TEST( result );
    }

    template<bool networkByteOrder, bool use7BitEncodedSize>
    void CheckCompatibilityConfiguration( )
    {
        IO::MemoryStream stream;
        IO::BufferedBinaryWriter<IO::MemoryStream, 7, networkByteOrder, use7BitEncodedSize> writer( stream );
        IO::BufferedBinaryReader<IO::MemoryStream, 5, networkByteOrder, use7BitEncodedSize> reader( stream );
        CheckWriterReaderCompatibility( writer, reader, stream );

        IO::MemoryStream directStream;
        IO::BinaryWriter<IO::MemoryStream, networkByteOrder, use7BitEncodedSize> directWriter( directStream );
        IO::BinaryReader<IO::MemoryStream, networkByteOrder, use7BitEncodedSize> directReader( directStream );
        CheckWriterReaderCompatibility( directWriter, directReader, directStream );
    }
}

BOOST_FIXTURE_TEST_SUITE( BinaryRWTests, LocalFixture )

BOOST_AUTO_TEST_CASE( WriterReaderCompatibilityMatrix )
{
    CheckCompatibilityConfiguration<false, false>( );
    CheckCompatibilityConfiguration<false, true>( );
    CheckCompatibilityConfiguration<true, false>( );
    CheckCompatibilityConfiguration<true, true>( );
}

BOOST_AUTO_TEST_CASE( NetworkFloatingPointAndEnumWireFormat )
{
    ChunkedOutput output;
    IO::BinaryWriter<ChunkedOutput, true, true> writer( output );
    writer.Write( 1.0f );
    writer.Write( -2.0 );
    writer.Write( std::array<WordEnum, 2>{ WordEnum::First, WordEnum::Second } );
    const std::vector<Byte> expected{ 0x3f, 0x80, 0, 0, 0xc0, 0, 0, 0, 0, 0, 0, 0,
        2, 0x12, 0x34, 0x56, 0x78, 0x89, 0xab, 0xcd, 0xef };
    bool result = output.bytes == expected;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( FixedBinaryReaderRejectsOversizedInput )
{
    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    const std::array<Byte, 3> input{ 1, 0, 2 };
    writer.Write( input );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );
    const Byte original[]{ 9 };
    FixedBinary<2> destination( original, 1 );
    BOOST_CHECK_THROW( reader.Read( destination ), std::length_error );
    bool result = destination.size( ) == 1 && destination[0] == 9;
    BOOST_TEST( result );

    const std::array<Byte, 2> truncated{ 2, 1 };
    ChunkedStream truncatedStream( truncated, 1 );
    IO::BinaryReader truncatedReader( truncatedStream );
    BOOST_CHECK_THROW( truncatedReader.Read( destination ), std::ios_base::failure );
    result = destination.size( ) == 1 && destination[0] == 9;
    BOOST_TEST( result );

    const std::array<Byte, 1> empty{ 0 };
    ChunkedStream emptyStream( empty, 1 );
    IO::BinaryReader emptyReader( emptyStream );
    emptyReader.Read( destination );
    result = destination.size( ) == 0;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( WriterHandlesShortWritesAndInvalidResults )
{
    ChunkedOutput output;
    IO::BinaryWriter writer( output );
    const std::array<Byte, 5> payload{ 1, 0, 3, 4, 5 };
    writer.Write( UInt32( 0x12345678 ) );
    writer.Write( payload );
    const std::vector<Byte> expected{ 0x78, 0x56, 0x34, 0x12, 5, 1, 0, 3, 4, 5 };
    bool result = output.bytes == expected;
    BOOST_TEST( result );
    writer.Write( nullptr, size_t( 0 ) );
    BOOST_CHECK_THROW( writer.Write( nullptr, size_t( 1 ) ), std::invalid_argument );
    output.limit = output.bytes.size( );
    BOOST_CHECK_THROW( writer.Write( Byte( 1 ) ), std::ios_base::failure );
    output.errorResult = -1;
    BOOST_CHECK_THROW( writer.Write( Byte( 1 ) ), std::ios_base::failure );
    output.errorResult = 2;
    BOOST_CHECK_THROW( writer.Write( Byte( 1 ) ), std::ios_base::failure );
}

BOOST_AUTO_TEST_CASE( NetworkWriterPreservesFormatAcrossChunkBoundaries )
{
    ChunkedOutput output;
    IO::BinaryWriter<ChunkedOutput, true, false> writer( output );
    std::vector<UInt16> values( 128 );
    for ( size_t i = 0; i < values.size( ); ++i )
    {
        values[i] = static_cast<UInt16>( i );
    }
    writer.Write( values );
    writer.Write( std::wstring( L"AB" ) );
    const bool flags[]{ true, false, true };
    writer.Write( flags );
    std::vector<Byte> expected{ 0, 0, 0, 128 };
    for ( Byte i = 0; i < 128; ++i )
    {
        expected.push_back( 0 );
        expected.push_back( i );
    }
    const std::array<Byte, 12> suffix{ 4, 0, 'A', 0, 'B', 0, 0, 0, 3, 1, 0, 1 };
    expected.insert( expected.end( ), suffix.begin( ), suffix.end( ) );
    bool result = output.bytes == expected;
    BOOST_TEST( result );

    ChunkedStream input( output.bytes, 1 );
    IO::BinaryReader<ChunkedStream, true, false> reader( input );
    std::vector<UInt16> actual;
    reader.Read( actual );
    auto text = reader.Read<std::wstring>( );
    std::vector<bool> actualFlags;
    reader.Read( actualFlags );
    result = actual == values && text == L"AB" && actualFlags == std::vector<bool>( { true, false, true } );
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( WriterRejectsOversizedLengthsBeforeWriting )
{
    ChunkedOutput output;
    IO::BinaryWriter<ChunkedOutput, false, false> writer( output );
    BOOST_CHECK_THROW( writer.WriteSize( size_t( ( std::numeric_limits<UInt32>::max )( ) ) + 1 ), std::length_error );
    OversizedSpan span;
    BOOST_CHECK_THROW( writer.Write( span ), std::length_error );
    const char* null = nullptr;
    BOOST_CHECK_THROW( writer.Write( null ), std::invalid_argument );
    bool result = output.bytes.empty( );
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( BufferedWriterRetriesOnlyUnwrittenBytes )
{
    ChunkedOutput output;
    output.limit = 2;
    IO::BufferedBinaryWriter<ChunkedOutput, 4> writer( output );
    const std::array<Byte, 4> payload{ 1, 2, 3, 4 };
    writer.Write( payload.data( ), payload.size( ) );
    BOOST_CHECK_THROW( writer.Flush( ), std::ios_base::failure );
    BOOST_CHECK_THROW( writer.Write( Byte( 8 ) ), std::ios_base::failure );
    bool result = output.bytes == std::vector<Byte>( { 1, 2 } );
    BOOST_TEST( result );
    output.limit = 100;
    writer.Flush( );
    result = output.bytes == std::vector<Byte>( { 1, 2, 3, 4 } );
    BOOST_TEST( result );
    const std::array<Byte, 7> more{ 5, 6, 7, 8, 9, 10, 11 };
    writer.Write( more.data( ), more.size( ) );
    writer.Flush( );
    result = output.bytes == std::vector<Byte>( { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } );
    BOOST_TEST( result );
    writer.Write( nullptr, size_t( 0 ) );
    BOOST_CHECK_THROW( writer.Write( nullptr, size_t( 1 ) ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( BufferedWriterDoesNotRetryFailedFlushOnDestruction )
{
    ChunkedOutput output;
    output.limit = 1;
    {
        IO::BufferedBinaryWriter<ChunkedOutput, 4> writer( output );
        const std::array<Byte, 3> payload{ 1, 2, 3 };
        writer.Write( payload.data( ), payload.size( ) );
        BOOST_CHECK_THROW( writer.Flush( ), std::ios_base::failure );
        output.limit = 100;
    }
    bool result = output.bytes == std::vector<Byte>( { 1 } );
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( BufferedWriterDestructorReportsFailure )
{
    ChunkedOutput output;
    output.limit = 0;
    bool threw = false;
    try
    {
        IO::BufferedBinaryWriter<ChunkedOutput, 4> writer( output );
        writer.Write( Byte( 1 ) );
    }
    catch ( const std::ios_base::failure& )
    {
        threw = true;
    }
    BOOST_TEST( threw );
}

BOOST_AUTO_TEST_CASE( ReaderHandlesShortReadsAndTruncation )
{
    IO::MemoryStream output;
    IO::BinaryWriter writer( output );
    const UInt32 expected = 0x12345678;
    const std::wstring text = L"wide";
    const std::vector<UInt16> numbers{ 1, 0x1234, 0xffff };
    writer.Write( expected );
    writer.Write( text );
    writer.Write( numbers );
    const auto length = static_cast<size_t>( output.Size( ) );
    std::vector<Byte> bytes( length );
    output.SetPosition( 0 );
    output.Read( bytes.data( ), bytes.size( ) );
    ChunkedStream stream( bytes, 1 );
    IO::BinaryReader reader( stream );
    auto actual = reader.Read<UInt32>( );
    auto actualText = reader.Read<std::wstring>( );
    std::vector<UInt16> actualNumbers;
    reader.Read( actualNumbers );
    bool result = actual == expected && actualText == text && actualNumbers == numbers;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( reader.Read7BitEncoded( ), std::ios_base::failure );

    const std::array<Byte, 1> partialPrefix{ 0x80 };
    ChunkedStream truncated( partialPrefix, 1 );
    IO::BinaryReader truncatedReader( truncated );
    BOOST_CHECK_THROW( truncatedReader.ReadSize( ), std::ios_base::failure );
    InvalidReadStream invalid;
    IO::BinaryReader invalidReader( invalid );
    BOOST_CHECK_THROW( invalidReader.Read<Byte>( ), std::ios_base::failure );

    const std::array<Byte, 2> partialValue{ 1, 2 };
    ChunkedStream scalarStream( partialValue, 1 );
    IO::BinaryReader scalarReader( scalarStream );
    UInt32 unchanged = 99;
    BOOST_CHECK_THROW( scalarReader.Read( unchanged ), std::ios_base::failure );
    result = unchanged == 99;
    BOOST_TEST( result );
    const std::array<Byte, 3> partialString{ 4, 'a', 0 };
    ChunkedStream stringStream( partialString, 1 );
    IO::BinaryReader stringReader( stringStream );
    std::wstring unchangedText = L"original";
    BOOST_CHECK_THROW( stringReader.Read( unchangedText ), std::ios_base::failure );
    result = unchangedText == L"original";
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( StreamSevenBitDecodersPropagateEof )
{
    const std::array<Byte, 3> encoded{ 3, 3, 3 };
    ChunkedStream input( encoded, 1 );
    IO::BinaryReader reader( input );
    const auto signed16 = Read7BitEncodedInt16( reader );
    const auto signed8 = Read7BitEncodedSByte( reader );
    const auto character = Read7BitEncodedChar( reader );
    bool result = signed16 == -32767 && signed8 == -127 && character == -127;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( Read7BitEncodedUInt64( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedInt64( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedUInt32( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedInt32( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedUInt16( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedInt16( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedWChar( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedByte( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedSByte( reader ), std::ios_base::failure );
    BOOST_CHECK_THROW( Read7BitEncodedChar( reader ), std::ios_base::failure );
}

BOOST_AUTO_TEST_CASE( ReaderRejectsInvalidLengthsAndReadsBooleans )
{
    const std::array<Byte, 4> malformedWide{ 3, 'a', 0, 'b' };
    ChunkedStream wideStream( malformedWide, 1 );
    IO::BinaryReader wideReader( wideStream );
    std::wstring text = L"unchanged";
    BOOST_CHECK_THROW( wideReader.Read( text ), std::ios_base::failure );
    bool result = text == L"unchanged";
    BOOST_TEST( result );
    ChunkedStream wideStream2( malformedWide, 1 );
    IO::BinaryReader wideReader2( wideStream2 );
    BOOST_CHECK_THROW( wideReader2.Read<std::wstring>( ), std::ios_base::failure );

    const std::array<Byte, 9> huge{ 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    ChunkedStream hugeStream( huge, 2 );
    IO::BinaryReader hugeReader( hugeStream );
    std::vector<UInt32> numbers;
    BOOST_CHECK_THROW( hugeReader.Read( numbers ), std::length_error );

    const std::array<Byte, 9> booleans{ 2, 0, 2, 2, 0, 3, 2, 0, 4 };
    ChunkedStream boolStream( booleans, 1 );
    IO::BinaryReader boolReader( boolStream );
    std::vector<bool> flags{ true, true, true };
    boolReader.Read( flags );
    std::array<bool, 2> array{};
    boolReader.Read( array );
    bool cArray[ 2 ]{};
    boolReader.Read( cArray );
    result = flags.size( ) == 2 && !flags[ 0 ] && flags[ 1 ] && !array[ 0 ] && array[ 1 ] && !cArray[ 0 ] && cArray[ 1 ];
    BOOST_TEST( result );
    const std::array<Byte, 3> coreBooleans{ 2, 0, 7 };
    ChunkedStream coreStream( coreBooleans, 1 );
    IO::BinaryReader coreReader( coreStream );
    Vector<bool> coreFlags;
    coreReader.Read( coreFlags );
    result = coreFlags.size( ) == 2 && !coreFlags[ 0 ] && coreFlags[ 1 ];
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( BufferedReaderHandlesBoundariesAndEof )
{
    const std::array<Byte, 7> bytes{ 1, 2, 3, 4, 5, 6, 7 };
    ChunkedStream source( bytes, 4 );
    IO::BufferedBinaryReader<ChunkedStream, 4> reader( source );
    std::array<Byte, 7> actual{};
    auto first = reader.Read( actual.data( ), 2 );
    auto second = reader.Read( actual.data( ) + 2, 3 );
    auto third = reader.Read( actual.data( ) + 5, 2 );
    bool result = first == 2 && second == 3 && third == 2 && actual == bytes;
    BOOST_TEST( result );
    result = reader.Read( nullptr, 0 ) == 0 && reader.Read( actual.data( ), 1 ) == 0;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( reader.Read<UInt16>( ), std::ios_base::failure );
    InvalidReadStream invalid;
    IO::BufferedBinaryReader<InvalidReadStream, 4> invalidReader( invalid );
    BOOST_CHECK_THROW( invalidReader.Read<Byte>( ), std::ios_base::failure );

    ChunkedStream smallChunks( bytes, 1 );
    IO::BufferedBinaryReader<ChunkedStream, 4> shortReader( smallChunks );
    const auto value = shortReader.Read<UInt32>( );
    result = value == 0x04030201;
    BOOST_TEST( result );
    std::array<Byte, 4> tail{};
    auto received = shortReader.Read( tail.data( ), tail.size( ) );
    result = received == 1 && tail[ 0 ] == 5;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( shortReader.Read<UInt32>( ), std::ios_base::failure );
}

BOOST_AUTO_TEST_CASE( ReaderNetworkByteOrderRoundTrip )
{
    IO::MemoryStream stream;
    IO::BinaryWriter<IO::MemoryStream, true, false> writer( stream );
    const UInt32 expected = 0x12345678;
    const std::wstring text = L"network";
    const std::vector<UInt16> numbers{ 0x1234, 0x5678 };
    const std::array<UInt16, 2> array{ 0x1122, 0x3344 };
    writer.Write( expected );
    writer.Write( text );
    writer.Write( numbers );
    writer.Write( array );
    stream.SetPosition( 0 );
    IO::BinaryReader<IO::MemoryStream, true, false> reader( stream );
    const auto actual = reader.Read<UInt32>( );
    const auto actualText = reader.Read<std::wstring>( );
    std::vector<UInt16> actualNumbers;
    std::array<UInt16, 2> actualArray{};
    reader.Read( actualNumbers );
    reader.Read( actualArray );
    bool result = actual == expected && actualText == text && actualNumbers == numbers && actualArray == array;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( BinaryEmbeddedZeroAndComparison )
{
    const std::array<Byte, 4> bytes{ 0, 0x80, 0, 0xff };
    const std::array<Byte, 4> smaller{ 0, 0x7f, 0xff, 0xff };
    const std::array<Byte, 3> prefix{ 0, 0x80, 0 };
    Binary value( bytes );
    bool result = value == bytes && value > smaller && smaller < value && value > prefix;
    BOOST_TEST( result );
    result = value.StartsWith( prefix ) && value.EndsWith( std::span<const Byte>( bytes.data( ) + 2, 2 ) );
    BOOST_TEST( result );
    const std::array<Byte, 2> pattern{ 0x80, 0 };
    result = value.IndexOf( pattern ) == 1 && value.LastIndexOf( pattern ) == 1 && value.IndexOf( Byte( 0 ), 1 ) == 2;
    BOOST_TEST( result );
    result = value.IndexOf( nullptr, 0, 4 ) == 4 && value.IndexOf( nullptr, 0, 5 ) == Binary::npos;
    BOOST_TEST( result );
    result = value.LastIndexOf( nullptr, 0, Binary::npos ) == 4 && value.IndexOfAnyOf( pattern, Binary::npos ) == Binary::npos;
    BOOST_TEST( result );
    Binary empty;
    result = empty.StartsWith( nullptr, 0 ) && empty.EndsWith( nullptr, 0 ) && empty.IndexOf( nullptr, 0, 0 ) == 0;
    BOOST_TEST( result );
    Binary joined = empty + value;
    result = joined == bytes && empty == std::span<const Byte>( );
    BOOST_TEST( result );
    BOOST_CHECK_THROW( Binary( nullptr, size_t( 1 ) ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( BinaryMutationCopyAndBounds )
{
    const std::array<Byte, 4> bytes{ 1, 0, 2, 0 };
    Binary value( bytes );
    Binary original = value;
    value[ 0 ] = 9;
    bool result = original[ 0 ] == 1 && value[ 0 ] == 9;
    BOOST_TEST( result );
    value = original;
    value.ToSpan( )[ 1 ] = 9;
    result = static_cast<const Binary&>( original )[ 1 ] == 0 && value[ 1 ] == 9;
    BOOST_TEST( result );
    value = original;
    *value.begin( ) = 7;
    result = static_cast<const Binary&>( original )[ 0 ] == 1 && value[ 0 ] == 7;
    BOOST_TEST( result );
    const auto& originalView = original;
    value = original;
    value.Append( originalView.data( ) + 1, 3 );
    const std::array<Byte, 7> appended{ 1, 0, 2, 0, 0, 2, 0 };
    result = value == appended && original == bytes;
    BOOST_TEST( result );
    const auto& valueView = value;
    value.Insert( 2, valueView.data( ) + 1, size_t( 3 ) );
    const std::array<Byte, 10> inserted{ 1, 0, 0, 2, 0, 2, 0, 0, 2, 0 };
    result = value == inserted;
    BOOST_TEST( result );
    const auto& insertView = value;
    value.Replace( 1, 3, insertView.data( ) + 5, 3 );
    const std::array<Byte, 10> replaced{ 1, 2, 0, 0, 0, 2, 0, 0, 2, 0 };
    result = value == replaced;
    BOOST_TEST( result );
    value.Remove( 2 );
    result = value.size( ) == 2 && value[ 0 ] == 1 && value[ 1 ] == 2;
    BOOST_TEST( result );
    Binary exact( 47 );
    exact.SetLength( 48 );
    exact.SetLength( 47 );
    result = exact.size( ) == 47;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( value.SetLength( Binary::npos ), std::length_error );
    BOOST_CHECK_THROW( value.Insert( Binary::npos, size_t( 1 ), Byte( 0 ) ), std::length_error );
    BOOST_CHECK_THROW( value.Replace( 0, 0, bytes.data( ), Binary::npos ), std::length_error );
}

BOOST_AUTO_TEST_CASE( BinaryWritableViewsRemainIndependentAfterCopy )
{
    const std::array<Byte, 3> bytes{ 1, 2, 3 };
    Binary value( bytes );
    auto* pointer = value.data( );
    Binary copied = value;
    pointer[ 0 ] = 9;
    bool result = copied == bytes && static_cast<const Binary&>( value )[ 0 ] == 9;
    BOOST_TEST( result );

    auto& reference = value[ 1 ];
    Binary assigned;
    assigned = value;
    auto substring = value.SubString( 0 );
    reference = 8;
    result = static_cast<const Binary&>( assigned )[ 1 ] == 2 && static_cast<const Binary&>( substring )[ 1 ] == 2;
    BOOST_TEST( result );

    auto span = value.ToSpan( );
    Binary spanCopy = value;
    span[ 2 ] = 7;
    result = static_cast<const Binary&>( spanCopy )[ 2 ] == 3;
    BOOST_TEST( result );

    Binary inserted( bytes );
    auto insertedPosition = inserted.Insert( size_t( 1 ), Byte( 4 ) );
    Binary insertedCopy = inserted;
    *insertedPosition = 5;
    result = static_cast<const Binary&>( insertedCopy )[ 1 ] == 4;
    BOOST_TEST( result );

    Binary erased( bytes );
    auto erasedPosition = erased.erase( erased.cbegin( ) );
    Binary erasedCopy = erased;
    *erasedPosition = 6;
    result = static_cast<const Binary&>( erasedCopy )[ 0 ] == 2;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( BinaryCapacityAndEmptyReserve )
{
    Binary value;
    value.reserve( 100 );
    const auto reserved = value.capacity( );
    const auto* initial = static_cast<const Binary&>( value ).data( );
    Binary empty;
    bool result = reserved >= 100 && value.empty( ) && value == empty && value.Hash( ) == empty.Hash( );
    BOOST_TEST( result );
    result = !( value < empty ) && !( empty < value ) && value.LastIndexOfAnyOf( Byte( 1 ) ) == Binary::npos;
    BOOST_TEST( result );
    for ( size_t i = 0; i < reserved; ++i )
    {
        value.Append( Byte( i ) );
    }
    result = value.size( ) == reserved && static_cast<const Binary&>( value ).data( ) == initial;
    BOOST_TEST( result );
    value.resize( 1 );
    result = value.capacity( ) == reserved && static_cast<const Binary&>( value ).data( ) == initial;
    BOOST_TEST( result );
    Binary copy = value;
    copy.Append( Byte( 42 ) );
    result = value.size( ) == 1 && copy.size( ) == 2 && copy.capacity( ) >= reserved;
    BOOST_TEST( result );
    value.erase( size_t( 0 ) );
    result = value.empty( ) && value.capacity( ) == reserved && static_cast<const Binary&>( value ).data( ) == initial;
    BOOST_TEST( result );
    Binary shared = copy;
    copy.resize( 0 );
    result = copy.empty( ) && copy.capacity( ) >= reserved && copy == empty && shared.size( ) == 2;
    BOOST_TEST( result );
    Binary sharedAgain = shared;
    shared.erase( size_t( 0 ) );
    result = shared.empty( ) && shared.capacity( ) >= reserved && sharedAgain.size( ) == 2;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( value.reserve( Binary::npos ), std::length_error );
}

BOOST_AUTO_TEST_CASE( BinaryIteratorRanges )
{
    std::istringstream input( std::string( "a\0b", 3 ) );
    Binary value( std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{} );
    const std::array<Byte, 3> expected{ 'a', 0, 'b' };
    bool result = value == expected;
    BOOST_TEST( result );

    const Byte* null = nullptr;
    Binary empty( null, null );
    empty.Replace( empty.cbegin( ), empty.cend( ), expected.data( ), expected.size( ) );
    result = empty == expected;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( Binary( null, expected.data( ) ), std::invalid_argument );
    BOOST_CHECK_THROW( value.Append( expected.data( ) + 1, expected.data( ) ), std::invalid_argument );
    Binary other( expected );
    Binary iteratorCopy( other.begin( ), other.end( ) );
    result = iteratorCopy == expected;
    BOOST_TEST( result );
    Binary repeated( 3, 4 );
    result = repeated.size( ) == 3 && static_cast<const Binary&>( repeated )[ 2 ] == 4;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( value.Insert( other.cbegin( ), Byte( 1 ) ), std::out_of_range );
    BOOST_CHECK_THROW( value.erase( value.cend( ) ), std::out_of_range );
    BOOST_CHECK_THROW( value.Replace( value.cend( ), value.cbegin( ), nullptr, 0 ), std::out_of_range );
}

BOOST_AUTO_TEST_CASE( BinarySerializationPreservesZeros )
{
    const std::array<Byte, 5> bytes{ 0, 4, 0, 0xff, 0 };
    Binary value( bytes );
    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );
    Binary restored;
    reader.Read( restored );
    bool result = restored == bytes;
    BOOST_TEST( result );
}

BOOST_AUTO_TEST_CASE( FixedBinaryPreservesZeroAndOverlap )
{
    const std::array<Byte, 4> bytes{ 0, 1, 0, 2 };
    FixedBinary<8> value( bytes );
    value = std::span<const Byte>( value.data( ) + 1, 3 );
    const std::array<Byte, 3> expected{ 1, 0, 2 };
    bool result = value.size( ) == expected.size( ) && std::equal( value.begin( ), value.end( ), expected.begin( ) );
    BOOST_TEST( result );
    FixedBinary<4> equal( expected );
    result = value == equal;
    BOOST_TEST( result );
    BOOST_CHECK_THROW( static_cast<void>( value.at( 3 ) ), std::out_of_range );
}

// --run_test=BinaryRWTests/BoolTest1
BOOST_AUTO_TEST_CASE( BoolTest1 )
{
    constexpr bool value1 = false;
    constexpr bool value2 = true;
    std::optional<bool> optional1;
    std::optional<bool> optional2 = value1;
    std::optional<bool> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<bool>( );
    auto v2 = reader.Read<bool>( );
    auto v3 = reader.Read<std::optional<bool>>( );
    auto v4 = reader.Read<std::optional<bool>>( );
    auto v5 = reader.Read<std::optional<bool>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/SByteTest1
BOOST_AUTO_TEST_CASE( SByteTest1 )
{
    constexpr SByte value1 = 10;
    constexpr SByte value2 = 100;
    std::optional<SByte> optional1;
    std::optional<SByte> optional2 = value1;
    std::optional<SByte> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<SByte>( );
    auto v2 = reader.Read<SByte>( );
    auto v3 = reader.Read<std::optional<SByte>>( );
    auto v4 = reader.Read<std::optional<SByte>>( );
    auto v5 = reader.Read<std::optional<SByte>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/ByteTest1
BOOST_AUTO_TEST_CASE( ByteTest1 )
{
    constexpr Byte value1 = 10;
    constexpr Byte value2 = 100;
    std::optional<Byte> optional1;
    std::optional<Byte> optional2 = value1;
    std::optional<Byte> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Byte>( );
    auto v2 = reader.Read<Byte>( );
    auto v3 = reader.Read<std::optional<Byte>>( );
    auto v4 = reader.Read<std::optional<Byte>>( );
    auto v5 = reader.Read<std::optional<Byte>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/Int16Test1
BOOST_AUTO_TEST_CASE( Int16Test1 )
{
    constexpr Int16 value1 = 10;
    constexpr Int16 value2 = 100;
    std::optional<Int16> optional1;
    std::optional<Int16> optional2 = value1;
    std::optional<Int16> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Int16>( );
    auto v2 = reader.Read<Int16>( );
    auto v3 = reader.Read<std::optional<Int16>>( );
    auto v4 = reader.Read<std::optional<Int16>>( );
    auto v5 = reader.Read<std::optional<Int16>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/UInt16Test1
BOOST_AUTO_TEST_CASE( UInt16Test1 )
{
    constexpr UInt16 value1 = 10;
    constexpr UInt16 value2 = 100;
    std::optional<UInt16> optional1;
    std::optional<UInt16> optional2 = value1;
    std::optional<UInt16> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<UInt16>( );
    auto v2 = reader.Read<UInt16>( );
    auto v3 = reader.Read<std::optional<UInt16>>( );
    auto v4 = reader.Read<std::optional<UInt16>>( );
    auto v5 = reader.Read<std::optional<UInt16>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/Int32Test1
BOOST_AUTO_TEST_CASE( Int32Test1 )
{
    constexpr Int32 value1 = 10;
    constexpr Int32 value2 = 100;
    std::optional<Int32> optional1;
    std::optional<Int32> optional2 = value1;
    std::optional<Int32> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Int32>( );
    auto v2 = reader.Read<Int32>( );
    auto v3 = reader.Read<std::optional<Int32>>( );
    auto v4 = reader.Read<std::optional<Int32>>( );
    auto v5 = reader.Read<std::optional<Int32>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/UInt32Test1
BOOST_AUTO_TEST_CASE( UInt32Test1 )
{
    constexpr UInt32 value1 = 10;
    constexpr UInt32 value2 = 100;
    std::optional<UInt32> optional1;
    std::optional<UInt32> optional2 = value1;
    std::optional<UInt32> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<UInt32>( );
    auto v2 = reader.Read<UInt32>( );
    auto v3 = reader.Read<std::optional<UInt32>>( );
    auto v4 = reader.Read<std::optional<UInt32>>( );
    auto v5 = reader.Read<std::optional<UInt32>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/Int64Test1
BOOST_AUTO_TEST_CASE( Int64Test1 )
{
    constexpr Int64 value1 = 10;
    constexpr Int64 value2 = 100;
    std::optional<Int64> optional1;
    std::optional<Int64> optional2 = value1;
    std::optional<Int64> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Int64>( );
    auto v2 = reader.Read<Int64>( );
    auto v3 = reader.Read<std::optional<Int64>>( );
    auto v4 = reader.Read<std::optional<Int64>>( );
    auto v5 = reader.Read<std::optional<Int64>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/UInt64Test1
BOOST_AUTO_TEST_CASE( UInt64Test1 )
{
    constexpr UInt64 value1 = 10;
    constexpr UInt64 value2 = 100;
    std::optional<UInt64> optional1;
    std::optional<UInt64> optional2 = value1;
    std::optional<UInt64> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<UInt64>( );
    auto v2 = reader.Read<UInt64>( );
    auto v3 = reader.Read<std::optional<UInt64>>( );
    auto v4 = reader.Read<std::optional<UInt64>>( );
    auto v5 = reader.Read<std::optional<UInt64>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}


// --run_test=BinaryRWTests/SingleTest1
BOOST_AUTO_TEST_CASE( SingleTest1 )
{
    constexpr float value1 = 10;
    constexpr float value2 = 100;
    std::optional<float> optional1;
    std::optional<float> optional2 = value1;
    std::optional<float> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<float>( );
    auto v2 = reader.Read<float>( );
    auto v3 = reader.Read<std::optional<float>>( );
    auto v4 = reader.Read<std::optional<float>>( );
    auto v5 = reader.Read<std::optional<float>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}


// --run_test=BinaryRWTests/DoubleTest1
BOOST_AUTO_TEST_CASE( DoubleTest1 )
{
    constexpr Double value1 = 10;
    constexpr Double value2 = 100;
    std::optional<Double> optional1;
    std::optional<Double> optional2 = value1;
    std::optional<Double> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Double>( );
    auto v2 = reader.Read<Double>( );
    auto v3 = reader.Read<std::optional<Double>>( );
    auto v4 = reader.Read<std::optional<Double>>( );
    auto v5 = reader.Read<std::optional<Double>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/DateTimeTest1
BOOST_AUTO_TEST_CASE( DateTimeTest1 )
{
    DateTime value1(2020,1,10);
    DateTime value2(2020,1,20);
    std::optional<DateTime> optional1;
    std::optional<DateTime> optional2 = value1;
    std::optional<DateTime> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<DateTime>( );
    auto v2 = reader.Read<DateTime>( );
    auto v3 = reader.Read<std::optional<DateTime>>( );
    auto v4 = reader.Read<std::optional<DateTime>>( );
    auto v5 = reader.Read<std::optional<DateTime>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/TimeSpanTest1
BOOST_AUTO_TEST_CASE( TimeSpanTest1 )
{
    TimeSpan value1(2000LL);
    TimeSpan value2(3000LL);
    std::optional<TimeSpan> optional1;
    std::optional<TimeSpan> optional2 = value1;
    std::optional<TimeSpan> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<TimeSpan>( );
    auto v2 = reader.Read<TimeSpan>( );
    auto v3 = reader.Read<std::optional<TimeSpan>>( );
    auto v4 = reader.Read<std::optional<TimeSpan>>( );
    auto v5 = reader.Read<std::optional<TimeSpan>>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/GuidTest1
BOOST_AUTO_TEST_CASE( GuidTest1 )
{
    Guid value1( L"{A69ED24E-E20D-4A5A-93AF-828ED3D46119}" );
    Guid value2( L"{4C42B1DB-9209-4EA3-8700-C438789FB47F}" );
    std::optional<Guid> optional1;
    std::optional<Guid> optional2 = value1;
    std::optional<Guid> optional3 = value2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    writer.Write( optional1 );
    writer.Write( optional2 );
    writer.Write( optional3 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<Guid>( );
    auto v2 = reader.Read<Guid>( );
    auto v3 = reader.Read<std::optional<Guid>>( );
    auto v4 = reader.Read<std::optional<Guid>>( );
    auto v5 = reader.Read<std::optional<Guid>>( );


    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
    BOOST_CHECK( v3.has_value( ) == false );
    BOOST_CHECK( v4.has_value( ) );
    BOOST_CHECK( v4.value( ) == value1 );
    BOOST_CHECK( v5.has_value( ) );
    BOOST_CHECK( v5.value( ) == value2 );
}

// --run_test=BinaryRWTests/AnsiStringTest1
BOOST_AUTO_TEST_CASE( AnsiStringTest1 )
{
    AnsiString value1( "s1" );
    AnsiString value2( "s2" );

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<AnsiString>( );
    auto v2 = reader.Read<AnsiString>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
}

// --run_test=BinaryRWTests/WideStringTest1
BOOST_AUTO_TEST_CASE( WideStringTest1 )
{
    WideString value1( L"s1" );
    WideString value2( L"s2" );

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<WideString>( );
    auto v2 = reader.Read<WideString>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
}

// --run_test=BinaryRWTests/StringTest1
BOOST_AUTO_TEST_CASE( StringTest1 )
{
    std::string value1( "s1" );
    std::string value2( "s2" );

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<std::string>( );
    auto v2 = reader.Read<std::string>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
}

// --run_test=BinaryRWTests/WStringTest1
BOOST_AUTO_TEST_CASE( WStringTest1 )
{
    std::wstring value1( L"s1" );
    std::wstring value2( L"s2" );

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( value1 );
    writer.Write( value2 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    auto v1 = reader.Read<std::wstring>( );
    auto v2 = reader.Read<std::wstring>( );
    BOOST_CHECK( value1 == v1 );
    BOOST_CHECK( value2 == v2 );
}





// --run_test=BinaryRWTests/BoolTest2
BOOST_AUTO_TEST_CASE( BoolTest2 )
{
    std::vector<bool> values1{true,false};
    std::vector<bool> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == true );
    BOOST_CHECK( values2[1] == false );
}

// --run_test=BinaryRWTests/BoolTest3
BOOST_AUTO_TEST_CASE( BoolTest3 )
{
    std::vector<bool> values1;
    std::vector<bool> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}


// --run_test=BinaryRWTests/SByteTest2
BOOST_AUTO_TEST_CASE( SByteTest2 )
{
    std::vector<SByte> values1{ 10,20 };
    std::vector<SByte> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/SByteTest3
BOOST_AUTO_TEST_CASE( SByteTest3 )
{
    std::vector<SByte> values1;
    std::vector<SByte> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/ByteTest2
BOOST_AUTO_TEST_CASE( ByteTest2 )
{
    std::vector<Byte> values1{ 10,20 };
    std::vector<Byte> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/ByteTest3
BOOST_AUTO_TEST_CASE( ByteTest3 )
{
    std::vector<Byte> values1;
    std::vector<Byte> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/Int16Test2
BOOST_AUTO_TEST_CASE( Int16Test2 )
{
    std::vector<Int16> values1{ 10,20 };
    std::vector<Int16> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/Int16Test3
BOOST_AUTO_TEST_CASE( Int16Test3 )
{
    std::vector<Int16> values1;
    std::vector<Int16> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/UInt16Test2
BOOST_AUTO_TEST_CASE( UInt16Test2 )
{
    std::vector<UInt16> values1{ 10,20 };
    std::vector<UInt16> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/UInt16Test3
BOOST_AUTO_TEST_CASE( UInt16Test3 )
{
    std::vector<UInt16> values1;
    std::vector<UInt16> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/Int32Test2
BOOST_AUTO_TEST_CASE( Int32Test2 )
{
    std::vector<Int32> values1{ 10,20 };
    std::vector<Int32> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/Int32Test3
BOOST_AUTO_TEST_CASE( Int32Test3 )
{
    std::vector<Int32> values1;
    std::vector<Int32> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/UInt32Test2
BOOST_AUTO_TEST_CASE( UInt32Test2 )
{
    std::vector<UInt32> values1{ 10,20 };
    std::vector<UInt32> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/UInt32Test3
BOOST_AUTO_TEST_CASE( UInt32Test3 )
{
    std::vector<UInt32> values1;
    std::vector<UInt32> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/Int64Test2
BOOST_AUTO_TEST_CASE( Int64Test2 )
{
    std::vector<Int64> values1{ 10,20 };
    std::vector<Int64> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/Int64Test3
BOOST_AUTO_TEST_CASE( Int64Test3 )
{
    std::vector<Int64> values1;
    std::vector<Int64> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/SByteTest2
BOOST_AUTO_TEST_CASE( UInt64Test2 )
{
    std::vector<UInt64> values1{ 10,20 };
    std::vector<UInt64> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/UInt64Test3
BOOST_AUTO_TEST_CASE( UInt64Test3 )
{
    std::vector<UInt64> values1;
    std::vector<UInt64> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/SingleTest2
BOOST_AUTO_TEST_CASE( SingleTest2 )
{
    std::vector<float> values1{ 10,20 };
    std::vector<float> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/SingleTest3
BOOST_AUTO_TEST_CASE( SingleTest3 )
{
    std::vector<float> values1;
    std::vector<float> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/DoubleTest2
BOOST_AUTO_TEST_CASE( DoubleTest2 )
{
    std::vector<Double> values1{ 10,20 };
    std::vector<Double> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BinaryRWTests/DoubleTest3
BOOST_AUTO_TEST_CASE( DoubleTest3 )
{
    std::vector<Double> values1;
    std::vector<Double> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/DateTimeTest2
BOOST_AUTO_TEST_CASE( DateTimeTest2 )
{
    std::vector<DateTime> values1{ DateTime(10LL),DateTime(20LL) };
    std::vector<DateTime> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0].Ticks( ) == 10 );
    BOOST_CHECK( values2[1].Ticks( ) == 20 );
}

// --run_test=BinaryRWTests/DateTimeTest3
BOOST_AUTO_TEST_CASE( DateTimeTest3 )
{
    std::vector<DateTime> values1;
    std::vector<DateTime> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/TimeSpanTest2
BOOST_AUTO_TEST_CASE( TimeSpanTest2 )
{
    std::vector<TimeSpan> values1{ TimeSpan( 10LL ),TimeSpan( 20LL ) };
    std::vector<TimeSpan> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0].Ticks( ) == 10 );
    BOOST_CHECK( values2[1].Ticks( ) == 20 );
}

// --run_test=BinaryRWTests/TimeSpanTest3
BOOST_AUTO_TEST_CASE( TimeSpanTest3 )
{
    std::vector<TimeSpan> values1;
    std::vector<TimeSpan> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}



// --run_test=BinaryRWTests/GuidTest2
BOOST_AUTO_TEST_CASE( GuidTest2 )
{
    std::vector<Guid> values1{ Guid( L"{67C4E44A-D623-4264-84F8-E7EA902FA441}" ),Guid( L"{5263FE0A-BE9E-4D90-A864-235A64C7171D}" ) };
    std::vector<Guid> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == values1[0] );
    BOOST_CHECK( values2[1] == values1[1] );
}

// --run_test=BinaryRWTests/GuidTest3
BOOST_AUTO_TEST_CASE( GuidTest3 )
{
    std::vector<Guid> values1;
    std::vector<Guid> values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BinaryRWTests/BoolTest4
BOOST_AUTO_TEST_CASE( BoolTest4 )
{
    using Type = bool;
    using ArrayType = std::array<Type, 2>;
    constexpr Type testValue_1 = true;
    constexpr Type testValue_2 = false;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == testValue_1 );
    BOOST_CHECK( values2[1] == testValue_2 );
}

// --run_test=BinaryRWTests/BoolTest5
BOOST_AUTO_TEST_CASE( BoolTest5 )
{
    using Type = bool;
    using ArrayType = Type[2];
    constexpr Type testValue_1 = true;
    constexpr Type testValue_2 = false;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2[0] == testValue_1 );
    BOOST_CHECK( values2[1] == testValue_2 );
}

// --run_test=BinaryRWTests/SByteTest4
BOOST_AUTO_TEST_CASE( SByteTest4 )
{
    using Type = SByte;
    using ArrayType = std::array<Type, 2>;
    constexpr Type testValue_1 = 10;
    constexpr Type testValue_2 = 20;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == testValue_1 );
    BOOST_CHECK( values2[1] == testValue_2 );
}

// --run_test=BinaryRWTests/SByteTest5
BOOST_AUTO_TEST_CASE( SByteTest5 )
{
    using Type = SByte;
    using ArrayType = Type[2];
    constexpr Type testValue_1 = 10;
    constexpr Type testValue_2 = 20;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2[0] == testValue_1 );
    BOOST_CHECK( values2[1] == testValue_2 );
}









BOOST_AUTO_TEST_SUITE_END( )