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
    // Label
    // --------------------------------------------------------------------
    class LabelWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        LabelWindowClass( const WindowClass& existingClass );
    };

    WideString LabelWindowClass::windowClassName = WideString( L"CommonLabelWindowClassName" );

    typedef SuperClassMessageDispatcher<Label> LabelMessageDispatcher;
    WNDPROC LabelMessageDispatcher::ControlProcedure;

    LabelWindowClass::LabelWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        LabelMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = LabelMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    Label::Label( )
        : Base( )
    {
        SetTabStop( false );
    }

    WindowClass* Label::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( LabelWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::static_class_name );
            auto newWindowClass = std::make_unique<LabelWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD Label::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

}