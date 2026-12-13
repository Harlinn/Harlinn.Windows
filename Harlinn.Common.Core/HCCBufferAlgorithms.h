#pragma once
#ifndef HARLINN_COMMON_CORE_HCCBUFFERALGORITHMS_H_
#define HARLINN_COMMON_CORE_HCCBUFFERALGORITHMS_H_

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


#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>

namespace Harlinn::Common::Core::Internal
{
    template<typename T>
    struct BufferAlgorithms
    {
        static constexpr size_t MaximumLength( size_t overhead, size_t granularity ) noexcept
        {
            return ( static_cast<size_t>( ( std::numeric_limits<std::int64_t>::max )( ) ) -
                ( granularity - 1 ) - overhead ) / sizeof( T );
        }

        static constexpr bool CanAdd( size_t first, size_t second, size_t maximum ) noexcept
        {
            return first <= maximum && second <= maximum - first;
        }

        static constexpr size_t AllocationSize( size_t length, size_t overhead, size_t granularity ) noexcept
        {
            return ( overhead + length * sizeof( T ) + granularity - 1 ) & ~( granularity - 1 );
        }

        static constexpr bool Contains( const T* buffer, size_t length, const T* pointer, size_t start = 0 ) noexcept
        {
            if ( !pointer || start > length )
            {
                return false;
            }
            std::less<const T*> less;
            return !less( pointer, buffer + start ) && !less( buffer + length, pointer );
        }

        static size_t Find( const T* buffer, size_t length, const T* pattern, size_t patternLength, size_t start, size_t notFound )
        {
            if ( start > length || patternLength > length - start )
            {
                return notFound;
            }
            if ( patternLength == 0 )
            {
                return start;
            }
            if ( !buffer || !pattern )
            {
                return notFound;
            }
            auto end = buffer + length;
            auto result = std::search( buffer + start, end, pattern, pattern + patternLength );
            return result == end ? notFound : static_cast<size_t>( result - buffer );
        }
    };
}

#endif
