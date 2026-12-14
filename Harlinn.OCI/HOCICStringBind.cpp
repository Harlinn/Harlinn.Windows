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
#include <HOCIInternal.h>

namespace Harlinn::OCI
{
    void CStringBind::Reserve( size_t maxColumnSize )
    {
        if ( maxColumnSize > static_cast<size_t>( std::numeric_limits<Int32>::max( ) ) / sizeof( wchar_t ) - 1 )
        {
            HCC_THROW( ArgumentOutOfRangeException, L"maxColumnSize", L"String bind size exceeds the OCI limit" );
        }
        auto byteCount = BytesRequired( maxColumnSize );
        if ( allocated_ >= byteCount )
        {
            return;
        }
        auto ptr = static_cast<wchar_t*>( realloc( string_, byteCount ) );
        if ( !ptr )
        {
            HCC_THROW( OutOfMemoryException, L"Cannot reserve the requested amount of memory" );
        }
        string_ = ptr;
        memset( reinterpret_cast<char*>( string_ ) + allocated_, 0, byteCount - allocated_ );
        allocated_ = byteCount;
    }

    void CStringBind::Require( size_t maxColumnSize )
    {
        if ( maxColumnSize > static_cast<size_t>( std::numeric_limits<Int32>::max( ) ) / sizeof( wchar_t ) - 1 )
        {
            HCC_THROW( ArgumentOutOfRangeException, L"maxColumnSize", L"String bind size exceeds the OCI limit" );
        }
        auto byteCount = BytesRequired( maxColumnSize );
        if ( allocated_ < byteCount )
        {
            Reserve( maxColumnSize );
        }
    }
}