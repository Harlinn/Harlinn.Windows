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

// Compiled with /clr:netcore. Uses System.IO.BinaryReader/BinaryWriter together with
// Harlinn.Common.Core.Net.IO.BinaryReaderExtensions/BinaryWriterExtensions to produce and
// verify the payloads. The native C++ side of the same payloads, and the payload layout,
// is in Tests\Harlinn.Common.Core.Net.Interop.Tests\BinaryInteropTests.cpp; both files
// must be kept in sync. Loading this DLL from the native test executable makes ijwhost
// start the .NET 10 runtime.

#include "DotNetBridge.h"
#include <cstring>
#include <msclr/marshal_cppstd.h>

using namespace System;
using namespace System::IO;
using namespace System::Collections::Generic;

namespace NetIO = Harlinn::Common::Core::Net::IO;
using NetCurrency = Harlinn::Common::Core::Net::Currency;

namespace InteropTests
{
    namespace Managed
    {
        public enum class TestEnum : Int32
        {
            First = 1,
            Second = 2
        };

        public enum class ByteEnum : Byte
        {
            Value = 0xA5
        };

        ref class Expected abstract sealed
        {
        public:
            static initonly Int64 TimeSpanTicks = 1234567890123LL;
            static initonly Int64 CurrencyScaled = 1234567LL;
            static initonly Int64 PreciseTicksOffset = 1234567LL;

            static DateTime Date( )
            {
                return DateTime( 2024, 2, 29, 13, 45, 30, DateTimeKind::Utc );
            }
            static DateTime PreciseDate( )
            {
                return DateTime( Date( ).Ticks + PreciseTicksOffset, DateTimeKind::Utc );
            }
            static TimeSpan Duration( )
            {
                return TimeSpan( TimeSpanTicks );
            }
            static NetCurrency Currency( )
            {
                return NetCurrency::FromScaled( CurrencyScaled );
            }
            static System::Guid Guid( )
            {
                return System::Guid( UInt32( 0xA69ED24E ), UInt16( 0xE20D ), UInt16( 0x4A5A ),
                    Byte( 0x93 ), Byte( 0xAF ), Byte( 0x82 ), Byte( 0x8E ), Byte( 0xD3 ), Byte( 0xD4 ), Byte( 0x61 ), Byte( 0x19 ) );
            }
            static String^ Utf8Text( )
            {
                return gcnew String( L"Hello, \u00E6\u00F8\u00E5 \u20AC \U0001F600" );
            }
            static String^ WideText( )
            {
                return gcnew String( L"Wide \u00E6\u00F8\u00E5 \u20AC \U0001F600" );
            }
            static String^ LoneSurrogateText( )
            {
                return gcnew String( gcnew array<wchar_t>{ L'A', wchar_t( 0xD800 ), L'B' } );
            }
            static array<UInt64>^ SevenBitValues( )
            {
                return gcnew array<UInt64>{ 0ULL, 127ULL, 128ULL, 300ULL, ( 1ULL << 56 ) - 1, 1ULL << 56,
                    ( 1ULL << 63 ) - 1, 1ULL << 63, UInt64::MaxValue };
            }
            static array<Byte>^ SevenBitBytes( )
            {
                auto result = gcnew array<Byte>( 200 );
                for ( int i = 0; i < result->Length; ++i )
                {
                    result[i] = Byte( i );
                }
                return result;
            }
        };

        ref class Checker abstract sealed
        {
        public:
            static void Check( bool condition, String^ description )
            {
                if ( !condition )
                {
                    throw gcnew InvalidDataException( "Mismatch: " + description );
                }
            }

            generic<typename T>
            static bool ArrayEquals( array<T>^ actual, array<T>^ expected )
            {
                if ( actual == nullptr || actual->Length != expected->Length )
                {
                    return false;
                }
                auto comparer = EqualityComparer<T>::Default;
                for ( int i = 0; i < actual->Length; ++i )
                {
                    if ( !comparer->Equals( actual[i], expected[i] ) )
                    {
                        return false;
                    }
                }
                return true;
            }
        };

        ref class Payloads abstract sealed
        {
        public:
            static void WriteStandard( BinaryWriter^ writer )
            {
                writer->Write( true );
                writer->Write( false );
                writer->Write( SByte( -42 ) );
                writer->Write( Byte( 0xA5 ) );
                writer->Write( Int16( -1234 ) );
                writer->Write( UInt16( 0xABCD ) );
                writer->Write( Int32( -1234567 ) );
                writer->Write( UInt32( 0x89ABCDEF ) );
                writer->Write( Int64::MinValue );
                writer->Write( UInt64::MaxValue );
                writer->Write( 3.25f );
                writer->Write( -123.5 );
                NetIO::BinaryWriterExtensions::WriteWideChar( writer, wchar_t( 0x20AC ) );
                NetIO::BinaryWriterExtensions::Write<TestEnum>( writer, TestEnum::Second );
                NetIO::BinaryWriterExtensions::Write<ByteEnum>( writer, ByteEnum::Value );
                NetIO::BinaryWriterExtensions::Write( writer, Expected::Date( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Expected::PreciseDate( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Expected::Duration( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Expected::Currency( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Expected::Guid( ) );
                writer->Write( Expected::Utf8Text( ) );
                writer->Write( String::Empty );
                NetIO::BinaryWriterExtensions::WriteWideString( writer, Expected::WideText( ) );
                NetIO::BinaryWriterExtensions::WriteWideString( writer, Expected::LoneSurrogateText( ) );
                NetIO::BinaryWriterExtensions::WriteWideString( writer, String::Empty );
                NetIO::BinaryWriterExtensions::Write( writer, Nullable<Int32>( 42 ) );
                NetIO::BinaryWriterExtensions::Write( writer, Nullable<Int32>( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Nullable<double>( 1.5 ) );
                NetIO::BinaryWriterExtensions::Write( writer, Nullable<DateTime>( ) );
                NetIO::BinaryWriterExtensions::Write( writer, Nullable<System::Guid>( Expected::Guid( ) ) );
                NetIO::BinaryWriterExtensions::Write<TestEnum>( writer, Nullable<TestEnum>( TestEnum::First ) );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<Byte>{ 0, 1, 127, 128, 255 } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<bool>{ true, false, true } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<Int32>{ -1, 0, Int32::MaxValue } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<UInt64>{ 0ULL, UInt64::MaxValue } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<double>{ 1.25, -2.5 } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<System::Guid>{ Expected::Guid( ) } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<DateTime>{ Expected::Date( ), Expected::PreciseDate( ) } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<TimeSpan>{ Expected::Duration( ) } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<NetCurrency>{ Expected::Currency( ) } );
                NetIO::BinaryWriterExtensions::WriteArray( writer, gcnew array<Int16>( 0 ) );
                NetIO::BinaryWriterExtensions::WriteArray<TestEnum>( writer, gcnew array<TestEnum>{ TestEnum::First, TestEnum::Second } );
            }

            static void VerifyStandard( BinaryReader^ reader )
            {
                Checker::Check( reader->ReadBoolean( ) == true, "bool true" );
                Checker::Check( reader->ReadBoolean( ) == false, "bool false" );
                Checker::Check( reader->ReadSByte( ) == -42, "SByte" );
                Checker::Check( reader->ReadByte( ) == 0xA5, "Byte" );
                Checker::Check( reader->ReadInt16( ) == -1234, "Int16" );
                Checker::Check( reader->ReadUInt16( ) == 0xABCD, "UInt16" );
                Checker::Check( reader->ReadInt32( ) == -1234567, "Int32" );
                Checker::Check( reader->ReadUInt32( ) == 0x89ABCDEF, "UInt32" );
                Checker::Check( reader->ReadInt64( ) == Int64::MinValue, "Int64" );
                Checker::Check( reader->ReadUInt64( ) == UInt64::MaxValue, "UInt64" );
                Checker::Check( reader->ReadSingle( ) == 3.25f, "float" );
                Checker::Check( reader->ReadDouble( ) == -123.5, "double" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadWideChar( reader ) == wchar_t( 0x20AC ), "wchar_t" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadEnum<TestEnum>( reader ) == TestEnum::Second, "Int32 enum" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadEnum<ByteEnum>( reader ) == ByteEnum::Value, "Byte enum" );
                auto date = NetIO::BinaryReaderExtensions::ReadDateTime( reader );
                Checker::Check( date.Ticks == Expected::Date( ).Ticks && date.Kind == DateTimeKind::Utc, "DateTime" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadDateTime( reader ).Ticks == Expected::PreciseDate( ).Ticks, "precise DateTime" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadTimeSpan( reader ).Ticks == Expected::TimeSpanTicks, "TimeSpan" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadCurrency( reader ).ToScaled( ) == Expected::CurrencyScaled, "Currency" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadGuid( reader ).Equals( Expected::Guid( ) ), "Guid" );
                Checker::Check( String::Equals( reader->ReadString( ), Expected::Utf8Text( ) ), "UTF-8 string" );
                Checker::Check( String::Equals( reader->ReadString( ), String::Empty ), "empty UTF-8 string" );
                Checker::Check( String::Equals( NetIO::BinaryReaderExtensions::ReadWideString( reader ), Expected::WideText( ) ), "wide string" );
                Checker::Check( String::Equals( NetIO::BinaryReaderExtensions::ReadWideString( reader ), Expected::LoneSurrogateText( ) ), "wide string with lone surrogate" );
                Checker::Check( String::Equals( NetIO::BinaryReaderExtensions::ReadWideString( reader ), String::Empty ), "empty wide string" );
                auto optionalInt = NetIO::BinaryReaderExtensions::ReadNullableInt32( reader );
                Checker::Check( optionalInt.HasValue && optionalInt.Value == 42, "optional Int32 with value" );
                Checker::Check( !NetIO::BinaryReaderExtensions::ReadNullableInt32( reader ).HasValue, "empty optional Int32" );
                auto optionalDouble = NetIO::BinaryReaderExtensions::ReadNullableDouble( reader );
                Checker::Check( optionalDouble.HasValue && optionalDouble.Value == 1.5, "optional double" );
                Checker::Check( !NetIO::BinaryReaderExtensions::ReadNullableDateTime( reader ).HasValue, "empty optional DateTime" );
                auto optionalGuid = NetIO::BinaryReaderExtensions::ReadNullableGuid( reader );
                Checker::Check( optionalGuid.HasValue && optionalGuid.Value.Equals( Expected::Guid( ) ), "optional Guid" );
                auto optionalEnum = NetIO::BinaryReaderExtensions::ReadNullableEnum<TestEnum>( reader );
                Checker::Check( optionalEnum.HasValue && optionalEnum.Value == TestEnum::First, "optional enum" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadByteArray( reader ), gcnew array<Byte>{ 0, 1, 127, 128, 255 } ), "Byte array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadBooleanArray( reader ), gcnew array<bool>{ true, false, true } ), "bool array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadInt32Array( reader ), gcnew array<Int32>{ -1, 0, Int32::MaxValue } ), "Int32 array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadUInt64Array( reader ), gcnew array<UInt64>{ 0ULL, UInt64::MaxValue } ), "UInt64 array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadDoubleArray( reader ), gcnew array<double>{ 1.25, -2.5 } ), "double array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadGuidArray( reader ), gcnew array<System::Guid>{ Expected::Guid( ) } ), "Guid array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadDateTimeArray( reader ), gcnew array<DateTime>{ Expected::Date( ), Expected::PreciseDate( ) } ), "DateTime array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadTimeSpanArray( reader ), gcnew array<TimeSpan>{ Expected::Duration( ) } ), "TimeSpan array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadCurrencyArray( reader ), gcnew array<NetCurrency>{ Expected::Currency( ) } ), "Currency array" );
                Checker::Check( NetIO::BinaryReaderExtensions::ReadInt16Array( reader )->Length == 0, "empty Int16 array" );
                Checker::Check( Checker::ArrayEquals( NetIO::BinaryReaderExtensions::ReadEnumArray<TestEnum>( reader ), gcnew array<TestEnum>{ TestEnum::First, TestEnum::Second } ), "enum array" );
                Checker::Check( reader->BaseStream->Position == reader->BaseStream->Length, "end of payload" );
            }

            static void WriteSevenBit( BinaryWriter^ writer )
            {
                for each ( UInt64 value in Expected::SevenBitValues( ) )
                {
                    NetIO::BinaryWriterExtensions::Write7BitEncodedUInt64( writer, value );
                }
                writer->Write7BitEncodedInt64( Int64::MaxValue );
                NetIO::BinaryWriterExtensions::Write7BitEncodedSize( writer, 3 );
                writer->Write( Int32( 1 ) );
                writer->Write( Int32( -2 ) );
                writer->Write( Int32( 3 ) );
                auto bytes = Expected::SevenBitBytes( );
                NetIO::BinaryWriterExtensions::Write7BitEncodedSize( writer, bytes->Length );
                writer->Write( bytes );
                NetIO::BinaryWriterExtensions::Write7BitEncodedSize( writer, 2 );
                writer->Write( true );
                writer->Write( false );
                writer->Write( gcnew String( L'x', 200 ) );
                NetIO::BinaryWriterExtensions::WriteWideString( writer, gcnew String( wchar_t( 0x00E6 ), 100 ) );
                writer->Write( false );
            }

            static void VerifySevenBit( BinaryReader^ reader )
            {
                for each ( UInt64 value in Expected::SevenBitValues( ) )
                {
                    Checker::Check( NetIO::BinaryReaderExtensions::Read7BitEncodedUInt64( reader ) == value, "7-bit UInt64 " + value.ToString( ) );
                }
                Checker::Check( reader->Read7BitEncodedInt64( ) == Int64::MaxValue, "BinaryReader.Read7BitEncodedInt64" );
                Checker::Check( NetIO::BinaryReaderExtensions::Read7BitEncodedSize( reader ) == 3, "7-bit Int32 vector size" );
                Checker::Check( reader->ReadInt32( ) == 1 && reader->ReadInt32( ) == -2 && reader->ReadInt32( ) == 3, "Int32 vector" );
                auto byteCount = NetIO::BinaryReaderExtensions::Read7BitEncodedSize( reader );
                Checker::Check( Checker::ArrayEquals( reader->ReadBytes( byteCount ), Expected::SevenBitBytes( ) ), "Byte vector" );
                Checker::Check( NetIO::BinaryReaderExtensions::Read7BitEncodedSize( reader ) == 2, "7-bit bool vector size" );
                Checker::Check( reader->ReadBoolean( ) == true && reader->ReadBoolean( ) == false, "bool vector" );
                Checker::Check( String::Equals( reader->ReadString( ), gcnew String( L'x', 200 ) ), "long UTF-8 string" );
                Checker::Check( String::Equals( NetIO::BinaryReaderExtensions::ReadWideString( reader ), gcnew String( wchar_t( 0x00E6 ), 100 ) ), "long wide string" );
                Checker::Check( reader->ReadBoolean( ) == false, "empty optional vector" );
                Checker::Check( reader->BaseStream->Position == reader->BaseStream->Length, "end of payload" );
            }
        };

        delegate void WriteAction( BinaryWriter^ writer );
        delegate void VerifyAction( BinaryReader^ reader );

        static std::string ToStdString( Exception^ exception )
        {
            return msclr::interop::marshal_as<std::string>( exception->GetType( )->Name + ": " + exception->Message );
        }

        static std::string Write( WriteAction^ action, std::vector<unsigned char>& payload )
        {
            try
            {
                auto stream = gcnew MemoryStream( );
                auto writer = gcnew BinaryWriter( stream );
                action( writer );
                writer->Flush( );
                auto bytes = stream->ToArray( );
                payload.resize( static_cast<size_t>( bytes->Length ) );
                if ( bytes->Length )
                {
                    pin_ptr<Byte> pinned = &bytes[0];
                    std::memcpy( payload.data( ), pinned, payload.size( ) );
                }
                return { };
            }
            catch ( Exception^ exception )
            {
                return ToStdString( exception );
            }
        }

        static std::string Verify( VerifyAction^ action, const std::vector<unsigned char>& payload )
        {
            try
            {
                auto bytes = gcnew array<Byte>( static_cast<int>( payload.size( ) ) );
                if ( bytes->Length )
                {
                    pin_ptr<Byte> pinned = &bytes[0];
                    std::memcpy( pinned, payload.data( ), payload.size( ) );
                }
                auto reader = gcnew BinaryReader( gcnew MemoryStream( bytes, false ) );
                action( reader );
                return { };
            }
            catch ( Exception^ exception )
            {
                return ToStdString( exception );
            }
        }
    }

    std::string WriteStandardPayloadWithDotNet( std::vector<unsigned char>& payload )
    {
        return Managed::Write( gcnew Managed::WriteAction( &Managed::Payloads::WriteStandard ), payload );
    }

    std::string VerifyStandardPayloadWithDotNet( const std::vector<unsigned char>& payload )
    {
        return Managed::Verify( gcnew Managed::VerifyAction( &Managed::Payloads::VerifyStandard ), payload );
    }

    std::string WriteSevenBitPayloadWithDotNet( std::vector<unsigned char>& payload )
    {
        return Managed::Write( gcnew Managed::WriteAction( &Managed::Payloads::WriteSevenBit ), payload );
    }

    std::string VerifySevenBitPayloadWithDotNet( const std::vector<unsigned char>& payload )
    {
        return Managed::Verify( gcnew Managed::VerifyAction( &Managed::Payloads::VerifySevenBit ), payload );
    }

    std::string DotNetRuntimeVersion( )
    {
        return msclr::interop::marshal_as<std::string>( System::Runtime::InteropServices::RuntimeInformation::FrameworkDescription );
    }
}
