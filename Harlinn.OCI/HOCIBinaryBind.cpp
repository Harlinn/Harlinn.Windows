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
    BinaryBind::~BinaryBind( )
    {
        if ( data_ )
        {
            free( data_ );
        }
    }

    void BinaryBind::Bind( UInt32 positon, UInt32 iters )
    {
        SimpleBindByPos( positon, ExternalType, data_, size_ );
    }

    void BinaryBind::Bind( const WideString& name, UInt32 iters )
    {
        SimpleBindByName( name, ExternalType, data_, size_ );
    }

    size_t BinaryBind::Size( ) const
    {
        return size_;
    }
    void* BinaryBind::Data( ) const
    {
        return data_;
    }
    void BinaryBind::Resize( size_t newSize )
    {
        if ( newSize > static_cast<size_t>( std::numeric_limits<Int32>::max( ) ) )
        {
            HCC_THROW( ArgumentOutOfRangeException, L"newSize", L"Binary bind size exceeds the OCI limit" );
        }
        if ( newSize != size_ )
        {
            if ( !newSize )
            {
                free( data_ );
                data_ = nullptr;
            }
            else
            {
                auto newData = static_cast<Byte*>( realloc( data_, newSize ) );
                if ( !newData )
                {
                    HCC_THROW( OutOfMemoryException, L"Cannot reserve the requested amount of memory" );
                }
                data_ = newData;
            }
            size_ = static_cast<UInt32>( newSize );
        }
    }
    void BinaryBind::Write( const IO::MemoryStream& stream )
    {
        Write( stream.Buffer( ), stream.Size( ) );
    }
    void BinaryBind::Write( void* data, size_t dataSize )
    {
        Write( static_cast<const void*>( data ), dataSize );
    }
    void BinaryBind::Write( const void* data, size_t dataSize )
    {
        if ( dataSize > static_cast<size_t>( std::numeric_limits<Int32>::max( ) ) )
        {
            HCC_THROW( ArgumentOutOfRangeException, L"dataSize", L"Binary bind size exceeds the OCI limit" );
        }
        if ( dataSize && !data )
        {
            HCC_THROW( ArgumentNullException, L"data" );
        }
        if ( dataSize != size_ && dataSize )
        {
            auto newData = static_cast<Byte*>( malloc( dataSize ) );
            if ( !newData )
            {
                HCC_THROW( OutOfMemoryException, L"Cannot reserve the requested amount of memory" );
            }
            MemCopy( reinterpret_cast<char*>( newData ), static_cast<const char*>( data ), dataSize );
            free( data_ );
            data_ = newData;
            size_ = static_cast<UInt32>( dataSize );
        }
        else if ( dataSize )
        {
            MemMove( reinterpret_cast<char*>( data_ ), static_cast<const char*>( data ), dataSize );
        }
        else
        {
            Resize( 0 );
        }
        indicator_ = dataSize ? 0 : -1;
    }
}