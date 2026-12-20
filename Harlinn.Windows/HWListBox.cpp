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
    // ListBox
    // --------------------------------------------------------------------
    class ListBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ListBoxWindowClass( const WindowClass& existingClass );
    };

    WideString ListBoxWindowClass::windowClassName = WideString( L"CommonListBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<ListBox> ListBoxMessageDispatcher;
    WNDPROC ListBoxMessageDispatcher::ControlProcedure;

    ListBoxWindowClass::ListBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ListBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ListBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ListBox::ListBox( )
        : Base( )
    {

    }

    WindowClass* ListBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ListBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::listbox_class_name );
            auto newWindowClass = std::make_unique<ListBoxWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ListBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | LBS_NOTIFY | WS_VSCROLL;
    }
}