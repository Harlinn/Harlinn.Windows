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
using BlocksStream = Harlinn::Common::Core::IO::Blocks::Stream;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) {}
        ~LocalFixture( ) {}
    };

    class FakeStream
    {
    public:
        explicit FakeStream( std::vector<unsigned char> data ) noexcept
            : data_( std::move( data ) ), position_( 0 )
        { }

        // Reads up to numberOfBytesToRead bytes into buffer, returns number of bytes read as long long.
        long long Read( void* buffer, size_t numberOfBytesToRead )
        {
            if ( buffer == nullptr || numberOfBytesToRead == 0 )
            {
                return 0;
            }

            if ( position_ >= data_.size( ) )
            {
                return 0; // EOF
            }

            const size_t available = data_.size( ) - position_;
            const size_t toRead = std::min( numberOfBytesToRead, available );
            std::memcpy( buffer, data_.data( ) + position_, toRead );
            position_ += toRead;
            return static_cast<long long>( toRead );
        }

    private:
        std::vector<unsigned char> data_;
        size_t position_;
    };

    static std::vector<unsigned char> MakePatternData( size_t size )
    {
        std::vector<unsigned char> result;
        result.resize( size );
        for ( size_t i = 0; i < size; ++i )
        {
            result[ i ] = static_cast<unsigned char>( i & 0xFF );
        }
        return result;
    }

    static void FillPattern( std::vector<Byte>& buf, uint8_t start = 0 )
    {
        uint8_t v = start;
        for ( size_t i = 0; i < buf.size( ); ++i )
        {
            buf[ i ] = v;
            v = static_cast<uint8_t>( v + 1 );
        }
    }
}

BOOST_FIXTURE_TEST_SUITE( BlocksStreamTests, LocalFixture )


BOOST_AUTO_TEST_CASE( EmptySource )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    FakeStream source( MakePatternData( 0 ) );
    Stream s;

    long long read = s.LoadFrom( source );
    bool cond1 = ( read == 0 );
    BOOST_TEST( cond1 );

    bool cond2 = ( s.size( ) == 0 );
    BOOST_TEST( cond2 );

    bool cond3 = ( s.Blocks( ).size( ) == 0 );
    BOOST_TEST( cond3 );

    auto bytes = s.ToBytes( );
    bool cond4 = ( bytes.empty( ) );
    BOOST_TEST( cond4 );
}

BOOST_AUTO_TEST_CASE( SmallSourceLessThanBlock )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    const size_t smallSize = Stream::BlockDataSize / 4; // smaller than a block
    auto srcData = MakePatternData( smallSize );
    FakeStream source( srcData );
    Stream s;

    long long read = s.LoadFrom( source );
    bool cond1 = ( static_cast<size_t>( read ) == smallSize );
    BOOST_TEST( cond1 );

    bool cond2 = ( s.size( ) == smallSize );
    BOOST_TEST( cond2 );

    bool cond3 = ( s.Blocks( ).size( ) == 1 );
    BOOST_TEST( cond3 );

    bool cond4 = ( static_cast<size_t>( s.LastBlockSize( ) ) == smallSize );
    BOOST_TEST( cond4 );

    auto bytes = s.ToBytes( );
    bool cond5 = ( bytes.size( ) == smallSize );
    BOOST_TEST( cond5 );

    // Compare contents
    bool cond6 = std::equal( bytes.begin( ), bytes.end( ), srcData.begin( ) );
    BOOST_TEST( cond6 );
}

BOOST_AUTO_TEST_CASE( ExactMultipleOfBlock )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    const size_t blocks = 2;
    const size_t totalSize = blocks * Stream::BlockDataSize;
    auto srcData = MakePatternData( totalSize );
    FakeStream source( srcData );
    Stream s;

    long long read = s.LoadFrom( source );
    bool cond1 = ( static_cast<size_t>( read ) == totalSize );
    BOOST_TEST( cond1 );

    bool cond2 = ( static_cast<size_t>( s.size( ) ) == totalSize );
    BOOST_TEST( cond2 );

    bool cond3 = ( s.Blocks( ).size( ) == blocks );
    BOOST_TEST( cond3 );

    bool cond4 = ( static_cast<size_t>( s.LastBlockSize( ) ) == Stream::BlockDataSize );
    BOOST_TEST( cond4 );

    auto bytes = s.ToBytes( );
    bool cond5 = ( bytes.size( ) == totalSize );
    BOOST_TEST( cond5 );

    bool cond6 = std::equal( bytes.begin( ), bytes.end( ), srcData.begin( ) );
    BOOST_TEST( cond6 );
}

BOOST_AUTO_TEST_CASE( MultipleBlocksWithPartial )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    const size_t fullBlocks = 3;
    const size_t partial = 123;
    const size_t totalSize = fullBlocks * Stream::BlockDataSize + partial;
    auto srcData = MakePatternData( totalSize );
    FakeStream source( srcData );
    Stream s;

    long long read = s.LoadFrom( source );
    bool cond1 = ( static_cast<size_t>( read ) == totalSize );
    BOOST_TEST( cond1 );

    bool cond2 = ( static_cast<size_t>( s.size( ) ) == totalSize );
    BOOST_TEST( cond2 );

    bool cond3 = ( s.Blocks( ).size( ) == ( fullBlocks + 1 ) ); // 3 full + 1 partial
    BOOST_TEST( cond3 );

    bool cond4 = ( static_cast<size_t>( s.LastBlockSize( ) ) == partial );
    BOOST_TEST( cond4 );

    auto bytes = s.ToBytes( );
    bool cond5 = ( bytes.size( ) == totalSize );
    BOOST_TEST( cond5 );

    bool cond6 = std::equal( bytes.begin( ), bytes.end( ), srcData.begin( ) );
    BOOST_TEST( cond6 );
}

BOOST_AUTO_TEST_CASE( SetSize_GrowsAndReportsSize )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;
    Stream s;

    const size_t blockSize = Stream::BlockDataSize;

    // Grow to small size
    s.SetSize( 500 );
    bool ok1 = ( s.Size( ) == static_cast<long long>( 500 ) );
    BOOST_TEST( ok1 );

    // Grow to exact multiple of block size
    const long long multi = static_cast<long long>( blockSize * 3 );
    s.SetSize( multi );
    bool ok2 = ( s.Size( ) == multi );
    BOOST_TEST( ok2 );
    bool ok3 = ( s.LastBlockSize( ) == static_cast<size_t>( blockSize ) );
    BOOST_TEST( ok3 );

    // Grow to non-full last block
    const long long mixed = static_cast<long long>( blockSize * 2 + 123 );
    s.SetSize( mixed );
    bool ok4 = ( s.Size( ) == mixed );
    BOOST_TEST( ok4 );
    bool ok5 = ( s.LastBlockSize( ) == static_cast<size_t>( 123 ) );
    BOOST_TEST( ok5 );

    // Clean up
    s.Clear( );
    bool ok6 = ( s.Size( ) == 0 );
    BOOST_TEST( ok6 );
}

BOOST_AUTO_TEST_CASE( WriteThenRead_Simple )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;
    Stream s;

    const size_t writeCount = 500;
    std::vector<Byte> writeBuf( writeCount );
    FillPattern( writeBuf, 0x10 );

    auto written = s.Write( writeBuf.data( ), writeBuf.size( ) );
    bool ok1 = ( written == static_cast<long long>( writeCount ) );
    BOOST_TEST( ok1 );

    // Read back
    std::vector<Byte> readBuf( writeCount );
    s.SetPosition( 0 );
    auto read = s.Read( readBuf.data( ), readBuf.size( ) );
    bool ok2 = ( read == static_cast<long long>( writeCount ) );
    BOOST_TEST( ok2 );

    bool contentEqual = std::equal( writeBuf.begin( ), writeBuf.end( ), readBuf.begin( ) );
    BOOST_TEST( contentEqual );
}

BOOST_AUTO_TEST_CASE( WriteAcrossBlocks_ReadBack )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    const size_t blockSize = Stream::BlockDataSize;
    const size_t total = blockSize + 100;

    std::vector<Byte> writeBuf( total );
    FillPattern( writeBuf, 0x5A );

    auto written = s.Write( writeBuf.data( ), writeBuf.size( ) );
    bool ok1 = ( written == static_cast<long long>( total ) );
    BOOST_TEST( ok1 );

    s.SetPosition( 0 );
    std::vector<Byte> readBuf( total );
    auto read = s.Read( readBuf.data( ), readBuf.size( ) );
    bool ok2 = ( read == static_cast<long long>( total ) );
    BOOST_TEST( ok2 );

    bool eq = std::equal( writeBuf.begin( ), writeBuf.end( ), readBuf.begin( ) );
    BOOST_TEST( eq );

    bool sizeOk = ( s.Size( ) == static_cast<long long>( total ) );
    BOOST_TEST( sizeOk );
}

BOOST_AUTO_TEST_CASE( Overwrite_WithinAndAcrossBlocks )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    const size_t blockSize = Stream::BlockDataSize;
    const size_t initial = blockSize * 3 + 50;

    // Prepare initial data
    std::vector<Byte> init( initial );
    FillPattern( init, 0x00 );
    s.Write( init.data( ), init.size( ) );

    // Overwrite starting near middle of second block
    const size_t overwritePos = blockSize + 10;
    s.SetPosition( static_cast<long long>( overwritePos ) );

    const size_t overwriteLen = 200; // will cross into next block
    std::vector<Byte> over( overwriteLen );
    FillPattern( over, 0xF0 );
    auto w = s.Write( over.data( ), over.size( ) );
    bool ok1 = ( w == static_cast<long long>( overwriteLen ) );
    BOOST_TEST( ok1 );

    // Read back the region around overwrite
    const size_t checkStart = overwritePos - 5;
    const size_t checkLen = overwriteLen + 10;
    std::vector<Byte> checkBuf( checkLen );
    s.SetPosition( static_cast<long long>( checkStart ) );
    auto r = s.Read( checkBuf.data( ), checkBuf.size( ) );
    bool ok2 = ( r == static_cast<long long>( checkLen ) );
    BOOST_TEST( ok2 );

    // Validate bytes before overwrite remain original
    bool prefixOk = true;
    for ( size_t i = 0; i < 5; ++i )
    {
        if ( checkBuf[ i ] != init[ checkStart + i ] )
        {
            prefixOk = false;
            break;
        }
    }
    BOOST_TEST( prefixOk );

    // Validate overwritten region
    bool overwrittenOk = true;
    for ( size_t i = 0; i < overwriteLen; ++i )
    {
        if ( checkBuf[ 5 + i ] != over[ i ] )
        {
            overwrittenOk = false;
            break;
        }
    }
    BOOST_TEST( overwrittenOk );

    // Validate suffix after overwrite remains original
    bool suffixOk = true;
    for ( size_t i = 0; i < 5; ++i )
    {
        if ( checkBuf[ 5 + overwriteLen + i ] != init[ checkStart + 5 + overwriteLen + i ] )
        {
            suffixOk = false;
            break;
        }
    }
    BOOST_TEST( suffixOk );
}

BOOST_AUTO_TEST_CASE( SeekAndPositionBehavior )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    const size_t total = 1024;
    std::vector<Byte> buf( total );
    FillPattern( buf, 0x11 );
    s.Write( buf.data( ), buf.size( ) );

    // Seek absolute (start)
    auto pos1 = s.Seek( 10, Stream::SeekOrigin::StartOfFile );
    bool ok1 = ( pos1 == 10 );
    BOOST_TEST( ok1 );
    bool posMatch1 = ( s.Position( ) == 10 );
    BOOST_TEST( posMatch1 );

    // Seek relative
    auto pos2 = s.Seek( 5, Stream::SeekOrigin::CurrentPosition );
    bool ok2 = ( pos2 == 15 );
    BOOST_TEST( ok2 );
    bool posMatch2 = ( s.Position( ) == 15 );
    BOOST_TEST( posMatch2 );

    // Seek from end (negative offset)
    auto pos3 = s.Seek( -100, Stream::SeekOrigin::EndOfFile );
    bool ok3 = ( pos3 == static_cast<long long>( s.Size( ) - 100 ) );
    BOOST_TEST( ok3 );
    bool posMatch3 = ( s.Position( ) == pos3 );
    BOOST_TEST( posMatch3 );
}

BOOST_AUTO_TEST_CASE( ConvertToBytes_MatchesWrittenData )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    const size_t total = 1500;
    std::vector<Byte> writeBuf( total );
    FillPattern( writeBuf, 0x20 );

    s.Write( writeBuf.data( ), writeBuf.size( ) );

    auto bytes = s.ToBytes( );
    bool ok1 = ( bytes.size( ) == writeBuf.size( ) );
    BOOST_TEST( ok1 );

    bool eq = std::equal( bytes.begin( ), bytes.end( ), writeBuf.begin( ) );
    BOOST_TEST( eq );
}

BOOST_AUTO_TEST_CASE( SetSize_Shrink )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    const size_t blockSize = Stream::BlockDataSize;
    const long long large = static_cast<long long>( blockSize * 4 + 10 );
    s.SetSize( large );
    
    s.SetSize( static_cast<long long>( blockSize ) );
	bool ok1 = ( s.Size( ) == static_cast<long long>( blockSize ) );
    BOOST_TEST( ok1 );
    s.SetSize( 0 );
    bool ok2 = ( s.Size( ) == 0 );
	BOOST_TEST( ok2 );
    
}

BOOST_AUTO_TEST_CASE( ReadOnEmptyStreamReturnsZero )
{
    using namespace Harlinn::Common::Core::IO::Blocks;
    using Stream = BlocksStream;

    Stream s;
    std::array<Byte, 64> buffer;
    std::memset( buffer.data( ), 0xCC, buffer.size( ) );
    auto read = s.Read( buffer.data( ), buffer.size( ) );
    bool ok = ( read == 0 );
    BOOST_TEST( ok );

    BOOST_CHECK_THROW( s.Read( nullptr, 10 ), std::invalid_argument );
    const bool emptyRead = s.Read( nullptr, 0 ) == 0;
    BOOST_TEST( emptyRead );
}


// --run_test=BlocksStreamTests/WriteTest1
BOOST_AUTO_TEST_CASE( WriteTest1 )
{
    
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    auto size = blocksStream.Size( );
    BOOST_CHECK( size == expectedSize );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );

    auto& blocks = blocksStream.Blocks( );
    auto blockCount = blocks.size( );
    BOOST_CHECK( blockCount == 1 );
    auto* block = blocks.Head( );

    Byte* buffer = block->data( );
    BOOST_CHECK( buffer[0] == array1[0] );
    BOOST_CHECK( buffer[1] == array1[1] );
    BOOST_CHECK( buffer[2] == array1[2] );
    BOOST_CHECK( buffer[3] == array2[0] );
    BOOST_CHECK( buffer[4] == array2[1] );
    BOOST_CHECK( buffer[5] == array2[2] );
    BOOST_CHECK( buffer[6] == array3[0] );
    BOOST_CHECK( buffer[7] == array3[1] );
    BOOST_CHECK( buffer[8] == array3[2] );
}

// --run_test=BlocksStreamTests/SetPositionTest1
BOOST_AUTO_TEST_CASE( SetPositionTest1 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    blocksStream.SetPosition( 0 );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == 0 );

}

// --run_test=BlocksStreamTests/SeekTest1
BOOST_AUTO_TEST_CASE( SeekTest1 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    blocksStream.SetPosition( 0 );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == 0 );

    blocksStream.Seek( 0, IO::SeekOrigin::EndOfFile );
    position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );
}

// --run_test=BlocksStreamTests/SeekTest2
BOOST_AUTO_TEST_CASE( SeekTest2 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );

    blocksStream.Seek( -1, IO::SeekOrigin::CurrentPosition );
    position = blocksStream.Position( );
    BOOST_CHECK( position == ( expectedSize - 1 ) );
    blocksStream.Seek( -1, IO::SeekOrigin::CurrentPosition );
    position = blocksStream.Position( );
    BOOST_CHECK( position == ( expectedSize - 2 ) );
}

// --run_test=BlocksStreamTests/SeekTest3
BOOST_AUTO_TEST_CASE( SeekTest3 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );

    blocksStream.Seek( 1, IO::SeekOrigin::StartOfFile );
    position = blocksStream.Position( );
    BOOST_CHECK( position == 1 );
}

// --run_test=BlocksStreamTests/SeekTest4
BOOST_AUTO_TEST_CASE( SeekTest4 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    std::array<Byte, 4> array4{ 4,4,4,4 };
    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );

    blocksStream.Seek( 11, IO::SeekOrigin::StartOfFile );
    position = blocksStream.Position( );
    BOOST_CHECK( position == 11 );
    auto size = blocksStream.Size( );
    BOOST_CHECK( size == 11 );
    blocksStream.Write( array4.data( ), array4.size( ) );
    size = blocksStream.Size( );
    BOOST_CHECK( size == 15 );


}

// --run_test=BlocksStreamTests/SizeTest1
BOOST_AUTO_TEST_CASE( SizeTest1 )
{
    constexpr size_t expectedSize = 1024 * 1024;
    IO::Blocks::Stream blocksStream;
    blocksStream.SetSize( expectedSize );
    auto size = blocksStream.Size( );
    BOOST_CHECK( size == expectedSize );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == 0 );
}

// --run_test=BlocksStreamTests/CanReadTest1
BOOST_AUTO_TEST_CASE( CanReadTest1 )
{
    IO::Blocks::Stream blocksStream;
    auto value = blocksStream.CanRead( );
    BOOST_CHECK( value );
}

// --run_test=BlocksStreamTests/CanWriteTest1
BOOST_AUTO_TEST_CASE( CanWriteTest1 )
{
    IO::Blocks::Stream blocksStream;
    auto value = blocksStream.CanWrite( );
    BOOST_CHECK( value );
}

// --run_test=BlocksStreamTests/CanSeekTest1
BOOST_AUTO_TEST_CASE( CanSeekTest1 )
{
    IO::Blocks::Stream blocksStream;
    auto value = blocksStream.CanSeek( );
    BOOST_CHECK( value );
}


// --run_test=BlocksStreamTests/CanTimeoutTest1
BOOST_AUTO_TEST_CASE( CanTimeoutTest1 )
{
    IO::Blocks::Stream blocksStream;
    auto value = blocksStream.CanTimeout( );
    BOOST_CHECK( value == false );
}

// --run_test=BlocksStreamTests/ReadTest1
BOOST_AUTO_TEST_CASE( ReadTest1 )
{
    std::array<Byte, 3> array1{ 1,1,1 };
    std::array<Byte, 3> array2{ 2,2,2 };
    std::array<Byte, 3> array3{ 3,3,3 };
    std::array<Byte, 3> array1r{ 0,0,0 };
    std::array<Byte, 3> array2r{ 0,0,0 };
    std::array<Byte, 3> array3r{ 0,0,0 };


    auto expectedSize = array1.size( ) + array2.size( ) + array3.size( );

    IO::Blocks::Stream blocksStream;
    blocksStream.Write( array1.data( ), array1.size( ) );
    blocksStream.Write( array2.data( ), array2.size( ) );
    blocksStream.Write( array3.data( ), array3.size( ) );
    auto size = blocksStream.Size( );
    BOOST_CHECK( size == expectedSize );
    auto position = blocksStream.Position( );
    BOOST_CHECK( position == expectedSize );
    blocksStream.SetPosition( 0 );
    position = blocksStream.Position( );
    BOOST_CHECK( position == 0 );
    blocksStream.Read( array1r.data( ), array1r.size( ) );
    blocksStream.Read( array2r.data( ), array2r.size( ) );
    blocksStream.Read( array3r.data( ), array3r.size( ) );
    BOOST_CHECK( array1r == array1 );
    BOOST_CHECK( array2r == array2 );
    BOOST_CHECK( array3r == array3 );
}


// --run_test=BlocksStreamTests/WriteTest2
BOOST_AUTO_TEST_CASE( WriteTest2 )
{
    constexpr size_t BlockDataSize = IO::Blocks::Stream::BlockDataSize;
    constexpr size_t InitialSize = BlockDataSize * 2 + 17;

    std::vector<Byte> vector1( InitialSize, static_cast<Byte>( 1 ) );
    std::vector<Byte> vector2( InitialSize, static_cast<Byte>( 2 ) );

    IO::Blocks::Stream blocksStream;
    std::array<size_t, 5> writeSizes{1,2,3,4,5};
    size_t i = 0;
    while ( i < InitialSize )
    {
        auto* data = vector1.data( );
        auto remaining = InitialSize - i;
        auto writeSize = std::min( writeSizes[i % writeSizes.size( )], remaining );
        blocksStream.Write( &data[i], writeSize );
        i += writeSize;
    }

    auto size = blocksStream.Size( );
    BOOST_CHECK( size == InitialSize );
    blocksStream.SetPosition( 0 );
    blocksStream.Read( vector2.data( ), InitialSize );
    BOOST_CHECK( vector1 == vector2 );
}

// --run_test=BlocksStreamTests/WriteTest3
BOOST_AUTO_TEST_CASE( WriteTest3 )
{
    constexpr size_t BlockDataSize = IO::Blocks::Stream::BlockDataSize;
    constexpr size_t InitialSize = BlockDataSize * 2 + 17;

    std::vector<Byte> vector1( InitialSize, static_cast<Byte>( 1 ) );
    std::vector<Byte> vector2( InitialSize, static_cast<Byte>( 2 ) );
    std::vector<Byte> vector3( InitialSize, static_cast<Byte>( 1 ) );
    std::vector<Byte> vector4( InitialSize, static_cast<Byte>( 4 ) );

    IO::Blocks::Stream blocksStream;
    std::array<size_t, 5> writeSizes{ 1,2,3,4,5 };
    size_t i = 0;
    while ( i < InitialSize )
    {
        auto* data = vector1.data( );
        auto remaining = InitialSize - i;
        auto writeSize = std::min( writeSizes[i % writeSizes.size( )], remaining );
        blocksStream.Write( &data[i], writeSize );
        i += writeSize;
    }

    auto size = blocksStream.Size( );
    BOOST_CHECK( size == InitialSize );
    i = 0;
    while ( i < InitialSize )
    {
        auto* data2 = vector2.data( );
        auto* data3 = vector3.data( );
        auto remaining = InitialSize - i;
        auto writeSize = writeSizes[i % writeSizes.size( )];
        auto numberofBytesToWrite = std::min( writeSize, remaining );
        if ( writeSize < 4 )
        {
            blocksStream.SetPosition( static_cast<Int64>(i) );
            blocksStream.Write( &data2[i], numberofBytesToWrite );
            std::copy_n( &data2[i], numberofBytesToWrite, &data3[i] );
        }
        i += numberofBytesToWrite;
    }

    size = blocksStream.Size( );
    BOOST_CHECK( size == InitialSize );
    blocksStream.SetPosition( 0 );
    blocksStream.Read( vector4.data( ), InitialSize );
    for ( i = 0; i < InitialSize; ++i )
    {
        auto value3 = vector3[i];
        auto value4 = vector4[i];
        if ( value3 != value4 )
        {
            auto remaining = InitialSize - i;
            auto blockOffset = i % BlockDataSize;
            printf( "Difference located at %zu of %zu - remaining %zu, segment size: %zu, segment offset: %zu ,vector3[i]: %d, vector4[i]: %d\n",i, InitialSize, remaining, BlockDataSize, blockOffset,value3, value4 );
            break;
        }
    }

    BOOST_CHECK( vector3 == vector4 );
}


// --run_test=BlocksStreamTests/BoolTest1
BOOST_AUTO_TEST_CASE( BoolTest1 )
{
    constexpr bool value1 = false;
    constexpr bool value2 = true;
    std::optional<bool> optional1;
    std::optional<bool> optional2 = value1;
    std::optional<bool> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/SByteTest1
BOOST_AUTO_TEST_CASE( SByteTest1 )
{
    constexpr SByte value1 = 10;
    constexpr SByte value2 = 100;
    std::optional<SByte> optional1;
    std::optional<SByte> optional2 = value1;
    std::optional<SByte> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/ByteTest1
BOOST_AUTO_TEST_CASE( ByteTest1 )
{
    constexpr Byte value1 = 10;
    constexpr Byte value2 = 100;
    std::optional<Byte> optional1;
    std::optional<Byte> optional2 = value1;
    std::optional<Byte> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/Int16Test1
BOOST_AUTO_TEST_CASE( Int16Test1 )
{
    constexpr Int16 value1 = 10;
    constexpr Int16 value2 = 100;
    std::optional<Int16> optional1;
    std::optional<Int16> optional2 = value1;
    std::optional<Int16> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/UInt16Test1
BOOST_AUTO_TEST_CASE( UInt16Test1 )
{
    constexpr UInt16 value1 = 10;
    constexpr UInt16 value2 = 100;
    std::optional<UInt16> optional1;
    std::optional<UInt16> optional2 = value1;
    std::optional<UInt16> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/Int32Test1
BOOST_AUTO_TEST_CASE( Int32Test1 )
{
    constexpr Int32 value1 = 10;
    constexpr Int32 value2 = 100;
    std::optional<Int32> optional1;
    std::optional<Int32> optional2 = value1;
    std::optional<Int32> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/UInt32Test1
BOOST_AUTO_TEST_CASE( UInt32Test1 )
{
    constexpr UInt32 value1 = 10;
    constexpr UInt32 value2 = 100;
    std::optional<UInt32> optional1;
    std::optional<UInt32> optional2 = value1;
    std::optional<UInt32> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/Int64Test1
BOOST_AUTO_TEST_CASE( Int64Test1 )
{
    constexpr Int64 value1 = 10;
    constexpr Int64 value2 = 100;
    std::optional<Int64> optional1;
    std::optional<Int64> optional2 = value1;
    std::optional<Int64> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/UInt64Test1
BOOST_AUTO_TEST_CASE( UInt64Test1 )
{
    constexpr UInt64 value1 = 10;
    constexpr UInt64 value2 = 100;
    std::optional<UInt64> optional1;
    std::optional<UInt64> optional2 = value1;
    std::optional<UInt64> optional3 = value2;

    IO::Blocks::Stream stream;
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


// --run_test=BlocksStreamTests/SingleTest1
BOOST_AUTO_TEST_CASE( SingleTest1 )
{
    constexpr float value1 = 10;
    constexpr float value2 = 100;
    std::optional<float> optional1;
    std::optional<float> optional2 = value1;
    std::optional<float> optional3 = value2;

    IO::Blocks::Stream stream;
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


// --run_test=BlocksStreamTests/DoubleTest1
BOOST_AUTO_TEST_CASE( DoubleTest1 )
{
    constexpr Double value1 = 10;
    constexpr Double value2 = 100;
    std::optional<Double> optional1;
    std::optional<Double> optional2 = value1;
    std::optional<Double> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/DateTimeTest1
BOOST_AUTO_TEST_CASE( DateTimeTest1 )
{
    DateTime value1( 2020, 1, 10 );
    DateTime value2( 2020, 1, 20 );
    std::optional<DateTime> optional1;
    std::optional<DateTime> optional2 = value1;
    std::optional<DateTime> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/TimeSpanTest1
BOOST_AUTO_TEST_CASE( TimeSpanTest1 )
{
    TimeSpan value1( 2000LL );
    TimeSpan value2( 3000LL );
    std::optional<TimeSpan> optional1;
    std::optional<TimeSpan> optional2 = value1;
    std::optional<TimeSpan> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/GuidTest1
BOOST_AUTO_TEST_CASE( GuidTest1 )
{
    Guid value1( L"{A69ED24E-E20D-4A5A-93AF-828ED3D46119}" );
    Guid value2( L"{4C42B1DB-9209-4EA3-8700-C438789FB47F}" );
    std::optional<Guid> optional1;
    std::optional<Guid> optional2 = value1;
    std::optional<Guid> optional3 = value2;

    IO::Blocks::Stream stream;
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

// --run_test=BlocksStreamTests/StringTest1
BOOST_AUTO_TEST_CASE( StringTest1 )
{
    AnsiString value1( "s1" );
    AnsiString value2( "s2" );

    IO::Blocks::Stream stream;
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


// --run_test=BlocksStreamTests/BoolTest2
BOOST_AUTO_TEST_CASE( BoolTest2 )
{
    std::vector<bool> values1{ true,false };
    std::vector<bool> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == true );
    BOOST_CHECK( values2[1] == false );
}

// --run_test=BlocksStreamTests/BoolTest3
BOOST_AUTO_TEST_CASE( BoolTest3 )
{
    std::vector<bool> values1;
    std::vector<bool> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}


// --run_test=BlocksStreamTests/SByteTest2
BOOST_AUTO_TEST_CASE( SByteTest2 )
{
    std::vector<SByte> values1{ 10,20 };
    std::vector<SByte> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/SByteTest3
BOOST_AUTO_TEST_CASE( SByteTest3 )
{
    std::vector<SByte> values1;
    std::vector<SByte> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/ByteTest2
BOOST_AUTO_TEST_CASE( ByteTest2 )
{
    std::vector<Byte> values1{ 10,20 };
    std::vector<Byte> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/ByteTest3
BOOST_AUTO_TEST_CASE( ByteTest3 )
{
    std::vector<Byte> values1;
    std::vector<Byte> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/Int16Test2
BOOST_AUTO_TEST_CASE( Int16Test2 )
{
    std::vector<Int16> values1{ 10,20 };
    std::vector<Int16> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/Int16Test3
BOOST_AUTO_TEST_CASE( Int16Test3 )
{
    std::vector<Int16> values1;
    std::vector<Int16> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/UInt16Test2
BOOST_AUTO_TEST_CASE( UInt16Test2 )
{
    std::vector<UInt16> values1{ 10,20 };
    std::vector<UInt16> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/UInt16Test3
BOOST_AUTO_TEST_CASE( UInt16Test3 )
{
    std::vector<UInt16> values1;
    std::vector<UInt16> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/Int32Test2
BOOST_AUTO_TEST_CASE( Int32Test2 )
{
    std::vector<Int32> values1{ 10,20 };
    std::vector<Int32> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/Int32Test3
BOOST_AUTO_TEST_CASE( Int32Test3 )
{
    std::vector<Int32> values1;
    std::vector<Int32> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/UInt32Test2
BOOST_AUTO_TEST_CASE( UInt32Test2 )
{
    std::vector<UInt32> values1{ 10,20 };
    std::vector<UInt32> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/UInt32Test3
BOOST_AUTO_TEST_CASE( UInt32Test3 )
{
    std::vector<UInt32> values1;
    std::vector<UInt32> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/Int64Test2
BOOST_AUTO_TEST_CASE( Int64Test2 )
{
    std::vector<Int64> values1{ 10,20 };
    std::vector<Int64> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/Int64Test3
BOOST_AUTO_TEST_CASE( Int64Test3 )
{
    std::vector<Int64> values1;
    std::vector<Int64> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/SByteTest2
BOOST_AUTO_TEST_CASE( UInt64Test2 )
{
    std::vector<UInt64> values1{ 10,20 };
    std::vector<UInt64> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/UInt64Test3
BOOST_AUTO_TEST_CASE( UInt64Test3 )
{
    std::vector<UInt64> values1;
    std::vector<UInt64> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/SingleTest2
BOOST_AUTO_TEST_CASE( SingleTest2 )
{
    std::vector<float> values1{ 10,20 };
    std::vector<float> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/SingleTest3
BOOST_AUTO_TEST_CASE( SingleTest3 )
{
    std::vector<float> values1;
    std::vector<float> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/DoubleTest2
BOOST_AUTO_TEST_CASE( DoubleTest2 )
{
    std::vector<Double> values1{ 10,20 };
    std::vector<Double> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == 10 );
    BOOST_CHECK( values2[1] == 20 );
}

// --run_test=BlocksStreamTests/DoubleTest3
BOOST_AUTO_TEST_CASE( DoubleTest3 )
{
    std::vector<Double> values1;
    std::vector<Double> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/DateTimeTest2
BOOST_AUTO_TEST_CASE( DateTimeTest2 )
{
    std::vector<DateTime> values1{ DateTime( 10LL ),DateTime( 20LL ) };
    std::vector<DateTime> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0].Ticks( ) == 10 );
    BOOST_CHECK( values2[1].Ticks( ) == 20 );
}

// --run_test=BlocksStreamTests/DateTimeTest3
BOOST_AUTO_TEST_CASE( DateTimeTest3 )
{
    std::vector<DateTime> values1;
    std::vector<DateTime> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

// --run_test=BlocksStreamTests/TimeSpanTest2
BOOST_AUTO_TEST_CASE( TimeSpanTest2 )
{
    std::vector<TimeSpan> values1{ TimeSpan( 10LL ),TimeSpan( 20LL ) };
    std::vector<TimeSpan> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0].Ticks( ) == 10 );
    BOOST_CHECK( values2[1].Ticks( ) == 20 );
}

// --run_test=BlocksStreamTests/TimeSpanTest3
BOOST_AUTO_TEST_CASE( TimeSpanTest3 )
{
    std::vector<TimeSpan> values1;
    std::vector<TimeSpan> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}



// --run_test=BlocksStreamTests/GuidTest2
BOOST_AUTO_TEST_CASE( GuidTest2 )
{
    std::vector<Guid> values1{ Guid( L"{67C4E44A-D623-4264-84F8-E7EA902FA441}" ),Guid( L"{5263FE0A-BE9E-4D90-A864-235A64C7171D}" ) };
    std::vector<Guid> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 2 );
    BOOST_CHECK( values2[0] == values1[0] );
    BOOST_CHECK( values2[1] == values1[1] );
}

// --run_test=BlocksStreamTests/GuidTest3
BOOST_AUTO_TEST_CASE( GuidTest3 )
{
    std::vector<Guid> values1;
    std::vector<Guid> values2;

    IO::Blocks::Stream stream;
    IO::BinaryWriter writer( stream );
    writer.Write( values1 );
    stream.SetPosition( 0 );
    IO::BinaryReader reader( stream );

    reader.Read( values2 );
    BOOST_CHECK( values2.size( ) == 0 );
}

BOOST_AUTO_TEST_CASE( ShortReadLoadingRegression )
{
    struct ShortReader
    {
        std::vector<Byte> bytes;
        size_t position = 0;
        long long Read( void* buffer, size_t count )
        {
            const size_t amount = ( std::min )( ( std::min )( count, size_t( 37 ) ), bytes.size( ) - position );
            if ( amount )
            {
                std::memcpy( buffer, bytes.data( ) + position, amount );
                position += amount;
            }
            return static_cast<long long>( amount );
        }
    };
    const auto expected = MakePatternData( BlocksStream::BlockDataSize + 131 );
    ShortReader source{ expected };
    BlocksStream stream;
    const auto read = stream.LoadFrom( source );
    const bool lengthOk = read == static_cast<long long>( expected.size( ) ) && stream.Position( ) == read;
    const bool contentsOk = stream.ToBytes( ) == expected;
    BOOST_TEST( lengthOk );
    BOOST_TEST( contentsOk );
    const Byte extra = 0xA7;
    stream.Write( &extra, 1 );
    const bool appendOk = stream.Size( ) == read + 1 && stream.ToBytes( ).back( ) == extra;
    BOOST_TEST( appendOk );
    BOOST_CHECK_THROW( stream.LoadFrom( stream ), std::invalid_argument );
    const bool preserved = stream.Size( ) == read + 1;
    BOOST_TEST( preserved );
}

BOOST_AUTO_TEST_CASE( InvalidSourceCountsRegression )
{
    struct InvalidReader
    {
        long long result;
        long long Read( void*, size_t ) { return result; }
    };
    BlocksStream stream;
    InvalidReader negative{ -1 };
    InvalidReader tooLarge{ static_cast<long long>( BlocksStream::BlockDataSize + 1 ) };
    BOOST_CHECK_THROW( stream.LoadFrom( negative ), std::ios_base::failure );
    BOOST_CHECK_THROW( stream.LoadFrom( tooLarge ), std::ios_base::failure );
    const bool empty = stream.Size( ) == 0 && stream.Position( ) == 0;
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( OverwritePastPartialTailRegression )
{
    const size_t blockSize = BlocksStream::BlockDataSize;
    auto expected = MakePatternData( blockSize + 15 );
    BlocksStream stream;
    stream.Write( expected.data( ), expected.size( ) );
    const size_t offset = blockSize - 7;
    const auto replacement = MakePatternData( 60 );
    stream.SetPosition( static_cast<long long>( offset ) );
    const auto written = stream.Write( replacement.data( ), replacement.size( ) );
    expected.resize( offset + replacement.size( ) );
    std::copy( replacement.begin( ), replacement.end( ), expected.begin( ) + offset );
    const bool resultOk = written == static_cast<long long>( replacement.size( ) ) && stream.Size( ) == static_cast<long long>( expected.size( ) ) && stream.Position( ) == stream.Size( );
    const bool bytesOk = stream.ToBytes( ) == expected;
    BOOST_TEST( resultOk );
    BOOST_TEST( bytesOk );
}

BOOST_AUTO_TEST_CASE( GrowthZeroesExposedBytesRegression )
{
    BlocksStream stream;
    const size_t blockSize = BlocksStream::BlockDataSize;
    const std::vector<Byte> original( blockSize + 20, 0xED );
    stream.Write( original.data( ), original.size( ) );
    stream.SetSize( 3 );
    stream.SetSize( static_cast<long long>( blockSize + 25 ) );
    auto bytes = stream.ToBytes( );
    const bool prefix = bytes[0] == 0xED && bytes[1] == 0xED && bytes[2] == 0xED;
    const bool zeroes = std::all_of( bytes.begin( ) + 3, bytes.end( ), []( Byte b ) { return b == 0; } );
    BOOST_TEST( prefix );
    BOOST_TEST( zeroes );
    BlocksStream empty;
    empty.SetSize( 5 );
    std::array<Byte, 5> buffer{ 1, 1, 1, 1, 1 };
    const auto count = empty.Read( buffer.data( ), buffer.size( ) );
    const bool readable = count == 5 && std::all_of( buffer.begin( ), buffer.end( ), []( Byte b ) { return b == 0; } );
    BOOST_TEST( readable );
    BOOST_CHECK_THROW( stream.Write( nullptr, 1 ), std::invalid_argument );
    BOOST_CHECK_THROW( stream.Seek( 0, static_cast<BlocksStream::SeekOrigin>( -1 ) ), std::out_of_range );
    const std::array<Byte, 3> oddBytes{ 0x41, 0x00, 0x42 };
    BlocksStream wideStream;
    wideStream.Write( oddBytes.data( ), oddBytes.size( ) );
    const auto wide = wideStream.ToWideString( );
    const auto* raw = reinterpret_cast<const Byte*>( wide.data( ) );
    const bool partialElement = wide.size( ) == 2 && raw[0] == 0x41 && raw[1] == 0 && raw[2] == 0x42 && raw[3] == 0;
    BOOST_TEST( partialElement );
}

BOOST_AUTO_TEST_CASE( BlockAllocationAndLinkRegression )
{
    using namespace IO::Blocks;
    Block::UniquePtr first( Block::Allocate( static_cast<Block*>( nullptr ) ) );
    Block::UniquePtr second( Block::Allocate( nullptr, first.get( ) ) );
    const bool linked = first->Next( ) == second.get( ) && second->Previous( ) == first.get( ) && second->Next( ) == nullptr;
    BOOST_TEST( linked );
    BlockManager manager;
    first->SetNext( nullptr );
    second->SetPrevious( nullptr );
    manager.Append( first.release( ) );
    manager.Append( second.release( ) );
    const bool managed = manager.size( ) == 2 && manager.Head( )->Previous( ) == nullptr && manager.Tail( )->Next( ) == nullptr;
    BOOST_TEST( managed );
    static_assert( std::bidirectional_iterator<BlockManager::iterator> );
    static_assert( std::bidirectional_iterator<BlockManager::const_iterator> );
    BlockManager::iterator iterator;
    iterator = manager.end( );
    --iterator;
    const bool iteratorOk = iterator.operator->( ) == manager.Tail( );
    BOOST_TEST( iteratorOk );
    BOOST_CHECK_THROW( manager.Append( nullptr ), std::invalid_argument );
    manager.Truncate( 1 );
    const bool truncated = manager.size( ) == 1 && manager.Tail( ) == manager.Head( ) && manager.Tail( )->Next( ) == nullptr;
    BOOST_TEST( truncated );
}

BOOST_AUTO_TEST_CASE( MixedOperationsMatchByteVector )
{
    BlocksStream stream;
    std::vector<Byte> expected;
    size_t position = 0;
    UInt32 seed = 0x12345678;
    const auto next = [&seed]( )
    {
        seed = seed * 1664525U + 1013904223U;
        return seed;
    };
    for ( size_t iteration = 0; iteration < 300; ++iteration )
    {
        const auto operation = next( ) % 4;
        if ( operation == 0 )
        {
            position = next( ) % ( 2 * BlocksStream::BlockDataSize + 50 );
            if ( position > expected.size( ) )
            {
                expected.resize( position, 0 );
            }
            stream.SetPosition( static_cast<long long>( position ) );
        }
        else if ( operation == 1 )
        {
            const size_t newSize = next( ) % ( 2 * BlocksStream::BlockDataSize + 50 );
            expected.resize( newSize, 0 );
            position = ( std::min )( position, newSize );
            stream.SetSize( static_cast<long long>( newSize ) );
        }
        else if ( operation == 2 )
        {
            const size_t amount = next( ) % 4000;
            const auto payload = MakePatternData( amount );
            expected.resize( ( std::max )( expected.size( ), position + amount ), 0 );
            std::copy( payload.begin( ), payload.end( ), expected.begin( ) + position );
            const auto written = stream.Write( payload.data( ), payload.size( ) );
            const bool countOk = written == static_cast<long long>( amount );
            BOOST_TEST( countOk );
            position += amount;
        }
        else
        {
            const size_t amount = next( ) % 4000;
            std::vector<Byte> actual( amount );
            const size_t available = ( std::min )( amount, expected.size( ) - position );
            const auto read = stream.Read( actual.data( ), amount );
            const bool readOk = read == static_cast<long long>( available ) && std::equal( actual.begin( ), actual.begin( ) + available, expected.begin( ) + position );
            BOOST_TEST( readOk );
            position += available;
        }
        const bool stateOk = stream.Position( ) == static_cast<long long>( position ) && stream.ToBytes( ) == expected;
        BOOST_TEST( stateOk );
    }
}

BOOST_AUTO_TEST_SUITE_END( )