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
#include <HCCCom.h>

namespace Harlinn::Common::Core
{
    namespace
    {
        struct TaskStringDeleter
        {
            void operator()( wchar_t* value ) const noexcept
            {
                CoTaskMemFree( value );
            }
        };

        struct TaskStrings
        {
            std::vector<LPOLESTR> values;
            explicit TaskStrings( size_t count ) : values( count, nullptr ) { }
            ~TaskStrings( )
            {
                for ( auto value : values )
                {
                    CoTaskMemFree( value );
                }
            }
        };
    }

    bool EnumString::Next( WideString& result ) const
    {
        InterfaceType* pInterface = GetInterface( );
        ULONG fetched = 0;
        LPOLESTR value = nullptr;
        auto hr = pInterface->Next( 1, &value, &fetched );
        std::unique_ptr<wchar_t, TaskStringDeleter> owner( value );
        CheckHRESULT( hr, pInterface );
        if ( fetched > 1 || ( hr == S_OK && ( fetched != 1 || !value ) ) )
        {
            CheckHRESULT( E_UNEXPECTED, pInterface );
        }
        if ( hr == S_FALSE )
        {
            return false;
        }
        result = value;
        return true;
    }

    bool EnumString::Next( ULONG celt, LPOLESTR* rgelt, ULONG* pceltFetched ) const
    {
        InterfaceType* pInterface = GetInterface( );
        ULONG fetched = 0;
        auto hr = pInterface->Next( celt, rgelt, &fetched );
        if ( pceltFetched )
        {
            *pceltFetched = fetched;
        }
        CheckHRESULT( hr, pInterface );
        return hr == S_OK;
    }

    bool EnumString::Next( ULONG celt, std::vector<WideString>& result ) const
    {
        InterfaceType* pInterface = GetInterface( );
        if ( !celt )
        {
            return true;
        }
        TaskStrings strings( celt );
        ULONG fetched = 0;
        auto hr = pInterface->Next( celt, strings.values.data( ), &fetched );
        CheckHRESULT( hr, pInterface );
        if ( fetched > celt || ( hr == S_OK && fetched != celt ) )
        {
            CheckHRESULT( E_UNEXPECTED, pInterface );
        }
        for ( ULONG i = 0; i < fetched; ++i )
        {
            if ( !strings.values[i] )
            {
                CheckHRESULT( E_UNEXPECTED, pInterface );
            }
            result.emplace_back( strings.values[i] );
        }
        return hr == S_OK;
    }

    void EnumString::All( std::vector<WideString>& result ) const
    {
        while ( Next( 16, result ) )
        {
        }
    }
    void EnumString::Skip( ULONG celt ) const
    {
        InterfaceType* pInterface = GetInterface( );
        auto hr = pInterface->Skip( celt );
        CheckHRESULT( hr );
    }
    void EnumString::Reset( ) const
    {
        InterfaceType* pInterface = GetInterface( );
        auto hr = pInterface->Reset( );
        CheckHRESULT( hr );
    }
    EnumString EnumString::Clone( ) const
    {
        InterfaceType* pClone = 0;
        InterfaceType* pInterface = GetInterface( );
        auto hr = pInterface->Clone( &pClone );
        CheckHRESULT( hr );
        EnumString result( pClone );
        return result;
    }

    namespace Com
    {
        namespace Internal
        {
            template<typename T>
            bool CheckIfInterfaceIsSupported(IUnknown* unknown)
            {
                Guid iid = __uuidof(T);
                T* itf = nullptr;
                auto hr = unknown->QueryInterface(iid, (void**)&itf);
                if (hr == S_OK)
                {
                    itf->Release();
                    return true;
                }
                return false;
            }
        }

        std::vector<WideString> GetSupportedKnownInterfaces(IUnknown* unknown)
        {
            std::vector<WideString> result;
            if (unknown == nullptr)
            {
                return result;
            }
            if (Com::Internal::CheckIfInterfaceIsSupported<IUnknown>(unknown)) { result.emplace_back(WideString(L"IUnknown")); }

#define X( Itf, BaseItf ) if (Com::Internal::CheckIfInterfaceIsSupported<Itf>(unknown)) { result.emplace_back(WideString(L#Itf)); }
#include "HCCComInterfaces.xm"
#undef X
            return result;
        }
        std::vector<Guid> GetSupportedKnownInterfaceIds(IUnknown* unknown)
        {
            std::vector<Guid> result;
            if (unknown == nullptr)
            {
                return result;
            }
            if (Com::Internal::CheckIfInterfaceIsSupported<IUnknown>(unknown)) { result.push_back(__uuidof(IUnknown)); }

#define X( Itf, BaseItf ) if (Com::Internal::CheckIfInterfaceIsSupported<Itf>(unknown)) { result.push_back(__uuidof(Itf)); }
#include "HCCComInterfaces.xm"
#undef X
            return result;
        }
    }

}