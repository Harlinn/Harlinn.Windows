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
    // TabControl
    // --------------------------------------------------------------------
    class TabPageChangeGuard
    {
        bool& active_;
    public:
        TabPageChangeGuard( bool& active, bool conflicting ) : active_( active )
        {
            if ( active || conflicting )
            {
                throw std::logic_error( "Reentrant tab page changes are not supported" );
            }
            active_ = true;
        }
        ~TabPageChangeGuard( ) noexcept
        {
            active_ = false;
        }
    };

    class TabControlWindowClass : public WindowClass
    {
    public:
        static WideString windowClassName;
        TabControlWindowClass( const WindowClass& existingClass );
    };

    WideString TabControlWindowClass::windowClassName = WideString( L"CommonTabControlWindowClassName" );
    typedef SuperClassMessageDispatcher<TabControl> TabControlMessageDispatcher;
    WNDPROC TabControlMessageDispatcher::ControlProcedure;

    TabControlWindowClass::TabControlWindowClass( const WindowClass& existingClass )
        : WindowClass( existingClass )
    {
        TabControlMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        SetProcedure( TabControlMessageDispatcher::WndProc );
    }

    TabControl::TabControl( ) = default;

    WindowClass* TabControl::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( TabControlWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto nativeClass = Application::GetWindowClass( WindowClass::tabcontrol_class_name );
            if ( !nativeClass )
            {
                throw std::runtime_error( "Native tab control class is unavailable" );
            }
            auto newWindowClass = std::make_unique<TabControlWindowClass>( *nativeClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD TabControl::GetStyle( ) const
    {
        return Base::GetStyle( ) | WS_CLIPCHILDREN;
    }

    DWORD TabControl::GetStyleEx( ) const
    {
        return Base::GetStyleEx( ) | WS_EX_CONTROLPARENT;
    }

    int TabControl::PageCount( ) const noexcept
    {
        return static_cast< int >( pages_.size( ) );
    }

    Panel& TabControl::PageAt( int index )
    {
        EnsureValidIndex( index );
        return *pages_[ static_cast< size_t >( index ) ].panel;
    }

    const Panel& TabControl::PageAt( int index ) const
    {
        EnsureValidIndex( index );
        return *pages_[ static_cast< size_t >( index ) ].panel;
    }

    int TabControl::IndexOfPage( const Panel* page ) const noexcept
    {
        if ( !page )
        {
            return -1;
        }
        const auto position = std::find_if( pages_.begin( ), pages_.end( ), [ page ]( const Page& entry ) { return entry.panel.get( ) == page; } );
        return position == pages_.end( ) ? -1 : static_cast< int >( position - pages_.begin( ) );
    }

    WideString TabControl::PageText( int index ) const
    {
        EnsureValidIndex( index );
        return pages_[ static_cast< size_t >( index ) ].text;
    }

    void TabControl::SetPageText( int index, const WideString& text )
    {
        TabPageChangeGuard guard( changingPages_, updatingPages_ );
        EnsureValidIndex( index );
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tab caption contains an embedded null" );
        }
        if ( pages_[ static_cast< size_t >( index ) ].text == text )
        {
            return;
        }
        WideString replacement = text;
        if ( IsHandleCreated( ) )
        {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = replacement.data( );
            if ( !SendMessage( TCM_SETITEMW, index, reinterpret_cast< LPARAM >( &item ) ) )
            {
                throw std::runtime_error( "Unable to set native tab caption" );
            }
        }
        pages_[ static_cast< size_t >( index ) ].text = std::move( replacement );
        UpdatePages( );
    }

    Panel& TabControl::AddPage( const WideString& text )
    {
        return InsertPage( PageCount( ), text );
    }

    Panel& TabControl::InsertPage( int index, const WideString& text )
    {
        const int count = PageCount( );
        if ( index < 0 || index > count )
        {
            throw std::out_of_range( "Invalid tab page insertion index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tab caption contains an embedded null" );
        }
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many tab pages" );
        }
        Panel* result = nullptr;
        std::weak_ptr<char> lifetime;
        bool selectionChanged = false;
        {
            TabPageChangeGuard guard( changingPages_, updatingPages_ );
            auto panel = std::make_unique<Panel>( );
            panel->SetVisible( false );
            auto position = pages_.insert( pages_.begin( ) + index,
                Page{ text, std::move( panel ), std::make_shared<char>( ) } );
            lifetime = position->lifetime;
            bool inserted = false;
            try
            {
                if ( IsHandleCreated( ) )
                {
                    TCITEMW item{};
                    item.mask = TCIF_TEXT;
                    item.pszText = const_cast< wchar_t* >( position->text.c_str( ) );
                    if ( SendMessage( TCM_INSERTITEMW, index, reinterpret_cast< LPARAM >( &item ) ) != index )
                    {
                        throw std::runtime_error( "Unable to add native tab item" );
                    }
                    inserted = true;
                }
                position->panel->SetParent( this );
            }
            catch ( ... )
            {
                bool removed = !inserted || SendMessage( TCM_DELETEITEM, index ) != 0;
                pages_.erase( pages_.begin( ) + index );
                if ( !removed )
                {
                    throw std::runtime_error( "Unable to roll back native tab insertion" );
                }
                if ( inserted )
                {
                    SendMessage( TCM_SETCURSEL, static_cast< WPARAM >( selectedIndex_ ) );
                }
                throw;
            }
            result = position->panel.get( );
            if ( count == 0 )
            {
                selectedIndex_ = 0;
                selectionChanged = true;
            }
            else if ( selectedIndex_ >= index )
            {
                ++selectedIndex_;
                selectionChanged = true;
            }
            if ( IsHandleCreated( ) )
            {
                SendMessage( TCM_SETCURSEL, static_cast< WPARAM >( selectedIndex_ ) );
            }
            UpdatePages( );
        }
        if ( selectionChanged )
        {
            OnSelectedIndexChanged( this );
            if ( lifetime.expired( ) )
            {
                throw std::logic_error( "The added tab page was removed by a selection handler" );
            }
        }
        return *result;
    }

    void TabControl::RemovePage( int index )
    {
        bool changed = false;
        {
            TabPageChangeGuard guard( changingPages_, updatingPages_ );
            EnsureValidIndex( index );
            if ( IsHandleCreated( ) && !SendMessage( TCM_DELETEITEM, index ) )
            {
                throw std::runtime_error( "Unable to remove native tab item" );
            }
            pages_.erase( pages_.begin( ) + index );
            int selected = selectedIndex_;
            if ( selected == index )
            {
                selected = pages_.empty( ) ? -1 : ( std::min )( index, PageCount( ) - 1 );
            }
            else if ( selected > index )
            {
                --selected;
            }
            changed = selected != selectedIndex_ || index == selectedIndex_;
            selectedIndex_ = selected;
            if ( IsHandleCreated( ) )
            {
                SendMessage( TCM_SETCURSEL, static_cast< WPARAM >( selectedIndex_ ) );
            }
            UpdatePages( );
        }
        if ( changed )
        {
            OnSelectedIndexChanged( this );
        }
    }

    int TabControl::SelectedIndex( ) const noexcept
    {
        return selectedIndex_;
    }

    void TabControl::SetSelectedIndex( int index )
    {
        EnsureValidIndex( index );
        if ( selectedIndex_ != index )
        {
            {
                TabPageChangeGuard guard( changingPages_, updatingPages_ );
                selectedIndex_ = index;
                if ( IsHandleCreated( ) )
                {
                    SendMessage( TCM_SETCURSEL, static_cast< WPARAM >( index ) );
                }
                UpdatePages( );
            }
            OnSelectedIndexChanged( this );
        }
    }

    Panel* TabControl::SelectedPage( ) noexcept
    {
        return selectedIndex_ < 0 ? nullptr : pages_[ static_cast< size_t >( selectedIndex_ ) ].panel.get( );
    }

    const Panel* TabControl::SelectedPage( ) const noexcept
    {
        return selectedIndex_ < 0 ? nullptr : pages_[ static_cast< size_t >( selectedIndex_ ) ].panel.get( );
    }

    void TabControl::SetSelectedPage( const Panel* page )
    {
        const int index = IndexOfPage( page );
        if ( page && index < 0 )
        {
            throw std::invalid_argument( "Page is not owned by this tab control" );
        }
        SetSelectedIndex( index );
    }

    void TabControl::UpdatePages( )
    {
        TabPageChangeGuard guard( updatingPages_, false );
        const auto handle = IsHandleCreated( ) ? GetHandle( ) : nullptr;
        RECT bounds{};
        if ( handle )
        {
            if ( !::GetClientRect( handle, &bounds ) )
            {
                ThrowLastOSError( );
            }
            ::SendMessageW( handle, TCM_ADJUSTRECT, FALSE, reinterpret_cast< LPARAM >( &bounds ) );
        }
        const int width = ( std::max )( 0L, bounds.right - bounds.left );
        const int height = ( std::max )( 0L, bounds.bottom - bounds.top );
        for ( int index = 0; index < PageCount( ); ++index )
        {
            auto& page = *pages_[ static_cast< size_t >( index ) ].panel;
            page.SetVisible( index == selectedIndex_ );
            if ( handle && IsHandleCreated( ) && GetHandle( ) == handle &&
                ( page.Position( ).X( ) != bounds.left || page.Position( ).Y( ) != bounds.top ||
                    page.Size( ).Width( ) != width || page.Size( ).Height( ) != height ) )
            {
                MoveChildForLayout( page, bounds.left, bounds.top, width, height );
            }
        }
    }

    void TabControl::DoOnHandleCreated( )
    {
        TabPageChangeGuard guard( changingPages_, updatingPages_ );
        for ( int index = 0; index < PageCount( ); ++index )
        {
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast< wchar_t* >( pages_[ static_cast< size_t >( index ) ].text.c_str( ) );
            if ( SendMessage( TCM_INSERTITEMW, index, reinterpret_cast< LPARAM >( &item ) ) != index )
            {
                throw std::runtime_error( "Unable to restore native tab item" );
            }
        }
        SendMessage( TCM_SETCURSEL, static_cast< WPARAM >( selectedIndex_ ) );
        UpdatePages( );
        Base::DoOnHandleCreated( );
        UpdatePages( );
    }

    void TabControl::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing native tab controls is not supported" );
    }

    void TabControl::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast< NMHDR* >( message.lParam );
            if ( header && header->code == TCN_SELCHANGE )
            {
                auto index = static_cast< int >( SendMessage( TCM_GETCURSEL ) );
                SetSelectedIndex( index );
            }
        }
    }

    void TabControl::DoOnSize( Message& message )
    {
        Base::DoOnSize( message );
        UpdatePages( );
    }

}