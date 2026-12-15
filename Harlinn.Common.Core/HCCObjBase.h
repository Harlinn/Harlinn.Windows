#pragma once
#ifndef __HCCOBJBASE_H__
#define __HCCOBJBASE_H__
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

#include <HCCCOM.h>
#include <HCCException.h>
#include <HCCVariant.h>
#include <HCCIO.h>
#include <utility>
#include <vector>


namespace Harlinn::Common::Core
{
    enum class MarshalContext : DWORD
    {
        Local = 0,
        NoSharedMem = 1,
        DifferentMachine = 2,
        InProc = 3,
        CrossCtx = 4
    };

    enum class MarshalFlags : DWORD
    {
        Normal = 0,
        TableStrong = 1,
        TableWeak = 2,
        NoPing = 4
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( MarshalFlags, DWORD );


    class Marshal : public Unknown
    {
    public:
        typedef Unknown Base;

        HCC_COM_STANDARD_METHODS_IMPL( Marshal, Unknown, IMarshal, IUnknown )

        CLSID GetUnmarshalClass( REFIID riid, void* pv, MarshalContext destContext, MarshalFlags flags ) const
        {
            auto pInterface = GetInterface( );
            CLSID result;
            auto hr = pInterface->GetUnmarshalClass( riid, pv, DWORD( destContext ), nullptr, DWORD( flags ), &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result;
        }
        DWORD GetMarshalSizeMax( REFIID riid, void* pv, MarshalContext destContext, MarshalFlags flags ) const
        {
            auto pInterface = GetInterface( );
            DWORD result;
            auto hr = pInterface->GetMarshalSizeMax( riid, pv, DWORD( destContext ), nullptr, DWORD( flags ), &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result;
        }

        void MarshalInterface( IStream* pStm, REFIID riid, void* pv, MarshalContext destContext, MarshalFlags flags ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->MarshalInterface( pStm, riid, pv, DWORD( destContext ), nullptr, DWORD( flags ) );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void UnmarshalInterface( IStream* pStm, REFIID riid, void** ppv ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->UnmarshalInterface( pStm, riid, ppv );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }
        void ReleaseMarshalData( IStream* pStm ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->ReleaseMarshalData( pStm );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void DisconnectObject( ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->DisconnectObject( 0 );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }
    };


    class Malloc : public Unknown
    {
    public:
        typedef Unknown Base;

        HCC_COM_STANDARD_METHODS_IMPL( Malloc, Unknown, IMalloc, IUnknown )

        static Malloc GetMalloc( ) 
        {
            IMalloc* ptr = nullptr;
            auto hr = CoGetMalloc( 1, &ptr );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return Malloc( ptr );
        }

        void* Alloc( SIZE_T numberOfBytesToAllocate ) const
        {
            auto pInterface = GetInterface( );
            auto result = pInterface->Alloc( numberOfBytesToAllocate );
            if ( !result && numberOfBytesToAllocate )
            {
                CheckHRESULT( E_OUTOFMEMORY );
            }
            return result;
        }
        void* Realloc( void* pv, SIZE_T newMemoryBufferSize ) const
        {
            auto pInterface = GetInterface( );
            auto result = pInterface->Realloc( pv, newMemoryBufferSize );
            if ( !result && newMemoryBufferSize )
            {
                CheckHRESULT( E_OUTOFMEMORY );
            }
            return result;
        }
        void Free( void* pv ) const
        {
            auto pInterface = GetInterface( );
            pInterface->Free( pv );
        }
        SIZE_T GetSize( void* pv ) const
        {
            auto pInterface = GetInterface( );
            auto result = pInterface->GetSize( pv );
            return result;
        }
        int DidAlloc( void* pv ) const
        {
            auto pInterface = GetInterface( );
            auto result = pInterface->DidAlloc( pv );
            return result;
        }
        void HeapMinimize( void ) const
        {
            auto pInterface = GetInterface( );
            pInterface->HeapMinimize( );
        }
    };


    class EnumUnknown : public Unknown
    {
    public:
        typedef Unknown Base;
        HCC_COM_STANDARD_METHODS_IMPL( EnumUnknown, Unknown, IEnumUnknown, IUnknown )

        bool Next( Unknown& result ) const
        {
            IUnknown* element = nullptr;
            ULONG actual = 0;
            auto hr = GetInterface( )->Next( 1, &element, &actual );
            Unknown ownedElement( element );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            if ( actual > 1 )
            {
                CheckHRESULT( E_UNEXPECTED );
            }
            if ( actual )
            {
                result = std::move( ownedElement );
                return true;
            }
            return false;
        }
        /// <summary>Retrieves up to the requested number of interface pointers.</summary>
        /// <param name="requestedNumberOfElements">The maximum number to retrieve.</param>
        /// <param name="result">Receives the retrieved interfaces, replacing previous contents on success.</param>
        /// <returns>True if at least one element was retrieved.</returns>
        /// <remarks>A zero request clears the result without advancing the enumerator. Failures leave the result unchanged.</remarks>
        bool Next( ULONG requestedNumberOfElements, std::vector<Unknown>& result ) const
        {
            auto pInterface = GetInterface( );
            if ( !requestedNumberOfElements )
            {
                result.clear( );
                return false;
            }
            struct Elements
            {
                std::vector<IUnknown*> values;
                explicit Elements( ULONG count ) : values( count, nullptr ) { }
                ~Elements( )
                {
                    for ( auto value : values )
                    {
                        if ( value ) value->Release( );
                    }
                }
            } elements( requestedNumberOfElements );
            std::vector<Unknown> replacement;
            replacement.reserve( requestedNumberOfElements );
            ULONG actual = 0;
            auto hr = pInterface->Next( requestedNumberOfElements, elements.values.data( ), &actual );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            if ( actual > requestedNumberOfElements )
            {
                CheckHRESULT( E_UNEXPECTED );
            }
            for ( ULONG i = 0; i < actual; ++i )
            {
                replacement.emplace_back( elements.values[i] );
                elements.values[i] = nullptr;
            }
            result.swap( replacement );
            return actual != 0;
        }
        /// <summary>Skips elements and reports whether the full count was skipped.</summary>
        /// <param name="numberOfElements">The number of elements to skip.</param>
        /// <returns>True if the full count was skipped; false if the end was reached.</returns>
        bool TrySkip( ULONG numberOfElements ) const
        {
            auto hr = GetInterface( )->Skip( numberOfElements );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return hr == S_OK;
        }
        void Skip( ULONG numberOfElements ) const
        {
            (void)TrySkip( numberOfElements );
        }

        void Reset( ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->Reset( );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        EnumUnknown Clone( ) const
        {
            auto pInterface = GetInterface( );
            IEnumUnknown* pClone = nullptr;
            auto hr = pInterface->Clone( &pClone );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return EnumUnknown( pClone );
        }
    };


    class EnumVARIANT : public Unknown
    {
    public:
        typedef Unknown Base;
        HCC_COM_STANDARD_METHODS_IMPL( EnumVARIANT, Unknown, IEnumVARIANT, IUnknown )

        /// <summary>Retrieves a native variant from the enumerator.</summary>
        /// <param name="result">An empty native output variant, which the caller must clear even after failure.</param>
        /// <returns>True if an element was retrieved.</returns>
        bool Next( VARIANT& result ) const
        {
            ULONG actual = 0;
            auto hr = GetInterface( )->Next( 1, &result, &actual );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            if ( actual > 1 )
            {
                CheckHRESULT( E_UNEXPECTED );
            }
            return actual != 0;
        }

        /// <summary>Retrieves an owned variant from the enumerator.</summary>
        /// <param name="result">Receives the value when an element is retrieved.</param>
        /// <returns>True if an element was retrieved.</returns>
        /// <remarks>The result remains unchanged on exhaustion or failure.</remarks>
        bool Next( Variant& result ) const
        {
            Variant value;
            if ( Next( static_cast<VARIANT&>( value ) ) )
            {
                result = std::move( value );
                return true;
            }
            return false;
        }

        /// <summary>Retrieves up to the requested number of variant values.</summary>
        /// <param name="requestedNumberOfElements">The maximum number to retrieve.</param>
        /// <param name="result">Receives the retrieved values, replacing previous contents on success.</param>
        /// <returns>True if at least one element was retrieved.</returns>
        /// <remarks>A zero request clears the result without advancing the enumerator. Failures leave the result unchanged.</remarks>
        bool Next( ULONG requestedNumberOfElements, std::vector<Variant>& result ) const
        {
            auto pInterface = GetInterface( );
            if ( !requestedNumberOfElements )
            {
                result.clear( );
                return false;
            }
            struct Elements
            {
                std::vector<VARIANT> values;
                explicit Elements( ULONG count ) : values( count ) { }
                ~Elements( )
                {
                    for ( auto& value : values ) VariantClear( &value );
                }
            } elements( requestedNumberOfElements );
            std::vector<Variant> replacement;
            replacement.reserve( requestedNumberOfElements );
            ULONG actual = 0;
            auto hr = pInterface->Next( requestedNumberOfElements, elements.values.data( ), &actual );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            if ( actual > requestedNumberOfElements )
            {
                CheckHRESULT( E_UNEXPECTED );
            }
            for ( ULONG i = 0; i < actual; ++i )
            {
                replacement.emplace_back( );
                static_cast<VARIANT&>( replacement.back( ) ) = elements.values[i];
                VariantInit( &elements.values[i] );
            }
            result.swap( replacement );
            return actual != 0;
        }

        /// <summary>Skips elements and reports whether the full count was skipped.</summary>
        /// <param name="numberOfElements">The number of elements to skip.</param>
        /// <returns>True if the full count was skipped; false if the end was reached.</returns>
        bool TrySkip( ULONG numberOfElements ) const
        {
            auto hr = GetInterface( )->Skip( numberOfElements );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return hr == S_OK;
        }
        void Skip( ULONG numberOfElements ) const
        {
            (void)TrySkip( numberOfElements );
        }

        void Reset( ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->Reset( );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        EnumVARIANT Clone( ) const
        {
            auto pInterface = GetInterface( );
            IEnumVARIANT* pClone = nullptr;
            auto hr = pInterface->Clone( &pClone );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return EnumVARIANT( pClone );
        }

    };


    class SequentialStream : public Unknown
    {
    public:
        typedef Unknown Base;
        HCC_COM_STANDARD_METHODS_IMPL( SequentialStream, Unknown, ISequentialStream, IUnknown )

        ULONG Read( void* pv, ULONG numberOfBytesToRead ) const
        {
            auto pInterface = GetInterface( );
            ULONG result = 0;
            auto hr = pInterface->Read( pv, numberOfBytesToRead, &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result;
        }

        ULONG Write( const void* pv, ULONG numberOfBytesToWrite ) const
        {
            auto pInterface = GetInterface( );
            ULONG result = 0;
            auto hr = pInterface->Write( pv, numberOfBytesToWrite, &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result;
        }
    };

    class Stream : public SequentialStream
    {
    public:
        typedef SequentialStream Base;
        HCC_COM_STANDARD_METHODS_IMPL( Stream, SequentialStream, IStream, ISequentialStream )
    public:

        unsigned long long Seek( long long numberOfBytesToMove, IO::SeekOrigin seekOrigin ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER result;
            result.QuadPart = 0;
            LARGE_INTEGER btm;
            btm.QuadPart = numberOfBytesToMove;
            auto hr = pInterface->Seek( btm, DWORD( seekOrigin ), &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result.QuadPart;
        }

        void SetSize( unsigned long long newSize ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER nz;
            nz.QuadPart = newSize;
            auto hr = pInterface->SetSize( nz );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void CopyTo( IStream* pstm, unsigned long long numberOfBytesToCopy, unsigned long long* actualNumberOfBytesRead, unsigned long long* actualNumberOfBytesWritten ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER nobtc, anobr, anobw;
            nobtc.QuadPart = numberOfBytesToCopy;
            anobr.QuadPart = 0;
            anobw.QuadPart = 0;
            auto hr = pInterface->CopyTo( pstm, nobtc, &anobr, &anobw );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            if ( actualNumberOfBytesRead )
            {
                *actualNumberOfBytesRead = anobr.QuadPart;
            }
            if ( actualNumberOfBytesWritten )
            {
                *actualNumberOfBytesWritten = anobw.QuadPart;
            }
        }
        void CopyTo( IStream* pstm, unsigned long long numberOfBytesToCopy, unsigned long long& actualNumberOfBytesRead, unsigned long long& actualNumberOfBytesWritten ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER nobtc, anobr, anobw;
            nobtc.QuadPart = numberOfBytesToCopy;
            anobr.QuadPart = 0;
            anobw.QuadPart = 0;
            auto hr = pInterface->CopyTo( pstm, nobtc, &anobr, &anobw );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            actualNumberOfBytesRead = anobr.QuadPart;
            actualNumberOfBytesWritten = anobw.QuadPart;

        }
        void Commit( DWORD commitFlags = STGC_DEFAULT ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->Commit( commitFlags );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void Revert( ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->Revert( );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }


        void LockRegion( unsigned long long offset, unsigned long long sizeOfRegion, DWORD lockType ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER nativeOffset = { };
            ULARGE_INTEGER nativeSize = { };
            nativeOffset.QuadPart = offset;
            nativeSize.QuadPart = sizeOfRegion;
            auto hr = pInterface->LockRegion( nativeOffset, nativeSize, lockType );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void UnlockRegion( unsigned long long offset, unsigned long long sizeOfRegion, DWORD lockType ) const
        {
            auto pInterface = GetInterface( );
            ULARGE_INTEGER nativeOffset = { };
            ULARGE_INTEGER nativeSize = { };
            nativeOffset.QuadPart = offset;
            nativeSize.QuadPart = sizeOfRegion;
            auto hr = pInterface->UnlockRegion( nativeOffset, nativeSize, lockType );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        void Stat( STATSTG* pstatstg, DWORD grfStatFlag ) const
        {
            auto pInterface = GetInterface( );
            auto hr = pInterface->Stat( pstatstg, grfStatFlag );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        Stream Clone( ) const
        {
            IStream* result = nullptr;
            auto pInterface = GetInterface( );
            auto hr = pInterface->Clone( &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return Stream( result );
        }

        void WriteClassId( REFCLSID rclsid ) const
        {
            auto pInterface = GetInterface( );
            auto hr = WriteClassStm( pInterface, rclsid );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
        }

        CLSID ReadClassId( ) const
        {
            auto pInterface = GetInterface( );
            CLSID result = { 0, };
            auto hr = ReadClassStm( pInterface, &result );
            if ( FAILED( hr ) )
            {
                CheckHRESULT( hr );
            }
            return result;
        }
    };
}


#endif

