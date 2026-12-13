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
using System.Diagnostics.CodeAnalysis;
using System.Numerics;

namespace Harlinn.Common.Core.Net.IO
{
    /// <summary>
    /// Useful extensions to the BinaryWriter class.
    /// </summary>
    /// <remarks>
    /// <para>
    /// The extensions produce data that can be read by the C++ <c>BinaryReader</c> templates in
    /// <c>HCCBinaryReader.h</c> when the reader is configured with <c>networkByteOrder = false</c>
    /// and <c>use7BitEncodedSize = false</c>. Array sizes are written as 32-bit element counts,
    /// nullable values as a boolean presence flag followed by the value, <see cref="DateTime"/>
    /// and <see cref="TimeSpan"/> as 64-bit ticks, <see cref="Currency"/> as its scaled 64-bit
    /// value, and <see cref="Guid"/> using the layout returned by <see cref="Guid.ToByteArray()"/>.
    /// </para>
    /// <para>
    /// <see cref="BinaryWriter.Write(string)"/> writes a 7-bit encoded byte length followed by UTF-8
    /// bytes, which matches a C++ <c>std::string</c> containing UTF-8. Use
    /// <see cref="WriteWideString(BinaryWriter, string)"/> for C++ <c>std::wstring</c> or
    /// <c>WideString</c>, and <see cref="WriteWideChar(BinaryWriter, char)"/> for <c>wchar_t</c>.
    /// Use <see cref="Write7BitEncodedSize(BinaryWriter, int)"/> for C++ writers and readers
    /// configured with <c>use7BitEncodedSize = true</c>.
    /// </para>
    /// </remarks>
    public static class BinaryWriterExtensions
    {
        /// <summary>
        /// Writes a collection size as a 32-bit little-endian element count.
        /// </summary>
        /// <param name="self">The writer.</param>
        /// <param name="value">The number of elements.</param>
        /// <returns>The writer.</returns>
        /// <exception cref="ArgumentOutOfRangeException"><paramref name="value"/> is negative.</exception>
        public static BinaryWriter WriteSize([DisallowNull] this BinaryWriter self, int value)
        {
            ArgumentOutOfRangeException.ThrowIfNegative(value);
            self.Write(value);
            return self;
        }

        /// <summary>
        /// Writes an unsigned 64-bit value using the 7-bit encoding used by the C++ binary writer.
        /// </summary>
        /// <param name="self">The writer.</param>
        /// <param name="value">The value to encode.</param>
        /// <returns>The writer.</returns>
        /// <remarks>
        /// Values are written with seven bits per byte and a continuation bit, except that a ninth
        /// byte carries the remaining eight bits. The encoding is identical to
        /// <see cref="BinaryWriter.Write7BitEncodedInt64(long)"/> for values less than 2^63.
        /// </remarks>
        public static BinaryWriter Write7BitEncodedUInt64([DisallowNull] this BinaryWriter self, ulong value)
        {
            Span<byte> buffer = stackalloc byte[9];
            int count = 0;
            while (value > 0x7F && count < 8)
            {
                buffer[count++] = (byte)(value | 0x80);
                value >>= 7;
            }
            buffer[count++] = (byte)value;
            self.Write(buffer[..count]);
            return self;
        }

        /// <summary>
        /// Writes a collection size as a 7-bit encoded element count, matching C++ writers
        /// configured with <c>use7BitEncodedSize = true</c>.
        /// </summary>
        /// <param name="self">The writer.</param>
        /// <param name="value">The number of elements.</param>
        /// <returns>The writer.</returns>
        /// <exception cref="ArgumentOutOfRangeException"><paramref name="value"/> is negative.</exception>
        public static BinaryWriter Write7BitEncodedSize([DisallowNull] this BinaryWriter self, int value)
        {
            ArgumentOutOfRangeException.ThrowIfNegative(value);
            return self.Write7BitEncodedUInt64((ulong)value);
        }

        /// <summary>
        /// Writes a UTF-16 code unit as a 16-bit little-endian value, matching a C++ <c>wchar_t</c>.
        /// </summary>
        /// <param name="self">The writer.</param>
        /// <param name="value">The UTF-16 code unit.</param>
        public static void WriteWideChar([DisallowNull] this BinaryWriter self, char value)
        {
            self.Write((ushort)value);
        }

        /// <summary>
        /// Writes a string as a 7-bit encoded byte length followed by UTF-16 little-endian code units,
        /// matching a C++ <c>std::wstring</c> or <c>WideString</c>.
        /// </summary>
        /// <param name="self">The writer.</param>
        /// <param name="value">The string to write.</param>
        /// <exception cref="ArgumentNullException"><paramref name="value"/> is null.</exception>
        public static void WriteWideString([DisallowNull] this BinaryWriter self, string value)
        {
            ArgumentNullException.ThrowIfNull(value);
            var bytes = System.Runtime.InteropServices.MemoryMarshal.AsBytes(value.AsSpan());
            self.Write7BitEncodedUInt64((ulong)bytes.Length);
            if (BitConverter.IsLittleEndian)
            {
                self.Write(bytes);
            }
            else
            {
                foreach (var c in value)
                {
                    self.WriteWideChar(c);
                }
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, bool? value)
        {
            self.Write(value.HasValue);
            if (value is bool v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, sbyte? value)
        {
            self.Write(value.HasValue);
            if (value is sbyte v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, byte? value)
        {
            self.Write(value.HasValue);
            if (value is byte v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, short? value)
        {
            self.Write(value.HasValue);
            if (value is short v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, ushort? value)
        {
            self.Write(value.HasValue);
            if (value is ushort v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, int? value)
        {
            self.Write(value.HasValue);
            if (value is int v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, uint? value)
        {
            self.Write(value.HasValue);
            if (value is uint v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, long? value)
        {
            self.Write(value.HasValue);
            if (value is long v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, ulong? value)
        {
            self.Write(value.HasValue);
            if (value is ulong v)
            {
                self.Write(v);
            }
        }

        public static void Write<T>([DisallowNull] this BinaryWriter self, T value) where T : struct, Enum
        {
            var enumType = typeof(T);
            var enumIntegerType = Enum.GetUnderlyingType(enumType);
            if (enumIntegerType == typeof(int))
            {
                self.Write(Convert.ToInt32(value));
            }
            else if (enumIntegerType == typeof(uint))
            {
                self.Write(Convert.ToUInt32(value));
            }
            else if (enumIntegerType == typeof(sbyte))
            {
                self.Write(Convert.ToSByte(value));
            }
            else if (enumIntegerType == typeof(byte))
            {
                self.Write(Convert.ToByte(value));
            }
            else if (enumIntegerType == typeof(short))
            {
                self.Write(Convert.ToInt16(value));
            }
            else if (enumIntegerType == typeof(ushort))
            {
                self.Write(Convert.ToUInt16(value));
            }
            else if (enumIntegerType == typeof(long))
            {
                self.Write(Convert.ToInt64(value));
            }
            else if (enumIntegerType == typeof(ulong))
            {
                self.Write(Convert.ToUInt64(value));
            }
        }

        public static void Write<T>([DisallowNull] this BinaryWriter self, T? value) where T : struct, Enum
        {
            self.Write(value.HasValue);
            if (value is T v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, float? value)
        {
            self.Write(value.HasValue);
            if (value is float v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, double? value)
        {
            self.Write(value.HasValue);
            if (value is double v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, Currency value)
        {
            self.Write(value.ToScaled());
        }

        public static void Write([DisallowNull] this BinaryWriter self, Currency? value)
        {
            self.Write(value.HasValue);
            if (value is Currency v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, decimal? value)
        {
            self.Write(value.HasValue);
            if (value is decimal v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, DateTime value)
        {
            if(value.Kind != DateTimeKind.Utc)
            {
                var utcValue = value.ToUniversalTime();
                self.Write(utcValue.Ticks);
            }
            else
            {
                self.Write(value.Ticks);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, DateTime? value)
        {
            self.Write(value.HasValue);
            if (value is DateTime v)
            {
                self.Write(v);
            }
        }

        public static void Write([DisallowNull] this BinaryWriter self, TimeSpan value)
        {
            self.Write(value.Ticks);
        }
        public static void Write([DisallowNull] this BinaryWriter self, TimeSpan? value)
        {
            self.Write(value.HasValue);
            if (value is TimeSpan v)
            {
                self.Write(v);
            }
        }
        public static void Write([DisallowNull] this BinaryWriter self, Guid value)
        {
            self.Write(value.ToByteArray());
        }
        public static void Write([DisallowNull] this BinaryWriter self, Guid? value)
        {
            self.Write(value.HasValue);
            if (value is Guid v)
            {
                self.Write(v);
            }
        }


        public static void WriteArray([DisallowNull] this BinaryWriter self, bool[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for(int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, sbyte[]? value) 
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, byte[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if(size > 0)
            {
                self.Write(value);
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, short[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, ushort[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, int[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, uint[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, long[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, ulong[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray<T>([DisallowNull] this BinaryWriter self, T[]? value) where T : struct, System.Enum
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write<T>(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, float[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, double[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, decimal[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, Currency[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, DateTime[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, TimeSpan[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, Guid[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

        public static void WriteArray([DisallowNull] this BinaryWriter self, string[]? value)
        {
            var size = value != null ? value.Length : 0;
            self.WriteSize(size);
            if (size > 0)
            {
                for (int i = 0; i < size; i++)
                {
                    self.Write(value[i]);
                }
            }
        }

    }
}
