#pragma once
#ifndef HARLINN_COMMON_CORE_NET_INTEROP_TESTS_DOTNETBRIDGE_H_
#define HARLINN_COMMON_CORE_NET_INTEROP_TESTS_DOTNETBRIDGE_H_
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

// This header is shared by the native C++23 test executable and the /clr:netcore
// bridge DLL, so it must only depend on standard library types. Both binaries must
// use the same C++ runtime library.

#include <string>
#include <vector>

#ifdef HARLINN_COMMON_CORE_NET_INTEROP_BRIDGE_EXPORTS
#define HCCNI_BRIDGE_EXPORT __declspec(dllexport)
#else
#define HCCNI_BRIDGE_EXPORT __declspec(dllimport)
#pragma comment(lib, "Harlinn.Common.Core.Net.Interop.Bridge.lib")
#endif

namespace InteropTests
{
    /// <summary>
    /// Writes the standard payload using System.IO.BinaryWriter and BinaryWriterExtensions.
    /// </summary>
    /// <param name="payload">Receives the bytes written by .NET.</param>
    /// <returns>An empty string on success, otherwise a description of the failure.</returns>
    HCCNI_BRIDGE_EXPORT std::string WriteStandardPayloadWithDotNet( std::vector<unsigned char>& payload );

    /// <summary>
    /// Reads the standard payload using System.IO.BinaryReader and BinaryReaderExtensions
    /// and verifies every value.
    /// </summary>
    /// <param name="payload">The bytes to read.</param>
    /// <returns>An empty string on success, otherwise a description of the first mismatch.</returns>
    HCCNI_BRIDGE_EXPORT std::string VerifyStandardPayloadWithDotNet( const std::vector<unsigned char>& payload );

    /// <summary>
    /// Writes the payload that exercises 7-bit encoded values and sizes using .NET.
    /// </summary>
    /// <param name="payload">Receives the bytes written by .NET.</param>
    /// <returns>An empty string on success, otherwise a description of the failure.</returns>
    HCCNI_BRIDGE_EXPORT std::string WriteSevenBitPayloadWithDotNet( std::vector<unsigned char>& payload );

    /// <summary>
    /// Reads and verifies the payload that exercises 7-bit encoded values and sizes using .NET.
    /// </summary>
    /// <param name="payload">The bytes to read.</param>
    /// <returns>An empty string on success, otherwise a description of the first mismatch.</returns>
    HCCNI_BRIDGE_EXPORT std::string VerifySevenBitPayloadWithDotNet( const std::vector<unsigned char>& payload );

    /// <summary>
    /// Returns the version of the hosted .NET runtime.
    /// </summary>
    HCCNI_BRIDGE_EXPORT std::string DotNetRuntimeVersion( );
}

#endif
