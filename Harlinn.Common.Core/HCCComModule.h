#pragma once
#ifndef HCCCOMMODULE_H_
#define HCCCOMMODULE_H_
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

#include <HCCDef.h>
#include <HCCGuid.h>
#include <HCCSync.h>
#include <HCCHandle.h>
#include <HCCRegistry.h>
#include <HCCComImpl.h>
#include <atomic>
#include <mutex>
#include <stdexcept>

namespace Harlinn::Common::Core::Com
{
    class Module;
}

namespace Harlinn::Common::Core::Com::Registry
{
    inline void RegisterModule( const Module& module );
    inline void UnregisterModule( const Module& module );
}


namespace Harlinn::Common::Core::Com
{
    class Module;

    class ModuleClassFactoryBase : public IClassFactory
    {
        Module* module_ = nullptr;
        unsigned long referenceCount_ = 1;
        Guid classId_;
        mutable TypeInfo typeInfo_;
        mutable CriticalSection typeInfoLock_;
    public:
        ModuleClassFactoryBase( Module* module, const Guid& classId )
            : module_( module ), classId_( classId )
        { }
        virtual ~ModuleClassFactoryBase( )
        {

        }

        const Module& Module( ) const
        {
            return *module_;
        }

        const Guid& ClassId( ) const
        {
            return classId_;
        }

        inline TypeInfo GetTypeInfo( ) const;

        /// <summary>Gets the type information for the interface implemented by this factory.</summary>
        /// <returns>The interface type information from the module's type library.</returns>
        inline TypeInfo GetInterfaceTypeInfo( );

        virtual HRESULT STDMETHODCALLTYPE QueryInterface( REFIID riid, void** result ) override
        {
            try
            {
                if ( result )
                {
                    *result = nullptr;
                    if ( riid == __uuidof( IClassFactory ) )
                    {
                        AddRef( );
                        *result = static_cast< IClassFactory* >( this );
                    }
                    else if ( riid == __uuidof( IUnknown ) )
                    {
                        AddRef( );
                        *result = static_cast< IUnknown* >( this );
                    }
                    else
                    {
                        return E_NOINTERFACE;
                    }
                }
                else
                {
                    return E_POINTER;
                }
                return S_OK;
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }

        /// <summary>Adds an external factory reference and keeps its module loaded.</summary>
        /// <returns>The factory reference count, including the module's owning reference.</returns>
        inline ULONG STDMETHODCALLTYPE AddRef( ) override;

        /// <summary>Releases an external factory reference.</summary>
        /// <returns>The remaining factory reference count.</returns>
        inline ULONG STDMETHODCALLTYPE Release( ) override;

        //virtual HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObject ) = 0;

        inline virtual HRESULT STDMETHODCALLTYPE LockServer( BOOL lock );

        virtual Guid GetIID( ) = 0;
        WideString ComponentName( ) const
        {
            auto typeInfo = GetTypeInfo( );
            auto name = typeInfo.GetName( );
            return name.ToString( );
        }

        std::pair<UInt16, UInt16> ComponentVersion( ) const
        {
            auto typeInfo = GetTypeInfo( );
            auto attributes = typeInfo.GetTypeAttributes( );
            auto version = attributes.Version( );
            if ( version.first == 0 )
            {
                version.first = 1;
            }
            return version;
        }


    };

    using ModuleClassFactoryPointer = std::unique_ptr<ModuleClassFactoryBase>;



    // Expects ImplementationT to implement:
    // 
    // 1:
    //      using InterfaceType = <the type of the interface>;
    // 
    //  For instance:
    // 
    //      using InterfaceType = IString;
    //
    template<typename ImplementationT>
    class ModuleClassFactoryT : public ModuleClassFactoryBase
    {
    public:
        using Base = ModuleClassFactoryBase;
        using ImplementationType = ImplementationT;
        using InterfaceType = typename ImplementationT::InterfaceType;

        ModuleClassFactoryT( Com::Module* module, const Guid& classId )
            : Base( module, classId )
        {
        }

        virtual Guid GetIID( ) override
        {
            return __uuidof( InterfaceType );
        }
    };


    // Expects ImplementationT to implement:
    // 
    //   static HRESULT Create( IUnknown* outerInterface, REFIID interfaceId, void** result )
    //
    template<typename ImplementationT>
    class ModuleClassFactory : public ModuleClassFactoryT<ImplementationT>
    {
    public:
        using Base = ModuleClassFactoryT<ImplementationT>;
        using ImplementationType = ImplementationT;

        ModuleClassFactory( Com::Module* module, const Guid& classId )
            : Base( module, classId )
        {
        }

        HRESULT STDMETHODCALLTYPE CreateInstance( IUnknown* outerInterface, REFIID interfaceId, void** result ) override
        {
            if ( !result ) return E_POINTER;
            *result = nullptr;
            try
            {
                return ImplementationT::Create( outerInterface, interfaceId, result );
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }
    };


    // Expects ImplementationT to implement:
    // 
    //   static HRESULT Create( const TypeInfo& typeInfo, IUnknown* outerInterface, REFIID interfaceId, void** result )
    //
    template<typename ImplementationT>
    class ModuleDispatchClassFactory : public ModuleClassFactoryT<ImplementationT>
    {
    public:
        using Base = ModuleClassFactoryT<ImplementationT>;
        using ImplementationType = ImplementationT;

        ModuleDispatchClassFactory( Com::Module* module, const Guid& classId )
            : Base( module, classId )
        {
        }

        HRESULT STDMETHODCALLTYPE CreateInstance( IUnknown* outerInterface, REFIID interfaceId, void** result ) override
        {
            if ( !result ) return E_POINTER;
            *result = nullptr;
            try
            {
                auto typeInfo = Base::GetInterfaceTypeInfo( );
                return ImplementationT::Create( typeInfo, outerInterface, interfaceId, result );
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }
    };

#ifndef HCC_COM_MODULE_EXPORT
#define HCC_COM_MODULE_EXPORT __declspec(dllimport)
#endif
    
    /// <summary>Owns class factories and tracks COM objects, factory references, and server locks.</summary>
    /// <remarks>The module must outlive all COM references. Register classes before concurrent activation begins.</remarks>
    class Module
    {
    public:
        using FactoryMap = std::unordered_map<Guid, ModuleClassFactoryPointer>;
        using iterator = FactoryMap::iterator;
        using const_iterator = FactoryMap::const_iterator;
        using size_type = FactoryMap::size_type;
        using value_type = FactoryMap::value_type;
        using key_type = FactoryMap::key_type;
        using mapped_type = FactoryMap::mapped_type;
    private:
        // This must be placed in the exe/dll implementing the module
        HCC_COM_MODULE_EXPORT static Module* instance_;

        WideString applicationName_;
        Guid libId_;
        ModuleHandle moduleHandle_;
        std::atomic<ULONG> referenceCount_ = 0;
        std::atomic<ULONG> serverLockCount_ = 0;
        mutable CriticalSection criticalSection_;
        CriticalSection registrationLock_;
        FactoryMap classFactories_;
        mutable TypeLib2 typeLibrary_;
        std::atomic_bool registering_ = false;
        std::atomic_bool unregistering_ = false;

        class RegistrationFlagScope
        {
            std::atomic_bool& flag_;
            bool previous_;
        public:
            explicit RegistrationFlagScope( std::atomic_bool& flag )
                : flag_( flag ), previous_( flag.exchange( true ) )
            { }
            ~RegistrationFlagScope( ) { flag_.store( previous_ ); }
        };
    public:
        Module(const wchar_t* applicationName, const Guid& libId )
            : applicationName_( applicationName ), libId_( libId )
        { }

        [[nodiscard]] static Module* Instance( )
        {
            return instance_;
        }

        [[nodiscard]] bool Registering( ) const
        {
            return registering_;
        }
        void SetRegistering( bool value )
        {
            registering_ = value;
        }

        [[nodiscard]] bool Unregistering( ) const
        {
            return unregistering_;
        }
        void SetUnregistering( bool value )
        {
            unregistering_ = value;
        }

        // Called by the ModuleObjectBase constructor and 
        // ModuleClassFactoryBase::LockServer
        ULONG AddReference( )
        {
            return referenceCount_.fetch_add( 1, std::memory_order_acq_rel ) + 1;
        }

        // Called by the ModuleObjectBase destructor and
        // ModuleClassFactoryBase::LockServer
        ULONG ReleaseReference( )
        {
            auto current = referenceCount_.load( std::memory_order_acquire );
            do
            {
                if ( current == 0 ) throw std::logic_error( "Unbalanced COM module release" );
            } while ( !referenceCount_.compare_exchange_weak( current, current - 1, std::memory_order_acq_rel ) );
            return current - 1;
        }

        [[nodiscard]] ULONG ReferenceCount( ) const
        {
            return referenceCount_.load( std::memory_order_acquire );
        }

        /// <summary>Balances an explicit server lock independently of object and factory references.</summary>
        /// <param name="lock">True to acquire a server lock; false to release one.</param>
        /// <returns>S_OK, or E_UNEXPECTED if there is no server lock to release.</returns>
        HRESULT LockServer( bool lock )
        {
            if ( lock )
            {
                AddReference( );
                serverLockCount_.fetch_add( 1, std::memory_order_release );
            }
            else
            {
                auto count = serverLockCount_.load( std::memory_order_acquire );
                do
                {
                    if ( count == 0 ) return E_UNEXPECTED;
                } while ( !serverLockCount_.compare_exchange_weak( count, count - 1, std::memory_order_acq_rel ) );
                ReleaseReference( );
            }
            return S_OK;
        }

        [[nodiscard]] iterator begin( )
        {
            return classFactories_.begin( );
        }
        [[nodiscard]] iterator end( )
        {
            return classFactories_.end( );
        }
        [[nodiscard]] const_iterator begin( ) const
        {
            return classFactories_.begin( );
        }
        [[nodiscard]] const_iterator end( ) const
        {
            return classFactories_.end( );
        }
        [[nodiscard]] const_iterator cbegin( ) const
        {
            return classFactories_.cbegin( );
        }
        [[nodiscard]] const_iterator cend( ) const
        {
            return classFactories_.cend( );
        }
        [[nodiscard]] size_type size( ) const
        {
            return classFactories_.size( );
        }
        [[nodiscard]] bool constains( const Guid& classId ) const
        {
            return classFactories_.contains( classId );
        }

        [[nodiscard]] iterator find( const Guid& classId )
        {
            return classFactories_.find( classId );
        }
        [[nodiscard]] const_iterator find( const Guid& classId ) const
        {
            return classFactories_.find( classId );
        }
        

        [[nodiscard]] const WideString& ApplicationName() const
        {
            return applicationName_;
        }

        void SetModuleHandle( HMODULE moduleHandle )
        {
            moduleHandle_.SetValue( moduleHandle, false );
        }

        [[nodiscard]] WideString ModuleFileName( ) const
        {
            return moduleHandle_.ModuleFileName( );
        }

        [[nodiscard]] TypeLib2 TypeLibrary( ) const
        {
            std::unique_lock lock( criticalSection_ );
            if ( !typeLibrary_ )
            {
                typeLibrary_ = TypeLib2::LoadTypeLib( ModuleFileName( ) );
            }
            return typeLibrary_;
        }

        [[nodiscard]] TypeInfo GetTypeInfo( const Guid& id ) const
        {
            auto tlb = TypeLibrary( );
            return tlb.GetTypeInfoOfGuid( id );
        }

        [[nodiscard]] TypeInfo GetTypeInfo( const Guid& id, TYPEKIND expectedTypeKind ) const
        {
            auto tlb = TypeLibrary( );
            return tlb.GetTypeInfoOfGuid( id, expectedTypeKind );
        }

        template<typename ImplementationT>
        void RegisterUnknown( const Guid& classId )
        {
            auto factory = std::make_unique< ModuleClassFactory<ImplementationT> >( this, classId );
            if ( !classFactories_.emplace( classId, std::move( factory ) ).second )
            {
                throw std::invalid_argument( "COM class is already registered in this module" );
            }
        }

        template<typename ImplementationT>
        void RegisterDispatch( const Guid& classId )
        {
            auto factory = std::make_unique< ModuleDispatchClassFactory<ImplementationT> >( this, classId );
            if ( !classFactories_.emplace( classId, std::move( factory ) ).second )
            {
                throw std::invalid_argument( "COM class is already registered in this module" );
            }
        }

        template<typename ImplementationT>
        void Register( const Guid& classId )
        {
            if constexpr ( std::is_base_of_v<IDispatch, std::remove_cvref_t<ImplementationT> > )
            {
                RegisterDispatch<ImplementationT>( classId );
            }
            else
            {
                RegisterUnknown<ImplementationT>( classId );
            }
        }

        [[nodiscard]] HRESULT RegisterServer( )
        {
            try
            {
                std::lock_guard registrationGuard( registrationLock_ );
                RegistrationFlagScope flag( registering_ );
                {
                    std::lock_guard typeLibraryGuard( criticalSection_ );
                    typeLibrary_ = TypeLib2::LoadTypeLib( ModuleFileName( ), REGKIND::REGKIND_REGISTER );
                }
                Registry::RegisterModule( *this );
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }

        [[nodiscard]] HRESULT UnregisterServer( )
        {
            try
            {
                std::lock_guard registrationGuard( registrationLock_ );
                RegistrationFlagScope flag( unregistering_ );
                auto typeLibrary = TypeLibrary( );
                Registry::UnregisterModule( *this );
                typeLibrary.Unregister( );
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }

        [[nodiscard]] HRESULT GetClassObject( REFCLSID rclsid, REFIID riid, void** result )
        {
            if ( !result ) return E_POINTER;
            *result = nullptr;
            try
            {
                auto it = find( rclsid );
                if ( it != end( ) )
                {
                    auto& factoryPtr = it->second;
                    return factoryPtr->QueryInterface( riid, result );
                }
                else
                {
                    return CLASS_E_CLASSNOTAVAILABLE;
                }
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }

        [[nodiscard]] HRESULT CanUnloadNow( )
        {
            try
            {
                return ReferenceCount() == 0? S_OK : S_FALSE;
            }
            HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
        }


    };

    inline TypeInfo ModuleClassFactoryBase::GetTypeInfo( ) const
    {
        std::lock_guard guard( typeInfoLock_ );
        if ( !typeInfo_ )
        {
            typeInfo_ = module_->GetTypeInfo( classId_ );
        }
        return typeInfo_;
    }

    inline TypeInfo ModuleClassFactoryBase::GetInterfaceTypeInfo( )
    {
        return module_->GetTypeInfo( GetIID( ) );
    }

    inline ULONG STDMETHODCALLTYPE ModuleClassFactoryBase::AddRef( )
    {
        module_->AddReference( );
        return InterlockedIncrement( &referenceCount_ );
    }

    inline ULONG STDMETHODCALLTYPE ModuleClassFactoryBase::Release( )
    {
        auto count = InterlockedDecrement( &referenceCount_ );
        module_->ReleaseReference( );
        return count;
    }

    inline HRESULT STDMETHODCALLTYPE ModuleClassFactoryBase::LockServer( BOOL lock )
    {
        try
        {
            return module_->LockServer( lock != FALSE );
        }
        HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
    }


    template<typename DerivedT, typename ... InterfaceTypes>
    class ModuleObjectBase : public Internal::Interfaces<DerivedT, InterfaceTypes...>
    {
        ULONG referenceCount_ = 1;
        Com::Module* module_;
    public:
        using DerivedType = DerivedT;
        ModuleObjectBase( ) : module_( Module::Instance( ) )
        {
            if ( !module_ ) throw std::logic_error( "COM module instance is not initialized" );
            module_->AddReference( );
        }

        /// <summary>Creates an object associated with the specified module.</summary>
        /// <param name="module">The module, which must outlive the object.</param>
        explicit ModuleObjectBase( Com::Module& module ) : module_( &module )
        {
            module_->AddReference( );
        }

        ModuleObjectBase( const ModuleObjectBase& ) = delete;
        ModuleObjectBase& operator=( const ModuleObjectBase& ) = delete;

        virtual ~ModuleObjectBase( )
        {
            module_->ReleaseReference( );
        }

        HRESULT __stdcall QueryInterface( const IID& iid, void** result )
        {
            if ( !result ) return E_POINTER;
            *result = this->QueryItf( iid );
            if ( !*result ) return E_NOINTERFACE;
            AddRef( );
            return S_OK;
        }

        ULONG __stdcall AddRef( )
        {
            auto& self = *static_cast< DerivedType* >( this );
            return self.AddRefImpl( );
        }

        ULONG __stdcall Release( )
        {
            auto& self = *static_cast< DerivedType* >( this );
            return self.ReleaseImpl( );
        }

        ULONG AddRefImpl( )
        {
            ULONG result = InterlockedIncrement( &referenceCount_ );
            return result;
        }

        ULONG ReleaseImpl( )
        {
            ULONG result = InterlockedDecrement( &referenceCount_ );
            if ( result == 0 )
            {
                delete this;
            }
            return result;
        }
    };

    


    class ExeModule : public Module
    {
    public:
        using Base = Module;

        ExeModule( const wchar_t* applicationName, const Guid& libId )
            : Base( applicationName, libId )
        { }
    };

    class ServiceModule : public Module
    {
    public:
        using Base = Module;

        ServiceModule( const wchar_t* applicationName, const Guid& libId )
            : Base( applicationName, libId )
        {
        }
    };

    class DllModule : public Module
    {
    public:
        using Base = Module;

        DllModule( const wchar_t* applicationName, const Guid& libId )
            : Base( applicationName, libId )
        {
        }
    };


}

namespace Harlinn::Common::Core::Com::Registry
{
    namespace Internal
    {
        inline void WriteValue( const WideString& nameOfSubKey, const WideString& nameOfRegistryValue, const WideString& value )
        {
            auto rootKey = RegistryHandle::ClassesRoot( );
            auto subKey = rootKey.CreateKey( nameOfSubKey );
            subKey.SetValue( nameOfRegistryValue, value );
        }

        inline void WriteKey( const WideString& nameOfSubKey, const WideString& value )
        {
            auto rootKey = RegistryHandle::ClassesRoot( );
            auto subKey = rootKey.CreateKey( nameOfSubKey );
            subKey.SetValue( value );
        }

        inline void DeleteKey( const WideString& nameOfSubKey )
        {
            auto rootKey = RegistryHandle::ClassesRoot( );
            rootKey.DeleteKey( nameOfSubKey );
        }
    }


    inline void RegisterModuleClass( const ModuleClassFactoryBase& classFactory )
    {
        using Internal::WriteKey;
        auto& module = classFactory.Module( );
        auto classId = classFactory.ClassId( ).ToWideString();
        auto moduleName = module.ModuleFileName( );

        auto applicationName = module.ApplicationName( );
        auto componentName = classFactory.ComponentName( );
        auto componentVersion = classFactory.ComponentVersion( );

        auto clsidSubKey = Format( L"CLSID\\{}", classId );
        auto clsidInprocServer32SubKey = clsidSubKey + L"\\InprocServer32";
        auto clsidProgIdSubKey = clsidSubKey + L"\\ProgId";

        //
        auto progId = Format( L"{}.{}.{}.{}", applicationName, componentName, componentVersion.first, componentVersion.second );
        auto progIdClsidSubkey = progId + L"\\CLSID";


        auto versionIndependentProgId = Format( L"{}.{}", applicationName, componentName );
        auto versionIndependentProgIdClsidSubkey = versionIndependentProgId + L"\\CLSID";
        auto versionIndependentProgIdCurVerSubkey = versionIndependentProgId + L"\\CurVer";

        WriteKey( clsidSubKey, versionIndependentProgId );
        WriteKey( clsidInprocServer32SubKey, moduleName );
        WriteKey( clsidProgIdSubKey, progId );

        WriteKey( progId, versionIndependentProgId );
        WriteKey( progIdClsidSubkey, classId );

        WriteKey( versionIndependentProgId, versionIndependentProgId );
        WriteKey( versionIndependentProgIdClsidSubkey, classId );
        WriteKey( versionIndependentProgIdCurVerSubkey, progId );



    }

    inline void UnregisterModuleClass( const ModuleClassFactoryBase& classFactory )
    {
        using Internal::DeleteKey;
        auto& module = classFactory.Module( );
        auto classId = classFactory.ClassId( ).ToWideString( );
        auto moduleName = module.ModuleFileName( );

        auto applicationName = module.ApplicationName( );
        auto componentName = classFactory.ComponentName( );
        auto componentVersion = classFactory.ComponentVersion( );

        auto clsidSubKey = Format( L"CLSID\\{}", classId );
        auto clsidInprocServer32SubKey = clsidSubKey + L"\\InprocServer32";
        auto clsidProgIdSubKey = clsidSubKey + L"\\ProgId";

        //
        auto progId = Format( L"{}.{}.{}.{}", applicationName, componentName, componentVersion.first, componentVersion.second );
        auto progIdClsidSubkey = progId + L"\\CLSID";


        auto versionIndependentProgId = Format( L"{}.{}", applicationName, componentName );
        auto versionIndependentProgIdClsidSubkey = versionIndependentProgId + L"\\CLSID";
        auto versionIndependentProgIdCurVerSubkey = versionIndependentProgId + L"\\CurVer";

        DeleteKey( versionIndependentProgIdCurVerSubkey );
        DeleteKey( versionIndependentProgIdClsidSubkey );
        DeleteKey( versionIndependentProgId );

        DeleteKey( progIdClsidSubkey );
        DeleteKey( progId );

        DeleteKey( clsidProgIdSubKey );
        DeleteKey( clsidInprocServer32SubKey );
        DeleteKey( clsidSubKey );
    }


    inline void RegisterModule( const Module& module )
    {
        for ( auto& entry : module )
        {
            const ModuleClassFactoryBase& classFactory = *entry.second;
            RegisterModuleClass( classFactory );
        }
    }
    inline void UnregisterModule( const Module& module )
    {
        for ( auto& entry : module )
        {
            const ModuleClassFactoryBase& classFactory = *entry.second;
            UnregisterModuleClass( classFactory );
        }
    }

}


#endif
