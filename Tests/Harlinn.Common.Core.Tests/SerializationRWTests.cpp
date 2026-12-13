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
#include "HCCSerializationDataWriter.h"
#include "HCCSerializationDataReader.h"

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::IO::Serialization;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture() {}
        ~LocalFixture() {}
    };

    class ShortWriteStream
    {
    public:
        IO::MemoryStream stream;
        long long Write(const void* data, size_t size)
        {
            return stream.Write(data, (std::min)(size, size_t(1)));
        }
    };
}

BOOST_FIXTURE_TEST_SUITE(SerializationRWTests, LocalFixture)

BOOST_AUTO_TEST_CASE(SerializationReaderUsesItsOwnCrTPBase)
{
    using Reader = Harlinn::Common::Core::IO::Serialization::Internal::SerializationReader<IO::MemoryStream>;
    bool result = std::is_same_v<Reader::Base, IO::BinaryReaderBase<Reader, false, false>>;
    BOOST_TEST(result);
}

BOOST_AUTO_TEST_CASE(SerializationWriterUsesItsOwnCrTPBase)
{
    using Writer = Harlinn::Common::Core::IO::Serialization::Internal::SerializationWriter<IO::MemoryStream>;
    bool result = std::is_same_v<Writer::Base, IO::BinaryWriterBase<Writer, false, false>>;
    BOOST_TEST(result);
}

BOOST_AUTO_TEST_CASE(SerializationWriterHandlesShortWrites)
{
    ShortWriteStream output;
    DataWriter writer(output);
    writer.Write(UInt32(0x12345678));
    writer.Write(WideString(L"short writes"));
    output.stream.SetPosition(0);
    DataReader reader(output.stream);
    auto number = reader.Read<UInt32>();
    auto text = reader.Read<WideString>();
    bool result = number == 0x12345678 && text == L"short writes";
    BOOST_TEST(result);
}

// --run_test=SerializationRWTests/BoolTest1
BOOST_AUTO_TEST_CASE(BoolTest1)
{
    constexpr bool value1 = false;
    constexpr bool value2 = true;
    std::optional<bool> optional1;
    std::optional<bool> optional2 = value1;
    std::optional<bool> optional3 = value2;

    
    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<bool>();
    auto v2 = reader.Read<bool>();
    auto v3 = reader.Read<std::optional<bool>>();
    auto v4 = reader.Read<std::optional<bool>>();
    auto v5 = reader.Read<std::optional<bool>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/SByteTest1
BOOST_AUTO_TEST_CASE(SByteTest1)
{
    constexpr SByte value1 = 10;
    constexpr SByte value2 = 100;
    std::optional<SByte> optional1;
    std::optional<SByte> optional2 = value1;
    std::optional<SByte> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<SByte>();
    auto v2 = reader.Read<SByte>();
    auto v3 = reader.Read<std::optional<SByte>>();
    auto v4 = reader.Read<std::optional<SByte>>();
    auto v5 = reader.Read<std::optional<SByte>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/Int16Test1
BOOST_AUTO_TEST_CASE(Int16Test1)
{
    constexpr Int16 value1 = 10;
    constexpr Int16 value2 = 100;
    std::optional<Int16> optional1;
    std::optional<Int16> optional2 = value1;
    std::optional<Int16> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<Int16>();
    auto v2 = reader.Read<Int16>();
    auto v3 = reader.Read<std::optional<Int16>>();
    auto v4 = reader.Read<std::optional<Int16>>();
    auto v5 = reader.Read<std::optional<Int16>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/UInt16Test1
BOOST_AUTO_TEST_CASE(UInt16Test1)
{
    constexpr UInt16 value1 = 10;
    constexpr UInt16 value2 = 100;
    std::optional<UInt16> optional1;
    std::optional<UInt16> optional2 = value1;
    std::optional<UInt16> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<UInt16>();
    auto v2 = reader.Read<UInt16>();
    auto v3 = reader.Read<std::optional<UInt16>>();
    auto v4 = reader.Read<std::optional<UInt16>>();
    auto v5 = reader.Read<std::optional<UInt16>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/Int32Test1
BOOST_AUTO_TEST_CASE(Int32Test1)
{
    constexpr Int32 value1 = 10;
    constexpr Int32 value2 = 100;
    std::optional<Int32> optional1;
    std::optional<Int32> optional2 = value1;
    std::optional<Int32> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<Int32>();
    auto v2 = reader.Read<Int32>();
    auto v3 = reader.Read<std::optional<Int32>>();
    auto v4 = reader.Read<std::optional<Int32>>();
    auto v5 = reader.Read<std::optional<Int32>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/UInt32Test1
BOOST_AUTO_TEST_CASE(UInt32Test1)
{
    constexpr UInt32 value1 = 10;
    constexpr UInt32 value2 = 100;
    std::optional<UInt32> optional1;
    std::optional<UInt32> optional2 = value1;
    std::optional<UInt32> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<UInt32>();
    auto v2 = reader.Read<UInt32>();
    auto v3 = reader.Read<std::optional<UInt32>>();
    auto v4 = reader.Read<std::optional<UInt32>>();
    auto v5 = reader.Read<std::optional<UInt32>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/Int64Test1
BOOST_AUTO_TEST_CASE(Int64Test1)
{
    constexpr Int64 value1 = 10;
    constexpr Int64 value2 = 100;
    std::optional<Int64> optional1;
    std::optional<Int64> optional2 = value1;
    std::optional<Int64> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<Int64>();
    auto v2 = reader.Read<Int64>();
    auto v3 = reader.Read<std::optional<Int64>>();
    auto v4 = reader.Read<std::optional<Int64>>();
    auto v5 = reader.Read<std::optional<Int64>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/UInt64Test1
BOOST_AUTO_TEST_CASE(UInt64Test1)
{
    constexpr UInt64 value1 = 10;
    constexpr UInt64 value2 = 100;
    std::optional<UInt64> optional1;
    std::optional<UInt64> optional2 = value1;
    std::optional<UInt64> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<UInt64>();
    auto v2 = reader.Read<UInt64>();
    auto v3 = reader.Read<std::optional<UInt64>>();
    auto v4 = reader.Read<std::optional<UInt64>>();
    auto v5 = reader.Read<std::optional<UInt64>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}


// --run_test=SerializationRWTests/SingleTest1
BOOST_AUTO_TEST_CASE(SingleTest1)
{
    constexpr float value1 = 10;
    constexpr float value2 = 100;
    std::optional<float> optional1;
    std::optional<float> optional2 = value1;
    std::optional<float> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<float>();
    auto v2 = reader.Read<float>();
    auto v3 = reader.Read<std::optional<float>>();
    auto v4 = reader.Read<std::optional<float>>();
    auto v5 = reader.Read<std::optional<float>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}


// --run_test=SerializationRWTests/DoubleTest1
BOOST_AUTO_TEST_CASE(DoubleTest1)
{
    constexpr Double value1 = 10;
    constexpr Double value2 = 100;
    std::optional<Double> optional1;
    std::optional<Double> optional2 = value1;
    std::optional<Double> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<Double>();
    auto v2 = reader.Read<Double>();
    auto v3 = reader.Read<std::optional<Double>>();
    auto v4 = reader.Read<std::optional<Double>>();
    auto v5 = reader.Read<std::optional<Double>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/DateTimeTest1
BOOST_AUTO_TEST_CASE(DateTimeTest1)
{
    DateTime value1(2020, 1, 10);
    DateTime value2(2020, 1, 20);
    std::optional<DateTime> optional1;
    std::optional<DateTime> optional2 = value1;
    std::optional<DateTime> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<DateTime>();
    auto v2 = reader.Read<DateTime>();
    auto v3 = reader.Read<std::optional<DateTime>>();
    auto v4 = reader.Read<std::optional<DateTime>>();
    auto v5 = reader.Read<std::optional<DateTime>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/TimeSpanTest1
BOOST_AUTO_TEST_CASE(TimeSpanTest1)
{
    TimeSpan value1(2000LL);
    TimeSpan value2(3000LL);
    std::optional<TimeSpan> optional1;
    std::optional<TimeSpan> optional2 = value1;
    std::optional<TimeSpan> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<TimeSpan>();
    auto v2 = reader.Read<TimeSpan>();
    auto v3 = reader.Read<std::optional<TimeSpan>>();
    auto v4 = reader.Read<std::optional<TimeSpan>>();
    auto v5 = reader.Read<std::optional<TimeSpan>>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}


// --run_test=SerializationRWTests/GuidTest1
BOOST_AUTO_TEST_CASE(GuidTest1)
{
    Guid value1(L"{A69ED24E-E20D-4A5A-93AF-828ED3D46119}");
    Guid value2(L"{4C42B1DB-9209-4EA3-8700-C438789FB47F}");
    std::optional<Guid> optional1;
    std::optional<Guid> optional2 = value1;
    std::optional<Guid> optional3 = value2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    writer.Write(optional1);
    writer.Write(optional2);
    writer.Write(optional3);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<Guid>();
    auto v2 = reader.Read<Guid>();
    auto v3 = reader.Read<std::optional<Guid>>();
    auto v4 = reader.Read<std::optional<Guid>>();
    auto v5 = reader.Read<std::optional<Guid>>();


    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
    BOOST_CHECK(v3.has_value() == false);
    BOOST_CHECK(v4.has_value());
    BOOST_CHECK(v4.value() == value1);
    BOOST_CHECK(v5.has_value());
    BOOST_CHECK(v5.value() == value2);
}

// --run_test=SerializationRWTests/StringTest1
BOOST_AUTO_TEST_CASE(StringTest1)
{
    WideString value1(L"s1");
    WideString value2(L"s2");

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(value1);
    writer.Write(value2);
    stream.SetPosition(0);
    DataReader reader(stream);

    auto v1 = reader.Read<WideString>();
    auto v2 = reader.Read<WideString>();
    BOOST_CHECK(value1 == v1);
    BOOST_CHECK(value2 == v2);
}

// --run_test=SerializationRWTests/BoolTest2
BOOST_AUTO_TEST_CASE(BoolTest2)
{
    std::vector<bool> values1{ true,false };
    std::vector<bool> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == true);
    BOOST_CHECK(values2[1] == false);
}


// --run_test=SerializationRWTests/BoolTest3
BOOST_AUTO_TEST_CASE(BoolTest3)
{
    std::vector<bool> values1;
    std::vector<bool> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/SByteTest2
BOOST_AUTO_TEST_CASE(SByteTest2)
{
    std::vector<SByte> values1{ 10,20 };
    std::vector<SByte> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/SByteTest3
BOOST_AUTO_TEST_CASE(SByteTest3)
{
    std::vector<SByte> values1;
    std::vector<SByte> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/ByteTest2
BOOST_AUTO_TEST_CASE(ByteTest2)
{
    std::vector<Byte> values1{ 10,20 };
    std::vector<Byte> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/ByteTest3
BOOST_AUTO_TEST_CASE(ByteTest3)
{
    std::vector<Byte> values1;
    std::vector<Byte> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/Int16Test2
BOOST_AUTO_TEST_CASE(Int16Test2)
{
    std::vector<Int16> values1{ 10,20 };
    std::vector<Int16> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/Int16Test3
BOOST_AUTO_TEST_CASE(Int16Test3)
{
    std::vector<Int16> values1;
    std::vector<Int16> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/UInt16Test2
BOOST_AUTO_TEST_CASE(UInt16Test2)
{
    std::vector<UInt16> values1{ 10,20 };
    std::vector<UInt16> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/UInt16Test3
BOOST_AUTO_TEST_CASE(UInt16Test3)
{
    std::vector<UInt16> values1;
    std::vector<UInt16> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/Int32Test2
BOOST_AUTO_TEST_CASE(Int32Test2)
{
    std::vector<Int32> values1{ 10,20 };
    std::vector<Int32> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/Int32Test3
BOOST_AUTO_TEST_CASE(Int32Test3)
{
    std::vector<Int32> values1;
    std::vector<Int32> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/UInt32Test2
BOOST_AUTO_TEST_CASE(UInt32Test2)
{
    std::vector<UInt32> values1{ 10,20 };
    std::vector<UInt32> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/UInt32Test3
BOOST_AUTO_TEST_CASE(UInt32Test3)
{
    std::vector<UInt32> values1;
    std::vector<UInt32> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/Int64Test2
BOOST_AUTO_TEST_CASE(Int64Test2)
{
    std::vector<Int64> values1{ 10,20 };
    std::vector<Int64> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/Int64Test3
BOOST_AUTO_TEST_CASE(Int64Test3)
{
    std::vector<Int64> values1;
    std::vector<Int64> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/SByteTest2
BOOST_AUTO_TEST_CASE(UInt64Test2)
{
    std::vector<UInt64> values1{ 10,20 };
    std::vector<UInt64> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/UInt64Test3
BOOST_AUTO_TEST_CASE(UInt64Test3)
{
    std::vector<UInt64> values1;
    std::vector<UInt64> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/SingleTest2
BOOST_AUTO_TEST_CASE(SingleTest2)
{
    std::vector<float> values1{ 10,20 };
    std::vector<float> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/SingleTest3
BOOST_AUTO_TEST_CASE(SingleTest3)
{
    std::vector<float> values1;
    std::vector<float> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/DoubleTest2
BOOST_AUTO_TEST_CASE(DoubleTest2)
{
    std::vector<Double> values1{ 10,20 };
    std::vector<Double> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == 10);
    BOOST_CHECK(values2[1] == 20);
}

// --run_test=SerializationRWTests/DoubleTest3
BOOST_AUTO_TEST_CASE(DoubleTest3)
{
    std::vector<Double> values1;
    std::vector<Double> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/DateTimeTest2
BOOST_AUTO_TEST_CASE(DateTimeTest2)
{
    std::vector<DateTime> values1{ DateTime(10LL),DateTime(20LL) };
    std::vector<DateTime> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0].Ticks() == 10);
    BOOST_CHECK(values2[1].Ticks() == 20);
}

// --run_test=SerializationRWTests/DateTimeTest3
BOOST_AUTO_TEST_CASE(DateTimeTest3)
{
    std::vector<DateTime> values1;
    std::vector<DateTime> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}

// --run_test=SerializationRWTests/TimeSpanTest2
BOOST_AUTO_TEST_CASE(TimeSpanTest2)
{
    std::vector<TimeSpan> values1{ TimeSpan(10LL),TimeSpan(20LL) };
    std::vector<TimeSpan> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0].Ticks() == 10);
    BOOST_CHECK(values2[1].Ticks() == 20);
}

// --run_test=SerializationRWTests/TimeSpanTest3
BOOST_AUTO_TEST_CASE(TimeSpanTest3)
{
    std::vector<TimeSpan> values1;
    std::vector<TimeSpan> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}



// --run_test=SerializationRWTests/GuidTest2
BOOST_AUTO_TEST_CASE(GuidTest2)
{
    std::vector<Guid> values1{ Guid(L"{67C4E44A-D623-4264-84F8-E7EA902FA441}"),Guid(L"{5263FE0A-BE9E-4D90-A864-235A64C7171D}") };
    std::vector<Guid> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == values1[0]);
    BOOST_CHECK(values2[1] == values1[1]);
}

// --run_test=SerializationRWTests/GuidTest3
BOOST_AUTO_TEST_CASE(GuidTest3)
{
    std::vector<Guid> values1;
    std::vector<Guid> values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 0);
}


// --run_test=SerializationRWTests/BoolTest4
BOOST_AUTO_TEST_CASE(BoolTest4)
{
    using Type = bool;
    using ArrayType = std::array<Type, 2>;
    constexpr Type testValue_1 = true;
    constexpr Type testValue_2 = false;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == testValue_1);
    BOOST_CHECK(values2[1] == testValue_2);
}

// --run_test=SerializationRWTests/BoolTest5
BOOST_AUTO_TEST_CASE(BoolTest5)
{
    using Type = bool;
    using ArrayType = Type[2];
    constexpr Type testValue_1 = true;
    constexpr Type testValue_2 = false;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2[0] == testValue_1);
    BOOST_CHECK(values2[1] == testValue_2);
}

// --run_test=SerializationRWTests/SByteTest4
BOOST_AUTO_TEST_CASE(SByteTest4)
{
    using Type = SByte;
    using ArrayType = std::array<Type, 2>;
    constexpr Type testValue_1 = 10;
    constexpr Type testValue_2 = 20;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2.size() == 2);
    BOOST_CHECK(values2[0] == testValue_1);
    BOOST_CHECK(values2[1] == testValue_2);
}

// --run_test=SerializationRWTests/SByteTest5
BOOST_AUTO_TEST_CASE(SByteTest5)
{
    using Type = SByte;
    using ArrayType = Type[2];
    constexpr Type testValue_1 = 10;
    constexpr Type testValue_2 = 20;
    ArrayType values1{ testValue_1,testValue_2 };
    ArrayType values2;

    IO::MemoryStream stream;
    DataWriter writer(stream);
    writer.Write(values1);
    stream.SetPosition(0);
    DataReader reader(stream);

    reader.Read(values2);
    BOOST_CHECK(values2[0] == testValue_1);
    BOOST_CHECK(values2[1] == testValue_2);
}


BOOST_AUTO_TEST_SUITE_END()