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
    BOOST_CHECK_THROW( enumerator.Next( value ), Exception );
    BOOST_CHECK_THROW( enumerator.Next( 1, values ), Exception );
    BOOST_CHECK_THROW( enumerator.Next( 1, raw, &fetched ), Exception );
    BOOST_CHECK_THROW( enumerator.All( all ), Exception );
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
    BOOST_CHECK_THROW( owning.As<IEnumString>( ), Exception );
    source.queryFailure = S_OK;
    Harlinn::Common::Core::Unknown empty;
    IUnknown* queried = reinterpret_cast<IUnknown*>( 1 );
    BOOST_CHECK_THROW( empty.QueryInterface( &queried ), Exception );
    const bool cleared = queried == nullptr;
    BOOST_TEST( cleared );
    BOOST_CHECK_THROW( empty.QueryInterface( __uuidof( IUnknown ), nullptr ), ArgumentNullException );
    BOOST_CHECK_THROW( Harlinn::Common::Core::Unknown::CoCreateInstanceFromClassId<EnumString>( WideString( L"invalid clsid" ) ), Exception );
    ModuleHandle module;
    BOOST_CHECK_THROW( Harlinn::Common::Core::Unknown::CoCreateInstanceFromDll<EnumString>( module, CLSID_NULL ), Exception );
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

BOOST_AUTO_TEST_SUITE_END( )
