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
#include <HWEnvironment.h>

namespace Harlinn::Windows
{
    // --------------------------------------------------------------------
    // HeaderControlItem
    // --------------------------------------------------------------------
    HeaderControlItem::HeaderControlItem( HeaderControlItems* theHeaderControlItems )
        : items_( theHeaderControlItems ),
          mask_( HeaderControlItemMask::None ),
          dimension_( 0 ),
          format_( HeaderControlItemFormat::Default ),
          imageIndex_( I_IMAGENONE ),
          order_( -1 ),
          filterType_( HeaderControlItemFilterType::None )
    {}


    HeaderControlItem::HeaderControlItem( HeaderControlItems* theHeaderControlItems, const WideString& theText )
        : items_( theHeaderControlItems ),
          mask_( HeaderControlItemMask::None ),
          dimension_( 50 ),
          format_( HeaderControlItemFormat::Default ),
          imageIndex_( I_IMAGENONE ),
          order_( -1 ),
          filterType_( HeaderControlItemFilterType::None ),
          text_( theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Header item contains an embedded null" );
        }
    }

    bool HeaderControlItem::IsHandleCreated( ) const
    {
        return items_->headerControl_->IsHandleCreated( );
    }

    HWND HeaderControlItem::GetControlHandle( ) const
    {
        return items_->headerControl_->GetHandle( );
    }

    HeaderControl* HeaderControlItem::GetControl( ) const
    {
        return items_->headerControl_;
    }


    WideString HeaderControlItem::Text( ) const
    {
        return text_;
    }
    HeaderControlItem& HeaderControlItem::SetText( const WideString& theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Header item contains an embedded null" );
        }
        if ( text_ == theText )
        {
            return *this;
        }
        auto lastApplied = text_;
        text_ = theText;
        ++textUpdateState_->revision;
        if ( !IsHandleCreated( ) || textUpdateState_->updating )
        {
            return *this;
        }

        struct UpdateGuard
        {
            std::weak_ptr<TextUpdateState> state;
            ~UpdateGuard( )
            {
                if ( auto current = state.lock( ) )
                {
                    current->updating = false;
                }
            }
        };

        textUpdateState_->updating = true;
        UpdateGuard guard{ textUpdateState_ };
        auto* control = GetControl( );
        auto handle = GetControlHandle( );
        for ( ;; )
        {
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast< size_t >( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            auto revision = textUpdateState_->revision;
            auto text = text_;
            HDITEMW item{};
            item.mask = HDI_TEXT;
            item.pszText = text.data( );
            auto result = ::SendMessageW( handle, HDM_SETITEMW, static_cast< WPARAM >( index ), reinterpret_cast< LPARAM >( &item ) );
            auto state = guard.state.lock( );
            if ( !state )
            {
                throw std::runtime_error( "Header item was removed during text update" );
            }
            if ( !control->IsHandleCreated( ) || control->GetHandle( ) != handle )
            {
                break;
            }
            if ( !result )
            {
                text_ = std::move( lastApplied );
                ++state->revision;
                throw std::runtime_error( "Unable to set header item text" );
            }
            if ( state->revision == revision )
            {
                break;
            }
            lastApplied = std::move( text );
        }
        return *this;
    }



    HeaderControlItem& HeaderControlItem::Assign( const HDITEMW& item )
    {
        std::optional<WideString> assignedText;
        if ( item.mask & HDI_TEXT )
        {
            if ( !item.pszText || item.pszText == LPSTR_TEXTCALLBACKW || item.cchTextMax < 0 )
            {
                throw std::invalid_argument( "Invalid header item text buffer" );
            }
            const auto length = static_cast< size_t >( item.cchTextMax );
            const auto end = std::find( item.pszText, item.pszText + length, L'\0' );
            assignedText.emplace( item.pszText, static_cast< size_t >( end - item.pszText ) );
        }
        if ( item.mask & HDI_BITMAP )
        {
            if ( item.hbm )
            {
                bitmap_ = BitmapHandle( item.hbm, false );
            }
            else
            {
                bitmap_.Close( );
            }
        }
        if ( item.mask & HDI_FORMAT )
        {
            format_ = HeaderControlItemFormat( item.fmt );
        }
        if ( item.mask & HDI_FILTER )
        {

        }
        if ( item.mask & HDI_HEIGHT )
        {
            dimension_ = item.cxy;
        }
        if ( item.mask & HDI_IMAGE )
        {
            imageIndex_ = item.iImage;
        }
        if ( item.mask & HDI_LPARAM )
        {

        }
        if ( item.mask & HDI_ORDER )
        {
            order_ = item.iOrder;
        }

        if ( item.mask & HDI_STATE )
        {
            auto index = IndexOf( );
            if ( item.state & HDIS_FOCUSED )
            {
                items_->focusedIndex_ = index;
            }
            else if ( index != HeaderControlItems::npos && items_->focusedIndex_ == index )
            {
                items_->focusedIndex_ = HeaderControlItems::npos;
            }
        }
        if ( assignedText && text_ != *assignedText )
        {
            text_ = std::move( *assignedText );
            ++textUpdateState_->revision;
        }


        return *this;
    }


    const HeaderControlItem& HeaderControlItem::AssignTo( HDITEMW& item ) const
    {
        if ( bitmap_ )
        {
            item.hbm = bitmap_;
            item.mask |= HDI_BITMAP;
        }
        else
        {
            item.mask &= ~HDI_BITMAP;
        }
        item.mask |= HDI_FORMAT;
        item.fmt = int( format_ );
        if ( items_->headerControl_->imageList_ )
        {
            item.iImage = imageIndex_;
            item.mask |= HDI_IMAGE;
        }
        else
        {
            item.mask &= ~HDI_IMAGE;
        }
        if ( dimension_ > 0 )
        {
            item.mask |= HDI_HEIGHT;
            item.cxy = dimension_;
        }
        else
        {
            item.mask &= ~HDI_HEIGHT;
        }
        if ( order_ >= 0 )
        {
            item.mask |= HDI_ORDER;
            item.iOrder = order_;
        }
        else
        {
            item.mask &= ~HDI_ORDER;
        }
        if ( text_.empty( ) == false )
        {
            item.mask |= HDI_TEXT;
            item.pszText = ( LPWSTR )text_.c_str( );
            item.cchTextMax = int( text_.length( ) );
        }
        else
        {
            item.mask &= ~HDI_TEXT;
        }
        return *this;
    }

    size_t HeaderControlItem::IndexOf( ) const
    {
        return items_->IndexOf( this );
    }

    void HeaderControlItem::DoOnBeginDrag( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnBeginFilterEdit( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnBeginTrack( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnDividerDoubleClick( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnDropDown( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnEndDrag( NMHEADER* pNMHEADER )
    {}

    void HeaderControlItem::DoOnEndFilterEdit( NMHEADER* pNMHEADER )
    {}

    void HeaderControlItem::DoOnEndTrack( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK )
    {}
    void HeaderControlItem::DoOnFilterChange( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO )
    {}
    void HeaderControlItem::DoOnItemChanged( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemChanging( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemClicked( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemDoubleClicked( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemKeyDown( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemStateIconClicked( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnTrack( NMHEADER* pNMHEADER )
    {}
    void HeaderControlItem::DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW )
    {}
    void HeaderControlItem::DoOnRightClicked( const Point& mousePosition )
    {}


    void HeaderControlItem::InsertHDITEM( )
    {
        if ( IsHandleCreated( ) )
        {
            HWND hWnd = GetControlHandle( );
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast< size_t >( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            HDITEMW hditem = { 0, };
            this->AssignTo( hditem );
            if ( Header_InsertItem( hWnd, static_cast< int >( index ), &hditem ) == -1 )
            {
                auto* control = GetControl( );
                if ( !control->IsHandleCreated( ) || control->GetHandle( ) != hWnd )
                {
                    return;
                }
                ThrowLastOSError( );
            }
        }
    }
    void HeaderControlItem::UpdateHDITEM( )
    {
        if ( IsHandleCreated( ) )
        {
            HWND hWnd = GetControlHandle( );
            int index = int( IndexOf( ) );
            HDITEMW hditem = { 0, };
            this->AssignTo( hditem );
            if ( Header_SetItem( hWnd, index, &hditem ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
    }
    void HeaderControlItem::DeleteHDITEM( )
    {
        auto index = IndexOf( );
        items_->RemoveAt( index );
    }

    // --------------------------------------------------------------------
    // HeaderControlItems
    // --------------------------------------------------------------------
    HeaderControlItems::HeaderControlItems( HeaderControl* theHeaderControl )
        : headerControl_( theHeaderControl ), focusedIndex_( npos )
    {

    }

    void HeaderControlItems::DoOnHandleCreated( )
    {
        std::vector<HeaderControlItem*> snapshot;
        snapshot.reserve( items_.size( ) );
        for ( auto& item : items_ )
        {
            snapshot.emplace_back( item.get( ) );
        }
        for ( auto* item : snapshot )
        {
            if ( !headerControl_->IsHandleCreated( ) )
            {
                break;
            }
            if ( item && IndexOf( item ) != npos )
            {
                item->InsertHDITEM( );
            }
        }
    }


    HeaderControlItems::size_type HeaderControlItems::Count( ) const
    {
        return items_.size( );
    }

    HeaderControlItems::size_type HeaderControlItems::IndexOf( const HeaderControlItem* theItem ) const
    {
        if ( theItem )
        {
            for ( size_type i = 0; i < items_.size( ); i++ )
            {
                auto item = items_.at( i ).get( );
                if ( item )
                {
                    if ( item == theItem )
                    {
                        return i;
                    }
                }
            }
        }
        return npos;
    }

    HeaderControlItems::size_type HeaderControlItems::IndexOf( const HeaderControlItem& theItem ) const
    {
        return IndexOf( &theItem );
    }

    const HeaderControlItem* HeaderControlItems::FocusedItem( ) const
    {
        if ( focusedIndex_ < items_.size( ) )
        {
            return items_.at( focusedIndex_ ).get( );
        }
        return nullptr;
    }

    HeaderControlItem* HeaderControlItems::FocusedItem( )
    {
        if ( focusedIndex_ < items_.size( ) )
        {
            return items_.at( focusedIndex_ ).get( );
        }
        return nullptr;
    }

    HeaderControlItems::size_type HeaderControlItems::FocusedIndex( ) const
    {
        return focusedIndex_;
    }


    const HeaderControlItem* HeaderControlItems::Add( const WideString& headerText )
    {
        auto newItem = std::make_unique<HeaderControlItem>( this, headerText );
        auto result = newItem.get( );
        items_.push_back( std::move( newItem ) );
        ++revision_;
        try
        {
            result->InsertHDITEM( );
        }
        catch ( ... )
        {
            if ( auto index = IndexOf( result ); index != npos )
            {
                items_.erase( items_.begin( ) + index );
                if ( focusedIndex_ == index )
                {
                    focusedIndex_ = npos;
                }
                else if ( focusedIndex_ != npos && focusedIndex_ > index )
                {
                    --focusedIndex_;
                }
                ++revision_;
            }
            throw;
        }
        return result;
    }
    const HeaderControlItem* HeaderControlItems::Add( const WideString& headerText, HorizontalAlignment alignment )
    {
        auto newItem = std::make_unique<HeaderControlItem>( this, headerText );
        auto result = newItem.get( );
        result->format_ |= HeaderControlItemFormat( int( alignment ) );
        items_.push_back( std::move( newItem ) );
        ++revision_;
        try
        {
            result->InsertHDITEM( );
        }
        catch ( ... )
        {
            if ( auto index = IndexOf( result ); index != npos )
            {
                items_.erase( items_.begin( ) + index );
                if ( focusedIndex_ == index ) 
                {
                    focusedIndex_ = npos;
                }
                else if ( focusedIndex_ != npos && focusedIndex_ > index ) 
                {
                    --focusedIndex_;
                }
                ++revision_;
            }
            throw;
        }
        return result;
    }

    HeaderControlItems& HeaderControlItems::RemoveAt( size_type index )
    {
        if ( index < items_.size( ) )
        {
            items_.erase( items_.begin( ) + index );
            if ( focusedIndex_ == index )
            {
                focusedIndex_ = npos;
            }
            else if ( focusedIndex_ != npos && focusedIndex_ > index )
            {
                --focusedIndex_;
            }
            ++revision_;
            if ( headerControl_->IsHandleCreated( ) )
            {
                HWND hWnd = headerControl_->GetHandle( );
                if ( Header_DeleteItem( hWnd, int( index ) ) == FALSE )
                {
                    ThrowLastOSError( );
                }
            }
        }
        return *this;
    }



    // --------------------------------------------------------------------
    // HeaderControl
    // --------------------------------------------------------------------
    class HeaderControlWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        HeaderControlWindowClass( const WindowClass& existingClass );
    };

    WideString HeaderControlWindowClass::windowClassName = WideString( L"CommonHeaderControlWindowClassName" );

    typedef SuperClassMessageDispatcher<HeaderControl> HeaderControlMessageDispatcher;
    WNDPROC HeaderControlMessageDispatcher::ControlProcedure;

    HeaderControlWindowClass::HeaderControlWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        HeaderControlMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = HeaderControlMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }


    HeaderControl::HeaderControl( )
        : Base( ),
        items_( new HeaderControlItems( this ) ),
        bitmapMargin_( DefaultBitmapMargin( ) )
    {

    }

    HeaderControl::~HeaderControl( )
    {
        delete items_;
    }

    WindowClass* HeaderControl::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( HeaderControlWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::header_class_name );
            auto newWindowClass = std::make_unique<HeaderControlWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD HeaderControl::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    const Windows::ImageList& HeaderControl::ImageList( ) const
    {
        return imageList_;
    }

    HeaderControl& HeaderControl::SetImageList( const Windows::ImageList& theImageList )
    {
        imageList_ = Windows::ImageList( theImageList.Value( ), false );
        if ( IsHandleCreated( ) )
        {
            if ( imageList_ )
            {
                Header_SetImageList( GetHandle( ), imageList_.Value( ) );
            }
            else
            {
                Header_SetImageList( GetHandle( ), nullptr );
            }
        }
        return *this;
    }

    const Windows::ImageList& HeaderControl::StateImageList( ) const
    {
        return stateImageList_;
    }
    HeaderControl& HeaderControl::SetStateImageList( const Windows::ImageList& theImageList )
    {
        stateImageList_ = Windows::ImageList( theImageList.Value( ), false );
        if ( IsHandleCreated( ) )
        {
            if ( stateImageList_ )
            {
                Header_SetStateImageList( GetHandle( ), stateImageList_.Value( ) );
            }
            else
            {
                Header_SetStateImageList( GetHandle( ), nullptr );
            }
        }
        return *this;
    }




    Rectangle HeaderControl::GetItemRectangle( size_t theIndex ) const
    {
        Rectangle result;
        if ( SendMessage( HDM_GETITEMRECT, WPARAM( theIndex ), LPARAM( &result ) ) == 0 )
        {
            ThrowLastOSError( );
        }
        return result;
    }
    Rectangle HeaderControl::GetItemRectangle( const HeaderControlItem* theItem ) const
    {
        if ( theItem == nullptr )
        {
            ThrowArgumentNull( L"theItem" );
        }
        auto index = items_->IndexOf( theItem );
        if ( index == HeaderControlItems::npos )
        {
            ThrowArgumentNull( L"theItem is not an HeaderControlItem belonging to this HeaderControl" );
        }
        return GetItemRectangle( index );
    }
    Rectangle HeaderControl::GetItemRectangle( const HeaderControlItem& theItem ) const
    {
        auto index = items_->IndexOf( theItem );
        if ( index == HeaderControlItems::npos )
        {
            ThrowArgumentNull( L"theItem is not an HeaderControlItem belonging to this HeaderControl" );
        }
        return GetItemRectangle( index );
    }

    int HeaderControl::DefaultBitmapMargin( )
    {
        return Environment::SystemMetrics::EdgeBorderWidth( ) * 3;
    }


    HeaderControl& HeaderControl::SetBitmapMargin( int theMargin )
    {
        bitmapMargin_ = theMargin;
        if ( IsHandleCreated( ) )
        {
            SendMessage( HDM_SETBITMAPMARGIN, theMargin );
        }
        return *this;
    }


    void HeaderControl::DoOnHandleCreated( )
    {
        auto handle = GetHandle( );
        Header_SetImageList( handle, imageList_.Value( ) );
        Header_SetStateImageList( handle, stateImageList_.Value( ) );
        SendMessage( HDM_SETBITMAPMARGIN, bitmapMargin_ );
        items_->DoOnHandleCreated( );
        Base::DoOnHandleCreated( );
    }
    void HeaderControl::DoOnWindowSubClassed( )
    {}

    void HeaderControl::DoOnBeginDrag( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginDrag( pNMHEADER );
        OnBeginDrag( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnBeginFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginFilterEdit( pNMHEADER );
        OnBeginFilterEdit( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnBeginTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginTrack( pNMHEADER );
        OnBeginTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnDividerDoubleClick( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnDividerDoubleClick( pNMHEADER );
        OnDividerDoubleClick( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnDropDown( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnDropDown( pNMHEADER );
        OnDropDown( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnEndDrag( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndDrag( pNMHEADER );
        OnEndDrag( this, pNMHEADER, item );
    }

    void HeaderControl::DoOnEndFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndFilterEdit( pNMHEADER );
        OnEndFilterEdit( this, pNMHEADER, item );
    }

    void HeaderControl::DoOnEndTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndTrack( pNMHEADER );
        OnEndTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK, HeaderControlItem& item )
    {
        item.DoOnFilterButtonClicked( pNMHDFILTERBTNCLICK );
        OnFilterButtonClicked( this, pNMHDFILTERBTNCLICK, item );
    }
    void HeaderControl::DoOnFilterChange( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnFilterChange( pNMHEADER );
        OnFilterChange( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO, HeaderControlItem& item )
    {
        item.DoOnGetDispInfo( pNMHDDISPINFO );
        OnGetDispInfo( this, pNMHDDISPINFO, item );
    }
    void HeaderControl::DoOnItemChanged( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemChanged( pNMHEADER );
        OnItemChanged( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemChanging( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemChanging( pNMHEADER );
        OnItemChanging( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemClicked( pNMHEADER );
        OnItemClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemDoubleClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemDoubleClicked( pNMHEADER );
        OnItemDoubleClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemKeyDown( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemKeyDown( pNMHEADER );
        OnItemKeyDown( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemStateIconClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemStateIconClicked( pNMHEADER );
        OnItemStateIconClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemOverflowButtonClicked( pNMHEADER );
        OnItemOverflowButtonClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnTrack( pNMHEADER );
        OnTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW )
    {
        OnCustomDraw( this, pNMCUSTOMDRAW );
    }
    void HeaderControl::DoOnRightClicked( const Point& mousePosition )
    {
        OnRightClicked( this, mousePosition );
    }
    void HeaderControl::DoOnCaptureReleased( const Point& mousePosition )
    {
        OnCaptureReleased( this, mousePosition );
    }


    void HeaderControl::DoOnNotify( Message& message )
    {
        const auto revision = items_->revision_;
        Base::DoOnNotify( message );
        if ( message.handled || message.message != REFLECTED_WM_NOTIFY ||
            !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        if ( items_->revision_ == revision )
        {
            NMHDR* pNMHDR = ( NMHDR* )message.lParam;
            if ( pNMHDR )
            {
                std::optional<int> itemIndex;
                switch ( pNMHDR->code )
                {
                    case HDN_FILTERBTNCLICK:
                        itemIndex = reinterpret_cast< NMHDFILTERBTNCLICK* >( pNMHDR )->iItem;
                        break;
                    case HDN_GETDISPINFO:
                        itemIndex = reinterpret_cast< NMHDDISPINFO* >( pNMHDR )->iItem;
                        break;
                    case HDN_BEGINDRAG:
                    case HDN_BEGINFILTEREDIT:
                    case HDN_BEGINTRACK:
                    case HDN_DIVIDERDBLCLICK:
                    case HDN_DROPDOWN:
                    case HDN_ENDDRAG:
                    case HDN_ENDFILTEREDIT:
                    case HDN_ENDTRACK:
                    case HDN_FILTERCHANGE:
                    case HDN_ITEMCHANGED:
                    case HDN_ITEMCHANGING:
                    case HDN_ITEMCLICK:
                    case HDN_ITEMDBLCLICK:
                    case HDN_ITEMKEYDOWN:
                    case HDN_ITEMSTATEICONCLICK:
                    case HDN_OVERFLOWCLICK:
                    case HDN_TRACK:
                        itemIndex = reinterpret_cast< NMHEADER* >( pNMHDR )->iItem;
                        break;
                }
                if ( itemIndex && ( *itemIndex < 0 ||
                    static_cast< size_t >( *itemIndex ) >= items_->items_.size( ) ) )
                {
                    return;
                }
                switch ( pNMHDR->code )
                {
                    case HDN_BEGINDRAG:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINTRACK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DIVIDERDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDividerDoubleClick( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DROPDOWN:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDropDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDDRAG:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDTRACK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_FILTERBTNCLICK:
                    {
                        NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK = ( NMHDFILTERBTNCLICK* )pNMHDR;
                        auto item = items_->items_.at( pNMHDFILTERBTNCLICK->iItem ).get( );
                        this->DoOnFilterButtonClicked( pNMHDFILTERBTNCLICK, *item );
                    }
                    break;
                    case HDN_FILTERCHANGE:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnFilterChange( pNMHEADER, *item );
                    }
                    break;
                    case HDN_GETDISPINFO:
                    {
                        NMHDDISPINFO* pNMHDDISPINFO = ( NMHDDISPINFO* )pNMHDR;
                        auto item = items_->items_.at( pNMHDDISPINFO->iItem ).get( );
                        this->DoOnGetDispInfo( pNMHDDISPINFO, *item );
                    }
                    break;
                    case HDN_ITEMCHANGED:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanged( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCHANGING:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanging( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCLICK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemDoubleClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMKEYDOWN:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemKeyDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMSTATEICONCLICK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemStateIconClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_OVERFLOWCLICK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemOverflowButtonClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_TRACK:
                    {
                        NMHEADER* pNMHEADER = ( NMHEADER* )pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnTrack( pNMHEADER, *item );
                    }
                    break;
                    case NM_CUSTOMDRAW:
                    {
                        NMCUSTOMDRAW* pNMCUSTOMDRAW = ( NMCUSTOMDRAW* )pNMHDR;
                        this->DoOnCustomDraw( pNMCUSTOMDRAW );
                    }
                    break;
                    case NM_RCLICK:
                    {
                        Point pt( message.pt );
                        this->DoOnRightClicked( pt );
                    }
                    break;
                    case NM_RELEASEDCAPTURE:
                    {
                        Point pt( message.pt );
                        this->DoOnCaptureReleased( pt );
                    }
                    break;
                };
            }
        }
    }

}