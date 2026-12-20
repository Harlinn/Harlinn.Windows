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
    // LinkLabel
    // --------------------------------------------------------------------
    class LinkLabelWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        LinkLabelWindowClass( const WindowClass& existingClass );
    };

    WideString LinkLabelWindowClass::windowClassName = WideString( L"CommonLinkLabelWindowClassName" );

    typedef SuperClassMessageDispatcher<LinkLabel> LinkLabelMessageDispatcher;
    WNDPROC LinkLabelMessageDispatcher::ControlProcedure;

    LinkLabelWindowClass::LinkLabelWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        LinkLabelMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = LinkLabelMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    LinkLabel::LinkLabel( )
        : Base( )
    {
        SetTabStop( true );
    }

    WindowClass* LinkLabel::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( LinkLabelWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::link_class_name );
            if ( !windowsWindowClass || !windowsWindowClass->Procedure( ) )
            {
                throw std::runtime_error( "SysLink requires Windows common controls version 6" );
            }
            auto newWindowClass = std::make_unique<LinkLabelWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD LinkLabel::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    void LinkLabel::DoOnClick( NMLINK* pNMLINK )
    {
        OnClick( this, pNMLINK );
    }

    void LinkLabel::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast< NMHDR* >( message.lParam );
            if ( header && ( header->code == NM_CLICK || header->code == NM_RETURN ) )
            {
                this->DoOnClick( reinterpret_cast< NMLINK* >( header ) );
                message.handled = true;
                message.result = 0;
            }
        }
    }
}