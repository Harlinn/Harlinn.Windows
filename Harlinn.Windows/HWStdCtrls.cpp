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
#include <HCCLib.h>
#include <richedit.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <limits>
#include <stdexcept>
#include <vector>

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
    {
    }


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
        if ( text_ == theText ) return *this;
        auto lastApplied = text_;
        text_ = theText;
        ++textUpdateState_->revision;
        if ( !IsHandleCreated( ) || textUpdateState_->updating ) return *this;

        struct UpdateGuard
        {
            std::weak_ptr<TextUpdateState> state;
            ~UpdateGuard( )
            {
                if ( auto current = state.lock( ) ) current->updating = false;
            }
        };
        textUpdateState_->updating = true;
        UpdateGuard guard{ textUpdateState_ };
        auto* control = GetControl( );
        auto handle = GetControlHandle( );
        for ( ;; )
        {
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast<size_t>( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            auto revision = textUpdateState_->revision;
            auto text = text_;
            HDITEMW item{ };
            item.mask = HDI_TEXT;
            item.pszText = text.data( );
            auto result = ::SendMessageW( handle, HDM_SETITEMW, static_cast<WPARAM>( index ),
                reinterpret_cast<LPARAM>( &item ) );
            auto state = guard.state.lock( );
            if ( !state ) throw std::runtime_error( "Header item was removed during text update" );
            if ( !control->IsHandleCreated( ) || control->GetHandle( ) != handle ) break;
            if ( !result )
            {
                text_ = std::move( lastApplied );
                ++state->revision;
                throw std::runtime_error( "Unable to set header item text" );
            }
            if ( state->revision == revision ) break;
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
            const auto length = static_cast<size_t>( item.cchTextMax );
            const auto end = std::find( item.pszText, item.pszText + length, L'\0' );
            assignedText.emplace( item.pszText, static_cast<size_t>( end - item.pszText ) );
        }
        if ( item.mask & HDI_BITMAP )
        {
            if ( item.hbm )
            {
                bitmap_ = BitmapHandle( item.hbm, false );
            }
            else
            {
                bitmap_.Close();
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
            item.pszText = (LPWSTR)text_.c_str( );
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
    {
    }
    void HeaderControlItem::DoOnBeginFilterEdit( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnBeginTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnDividerDoubleClick( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnDropDown( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnEndDrag( NMHEADER* pNMHEADER )
    {
    }

    void HeaderControlItem::DoOnEndFilterEdit( NMHEADER* pNMHEADER )
    {
    }

    void HeaderControlItem::DoOnEndTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK )
    {
    }
    void HeaderControlItem::DoOnFilterChange( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO )
    {
    }
    void HeaderControlItem::DoOnItemChanged( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemChanging( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemDoubleClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemKeyDown( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemStateIconClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW )
    {
    }
    void HeaderControlItem::DoOnRightClicked( const Point& mousePosition )
    {
    }


    void HeaderControlItem::InsertHDITEM( )
    {
        if ( IsHandleCreated( ) )
        {
            HWND hWnd = GetControlHandle( );
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast<size_t>( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            HDITEMW hditem = { 0, };
            this->AssignTo( hditem );
            if ( Header_InsertItem( hWnd, static_cast<int>( index ), &hditem ) == -1 )
            {
                auto* control = GetControl( );
                if ( !control->IsHandleCreated( ) || control->GetHandle( ) != hWnd ) return;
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
        for ( auto& item : items_ ) snapshot.emplace_back( item.get( ) );
        for ( auto* item : snapshot )
        {
            if ( !headerControl_->IsHandleCreated( ) ) break;
            if ( item && IndexOf( item ) != npos ) item->InsertHDITEM( );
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
                auto item = items_.at( i ).get();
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
            return items_.at( focusedIndex_ ).get();
        }
        return nullptr;
    }

    HeaderControlItem* HeaderControlItems::FocusedItem( )
    {
        if ( focusedIndex_ < items_.size( ) )
        {
            return items_.at( focusedIndex_ ).get();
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
                if ( focusedIndex_ == index ) focusedIndex_ = npos;
                else if ( focusedIndex_ != npos && focusedIndex_ > index ) --focusedIndex_;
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
                if ( focusedIndex_ == index ) focusedIndex_ = npos;
                else if ( focusedIndex_ != npos && focusedIndex_ > index ) --focusedIndex_;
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
        imageList_ = Windows::ImageList(theImageList.Value(),false);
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
        stateImageList_ = Windows::ImageList(theImageList.Value(), false);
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
    {
    }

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
             !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( items_->revision_ == revision )
        {
            NMHDR* pNMHDR = (NMHDR*)message.lParam;
            if ( pNMHDR )
            {
                std::optional<int> itemIndex;
                switch ( pNMHDR->code )
                {
                    case HDN_FILTERBTNCLICK:
                        itemIndex = reinterpret_cast<NMHDFILTERBTNCLICK*>( pNMHDR )->iItem;
                        break;
                    case HDN_GETDISPINFO:
                        itemIndex = reinterpret_cast<NMHDDISPINFO*>( pNMHDR )->iItem;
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
                        itemIndex = reinterpret_cast<NMHEADER*>( pNMHDR )->iItem;
                        break;
                }
                if ( itemIndex && ( *itemIndex < 0 ||
                     static_cast<size_t>( *itemIndex ) >= items_->items_.size( ) ) )
                {
                    return;
                }
                switch ( pNMHDR->code )
                {
                    case HDN_BEGINDRAG:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get();
                        this->DoOnBeginDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINTRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DIVIDERDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDividerDoubleClick( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DROPDOWN:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDropDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDDRAG:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDTRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_FILTERBTNCLICK:
                    {
                        NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK = (NMHDFILTERBTNCLICK*)pNMHDR;
                        auto item = items_->items_.at( pNMHDFILTERBTNCLICK->iItem ).get( );
                        this->DoOnFilterButtonClicked( pNMHDFILTERBTNCLICK, *item );
                    }
                    break;
                    case HDN_FILTERCHANGE:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnFilterChange( pNMHEADER, *item );
                    }
                    break;
                    case HDN_GETDISPINFO:
                    {
                        NMHDDISPINFO* pNMHDDISPINFO = (NMHDDISPINFO*)pNMHDR;
                        auto item = items_->items_.at( pNMHDDISPINFO->iItem ).get( );
                        this->DoOnGetDispInfo( pNMHDDISPINFO, *item );
                    }
                    break;
                    case HDN_ITEMCHANGED:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanged( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCHANGING:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanging( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemDoubleClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMKEYDOWN:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemKeyDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMSTATEICONCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemStateIconClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_OVERFLOWCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemOverflowButtonClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_TRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnTrack( pNMHEADER, *item );
                    }
                    break;
                    case NM_CUSTOMDRAW:
                    {
                        NMCUSTOMDRAW* pNMCUSTOMDRAW = (NMCUSTOMDRAW*)pNMHDR;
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
        return ( Base::GetStyle( ) & ~LVS_TYPEMASK ) | static_cast<DWORD>( viewMode_ );
    }

    ListViewMode ListView::ViewMode( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return viewMode_;
        }
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        return static_cast<ListViewMode>( style & LVS_TYPEMASK );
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
            auto newStyle = ( style & ~static_cast<LONG_PTR>( LVS_TYPEMASK ) ) |
                static_cast<LONG_PTR>( mode );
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
        if ( !IsHandleCreated( ) ) return static_cast<int>( columns_.size( ) );
        auto header = reinterpret_cast<HWND>( SendMessage( LVM_GETHEADER ) );
        if ( !header )
        {
            LVCOLUMNW column{ };
            column.mask = LVCF_WIDTH;
            int count = 0;
            while ( SendMessage( LVM_GETCOLUMNW, count, reinterpret_cast<LPARAM>( &column ) ) )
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
        if ( count < 0 || count > ( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view column count" );
        }
        return static_cast<int>( count );
    }

    WideString ListView::ColumnText( int index ) const
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( !IsHandleCreated( ) ) return columns_[static_cast<size_t>( index )].text;
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVCOLUMNW column{ };
            column.mask = LVCF_TEXT;
            column.pszText = buffer.data( );
            column.cchTextMax = static_cast<int>( capacity );
            if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
            {
                throw std::runtime_error( "Unable to read list view column text" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) )
            {
                throw std::runtime_error( "List view column text was not terminated" );
            }
            auto length = static_cast<size_t>( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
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
        if ( !IsHandleCreated( ) ) return columns_[static_cast<size_t>( index )].width;
        LVCOLUMNW column{ };
        column.mask = LVCF_WIDTH;
        if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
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
        LVCOLUMNW column{ };
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = const_cast<wchar_t*>( text.c_str( ) );
        column.cx = width;
        auto result = SendMessage( LVM_INSERTCOLUMNW, count, reinterpret_cast<LPARAM>( &column ) );
        if ( result < 0 ) throw std::runtime_error( "Unable to add list view column" );
        if ( count > 0 )
        {
            for ( int index = 0, itemCount = ItemCount( ); index < itemCount; ++index )
            {
                SetSubItemText( index, count, L"" );
            }
        }
        return static_cast<int>( result );
    }

    void ListView::SetColumnWidth( int index, int width )
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( width < 0 ) throw std::invalid_argument( "Invalid list view column width" );
        if ( IsHandleCreated( ) )
        {
            LVCOLUMNW column{ };
            column.mask = LVCF_WIDTH;
            column.cx = width;
            if ( !SendMessage( LVM_SETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
            {
                throw std::runtime_error( "Unable to set list view column width" );
            }
        }
        else
        {
            columns_[static_cast<size_t>( index )].width = width;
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
            items.reserve( static_cast<size_t>( itemCount ) );
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                Item item{ ItemText( itemIndex ), { } };
                for ( int column = 1; column < columnCount; ++column )
                {
                    if ( column != index ) item.subitems.push_back( ReadItemText( itemIndex, column ) );
                }
                if ( index == 0 && !item.subitems.empty( ) ) item.subitems.pop_back( );
                items.push_back( std::move( item ) );
            }
            if ( !SendMessage( LVM_DELETECOLUMN, index ) )
            {
                throw std::runtime_error( "Unable to remove list view column" );
            }
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                const auto& item = items[static_cast<size_t>( itemIndex )];
                SetItemText( itemIndex, item.text );
                for ( size_t subitem = 0; subitem < item.subitems.size( ); ++subitem )
                {
                    SetSubItemText( itemIndex, static_cast<int>( subitem + 1 ), item.subitems[subitem] );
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
                else if ( static_cast<size_t>( index ) <= item.subitems.size( ) )
                {
                    item.subitems.erase( item.subitems.begin( ) + index - 1 );
                }
            }
        }
    }

    int ListView::ItemCount( ) const
    {
        if ( !IsHandleCreated( ) ) return static_cast<int>( items_.size( ) );
        auto count = SendMessage( LVM_GETITEMCOUNT );
        if ( count < 0 || count > ( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view item count" );
        }
        return static_cast<int>( count );
    }

    WideString ListView::ItemText( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( !IsHandleCreated( ) ) return items_[static_cast<size_t>( index )].text;
        return ReadItemText( index, 0 );
    }

    WideString ListView::ReadItemText( int index, int subitem ) const
    {
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVITEMW item{ };
            item.iSubItem = subitem;
            item.pszText = buffer.data( );
            item.cchTextMax = static_cast<int>( capacity );
            auto length = SendMessage( LVM_GETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) );
            if ( length < 0 || static_cast<size_t>( length ) >= capacity )
            {
                throw std::runtime_error( "Unable to read list view item text" );
            }
            if ( static_cast<size_t>( length ) < capacity - 1 )
            {
                return WideString( buffer.data( ), static_cast<size_t>( length ) );
            }
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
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
            LVITEMW item{ };
            item.iSubItem = 0;
            item.pszText = const_cast<wchar_t*>( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view item text" );
            }
        }
        else
        {
            items_[static_cast<size_t>( index )].text = text;
        }
    }

    WideString ListView::SubItemText( int index, int columnIndex ) const
    {
        if ( index < 0 || index >= ItemCount( ) || columnIndex <= 0 || columnIndex >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view item or subitem index" );
        }
        if ( IsHandleCreated( ) ) return ReadItemText( index, columnIndex );
        const auto& subitems = items_[static_cast<size_t>( index )].subitems;
        auto offset = static_cast<size_t>( columnIndex - 1 );
        return offset < subitems.size( ) ? subitems[offset] : WideString( );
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
            LVITEMW item{ };
            item.iSubItem = columnIndex;
            item.pszText = const_cast<wchar_t*>( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view subitem text" );
            }
        }
        else
        {
            auto& subitems = items_[static_cast<size_t>( index )].subitems;
            auto offset = static_cast<size_t>( columnIndex - 1 );
            if ( offset >= subitems.size( ) ) subitems.resize( offset + 1 );
            subitems[offset] = text;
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
            items_.push_back( Item{ text, { } } );
            return count;
        }
        LVITEMW item{ };
        item.mask = LVIF_TEXT;
        item.iItem = count;
        item.pszText = const_cast<wchar_t*>( text.c_str( ) );
        auto result = SendMessage( LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
        if ( result < 0 ) throw std::runtime_error( "Unable to add list view item" );
        return static_cast<int>( result );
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
            for ( ; it != selectedIndices_.end( ); ++it ) --*it;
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
        while ( ( index = static_cast<int>( SendMessage( LVM_GETNEXTITEM,
            static_cast<WPARAM>( index ), LVNI_SELECTED ) ) ) >= 0 )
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
            LVITEMW item{ };
            item.stateMask = LVIS_SELECTED;
            item.state = selected ? LVIS_SELECTED : 0;
            if ( !SendMessage( LVM_SETITEMSTATE, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to change list view selection" );
            }
            if ( !IsHandleCreated( ) || GetHandle( ) != handle ) return;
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
            items.reserve( static_cast<size_t>( count ) );
            for ( int index = 0; index < count; ++index )
            {
                Item item{ ItemText( index ), { } };
                for ( int column = 1; column < columnCount; ++column )
                {
                    item.subitems.push_back( ReadItemText( index, column ) );
                }
                items.push_back( std::move( item ) );
            }
            auto selected = SelectedIndices( );
            std::vector<Column> columns;
            columns.reserve( static_cast<size_t>( columnCount ) );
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
                SetSubItemText( index, static_cast<int>( column + 1 ), item.subitems[column] );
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
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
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
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == LVN_ITEMCHANGED )
            {
                auto* change = reinterpret_cast<NMLISTVIEW*>( header );
                if ( ( change->uChanged & LVIF_STATE ) &&
                     ( ( change->uOldState ^ change->uNewState ) & LVIS_SELECTED ) )
                {
                    NotifySelectionChanged( );
                }
            }
        }
    }

    // --------------------------------------------------------------------
    // MonthCalendar
    // --------------------------------------------------------------------
    class MonthCalendarWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        MonthCalendarWindowClass( const WindowClass& existingClass );
    };

    WideString MonthCalendarWindowClass::windowClassName = WideString( L"CommonMonthCalendarWindowClassName" );

    typedef SuperClassMessageDispatcher<MonthCalendar> MonthCalendarMessageDispatcher;
    WNDPROC MonthCalendarMessageDispatcher::ControlProcedure;

    MonthCalendarWindowClass::MonthCalendarWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        MonthCalendarMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = MonthCalendarMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    MonthCalendar::MonthCalendar( )
        : Base( )
    {
        SYSTEMTIME now{ };
        ::GetLocalTime( &now );
        now.wHour = now.wMinute = now.wSecond = now.wMilliseconds = 0;
        selectionStart_ = Harlinn::Common::Core::DateTime(
            Harlinn::Common::Core::DateTime::SystemTimeToTicks( now ) );
        selectionEnd_ = notifiedStart_ = notifiedEnd_ = selectionStart_;
    }

    WindowClass* MonthCalendar::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( MonthCalendarWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::monthcal_class_name );
            auto newWindowClass = std::make_unique<MonthCalendarWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD MonthCalendar::GetStyle( ) const
    {
        return Base::GetStyle( ) | MCS_MULTISELECT;
    }

    void MonthCalendar::CaptureSelection( )
    {
        if ( IsHandleCreated( ) )
        {
            SYSTEMTIME values[2]{ };
            if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
            {
                throw std::runtime_error( "Unable to read calendar selection" );
            }
            using Harlinn::Common::Core::DateTime;
            selectionStart_ = DateTime( DateTime::SystemTimeToTicks( values[0] ) ).Date( );
            selectionEnd_ = DateTime( DateTime::SystemTimeToTicks( values[1] ) ).Date( );
            maxSelectionCount_ = MaxSelectionCount( );
        }
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionStart( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionStart_;
        SYSTEMTIME values[2]{ };
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[0] ) ).Date( );
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionEnd( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionEnd_;
        SYSTEMTIME values[2]{ };
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[1] ) ).Date( );
    }

    int MonthCalendar::MaxSelectionCount( ) const
    {
        if ( !IsHandleCreated( ) ) return maxSelectionCount_;
        auto count = SendMessage( MCM_GETMAXSELCOUNT );
        if ( count <= 0 ) throw std::runtime_error( "Unable to read calendar selection limit" );
        return static_cast<int>( count );
    }

    void MonthCalendar::NotifySelectionChanged( )
    {
        CaptureSelection( );
        if ( notifiedStart_.Ticks( ) != selectionStart_.Ticks( ) ||
             notifiedEnd_.Ticks( ) != selectionEnd_.Ticks( ) )
        {
            notifiedStart_ = selectionStart_;
            notifiedEnd_ = selectionEnd_;
            OnSelectionChanged( this );
        }
    }

    void MonthCalendar::SetSelectionRange( Harlinn::Common::Core::DateTime start,
        Harlinn::Common::Core::DateTime end )
    {
        using Harlinn::Common::Core::DateTime;
        auto minimum = DateTime( 1753, 1, 1 ).Ticks( );
        auto maximum = DateTime( 9998, 12, 31 ).Ticks( );
        if ( start.Ticks( ) < minimum || start.Ticks( ) > maximum ||
             end.Ticks( ) < minimum || end.Ticks( ) > maximum )
        {
            throw std::out_of_range( "Calendar date is outside the supported range" );
        }
        if ( start.Ticks( ) % DateTime::TicksPerDay || end.Ticks( ) % DateTime::TicksPerDay ||
             start.Ticks( ) > end.Ticks( ) )
        {
            throw std::invalid_argument( "Calendar selection must be an ordered range of dates" );
        }
        if ( ( end.Ticks( ) - start.Ticks( ) ) / DateTime::TicksPerDay + 1 > MaxSelectionCount( ) )
        {
            throw std::out_of_range( "Calendar selection exceeds the maximum count" );
        }
        notifiedStart_ = SelectionStart( );
        notifiedEnd_ = SelectionEnd( );
        if ( IsHandleCreated( ) )
        {
            SYSTEMTIME values[2]{ };
            start.AssingTo( values[0] );
            end.AssingTo( values[1] );
            if ( !SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
            {
                throw std::runtime_error( "Unable to set calendar selection" );
            }
        }
        else
        {
            selectionStart_ = start;
            selectionEnd_ = end;
        }
        NotifySelectionChanged( );
    }

    void MonthCalendar::SetMaxSelectionCount( int value )
    {
        using Harlinn::Common::Core::DateTime;
        if ( value <= 0 || ( SelectionEnd( ).Ticks( ) - SelectionStart( ).Ticks( ) ) /
            DateTime::TicksPerDay + 1 > value )
        {
            throw std::out_of_range( "Invalid calendar maximum selection count" );
        }
        if ( IsHandleCreated( ) && !SendMessage( MCM_SETMAXSELCOUNT, value ) )
        {
            throw std::runtime_error( "Unable to set calendar selection limit" );
        }
        maxSelectionCount_ = value;
    }

    void MonthCalendar::DoOnHandleCreated( )
    {
        SYSTEMTIME values[2]{ };
        selectionStart_.AssingTo( values[0] );
        selectionEnd_.AssingTo( values[1] );
        restoringSelection_ = true;
        auto maxSet = SendMessage( MCM_SETMAXSELCOUNT, maxSelectionCount_ );
        auto selectionSet = maxSet && SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) );
        restoringSelection_ = false;
        if ( !selectionSet ) throw std::runtime_error( "Unable to restore calendar selection" );
        notifiedStart_ = selectionStart_;
        notifiedEnd_ = selectionEnd_;
        Base::DoOnHandleCreated( );
    }

    void MonthCalendar::DoOnWindowSubClassed( )
    {
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        if ( !( style & MCS_MULTISELECT ) )
        {
            throw std::logic_error( "Calendar must support range selection" );
        }
        Base::DoOnWindowSubClassed( );
        CaptureSelection( );
        notifiedStart_ = selectionStart_;
        notifiedEnd_ = selectionEnd_;
    }

    void MonthCalendar::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureSelection( );
    }

    void MonthCalendar::DoOnDestroy( Message& message )
    {
        CaptureSelection( );
        Base::DoOnDestroy( message );
    }

    void MonthCalendar::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY && !restoringSelection_ )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == MCN_SELCHANGE ) NotifySelectionChanged( );
        }
    }

    // --------------------------------------------------------------------
    // TreeEditBase
    // --------------------------------------------------------------------
    TreeEditBase::TreeEditBase( )
        : Base( )
    {

    }


    // --------------------------------------------------------------------
    // EditBase
    // --------------------------------------------------------------------
    EditBase::EditBase( )
        : Base( )
    {

    }



    // --------------------------------------------------------------------
    // TextEditBase
    // --------------------------------------------------------------------
    TextEditBase::TextEditBase( )
        : Base( )
    {
    }

    // --------------------------------------------------------------------
    // TextEdit
    // --------------------------------------------------------------------
    class TextEditWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        TextEditWindowClass( const WindowClass& existingClass );
    };

    WideString TextEditWindowClass::windowClassName = WideString( L"CommonTextEditWindowClassName" );

    typedef SuperClassMessageDispatcher<TextEdit> TextEditMessageDispatcher;
    WNDPROC TextEditMessageDispatcher::ControlProcedure;

    TextEditWindowClass::TextEditWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        TextEditMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = TextEditMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    TextEdit::TextEdit( TextEditStyles editStyle )
        : Base( ), editStyle_( editStyle )
    {

    }

    WindowClass* TextEdit::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( TextEditWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::edit_class_name );
            auto newWindowClass = std::make_unique<TextEditWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move(newWindowClass) );
        }
        return windowClass;
    }

    DWORD TextEdit::GetStyle( ) const
    {
        return Base::GetStyle( ) | static_cast<UInt32>( editStyle_ );
    }


    bool TextEdit::CanUndo( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_CANUNDO ) );
        return messageResult != 0;

    }

    TextEdit& TextEdit::Undo( )
    {
        SendMessage( EM_UNDO );
        return *this;
    }

    TextEdit& TextEdit::EmptyUndoBuffer( )
    {
        SendMessage( EM_EMPTYUNDOBUFFER );
        return *this;
    }
    TextEdit& TextEdit::FmtLines( bool addSoftLinebreaks )
    {
        SendMessage( EM_FMTLINES, addSoftLinebreaks ? TRUE : FALSE );
        return *this;
    }
    WideString TextEdit::CueBannerText( ) const
    {
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            if ( !SendMessage( EM_GETCUEBANNER, reinterpret_cast<WPARAM>( buffer.data( ) ),
                static_cast<LPARAM>( capacity ) ) )
            {
                throw std::runtime_error( "Unable to read edit control cue banner" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) ) throw std::runtime_error( "Cue banner was not terminated" );
            auto length = static_cast<size_t>( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "Cue banner is too long" );
            }
            capacity *= 2;
        }
    }

    TextEdit& TextEdit::SetCueBannerText( const WideString& theText, bool displayWhileFocused )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Cue banner contains an embedded null" );
        }
        return SetCueBannerText( theText.c_str( ), displayWhileFocused );
    }
    TextEdit& TextEdit::SetCueBannerText( const wchar_t* theText, bool displayWhileFocused )
    {
        auto text = theText ? theText : L"";
        if ( !SendMessage( EM_SETCUEBANNER, displayWhileFocused ? TRUE : FALSE,
            reinterpret_cast<LPARAM>( text ) ) )
        {
            throw std::runtime_error( "Unable to set edit control cue banner" );
        }
        return *this;
    }

    int TextEdit::GetFirstVisibleLine( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_GETFIRSTVISIBLELINE ) );
        return int( messageResult );
    }
    UINT TextEdit::TextLimit( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_GETLIMITTEXT ) );
        return UINT( messageResult );
    }
    TextEdit& TextEdit::SetTextLimit( UINT theValue )
    {
        SendMessage( UINT( EM_SETLIMITTEXT ), theValue );
        return *this;
    }


    int TextEdit::LineIndex( int theIndex ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_LINEINDEX ), WPARAM( theIndex ) );
        return int( messageResult );
    }

    int TextEdit::LineLength( int theIndex ) const
    {
        int lineIndex = LineIndex( theIndex );
        if ( lineIndex >= 0 )
        {
            LRESULT messageResult = SendMessage( UINT( EM_LINELENGTH ), WPARAM( lineIndex ) );
            return int( messageResult );
        }
        return -1;
    }
    WideString TextEdit::Line( int theIndex ) const
    {
        int lineIndex = LineIndex( theIndex );
        if ( lineIndex < 0 )
        {
            return WideString( );
        }
        int lineLength = static_cast<int>( SendMessage( EM_LINELENGTH, static_cast<WPARAM>( lineIndex ) ) );
        WideString text = Text( );
        auto start = static_cast<size_t>( lineIndex );
        auto length = static_cast<size_t>( lineLength );
        if ( start > text.size( ) || length > text.size( ) - start )
        {
            throw std::runtime_error( "Edit control text changed while retrieving a line" );
        }
        return WideString( text.data( ) + start, length );
    }
    int TextEdit::LineCount( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_GETLINECOUNT ) );
        return int( messageResult );
    }
    bool TextEdit::IsModified( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_GETMODIFY ) );
        return messageResult != 0;
    }

    wchar_t TextEdit::PasswordChar( ) const
    {
        LRESULT messageResult = SendMessage( UINT( EM_GETPASSWORDCHAR ) );
        return wchar_t( messageResult );
    }
    TextEdit& TextEdit::SetPasswordChar( wchar_t theValue )
    {
        SendMessage( UINT( EM_SETPASSWORDCHAR ), theValue );
        return *this;
    }

    Range TextEdit::Selection( ) const
    {
        DWORD start;
        DWORD end;
        SendMessage( UINT( EM_GETSEL ), WPARAM( &start ), LPARAM( &end ) );
        return Range( start, end );
    }
    TextEdit& TextEdit::SetSelection( const Range& selectionRange )
    {
        SendMessage( UINT( EM_SETSEL ), WPARAM( selectionRange.Start( ) ), LPARAM( selectionRange.End( ) ) );
        return *this;
    }

    TextEdit& TextEdit::SelectAll( )
    {
        SendMessage( EM_SETSEL, 0, static_cast<LPARAM>( -1 ) );
        return *this;
    }

    WideString TextEdit::SelectedText( ) const
    {
        auto selection = Selection( );
        auto text = Text( );
        auto start = static_cast<size_t>( selection.Start( ) );
        auto end = static_cast<size_t>( selection.End( ) );
        if ( start > text.size( ) || end > text.size( ) )
        {
            throw std::runtime_error( "Edit control text changed while retrieving the selection" );
        }
        return WideString( text.data( ) + start, end - start );
    }

    TextEdit& TextEdit::SetSelectedText( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Selected text contains an embedded null" );
        }
        SendMessage( EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>( text.c_str( ) ) );
        return *this;
    }

    void TextEdit::DoOnSetEnabled( bool theValue )
    {
        Edit_Enable( this->GetHandle( ), theValue );
    }

    TextEdit& TextEdit::ReplaceSelection( const WideString& theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Replacement text contains an embedded null" );
        }
        ReplaceSelection( theText.c_str( ) );
        return *this;
    }
    TextEdit& TextEdit::ReplaceSelection( const wchar_t* theText )
    {
        if ( theText && theText[0] )
        {
            SendMessage( UINT( EM_REPLACESEL ), FALSE, LPARAM( theText ) );
        }
        else
        {
            SendMessage( UINT( EM_REPLACESEL ), FALSE, LPARAM( L"" ) );
        }
        return *this;
    }
    TextEdit& TextEdit::Append( const WideString& theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Appended text contains an embedded null" );
        }
        Range currentSelection = Selection( );
        int endOfText = TextLength( );
        Range endSelection( endOfText, endOfText );
        SetSelection( endSelection );
        ReplaceSelection( theText );
        SetSelection( currentSelection );
        return *this;
    }


    TextEdit& TextEdit::Append( const wchar_t* theText )
    {
        if ( theText && theText[0] )
        {
            WideString s( theText );
            Append( s );
        }
        return *this;
    }



    // --------------------------------------------------------------------
    // TextBox
    // --------------------------------------------------------------------
    TextBox::TextBox( ) = default;

    DWORD TextBox::GetStyle( ) const
    {
        DWORD style = Base::GetStyle( ) | ES_AUTOHSCROLL;
        if ( multiline_ )
        {
            style |= ES_MULTILINE | ES_AUTOVSCROLL;
        }
        if ( readOnly_ )
        {
            style |= ES_READONLY;
        }
        return style;
    }

    void TextBox::HandleMessage( Message& message )
    {
        Base::HandleMessage( message );
        if ( message.message == EM_SETLIMITTEXT && !message.handled )
        {
            maxLength_ = static_cast<unsigned int>( message.wParam );
        }
    }

    void TextBox::DoOnHandleCreated( )
    {
        SendMessage( EM_SETLIMITTEXT, maxLength_ );
        Base::DoOnHandleCreated( );
    }

    void TextBox::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        multiline_ = ( style & ES_MULTILINE ) != 0;
        readOnly_ = ( style & ES_READONLY ) != 0;
        maxLength_ = static_cast<unsigned int>( SendMessage( EM_GETLIMITTEXT ) );
    }

    void TextBox::DoOnBeforeRecreatingHandle( )
    {
        Base::DoOnBeforeRecreatingHandle( );
        readOnly_ = ReadOnly( );
    }

    void TextBox::DoOnCommand( Message& message )
    {
        Base::DoOnCommand( message );
        if ( message.message == REFLECTED_WM_COMMAND && HIWORD( message.wParam ) == EN_CHANGE )
        {
            OnTextChanged( this );
        }
    }

    bool TextBox::Multiline( ) const
    {
        return multiline_;
    }

    void TextBox::SetMultiline( bool value )
    {
        if ( multiline_ != value )
        {
            if ( IsSubClassed( ) )
            {
                throw std::logic_error( "Cannot change multiline mode on a subclassed edit" );
            }
            struct ModeRollback
            {
                TextBox& control;
                bool& mode;
                bool previous;
                bool committed = false;
                ~ModeRollback( ) noexcept
                {
                    if ( !committed )
                    {
                        if ( control.IsHandleCreated( ) )
                        {
                            mode = ( ::GetWindowLongPtrW( control.GetHandle( ), GWL_STYLE ) & ES_MULTILINE ) != 0;
                        }
                        else
                        {
                            mode = previous;
                        }
                    }
                }
            } rollback{ *this, multiline_, multiline_ };
            multiline_ = value;
            RecreateHandle( );
            rollback.committed = true;
        }
    }

    bool TextBox::ReadOnly( ) const
    {
        if ( IsHandleCreated( ) )
        {
            return ( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) & ES_READONLY ) != 0;
        }
        return readOnly_;
    }

    void TextBox::SetReadOnly( bool value )
    {
        if ( IsHandleCreated( ) && !SendMessage( EM_SETREADONLY, value ? TRUE : FALSE ) )
        {
            throw std::runtime_error( "Unable to set edit control read-only state" );
        }
        readOnly_ = value;
    }

    unsigned int TextBox::MaxLength( ) const
    {
        return maxLength_;
    }

    void TextBox::SetMaxLength( unsigned int value )
    {
        maxLength_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( EM_SETLIMITTEXT, value );
        }
    }

    TextBox& TextBox::SetTextLimit( UINT value )
    {
        SetMaxLength( value );
        return *this;
    }

    // --------------------------------------------------------------------
    // MaskedTextBox
    // --------------------------------------------------------------------
    MaskedTextBox::Editor::Editor( MaskedTextBox& owner ) : owner_( owner )
    {
    }

    void MaskedTextBox::Editor::HandleMessage( Message& message )
    {
        TextBox::HandleMessage( message );
        if ( message.handled || owner_.destroying_ || !IsHandleCreated( ) ||
             GetHandle( ) != message.hwnd ) return;
        if ( message.message == WM_CHAR && message.wParam == VK_BACK )
        {
            message.handled = true;
            message.result = 0;
            if ( !ReadOnly( ) ) owner_.DeleteSelection( true );
        }
        else if ( message.message == WM_CHAR &&
            ( message.wParam == 1 || message.wParam == 3 || message.wParam == 22 || message.wParam == 24 ) )
        {
            message.handled = true;
            message.result = 0;
            if ( message.wParam == 1 ) SelectAll( );
            else if ( message.wParam == 3 ) ::SendMessageW( message.hwnd, WM_COPY, 0, 0 );
            else if ( message.wParam == 22 ) ::SendMessageW( message.hwnd, WM_PASTE, 0, 0 );
            else ::SendMessageW( message.hwnd, WM_CUT, 0, 0 );
        }
        else if ( message.message == WM_CHAR && message.wParam >= 32 )
        {
            message.handled = true;
            message.result = 0;
            if ( !ReadOnly( ) )
            {
                const wchar_t character = static_cast<wchar_t>( message.wParam );
                const auto selection = Selection( );
                size_t caret = selection.Start( );
                if ( message.wParam > ( std::numeric_limits<wchar_t>::max )( ) ||
                     !owner_.ReplaceInput( selection.Start( ), selection.End( ),
                        WideString( &character, 1 ), caret ) ) owner_.OnMaskInputRejected( &owner_ );
            }
        }
        else if ( message.message == WM_KEYDOWN && message.wParam == VK_DELETE )
        {
            message.handled = true;
            message.result = 0;
            if ( ( ::GetKeyState( VK_SHIFT ) & 0x8000 ) != 0 )
                ::SendMessageW( message.hwnd, WM_CUT, 0, 0 );
            else if ( !ReadOnly( ) ) owner_.DeleteSelection( false );
        }
        else if ( message.message == WM_KEYDOWN && message.wParam == VK_INSERT &&
                  ( ( ::GetKeyState( VK_CONTROL ) | ::GetKeyState( VK_SHIFT ) ) & 0x8000 ) != 0 )
        {
            message.handled = true;
            message.result = 0;
            const UINT command = ( ::GetKeyState( VK_CONTROL ) & 0x8000 ) ? WM_COPY : WM_PASTE;
            ::SendMessageW( message.hwnd, command, 0, 0 );
        }
        else if ( message.message == WM_PASTE )
        {
            message.handled = true;
            message.result = 0;
            if ( !ReadOnly( ) ) owner_.Paste( );
        }
        else if ( message.message == WM_CLEAR || message.message == WM_CUT )
        {
            message.handled = true;
            message.result = 0;
            if ( !ReadOnly( ) )
            {
                const auto selection = Selection( );
                if ( selection.Start( ) != selection.End( ) )
                {
                    if ( message.message == WM_CUT && !owner_.CopySelection( ) )
                        owner_.OnMaskInputRejected( &owner_ );
                    else if ( IsHandleCreated( ) && GetHandle( ) == message.hwnd )
                        owner_.DeleteSelection( false );
                }
            }
        }
        else if ( ( message.message == WM_CHAR && message.wParam == 26 ) ||
                  message.message == WM_UNDO || message.message == EM_UNDO || message.message == EM_CANUNDO ||
                  message.message == WM_IME_STARTCOMPOSITION || message.message == WM_IME_COMPOSITION ||
                  message.message == WM_IME_CHAR )
        {
            message.handled = true;
            message.result = 0;
        }
    }

    MaskedTextBox::MaskedTextBox( ) : editor_( *this )
    {
        SetSize( 120, 24 );
        editor_.SetParent( this );
    }

    MaskedTextBox::~MaskedTextBox( )
    {
        destroying_ = true;
    }

    void MaskedTextBox::SetMask( const WideString& mask )
    {
        if ( mask == mask_ ) return;
        if ( mask.size( ) > 32767 ) throw std::length_error( "Mask is too long" );
        std::vector<Position> positions;
        positions.reserve( mask.size( ) );
        CaseMode caseMode = CaseMode::Unchanged;
        for ( size_t i = 0; i < mask.size( ); ++i )
        {
            wchar_t character = mask[i];
            if ( character < L' ' ) throw std::invalid_argument( "Mask contains a control character" );
            if ( character == L'\\' )
            {
                if ( ++i == mask.size( ) || mask[i] < L' ' )
                    throw std::invalid_argument( "Invalid mask escape" );
                positions.push_back( Position{ 0, mask[i], 0 } );
            }
            else if ( character == L'>' ) caseMode = CaseMode::Upper;
            else if ( character == L'<' ) caseMode = CaseMode::Lower;
            else if ( character == L'|' ) caseMode = CaseMode::Unchanged;
            else if ( character == L'0' || character == L'9' || character == L'L' ||
                      character == L'?' || character == L'A' || character == L'a' ||
                      character == L'#' || character == L'&' || character == L'C' )
                positions.push_back( Position{ character, 0, 0, caseMode } );
            else positions.push_back( Position{ 0, character, 0 } );
        }
        const bool changed = std::any_of( positions_.begin( ), positions_.end( ),
            []( const Position& position ) { return position.kind && position.value; } );
        mask_ = mask;
        positions_ = std::move( positions );
        const auto revision = changed ? ++valueRevision_ : valueRevision_;
        ++selectionRevision_;
        RefreshEditor( );
        if ( changed && revision == valueRevision_ ) OnValueChanged( this );
    }

    WideString MaskedTextBox::DisplayText( ) const
    {
        return FormattedText( MaskFormat::IncludePromptAndLiterals );
    }

    WideString MaskedTextBox::FormattedText( MaskFormat format ) const
    {
        bool includePrompt = false;
        bool includeLiterals = false;
        switch ( format )
        {
            case MaskFormat::ExcludePromptAndLiterals: break;
            case MaskFormat::IncludePrompt: includePrompt = true; break;
            case MaskFormat::IncludeLiterals: includeLiterals = true; break;
            case MaskFormat::IncludePromptAndLiterals:
                includePrompt = true;
                includeLiterals = true;
                break;
            default: throw std::invalid_argument( "Invalid mask format" );
        }
        WideString result;
        result.reserve( positions_.size( ) );
        for ( const auto& position : positions_ )
        {
            if ( !position.kind )
            {
                if ( includeLiterals ) result.push_back( position.literal );
            }
            else if ( position.value ) result.push_back( position.value );
            else if ( includePrompt ) result.push_back( promptChar_ );
        }
        return result;
    }

    void MaskedTextBox::SetPromptChar( wchar_t value )
    {
        if ( value < L' ' || ( value >= 0x7f && value <= 0x9f ) ||
             ( value >= 0xd800 && value <= 0xdfff ) )
            throw std::invalid_argument( "Invalid mask prompt character" );
        if ( value == promptChar_ ) return;
        const auto handle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        const auto selection = handle ? editor_.Selection( ) : Range( );
        const auto selectionRevision = selectionRevision_;
        promptChar_ = value;
        RefreshEditor( );
        if ( selectionRevision == selectionRevision_ && handle && editor_.IsHandleCreated( ) &&
             editor_.GetHandle( ) == handle ) editor_.SetSelection( selection );
    }

    WideString MaskedTextBox::Value( ) const
    {
        return FormattedText( MaskFormat::ExcludePromptAndLiterals );
    }

    bool MaskedTextBox::MaskCompleted( ) const noexcept
    {
        for ( const auto& position : positions_ )
            if ( ( position.kind == L'0' || position.kind == L'L' || position.kind == L'A' ||
                   position.kind == L'&' ) && !position.value ) return false;
        return true;
    }

    bool MaskedTextBox::MaskFull( ) const noexcept
    {
        for ( const auto& position : positions_ )
            if ( position.kind && !position.value ) return false;
        return true;
    }

    void MaskedTextBox::RefreshEditor( )
    {
        const auto text = DisplayText( );
        if ( editor_.Text( ) != text && !editor_.SetText( text ) )
            throw std::runtime_error( "Unable to update masked editor text" );
    }

    bool MaskedTextBox::ReplaceInput( size_t start, size_t end, const WideString& text, size_t& caret )
    {
        auto positions = positions_;
        start = ( std::min )( start, positions.size( ) );
        end = ( std::min )( ( std::max )( end, start ), positions.size( ) );
        for ( size_t i = start; i < end; ++i )
            if ( positions[i].kind ) positions[i].value = 0;
        size_t index = start;
        for ( wchar_t character : text )
        {
            if ( !character ) return false;
            while ( index < positions.size( ) && !positions[index].kind )
            {
                if ( skipLiterals_ && positions[index].literal == character ) break;
                ++index;
            }
            if ( index == positions.size( ) ) return false;
            auto& position = positions[index];
            if ( !position.kind )
            {
                ++index;
                continue;
            }
            if ( ( resetOnPrompt_ && character == promptChar_ ) ||
                 ( resetOnSpace_ && character == L' ' ) )
            {
                position.value = 0;
                ++index;
                continue;
            }
            const bool digit = character >= L'0' && character <= L'9';
            const bool letter = ( character >= L'A' && character <= L'Z' ) ||
                ( character >= L'a' && character <= L'z' );
            const bool printable = character >= L' ' && !( character >= 0x7f && character <= 0x9f ) &&
                !( character >= 0xd800 && character <= 0xdfff );
            if ( ( ( position.kind == L'0' || position.kind == L'9' ) && !digit ) ||
                 ( ( position.kind == L'L' || position.kind == L'?' ) && !letter ) ||
                 ( ( position.kind == L'A' || position.kind == L'a' ) && !letter && !digit ) ||
                 ( position.kind == L'#' && !digit && character != L'+' && character != L'-' &&
                   character != L' ' ) ||
                 ( ( position.kind == L'&' || position.kind == L'C' ) && !printable ) )
                return false;
            if ( position.caseMode == CaseMode::Upper ) character = Harlinn::Common::Core::ToUpper( character );
            else if ( position.caseMode == CaseMode::Lower ) character = Harlinn::Common::Core::ToLower( character );
            position.value = character;
            ++index;
        }
        bool changed = false;
        for ( size_t i = 0; i < positions.size( ); ++i )
            if ( positions[i].value != positions_[i].value ) { changed = true; break; }
        positions_ = std::move( positions );
        const auto revision = changed ? ++valueRevision_ : valueRevision_;
        const auto selectionRevision = ++selectionRevision_;
        caret = index;
        auto handle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        RefreshEditor( );
        if ( selectionRevision == selectionRevision_ && handle && editor_.IsHandleCreated( ) &&
             editor_.GetHandle( ) == handle )
            editor_.SetSelection( Range( static_cast<UINT>( caret ), static_cast<UINT>( caret ) ) );
        if ( changed && revision == valueRevision_ ) OnValueChanged( this );
        return true;
    }

    bool MaskedTextBox::SetValue( const WideString& value )
    {
        size_t caret = 0;
        return ReplaceInput( 0, positions_.size( ), value, caret );
    }

    void MaskedTextBox::DeleteSelection( bool backspace )
    {
        auto selection = editor_.Selection( );
        size_t start = ( std::min )( static_cast<size_t>( selection.Start( ) ), positions_.size( ) );
        size_t end = ( std::min )( static_cast<size_t>( selection.End( ) ), positions_.size( ) );
        if ( start == end )
        {
            if ( backspace )
            {
                while ( start > 0 && !positions_[start - 1].kind ) --start;
                if ( start > 0 ) --start;
            }
            else
            {
                while ( end < positions_.size( ) && !positions_[end].kind ) ++end;
                if ( end < positions_.size( ) ) ++end;
            }
        }
        size_t caret = start;
        ReplaceInput( start, end, WideString( ), caret );
    }

    bool MaskedTextBox::CopySelection( )
    {
        const auto text = editor_.SelectedText( );
        auto memory = ::GlobalAlloc( GMEM_MOVEABLE, ( text.size( ) + 1 ) * sizeof( wchar_t ) );
        if ( !memory ) return false;
        struct MemoryGuard
        {
            HGLOBAL handle;
            ~MemoryGuard( ) { if ( handle ) ::GlobalFree( handle ); }
        } memoryGuard{ memory };
        auto* destination = static_cast<wchar_t*>( ::GlobalLock( memory ) );
        if ( !destination ) return false;
        MemCopy( destination, text.c_str( ), text.size( ) + 1 );
        ::GlobalUnlock( memory );
        if ( !::OpenClipboard( editor_.GetHandle( ) ) ) return false;
        struct ClipboardGuard { ~ClipboardGuard( ) { ::CloseClipboard( ); } } clipboardGuard;
        if ( !::EmptyClipboard( ) || !::SetClipboardData( CF_UNICODETEXT, memory ) ) return false;
        memoryGuard.handle = nullptr;
        return true;
    }

    void MaskedTextBox::Paste( )
    {
        std::optional<WideString> value;
        if ( ::OpenClipboard( editor_.GetHandle( ) ) )
        {
            struct ClipboardGuard { ~ClipboardGuard( ) { ::CloseClipboard( ); } } guard;
            auto data = ::GetClipboardData( CF_UNICODETEXT );
            if ( data )
            {
                const size_t count = ::GlobalSize( data ) / sizeof( wchar_t );
                auto* text = static_cast<const wchar_t*>( ::GlobalLock( data ) );
                if ( text )
                {
                    struct LockGuard { HGLOBAL handle; ~LockGuard( ) { ::GlobalUnlock( handle ); } } lock{ data };
                    const auto* end = std::find( text, text + count, L'\0' );
                    if ( end != text + count && static_cast<size_t>( end - text ) <= positions_.size( ) )
                        value.emplace( text, static_cast<size_t>( end - text ) );
                }
            }
        }
        if ( value )
        {
            auto selection = editor_.Selection( );
            size_t caret = selection.Start( );
            if ( ReplaceInput( selection.Start( ), selection.End( ), *value, caret ) ) return;
        }
        OnMaskInputRejected( this );
    }

    bool MaskedTextBox::ReadOnly( ) const { return editor_.ReadOnly( ); }
    void MaskedTextBox::SetReadOnly( bool value ) { editor_.SetReadOnly( value ); }
    HWND MaskedTextBox::FocusEditor( ) const { return editor_.SetFocus( ); }
    Range MaskedTextBox::Selection( ) const { return editor_.Selection( ); }
    void MaskedTextBox::SetSelection( const Range& selection )
    {
        ++selectionRevision_;
        editor_.SetSelection( selection );
    }
    bool MaskedTextBox::ReplaceSelection( const WideString& text )
    {
        const auto selection = editor_.Selection( );
        size_t caret = selection.Start( );
        return ReplaceInput( selection.Start( ), selection.End( ), text, caret );
    }

    bool MaskedTextBox::DoLayoutChildren( const RECT& clientBounds )
    {
        if ( !destroying_ ) MoveChildForLayout( editor_, 0, 0,
            ( std::max )( 0L, clientBounds.right - clientBounds.left ),
            ( std::max )( 0L, clientBounds.bottom - clientBounds.top ) );
        return true;
    }

    void MaskedTextBox::DoOnHandleCreated( )
    {
        RefreshEditor( );
        Base::DoOnHandleCreated( );
    }

    void MaskedTextBox::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing masked editors is not supported" );
    }

    // --------------------------------------------------------------------
    // NumericUpDown
    // --------------------------------------------------------------------
    NumericUpDown::Editor::Editor( NumericUpDown& owner ) : owner_( owner )
    {
    }

    void NumericUpDown::Editor::HandleMessage( Message& message )
    {
        TextBox::HandleMessage( message );
        if ( message.handled || owner_.destroying_ || !IsHandleCreated( ) ||
             GetHandle( ) != message.hwnd ) return;
        if ( message.message == WM_GETDLGCODE )
        {
            message.result = DLGC_WANTARROWS | DLGC_HASSETSEL | DLGC_WANTCHARS;
            auto* key = reinterpret_cast<const MSG*>( message.lParam );
            if ( key && key->message == WM_KEYDOWN && key->wParam == VK_RETURN )
            {
                message.result |= DLGC_WANTMESSAGE;
            }
            message.handled = true;
        }
        else if ( message.message == WM_CHAR && message.wParam == VK_RETURN )
        {
            message.result = 0;
            message.handled = true;
        }
        else if ( message.message == WM_KEYDOWN &&
            ( message.wParam == VK_UP || message.wParam == VK_DOWN || message.wParam == VK_RETURN ) )
        {
            message.handled = true;
            message.result = 0;
            if ( message.wParam == VK_UP ) owner_.UpButton( );
            else if ( message.wParam == VK_DOWN ) owner_.DownButton( );
            else owner_.CommitEdit( );
        }
        else if ( message.message == WM_MOUSEWHEEL )
        {
            owner_.wheelDelta_ += GET_WHEEL_DELTA_WPARAM( message.wParam );
            const int steps = owner_.wheelDelta_ / WHEEL_DELTA;
            owner_.wheelDelta_ %= WHEEL_DELTA;
            message.handled = true;
            message.result = 0;
            for ( int i = 0; i < ( steps < 0 ? -steps : steps ); ++i )
            {
                owner_.Step( steps > 0 );
                if ( !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) break;
            }
        }
        else if ( message.message == WM_KILLFOCUS )
        {
            owner_.CommitEdit( );
        }
    }

    NumericUpDown::NumericUpDown( ) : editor_( *this )
    {
        SetSize( 120, 24 );
        editor_.SetParent( this );
        UpdateEditor( );
    }

    NumericUpDown::~NumericUpDown( )
    {
        destroying_ = true;
    }

    void NumericUpDown::UpdateEditor( )
    {
        auto text = std::to_wstring( value_ );
        if ( editor_.Text( ) != text.c_str( ) && !editor_.SetText( text.c_str( ) ) )
        {
            throw std::runtime_error( "Unable to update numeric editor text" );
        }
    }

    void NumericUpDown::SetRange( int minimum, int maximum )
    {
        if ( minimum > maximum ) throw std::invalid_argument( "Numeric range is reversed" );
        minimum_ = minimum;
        maximum_ = maximum;
        SetValue( ( std::clamp )( value_, minimum_, maximum_ ) );
    }

    void NumericUpDown::SetValue( int value )
    {
        if ( value < minimum_ || value > maximum_ )
        {
            throw std::out_of_range( "Numeric value is outside the range" );
        }
        const bool changed = value_ != value;
        value_ = value;
        const auto revision = changed ? ++valueRevision_ : valueRevision_;
        UpdateEditor( );
        if ( changed && revision == valueRevision_ ) OnValueChanged( this );
    }

    bool NumericUpDown::ReadOnly( ) const
    {
        return editor_.ReadOnly( );
    }

    void NumericUpDown::SetReadOnly( bool value )
    {
        editor_.SetReadOnly( value );
    }

    HWND NumericUpDown::FocusEditor( ) const
    {
        return editor_.SetFocus( );
    }

    Range NumericUpDown::Selection( ) const
    {
        return editor_.Selection( );
    }

    void NumericUpDown::SetSelection( const Range& selection )
    {
        editor_.SetSelection( selection );
    }

    void NumericUpDown::SelectAll( )
    {
        editor_.SelectAll( );
    }

    void NumericUpDown::SetIncrement( int value )
    {
        if ( value <= 0 ) throw std::invalid_argument( "Numeric increment must be positive" );
        increment_ = value;
    }

    bool NumericUpDown::CommitEdit( )
    {
        const auto text = editor_.Text( );
        size_t index = 0;
        bool negative = false;
        if ( !text.empty( ) && ( text[0] == L'-' || text[0] == L'+' ) )
        {
            negative = text[0] == L'-';
            ++index;
        }
        bool valid = index < text.size( );
        const auto limit = negative ? static_cast<uint64_t>( ( std::numeric_limits<int>::max )( ) ) + 1 :
            static_cast<uint64_t>( ( std::numeric_limits<int>::max )( ) );
        uint64_t magnitude = 0;
        for ( ; valid && index < text.size( ); ++index )
        {
            const auto c = text[index];
            if ( c < L'0' || c > L'9' )
            {
                valid = false;
                break;
            }
            const auto digit = static_cast<unsigned>( c - L'0' );
            if ( magnitude > ( limit - digit ) / 10 )
            {
                valid = false;
                break;
            }
            magnitude = magnitude * 10 + digit;
        }
        if ( !valid )
        {
            UpdateEditor( );
            OnInvalidInput( this );
            return false;
        }
        const auto signedValue = negative ? -static_cast<int64_t>( magnitude ) : static_cast<int64_t>( magnitude );
        SetValue( static_cast<int>( ( std::clamp )( signedValue, static_cast<int64_t>( minimum_ ),
            static_cast<int64_t>( maximum_ ) ) ) );
        return true;
    }

    void NumericUpDown::Step( bool up )
    {
        const auto handle = IsHandleCreated( ) ? GetHandle( ) : nullptr;
        const auto editorHandle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        if ( !CommitEdit( ) ) return;
        if ( handle && ( !IsHandleCreated( ) || GetHandle( ) != handle ) ) return;
        if ( editorHandle && ( !editor_.IsHandleCreated( ) || editor_.GetHandle( ) != editorHandle ) ) return;
        const int64_t next = static_cast<int64_t>( value_ ) +
            ( up ? static_cast<int64_t>( increment_ ) : -static_cast<int64_t>( increment_ ) );
        SetValue( static_cast<int>( ( std::clamp )( next, static_cast<int64_t>( minimum_ ),
            static_cast<int64_t>( maximum_ ) ) ) );
    }

    void NumericUpDown::UpButton( ) { Step( true ); }
    void NumericUpDown::DownButton( ) { Step( false ); }

    bool NumericUpDown::DoLayoutChildren( const RECT& clientBounds )
    {
        if ( destroying_ ) return true;
        const int width = ( std::max )( 0L, clientBounds.right - clientBounds.left );
        const int height = ( std::max )( 0L, clientBounds.bottom - clientBounds.top );
        const int buttonWidth = ( std::min )( width, ::GetSystemMetrics( SM_CXVSCROLL ) );
        auto handle = GetHandle( );
        MoveChildForLayout( editor_, 0, 0, width - buttonWidth, height );
        if ( IsHandleCreated( ) && GetHandle( ) == handle && buttons_ && !IsLayoutSuspended( ) &&
             !::SetWindowPos( buttons_, nullptr, width - buttonWidth, 0, buttonWidth, height,
                 SWP_NOZORDER | SWP_NOACTIVATE ) )
        {
            ThrowLastOSError( );
        }
        return true;
    }

    void NumericUpDown::DoOnHandleCreated( )
    {
        buttons_ = ::CreateWindowExW( 0, UPDOWN_CLASSW, L"", WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, GetHandle( ), nullptr, ::GetModuleHandleW( nullptr ), nullptr );
        if ( !buttons_ ) ThrowLastOSError( );
        ::SendMessageW( buttons_, UDM_SETRANGE32, static_cast<WPARAM>( INT_MIN ), INT_MAX );
        UpdateEditor( );
        Base::DoOnHandleCreated( );
    }

    void NumericUpDown::DoOnDestroy( Message& message )
    {
        buttons_ = nullptr;
        wheelDelta_ = 0;
        Base::DoOnDestroy( message );
    }

    void NumericUpDown::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing numeric editors is not supported" );
    }

    void NumericUpDown::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || message.message != WM_NOTIFY || !message.lParam ) return;
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header->hwndFrom == buttons_ && header->code == UDN_DELTAPOS )
        {
            const auto delta = reinterpret_cast<NMUPDOWN*>( header )->iDelta;
            message.handled = true;
            message.result = 1;
            if ( delta > 0 ) UpButton( );
            else if ( delta < 0 ) DownButton( );
        }
    }

    // --------------------------------------------------------------------
    // DomainUpDown
    // --------------------------------------------------------------------
    DomainUpDown::Editor::Editor( DomainUpDown& owner ) : owner_( owner )
    {
    }

    void DomainUpDown::Editor::HandleMessage( Message& message )
    {
        TextBox::HandleMessage( message );
        if ( message.handled || owner_.destroying_ || !IsHandleCreated( ) ||
             GetHandle( ) != message.hwnd ) return;
        if ( message.message == WM_GETDLGCODE )
        {
            message.result = DLGC_WANTARROWS | DLGC_HASSETSEL | DLGC_WANTCHARS;
            auto* key = reinterpret_cast<const MSG*>( message.lParam );
            if ( key && key->message == WM_KEYDOWN && key->wParam == VK_RETURN )
                message.result |= DLGC_WANTMESSAGE;
            message.handled = true;
        }
        else if ( message.message == WM_CHAR && message.wParam == VK_RETURN )
        {
            message.result = 0;
            message.handled = true;
        }
        else if ( message.message == WM_KEYDOWN &&
            ( message.wParam == VK_UP || message.wParam == VK_DOWN || message.wParam == VK_RETURN ) )
        {
            message.handled = true;
            message.result = 0;
            if ( message.wParam == VK_UP ) owner_.UpButton( );
            else if ( message.wParam == VK_DOWN ) owner_.DownButton( );
            else owner_.CommitEdit( );
        }
        else if ( message.message == WM_MOUSEWHEEL )
        {
            owner_.wheelDelta_ += GET_WHEEL_DELTA_WPARAM( message.wParam );
            const int steps = owner_.wheelDelta_ / WHEEL_DELTA;
            owner_.wheelDelta_ %= WHEEL_DELTA;
            message.handled = true;
            message.result = 0;
            for ( int i = 0; i < ( steps < 0 ? -steps : steps ); ++i )
            {
                owner_.Step( steps > 0 );
                if ( !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) break;
            }
        }
        else if ( message.message == WM_KILLFOCUS ) owner_.CommitEdit( );
    }

    DomainUpDown::DomainUpDown( ) : editor_( *this )
    {
        SetSize( 120, 24 );
        editor_.SetParent( this );
    }

    DomainUpDown::~DomainUpDown( )
    {
        destroying_ = true;
    }

    void DomainUpDown::UpdateEditor( )
    {
        WideString text = selectedIndex_ < 0 ? WideString( ) : items_[selectedIndex_];
        if ( editor_.Text( ) != text && !editor_.SetText( text.c_str( ) ) )
            throw std::runtime_error( "Unable to update domain editor text" );
    }

    WideString DomainUpDown::ItemAt( size_t index ) const
    {
        return items_.at( index );
    }

    void DomainUpDown::SetItemAt( size_t index, const WideString& text )
    {
        if ( index >= items_.size( ) ) throw std::out_of_range( "Invalid domain item index" );
        if ( text.find( L'\0' ) != WideString::npos )
            throw std::invalid_argument( "Domain items cannot contain null characters" );
        if ( items_[index] == text ) return;
        items_[index] = text;
        if ( selectedIndex_ >= 0 && index == static_cast<size_t>( selectedIndex_ ) )
            UpdateEditor( );
    }

    void DomainUpDown::AddItem( const WideString& text )
    {
        InsertItem( items_.size( ), text );
    }

    void DomainUpDown::InsertItem( size_t index, const WideString& text )
    {
        if ( index > items_.size( ) ) throw std::out_of_range( "Invalid domain item index" );
        if ( items_.size( ) >= static_cast<size_t>( INT_MAX ) )
            throw std::length_error( "Too many domain items" );
        if ( text.find( L'\0' ) != WideString::npos )
            throw std::invalid_argument( "Domain items cannot contain null characters" );
        items_.insert( items_.begin( ) + index, text );
        if ( selectedIndex_ >= 0 && index <= static_cast<size_t>( selectedIndex_ ) )
        {
            ++selectedIndex_;
            ++selectionRevision_;
            OnSelectedItemChanged( this );
        }
    }

    void DomainUpDown::RemoveAt( size_t index )
    {
        if ( index >= items_.size( ) ) throw std::out_of_range( "Invalid domain item index" );
        const int oldIndex = selectedIndex_;
        items_.erase( items_.begin( ) + index );
        if ( oldIndex == static_cast<int>( index ) ) selectedIndex_ = -1;
        else if ( oldIndex > static_cast<int>( index ) ) --selectedIndex_;
        if ( oldIndex != selectedIndex_ )
        {
            const auto revision = ++selectionRevision_;
            if ( selectedIndex_ < 0 ) UpdateEditor( );
            if ( revision == selectionRevision_ ) OnSelectedItemChanged( this );
        }
    }

    void DomainUpDown::ClearItems( )
    {
        const bool changed = selectedIndex_ != -1;
        items_.clear( );
        selectedIndex_ = -1;
        const auto revision = changed ? ++selectionRevision_ : selectionRevision_;
        UpdateEditor( );
        if ( changed && revision == selectionRevision_ ) OnSelectedItemChanged( this );
    }

    void DomainUpDown::SetSelectedIndex( int index )
    {
        if ( index < -1 || ( index >= 0 && static_cast<size_t>( index ) >= items_.size( ) ) )
            throw std::out_of_range( "Invalid domain item index" );
        const bool changed = selectedIndex_ != index;
        selectedIndex_ = index;
        const auto revision = changed ? ++selectionRevision_ : selectionRevision_;
        UpdateEditor( );
        if ( changed && revision == selectionRevision_ ) OnSelectedItemChanged( this );
    }

    std::optional<WideString> DomainUpDown::SelectedItem( ) const
    {
        if ( selectedIndex_ < 0 ) return std::nullopt;
        return items_[selectedIndex_];
    }

    void DomainUpDown::SetSelectedItem( const std::optional<WideString>& value )
    {
        if ( !value )
        {
            SetSelectedIndex( -1 );
            return;
        }
        const auto item = std::find( items_.begin( ), items_.end( ), *value );
        if ( item != items_.end( ) )
            SetSelectedIndex( static_cast<int>( item - items_.begin( ) ) );
    }

    bool DomainUpDown::ReadOnly( ) const { return editor_.ReadOnly( ); }
    void DomainUpDown::SetReadOnly( bool value ) { editor_.SetReadOnly( value ); }
    HWND DomainUpDown::FocusEditor( ) const { return editor_.SetFocus( ); }
    WideString DomainUpDown::EditorText( ) const { return editor_.Text( ); }
    bool DomainUpDown::SetEditorText( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
            throw std::invalid_argument( "Domain editor text cannot contain null characters" );
        const bool wasOffline = !IsHandleCreated( );
        const bool result = editor_.SetText( text );
        if ( result && wasOffline && !IsHandleCreated( ) ) resetEditorOnCreate_ = false;
        return result;
    }
    Range DomainUpDown::Selection( ) const { return editor_.Selection( ); }
    void DomainUpDown::SetSelection( const Range& selection ) { editor_.SetSelection( selection ); }
    void DomainUpDown::SelectAll( ) { editor_.SelectAll( ); }

    bool DomainUpDown::CommitEdit( )
    {
        const auto text = editor_.Text( );
        if ( selectedIndex_ >= 0 && items_[selectedIndex_] == text ) return true;
        int index = -1;
        for ( size_t i = 0; i < items_.size( ); ++i )
        {
            if ( items_[i] == text )
            {
                index = static_cast<int>( i );
                break;
            }
        }
        const bool changed = selectedIndex_ != index;
        selectedIndex_ = index;
        if ( changed )
        {
            ++selectionRevision_;
            OnSelectedItemChanged( this );
        }
        return index >= 0;
    }

    void DomainUpDown::Step( bool up )
    {
        const auto handle = IsHandleCreated( ) ? GetHandle( ) : nullptr;
        const auto editorHandle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        CommitEdit( );
        if ( handle && ( !IsHandleCreated( ) || GetHandle( ) != handle ) ) return;
        if ( editorHandle && ( !editor_.IsHandleCreated( ) || editor_.GetHandle( ) != editorHandle ) ) return;
        if ( items_.empty( ) ) return;
        const int last = static_cast<int>( items_.size( ) ) - 1;
        int next = selectedIndex_;
        if ( next < 0 ) next = up ? last : 0;
        else if ( up ) next = next > 0 ? next - 1 : ( wrap_ ? last : 0 );
        else next = next < last ? next + 1 : ( wrap_ ? 0 : last );
        SetSelectedIndex( next );
    }

    void DomainUpDown::UpButton( ) { Step( true ); }
    void DomainUpDown::DownButton( ) { Step( false ); }

    bool DomainUpDown::DoLayoutChildren( const RECT& clientBounds )
    {
        if ( destroying_ ) return true;
        const int width = ( std::max )( 0L, clientBounds.right - clientBounds.left );
        const int height = ( std::max )( 0L, clientBounds.bottom - clientBounds.top );
        const int buttonWidth = ( std::min )( width, ::GetSystemMetrics( SM_CXVSCROLL ) );
        auto handle = GetHandle( );
        MoveChildForLayout( editor_, 0, 0, width - buttonWidth, height );
        if ( IsHandleCreated( ) && GetHandle( ) == handle && buttons_ && !IsLayoutSuspended( ) &&
             !::SetWindowPos( buttons_, nullptr, width - buttonWidth, 0, buttonWidth, height,
                 SWP_NOZORDER | SWP_NOACTIVATE ) ) ThrowLastOSError( );
        return true;
    }

    void DomainUpDown::DoOnHandleCreated( )
    {
        buttons_ = ::CreateWindowExW( 0, UPDOWN_CLASSW, L"", WS_CHILD | WS_VISIBLE,
            0, 0, 0, 0, GetHandle( ), nullptr, ::GetModuleHandleW( nullptr ), nullptr );
        if ( !buttons_ ) ThrowLastOSError( );
        ::SendMessageW( buttons_, UDM_SETRANGE32, static_cast<WPARAM>( INT_MIN ), INT_MAX );
        if ( resetEditorOnCreate_ )
        {
            UpdateEditor( );
            resetEditorOnCreate_ = false;
        }
        Base::DoOnHandleCreated( );
    }

    void DomainUpDown::DoOnDestroy( Message& message )
    {
        buttons_ = nullptr;
        wheelDelta_ = 0;
        resetEditorOnCreate_ = true;
        Base::DoOnDestroy( message );
    }

    void DomainUpDown::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing domain editors is not supported" );
    }

    void DomainUpDown::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || message.message != WM_NOTIFY || !message.lParam ) return;
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header->hwndFrom == buttons_ && header->code == UDN_DELTAPOS )
        {
            const auto delta = reinterpret_cast<NMUPDOWN*>( header )->iDelta;
            message.handled = true;
            message.result = 1;
            if ( delta > 0 ) UpButton( );
            else if ( delta < 0 ) DownButton( );
        }
    }

    // --------------------------------------------------------------------
    // RichTextBox
    // --------------------------------------------------------------------
    class RichTextBoxWindowClass : public WindowClass
    {
    public:
        static WideString windowClassName;
        explicit RichTextBoxWindowClass( const WindowClass& nativeClass );
    };

    WideString RichTextBoxWindowClass::windowClassName( L"HarlinnRichTextBoxWindowClass" );
    using RichTextBoxDispatcher = SuperClassMessageDispatcher<RichTextBox>;
    WNDPROC RichTextBoxDispatcher::ControlProcedure;

    RichTextBoxWindowClass::RichTextBoxWindowClass( const WindowClass& nativeClass )
        : WindowClass( nativeClass )
    {
        RichTextBoxDispatcher::ControlProcedure = nativeClass.Procedure( );
        SetName( windowClassName );
        SetProcedure( RichTextBoxDispatcher::WndProc );
    }

    namespace
    {
        void ValidateRtf( const std::string& value )
        {
            if ( !value.starts_with( "{\\rtf" ) || value.find( '\0' ) != std::string::npos )
            {
                throw std::invalid_argument( "Invalid RTF document" );
            }
        }

        struct RtfOutput
        {
            std::string text;
            std::exception_ptr error;
        };

        DWORD CALLBACK WriteRtfCallback( DWORD_PTR cookie, LPBYTE buffer, LONG length, LONG* written )
        {
            auto& output = *reinterpret_cast<RtfOutput*>( cookie );
            *written = 0;
            try
            {
                output.text.append( reinterpret_cast<const char*>( buffer ), static_cast<size_t>( length ) );
                *written = length;
                return 0;
            }
            catch ( ... )
            {
                output.error = std::current_exception( );
                return 1;
            }
        }

        struct RtfInput
        {
            const std::string& text;
            size_t position = 0;
        };

        DWORD CALLBACK ReadRtfCallback( DWORD_PTR cookie, LPBYTE buffer, LONG length, LONG* read )
        {
            auto& input = *reinterpret_cast<RtfInput*>( cookie );
            const auto amount = ( std::min )( static_cast<size_t>( length ), input.text.size( ) - input.position );
            if ( amount )
            {
                MemCopy( reinterpret_cast<char*>( buffer ), input.text.data( ) + input.position, amount );
                input.position += amount;
            }
            *read = static_cast<LONG>( amount );
            return 0;
        }
    }

    RichTextBox::RichTextBox( ) = default;

    WindowClass* RichTextBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( RichTextBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            static HMODULE module = []
            {
                auto result = ::LoadLibraryExW( L"msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32 );
                if ( !result ) ThrowLastOSError( );
                return result;
            }( );
            WNDCLASSEXW native{ };
            native.cbSize = sizeof( native );
            if ( !::GetClassInfoExW( module, MSFTEDIT_CLASS, &native ) )
            {
                ThrowLastOSError( );
            }
            WindowClass nativeClass( native );
            auto replacement = std::make_unique<RichTextBoxWindowClass>( nativeClass );
            windowClass = replacement.get( );
            Application::RegisterWindowClass( std::move( replacement ) );
        }
        return windowClass;
    }

    DWORD RichTextBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | ES_MULTILINE | ES_AUTOVSCROLL | ( readOnly_ ? ES_READONLY : 0 );
    }

    std::string RichTextBox::ReadRtf( HWND handle, bool selection ) const
    {
        RtfOutput output;
        EDITSTREAM stream{ reinterpret_cast<DWORD_PTR>( &output ), 0, WriteRtfCallback };
        ::SendMessageW( handle, EM_STREAMOUT, SF_RTF | ( selection ? SFF_SELECTION : 0 ),
            reinterpret_cast<LPARAM>( &stream ) );
        if ( output.error ) std::rethrow_exception( output.error );
        if ( stream.dwError ) throw std::runtime_error( "Unable to read rich text" );
        if ( !output.text.empty( ) && output.text.back( ) == '\0' ) output.text.pop_back( );
        return std::move( output.text );
    }

    void RichTextBox::WriteRtf( HWND handle, const std::string& value, bool selection )
    {
        RtfInput input{ value };
        EDITSTREAM stream{ reinterpret_cast<DWORD_PTR>( &input ), 0, ReadRtfCallback };
        ::SendMessageW( handle, EM_STREAMIN, SF_RTF | ( selection ? SFF_SELECTION : 0 ),
            reinterpret_cast<LPARAM>( &stream ) );
        if ( stream.dwError ) throw std::runtime_error( "Unable to write rich text" );
    }

    std::string RichTextBox::Rtf( ) const
    {
        return ReadRtf( GetHandle( ) );
    }

    void RichTextBox::SetRtf( const std::string& value )
    {
        ValidateRtf( value );
        WriteRtf( GetHandle( ), value );
    }

    std::string RichTextBox::SelectedRtf( ) const
    {
        return ReadRtf( GetHandle( ), true );
    }

    void RichTextBox::SetSelectedRtf( const std::string& value )
    {
        ValidateRtf( value );
        WriteRtf( GetHandle( ), value, true );
    }

    bool RichTextBox::CanUndo( ) const
    {
        return SendMessage( EM_CANUNDO ) != 0;
    }

    bool RichTextBox::Undo( )
    {
        return SendMessage( EM_UNDO ) != 0;
    }

    bool RichTextBox::CanRedo( ) const
    {
        return SendMessage( EM_CANREDO ) != 0;
    }

    bool RichTextBox::Redo( )
    {
        return SendMessage( EM_REDO ) != 0;
    }

    void RichTextBox::ClearUndo( )
    {
        SendMessage( EM_EMPTYUNDOBUFFER );
    }

    Range RichTextBox::Selection( ) const
    {
        CHARRANGE range{ };
        SendMessage( EM_EXGETSEL, 0, reinterpret_cast<LPARAM>( &range ) );
        if ( range.cpMin < 0 || range.cpMax < range.cpMin )
        {
            throw std::runtime_error( "Unable to read rich edit selection" );
        }
        return Range( static_cast<UINT>( range.cpMin ), static_cast<UINT>( range.cpMax ) );
    }

    void RichTextBox::SetSelection( const Range& selection )
    {
        const auto maximum = static_cast<UINT>( ( std::numeric_limits<LONG>::max )( ) );
        if ( selection.Start( ) > maximum || selection.End( ) > maximum )
        {
            throw std::out_of_range( "Rich edit selection position is too large" );
        }
        CHARRANGE range{ static_cast<LONG>( selection.Start( ) ), static_cast<LONG>( selection.End( ) ) };
        SendMessage( EM_EXSETSEL, 0, reinterpret_cast<LPARAM>( &range ) );
    }

    void RichTextBox::SelectAll( )
    {
        CHARRANGE range{ 0, -1 };
        SendMessage( EM_EXSETSEL, 0, reinterpret_cast<LPARAM>( &range ) );
    }

    WideString RichTextBox::SelectedText( ) const
    {
        auto selection = Selection( );
        const auto length = static_cast<size_t>( selection.End( ) - selection.Start( ) );
        if ( !length ) return WideString( );
        std::vector<wchar_t> text( length + 1 );
        TEXTRANGEW range{ { static_cast<LONG>( selection.Start( ) ),
            static_cast<LONG>( selection.End( ) ) }, text.data( ) };
        const auto copied = SendMessage( EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>( &range ) );
        if ( copied < 0 || static_cast<size_t>( copied ) > length )
        {
            throw std::runtime_error( "Unable to read rich edit selected text" );
        }
        return WideString( text.data( ), static_cast<size_t>( copied ) );
    }

    void RichTextBox::SetSelectedText( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Selected text contains an embedded null" );
        }
        SendMessage( EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>( text.c_str( ) ) );
    }

    std::optional<bool> RichTextBox::SelectionBold( ) const
    {
        CHARFORMATW format{ };
        format.cbSize = sizeof( format );
        SendMessage( EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>( &format ) );
        if ( !( format.dwMask & CFM_BOLD ) ) return std::nullopt;
        return ( format.dwEffects & CFE_BOLD ) != 0;
    }

    void RichTextBox::SetSelectionBold( bool value )
    {
        CHARFORMATW format{ };
        format.cbSize = sizeof( format );
        format.dwMask = CFM_BOLD;
        format.dwEffects = value ? CFE_BOLD : 0;
        if ( !SendMessage( EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>( &format ) ) )
        {
            throw std::runtime_error( "Unable to set rich edit character formatting" );
        }
    }

    bool RichTextBox::ReadOnly( ) const
    {
        return IsHandleCreated( ) ? ( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) & ES_READONLY ) != 0 :
            readOnly_;
    }

    void RichTextBox::SetReadOnly( bool value )
    {
        if ( IsHandleCreated( ) && !SendMessage( EM_SETREADONLY, value ? TRUE : FALSE ) )
        {
            throw std::runtime_error( "Unable to set rich edit read-only state" );
        }
        readOnly_ = value;
    }

    void RichTextBox::DoOnHandleCreated( )
    {
        if ( hasSavedRtf_ && !HasPendingCachedText( ) )
        {
            WriteRtf( GetHandle( ), savedRtf_ );
            ClearCachedText( );
        }
        Base::DoOnHandleCreated( );
    }

    void RichTextBox::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing native rich edit controls is not supported" );
    }

    void RichTextBox::DoOnDestroy( Message& message )
    {
        if ( IsHandleCreated( ) && GetHandle( ) == message.hwnd )
        {
            auto text = Text( );
            savedRtf_ = ReadRtf( message.hwnd );
            hasSavedRtf_ = true;
            readOnly_ = ReadOnly( );
            CacheNativeText( std::move( text ) );
        }
        Base::DoOnDestroy( message );
    }

    // --------------------------------------------------------------------
    // MemoEdit
    // --------------------------------------------------------------------
    MemoEdit::MemoEdit( )
        : Base( )
    {

    }


    DWORD MemoEdit::GetStyle( ) const
    {
        return Base::GetStyle( ) | ES_MULTILINE | ES_AUTOHSCROLL | ES_AUTOVSCROLL;
    }

    int MemoEdit::FirstVisibleLine( ) const
    {
        LRESULT messageResult = SendMessage( EM_GETFIRSTVISIBLELINE );
        return int( messageResult );
    }

    MemoEdit& MemoEdit::AppendLine( const WideString& theText )
    {
        auto length = theText.length( );
        if ( length )
        {
            WideString text( L"\r\n", 2 );
            text.append( theText.c_str( ), length );
            Append( text );
        }
        return *this;
    }

    MemoEdit& MemoEdit::AppendLine( const wchar_t* theText )
    {
        if ( theText && theText[0] )
        {
            auto len = wcslen( theText );
            WideString s( L"\r\n", 2 );
            s.append( theText, len );
            Append( s );
        }
        return *this;
    }


    // --------------------------------------------------------------------
    // HotKey
    // --------------------------------------------------------------------
    class HotKeyWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        HotKeyWindowClass( const WindowClass& existingClass );
    };

    WideString HotKeyWindowClass::windowClassName = WideString( L"CommonHotKeyWindowClassName" );

    typedef SuperClassMessageDispatcher<HotKey> HotKeyMessageDispatcher;
    WNDPROC HotKeyMessageDispatcher::ControlProcedure;

    HotKeyWindowClass::HotKeyWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        HotKeyMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = HotKeyMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }


    HotKey::HotKey( )
        : Base( )
    {
    }
    WindowClass* HotKey::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( HotKeyWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::hotkey_class_name );
            auto newWindowClass = std::make_unique<HotKeyWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }
    DWORD HotKey::GetStyle( ) const
    {
        DWORD result = Base::GetStyle( );
        return result;
    }



    // --------------------------------------------------------------------
    // ProgressBar
    // --------------------------------------------------------------------
    class ProgressBarWindowClass : public WindowClass
    {
    public:
        static WideString windowClassName;
        ProgressBarWindowClass( const WindowClass& existingClass );
    };

    WideString ProgressBarWindowClass::windowClassName = WideString( L"CommonProgressBarWindowClassName" );

    typedef SuperClassMessageDispatcher<ProgressBar> ProgressBarMessageDispatcher;
    WNDPROC ProgressBarMessageDispatcher::ControlProcedure;

    ProgressBarWindowClass::ProgressBarWindowClass( const WindowClass& existingClass )
        : WindowClass( existingClass )
    {
        ProgressBarMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        SetProcedure( ProgressBarMessageDispatcher::WndProc );
    }

    ProgressBar::ProgressBar( ) = default;

    WindowClass* ProgressBar::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ProgressBarWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto nativeClass = Application::GetWindowClass( WindowClass::progress_class_name );
            auto newWindowClass = std::make_unique<ProgressBarWindowClass>( *nativeClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    void ProgressBar::ApplyRange( )
    {
        if ( IsHandleCreated( ) )
        {
            SendMessage( PBM_SETRANGE32, static_cast<WPARAM>( minimum_ ), maximum_ );
            SendMessage( PBM_SETPOS, static_cast<WPARAM>( value_ ) );
        }
    }

    int ProgressBar::Minimum( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( PBM_GETRANGE, TRUE ) ) : minimum_;
    }

    void ProgressBar::SetMinimum( int value )
    {
        if ( value < 0 )
        {
            throw std::out_of_range( "Progress minimum must be nonnegative" );
        }
        value_ = Value( );
        maximum_ = Maximum( );
        minimum_ = value;
        maximum_ = ( std::max )( maximum_, minimum_ );
        value_ = ( std::clamp )( value_, minimum_, maximum_ );
        ApplyRange( );
    }

    int ProgressBar::Maximum( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( PBM_GETRANGE, FALSE ) ) : maximum_;
    }

    void ProgressBar::SetMaximum( int value )
    {
        if ( value < 0 )
        {
            throw std::out_of_range( "Progress maximum must be nonnegative" );
        }
        value_ = Value( );
        minimum_ = Minimum( );
        maximum_ = value;
        minimum_ = ( std::min )( minimum_, maximum_ );
        value_ = ( std::clamp )( value_, minimum_, maximum_ );
        ApplyRange( );
    }

    int ProgressBar::Value( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( PBM_GETPOS ) ) : value_;
    }

    void ProgressBar::SetValue( int value )
    {
        if ( value < Minimum( ) || value > Maximum( ) )
        {
            throw std::out_of_range( "Progress value is outside the range" );
        }
        value_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( PBM_SETPOS, static_cast<WPARAM>( value ) );
        }
    }

    int ProgressBar::Step( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( PBM_GETSTEP ) ) : step_;
    }

    void ProgressBar::SetStep( int value )
    {
        step_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( PBM_SETSTEP, static_cast<WPARAM>( value ) );
        }
    }

    void ProgressBar::Increment( int value )
    {
        auto result = static_cast<long long>( Value( ) ) + value;
        result = ( std::clamp )( result, static_cast<long long>( Minimum( ) ),
            static_cast<long long>( Maximum( ) ) );
        SetValue( static_cast<int>( result ) );
    }

    void ProgressBar::PerformStep( )
    {
        Increment( Step( ) );
    }

    void ProgressBar::DoOnHandleCreated( )
    {
        ApplyRange( );
        SendMessage( PBM_SETSTEP, static_cast<WPARAM>( step_ ) );
        Base::DoOnHandleCreated( );
    }

    void ProgressBar::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        minimum_ = Minimum( );
        maximum_ = Maximum( );
        value_ = Value( );
        step_ = Step( );
    }

    void ProgressBar::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        if ( IsHandleCreated( ) )
        {
            minimum_ = Minimum( );
            maximum_ = Maximum( );
            value_ = Value( );
            step_ = Step( );
        }
    }

    void ProgressBar::DoOnDestroy( Message& message )
    {
        if ( IsHandleCreated( ) )
        {
            minimum_ = Minimum( );
            maximum_ = Maximum( );
            value_ = Value( );
            step_ = Step( );
        }
        Base::DoOnDestroy( message );
    }

    // --------------------------------------------------------------------
    // TrackBar
    // --------------------------------------------------------------------
    class TrackBarWindowClass : public WindowClass
    {
    public:
        static WideString windowClassName;
        TrackBarWindowClass( const WindowClass& existingClass );
    };

    WideString TrackBarWindowClass::windowClassName = WideString( L"CommonTrackBarWindowClassName" );
    typedef SuperClassMessageDispatcher<TrackBar> TrackBarMessageDispatcher;
    WNDPROC TrackBarMessageDispatcher::ControlProcedure;

    TrackBarWindowClass::TrackBarWindowClass( const WindowClass& existingClass )
        : WindowClass( existingClass )
    {
        TrackBarMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        SetProcedure( TrackBarMessageDispatcher::WndProc );
    }

    TrackBar::TrackBar( ) = default;

    WindowClass* TrackBar::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( TrackBarWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto nativeClass = Application::GetWindowClass( WindowClass::trackbar_class_name );
            auto newWindowClass = std::make_unique<TrackBarWindowClass>( *nativeClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    void TrackBar::ApplyRange( )
    {
        if ( IsHandleCreated( ) )
        {
            if ( minimum_ > Maximum( ) )
            {
                SendMessage( TBM_SETRANGEMAX, FALSE, maximum_ );
                SendMessage( TBM_SETRANGEMIN, FALSE, minimum_ );
            }
            else
            {
                SendMessage( TBM_SETRANGEMIN, FALSE, minimum_ );
                SendMessage( TBM_SETRANGEMAX, FALSE, maximum_ );
            }
            SendMessage( TBM_SETPOS, TRUE, value_ );
        }
    }

    void TrackBar::CaptureState( )
    {
        if ( IsHandleCreated( ) )
        {
            minimum_ = Minimum( );
            maximum_ = Maximum( );
            value_ = Value( );
            smallChange_ = SmallChange( );
            largeChange_ = LargeChange( );
        }
    }

    void TrackBar::NotifyValueChanged( )
    {
        auto value = Value( );
        if ( notifiedValue_ != value )
        {
            notifiedValue_ = value;
            OnValueChanged( this );
        }
    }

    int TrackBar::Minimum( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( TBM_GETRANGEMIN ) ) : minimum_;
    }

    int TrackBar::Maximum( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( TBM_GETRANGEMAX ) ) : maximum_;
    }

    int TrackBar::Value( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( TBM_GETPOS ) ) : value_;
    }

    void TrackBar::SetMinimum( int value )
    {
        CaptureState( );
        notifiedValue_ = value_;
        minimum_ = value;
        maximum_ = ( std::max )( maximum_, minimum_ );
        value_ = ( std::clamp )( value_, minimum_, maximum_ );
        ApplyRange( );
        NotifyValueChanged( );
    }

    void TrackBar::SetMaximum( int value )
    {
        CaptureState( );
        notifiedValue_ = value_;
        maximum_ = value;
        minimum_ = ( std::min )( minimum_, maximum_ );
        value_ = ( std::clamp )( value_, minimum_, maximum_ );
        ApplyRange( );
        NotifyValueChanged( );
    }

    void TrackBar::SetValue( int value )
    {
        if ( value < Minimum( ) || value > Maximum( ) )
        {
            throw std::out_of_range( "Track bar value is outside the range" );
        }
        notifiedValue_ = Value( );
        value_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( TBM_SETPOS, TRUE, value );
        }
        NotifyValueChanged( );
    }

    int TrackBar::SmallChange( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( TBM_GETLINESIZE ) ) : smallChange_;
    }

    void TrackBar::SetSmallChange( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Track bar small change cannot be negative" );
        }
        smallChange_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( TBM_SETLINESIZE, 0, value );
        }
    }

    int TrackBar::LargeChange( ) const
    {
        return IsHandleCreated( ) ? static_cast<int>( SendMessage( TBM_GETPAGESIZE ) ) : largeChange_;
    }

    void TrackBar::SetLargeChange( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Track bar large change cannot be negative" );
        }
        largeChange_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( TBM_SETPAGESIZE, 0, value );
        }
    }

    void TrackBar::DoOnHandleCreated( )
    {
        ApplyRange( );
        SendMessage( TBM_SETLINESIZE, 0, smallChange_ );
        SendMessage( TBM_SETPAGESIZE, 0, largeChange_ );
        notifiedValue_ = Value( );
        Base::DoOnHandleCreated( );
    }

    void TrackBar::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        CaptureState( );
        notifiedValue_ = value_;
    }

    void TrackBar::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureState( );
    }

    void TrackBar::DoOnDestroy( Message& message )
    {
        CaptureState( );
        Base::DoOnDestroy( message );
    }

    void TrackBar::DoOnReflectedScroll( Message& message )
    {
        Base::DoOnReflectedScroll( message );
        NotifyValueChanged( );
        OnScroll( this );
    }

    // --------------------------------------------------------------------
    // ScrollBar
    // --------------------------------------------------------------------
    class ScrollBarWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ScrollBarWindowClass( const WindowClass& existingClass );
    };

    WideString ScrollBarWindowClass::windowClassName = WideString( L"CommonScrollBarWindowClassName" );

    typedef SuperClassMessageDispatcher<ScrollBar> ScrollBarMessageDispatcher;
    WNDPROC ScrollBarMessageDispatcher::ControlProcedure;

    ScrollBarWindowClass::ScrollBarWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ScrollBarMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ScrollBarMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ScrollBar::ScrollBar( )
        : Base( )
    {

    }

    WindowClass* ScrollBar::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ScrollBarWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::scrollbar_class_name );
            auto newWindowClass = std::make_unique<ScrollBarWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ScrollBar::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    // --------------------------------------------------------------------
    // HScrollBar
    // --------------------------------------------------------------------
    HScrollBar::HScrollBar( )
        : Base( )
    {

    }

    DWORD HScrollBar::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

    // --------------------------------------------------------------------
    // VScrollBar
    // --------------------------------------------------------------------
    VScrollBar::VScrollBar( )
        : Base( )
    {

    }

    DWORD VScrollBar::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

    // --------------------------------------------------------------------
    // Timer::TimerControl
    // --------------------------------------------------------------------
    UINT_PTR Timer::TimerControl::TimerID_ = 1;
    Timer::TimerControl::TimerControl( Timer& theTimer )
        : Base( ), timer_( theTimer ), timerId_( 0 )
    {
        SetVisible( false );
        SetEnabled( false );
        SetTabStop( false );
    }


    void Timer::TimerControl::HandleMessage( Message& message )
    {
        Base::HandleMessage( message );
        if ( message.handled == false )
        {
            if ( ( message.message == WM_TIMER ) && ( message.wParam == timerId_ ) )
            {
                timer_.DoOnTick( );
            }
            else if ( message.message == WM_CLOSE )
            {
                StopTimer( );
            }
        }
    }

    HWND Timer::TimerControl::CreateHandle( )
    {
        auto windowClass = this->GetWindowClass( );
        HWND result = nullptr;
        if ( windowClass )
        {
            const WideString& className = windowClass->Name( );
            if ( className.length( ) )
            {
                HWND hWndParent = HWND_MESSAGE;
                result = ::CreateWindowExW( this->GetStyleEx( ),
                    className.c_str( ),
                    nullptr, this->GetStyle( ),
                    0, 0, 0, 0,
                    hWndParent, 0, 0, (LPVOID)this );
                if ( !result )
                {
                    ThrowLastOSError( );
                }
            }
        }
        return result;
    }

    DWORD Timer::TimerControl::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

    void Timer::TimerControl::StopTimer( )
    {
        if ( IsHandleCreated( ) )
        {
            if ( KillTimer( GetHandle( ), timerId_ ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
    }

    void Timer::TimerControl::StartTimer( )
    {
        UINT period = UINT( timer_.interval_.TotalMilliseconds( ) );
        timerId_ = SetTimer( GetHandle( ), TimerID_++, period, nullptr );
    }



    void Timer::TimerControl::DoBeforeHandleDestroy( )
    {
        StopTimer( );
        Base::DoBeforeHandleDestroy( );

    }


    // --------------------------------------------------------------------
    // Timer
    // --------------------------------------------------------------------
    Timer::Timer( )
        : interval_( TimeSpan::FromMilliseconds( 100 ) ),
          enabled_( false )
    {
    }


    TimeSpan Timer::Interval( ) const
    {
        return interval_;
    }
    Timer& Timer::SetInterval( const TimeSpan& interval )
    {
        if ( interval_ != interval )
        {
            interval_ = interval;
            if ( timerControl_ )
            {
                timerControl_->StopTimer( );
                timerControl_->StartTimer( );
            }
        }
        return *this;
    }


    bool Timer::Enabled( ) const
    {
        return enabled_;
    }
    Timer& Timer::SetEnabled( bool theValue )
    {
        if ( enabled_ != theValue )
        {
            enabled_ = theValue;
            if ( enabled_ )
            {
                timerControl_ = std::make_unique<TimerControl>( *this );
                timerControl_->StartTimer( );
            }
            else if ( timerControl_ )
            {
                timerControl_ = nullptr;
            }
        }
        return *this;
    }


    void Timer::DoOnTick( )
    {
        OnTick( this );
    }


    // --------------------------------------------------------------------
    // TreeView
    // --------------------------------------------------------------------
    class TreeViewWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        TreeViewWindowClass( const WindowClass& existingClass );
    };

    WideString TreeViewWindowClass::windowClassName = WideString( L"CommonTreeViewWindowClassName" );

    typedef SuperClassMessageDispatcher<TreeView> TreeViewMessageDispatcher;
    WNDPROC TreeViewMessageDispatcher::ControlProcedure;

    TreeViewWindowClass::TreeViewWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        TreeViewMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = TreeViewMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }


    TreeView::TreeView( ) = default;
    TreeView::~TreeView( ) = default;

    void TreeView::InvalidateNodes( HWND window, HTREEITEM parent, bool includeParent )
    {
        auto it = nodeStates_.begin( );
        while ( it != nodeStates_.end( ) )
        {
            auto state = it->lock( );
            if ( !state || !state->valid )
            {
                it = nodeStates_.erase( it );
                continue;
            }
            auto current = state->handle;
            if ( !includeParent )
            {
                current = reinterpret_cast<HTREEITEM>( ::SendMessageW( window, TVM_GETNEXTITEM,
                    TVGN_PARENT, reinterpret_cast<LPARAM>( current ) ) );
            }
            while ( current )
            {
                if ( parent == TVI_ROOT || current == parent )
                {
                    state->valid = false;
                    break;
                }
                current = reinterpret_cast<HTREEITEM>( ::SendMessageW( window, TVM_GETNEXTITEM,
                    TVGN_PARENT, reinterpret_cast<LPARAM>( current ) ) );
            }
            ++it;
        }
    }

    void TreeView::HandleMessage( Message& message )
    {
        if ( message.message == TVM_DELETEITEM )
        {
            InvalidateNodes( message.hwnd, reinterpret_cast<HTREEITEM>( message.lParam ), true );
        }
        else if ( message.message == TVM_EXPAND && ( message.wParam & TVE_COLLAPSERESET ) )
        {
            InvalidateNodes( message.hwnd, reinterpret_cast<HTREEITEM>( message.lParam ), false );
        }
        Base::HandleMessage( message );
    }

    void TreeView::DoOnHandleCreated( )
    {
        ++nodeGeneration_;
        nodeStates_.clear( );
        Base::DoOnHandleCreated( );
    }

    void TreeView::DoOnWindowSubClassed( )
    {
        ++nodeGeneration_;
        nodeStates_.clear( );
        Base::DoOnWindowSubClassed( );
    }

    WindowClass* TreeView::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( TreeViewWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::treeview_class_name );
            auto newWindowClass = std::make_unique<TreeViewWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }


    DWORD TreeView::GetStyle( ) const
    {
        return Base::GetStyle( ) | TVS_DISABLEDRAGDROP | TVS_HASBUTTONS | TVS_HASLINES;
    }

    TreeViewItem TreeView::AddItem( const WideString& theText )
    {
        return InsertItem( TVI_ROOT, theText );
    }

    TreeViewItem TreeView::InsertItem( HTREEITEM parent, const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tree view item contains an embedded null" );
        }
        TreeViewItem item( *this, text );
        auto handle = GetHandle( );
        auto state = std::make_shared<NodeState>( );
        if ( nodeStates_.size( ) == nodeStates_.capacity( ) )
        {
            std::erase_if( nodeStates_, []( const auto& node ) { return node.expired( ); } );
        }
        nodeStates_.push_back( state );
        TVINSERTSTRUCTW insert{ };
        insert.hParent = parent;
        insert.hInsertAfter = TVI_LAST;
        insert.itemex.mask = TVIF_TEXT;
        insert.itemex.pszText = const_cast<wchar_t*>( text.c_str( ) );
        auto newHandle = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_INSERTITEMW, 0,
            reinterpret_cast<LPARAM>( &insert ) ) );
        if ( !newHandle ) throw std::runtime_error( "Unable to add tree view item" );
        state->handle = newHandle;
        state->valid = true;
        item.handle_ = newHandle;
        item.treeHandle_ = handle;
        item.treeGeneration_ = nodeGeneration_;
        item.nodeState_ = std::move( state );
        return item;
    }

    // --------------------------------------------------------------------
    // TreeViewItem
    // --------------------------------------------------------------------
    TreeViewItem::TreeViewItem( Windows::TreeView& treeView, const WideString& theText )
        : handle_( nullptr ), treeView_( treeView ), text_( theText )
    {
    }

    HWND TreeViewItem::RequireNode( ) const
    {
        if ( !handle_ || !nodeState_ || !nodeState_->valid ||
             treeGeneration_ != treeView_.nodeGeneration_ || !treeView_.IsHandleCreated( ) ||
             treeView_.GetHandle( ) != treeHandle_ )
        {
            throw std::logic_error( "Tree view item is no longer valid" );
        }
        auto nextItem = [this]( UINT relation, HTREEITEM item )
        {
            return reinterpret_cast<HTREEITEM>( ::SendMessageW( treeHandle_, TVM_GETNEXTITEM,
                relation, reinterpret_cast<LPARAM>( item ) ) );
        };
        auto current = nextItem( TVGN_ROOT, nullptr );
        while ( current )
        {
            if ( current == handle_ ) return treeHandle_;
            auto child = nextItem( TVGN_CHILD, current );
            if ( child )
            {
                current = child;
                continue;
            }
            while ( current )
            {
                auto sibling = nextItem( TVGN_NEXT, current );
                if ( sibling )
                {
                    current = sibling;
                    break;
                }
                current = nextItem( TVGN_PARENT, current );
            }
        }
        throw std::logic_error( "Tree view item is no longer valid" );
    }

    TreeViewItem TreeViewItem::AddItem( const WideString& text ) const
    {
        RequireNode( );
        return treeView_.InsertItem( handle_, text );
    }

    WideString TreeViewItem::Text( ) const
    {
        auto handle = RequireNode( );
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            TVITEMW item{ };
            item.mask = TVIF_TEXT;
            item.hItem = handle_;
            item.pszText = buffer.data( );
            item.cchTextMax = static_cast<int>( capacity );
            if ( !::SendMessageW( handle, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to read tree view item text" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) ) throw std::runtime_error( "Tree view item text was not terminated" );
            auto length = static_cast<size_t>( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "Tree view item text is too long" );
            }
            capacity *= 2;
        }
    }

    void TreeViewItem::SetText( const WideString& text )
    {
        auto handle = RequireNode( );
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tree view item contains an embedded null" );
        }
        TVITEMW item{ };
        item.mask = TVIF_TEXT;
        item.hItem = handle_;
        item.pszText = const_cast<wchar_t*>( text.c_str( ) );
        if ( !::SendMessageW( handle, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>( &item ) ) )
        {
            throw std::runtime_error( "Unable to set tree view item text" );
        }
    }

    bool TreeViewItem::Expanded( ) const
    {
        auto handle = RequireNode( );
        TVITEMW item{ };
        item.mask = TVIF_STATE;
        item.stateMask = TVIS_EXPANDED;
        item.hItem = handle_;
        if ( !::SendMessageW( handle, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>( &item ) ) )
        {
            throw std::runtime_error( "Unable to read tree view item state" );
        }
        return ( item.state & TVIS_EXPANDED ) != 0;
    }

    void TreeViewItem::SetExpanded( bool expanded )
    {
        if ( Expanded( ) == expanded ) return;
        auto handle = RequireNode( );
        if ( !::SendMessageW( handle, TVM_EXPAND, expanded ? TVE_EXPAND : TVE_COLLAPSE,
            reinterpret_cast<LPARAM>( handle_ ) ) )
        {
            throw std::runtime_error( "Unable to change tree view item expansion" );
        }
    }

    bool TreeViewItem::Selected( ) const
    {
        auto handle = RequireNode( );
        auto selected = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM,
            TVGN_CARET, 0 ) );
        return selected == handle_;
    }

    void TreeViewItem::Select( )
    {
        auto handle = RequireNode( );
        if ( !::SendMessageW( handle, TVM_SELECTITEM, TVGN_CARET,
            reinterpret_cast<LPARAM>( handle_ ) ) )
        {
            throw std::runtime_error( "Unable to select tree view item" );
        }
    }

    void TreeViewItem::Remove( )
    {
        auto handle = RequireNode( );
        if ( !::SendMessageW( handle, TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>( handle_ ) ) )
        {
            throw std::runtime_error( "Unable to remove tree view item" );
        }
        handle_ = nullptr;
    }

}
