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
    // ListControl
    // --------------------------------------------------------------------
    ListControl::ListControl( )
        : Base( )
    {}

    bool ListControl::UsesComboBoxMessages( ) const noexcept
    {
        return false;
    }

    void ListControl::PrepareItemAdd( ) 
    {}
    void ListControl::OnItemAdded( int index ) 
    {}
    void ListControl::OnItemRemoved( int index ) 
    {}
    void ListControl::OnItemsCleared( ) 
    {}

    bool ListControl::HasStringItems( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return true;
        }
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        const bool combo = UsesComboBoxMessages( );
        DWORD ownerDraw = combo ? ( CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE ) : ( LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE );
        DWORD hasStrings = combo ? CBS_HASSTRINGS : LBS_HASSTRINGS;
        return !( style & ownerDraw ) || ( style & hasStrings ) != 0;
    }

    void ListControl::RequireStringItems( ) const
    {
        if ( !HasStringItems( ) )
        {
            throw std::logic_error( "Owner-drawn list does not contain strings" );
        }
    }

    void ListControl::NotifySelectionChanged( )
    {
        auto selected = SelectedIndex( );
        if ( notifiedIndex_ != selected )
        {
            notifiedIndex_ = selected;
            OnSelectedIndexChanged( this );
        }
    }

    int ListControl::ItemCount( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return static_cast< int >( items_.size( ) );
        }
        auto count = SendMessage( UsesComboBoxMessages( ) ? CB_GETCOUNT : LB_GETCOUNT );
        if ( count < 0 )
        {
            throw std::runtime_error( "Unable to get list item count" );
        }
        return static_cast< int >( count );
    }

    WideString ListControl::ItemText( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list item index" );
        }
        if ( !IsHandleCreated( ) )
        {
            return items_[ static_cast< size_t >( index ) ];
        }
        RequireStringItems( );
        const bool combo = UsesComboBoxMessages( );
        auto length = SendMessage( combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN, index );
        if ( length < 0 )
        {
            throw std::runtime_error( "Unable to get list item length" );
        }
        std::vector<wchar_t> buffer( static_cast< size_t >( length ) + 1 );
        auto copied = SendMessage( combo ? CB_GETLBTEXT : LB_GETTEXT, index, reinterpret_cast< LPARAM >( buffer.data( ) ) );
        if ( copied < 0 || copied > length )
        {
            throw std::runtime_error( "Unable to get list item text" );
        }
        return WideString( buffer.data( ), static_cast< size_t >( copied ) );
    }

    int ListControl::AddItem( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List item contains an embedded null" );
        }
        PrepareItemAdd( );
        if ( !IsHandleCreated( ) )
        {
            if ( items_.size( ) >= static_cast< size_t >( ( std::numeric_limits<int>::max )( ) ) )
            {
                throw std::length_error( "Too many list items" );
            }
            items_.push_back( text );
            auto index = static_cast< int >( items_.size( ) - 1 );
            OnItemAdded( index );
            return index;
        }
        RequireStringItems( );
        auto result = SendMessage( UsesComboBoxMessages( ) ? CB_ADDSTRING : LB_ADDSTRING, 0, reinterpret_cast< LPARAM >( text.c_str( ) ) );
        if ( result < 0 )
        {
            throw std::runtime_error( "Unable to add list item" );
        }
        auto index = static_cast< int >( result );
        OnItemAdded( index );
        return index;
    }

    void ListControl::RemoveItem( int index )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list item index" );
        }
        if ( IsHandleCreated( ) )
        {
            if ( SendMessage( UsesComboBoxMessages( ) ? CB_DELETESTRING : LB_DELETESTRING, index ) < 0 )
            {
                throw std::runtime_error( "Unable to remove list item" );
            }
        }
        else
        {
            items_.erase( items_.begin( ) + index );
            if ( selectedIndex_ == index )
            {
                selectedIndex_ = -1;
            }
            else if ( selectedIndex_ > index )
            {
                --selectedIndex_;
            }
        }
        OnItemRemoved( index );
        NotifySelectionChanged( );
    }

    void ListControl::ClearItems( )
    {
        if ( IsHandleCreated( ) )
        {
            SendMessage( UsesComboBoxMessages( ) ? CB_RESETCONTENT : LB_RESETCONTENT );
        }
        else
        {
            items_.clear( );
            selectedIndex_ = -1;
        }
        OnItemsCleared( );
        NotifySelectionChanged( );
    }

    int ListControl::SelectedIndex( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return selectedIndex_;
        }
        return static_cast< int >( SendMessage( UsesComboBoxMessages( ) ? CB_GETCURSEL : LB_GETCURSEL ) );
    }

    void ListControl::SetSelectedIndex( int index )
    {
        if ( index < -1 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list selection index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_SETCURSEL : LB_SETCURSEL, static_cast< WPARAM >( index ) );
            if ( index >= 0 && result < 0 )
            {
                throw std::runtime_error( "Unable to select list item" );
            }
        }
        else
        {
            selectedIndex_ = index;
        }
        NotifySelectionChanged( );
    }

    void ListControl::DoOnHandleCreated( )
    {
        restoringItems_ = true;
        for ( const auto& item : items_ )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_ADDSTRING : LB_ADDSTRING, 0, reinterpret_cast< LPARAM >( item.c_str( ) ) );
            if ( result < 0 )
            {
                throw std::runtime_error( "Unable to restore list item" );
            }
        }
        if ( selectedIndex_ >= 0 )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_SETCURSEL : LB_SETCURSEL, static_cast< WPARAM >( selectedIndex_ ) );
            if ( result < 0 )
            {
                throw std::runtime_error( "Unable to restore list selection" );
            }
        }
        notifiedIndex_ = selectedIndex_;
        Base::DoOnHandleCreated( );
        restoringItems_ = false;
    }

    void ListControl::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        notifiedIndex_ = SelectedIndex( );
    }

    void ListControl::DoOnCommand( Message& message )
    {
        Base::DoOnCommand( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        if ( message.message == REFLECTED_WM_COMMAND &&
            HIWORD( message.wParam ) == ( UsesComboBoxMessages( ) ? CBN_SELCHANGE : LBN_SELCHANGE ) )
        {
            NotifySelectionChanged( );
        }
    }

    void ListControl::CaptureItems( )
    {
        if ( IsHandleCreated( ) && !restoringItems_ )
        {
            std::vector<WideString> items;
            auto count = ItemCount( );
            items.reserve( static_cast< size_t >( count ) );
            for ( int index = 0; index < count; ++index )
            {
                items.push_back( ItemText( index ) );
            }
            auto selected = SelectedIndex( );
            items_ = std::move( items );
            selectedIndex_ = selected;
        }
    }

    void ListControl::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureItems( );
    }

    void ListControl::DoOnDestroy( Message& message )
    {
        if ( HasStringItems( ) )
        {
            CaptureItems( );
        }
        Base::DoOnDestroy( message );
    }
}