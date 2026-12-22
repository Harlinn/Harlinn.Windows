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
    // ListView
    // --------------------------------------------------------------------
    class ListViewWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ListViewWindowClass( const WindowClass& existingClass );
    };

    WideString ListViewWindowClass::windowClassName = WideString( L"CommonListViewWindowClassName" );

    typedef SuperClassMessageDispatcher<ListView> ListViewMessageDispatcher;
    WNDPROC ListViewMessageDispatcher::ControlProcedure;

    ListViewWindowClass::ListViewWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ListViewMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ListViewMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ListView::ListView( )
        : Base( )
    {
    }

    WindowClass* ListView::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ListViewWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::listview_class_name );
            auto newWindowClass = std::make_unique<ListViewWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ListView::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~LVS_TYPEMASK ) | static_cast< DWORD >( viewMode_ );
    }

    ListViewMode ListView::ViewMode( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return viewMode_;
        }
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        return static_cast< ListViewMode >( style & LVS_TYPEMASK );
    }

    void ListView::SetViewMode( ListViewMode mode )
    {
        if ( mode != ListViewMode::LargeIcon && mode != ListViewMode::Details &&
            mode != ListViewMode::SmallIcon && mode != ListViewMode::List )
        {
            throw std::invalid_argument( "Invalid list view mode" );
        }
        if ( IsHandleCreated( ) )
        {
            auto handle = GetHandle( );
            auto style = ::GetWindowLongPtrW( handle, GWL_STYLE );
            auto newStyle = ( style & ~static_cast< LONG_PTR >( LVS_TYPEMASK ) ) |
                static_cast< LONG_PTR >( mode );
            if ( style != newStyle )
            {
                ::SetLastError( ERROR_SUCCESS );
                if ( !::SetWindowLongPtrW( handle, GWL_STYLE, newStyle ) && ::GetLastError( ) != ERROR_SUCCESS )
                {
                    ThrowLastOSError( );
                }
                ::InvalidateRect( handle, nullptr, TRUE );
            }
        }
        viewMode_ = mode;
    }

    int ListView::ColumnCount( ) const
    {
        if ( !IsHandleCreated( ) ) return static_cast< int >( columns_.size( ) );
        auto header = reinterpret_cast< HWND >( SendMessage( LVM_GETHEADER ) );
        if ( !header )
        {
            LVCOLUMNW column{};
            column.mask = LVCF_WIDTH;
            int count = 0;
            while ( SendMessage( LVM_GETCOLUMNW, count, reinterpret_cast< LPARAM >( &column ) ) )
            {
                if ( count == ( std::numeric_limits<int>::max )( ) )
                {
                    throw std::length_error( "Too many list view columns" );
                }
                ++count;
            }
            return count;
        }
        auto count = ::SendMessageW( header, HDM_GETITEMCOUNT, 0, 0 );
        if ( count < 0 || count >( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view column count" );
        }
        return static_cast< int >( count );
    }

    WideString ListView::ColumnText( int index ) const
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( !IsHandleCreated( ) )
        {
            return columns_[ static_cast< size_t >( index ) ].text;
        }
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT;
            column.pszText = buffer.data( );
            column.cchTextMax = static_cast< int >( capacity );
            if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast< LPARAM >( &column ) ) )
            {
                throw std::runtime_error( "Unable to read list view column text" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) )
            {
                throw std::runtime_error( "List view column text was not terminated" );
            }
            auto length = static_cast< size_t >( end - buffer.begin( ) );
            if ( length < capacity - 1 )
            {
                return WideString( buffer.data( ), length );
            }
            if ( capacity > static_cast< size_t >( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "List view column text is too long" );
            }
            capacity *= 2;
        }
    }

    int ListView::ColumnWidth( int index ) const
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( !IsHandleCreated( ) )
        {
            return columns_[ static_cast< size_t >( index ) ].width;
        }
        LVCOLUMNW column{};
        column.mask = LVCF_WIDTH;
        if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast< LPARAM >( &column ) ) )
        {
            throw std::runtime_error( "Unable to read list view column width" );
        }
        return column.cx;
    }

    int ListView::AddColumn( const WideString& text, int width )
    {
        if ( width < 0 || text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Invalid list view column text or width" );
        }
        auto count = ColumnCount( );
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many list view columns" );
        }
        if ( !IsHandleCreated( ) )
        {
            columns_.push_back( Column{ text, width } );
            return count;
        }
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = const_cast< wchar_t* >( text.c_str( ) );
        column.cx = width;
        auto result = SendMessage( LVM_INSERTCOLUMNW, count, reinterpret_cast< LPARAM >( &column ) );
        if ( result < 0 )
        {
            throw std::runtime_error( "Unable to add list view column" );
        }
        if ( count > 0 )
        {
            for ( int index = 0, itemCount = ItemCount( ); index < itemCount; ++index )
            {
                SetSubItemText( index, count, L"" );
            }
        }
        return static_cast< int >( result );
    }

    void ListView::SetColumnWidth( int index, int width )
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( width < 0 )
        {
            throw std::invalid_argument( "Invalid list view column width" );
        }
        if ( IsHandleCreated( ) )
        {
            LVCOLUMNW column{};
            column.mask = LVCF_WIDTH;
            column.cx = width;
            if ( !SendMessage( LVM_SETCOLUMNW, index, reinterpret_cast< LPARAM >( &column ) ) )
            {
                throw std::runtime_error( "Unable to set list view column width" );
            }
        }
        else
        {
            columns_[ static_cast< size_t >( index ) ].width = width;
        }
    }

    void ListView::RemoveColumn( int index )
    {
        auto columnCount = ColumnCount( );
        if ( index < 0 || index >= columnCount )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto itemCount = ItemCount( );
            std::vector<Item> items;
            items.reserve( static_cast< size_t >( itemCount ) );
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                Item item{ ItemText( itemIndex ),{} };
                for ( int column = 1; column < columnCount; ++column )
                {
                    if ( column != index ) item.subitems.push_back( ReadItemText( itemIndex, column ) );
                }
                if ( index == 0 && !item.subitems.empty( ) )
                {
                    item.subitems.pop_back( );
                }
                items.push_back( std::move( item ) );
            }
            if ( !SendMessage( LVM_DELETECOLUMN, index ) )
            {
                throw std::runtime_error( "Unable to remove list view column" );
            }
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                const auto& item = items[ static_cast< size_t >( itemIndex ) ];
                SetItemText( itemIndex, item.text );
                for ( size_t subitem = 0; subitem < item.subitems.size( ); ++subitem )
                {
                    SetSubItemText( itemIndex, static_cast< int >( subitem + 1 ), item.subitems[ subitem ] );
                }
            }
        }
        else
        {
            columns_.erase( columns_.begin( ) + index );
            for ( auto& item : items_ )
            {
                if ( index == 0 )
                {
                    auto remaining = columns_.empty( ) ? size_t( 0 ) : columns_.size( ) - 1;
                    if ( item.subitems.size( ) > remaining ) item.subitems.resize( remaining );
                }
                else if ( static_cast< size_t >( index ) <= item.subitems.size( ) )
                {
                    item.subitems.erase( item.subitems.begin( ) + index - 1 );
                }
            }
        }
    }

    int ListView::ItemCount( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return static_cast< int >( items_.size( ) );
        }
        auto count = SendMessage( LVM_GETITEMCOUNT );
        if ( count < 0 || count >( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view item count" );
        }
        return static_cast< int >( count );
    }

    WideString ListView::ItemText( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( !IsHandleCreated( ) ) 
        {
            return items_[ static_cast< size_t >( index ) ].text;
        }
        return ReadItemText( index, 0 );
    }

    WideString ListView::ReadItemText( int index, int subitem ) const
    {
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVITEMW item{};
            item.iSubItem = subitem;
            item.pszText = buffer.data( );
            item.cchTextMax = static_cast< int >( capacity );
            auto length = SendMessage( LVM_GETITEMTEXTW, index, reinterpret_cast< LPARAM >( &item ) );
            if ( length < 0 || static_cast< size_t >( length ) >= capacity )
            {
                throw std::runtime_error( "Unable to read list view item text" );
            }
            if ( static_cast< size_t >( length ) < capacity - 1 )
            {
                return WideString( buffer.data( ), static_cast< size_t >( length ) );
            }
            if ( capacity > static_cast< size_t >( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "List view item text is too long" );
            }
            capacity *= 2;
        }
    }

    void ListView::SetItemText( int index, const WideString& text )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view item contains an embedded null" );
        }
        if ( IsHandleCreated( ) )
        {
            LVITEMW item{};
            item.iSubItem = 0;
            item.pszText = const_cast< wchar_t* >( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast< LPARAM >( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view item text" );
            }
        }
        else
        {
            items_[ static_cast< size_t >( index ) ].text = text;
        }
    }

    WideString ListView::SubItemText( int index, int columnIndex ) const
    {
        if ( index < 0 || index >= ItemCount( ) || columnIndex <= 0 || columnIndex >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view item or subitem index" );
        }
        if ( IsHandleCreated( ) )
        {
            return ReadItemText( index, columnIndex );
        }
        const auto& subitems = items_[ static_cast< size_t >( index ) ].subitems;
        auto offset = static_cast< size_t >( columnIndex - 1 );
        return offset < subitems.size( ) ? subitems[ offset ] : WideString( );
    }

    void ListView::SetSubItemText( int index, int columnIndex, const WideString& text )
    {
        if ( index < 0 || index >= ItemCount( ) || columnIndex <= 0 || columnIndex >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view item or subitem index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view subitem contains an embedded null" );
        }
        if ( IsHandleCreated( ) )
        {
            LVITEMW item{};
            item.iSubItem = columnIndex;
            item.pszText = const_cast< wchar_t* >( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast< LPARAM >( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view subitem text" );
            }
        }
        else
        {
            auto& subitems = items_[ static_cast< size_t >( index ) ].subitems;
            auto offset = static_cast< size_t >( columnIndex - 1 );
            if ( offset >= subitems.size( ) )
            {
                subitems.resize( offset + 1 );
            }
            subitems[ offset ] = text;
        }
    }

    int ListView::AddItem( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view item contains an embedded null" );
        }
        auto count = ItemCount( );
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many list view items" );
        }
        if ( !IsHandleCreated( ) )
        {
            items_.push_back( Item{ text,{} } );
            return count;
        }
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = count;
        item.pszText = const_cast< wchar_t* >( text.c_str( ) );
        auto result = SendMessage( LVM_INSERTITEMW, 0, reinterpret_cast< LPARAM >( &item ) );
        if ( result < 0 )
        {
            throw std::runtime_error( "Unable to add list view item" );
        }
        return static_cast< int >( result );
    }

    void ListView::RemoveItem( int index )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            if ( !SendMessage( LVM_DELETEITEM, index ) )
            {
                throw std::runtime_error( "Unable to remove list view item" );
            }
        }
        else
        {
            items_.erase( items_.begin( ) + index );
            auto it = std::lower_bound( selectedIndices_.begin( ), selectedIndices_.end( ), index );
            if ( it != selectedIndices_.end( ) && *it == index )
            {
                it = selectedIndices_.erase( it );
            }
            for ( ; it != selectedIndices_.end( ); ++it )
            {
                --*it;
            }
        }
        NotifySelectionChanged( );
    }

    void ListView::ClearItems( )
    {
        if ( IsHandleCreated( ) )
        {
            if ( !SendMessage( LVM_DELETEALLITEMS ) )
            {
                throw std::runtime_error( "Unable to clear list view items" );
            }
        }
        else
        {
            items_.clear( );
            selectedIndices_.clear( );
        }
        NotifySelectionChanged( );
    }

    std::vector<int> ListView::SelectedIndices( ) const
    {
        if ( !IsHandleCreated( ) ) return selectedIndices_;
        std::vector<int> selected;
        int index = -1;
        while ( ( index = static_cast< int >( SendMessage( LVM_GETNEXTITEM,
            static_cast< WPARAM >( index ), LVNI_SELECTED ) ) ) >= 0 )
        {
            selected.push_back( index );
        }
        return selected;
    }

    bool ListView::IsItemSelected( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            return ( SendMessage( LVM_GETITEMSTATE, index, LVIS_SELECTED ) & LVIS_SELECTED ) != 0;
        }
        return std::binary_search( selectedIndices_.begin( ), selectedIndices_.end( ), index );
    }

    void ListView::SetItemSelected( int index, bool selected )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto handle = GetHandle( );
            LVITEMW item{};
            item.stateMask = LVIS_SELECTED;
            item.state = selected ? LVIS_SELECTED : 0;
            if ( !SendMessage( LVM_SETITEMSTATE, index, reinterpret_cast< LPARAM >( &item ) ) )
            {
                throw std::runtime_error( "Unable to change list view selection" );
            }
            if ( !IsHandleCreated( ) || GetHandle( ) != handle )
            {
                return;
            }
        }
        else
        {
            auto it = std::lower_bound( selectedIndices_.begin( ), selectedIndices_.end( ), index );
            if ( selected && ( it == selectedIndices_.end( ) || *it != index ) )
            {
                selectedIndices_.insert( it, index );
            }
            else if ( !selected && it != selectedIndices_.end( ) && *it == index )
            {
                selectedIndices_.erase( it );
            }
        }
        NotifySelectionChanged( );
    }

    void ListView::NotifySelectionChanged( )
    {
        if ( IsHandleCreated( ) && suppressSelectionNotifications_ ) return;
        auto selected = SelectedIndices( );
        if ( notifiedIndices_ != selected )
        {
            notifiedIndices_ = std::move( selected );
            OnSelectedIndicesChanged( this );
        }
    }

    void ListView::CaptureItems( )
    {
        if ( IsHandleCreated( ) && !restoringItems_ )
        {
            auto count = ItemCount( );
            auto columnCount = ColumnCount( );
            std::vector<Item> items;
            items.reserve( static_cast< size_t >( count ) );
            for ( int index = 0; index < count; ++index )
            {
                Item item{ ItemText( index ),{} };
                for ( int column = 1; column < columnCount; ++column )
                {
                    item.subitems.push_back( ReadItemText( index, column ) );
                }
                items.push_back( std::move( item ) );
            }
            auto selected = SelectedIndices( );
            std::vector<Column> columns;
            columns.reserve( static_cast< size_t >( columnCount ) );
            for ( int index = 0; index < columnCount; ++index )
            {
                columns.push_back( Column{ ColumnText( index ), ColumnWidth( index ) } );
            }
            items_ = std::move( items );
            selectedIndices_ = std::move( selected );
            columns_ = std::move( columns );
        }
    }

    void ListView::DoOnHandleCreated( )
    {
        restoringItems_ = true;
        suppressSelectionNotifications_ = true;
        for ( const auto& column : columns_ )
        {
            AddColumn( column.text, column.width );
        }
        for ( const auto& item : items_ )
        {
            auto index = AddItem( item.text );
            for ( size_t column = 0; column < item.subitems.size( ); ++column )
            {
                SetSubItemText( index, static_cast< int >( column + 1 ), item.subitems[ column ] );
            }
        }
        for ( int index : selectedIndices_ )
        {
            SetItemSelected( index, true );
        }
        notifiedIndices_ = SelectedIndices( );
        suppressSelectionNotifications_ = false;
        Base::DoOnHandleCreated( );
        restoringItems_ = false;
    }

    void ListView::DoOnWindowSubClassed( )
    {
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        if ( style & LVS_OWNERDATA )
        {
            throw std::logic_error( "Virtual list views are not supported" );
        }
        if ( !items_.empty( ) || !columns_.empty( ) )
        {
            throw std::logic_error( "Cannot subclass a list view with cached items or columns" );
        }
        Base::DoOnWindowSubClassed( );
        viewMode_ = ViewMode( );
        notifiedIndices_ = SelectedIndices( );
        suppressSelectionNotifications_ = false;
    }

    void ListView::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        if ( IsHandleCreated( ) )
        {
            viewMode_ = ViewMode( );
            CaptureItems( );
        }
    }

    void ListView::DoOnDestroy( Message& message )
    {
        if ( IsHandleCreated( ) )
        {
            viewMode_ = ViewMode( );
            CaptureItems( );
            if ( restoringItems_ )
            {
                notifiedIndices_ = selectedIndices_;
            }
        }
        suppressSelectionNotifications_ = true;
        Base::DoOnDestroy( message );
    }

    void ListView::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast< NMHDR* >( message.lParam );
            if ( header && header->code == LVN_ITEMCHANGED )
            {
                auto* change = reinterpret_cast< NMLISTVIEW* >( header );
                if ( ( change->uChanged & LVIF_STATE ) &&
                    ( ( change->uOldState ^ change->uNewState ) & LVIS_SELECTED ) )
                {
                    NotifySelectionChanged( );
                }
            }
        }
    }
}