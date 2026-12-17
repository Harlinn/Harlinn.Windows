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
#include <HCCComModule.h>

using namespace Harlinn::Common::Core;
namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( )
        {
        }
        ~LocalFixture( )
        {
        }
    };

    class ObjectImpl : public Com::ObjectBase<ObjectImpl, IEnumString, IEnumVARIANT>
    {
        int value_ = 0;
    public:
        using ObjectBaseType = Com::ObjectBase<ObjectImpl, IEnumString, IEnumVARIANT>;
        /*
        using ObjectBaseType::QueryInterface;
        using ObjectBaseType::AddRef;
        using ObjectBaseType::Release;
        */

        virtual HRESULT __stdcall Next( ULONG celt, LPOLESTR* rgelt, ULONG* pceltFetched )
        {
            if ( !rgelt )
            {
                return E_POINTER;
            }
            for ( ULONG i = 0; i < celt; i++ )
            {
                value_++;
                auto text = Format( L"{}", value_ );
                auto textSize = text.size( );
                LPOLESTR ptr = reinterpret_cast<LPOLESTR>(CoTaskMemAlloc( (textSize + 1)*sizeof(OLECHAR) ));
                if ( !ptr )
                {
                    for ( ULONG j = 0; j < i; j++ )
                    {
                        CoTaskMemFree( rgelt[j] );
                    }
                    return E_OUTOFMEMORY;
                }
                wmemcpy_s( ptr, textSize + 1, text.c_str(), textSize + 1 );
                rgelt[i] = ptr;
            }
            if ( pceltFetched )
            {
                *pceltFetched = celt;
            }
            return S_OK;
        }

        virtual HRESULT __stdcall Next( ULONG celt, VARIANT* rgVar, ULONG* pCeltFetched )
        {
            if ( !rgVar )
            {
                return E_POINTER;
            }
            for ( ULONG i = 0; i < celt; i++ )
            {
                value_++;
                VariantInit( &rgVar[i] );
                rgVar[i].vt = VT_I4;
                rgVar[i].intVal = value_;
            }
            if ( pCeltFetched )
            {
                *pCeltFetched = celt;
            }
            return S_OK;
        }

        virtual HRESULT __stdcall Skip( ULONG celt )
        {
            value_ += static_cast<int>( celt );
            return S_OK;
        }

        virtual HRESULT __stdcall Reset( void )
        {
            value_ = 0;
            return S_OK;
        }

        virtual HRESULT __stdcall Clone( __RPC__deref_out_opt IEnumString** ppenum )
        {
            return E_NOTIMPL;
        }

        virtual HRESULT STDMETHODCALLTYPE Clone( __RPC__deref_out_opt IEnumVARIANT** ppEnum )
        {
            return E_NOTIMPL;
        }
    };

    class EnumerationValue : public IUnknown
    {
    public:
        ULONG references = 1;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
    };

    class UnknownEnumerator : public IEnumUnknown
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
        EnumerationValue& value_;
    public:
        bool fail = false;
        explicit UnknownEnumerator( EnumerationValue& value ) : value_( value ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, IUnknown** values, ULONG* fetched ) override
        {
            *fetched = 0;
            while ( *fetched < count && position_ < 3 )
            {
                value_.AddRef( );
                values[(*fetched)++] = &value_;
                ++position_;
                if ( fail ) return E_ACCESSDENIED;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG count ) override
        {
            if ( fail ) return E_ACCESSDENIED;
            auto remaining = 3 - position_;
            auto skipped = (std::min)( count, remaining );
            position_ += skipped;
            return skipped == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumUnknown** ) override { return E_NOTIMPL; }
    };

    class VariantEnumerator : public IEnumVARIANT
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
        EnumerationValue& value_;
    public:
        bool fail = false;
        explicit VariantEnumerator( EnumerationValue& value ) : value_( value ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, VARIANT* values, ULONG* fetched ) override
        {
            *fetched = 0;
            while ( *fetched < count && position_ < 3 )
            {
                auto& value = values[(*fetched)++];
                VariantInit( &value );
                value.vt = VT_UNKNOWN;
                value.punkVal = &value_;
                value_.AddRef( );
                ++position_;
                if ( fail ) return E_ACCESSDENIED;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG count ) override
        {
            if ( fail ) return E_ACCESSDENIED;
            auto remaining = 3 - position_;
            auto skipped = (std::min)( count, remaining );
            position_ += skipped;
            return skipped == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumVARIANT** ) override { return E_NOTIMPL; }
    };

    class PersistFileMock : public IPersistFile
    {
    public:
        ULONG references = 1;
        int loadCalls = 0;
        int saveCalls = 0;
        BOOL remembered = FALSE;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetClassID( CLSID* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE IsDirty( ) override { return S_FALSE; }
        HRESULT STDMETHODCALLTYPE Load( LPCOLESTR, DWORD ) override { ++loadCalls; return S_OK; }
        HRESULT STDMETHODCALLTYPE Save( LPCOLESTR, BOOL remember ) override { ++saveCalls; remembered = remember; return S_OK; }
        HRESULT STDMETHODCALLTYPE SaveCompleted( LPCOLESTR ) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE GetCurFile( LPOLESTR* ) override { return E_NOTIMPL; }
    };

    class PersistStreamMock : public IPersistStream
    {
    public:
        ULONG references = 1;
        HRESULT response = S_OK;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetClassID( CLSID* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE IsDirty( ) override { return response; }
        HRESULT STDMETHODCALLTYPE Load( IStream* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Save( IStream*, BOOL ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetSizeMax( ULARGE_INTEGER* ) override { return E_NOTIMPL; }
    };

    class PersistStreamInitMock : public IPersistStreamInit
    {
    public:
        ULONG references = 1;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetClassID( CLSID* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE IsDirty( ) override { return S_FALSE; }
        HRESULT STDMETHODCALLTYPE Load( IStream* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Save( IStream*, BOOL ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetSizeMax( ULARGE_INTEGER* size ) override
        {
            if ( !size ) return E_POINTER;
            size->QuadPart = 0x123456789ULL;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE InitNew( ) override { return E_NOTIMPL; }
    };

    class VerbEnumeratorMock : public IEnumOLEVERB
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
    public:
        bool fail = false;
        ULONG lastRequested = 0;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, OLEVERB* values, ULONG* fetched ) override
        {
            lastRequested = count;
            *fetched = 0;
            while ( *fetched < count && position_ < 3 )
            {
                auto& value = values[(*fetched)++];
                value.lVerb = static_cast<LONG>( ++position_ );
                value.lpszVerbName = static_cast<LPOLESTR>( CoTaskMemAlloc( 2 * sizeof( OLECHAR ) ) );
                if ( !value.lpszVerbName ) return E_OUTOFMEMORY;
                value.lpszVerbName[0] = L'v';
                value.lpszVerbName[1] = 0;
                if ( fail ) return E_ACCESSDENIED;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumOLEVERB** ) override { return E_NOTIMPL; }
    };

    class ConnectionsEnumeratorMock : public IEnumConnections
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
        EnumerationValue& value_;
    public:
        bool fail = false;
        explicit ConnectionsEnumeratorMock( EnumerationValue& value ) : value_( value ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, CONNECTDATA* values, ULONG* fetched ) override
        {
            *fetched = 0;
            while ( *fetched < count && position_ < 3 )
            {
                auto& value = values[(*fetched)++];
                value.pUnk = &value_;
                value.dwCookie = ++position_;
                value_.AddRef( );
                if ( fail ) return E_ACCESSDENIED;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumConnections** ) override { return E_NOTIMPL; }
    };

    class DataObjectMock : public IDataObject
    {
    public:
        ULONG references = 1;
        STGMEDIUM* received = nullptr;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetData( FORMATETC*, STGMEDIUM* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetDataHere( FORMATETC*, STGMEDIUM* medium ) override { received = medium; return medium && medium->tymed == TYMED_HGLOBAL ? S_OK : DV_E_TYMED; }
        HRESULT STDMETHODCALLTYPE QueryGetData( FORMATETC* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc( FORMATETC*, FORMATETC* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetData( FORMATETC*, STGMEDIUM*, BOOL ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumFormatEtc( DWORD, IEnumFORMATETC** ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE DAdvise( FORMATETC*, DWORD, IAdviseSink*, DWORD* cookie ) override { *cookie = 123; return S_OK; }
        HRESULT STDMETHODCALLTYPE DUnadvise( DWORD ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE EnumDAdvise( IEnumSTATDATA** ) override { return E_NOTIMPL; }
    };

    class PropertyPageMock : public IPropertyPage
    {
    public:
        ULONG references = 1;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE SetPageSite( IPropertyPageSite* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Activate( HWND, LPCRECT, BOOL ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Deactivate( ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetPageInfo( PROPPAGEINFO* info ) override { info->size.cx = 42; return S_OK; }
        HRESULT STDMETHODCALLTYPE SetObjects( ULONG, IUnknown** ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Show( UINT ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Move( LPCRECT ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE IsPageDirty( ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Apply( ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Help( LPCOLESTR ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE TranslateAccelerator( MSG* ) override { return E_NOTIMPL; }
    };

    class OleControlMock : public IOleControl
    {
    public:
        ULONG references = 1;
        MSG* received = nullptr;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetControlInfo( CONTROLINFO* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE OnMnemonic( MSG* msg ) override { received = msg; return S_OK; }
        HRESULT STDMETHODCALLTYPE OnAmbientPropertyChange( DISPID ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE FreezeEvents( BOOL ) override { return E_NOTIMPL; }
    };

    class LicensedFactoryMock : public IClassFactory2
    {
        EnumerationValue& value_;
    public:
        ULONG references = 1;
        IUnknown* outer = nullptr;
        BSTR key = nullptr;
        HRESULT response = S_OK;
        explicit LicensedFactoryMock( EnumerationValue& value ) : value_( value ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE CreateInstance( IUnknown*, REFIID, void** ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE LockServer( BOOL ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetLicInfo( LICINFO* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE RequestLicKey( DWORD, BSTR* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE CreateInstanceLic( IUnknown* outerUnknown, IUnknown*, REFIID iid, BSTR licenseKey, void** result ) override
        {
            outer = outerUnknown;
            key = licenseKey;
            *result = nullptr;
            if ( FAILED( response ) ) return response;
            if ( iid != __uuidof( IUnknown ) ) return E_NOINTERFACE;
            value_.AddRef( );
            *result = static_cast<IUnknown*>( &value_ );
            return S_OK;
        }
    };

    class ConnectionPointMock : public IConnectionPoint
    {
    public:
        ULONG references = 1;
        DWORD lastCookie = 0;
        HRESULT response = S_OK;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetConnectionInterface( IID* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetConnectionPointContainer( IConnectionPointContainer** ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Advise( IUnknown*, DWORD* ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Unadvise( DWORD cookie ) override { lastCookie = cookie; return response; }
        HRESULT STDMETHODCALLTYPE EnumConnections( IEnumConnections** ) override { return E_NOTIMPL; }
    };

    class SpecifyPagesMock : public ISpecifyPropertyPages
    {
    public:
        ULONG references = 1;
        HRESULT response = S_OK;
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references; }
        HRESULT STDMETHODCALLTYPE GetPages( CAUUID* pages ) override
        {
            pages->cElems = 1;
            pages->pElems = static_cast<GUID*>( CoTaskMemAlloc( sizeof( GUID ) ) );
            if ( !pages->pElems ) return E_OUTOFMEMORY;
            pages->pElems[0] = CLSID_StdFont;
            return response;
        }
    };

    class MonikerEnumeratorMock : public IEnumMoniker
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
        IMoniker* moniker_;
    public:
        bool fail = false;
        explicit MonikerEnumeratorMock( IMoniker* moniker ) : moniker_( moniker ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID, void** ) override { return E_NOTIMPL; }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, IMoniker** values, ULONG* fetched ) override
        {
            *fetched = 0;
            while ( *fetched < count && position_ < 3 )
            {
                moniker_->AddRef( );
                values[(*fetched)++] = moniker_;
                ++position_;
                if ( fail ) return E_ACCESSDENIED;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG ) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumMoniker** ) override { return E_NOTIMPL; }
    };
}

BOOST_FIXTURE_TEST_SUITE( ComImplTests, LocalFixture )

// --run_test=ComImplTests/ObjectImplTest
BOOST_AUTO_TEST_CASE( ObjectImplTest )
{

    auto* impl = new Com::HeapObject<ObjectImpl>( );

    IEnumString* pEnumString = nullptr;
    IEnumVARIANT* pEnumVARIANT = nullptr;
    IUnknown* pUnknown = nullptr;
    IEnumUnknown* pEnumUnknown = nullptr;

    auto hr = impl->QueryInterface( __uuidof( IEnumString ), reinterpret_cast<void**>( &pEnumString ) );
    BOOST_CHECK( hr == S_OK );
    BOOST_CHECK( pEnumString != nullptr );
    for ( int i = 0; i < 5; i++ )
    {
        LPOLESTR str = nullptr;
        ULONG retrieved = 0;
        hr = pEnumString->Next( 1, &str, &retrieved );
        BOOST_CHECK( hr == S_OK );
        BOOST_CHECK( retrieved == 1 );
        auto expectedText = Format( L"{}", i + 1 );
        BOOST_CHECK( expectedText == str );
        CoTaskMemFree( str );
    }
    pEnumString->Release( );

    hr = impl->QueryInterface( __uuidof( IEnumVARIANT ), reinterpret_cast<void**>( &pEnumVARIANT ) );
    BOOST_CHECK( hr == S_OK );
    BOOST_CHECK( pEnumVARIANT != nullptr );
    for ( int i = 0; i < 5; i++ )
    {
        VARIANT value{};
        ULONG retrieved = 0;
        hr = pEnumVARIANT->Next( 1, &value, &retrieved );
        BOOST_CHECK( hr == S_OK );
        BOOST_CHECK( retrieved == 1 );
        auto expectedValue = i + 6;
        BOOST_CHECK( value.vt == VT_I4 );
        BOOST_CHECK( value.intVal == expectedValue );
        VariantClear( &value );
    }
    pEnumVARIANT->Release( );

    hr = impl->QueryInterface( __uuidof( IUnknown ), reinterpret_cast<void**>( &pUnknown ) );
    BOOST_CHECK( hr == S_OK );
    BOOST_CHECK( pUnknown != nullptr );

    hr = impl->QueryInterface( __uuidof( IEnumVARIANT ), reinterpret_cast<void**>( &pEnumVARIANT ) );
    pUnknown->Release( );
    pEnumVARIANT->Reset( );
    BOOST_CHECK( hr == S_OK );
    BOOST_CHECK( pEnumVARIANT != nullptr );
    for ( int i = 0; i < 5; i++ )
    {
        VARIANT value{};
        ULONG retrieved = 0;
        hr = pEnumVARIANT->Next( 1, &value, &retrieved );
        BOOST_CHECK( hr == S_OK );
        BOOST_CHECK( retrieved == 1 );
        auto expectedValue = i + 1;
        BOOST_CHECK( value.vt == VT_I4 );
        BOOST_CHECK( value.intVal == expectedValue );
        VariantClear( &value );
    }
    pEnumVARIANT->Release( );
    
    hr = impl->QueryInterface( __uuidof( IEnumUnknown ), reinterpret_cast<void**>( &pEnumUnknown ) );
    BOOST_CHECK( hr == E_NOINTERFACE );
    BOOST_CHECK( pEnumUnknown == nullptr );

    delete impl;
}

namespace
{
    class FiniteStringEnumerator : public IEnumString
    {
        ULONG references_ = 1;
        ULONG position_ = 0;
    public:
        HRESULT failure = S_OK;
        HRESULT queryFailure = S_OK;
        ULONG total = 3;

        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID iid, void** result ) override
        {
            if ( !result ) return E_POINTER;
            *result = nullptr;
            if ( FAILED( queryFailure ) ) return queryFailure;
            if ( iid == __uuidof( IUnknown ) || iid == __uuidof( IEnumString ) )
            {
                *result = static_cast<IEnumString*>( this );
                AddRef( );
                return S_OK;
            }
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE Next( ULONG count, LPOLESTR* values, ULONG* fetched ) override
        {
            if ( FAILED( failure ) ) return failure;
            if ( !values || !fetched ) return E_POINTER;
            *fetched = 0;
            while ( *fetched < count && position_ < total )
            {
                const wchar_t* text = position_ == 0 ? L"first" : position_ == 1 ? L"second" : L"third";
                const size_t bytes = ( wcslen( text ) + 1 ) * sizeof( wchar_t );
                auto value = static_cast<wchar_t*>( CoTaskMemAlloc( bytes ) );
                if ( !value ) return E_OUTOFMEMORY;
                wmemcpy_s( value, bytes / sizeof( wchar_t ), text, bytes / sizeof( wchar_t ) );
                values[(*fetched)++] = value;
                ++position_;
            }
            return *fetched == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Skip( ULONG count ) override
        {
            const ULONG remaining = total - position_;
            const ULONG skipped = ( std::min )( count, remaining );
            position_ += skipped;
            return skipped == count ? S_OK : S_FALSE;
        }
        HRESULT STDMETHODCALLTYPE Reset( ) override { position_ = 0; return S_OK; }
        HRESULT STDMETHODCALLTYPE Clone( IEnumString** ) override { return E_NOTIMPL; }
    };

    struct IteratorItem
    {
        std::uint64_t index = 0;
        std::uint64_t Value( ) const { return index; }
        std::uint64_t MutableValue( ) { return index; }
    };
    struct IteratorList
    {
        bool fail = false;
        std::uint64_t GetCount( ) const { return ( std::uint64_t( 1 ) << 32 ) + 4; }
        IteratorItem GetItem( std::uint64_t index ) const
        {
            if ( fail ) throw std::runtime_error( "lookup failed" );
            return { index };
        }
    };
    using TestListIterator = Com::Internal::ListIterator<Com::Internal::ListTraits<IteratorList, IteratorItem, std::uint64_t>>;
    class DerivedListIterator : public Com::Internal::ListIteratorAdapter<DerivedListIterator, Com::Internal::ListTraits<IteratorList, IteratorItem, std::uint64_t>>
    {
        using Base = Com::Internal::ListIteratorAdapter<DerivedListIterator, Com::Internal::ListTraits<IteratorList, IteratorItem, std::uint64_t>>;
    public:
        using Base::Base;
    };

    class TestClassFactory : public IClassFactory
    {
        ULONG references_ = 1;
        IEnumString* value_;
    public:
        explicit TestClassFactory( IEnumString* value ) : value_( value ) { }
        HRESULT STDMETHODCALLTYPE QueryInterface( REFIID iid, void** result ) override
        {
            if ( !result ) return E_POINTER;
            *result = nullptr;
            if ( iid == __uuidof( IUnknown ) || iid == __uuidof( IClassFactory ) )
            {
                *result = static_cast<IClassFactory*>( this );
                AddRef( );
                return S_OK;
            }
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef( ) override { return ++references_; }
        ULONG STDMETHODCALLTYPE Release( ) override { return --references_; }
        HRESULT STDMETHODCALLTYPE CreateInstance( IUnknown* outer, REFIID iid, void** result ) override
        {
            if ( outer ) return CLASS_E_NOAGGREGATION;
            return value_->QueryInterface( iid, result );
        }
        HRESULT STDMETHODCALLTYPE LockServer( BOOL ) override { return S_OK; }
    };
}

BOOST_AUTO_TEST_CASE( EnumStringEndAndPartialResults )
{
    FiniteStringEnumerator source;
    EnumString enumerator( &source, true );
    WideString value;
    const bool first = enumerator.Next( value ) && value == L"first";
    BOOST_TEST( first );
    std::vector<WideString> values{ L"existing" };
    const bool full = enumerator.Next( 4, values );
    const bool partial = !full && values.size( ) == 3 && values[0] == L"existing" && values[1] == L"second" && values[2] == L"third";
    BOOST_TEST( partial );
    value = L"unchanged";
    const bool exhausted = !enumerator.Next( value ) && value == L"unchanged";
    BOOST_TEST( exhausted );
    enumerator.Reset( );
    std::vector<WideString> all{ L"existing" };
    enumerator.All( all );
    const bool complete = all.size( ) == 4 && all[1] == L"first" && all[2] == L"second" && all[3] == L"third";
    BOOST_TEST( complete );
    enumerator.Reset( );
    LPOLESTR raw[4]{};
    ULONG fetched = 0;
    const bool rawFull = enumerator.Next( 4, raw, &fetched );
    const bool rawPartial = !rawFull && fetched == 3;
    BOOST_TEST( rawPartial );
    for ( auto entry : raw ) CoTaskMemFree( entry );
    source.total = 35;
    enumerator.Reset( );
    std::vector<WideString> many;
    enumerator.All( many );
    const bool multipleBatches = many.size( ) == 35 && many.front( ) == L"first" && many.back( ) == L"third";
    BOOST_TEST( multipleBatches );
    source.failure = E_FAIL;
    BOOST_CHECK_THROW( enumerator.Next( value ), std::exception );
    BOOST_CHECK_THROW( enumerator.Next( 1, values ), std::exception );
    BOOST_CHECK_THROW( enumerator.Next( 1, raw, &fetched ), std::exception );
    BOOST_CHECK_THROW( enumerator.All( all ), std::exception );
}

BOOST_AUTO_TEST_CASE( ComOwnershipAndFactoryRegression )
{
    FiniteStringEnumerator source;
    TestClassFactory factoryImpl( &source );
    ClassFactory factory( &factoryImpl, true );
    auto wrapped = factory.CreateInstance<EnumString>( );
    WideString value;
    const bool created = wrapped.Next( value ) && value == L"first";
    BOOST_TEST( created );
    auto withOuter = factory.CreateInstance<EnumString>( static_cast<IUnknown*>( nullptr ) );
    const bool typed = static_cast<bool>( withOuter );
    BOOST_TEST( typed );
    Com::Attached<EnumString> attached( wrapped );
    const bool same = attached == wrapped;
    BOOST_TEST( same );
    attached = wrapped;
    ComPtr<IEnumString> ptr( &source );
    source.AddRef( );
    IEnumString& reference = *ptr;
    const bool dereferenced = &reference == &source;
    BOOST_TEST( dereferenced );
    Harlinn::Common::Core::Unknown owning( &source, true );
    source.queryFailure = E_NOINTERFACE;
    const bool unsupported = !owning.As<IEnumString>( );
    BOOST_TEST( unsupported );
    source.queryFailure = E_FAIL;
    BOOST_CHECK_THROW( owning.As<IEnumString>( ), std::exception );
    source.queryFailure = S_OK;
    Harlinn::Common::Core::Unknown empty;
    IUnknown* queried = reinterpret_cast<IUnknown*>( 1 );
    BOOST_CHECK_THROW( empty.QueryInterface( &queried ), std::exception );
    const bool cleared = queried == nullptr;
    BOOST_TEST( cleared );
    BOOST_CHECK_THROW( empty.QueryInterface( __uuidof( IUnknown ), nullptr ), std::invalid_argument );
    BOOST_CHECK_THROW( Harlinn::Common::Core::Unknown::CoCreateInstanceFromClassId<EnumString>( WideString( L"invalid clsid" ) ), std::exception );
    ModuleHandle module;
    BOOST_CHECK_THROW( Harlinn::Common::Core::Unknown::CoCreateInstanceFromDll<EnumString>( module, CLSID_NULL ), std::exception );
}

BOOST_AUTO_TEST_CASE( ComMemoryAndMacroRegression )
{
    std::vector<int, ComAllocator<int>> values;
    values.push_back( 42 );
    const bool allocated = values.size( ) == 1 && values[0] == 42;
    BOOST_TEST( allocated );
    ComAllocator<int> allocator;
    BOOST_CHECK_THROW( allocator.allocate( ( std::numeric_limits<size_t>::max )( ) ), std::bad_array_new_length );
    ComString text( 5 );
    const bool initialized = text.size( ) == 0 && text.data( )[5] == L'\0';
    BOOST_TEST( initialized );
    text.data( )[0] = L'A';
    text.resize( 8 );
    const bool preserved = text.size( ) == 1 && text.data( )[0] == L'A' && text.data( )[8] == L'\0';
    BOOST_TEST( preserved );
    ComString other;
    ComString& assigned = ( other = std::move( text ) );
    const bool assignment = &assigned == &other && other.size( ) == 1;
    BOOST_TEST( assignment );
    BOOST_CHECK_THROW( other.resize( ( std::numeric_limits<size_t>::max )( ) ), std::bad_array_new_length );
    int evaluations = 0;
    if ( false )
        HCC_COM_CHECK_HRESULT( S_OK );
    else
        ++evaluations;
    HCC_COM_CHECK_HRESULT( ( ++evaluations, S_OK ) );
    const bool macroOk = evaluations == 2;
    BOOST_TEST( macroOk );
}

BOOST_AUTO_TEST_CASE( ComListIteratorRegression )
{
    static_assert( std::random_access_iterator<TestListIterator> );
    static_assert( std::random_access_iterator<DerivedListIterator> );
    IteratorList list;
    const std::uint64_t largeIndex = ( std::uint64_t( 1 ) << 32 ) + 1;
    TestListIterator begin( &list, largeIndex );
    const auto next = begin + 1;
    const bool wideIndex = ( *next ).Value( ) == largeIndex + 1;
    BOOST_TEST( wideIndex );
    std::reverse_iterator<DerivedListIterator> reverse( DerivedListIterator( &list, 3 ) );
    const auto copied = *reverse;
    const bool reverseValue = copied.Value( ) == 2 && reverse->Value( ) == 2 && reverse->MutableValue( ) == 2;
    BOOST_TEST( reverseValue );
    const auto previous = reverse + 1;
    const bool reverseArithmetic = previous->Value( ) == 1 && previous - reverse == 1;
    BOOST_TEST( reverseArithmetic );
    list.fail = true;
    BOOST_CHECK_THROW( ++begin, std::runtime_error );
    list.fail = false;
    const bool unchanged = ( *begin ).Value( ) == largeIndex;
    BOOST_TEST( unchanged );
}

BOOST_AUTO_TEST_CASE( FailedComInitializationKeepsApartmentAlive )
{
    HRESULT first = E_FAIL;
    HRESULT incompatible = S_OK;
    HRESULT apartmentResult = E_FAIL;
    std::thread worker( [&]
    {
        first = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED );
        if ( SUCCEEDED( first ) )
        {
            {
                ComInitialize nested( ThreadModel::MultiThreaded );
                incompatible = nested.Result( );
            }
            APTTYPE apartment;
            APTTYPEQUALIFIER qualifier;
            apartmentResult = CoGetApartmentType( &apartment, &qualifier );
            CoUninitialize( );
        }
    } );
    worker.join( );
    const bool valid = SUCCEEDED( first ) && incompatible == RPC_E_CHANGED_MODE && SUCCEEDED( apartmentResult );
    BOOST_TEST( valid );
}

namespace
{
    class TrackedComObject : public ObjectImpl
    {
        int* destroyed_;
    public:
        explicit TrackedComObject( int* destroyed, bool fail = false ) : destroyed_( destroyed )
        {
            if ( fail ) throw std::bad_alloc( );
        }
        ~TrackedComObject( ) { ++*destroyed_; }
    };

    class DerivedHeapObject : public Com::HeapObject<TrackedComObject>
    {
        int* derivedDestroyed_;
    public:
        DerivedHeapObject( int* destroyed, int* derivedDestroyed )
            : Com::HeapObject<TrackedComObject>( destroyed ), derivedDestroyed_( derivedDestroyed )
        { }
        ~DerivedHeapObject( ) override { ++*derivedDestroyed_; }
    };

    class DispatchObject : public Com::IDispatchImpl<DispatchObject, IDispatch>
    {
    public:
        explicit DispatchObject( const TypeInfo& info ) : Com::IDispatchImpl<DispatchObject, IDispatch>( info ) { }
    };
}

BOOST_AUTO_TEST_CASE( ComObjectIdentityAndFactories )
{
    using Heap = Com::HeapObject<TrackedComObject>;
    using Stack = Com::StackObject<ObjectImpl>;
    static_assert( !std::is_copy_constructible_v<Heap> && !std::is_move_constructible_v<Heap> );
    static_assert( !std::is_copy_constructible_v<Stack> && !std::is_move_constructible_v<Stack> );
    int destroyed = 0;
    int derivedDestroyed = 0;
    auto derived = new DerivedHeapObject( &destroyed, &derivedDestroyed );
    const ULONG references = derived->Release( );
    const bool destroyedDerived = references == 0 && destroyed == 1 && derivedDestroyed == 1;
    BOOST_TEST( destroyedDerived );

    {
        auto object = Heap::CreateObject( &destroyed );
        IEnumString* first = nullptr;
        IEnumVARIANT* second = nullptr;
        IUnknown* identity1 = nullptr;
        IUnknown* identity2 = nullptr;
        const HRESULT firstHr = object->QueryInterface( __uuidof( IEnumString ), reinterpret_cast<void**>( &first ) );
        const HRESULT secondHr = object->QueryInterface( __uuidof( IEnumVARIANT ), reinterpret_cast<void**>( &second ) );
        BOOST_REQUIRE( firstHr == S_OK && secondHr == S_OK );
        first->QueryInterface( __uuidof( IUnknown ), reinterpret_cast<void**>( &identity1 ) );
        second->QueryInterface( __uuidof( IUnknown ), reinterpret_cast<void**>( &identity2 ) );
        const bool sameIdentity = identity1 && identity1 == identity2 && identity1 == object.GetInterfacePointer<IUnknown>( );
        BOOST_TEST( sameIdentity );
        identity1->Release( );
        identity2->Release( );
        first->Release( );
        second->Release( );
    }
    const bool released = destroyed == 2;
    BOOST_TEST( released );

    void* result = reinterpret_cast<void*>( 1 );
    const HRESULT unsupported = Heap::CreateInstance( Guid( __uuidof( IEnumUnknown ) ), &result, &destroyed );
    const bool unsupportedOk = unsupported == E_NOINTERFACE && result == nullptr && destroyed == 3;
    BOOST_TEST( unsupportedOk );
    const HRESULT failure = Heap::CreateInstance( &result, &destroyed, true );
    const bool failureOk = failure == E_OUTOFMEMORY && result == nullptr && destroyed == 3;
    BOOST_TEST( failureOk );
    result = reinterpret_cast<void*>( 1 );
    const HRESULT queryFailure = Heap::CreateInstance( Guid( __uuidof( IEnumString ) ), &result, &destroyed, true );
    const bool queryFailureOk = queryFailure == E_OUTOFMEMORY && result == nullptr && destroyed == 3;
    BOOST_TEST( queryFailureOk );
    const HRESULT pointerFailure = Heap::CreateInstance( static_cast<void**>( nullptr ), &destroyed );
    const bool pointerOk = pointerFailure == E_POINTER;
    BOOST_TEST( pointerOk );
    const HRESULT created = Heap::CreateInstance( Guid( __uuidof( IEnumVARIANT ) ), &result, &destroyed );
    const bool createdOk = created == S_OK && result != nullptr;
    BOOST_REQUIRE( createdOk );
    static_cast<IEnumVARIANT*>( result )->Release( );
    result = nullptr;
    const HRESULT identityCreated = Heap::CreateInstance( &result, &destroyed );
    const bool identityOk = identityCreated == S_OK && result != nullptr;
    BOOST_REQUIRE( identityOk );
    static_cast<IUnknown*>( result )->Release( );
    const bool allDestroyed = destroyed == 5;
    BOOST_TEST( allDestroyed );

    Stack stack;
    const HRESULT nullQuery = stack.QueryInterface( __uuidof( IUnknown ), nullptr );
    void* missing = reinterpret_cast<void*>( 1 );
    const HRESULT noInterface = stack.QueryInterface( __uuidof( IEnumUnknown ), &missing );
    IEnumString* stackInterface = nullptr;
    const HRESULT stackQuery = stack.QueryInterface( __uuidof( IEnumString ), reinterpret_cast<void**>( &stackInterface ) );
    BOOST_REQUIRE( stackQuery == S_OK && stackInterface != nullptr );
    const ULONG afterRelease = stackInterface->Release( );
    const bool stackOk = nullQuery == E_POINTER && noInterface == E_NOINTERFACE && missing == nullptr && afterRelease == 1;
    BOOST_TEST( stackOk );
}

BOOST_AUTO_TEST_CASE( DispatchTypeInformationContracts )
{
    TypeInfo empty;
    Com::StackObject<DispatchObject> dispatch( empty );
    UINT count = 99;
    const HRESULT countHr = dispatch.GetTypeInfoCount( &count );
    const bool countOk = countHr == S_OK && count == 0 && dispatch.GetTypeInfoCount( nullptr ) == E_POINTER;
    BOOST_TEST( countOk );
    ITypeInfo* output = reinterpret_cast<ITypeInfo*>( 1 );
    const HRESULT missing = dispatch.GetTypeInfo( 0, LOCALE_USER_DEFAULT, &output );
    const bool missingOk = missing == E_NOTIMPL && output == nullptr;
    BOOST_TEST( missingOk );
    output = reinterpret_cast<ITypeInfo*>( 1 );
    const HRESULT invalidIndex = dispatch.GetTypeInfo( 1, LOCALE_USER_DEFAULT, &output );
    const bool indexOk = invalidIndex == DISP_E_BADINDEX && output == nullptr && dispatch.GetTypeInfo( 0, 0, nullptr ) == E_POINTER;
    BOOST_TEST( indexOk );
    LPOLESTR name = const_cast<LPOLESTR>( L"missing" );
    DISPID id = 0;
    DISPPARAMS parameters{};
    const bool argumentOk = dispatch.GetIDsOfNames( __uuidof( IUnknown ), &name, 1, 0, &id ) == DISP_E_UNKNOWNINTERFACE &&
        dispatch.Invoke( 0, __uuidof( IUnknown ), 0, 0, &parameters, nullptr, nullptr, nullptr ) == DISP_E_UNKNOWNINTERFACE &&
        dispatch.GetIDsOfNames( IID_NULL, nullptr, 1, 0, &id ) == E_POINTER &&
        dispatch.Invoke( 0, IID_NULL, 0, 0, nullptr, nullptr, nullptr, nullptr ) == E_POINTER &&
        dispatch.GetIDsOfNames( IID_NULL, &name, 1, 0, &id ) == E_NOTIMPL &&
        dispatch.Invoke( 0, IID_NULL, 0, 0, &parameters, nullptr, nullptr, nullptr ) == E_NOTIMPL;
    BOOST_TEST( argumentOk );

    INTERFACEDATA data{};
    ITypeInfo* rawInfo = nullptr;
    const HRESULT infoHr = CreateDispTypeInfo( &data, LOCALE_SYSTEM_DEFAULT, &rawInfo );
    BOOST_REQUIRE( infoHr == S_OK && rawInfo != nullptr );
    TypeInfo info( rawInfo );
    Com::StackObject<DispatchObject> withInfo( info );
    count = 0;
    output = nullptr;
    const HRESULT availableCount = withInfo.GetTypeInfoCount( &count );
    const HRESULT availableInfo = withInfo.GetTypeInfo( 0, 0, &output );
    const bool infoOk = availableCount == S_OK && count == 1 && availableInfo == S_OK && output == rawInfo;
    BOOST_TEST( infoOk );
    if ( output ) output->Release( );
    const HRESULT nameHr = withInfo.GetIDsOfNames( IID_NULL, &name, 1, LOCALE_SYSTEM_DEFAULT, &id );
    const bool forwarded = nameHr == DISP_E_UNKNOWNNAME;
    BOOST_TEST( forwarded );
}

namespace
{
    struct ModuleTestImplementation
    {
        using InterfaceType = IUnknown;
        static HRESULT Create( IUnknown*, REFIID, void** ) { return E_NOTIMPL; }
    };

    class ModuleTestObject : public Com::ModuleObjectBase<ModuleTestObject, IUnknown>
    {
    public:
        explicit ModuleTestObject( Com::Module& module ) : ModuleObjectBase( module ) { }
    };
}

BOOST_AUTO_TEST_CASE( ModuleFactoryAndObjectLifetime )
{
    Com::Module module( L"ModuleTest", GUID_NULL );
    module.RegisterUnknown<ModuleTestImplementation>( CLSID_StdFont );
    module.RegisterUnknown<ModuleTestImplementation>( CLSID_StdPicture );
    BOOST_CHECK_THROW( module.RegisterUnknown<ModuleTestImplementation>( CLSID_StdFont ), std::invalid_argument );
    BOOST_TEST( module.CanUnloadNow( ) == S_OK );

    void* output = reinterpret_cast<void*>( 1 );
    BOOST_TEST( module.GetClassObject( CLSID_NULL, IID_IUnknown, &output ) == CLASS_E_CLASSNOTAVAILABLE );
    BOOST_TEST( output == nullptr );
    BOOST_TEST( module.GetClassObject( CLSID_NULL, IID_IUnknown, nullptr ) == E_POINTER );
    output = reinterpret_cast<void*>( 1 );
    BOOST_TEST( module.GetClassObject( CLSID_StdFont, IID_IEnumString, &output ) == E_NOINTERFACE );
    BOOST_TEST( output == nullptr );
    BOOST_TEST( module.CanUnloadNow( ) == S_OK );

    IClassFactory* factory = nullptr;
    BOOST_REQUIRE( module.GetClassObject( CLSID_StdFont, IID_IClassFactory, reinterpret_cast<void**>( &factory ) ) == S_OK );
    BOOST_REQUIRE( factory != nullptr );
    BOOST_TEST( module.CanUnloadNow( ) == S_FALSE );
    output = reinterpret_cast<void*>( 1 );
    BOOST_TEST( factory->CreateInstance( nullptr, IID_IUnknown, &output ) == E_NOTIMPL );
    BOOST_TEST( output == nullptr );
    BOOST_TEST( factory->CreateInstance( nullptr, IID_IUnknown, nullptr ) == E_POINTER );
    BOOST_TEST( factory->LockServer( FALSE ) == E_UNEXPECTED );
    BOOST_TEST( module.ReferenceCount( ) == 1u );
    BOOST_TEST( factory->LockServer( TRUE ) == S_OK );
    factory->Release( );
    BOOST_TEST( module.CanUnloadNow( ) == S_FALSE );

    BOOST_REQUIRE( module.GetClassObject( CLSID_StdPicture, IID_IClassFactory, reinterpret_cast<void**>( &factory ) ) == S_OK );
    BOOST_TEST( factory->LockServer( FALSE ) == S_OK );
    factory->Release( );
    BOOST_TEST( module.CanUnloadNow( ) == S_OK );

    auto object = new ModuleTestObject( module );
    BOOST_TEST( module.CanUnloadNow( ) == S_FALSE );
    output = reinterpret_cast<void*>( 1 );
    BOOST_TEST( object->QueryInterface( IID_IEnumString, &output ) == E_NOINTERFACE );
    BOOST_TEST( output == nullptr );
    BOOST_TEST( object->QueryInterface( IID_IUnknown, nullptr ) == E_POINTER );
    IUnknown* unknown = nullptr;
    BOOST_REQUIRE( object->QueryInterface( IID_IUnknown, reinterpret_cast<void**>( &unknown ) ) == S_OK );
    object->Release( );
    BOOST_TEST( module.CanUnloadNow( ) == S_FALSE );
    unknown->Release( );
    BOOST_TEST( module.CanUnloadNow( ) == S_OK );
}

BOOST_AUTO_TEST_CASE( ModuleRegistrationFailureRestoresState )
{
    Com::Module module( L"ModuleTest", GUID_NULL );
    module.SetModuleHandle( reinterpret_cast<HMODULE>( 1 ) );
    BOOST_TEST( FAILED( module.RegisterServer( ) ) );
    BOOST_TEST( !module.Registering( ) );
    BOOST_TEST( FAILED( module.UnregisterServer( ) ) );
    BOOST_TEST( !module.Unregistering( ) );
}

BOOST_AUTO_TEST_CASE( UnknownEnumerationOwnershipAndErrors )
{
    using CoreUnknown = Harlinn::Common::Core::Unknown;
    static_assert( std::is_convertible_v<EnumUnknown*, CoreUnknown*> );
    EnumerationValue value;
    UnknownEnumerator native( value );
    EnumUnknown enumerator( &native, true );
    {
        CoreUnknown item;
        bool ok = enumerator.Next( item );
        BOOST_TEST( ok );
        ok = enumerator.Next( item );
        BOOST_TEST( ok );
        ok = value.references == 2;
        BOOST_TEST( ok );
        std::vector<CoreUnknown> items;
        ok = enumerator.Next( 4, items );
        BOOST_TEST( ok );
        ok = items.size( ) == 1 && value.references == 3;
        BOOST_TEST( ok );
        ok = !enumerator.Next( 4, items ) && items.empty( );
        BOOST_TEST( ok );
        enumerator.Reset( );
        ok = enumerator.TrySkip( 2 ) && !enumerator.TrySkip( 2 );
        BOOST_TEST( ok );
        enumerator.Reset( );
        ok = enumerator.Next( 2, items );
        BOOST_TEST( ok );
        native.fail = true;
        BOOST_CHECK_THROW( enumerator.Next( 2, items ), std::exception );
        ok = items.size( ) == 2 && value.references == 4;
        BOOST_TEST( ok );
        enumerator.Reset( );
        BOOST_CHECK_THROW( enumerator.Next( item ), std::exception );
        BOOST_CHECK_THROW( enumerator.TrySkip( 1 ), std::exception );
        ok = value.references == 4;
        BOOST_TEST( ok );
        ok = !enumerator.Next( 0, items ) && items.empty( );
        BOOST_TEST( ok );
        EnumUnknown empty;
        BOOST_CHECK_THROW( empty.Next( 0, items ), std::exception );
    }
    bool released = value.references == 1;
    BOOST_TEST( released );
}

BOOST_AUTO_TEST_CASE( VariantEnumerationBatchesAndErrors )
{
    EnumerationValue value;
    VariantEnumerator native( value );
    EnumVARIANT enumerator( &native, true );
    {
        std::vector<Variant> items;
        bool ok = enumerator.Next( 2, items );
        BOOST_TEST( ok );
        ok = items.size( ) == 2 && items[0].vt == VT_UNKNOWN && items[0].punkVal == &value && value.references == 3;
        BOOST_TEST( ok );
        ok = enumerator.Next( 4, items );
        BOOST_TEST( ok );
        ok = items.size( ) == 1 && value.references == 2;
        BOOST_TEST( ok );
        ok = !enumerator.Next( 1, items ) && items.empty( ) && value.references == 1;
        BOOST_TEST( ok );
        enumerator.Reset( );
        ok = enumerator.TrySkip( 2 ) && !enumerator.TrySkip( 2 );
        BOOST_TEST( ok );
        enumerator.Reset( );
        ok = enumerator.Next( 2, items );
        BOOST_TEST( ok );
        native.fail = true;
        BOOST_CHECK_THROW( enumerator.Next( 2, items ), std::exception );
        ok = items.size( ) == 2 && value.references == 3;
        BOOST_TEST( ok );
        enumerator.Reset( );
        Variant item( LONG( 42 ) );
        BOOST_CHECK_THROW( enumerator.Next( item ), std::exception );
        BOOST_CHECK_THROW( enumerator.TrySkip( 1 ), std::exception );
        ok = value.references == 3 && item.vt == VT_I4 && item.lVal == 42;
        BOOST_TEST( ok );
        native.fail = false;
        enumerator.Reset( );
        ok = enumerator.Next( item ) && item.vt == VT_UNKNOWN && item.punkVal == &value;
        BOOST_TEST( ok );
        ok = value.references == 4;
        BOOST_TEST( ok );
        item.Clear( );
        ok = !enumerator.Next( 0, items ) && items.empty( ) && value.references == 1;
        BOOST_TEST( ok );
        EnumVARIANT empty;
        BOOST_CHECK_THROW( empty.Next( 0, items ), std::exception );
    }
    bool released = value.references == 1;
    BOOST_TEST( released );
}

BOOST_AUTO_TEST_CASE( StreamClassIdentifierRoundTrip )
{
    IStream* native = nullptr;
    auto hr = CreateStreamOnHGlobal( nullptr, TRUE, &native );
    BOOST_REQUIRE( SUCCEEDED( hr ) );
    Stream stream( native );
    stream.WriteClassId( CLSID_StdFont );
    stream.Seek( 0, IO::SeekOrigin::StartOfFile );
    auto id = stream.ReadClassId( );
    bool matches = IsEqualCLSID( id, CLSID_StdFont ) != FALSE;
    BOOST_TEST( matches );
}

BOOST_AUTO_TEST_CASE( PersistAndBindContextForwarding )
{
    PersistFileMock file;
    PersistFile wrapper( &file, true );
    wrapper.Save( L"test", TRUE );
    bool ok = file.saveCalls == 1 && file.loadCalls == 0 && file.remembered == TRUE;
    BOOST_TEST( ok );
    PersistStreamMock nativeStream;
    PersistStream stream( &nativeStream, true );
    ok = stream.IsDirty( );
    BOOST_TEST( ok );
    nativeStream.response = S_FALSE;
    ok = !stream.IsDirty( );
    BOOST_TEST( ok );
    nativeStream.response = E_ACCESSDENIED;
    BOOST_CHECK_THROW( stream.IsDirty( ), std::exception );
    PersistStreamInitMock nativeInit;
    PersistStreamInit init( &nativeInit, true );
    ok = init.GetSizeMax( ) == 0x123456789ULL;
    BOOST_TEST( ok );
    BOOST_CHECK_THROW( init.GetSizeMax( nullptr ), std::exception );

    auto context = BindCtx::Create( );
    BIND_OPTS options{};
    options.cbStruct = sizeof( options );
    options.grfMode = STGM_READWRITE;
    context.SetBindOptions( &options );
    BIND_OPTS actual{};
    actual.cbStruct = sizeof( actual );
    context.GetBindOptions( &actual );
    ok = actual.grfMode == STGM_READWRITE;
    BOOST_TEST( ok );
}

BOOST_AUTO_TEST_CASE( StorageClassIdentifierAndMediumOwnership )
{
    ILockBytes* bytes = nullptr;
    auto hr = CreateILockBytesOnHGlobal( nullptr, TRUE, &bytes );
    BOOST_REQUIRE( SUCCEEDED( hr ) );
    IStorage* native = nullptr;
    hr = StgCreateDocfileOnILockBytes( bytes, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &native );
    bytes->Release( );
    BOOST_REQUIRE( SUCCEEDED( hr ) );
    ILockBytes* rawBuffer = nullptr;
    hr = CreateILockBytesOnHGlobal( nullptr, TRUE, &rawBuffer );
    BOOST_REQUIRE( SUCCEEDED( hr ) );
    LockBytes buffer( rawBuffer );
    const char original[] = "data";
    char copied[sizeof( original )]{};
    auto written = buffer.WriteAt( 7, original, sizeof( original ) );
    auto read = buffer.ReadAt( 7, copied, sizeof( copied ) );
    bool contentsMatch = written == sizeof( original ) && read == sizeof( copied ) && std::equal( std::begin( original ), std::end( original ), std::begin( copied ) );
    BOOST_TEST( contentsMatch );
    buffer.SetSize( 4 );
    STATSTG bufferStat{};
    buffer.Stat( &bufferStat, STATFLAG_NONAME );
    bool sizeCorrect = bufferStat.cbSize.QuadPart == 4;
    BOOST_TEST( sizeCorrect );
    Storage storage( native );
    storage.WriteClassId( CLSID_StdFont );
    auto id = storage.ReadClassId( );
    bool ok = IsEqualCLSID( id, CLSID_StdFont ) != FALSE;
    BOOST_TEST( ok );
    auto first = storage.CreateStream( L"first", STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE );
    auto second = storage.CreateStream( L"second", STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE );
    auto entries = storage.EnumElements( );
    std::vector<STATSTG> stats;
    ok = entries.Next( 3, stats ) && stats.size( ) == 2;
    BOOST_TEST( ok );
    for ( auto& stat : stats ) CoTaskMemFree( stat.pwcsName );
    stats.clear( );
    ok = !entries.Next( 1, stats );
    BOOST_TEST( ok );

    EnumerationValue owner;
    {
        StgMedium medium( true );
        owner.AddRef( );
        medium.Data( )->tymed = TYMED_HGLOBAL;
        medium.Data( )->pUnkForRelease = &owner;
        StgMedium moved( std::move( medium ) );
        ok = moved.Data( ) != nullptr && medium.Data( ) == nullptr && owner.references == 2;
        BOOST_TEST( ok );
    }
    ok = owner.references == 1;
    BOOST_TEST( ok );
    StgMedium detachable( true );
    auto detached = detachable.Detach( );
    ok = detached != nullptr && detachable.Data( ) == nullptr;
    BOOST_TEST( ok );
    ReleaseStgMedium( detached );
    delete detached;
}

BOOST_AUTO_TEST_CASE( OleVerbBatchAndFailureHandling )
{
    VerbEnumeratorMock native;
    EnumOLEVERB verbs( &native, true );
    std::vector<OLEVERB> values;
    bool ok = verbs.Next( 2, values );
    BOOST_TEST( ok );
    ok = native.lastRequested == 2 && values.size( ) == 2 && values[0].lVerb == 1 && values[1].lVerb == 2;
    BOOST_TEST( ok );
    for ( auto& value : values ) CoTaskMemFree( value.lpszVerbName );
    values.clear( );
    ok = verbs.Next( 4, values );
    BOOST_TEST( ok );
    ok = values.size( ) == 1 && values[0].lVerb == 3;
    BOOST_TEST( ok );
    CoTaskMemFree( values[0].lpszVerbName );
    values.clear( );
    ok = !verbs.Next( 0, values );
    BOOST_TEST( ok );
    verbs.Reset( );
    native.fail = true;
    BOOST_CHECK_THROW( verbs.Next( 2, values ), std::exception );
    BOOST_CHECK_THROW( verbs.Next( 2, values ), std::exception );
}

BOOST_AUTO_TEST_CASE( ConnectionDataOwnershipAndEnumeration )
{
    EnumerationValue first;
    EnumerationValue second;
    {
        ConnectData value;
        CONNECTDATA empty{};
        auto hr = value.AssignTo( empty );
        bool ok = hr == S_OK && empty.pUnk == nullptr && empty.dwCookie == 0;
        BOOST_TEST( ok );
        value.Set( 1, &first, true );
        ConnectData shared = value;
        value.SetUnknown( &second, true );
        ok = first.references == 1 && second.references == 2 && shared.Unknown( ) == &second;
        BOOST_TEST( ok );
        value = std::move( shared );
        ok = !shared && value.Unknown( ) == &second && second.references == 2;
        BOOST_TEST( ok );
        CONNECTDATA output{};
        hr = value.AssignTo( output );
        ok = hr == S_OK && output.pUnk == &second && output.dwCookie == 1 && second.references == 3;
        BOOST_TEST( ok );
        hr = value.AssignTo( output );
        ok = hr == S_OK && output.pUnk == &second && second.references == 3;
        BOOST_TEST( ok );
        hr = value.AssignTo( *value.Get( ) );
        ok = hr == S_OK && value.Unknown( ) == &second && second.references == 3;
        BOOST_TEST( ok );
        output.pUnk->Release( );
    }
    bool released = first.references == 1 && second.references == 1;
    BOOST_TEST( released );
    ConnectionsEnumeratorMock native( first );
    EnumConnections connections( &native, true );
    {
        ConnectData item;
        bool ok = connections.Next( item ) && item.Cookie( ) == 1;
        BOOST_TEST( ok );
        ok = connections.Next( item ) && item.Cookie( ) == 2 && first.references == 2;
        BOOST_TEST( ok );
        std::vector<ConnectData> values;
        ok = connections.Next( 3, values ) && values.size( ) == 1 && values[0].Cookie( ) == 3;
        BOOST_TEST( ok );
        connections.Reset( );
        native.fail = true;
        BOOST_CHECK_THROW( connections.Next( item ), std::exception );
        BOOST_CHECK_THROW( connections.Next( 2, values ), std::exception );
        ok = first.references == 3 && item.Cookie( ) == 2 && values.size( ) == 1;
        BOOST_TEST( ok );
    }
    released = first.references == 1;
    BOOST_TEST( released );
}

BOOST_AUTO_TEST_CASE( DataObjectAndReferenceOverloadForwarding )
{
    DataObjectMock nativeData;
    DataObject data( &nativeData, true );
    FORMATETC format{};
    STGMEDIUM medium{};
    medium.tymed = TYMED_HGLOBAL;
    data.GetDataHere( &format, medium );
    bool ok = nativeData.received == &medium;
    BOOST_TEST( ok );
    DWORD output = 0;
    auto cookie = data.DAdvise( &format, 0, nullptr, &output );
    ok = output == 123 && cookie == 123;
    BOOST_TEST( ok );
    cookie = data.DAdvise( &format, 0, nullptr );
    ok = cookie == 123;
    BOOST_TEST( ok );
    medium.tymed = TYMED_NULL;
    BOOST_CHECK_THROW( data.GetDataHere( &format, medium ), std::exception );

    PropertyPageMock nativePage;
    PropertyPage page( &nativePage, true );
    PROPPAGEINFO info{};
    page.GetPageInfo( info );
    ok = info.size.cx == 42;
    BOOST_TEST( ok );
    OleControlMock nativeControl;
    OleControl control( &nativeControl, true );
    MSG message{};
    control.OnMnemonic( message );
    ok = nativeControl.received == &message;
    BOOST_TEST( ok );

    SpecifyPagesMock nativePages;
    SpecifyPropertyPages pages( &nativePages, true );
    auto ids = pages.GetPages( );
    ok = ids.size( ) == 1 && IsEqualGUID( ids[0], CLSID_StdFont );
    BOOST_TEST( ok );
    nativePages.response = E_ACCESSDENIED;
    BOOST_CHECK_THROW( pages.GetPages( ids ), std::exception );
    ok = ids.size( ) == 1 && IsEqualGUID( ids[0], CLSID_StdFont );
    BOOST_TEST( ok );

    ConnectionPointMock nativePoint;
    ConnectionPoint point( &nativePoint, true );
    const auto& returned = point.Unadvise( 17 );
    ok = &returned == &point && nativePoint.lastCookie == 17;
    BOOST_TEST( ok );
    nativePoint.response = E_ACCESSDENIED;
    BOOST_CHECK_THROW( point.Unadvise( 18 ), std::exception );
}

BOOST_AUTO_TEST_CASE( FormatAndMonikerEnumerators )
{
    static FORMATETC formats[2]{};
    formats[0].cfFormat = CF_TEXT;
    formats[0].dwAspect = DVASPECT_CONTENT;
    formats[0].lindex = -1;
    formats[0].tymed = TYMED_HGLOBAL;
    formats[1] = formats[0];
    formats[1].cfFormat = CF_UNICODETEXT;
    auto enumerator = EnumFORMATETC::Create( formats, 2 );
    BOOST_CHECK_THROW( EnumFORMATETC::Create( nullptr, 0 ), std::exception );
    std::vector<FORMATETC> found;
    bool ok = enumerator.Next( 3, found ) && found.size( ) == 2 && found[0].cfFormat == CF_TEXT && found[1].cfFormat == CF_UNICODETEXT;
    BOOST_TEST( ok );
    for ( auto& format : found ) CoTaskMemFree( format.ptd );
    found.clear( );
    ok = !enumerator.Next( 0, found ) && !enumerator.Next( 1, found );
    BOOST_TEST( ok );

    IMoniker* nativeMoniker = nullptr;
    auto hr = CreateItemMoniker( L"!", L"item", &nativeMoniker );
    BOOST_REQUIRE( SUCCEEDED( hr ) );
    Moniker held( nativeMoniker );
    MonikerEnumeratorMock native( nativeMoniker );
    EnumMoniker monikers( &native, true );
    Moniker item;
    ok = monikers.Next( item ) && monikers.Next( item );
    BOOST_TEST( ok );
    std::vector<Moniker> batch;
    ok = monikers.Next( 3, batch ) && batch.size( ) == 1;
    BOOST_TEST( ok );
    monikers.Reset( );
    native.fail = true;
    BOOST_CHECK_THROW( monikers.Next( item ), std::exception );
    BOOST_CHECK_THROW( monikers.Next( 2, batch ), std::exception );
    ok = batch.size( ) == 1 && static_cast<IMoniker*>( item ) == nativeMoniker;
    BOOST_TEST( ok );
}

BOOST_AUTO_TEST_CASE( LicensedFactoryTypedOverloads )
{
    using CoreUnknown = Harlinn::Common::Core::Unknown;
    EnumerationValue value;
    EnumerationValue controlling;
    LicensedFactoryMock native( value );
    ClassFactory2 factory( &native, true );
    CoreUnknown outer( &controlling, true );
    const wchar_t contents[] = { L'a', L'\0', L'b' };
    SysString key( contents, size_t( 3 ) );
    auto nativeKey = const_cast<BSTR>( key.data( ) );
    {
        auto a = factory.CreateInstanceLic<CoreUnknown>( nativeKey );
        auto b = factory.CreateInstanceLic<CoreUnknown>( key );
        auto c = factory.CreateInstanceLic<CoreUnknown>( static_cast<IUnknown*>( &controlling ), nativeKey );
        auto d = factory.CreateInstanceLic<CoreUnknown>( outer, nativeKey );
        auto e = factory.CreateInstanceLic<CoreUnknown>( static_cast<IUnknown*>( &controlling ), key );
        auto f = factory.CreateInstanceLic<CoreUnknown>( outer, key );
        bool ok = a && b && c && d && e && f && native.outer == &controlling && native.key == nativeKey && SysStringLen( native.key ) == 3 && value.references == 7;
        BOOST_TEST( ok );
        IUnknown* raw = nullptr;
        factory.CreateInstanceLic( key, &raw );
        ok = raw == &value && native.key == nativeKey;
        BOOST_TEST( ok );
        raw->Release( );
        factory.CreateInstanceLic( outer, key, &raw );
        ok = raw == &value && native.outer == &controlling && native.key == nativeKey;
        BOOST_TEST( ok );
        raw->Release( );
        SysString emptyKey;
        auto emptyResult = factory.CreateInstanceLic<CoreUnknown>( emptyKey );
        ok = emptyResult && native.key == nullptr;
        BOOST_TEST( ok );
        emptyResult = nullptr;
        native.response = E_ACCESSDENIED;
        BOOST_CHECK_THROW( factory.CreateInstanceLic<CoreUnknown>( key ), std::exception );
        ok = value.references == 7;
        BOOST_TEST( ok );
    }
    bool released = value.references == 1;
    BOOST_TEST( released );
}

BOOST_AUTO_TEST_SUITE_END( )
