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
    // CheckedListBox
    // --------------------------------------------------------------------
    CheckedListBox::CheckedListBox( )
        : Base( )
    {}


    DWORD CheckedListBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
    }

    void CheckedListBox::PrepareItemAdd( )
    {
        if ( checks_.size( ) != static_cast< size_t >( ItemCount( ) ) )
        {
            throw std::logic_error( "Checked list items were modified outside the list API" );
        }
        if ( checks_.size( ) == checks_.capacity( ) )
        {
            auto capacity = checks_.capacity( );
            auto maxSize = checks_.max_size( );
            auto next = capacity > maxSize / 2 ? maxSize : ( std::max )( size_t( 1 ), capacity * 2 );
            checks_.reserve( next );
        }
    }

    void CheckedListBox::OnItemAdded( int index )
    {
        checks_.insert( checks_.begin( ) + index, Windows::CheckState::Unchecked );
    }

    void CheckedListBox::OnItemRemoved( int index )
    {
        if ( static_cast< size_t >( index ) >= checks_.size( ) )
        {
            throw std::logic_error( "Checked list items were modified outside the list API" );
        }
        checks_.erase( checks_.begin( ) + index );
    }

    void CheckedListBox::OnItemsCleared( )
    {
        checks_.clear( );
    }

    Windows::CheckState CheckedListBox::ItemCheckState( int index ) const
    {
        if ( index < 0 || static_cast< size_t >( index ) >= checks_.size( ) || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid checked list item index" );
        }
        return checks_[ static_cast< size_t >( index ) ];
    }

    void CheckedListBox::SetItemCheckState( int index, Windows::CheckState state )
    {
        if ( state != Windows::CheckState::Unchecked && state != Windows::CheckState::Checked &&
            state != Windows::CheckState::Indeterminate )
        {
            throw std::invalid_argument( "Invalid check state" );
        }
        auto previous = ItemCheckState( index );
        if ( previous != state )
        {
            checks_[ static_cast< size_t >( index ) ] = state;
            if ( IsHandleCreated( ) )
            {
                RECT rect{};
                if ( SendMessage( LB_GETITEMRECT, index, reinterpret_cast< LPARAM >( &rect ) ) != LB_ERR )
                {
                    ::InvalidateRect( GetHandle( ), &rect, FALSE );
                }
            }
            OnItemCheckChanged( this, index, state );
        }
    }

    void CheckedListBox::ToggleItem( int index )
    {
        auto state = ItemCheckState( index );
        SetItemCheckState( index, state == Windows::CheckState::Unchecked ?
            Windows::CheckState::Checked : Windows::CheckState::Unchecked );
    }

    void CheckedListBox::DoOnHandleCreated( )
    {
        auto handle = GetHandle( );
        Base::DoOnHandleCreated( );
        if ( !IsHandleCreated( ) || GetHandle( ) != handle ) return;
        auto dc = ::GetDC( handle );
        if ( !dc )
        {
            throw std::runtime_error( "Unable to measure checked list font" );
        }
        auto font = reinterpret_cast< HFONT >( SendMessage( WM_GETFONT ) );
        auto oldFont = font ? ::SelectObject( dc, font ) : nullptr;
        TEXTMETRICW metrics{};
        auto measured = ::GetTextMetricsW( dc, &metrics );
        if ( oldFont )
        {
            ::SelectObject( dc, oldFont );
        }
        ::ReleaseDC( GetHandle( ), dc );
        if ( !measured )
        {
            throw std::runtime_error( "Unable to measure checked list font" );
        }
        auto height = ( std::min )( 255L,
            ( std::max )( static_cast< LONG >( ::GetSystemMetrics( SM_CYMENUCHECK ) ), metrics.tmHeight ) + 4 );
        if ( SendMessage( LB_SETITEMHEIGHT, 0, height ) == LB_ERR )
        {
            throw std::runtime_error( "Unable to set checked list item height" );
        }
    }

    void CheckedListBox::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Checked list boxes cannot subclass existing windows" );
    }

    void CheckedListBox::DoOnKeyDown( Message& message )
    {
        Base::DoOnKeyDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.wParam == VK_SPACE )
        {
            auto index = SelectedIndex( );
            if ( index >= 0 && static_cast< size_t >( index ) < checks_.size( ) )
            {
                ToggleItem( index );
                message.handled = true;
                message.result = 0;
            }
        }
    }

    void CheckedListBox::DoOnMouseLeftButtonDown( Message& message )
    {
        Base::DoOnMouseLeftButtonDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        auto hit = SendMessage( LB_ITEMFROMPOINT, 0, message.lParam );
        int index = LOWORD( hit );
        int x = GET_X_LPARAM( message.lParam );
        if ( HIWORD( hit ) == 0 && x >= 0 && x < ::GetSystemMetrics( SM_CXMENUCHECK ) + 6 &&
            static_cast< size_t >( index ) < checks_.size( ) )
        {
            ToggleItem( index );
        }
    }

    void CheckedListBox::DoOnDrawItem( Message& message )
    {
        Base::DoOnDrawItem( message );
        if ( message.handled || message.message != REFLECTED_WM_DRAWITEM ||
            !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        auto* draw = reinterpret_cast< DRAWITEMSTRUCT* >( message.lParam );
        if ( !draw || draw->CtlType != ODT_LISTBOX || !draw->hDC )
        {
            return;
        }
        bool selected = ( draw->itemState & ODS_SELECTED ) != 0;
        bool disabled = ( draw->itemState & ODS_DISABLED ) != 0 || !::IsWindowEnabled( draw->hwndItem );
        int background = selected ? COLOR_HIGHLIGHT : COLOR_WINDOW;
        int foreground = disabled ? COLOR_GRAYTEXT : ( selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT );
        ::FillRect( draw->hDC, &draw->rcItem, ::GetSysColorBrush( background ) );
        if ( draw->itemID != static_cast< UINT >( -1 ) && draw->itemID < checks_.size( ) )
        {
            RECT box = draw->rcItem;
            int width = ::GetSystemMetrics( SM_CXMENUCHECK );
            int height = ::GetSystemMetrics( SM_CYMENUCHECK );
            box.left += 2;
            box.top += ( box.bottom - box.top - height ) / 2;
            box.right = box.left + width;
            box.bottom = box.top + height;
            auto state = checks_[ draw->itemID ];
            UINT flags = state == Windows::CheckState::Indeterminate ? DFCS_BUTTON3STATE : DFCS_BUTTONCHECK;
            if ( state != Windows::CheckState::Unchecked ) flags |= DFCS_CHECKED;
            if ( disabled ) flags |= DFCS_INACTIVE;
            ::DrawFrameControl( draw->hDC, &box, DFC_BUTTON, flags );
            auto text = ItemText( static_cast< int >( draw->itemID ) );
            RECT textRect = draw->rcItem;
            textRect.left = box.right + 4;
            auto oldColor = ::SetTextColor( draw->hDC, ::GetSysColor( foreground ) );
            int oldMode = ::SetBkMode( draw->hDC, TRANSPARENT );
            ::DrawTextW( draw->hDC, text.c_str( ), static_cast< int >( text.size( ) ), &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
            ::SetBkMode( draw->hDC, oldMode );
            ::SetTextColor( draw->hDC, oldColor );
        }
        if ( draw->itemState & ODS_FOCUS )
        {
            RECT focus = draw->rcItem;
            ::DrawFocusRect( draw->hDC, &focus );
        }
        message.handled = true;
        message.result = TRUE;
    }
}