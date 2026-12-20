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

namespace Harlinn::Windows
{
    // --------------------------------------------------------------------
    // PageControl
    // --------------------------------------------------------------------
    PageControl::PageControl( ) = default;

    PageControl::~PageControl( )
    {
        CancelMiddleClick( );
    }

    void PageControl::SetCloseOnMiddleClick( bool value )
    {
        closeOnMiddleClick_ = value;
        if ( !value ) CancelMiddleClick( );
    }

    bool PageControl::PageClosable( int index ) const
    {
        EnsureValidIndex( index );
        return pages_[ static_cast< size_t >( index ) ].closable;
    }

    void PageControl::SetPageClosable( int index, bool value )
    {
        EnsureValidIndex( index );
        auto& page = pages_[ static_cast< size_t >( index ) ];
        page.closable = value;
        if ( !value && middleClickCaptured_ && pressedPage_.lock( ) == page.lifetime )
        {
            CancelMiddleClick( );
        }
    }

    int PageControl::HitTestPage( LPARAM position ) const
    {
        TCHITTESTINFO hit{};
        hit.pt.x = GET_X_LPARAM( position );
        hit.pt.y = GET_Y_LPARAM( position );
        const int index = static_cast< int >( SendMessage( TCM_HITTEST, 0, reinterpret_cast< LPARAM >( &hit ) ) );
        return index >= 0 && index < PageCount( ) && ( hit.flags & TCHT_ONITEM ) ? index : -1;
    }

    void PageControl::CancelMiddleClick( )
    {
        const bool pending = middleClickCaptured_;
        middleClickCaptured_ = false;
        pressedPage_.reset( );
        if ( pending && IsHandleCreated( ) && ::GetCapture( ) == GetHandle( ) )
        {
            ::ReleaseCapture( );
        }
    }

    void PageControl::HandleMessage( Message& message )
    {
        if ( message.message == WM_CAPTURECHANGED )
        {
            middleClickCaptured_ = false;
            pressedPage_.reset( );
        }
        else if ( message.message == WM_CANCELMODE || message.message == WM_DESTROY ||
            ( ( message.message == WM_ENABLE || message.message == WM_SHOWWINDOW ) && !message.wParam ) ||
            ( message.message == WM_WINDOWPOSCHANGING && message.lParam &&
                ( reinterpret_cast< const WINDOWPOS* >( message.lParam )->flags & SWP_HIDEWINDOW ) ) )
        {
            CancelMiddleClick( );
        }
        Base::HandleMessage( message );
    }

    bool PageControl::ClosePage( int index )
    {
        if ( closingPage_ )
        {
            throw std::logic_error( "Reentrant page closing is not supported" );
        }
        EnsureValidIndex( index );
        if ( !pages_[ static_cast< size_t >( index ) ].closable ) return false;
        std::weak_ptr<char> lifetime = pages_[ static_cast< size_t >( index ) ].lifetime;

        struct Guard
        {
            bool& active;
            explicit Guard( bool& value ) : active( value ) { active = true; }
            ~Guard( ) noexcept { active = false; }
        } guard( closingPage_ );

        bool cancel = false;
        OnPageClosing( this, index, cancel );
        if ( cancel || lifetime.expired( ) ) return false;
        auto identity = lifetime.lock( );
        auto position = std::find_if( pages_.begin( ), pages_.end( ),
            [ &identity ]( const Page& page ) { return page.lifetime == identity; } );
        if ( position == pages_.end( ) || !position->closable ) return false;
        const int currentIndex = static_cast< int >( position - pages_.begin( ) );
        RemovePage( currentIndex );
        OnPageClosed( this, currentIndex );
        return true;
    }

    void PageControl::DoOnMouseMiddleButtonDown( Message& message )
    {
        Base::DoOnMouseMiddleButtonDown( message );
        if ( message.handled || !closeOnMiddleClick_ || !IsHandleCreated( ) ||
            GetHandle( ) != message.hwnd || !Visible( ) || !Enabled( ) )
        {
            return;
        }
        const int index = HitTestPage( message.lParam );
        if ( index < 0 || !pages_[ static_cast< size_t >( index ) ].closable )
        {
            return;
        }
        std::weak_ptr<char> identity = pages_[ static_cast< size_t >( index ) ].lifetime;
        ::SetCapture( message.hwnd );
        if ( ::GetCapture( ) != message.hwnd )
        {
            throw std::runtime_error( "Unable to capture page control mouse input" );
        }
        const auto pressed = identity.lock( );
        const auto position = std::find_if( pages_.begin( ), pages_.end( ),
            [ &pressed ]( const Page& page ) { return page.lifetime == pressed; } );
        if ( !IsHandleCreated( ) || GetHandle( ) != message.hwnd || !pressed ||
            position == pages_.end( ) || !position->closable || !closeOnMiddleClick_ ||
            !Visible( ) || !Enabled( ) )
        {
            if ( ::GetCapture( ) == message.hwnd ) ::ReleaseCapture( );
            return;
        }
        pressedPage_ = identity;
        middleClickCaptured_ = true;
        message.handled = true;
        message.result = 0;
    }

    void PageControl::DoOnMouseMiddleButtonUp( Message& message )
    {
        Base::DoOnMouseMiddleButtonUp( message );
        if ( message.handled )
        {
            CancelMiddleClick( );
            return;
        }
        auto identity = pressedPage_.lock( );
        const bool captured = ::GetCapture( ) == message.hwnd;
        CancelMiddleClick( );
        if ( !identity || !captured || !closeOnMiddleClick_ || !IsHandleCreated( ) ||
            GetHandle( ) != message.hwnd || !Visible( ) || !Enabled( ) )
        {
            return;
        }
        const int index = HitTestPage( message.lParam );
        if ( index >= 0 && pages_[ static_cast< size_t >( index ) ].lifetime == identity )
        {
            message.handled = true;
            message.result = 0;
            ClosePage( index );
        }
    }

}