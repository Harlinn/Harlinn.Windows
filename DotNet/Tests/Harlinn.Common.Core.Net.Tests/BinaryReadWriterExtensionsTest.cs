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
using System;
using System.IO;
using Harlinn.Common.Core.Net.IO;

namespace Harlinn.Common.Core.Net.Tests
{

    [TestClass]
    public class BinaryReadWriterExtensionsTest
    {
        [TestMethod]
        public void TestSizeMethod()
        {
            var expected = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteSize(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value = reader.ReadSize();
            Assert.AreEqual(expected, value);
        }

        [TestMethod]
        public void TestNegativeSizeIsRejected()
        {
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            Assert.ThrowsExactly<ArgumentOutOfRangeException>(() => writer.WriteSize(-1));
            writer.Write(-1);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            Assert.ThrowsExactly<InvalidDataException>(() => reader.ReadSize());
        }

        [TestMethod]
        public void Test7BitEncodedUInt64MatchesCppEncoding()
        {
            ulong[] values = [0, 1, 127, 128, 16383, 16384, (1UL << 56) - 1, 1UL << 56, (1UL << 63) - 1, 1UL << 63, ulong.MaxValue];
            int[] expectedSizes = [1, 1, 1, 2, 2, 3, 8, 9, 9, 9, 9];
            for (int i = 0; i < values.Length; i++)
            {
                var stream = new MemoryStream();
                var writer = new BinaryWriter(stream);
                writer.Write7BitEncodedUInt64(values[i]);
                writer.Flush();
                Assert.AreEqual(expectedSizes[i], (int)stream.Length);
                stream.Position = 0;
                var reader = new BinaryReader(stream);
                Assert.AreEqual(values[i], reader.Read7BitEncodedUInt64());
            }

            var maxStream = new MemoryStream();
            new BinaryWriter(maxStream).Write7BitEncodedUInt64(ulong.MaxValue);
            CollectionAssert.AreEqual(new byte[] { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF }, maxStream.ToArray());
        }

        [TestMethod]
        public void Test7BitEncodedSizeMethod()
        {
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write7BitEncodedSize(300);
            writer.Write7BitEncodedUInt64((ulong)int.MaxValue + 1);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            Assert.AreEqual(300, reader.Read7BitEncodedSize());
            Assert.ThrowsExactly<InvalidDataException>(() => reader.Read7BitEncodedSize());
        }

        [TestMethod]
        public void TestWideStringMethod()
        {
            string[] values = ["", "Hello", "\u00e6\u00f8\u00e5 \u20ac \U0001F600", "lone \ud800 surrogate"];
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            foreach (var value in values)
            {
                writer.WriteWideString(value);
            }
            writer.WriteWideChar('\u20ac');
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            foreach (var value in values)
            {
                Assert.AreEqual(value, reader.ReadWideString());
            }
            Assert.AreEqual('\u20ac', reader.ReadWideChar());
            Assert.AreEqual(stream.Length, stream.Position);
        }

        [TestMethod]
        public void TestWideStringRejectsInvalidData()
        {
            var oddStream = new MemoryStream([3, 0x41, 0x00, 0x42]);
            Assert.ThrowsExactly<InvalidDataException>(() => new BinaryReader(oddStream).ReadWideString());
            var truncatedStream = new MemoryStream([4, 0x41, 0x00]);
            Assert.ThrowsExactly<EndOfStreamException>(() => new BinaryReader(truncatedStream).ReadWideString());
        }

        [TestMethod]
        public void TestTruncatedByteArrayAndGuidAreRejected()
        {
            var arrayStream = new MemoryStream([4, 0, 0, 0, 1, 2]);
            Assert.ThrowsExactly<EndOfStreamException>(() => new BinaryReader(arrayStream).ReadByteArray());
            var guidStream = new MemoryStream(new byte[15]);
            Assert.ThrowsExactly<EndOfStreamException>(() => new BinaryReader(guidStream).ReadGuid());
        }

        [TestMethod]
        public void TestNullableBooleanMethod()
        {
            bool? expected1 = null;
            bool? expected2 = true;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableBoolean();
            var value2 = reader.ReadNullableBoolean();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableSByteMethod()
        {
            sbyte? expected1 = null;
            sbyte? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableSByte();
            var value2 = reader.ReadNullableSByte();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableByteMethod()
        {
            byte? expected1 = null;
            byte? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableByte();
            var value2 = reader.ReadNullableByte();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableInt16Method()
        {
            short? expected1 = null;
            short? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableInt16();
            var value2 = reader.ReadNullableInt16();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableUInt16Method()
        {
            ushort? expected1 = null;
            ushort? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableUInt16();
            var value2 = reader.ReadNullableUInt16();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableInt32Method()
        {
            int? expected1 = null;
            int? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableInt32();
            var value2 = reader.ReadNullableInt32();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableUInt32Method()
        {
            uint? expected1 = null;
            uint? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableUInt32();
            var value2 = reader.ReadNullableUInt32();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableInt64Method()
        {
            long? expected1 = null;
            long? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableInt64();
            var value2 = reader.ReadNullableInt64();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableUInt64Method()
        {
            ulong? expected1 = null;
            ulong? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableUInt64();
            var value2 = reader.ReadNullableUInt64();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        public enum TestEnum
        {
            First,
            Second,
            Third,
            Fourth
        }

        [TestMethod]
        public void TestNullableEnumMethod()
        {
            TestEnum? expected1 = null;
            TestEnum? expected2 = TestEnum.Second;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableEnum<TestEnum>();
            var value2 = reader.ReadNullableEnum<TestEnum>();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestEnumMethod()
        {
            TestEnum expected1 = TestEnum.First;
            TestEnum expected2 = TestEnum.Second;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadEnum<TestEnum>();
            var value2 = reader.ReadEnum<TestEnum>();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }


        [TestMethod]
        public void TestNullableSingleMethod()
        {
            float? expected1 = null;
            float? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableSingle();
            var value2 = reader.ReadNullableSingle();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableDoubleMethod()
        {
            double? expected1 = null;
            double? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableDouble();
            var value2 = reader.ReadNullableDouble();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableCurrencyMethod()
        {
            Currency? expected1 = null;
            Currency? expected2 = new Currency(1);
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableCurrency();
            var value2 = reader.ReadNullableCurrency();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestCurrencyMethod()
        {
            Currency expected1 = new Currency(-1);
            Currency expected2 = new Currency(1);
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadCurrency();
            var value2 = reader.ReadCurrency();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableDecimalMethod()
        {
            decimal? expected1 = null;
            decimal? expected2 = 1;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableDecimal();
            var value2 = reader.ReadNullableDecimal();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableDateTimeMethod()
        {
            DateTime? expected1 = null;
            DateTime? expected2 = DateTime.UtcNow;
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableDateTime();
            var value2 = reader.ReadNullableDateTime();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableTimeSpanMethod()
        {
            TimeSpan? expected1 = null;
            TimeSpan? expected2 = TimeSpan.FromSeconds(1);
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableTimeSpan();
            var value2 = reader.ReadNullableTimeSpan();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestNullableGuidMethod()
        {
            Guid? expected1 = null;
            Guid? expected2 = Guid.NewGuid();
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadNullableGuid();
            var value2 = reader.ReadNullableGuid();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestGuidMethod()
        {
            Guid expected1 = Guid.NewGuid();
            Guid expected2 = Guid.NewGuid();
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.Write(expected1);
            writer.Write(expected2);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var value1 = reader.ReadGuid();
            var value2 = reader.ReadGuid();
            Assert.AreEqual(expected1, value1);
            Assert.AreEqual(expected2, value2);
        }

        [TestMethod]
        public void TestBooleanArrayMethod()
        {
            var expected = new bool[] { true, false, true };
            
            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadBooleanArray();

            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestSByteArrayMethod()
        {
            var expected = new sbyte[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadSByteArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestByteArrayMethod()
        {
            var expected = new byte[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadByteArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestInt16ArrayMethod()
        {
            var expected = new short[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadInt16Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestUInt16ArrayMethod()
        {
            var expected = new ushort[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadUInt16Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestInt32ArrayMethod()
        {
            var expected = new int[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadInt32Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestUInt32ArrayMethod()
        {
            var expected = new uint[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadUInt32Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestInt64ArrayMethod()
        {
            var expected = new long[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadInt64Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestUInt64ArrayMethod()
        {
            var expected = new ulong[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadUInt64Array();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestSingleArrayMethod()
        {
            var expected = new float[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadSingleArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestDoubleArrayMethod()
        {
            var expected = new double[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadDoubleArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestDecimalArrayMethod()
        {
            var expected = new decimal[] { 2, 4, 6 };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadDecimalArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestCurrencyArrayMethod()
        {
            var expected = new Currency[] { new Currency(2), new Currency(4), new Currency(6) };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadCurrencyArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestDateTimeArrayMethod()
        {
            var expected = new DateTime[] { new DateTime(2,DateTimeKind.Utc), new DateTime(4, DateTimeKind.Utc), new DateTime(6, DateTimeKind.Utc) };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadDateTimeArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestTimeSpanArrayMethod()
        {
            var expected = new TimeSpan[] { new TimeSpan(2), new TimeSpan(4), new TimeSpan(6) };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadTimeSpanArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestGuidArrayMethod()
        {
            var expected = new Guid[] { Guid.NewGuid(), Guid.NewGuid(), Guid.NewGuid() };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadGuidArray();
            AssertEx.AreEqual(expected, values);
        }

        [TestMethod]
        public void TestStringArrayMethod()
        {
            var expected = new string[] { Guid.NewGuid().ToString(), Guid.NewGuid().ToString(), Guid.NewGuid().ToString() };

            var stream = new MemoryStream();
            var writer = new BinaryWriter(stream);
            writer.WriteArray(expected);
            writer.Flush();
            stream.Position = 0;
            var reader = new BinaryReader(stream);
            var values = reader.ReadStringArray();
            AssertEx.AreEqual(expected, values);
        }


    }
}