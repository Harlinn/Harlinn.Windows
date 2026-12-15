#pragma once
#ifndef __HCCHANDLE_H__
#define __HCCHANDLE_H__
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

#include "HCCDef.h"
#include <algorithm>
#include <iterator>
#include <vector>

namespace Harlinn::Common::Core
{
    /// <summary>Provides move-only ownership tracking for a native handle.</summary>
    /// <typeparam name="DerivedT">The handle wrapper that implements Close and IsValid.</typeparam>
    /// <typeparam name="HandleT">The native handle type.</typeparam>
    /// <remarks>Derived destructors must call Close while the derived object is still alive.
    /// Close must release owned resources and invalidate the wrapper. When move-assigning
    /// aliases of the same handle, ownership is retained if either wrapper owned it.</remarks>
    template<typename DerivedT, typename HandleT>
    class Handle
    {
    public:
        using DerivedType = DerivedT;
        using HandleType = HandleT;

    protected:
        HandleType value_;
    private:
        bool ownsHandle_;
    protected:
        constexpr Handle( ) noexcept
            : value_( DerivedType::InvalidHandleValue( ) ),
              ownsHandle_( false )
        {
        }
    protected:

        void SetValue( HandleType handle, bool ownsHandle = true )
        {
            if ( handle != value_ )
            {
                auto* derived = static_cast<DerivedType*>( this );
                if ( ownsHandle_ && derived->IsValid( ) )
                {
                    derived->Close( );
                }
                value_ = handle;
                ownsHandle_ = ownsHandle;
            }
            else if ( ownsHandle_ != ownsHandle )
            {
                ownsHandle_ = ownsHandle;
            }
        }
    protected:
        constexpr explicit Handle( HandleType handle, bool ownsHandle = true ) noexcept
            : value_( handle ),
            ownsHandle_( ownsHandle )
        {
        }

    public:
        virtual ~Handle( ) noexcept = default;

        static constexpr HandleType InvalidHandleValue( ) noexcept
        {
            return static_cast<HandleType>( 0 );
        }

        constexpr bool IsValid( ) const noexcept
        {
            return value_ != DerivedType::InvalidHandleValue( );
        }


        Handle( const Handle& other ) = delete;
        Handle& operator = ( const Handle& other ) = delete;

        Handle( Handle&& other ) noexcept
            : value_( other.value_ ),
              ownsHandle_( other.ownsHandle_ )
        {
            other.value_ = DerivedType::InvalidHandleValue( );
            other.ownsHandle_ = false;
        }
        Handle& operator = ( Handle&& other ) noexcept
        {
            if ( this != &other )
            {
                auto* derived = static_cast<DerivedType*>( this );

                if ( value_ == other.value_ )
                {
                    ownsHandle_ = ownsHandle_ || other.ownsHandle_;
                }
                else
                {
                    if ( ownsHandle_ && derived->IsValid( ) )
                    {
                        derived->Close( );
                    }
                    value_ = other.value_;
                    ownsHandle_ = other.ownsHandle_;
                }
                other.value_ = DerivedType::InvalidHandleValue( );
                other.ownsHandle_ = false;
            }
            return *this;
        }

        constexpr auto operator<=>( const Handle& other ) const noexcept
        {
            return value_ <=> other.value_;
        }
        constexpr bool operator==( const Handle& other ) const noexcept
        {
            return value_ == other.value_;
        }

        constexpr auto operator<=>( HandleType handle ) const noexcept
        {
            return value_ <=> handle;
        }
        constexpr bool operator==( HandleType handle ) const noexcept
        {
            return value_ == handle;
        }

        constexpr operator HandleType( ) const noexcept
        {
            return value_;
        }

        constexpr HandleType Value( ) const noexcept
        {
            return value_;
        }

        constexpr bool OwnsHandle( ) const noexcept
        {
            return ownsHandle_;
        }

        /// <summary>Transfers the handle out without closing it, including a borrowed handle.</summary>
        /// <returns>The previous native handle.</returns>
        HandleType Detach( ) noexcept
        {
            auto result = value_;
            value_ = DerivedType::InvalidHandleValue( );
            ownsHandle_ = false;
            return result;
        }

        };


    class ModuleHandle final : public Handle<ModuleHandle, HMODULE>
    {
    public:
        using Base = Handle<ModuleHandle, HMODULE>;

        constexpr ModuleHandle( ) noexcept
            : Base( )
        {
        }

        explicit ModuleHandle( HMODULE hModule, bool closeHandle = true )
            : Base( hModule, closeHandle )
        {
        }

        ModuleHandle( ModuleHandle&& ) noexcept = default;
        ModuleHandle& operator = ( ModuleHandle&& ) noexcept = default;
        ~ModuleHandle( ) noexcept override { Close( ); }

        ModuleHandle( const wchar_t* moduleName, DWORD flags = 0 )
        {
            CheckPointerNotNull( moduleName );
            HMODULE hModule = LoadLibraryExW( moduleName, nullptr, flags );
            if ( !hModule )
            {
                ThrowLastOSError( );
            }
            SetValue( hModule );
        }
        ModuleHandle( const WideString& moduleName, DWORD flags = 0 )
            : ModuleHandle( moduleName.c_str( ), flags )
        {
        }

        ModuleHandle( const char* moduleName, DWORD flags = 0 )
        {
            CheckPointerNotNull( moduleName );
            HMODULE hModule = LoadLibraryExA( moduleName, nullptr, flags );
            if ( !hModule )
            {
                ThrowLastOSError( );
            }
            SetValue( hModule );
        }
        ModuleHandle( const AnsiString& moduleName, DWORD flags = 0 )
            : ModuleHandle( moduleName.c_str( ), flags )
        {
        }

        /// <summary>Releases an owned module and invalidates this wrapper.</summary>
        void Close( ) noexcept
        {
            const bool shouldClose = OwnsHandle( ) && IsValid( );
            const auto handle = Detach( );
            if ( shouldClose )
            {
                FreeLibrary( handle );
            }
        }


        using Base::SetValue;

        /// <summary>Closes the current owned module and adopts or borrows a replacement.</summary>
        /// <param name="handle">The replacement module, or null to clear the wrapper.</param>
        /// <param name="ownsHandle">Whether the replacement is owned.</param>
        /// <remarks>For the same handle, this only changes the ownership flag.</remarks>
        void Reset( HMODULE handle = nullptr, bool ownsHandle = true )
        {
            SetValue( handle, handle && ownsHandle );
        }

        WideString ModuleFileName( ) const
        {
            if ( IsValid( ) )
            {
                wchar_t initialBuffer[512];
                const DWORD initialLength = ::GetModuleFileNameW( Value( ), initialBuffer, static_cast<DWORD>( std::size( initialBuffer ) ) );
                if ( initialLength == 0 )
                {
                    ThrowLastOSError( );
                }
                if ( initialLength < std::size( initialBuffer ) )
                {
                    return WideString( initialBuffer, initialLength );
                }
                std::vector<wchar_t> buffer( 1024 );
                for ( ;; )
                {
                    const DWORD length = ::GetModuleFileNameW( Value( ), buffer.data( ), static_cast<DWORD>( buffer.size( ) ) );
                    if ( length == 0 )
                    {
                        ThrowLastOSError( );
                    }
                    if ( length < buffer.size( ) )
                    {
                        return WideString( buffer.data( ), length );
                    }
                    if ( buffer.size( ) >= 32768 )
                    {
                        throw InvalidOperationException( "The module path exceeds the supported length." );
                    }
                    buffer.resize( ( std::min )( buffer.size( ) * 2, size_t( 32768 ) ) );
                }
            }
            return {};
        }


        static ModuleHandle Current( )
        {
            HMODULE hModule = GetModuleHandleW( nullptr );
            if ( !hModule )
            {
                ThrowLastOSError( );
            }
            ModuleHandle result( hModule, false );
            return result;
        }

        void* GetProcAddress( const char* symbolName ) const
        {
            CheckPointerNotNull( symbolName );
            if ( IsValid( ) )
            {
                return ::GetProcAddress( Value( ), symbolName );
            }
            return nullptr;
        }

        void* GetSymbol( const char* symbolName ) const
        {
            return GetProcAddress( symbolName );
        }


    };

 
}

#endif
