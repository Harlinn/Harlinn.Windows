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
    // GroupBox
    // --------------------------------------------------------------------
    class GroupBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        GroupBoxWindowClass( const WindowClass& existingClass );
    };

    WideString GroupBoxWindowClass::windowClassName = WideString( L"CommonGroupBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<GroupBox> GroupBoxMessageDispatcher;
    WNDPROC GroupBoxMessageDispatcher::ControlProcedure;

    GroupBoxWindowClass::GroupBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        GroupBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = GroupBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    GroupBox::GroupBox( )
        : Base( )
    {
        SetTabStop( false );
    }

    WindowClass* GroupBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( GroupBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::button_class_name );
            auto newWindowClass = std::make_unique<GroupBoxWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }


    DWORD GroupBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | BS_GROUPBOX | WS_CLIPCHILDREN;
    }

    DWORD GroupBox::GetStyleEx( ) const
    {
        return Base::GetStyleEx( ) | WS_EX_CONTROLPARENT;
    }

}