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
#include <HWStdCtrls.h>
#include <HWApplication.h>

namespace Harlinn::Windows
{
    // --------------------------------------------------------------------
    // ComboBox
    // --------------------------------------------------------------------
    class ComboBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ComboBoxWindowClass( const WindowClass& existingClass );
    };

    WideString ComboBoxWindowClass::windowClassName = WideString( L"CommonComboBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<ComboBox> ComboBoxMessageDispatcher;
    WNDPROC ComboBoxMessageDispatcher::ControlProcedure;

    ComboBoxWindowClass::ComboBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ComboBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ComboBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ComboBox::ComboBox( )
        : Base( )
    {

    }

    bool ComboBox::UsesComboBoxMessages( ) const noexcept
    {
        return true;
    }

    WindowClass* ComboBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ComboBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            WNDCLASSEXW nativeClass{};
            nativeClass.cbSize = sizeof( nativeClass );
            if ( !::GetClassInfoExW( nullptr, WC_COMBOBOXW, &nativeClass ) )
            {
                ThrowLastOSError( );
            }
            WindowClass windowsWindowClass( nativeClass );
            auto newWindowClass = std::make_unique<ComboBoxWindowClass>( windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ComboBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | CBS_DROPDOWN;
    }

}