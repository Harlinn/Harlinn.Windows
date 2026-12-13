#pragma once
#ifndef HARLINN_COMMON_CORE_HCCCOMINTERFACES_H_
#define HARLINN_COMMON_CORE_HCCCOMINTERFACES_H_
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

#include <HCCGuid.h>

namespace Harlinn::Common::Core::Com::Interfaces
{
    /// <summary>Describes a registered COM interface and its inheritance chain.</summary>
    /// <typeparam name="InterfaceTypes">The interface type to look up.</typeparam>
    /// <remarks>Unregistered interfaces have a false value.</remarks>
    template<typename ...InterfaceTypes>
    struct Interface : std::false_type
    {

    };

    /// <summary>Terminates the registered interface inheritance chain at IUnknown.</summary>
    template<>
    struct Interface<IUnknown> : std::true_type
    {
        using InterfaceType = IUnknown;
        /// <summary>Returns the IUnknown subobject when its identifier is requested.</summary>
        /// <typeparam name="DerivedInterfaceType">The derived interface type.</typeparam>
        /// <param name="interfaceId">The requested interface identifier.</param>
        /// <param name="impl">The interface pointer, or null.</param>
        /// <returns>A borrowed pointer to the matching subobject, or null.</returns>
        /// <remarks>No QueryInterface or AddRef call is made; the caller must manage the object's lifetime.</remarks>
        template<typename DerivedInterfaceType>
        static void* QueryInterface( const Guid& interfaceId, const DerivedInterfaceType* impl ) noexcept
        {
            if ( interfaceId == __uuidof( InterfaceType ) )
            {
                auto* result = static_cast<InterfaceType*>( const_cast<DerivedInterfaceType*>( impl ) );
                return result;
            }
            else
            {
                return nullptr;
            }
        }
    };

/// <summary>Registers a COM interface and its immediate base interface.</summary>
/// <param name="Itf">The interface type to register.</param>
/// <param name="BaseItf">A previously registered base interface type.</param>
/// <remarks>Invoke within the Com::Interfaces namespace. QueryInterface returns a borrowed pointer without AddRef.</remarks>
#define HCC_COM_IMPLEMENT_INTERFACE_SPECIALIZATION( Itf, BaseItf ) \
    template<>  \
    struct Interface<Itf> : Interface<BaseItf>  \
    {  \
        static_assert( std::is_base_of_v<BaseItf, Itf> && Interface<BaseItf>::value, "Invalid or unregistered COM base interface" ); \
        using Base = Interface<BaseItf>; \
        using InterfaceType = Itf;  \
        template<typename DerivedInterfaceType>  \
        static void* QueryInterface( const Guid& interfaceId, const DerivedInterfaceType* impl ) noexcept  \
        {  \
            if ( interfaceId == __uuidof( InterfaceType ) )  \
            {  \
                auto* result = static_cast<InterfaceType*>( const_cast<DerivedInterfaceType*>( impl ) ); \
                return result; \
            }  \
            else  \
            { \
                return Base::QueryInterface<DerivedInterfaceType>( interfaceId, impl ); \
            }  \
        }  \
    }



#pragma push_macro( "X" )
#undef X
#define X( Itf, BaseItf ) HCC_COM_IMPLEMENT_INTERFACE_SPECIALIZATION( Itf, BaseItf );
#include "HCCComInterfaces.xm"
#undef X
#pragma pop_macro( "X" )


}
#endif

