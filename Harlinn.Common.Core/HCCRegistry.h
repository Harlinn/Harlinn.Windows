#pragma once
#ifndef HCCREGISTRY_H_
#define HCCREGISTRY_H_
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

#include "HCCHandle.h"
#include "HCCException.h"
#include "HCCString.h"
#include <bit>
#include <cstring>
#include <limits>

namespace Harlinn::Common::Core
{
    enum class RegistryValueType : DWORD
    {
        // No value type
        None = REG_NONE,
        // Unicode nul terminated string
        String = REG_SZ,
        // Unicode nul terminated string (with environment variable references)
        ExpandString = REG_EXPAND_SZ,
        // Free form binary
        Binary = REG_BINARY,
        // 32-bit number
        Int32 = REG_DWORD,
        // 32-bit number (same as Int32)
        LittleEndianInt32 = REG_DWORD_LITTLE_ENDIAN,
        // 32-bit number
        BigEndianInt32 = REG_DWORD_BIG_ENDIAN, 
        // Symbolic Link (unicode)
        Link = REG_LINK, 
        // Multiple Unicode strings
        Strings = REG_MULTI_SZ, 
        // Resource list in the resource map
        ResourceList = REG_RESOURCE_LIST, 
        // Resource list in the hardware description
        FullResourceDescriptor = REG_FULL_RESOURCE_DESCRIPTOR, 
        ResourceRequirementsList = REG_RESOURCE_REQUIREMENTS_LIST,
        // 64-bit number
        Int64 = REG_QWORD, 
        // 64-bit number (same as Int64)
        LittleEndianInt64 = REG_QWORD_LITTLE_ENDIAN 
    };

    


    class RegistryHandle : public Handle<RegistryHandle, HKEY>
    {
    public:
        using Base = Handle<RegistryHandle, HKEY>;
    protected:

    public:
        RegistryHandle( )
            : Base( )
        {
        }

        RegistryHandle( void* initialHandleValue, bool ownsValue = true )
            : Base( static_cast< HKEY >( initialHandleValue ), ownsValue )
        {

        }

        RegistryHandle( RegistryHandle&& ) noexcept = default;
        RegistryHandle& operator = ( RegistryHandle&& ) noexcept = default;
        ~RegistryHandle( ) noexcept override { Close( ); }

        static constexpr HKEY InvalidHandleValue( ) noexcept
        {
            return static_cast< HKEY >( INVALID_HANDLE_VALUE );
        }

        constexpr bool IsValid( ) const noexcept
        {
            return value_ != static_cast< HandleType >( 0 ) &&
                value_ != static_cast< HandleType >( INVALID_HANDLE_VALUE );
        }


        void Close( ) noexcept
        {
            const bool shouldClose = OwnsHandle( ) && IsValid( );
            const auto handle = Detach( );
            if ( shouldClose )
            {
                RegCloseKey( handle );
            }
        }


        static RegistryHandle ClassesRoot( )
        {
            RegistryHandle result( ( void* )HKEY_CLASSES_ROOT, false );
            return result;
        }

        static RegistryHandle CurrentUser( )
        {
            RegistryHandle result( ( void* )HKEY_CURRENT_USER, false );
            return result;
        }

        static RegistryHandle LocalMachine( )
        {
            RegistryHandle result( ( void* )HKEY_LOCAL_MACHINE, false );
            return result;
        }

        static RegistryHandle Users( )
        {
            RegistryHandle result( ( void* )HKEY_USERS, false );
            return result;
        }

        static RegistryHandle PerformanceData( )
        {
            RegistryHandle result( ( void* )HKEY_PERFORMANCE_DATA, false );
            return result;
        }

        static RegistryHandle PerformanceText( )
        {
            RegistryHandle result( ( void* )HKEY_PERFORMANCE_TEXT, false );
            return result;
        }

        static RegistryHandle PerformanceNlsText( )
        {
            RegistryHandle result( ( void* )HKEY_PERFORMANCE_NLSTEXT, false );
            return result;
        }

        static RegistryHandle CurrentConfig( )
        {
            RegistryHandle result( ( void* )HKEY_CURRENT_CONFIG, false );
            return result;
        }

        static RegistryHandle DynamicData( )
        {
            RegistryHandle result( ( void* )HKEY_DYN_DATA, false );
            return result;
        }

        static RegistryHandle CurrentUserLocalSettings( )
        {
            RegistryHandle result( ( void* )HKEY_CURRENT_USER_LOCAL_SETTINGS, false );
            return result;
        }


        void OverridePredefinedKey( const RegistryHandle& newHandle ) const
        {
            auto self = ( HKEY )Value( );
            if ( newHandle )
            {
                auto newHandleValue = ( HKEY )newHandle.Value( );
                auto result = RegOverridePredefKey( self, newHandleValue );
                if ( result != ERROR_SUCCESS )
                {
                    ThrowOSError( result );
                }
            }
            else
            {
                auto result = RegOverridePredefKey( self, 0 );
                if ( result != ERROR_SUCCESS )
                {
                    ThrowOSError( result );
                }
            }
        }

        void ResetPredefinedKey( ) const
        {
            auto self = ( HKEY )Value( );
            auto result = RegOverridePredefKey( self, 0 );
            if ( result != ERROR_SUCCESS )
            {
                ThrowOSError( result );
            }
        }

        static RegistryHandle OpenUserClassesRoot( HANDLE hToken, REGSAM desiredAccess )
        {
            HKEY hKey = 0;
            auto rc = RegOpenUserClassesRoot( hToken, 0, desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle OpenCurrentUser( REGSAM desiredAccess )
        {
            HKEY hKey = 0;
            auto rc = RegOpenCurrentUser( desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        /// <summary>Retrieves the system registry quota and current usage.</summary>
        /// <param name="quotaAllowed">Receives the maximum registry size in bytes.</param>
        /// <param name="quotaUsed">Receives the current registry size in bytes.</param>
        /// <exception cref="SystemException">The system quota query failed.</exception>
        static void GetSystemRegistryQuota( DWORD& quotaAllowed, DWORD& quotaUsed )
        {
            if ( !::GetSystemRegistryQuota( &quotaAllowed, &quotaUsed ) )
            {
                ThrowLastOSError( );
            }
        }

        static void DisablePredefinedCache( )
        {
            auto rc = RegDisablePredefinedCache( );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        static void DisablePredefinedCacheEx( )
        {
            auto rc = RegDisablePredefinedCacheEx( );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        static RegistryHandle ConnectRegistry( const RegistryHandle& predefinedHandle )
        {
            HKEY hKey = 0;
            auto predefinedHandleValue = ( HKEY )predefinedHandle.Value( );
            auto rc = RegConnectRegistryW( nullptr, predefinedHandleValue, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const AnsiString& theMachineName, const RegistryHandle& predefinedHandle )
        {
            HKEY hKey = 0;
            auto predefinedHandleValue = ( HKEY )predefinedHandle.Value( );
            auto rc = RegConnectRegistryA( theMachineName.data( ), predefinedHandleValue, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const WideString& theMachineName, const RegistryHandle& thePredefinedHandle )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryW( theMachineName.data( ), predefinedHandle, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const char* theMachineName, const RegistryHandle& thePredefinedHandle )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryA( theMachineName, predefinedHandle, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const wchar_t* theMachineName, const RegistryHandle& thePredefinedHandle )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryW( theMachineName, predefinedHandle, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }


        static RegistryHandle ConnectRegistry( const RegistryHandle& thePredefinedHandle, ULONG theFlags )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryExW( nullptr, predefinedHandle, theFlags, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const AnsiString& theMachineName, const RegistryHandle& thePredefinedHandle, ULONG theFlags )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryExA( theMachineName.data( ), predefinedHandle, theFlags, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const WideString& theMachineName, const RegistryHandle& thePredefinedHandle, ULONG theFlags )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryExW( theMachineName.data( ), predefinedHandle, theFlags, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const char* theMachineName, const RegistryHandle& thePredefinedHandle, ULONG theFlags )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryExA( theMachineName, predefinedHandle, theFlags, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle ConnectRegistry( const wchar_t* theMachineName, const RegistryHandle& thePredefinedHandle, ULONG theFlags )
        {
            HKEY hKey = 0;
            auto predefinedHandle = ( HKEY )thePredefinedHandle.Value( );
            auto rc = RegConnectRegistryExW( theMachineName, predefinedHandle, theFlags, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const char* theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegCreateKeyA( self, theSubKey, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const wchar_t* theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegCreateKeyW( self, theSubKey, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const AnsiString& theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegCreateKeyA( self, theSubKey.data( ), &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const WideString& theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegCreateKeyW( self, theSubKey.data( ), &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const AnsiString& theSubKey, const AnsiString& theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyExA( self, theSubKey.data( ), 0, const_cast< char* >( theClass.data( ) ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const char* theSubKey, const char* theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyExA( self, theSubKey, 0, const_cast< char* >( theClass ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }


        RegistryHandle CreateKey( const WideString& theSubKey, const WideString& theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyExW( self, theSubKey.data( ), 0, const_cast< wchar_t* >( theClass.data( ) ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const wchar_t* theSubKey, const wchar_t* theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyExW( self, theSubKey, 0, const_cast< wchar_t* >( theClass ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const AnsiString& theSubKey, const AnsiString& theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyTransactedA( self, theSubKey.data( ), 0, const_cast< char* >( theClass.data( ) ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const char* theSubKey, const char* theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyTransactedA( self, theSubKey, 0, const_cast< char* >( theClass ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }


        RegistryHandle CreateKey( const WideString& theSubKey, const WideString& theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyTransactedW( self, theSubKey.data( ), 0, const_cast< wchar_t* >( theClass.data( ) ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle CreateKey( const wchar_t* theSubKey, const wchar_t* theClass, DWORD theOptions, REGSAM desiredAccess, LPSECURITY_ATTRIBUTES theSecurityAttributes, bool& keyWasCreated, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            DWORD disposition = 0;
            auto rc = RegCreateKeyTransactedW( self, theSubKey, 0, const_cast< wchar_t* >( theClass ), theOptions, desiredAccess, theSecurityAttributes, &hKey, &disposition, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            keyWasCreated = disposition == REG_CREATED_NEW_KEY;
            RegistryHandle result( hKey, true );
            return result;
        }


        /// <summary>Unloads a previously loaded registry hive.</summary>
        /// <param name="subKey">The name of the loaded hive under this key.</param>
        void UnloadKey( const wchar_t* subKey ) const
        {
            auto rc = RegUnLoadKeyW( Value( ), subKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        /// <summary>Deletes a subkey and all its descendants.</summary>
        /// <param name="subKey">The subkey to delete, or null to delete the contents of this key.</param>
        void DeleteTree( const wchar_t* subKey = nullptr ) const
        {
            auto rc = RegDeleteTreeW( Value( ), subKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        /// <summary>Copies a key's values and descendants into an open destination key.</summary>
        /// <param name="destination">An open destination key.</param>
        /// <param name="subKey">The source subkey, or null for this key.</param>
        void CopyTree( const RegistryHandle& destination, const wchar_t* subKey = nullptr ) const
        {
            auto rc = RegCopyTreeW( Value( ), subKey, destination.Value( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const AnsiString& theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyA( self, theSubKey.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const char* theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyA( self, theSubKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void DeleteKey( const WideString& theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegDeleteKeyW( self, theSubKey.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const wchar_t* theSubKey ) const
        {
            auto self = ( HKEY )Value( );
            HKEY hKey = 0;
            auto rc = RegDeleteKeyW( self, theSubKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const AnsiString& theSubKey, REGSAM desiredRegistryView ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyExA( self, theSubKey.data( ), desiredRegistryView, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const char* theSubKey, REGSAM desiredRegistryView ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyExA( self, theSubKey, desiredRegistryView, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const WideString& theSubKey, REGSAM desiredRegistryView ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyExW( self, theSubKey.data( ), desiredRegistryView, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const wchar_t* theSubKey, REGSAM desiredRegistryView ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyExW( self, theSubKey, desiredRegistryView, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const AnsiString& theSubKey, REGSAM desiredRegistryView, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyTransactedA( self, theSubKey.data( ), desiredRegistryView, 0, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const char* theSubKey, REGSAM desiredRegistryView, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyTransactedA( self, theSubKey, desiredRegistryView, 0, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const WideString& theSubKey, REGSAM desiredRegistryView, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyTransactedW( self, theSubKey.data( ), desiredRegistryView, 0, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKey( const wchar_t* theSubKey, REGSAM desiredRegistryView, HANDLE hTransaction ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyTransactedW( self, theSubKey, desiredRegistryView, 0, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueW( self, nullptr, nullptr );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const AnsiString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueA( self, nullptr, theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const char* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueA( self, nullptr, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const AnsiString& theSubKey, const AnsiString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueA( self, theSubKey.data( ), theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const char* theSubKey, const char* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueA( self, theSubKey, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const WideString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueW( self, nullptr, theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const wchar_t* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueW( self, nullptr, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const WideString& theSubKey, const WideString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueW( self, theSubKey.data( ), theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteKeyValue( const wchar_t* theSubKey, const wchar_t* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteKeyValueW( self, theSubKey, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DisableReflectionKey( ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDisableReflectionKey( self );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void EnableReflectionKey( ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnableReflectionKey( self );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        bool QueryReflectionKey( ) const
        {
            auto self = ( HKEY )Value( );
            BOOL isReflectionDisabled = FALSE;
            auto rc = RegQueryReflectionKey( self, &isReflectionDisabled );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            return isReflectionDisabled != FALSE;
        }

        bool IsReflectionDisabled( ) const
        {
            return QueryReflectionKey( );
        }

        bool IsReflectionEnabled( ) const
        {
            return QueryReflectionKey( ) == false;
        }

        void DeleteValue( ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteValueW( self, nullptr );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteValue( const AnsiString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteValueA( self, theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteValue( const char* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteValueA( self, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void DeleteValue( const WideString& theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteValueW( self, theValueName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void DeleteValue( const wchar_t* theValueName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegDeleteValueW( self, theValueName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        long EnumKey( DWORD theIndex, char* theNameBuffer, DWORD& theSizeOfTheNameBuffer, char* theClassNameBuffer, DWORD& theSizeOfTheClassNameBuffer, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumKeyExA( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, theClassNameBuffer, &theSizeOfTheClassNameBuffer, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long EnumKey( DWORD theIndex, char* theNameBuffer, DWORD& theSizeOfTheNameBuffer, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumKeyExA( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, nullptr, 0, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }


        long EnumKey( DWORD theIndex, wchar_t* theNameBuffer, DWORD& theSizeOfTheNameBuffer, wchar_t* theClassNameBuffer, DWORD& theSizeOfTheClassNameBuffer, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumKeyExW( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, theClassNameBuffer, &theSizeOfTheClassNameBuffer, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long EnumKey( DWORD theIndex, wchar_t* theNameBuffer, DWORD& theSizeOfTheNameBuffer, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumKeyExW( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, nullptr, 0, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }


        long EnumKeyNames( std::vector<WideString>& result ) const
        {
            result.clear( );
            std::vector<wchar_t> buffer( 256 );
            for ( DWORD index = 0; ; )
            {
                DWORD size = static_cast<DWORD>( buffer.size( ) );
                auto rc = RegEnumKeyExW( Value( ), index, buffer.data( ), &size, nullptr, nullptr, nullptr, nullptr );
                if ( rc == ERROR_NO_MORE_ITEMS )
                {
                    return rc;
                }
                if ( rc == ERROR_MORE_DATA )
                {
                    if ( buffer.size( ) >= ( std::numeric_limits<DWORD>::max )( ) / 2 )
                    {
                        ThrowOSError( rc );
                    }
                    buffer.resize( buffer.size( ) * 2 );
                    continue;
                }
                if ( rc != ERROR_SUCCESS )
                {
                    ThrowOSError( rc );
                }
                result.emplace_back( buffer.data( ), static_cast<size_t>( size ) );
                ++index;
            }
        }


        long EnumKeyNames( std::vector<AnsiString>& result ) const
        {
            result.clear( );
            std::vector<char> buffer( 256 );
            for ( DWORD index = 0; ; )
            {
                DWORD size = static_cast<DWORD>( buffer.size( ) );
                auto rc = RegEnumKeyExA( Value( ), index, buffer.data( ), &size, nullptr, nullptr, nullptr, nullptr );
                if ( rc == ERROR_NO_MORE_ITEMS )
                {
                    return rc;
                }
                if ( rc == ERROR_MORE_DATA )
                {
                    if ( buffer.size( ) >= ( std::numeric_limits<DWORD>::max )( ) / 2 )
                    {
                        ThrowOSError( rc );
                    }
                    buffer.resize( buffer.size( ) * 2 );
                    continue;
                }
                if ( rc != ERROR_SUCCESS )
                {
                    ThrowOSError( rc );
                }
                result.emplace_back( buffer.data( ), static_cast<size_t>( size ) );
                ++index;
            }
        }


        long EnumValue( DWORD theIndex, char* theNameBuffer, DWORD& theSizeOfTheNameBuffer, DWORD& theType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumValueA( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, &theType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long EnumValue( DWORD theIndex, wchar_t* theNameBuffer, DWORD& theSizeOfTheNameBuffer, DWORD& theType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegEnumValueW( self, theIndex, theNameBuffer, &theSizeOfTheNameBuffer, nullptr, &theType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_NO_MORE_ITEMS )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        RegistryHandle& FlushKey( )
        {
            auto self = ( HKEY )Value( );
            auto rc = RegFlushKey( self );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            return *this;
        }

        long GetKeySecurity( SECURITY_INFORMATION SecurityInformation, PSECURITY_DESCRIPTOR theSecurityDescriptor, DWORD& theSizeOfTheSecurityDescriptor ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegGetKeySecurity( self, SecurityInformation, theSecurityDescriptor, &theSizeOfTheSecurityDescriptor );
            if ( rc != ERROR_SUCCESS && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        /// <summary>Loads a localized resource string into a caller-provided buffer.</summary>
        /// <remarks>The registry value contains an indirect resource reference; sizes are in bytes. The ANSI Windows API is not implemented.</remarks>
        /// <param name="valueName">The value name, or null for the default value.</param>
        /// <param name="buffer">The output buffer, or null to query its required size.</param>
        /// <param name="bufferSize">The output buffer size in bytes.</param>
        /// <param name="dataSize">Receives the number of bytes written or required; must be null with REG_MUI_STRING_TRUNCATE.</param>
        /// <param name="flags">Zero or REG_MUI_STRING_TRUNCATE.</param>
        /// <param name="directory">The optional directory prepended to resource paths.</param>
        /// <returns>ERROR_SUCCESS or ERROR_MORE_DATA.</returns>
        /// <exception cref="SystemException">The Windows registry operation failed.</exception>
        long LoadMUIString( const wchar_t* valueName, wchar_t* buffer, DWORD bufferSize,
            DWORD* dataSize = nullptr, DWORD flags = 0, const wchar_t* directory = nullptr ) const
        {
            auto rc = RegLoadMUIStringW( Value( ), valueName, buffer, bufferSize, dataSize, flags, directory );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        /// <summary>Loads a complete localized registry string.</summary>
        /// <param name="valueName">The value name, or null for the default value.</param>
        /// <param name="directory">The optional directory prepended to resource paths.</param>
        /// <returns>The localized string without its terminating null character.</returns>
        /// <exception cref="SystemException">The Windows registry operation failed or returned invalid data.</exception>
        WideString LoadMUIString( const wchar_t* valueName = nullptr, const wchar_t* directory = nullptr ) const
        {
            std::vector<wchar_t> buffer( 128 );
            for ( ;; )
            {
                DWORD size = 0;
                const auto capacity = buffer.size( ) * sizeof( wchar_t );
                auto rc = LoadMUIString( valueName, buffer.data( ), static_cast<DWORD>( capacity ), &size, 0, directory );
                if ( rc == ERROR_SUCCESS )
                {
                    if ( size == 0 || size > capacity || size % sizeof( wchar_t ) != 0 )
                    {
                        ThrowOSError( ERROR_INVALID_DATA );
                    }
                    const size_t characters = size / sizeof( wchar_t );
                    size_t length = 0;
                    while ( length < characters && buffer[ length ] != L'\0' )
                    {
                        ++length;
                    }
                    if ( length == characters )
                    {
                        ThrowOSError( ERROR_INVALID_DATA );
                    }
                    return WideString( buffer.data( ), length );
                }
                const size_t maxCharacters = ( std::numeric_limits<DWORD>::max )( ) / sizeof( wchar_t );
                size_t required = size / sizeof( wchar_t ) + ( size % sizeof( wchar_t ) != 0 );
                if ( required <= buffer.size( ) )
                {
                    if ( buffer.size( ) > maxCharacters / 2 )
                    {
                        ThrowOSError( ERROR_MORE_DATA );
                    }
                    required = buffer.size( ) * 2;
                }
                if ( required > maxCharacters )
                {
                    ThrowOSError( ERROR_MORE_DATA );
                }
                buffer.resize( required );
            }
        }

        void LoadKey( const AnsiString& theSubKey, const AnsiString& theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyA( self, theSubKey.data( ), theFilename.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const char* theSubKey, const char* theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyA( self, theSubKey, theFilename );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const AnsiString& theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyA( self, nullptr, theFilename.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const char* theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyA( self, nullptr, theFilename );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const WideString& theSubKey, const WideString& theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyW( self, theSubKey.data( ), theFilename.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const wchar_t* theSubKey, const wchar_t* theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyW( self, theSubKey, theFilename );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const WideString& theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyW( self, nullptr, theFilename.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void LoadKey( const wchar_t* theFilename ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegLoadKeyW( self, nullptr, theFilename );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        static RegistryHandle LoadAppKey( const AnsiString& theFilename, REGSAM desiredAccess, DWORD theOptions )
        {
            HKEY hKey = 0;
            auto rc = RegLoadAppKeyA( theFilename.data( ), &hKey, desiredAccess, theOptions, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle LoadAppKey( const char* theFilename, REGSAM desiredAccess, DWORD theOptions )
        {
            HKEY hKey = 0;
            auto rc = RegLoadAppKeyA( theFilename, &hKey, desiredAccess, theOptions, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle LoadAppKey( const WideString& theFilename, REGSAM desiredAccess, DWORD theOptions )
        {
            HKEY hKey = 0;
            auto rc = RegLoadAppKeyW( theFilename.data( ), &hKey, desiredAccess, theOptions, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        static RegistryHandle LoadAppKey( const wchar_t* theFilename, REGSAM desiredAccess, DWORD theOptions )
        {
            HKEY hKey = 0;
            auto rc = RegLoadAppKeyW( theFilename, &hKey, desiredAccess, theOptions, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        void NotifyChangeKeyValue( bool watchSubtree, DWORD dwNotifyFilter, HANDLE hEvent, bool asynchronous ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegNotifyChangeKeyValue( self, watchSubtree ? TRUE : FALSE, dwNotifyFilter, hEvent, asynchronous ? TRUE : FALSE );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        bool KeyExists( const AnsiString& theSubKey ) const
        {
            if ( theSubKey.length( ) )
            {
                HKEY hKey = 0;
                auto self = ( HKEY )Value( );
                auto rc = RegOpenKeyExA( self, theSubKey.data( ), 0, KEY_READ, &hKey );
                if ( rc == ERROR_SUCCESS )
                {
                    RegCloseKey( hKey );
                    return true;
                }
                else if ( rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND )
                {
                    return false;
                }
                ThrowOSError( rc );
            }
            else
            {
                throw ArgumentException( L"Invalid key name", L"theSubKey" );
            }
        }

        bool KeyExists( const WideString& theSubKey ) const
        {
            if ( theSubKey.length( ) )
            {
                HKEY hKey = 0;
                auto self = ( HKEY )Value( );
                auto rc = RegOpenKeyExW( self, theSubKey.data( ), 0, KEY_READ, &hKey );
                if ( rc == ERROR_SUCCESS )
                {
                    RegCloseKey( hKey );
                    return true;
                }
                else if ( rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND )
                {
                    return false;
                }
                ThrowOSError( rc );
            }
            else
            {
                throw ArgumentException( L"Invalid key name", L"theSubKey" );
            }
        }


        RegistryHandle OpenKey( const AnsiString& theSubKey, REGSAM desiredAccess = KEY_READ ) const
        {
            HKEY hKey = 0;
            auto self = Value( );
            auto rc = RegOpenKeyExA( self, theSubKey.data( ), 0, desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, hKey != self );
            return result;
        }

        RegistryHandle OpenKey( const char* theSubKey, REGSAM desiredAccess = KEY_READ ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyExA( self, theSubKey, 0, desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, hKey != self );
            return result;
        }


        RegistryHandle OpenKey( const WideString& theSubKey, REGSAM desiredAccess = KEY_READ ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyExW( self, theSubKey.data( ), 0, desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, hKey != self );
            return result;
        }

        RegistryHandle OpenKey( const wchar_t* theSubKey, REGSAM desiredAccess = KEY_READ ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyExW( self, theSubKey, 0, desiredAccess, &hKey );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, hKey != self );
            return result;
        }

        RegistryHandle OpenKey( const AnsiString& theSubKey, REGSAM desiredAccess, HANDLE hTransaction ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyTransactedA( self, theSubKey.data( ), 0, desiredAccess, &hKey, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle OpenKey( const char* theSubKey, REGSAM desiredAccess, HANDLE hTransaction ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyTransactedA( self, theSubKey, 0, desiredAccess, &hKey, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }


        RegistryHandle OpenKey( const WideString& theSubKey, REGSAM desiredAccess, HANDLE hTransaction ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyTransactedW( self, theSubKey.data( ), 0, desiredAccess, &hKey, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        RegistryHandle OpenKey( const wchar_t* theSubKey, REGSAM desiredAccess, HANDLE hTransaction ) const
        {
            HKEY hKey = 0;
            auto self = ( HKEY )Value( );
            auto rc = RegOpenKeyTransactedW( self, theSubKey, 0, desiredAccess, &hKey, hTransaction, 0 );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
            RegistryHandle result( hKey, true );
            return result;
        }

        long QueryInfoKey( char* theClassNameBuffer, DWORD& theSizeOfTheClassNameBuffer,
            DWORD& theNumberOfSubKeys, DWORD& theMaxSubKeyLen, DWORD& theMaxClassLen, DWORD& theNumberOfValues,
            DWORD& theMaxValueNameLen, DWORD& theMaxValueLen, DWORD& theSecurityDescriptorSize, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryInfoKeyA( self, theClassNameBuffer, &theSizeOfTheClassNameBuffer, nullptr,
                &theNumberOfSubKeys, &theMaxSubKeyLen, &theMaxClassLen, &theNumberOfValues,
                &theMaxValueNameLen, &theMaxValueLen, &theSecurityDescriptorSize, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryInfoKey( char* theClassNameBuffer, DWORD* theSizeOfTheClassNameBuffer,
            DWORD* theNumberOfSubKeys, DWORD* theMaxSubKeyLen, DWORD* theMaxClassLen, DWORD* theNumberOfValues,
            DWORD* theMaxValueNameLen, DWORD* theMaxValueLen, DWORD* theSecurityDescriptorSize, FILETIME* theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryInfoKeyA( self, theClassNameBuffer, theSizeOfTheClassNameBuffer, nullptr,
                theNumberOfSubKeys, theMaxSubKeyLen, theMaxClassLen, theNumberOfValues,
                theMaxValueNameLen, theMaxValueLen, theSecurityDescriptorSize, theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }



        long QueryInfoKey( wchar_t* theClassNameBuffer, DWORD& theSizeOfTheClassNameBuffer,
            DWORD& theNumberOfSubKeys, DWORD& theMaxSubKeyLen, DWORD& theMaxClassLen, DWORD& theNumberOfValues,
            DWORD& theMaxValueNameLen, DWORD& theMaxValueLen, DWORD& theSecurityDescriptorSize, FILETIME& theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryInfoKeyW( self, theClassNameBuffer, &theSizeOfTheClassNameBuffer, nullptr,
                &theNumberOfSubKeys, &theMaxSubKeyLen, &theMaxClassLen, &theNumberOfValues,
                &theMaxValueNameLen, &theMaxValueLen, &theSecurityDescriptorSize, &theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryInfoKey( wchar_t* theClassNameBuffer, DWORD* theSizeOfTheClassNameBuffer,
            DWORD* theNumberOfSubKeys, DWORD* theMaxSubKeyLen, DWORD* theMaxClassLen, DWORD* theNumberOfValues,
            DWORD* theMaxValueNameLen, DWORD* theMaxValueLen, DWORD* theSecurityDescriptorSize, FILETIME* theLastWriteTime ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryInfoKeyW( self, theClassNameBuffer, theSizeOfTheClassNameBuffer, nullptr,
                theNumberOfSubKeys, theMaxSubKeyLen, theMaxClassLen, theNumberOfValues,
                theMaxValueNameLen, theMaxValueLen, theSecurityDescriptorSize, theLastWriteTime );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryMultipleValues( PVALENTA theValueList, DWORD theNumberOfEntriesInTheValueList, char* theBuffer, DWORD& theBufferSize ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryMultipleValuesA( self, theValueList, theNumberOfEntriesInTheValueList, theBuffer, &theBufferSize );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryMultipleValues( PVALENTW theValueList, DWORD theNumberOfEntriesInTheValueList, wchar_t* theBuffer, DWORD& theBufferSize ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryMultipleValuesW( self, theValueList, theNumberOfEntriesInTheValueList, theBuffer, &theBufferSize );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        /// <summary>Reads a value from this key or a subkey using Windows type and expansion flags.</summary>
        /// <param name="valueType">Receives the registry value type.</param>
        /// <param name="data">Receives the value bytes, or null to query the required size.</param>
        /// <param name="sizeOfData">The buffer capacity on input and required or returned size on output, in bytes.</param>
        /// <param name="subKey">The subkey, or null for this key.</param>
        /// <param name="valueName">The value name, or null for the default value.</param>
        /// <param name="flags">Windows RRF flags controlling type filtering and expansion.</param>
        /// <returns>ERROR_SUCCESS or ERROR_MORE_DATA; other errors throw.</returns>
        long GetValue( DWORD& valueType, void* data, DWORD& sizeOfData, const wchar_t* subKey = nullptr,
            const wchar_t* valueName = nullptr, DWORD flags = RRF_RT_ANY ) const
        {
            auto rc = RegGetValueW( Value( ), subKey, valueName, flags, &valueType, data, &sizeOfData );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryValue( const AnsiString& theValueName, DWORD& theValueType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryValueExA( self, theValueName.data( ), nullptr, &theValueType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryValue( const char* theValueName, DWORD& theValueType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryValueExA( self, theValueName, nullptr, &theValueType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryValue( const WideString& theValueName, DWORD& theValueType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryValueExW( self, theValueName.data( ), nullptr, &theValueType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryValue( const wchar_t* theValueName, DWORD& theValueType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryValueExW( self, theValueName, nullptr, &theValueType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }

        long QueryValue( DWORD& theValueType, void* theDataBuffer, DWORD& theSizeOfTheDataBuffer ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegQueryValueExW( self, nullptr, nullptr, &theValueType, ( LPBYTE )theDataBuffer, &theSizeOfTheDataBuffer );
            if ( rc != ERROR_SUCCESS && rc != ERROR_MORE_DATA && rc != ERROR_INSUFFICIENT_BUFFER )
            {
                ThrowOSError( rc );
            }
            return rc;
        }


    private:
        WideString ToString( const std::vector<char>& theData ) const
        {
            if ( theData.size( ) % sizeof( wchar_t ) != 0 )
            {
                ThrowOSError( ERROR_INVALID_DATA );
            }
            WideString result;
            result.resize( theData.size( ) / sizeof( wchar_t ) );
            if ( !theData.empty( ) )
            {
                std::memcpy( result.data( ), theData.data( ), theData.size( ) );
            }
            while ( !result.empty( ) && result.back( ) == L'\0' )
            {
                result.pop_back( );
            }
            return result;
        }


        template<typename T>
        static T ReadIntegralData( const std::vector<char>& data )
        {
            T result;
            std::memcpy( &result, data.data( ), sizeof( result ) );
            return result;
        }

        template<typename T>
        static T ConvertIntegralData( DWORD valueType, const std::vector<char>& data )
        {
            if ( ( valueType == REG_DWORD && data.size( ) != sizeof( DWORD ) ) ||
                 ( valueType == REG_QWORD && data.size( ) != sizeof( unsigned long long ) ) )
            {
                ThrowOSError( ERROR_INVALID_DATA );
            }
            if constexpr ( std::is_signed_v<T> )
            {
                switch ( data.size( ) )
                {
                    case 1: return static_cast<T>( ReadIntegralData<signed char>( data ) );
                    case 2: return static_cast<T>( ReadIntegralData<short>( data ) );
                    case 4: return static_cast<T>( ReadIntegralData<int>( data ) );
                    case 8: return static_cast<T>( ReadIntegralData<long long>( data ) );
                }
            }
            else
            {
                switch ( data.size( ) )
                {
                    case 1: return static_cast<T>( ReadIntegralData<unsigned char>( data ) );
                    case 2: return static_cast<T>( ReadIntegralData<unsigned short>( data ) );
                    case 4: return static_cast<T>( ReadIntegralData<unsigned int>( data ) );
                    case 8: return static_cast<T>( ReadIntegralData<unsigned long long>( data ) );
                }
            }
            ThrowOSError( ERROR_INVALID_DATA );
        }

        bool ToBoolean( DWORD theValueType, const std::vector<char>& theData ) const
        {
            switch ( theValueType )
            {
                case REG_DWORD:
                case REG_QWORD:
                case REG_BINARY:
                    return ConvertIntegralData<unsigned long long>( theValueType, theData ) != 0;
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                    return Common::Core::ParseBoolean( ToString( theData ) );
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
        }

        int ToInt32( DWORD theValueType, const std::vector<char>& theData ) const
        {
            switch ( theValueType )
            {
                case REG_DWORD:
                case REG_QWORD:
                case REG_BINARY:
                    return ConvertIntegralData<int>( theValueType, theData );
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                    return Common::Core::ParseInt32( ToString( theData ) );
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
        }

        unsigned int ToUInt32( DWORD theValueType, const std::vector<char>& theData ) const
        {
            switch ( theValueType )
            {
                case REG_DWORD:
                case REG_QWORD:
                case REG_BINARY:
                    return ConvertIntegralData<unsigned int>( theValueType, theData );
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                    return Common::Core::ParseUInt32( ToString( theData ) );
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
        }

        long long ToInt64( DWORD theValueType, const std::vector<char>& theData ) const
        {
            switch ( theValueType )
            {
                case REG_DWORD:
                case REG_QWORD:
                case REG_BINARY:
                    return ConvertIntegralData<long long>( theValueType, theData );
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                    return Common::Core::ParseInt64( ToString( theData ) );
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
        }

        unsigned long long ToUInt64( DWORD theValueType, const std::vector<char>& theData ) const
        {
            switch ( theValueType )
            {
                case REG_DWORD:
                case REG_QWORD:
                case REG_BINARY:
                    return ConvertIntegralData<unsigned long long>( theValueType, theData );
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                    return Common::Core::ParseUInt64( ToString( theData ) );
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
        }

        char ToSByte( DWORD theValueType, const std::vector<char>& theData ) const
        {
            return static_cast< char >( ToInt32( theValueType, theData ) );
        }

        unsigned char ToByte( DWORD theValueType, const std::vector<char>& theData ) const
        {
            return static_cast< unsigned char >( ToUInt32( theValueType, theData ) );
        }

        short ToInt16( DWORD theValueType, const std::vector<char>& theData ) const
        {
            return static_cast< short >( ToInt32( theValueType, theData ) );
        }

        unsigned short ToUInt16( DWORD theValueType, const std::vector<char>& theData ) const
        {
            return static_cast< unsigned short >( ToUInt32( theValueType, theData ) );
        }

        double ToDouble( DWORD theValueType, const std::vector<char>& theData ) const
        {
            auto v = ToUInt64( theValueType, theData );
            return std::bit_cast<double>( v );
        }

        float ToSingle( DWORD theValueType, const std::vector<char>& theData ) const
        {
            auto v = ToUInt32( theValueType, theData );
            return std::bit_cast<float>( v );
        }

        WideString ToString( DWORD theValueType, const std::vector<char>& theData ) const
        {
            WideString result;
            switch ( theValueType )
            {
                case REG_EXPAND_SZ:
                case REG_MULTI_SZ:
                case REG_SZ:
                case REG_BINARY:
                {
                    result = ToString( theData );
                }
                break;
                case REG_DWORD:
                    result = ToWideString( ConvertIntegralData<int>( theValueType, theData ) );
                    break;
                case REG_QWORD:
                    result = ToWideString( ConvertIntegralData<long long>( theValueType, theData ) );
                    break;
                default:
                    ThrowOSError( ERROR_DATATYPE_MISMATCH );
            }
            return result;
        }

    public:
        bool ReadValue( const wchar_t* theValueName, DWORD& theValueType, std::vector<char>& theData ) const
        {
            std::vector<char> data( 128 * sizeof( WCHAR ) );
            for ( ;; )
            {
                DWORD size = static_cast<DWORD>( data.size( ) );
                DWORD valueType = 0;
                auto rc = RegQueryValueExW( Value( ), theValueName, nullptr, &valueType, reinterpret_cast<LPBYTE>( data.data( ) ), &size );
                if ( rc == ERROR_SUCCESS )
                {
                    data.resize( size );
                    theValueType = valueType;
                    theData.swap( data );
                    return true;
                }
                if ( rc == ERROR_FILE_NOT_FOUND )
                {
                    return false;
                }
                if ( rc != ERROR_MORE_DATA )
                {
                    ThrowOSError( rc );
                }
                if ( size <= data.size( ) )
                {
                    if ( data.size( ) >= ( std::numeric_limits<DWORD>::max )( ) / 2 )
                    {
                        ThrowOSError( ERROR_MORE_DATA );
                    }
                    size = static_cast<DWORD>( data.size( ) * 2 );
                }
                data.resize( size );
            }
        }


        bool ReadBoolean( const wchar_t* theValueName, bool& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToBoolean( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadSByte( const wchar_t* theValueName, char& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToSByte( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadByte( const wchar_t* theValueName, unsigned char& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToByte( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadInt16( const wchar_t* theValueName, short& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToInt16( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadUInt16( const wchar_t* theValueName, unsigned short& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToUInt16( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }


        bool ReadInt32( const wchar_t* theValueName, int& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToInt32( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadUInt32( const wchar_t* theValueName, unsigned int& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToUInt32( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadInt64( const wchar_t* theValueName, long long& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToInt64( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadUInt64( const wchar_t* theValueName, unsigned long long& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToUInt64( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadSingle( const wchar_t* theValueName, float& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToSingle( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }

        bool ReadDouble( const wchar_t* theValueName, double& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToDouble( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }



        bool ReadString( const wchar_t* theValueName, WideString& theResult ) const
        {
            DWORD valueType;
            std::vector<char> data;
            if ( ReadValue( theValueName, valueType, data ) )
            {
                theResult = ToString( valueType, data );
                return true;
            }
            else
            {
                return false;
            }
        }



        void ReplaceKey( const AnsiString& theSubKey, const AnsiString& newFile, const AnsiString& oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyA( self, theSubKey.data( ), newFile.data( ), oldFile.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const char* theSubKey, const char* newFile, const char* oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyA( self, theSubKey, newFile, oldFile );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const AnsiString& newFile, const AnsiString& oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyA( self, nullptr, newFile.data( ), oldFile.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const char* newFile, const char* oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyA( self, nullptr, newFile, oldFile );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void ReplaceKey( const WideString& theSubKey, const WideString& newFile, const WideString& oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyW( self, theSubKey.data( ), newFile.data( ), oldFile.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const wchar_t* theSubKey, const wchar_t* newFile, const wchar_t* oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyW( self, theSubKey, newFile, oldFile );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const WideString& newFile, const WideString& oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyW( self, nullptr, newFile.data( ), oldFile.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void ReplaceKey( const wchar_t* newFile, const wchar_t* oldFile ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegReplaceKeyW( self, nullptr, newFile, oldFile );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void RestoreKey( const AnsiString& oldFile, DWORD theFlags ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRestoreKeyA( self, oldFile.data( ), theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void RestoreKey( const char* oldFile, DWORD theFlags ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRestoreKeyA( self, oldFile, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void RestoreKey( const WideString& oldFile, DWORD theFlags ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRestoreKeyW( self, oldFile.data( ), theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void RestoreKey( const wchar_t* oldFile, DWORD theFlags ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRestoreKeyW( self, oldFile, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void RenameKey( const WideString& oldSubKeyName, const WideString& newSubKeyName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRenameKey( self, oldSubKeyName.data( ), newSubKeyName.data( ) );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void RenameKey( const AnsiString& oldSubKeyName, const AnsiString& newSubKeyName ) const
        {
            auto on = ToWideString( oldSubKeyName );
            auto nn = ToWideString( newSubKeyName );
            RenameKey( on, nn );
        }


        void RenameKey( const wchar_t* oldSubKeyName, const wchar_t* newSubKeyName ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegRenameKey( self, oldSubKeyName, newSubKeyName );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const AnsiString& theFilename, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyA( self, theFilename.data( ), theSecurityAttributes );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const char* theFilename, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyA( self, theFilename, theSecurityAttributes );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const WideString& theFilename, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyW( self, theFilename.data( ), theSecurityAttributes );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const wchar_t* theFilename, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyW( self, theFilename, theSecurityAttributes );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const AnsiString& theFilename, DWORD theFlags, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyExA( self, theFilename.data( ), theSecurityAttributes, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const char* theFilename, DWORD theFlags, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyExA( self, theFilename, theSecurityAttributes, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void SaveKey( const WideString& theFilename, DWORD theFlags, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyExW( self, theFilename.data( ), theSecurityAttributes, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SaveKey( const wchar_t* theFilename, DWORD theFlags, LPSECURITY_ATTRIBUTES theSecurityAttributes = nullptr ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSaveKeyExW( self, theFilename, theSecurityAttributes, theFlags );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SetKeySecurity( SECURITY_INFORMATION SecurityInformation, PSECURITY_DESCRIPTOR pSecurityDescriptor ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSetKeySecurity( self, SecurityInformation, pSecurityDescriptor );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        

        /// <summary>Writes a value in this key or a subkey.</summary>
        /// <param name="subKey">The subkey, or null for this key.</param>
        /// <param name="valueName">The value name, or null for the default value.</param>
        /// <param name="valueType">The Windows registry value type.</param>
        /// <param name="data">The bytes to write.</param>
        /// <param name="sizeOfData">The number of bytes to write.</param>
        void SetKeyValue( const wchar_t* subKey, const wchar_t* valueName, DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            auto rc = RegSetKeyValueW( Value( ), subKey, valueName, valueType, data, sizeOfData );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SetValue( const char* valueName, DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSetValueExA( self, valueName, 0, valueType, ( const BYTE* )data, sizeOfData );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }
        void SetValue( const wchar_t* valueName, DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSetValueExW( self, valueName, 0, valueType, ( const BYTE* )data, sizeOfData );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }

        void SetValue( DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSetValueExW( self, nullptr, 0, valueType, ( const BYTE* )data, sizeOfData );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }
        void SetValueA( DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            auto self = ( HKEY )Value( );
            auto rc = RegSetValueExA( self, nullptr, 0, valueType, ( const BYTE* )data, sizeOfData );
            if ( rc != ERROR_SUCCESS )
            {
                ThrowOSError( rc );
            }
        }


        void SetValue( const AnsiString& valueName, DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName.c_str( ), valueType, data, sizeOfData );
        }

        void SetValue( const WideString& valueName, DWORD valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName.c_str( ), valueType, data, sizeOfData );
        }

        void SetValue( const char* valueName, RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName, static_cast<DWORD>(valueType), data, sizeOfData );
        }
        void SetValue( const wchar_t* valueName, RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName, static_cast< DWORD >( valueType ), data, sizeOfData );
        }
        void SetValue( const AnsiString& valueName, RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName, static_cast< DWORD >( valueType ), data, sizeOfData );
        }
        void SetValue( const WideString& valueName, RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( valueName, static_cast< DWORD >( valueType ), data, sizeOfData );
        }

        void SetValue( RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValue( static_cast< DWORD >( valueType ), data, sizeOfData );
        }

        void SetValueA( RegistryValueType valueType, const void* data, DWORD sizeOfData ) const
        {
            SetValueA( static_cast< DWORD >( valueType ), data, sizeOfData );
        }

        /// <summary>Writes a 32-bit registry value.</summary>
        /// <param name="value">The value to write.</param>
        /// <param name="valueName">The value name, or null for the default value.</param>
        void WriteUInt32( unsigned int value, const wchar_t* valueName = nullptr ) const
        {
            SetValue( valueName, REG_DWORD, &value, sizeof( value ) );
        }

        /// <summary>Writes a 64-bit registry value.</summary>
        /// <param name="value">The value to write.</param>
        /// <param name="valueName">The value name, or null for the default value.</param>
        void WriteUInt64( unsigned long long value, const wchar_t* valueName = nullptr ) const
        {
            SetValue( valueName, REG_QWORD, &value, sizeof( value ) );
        }

        void SetValue( const AnsiString& valueName, const AnsiString& value ) const
        {
            SetValue( valueName, RegistryValueType::String, value.c_str(), static_cast<DWORD>( value.size() + 1 ) );
        }

        void SetValue( const WideString& valueName, const WideString& value ) const
        {
            SetValue( valueName, RegistryValueType::String, value.c_str( ), static_cast< DWORD >( (value.size( ) + 1) * sizeof(wchar_t) ) );
        }

        void SetValue( const AnsiString& value ) const
        {
            SetValueA( RegistryValueType::String, value.c_str( ), static_cast< DWORD >( value.size( ) + 1 ) );
        }

        void SetValue( const WideString& value ) const
        {
            SetValue( RegistryValueType::String, value.c_str( ), static_cast< DWORD >( ( value.size( ) + 1 ) * sizeof( wchar_t ) ) );
        }


    };

}

#endif
