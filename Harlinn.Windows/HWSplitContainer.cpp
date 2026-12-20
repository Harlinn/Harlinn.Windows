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
    // SplitContainer
    // --------------------------------------------------------------------
    SplitContainer::Divider::Divider( SplitContainer& owner ) : owner_( owner )
    {
        SetTabStop( true );
    }

    DWORD SplitContainer::Divider::GetStyleEx( ) const
    {
        return Control::GetStyleEx( );
    }

    void SplitContainer::Divider::HandleMessage( Message& message )
    {
        if ( message.message == WM_GETDLGCODE )
        {
            message.handled = true;
            message.result = owner_.IsSplitterFixed( ) || owner_.Panel1Collapsed( ) ||
                owner_.Panel2Collapsed( ) ? 0 : DLGC_WANTARROWS;
            return;
        }
        if ( message.message == WM_PAINT )
        {
            RECT bounds{};
            if ( !::GetClientRect( message.hwnd, &bounds ) )
            {
                ThrowLastOSError( );
            }
            PAINTSTRUCT paint{};
            HDC dc = ::BeginPaint( message.hwnd, &paint );
            if ( !dc )
            {
                throw std::runtime_error( "Unable to paint splitter divider" );
            }
            bool painted = ::FillRect( dc, &bounds, ::GetSysColorBrush( COLOR_BTNFACE ) ) != 0;
            if ( painted && ::GetFocus( ) == message.hwnd &&
                bounds.right > bounds.left && bounds.bottom > bounds.top )
            {
                painted = ::DrawFocusRect( dc, &bounds ) != 0;
            }
            const bool ended = ::EndPaint( message.hwnd, &paint ) != FALSE;
            if ( !painted || !ended )
            {
                throw std::runtime_error( "Unable to paint splitter divider" );
            }
            message.handled = true;
            message.result = 0;
            return;
        }
        const bool vertical = owner_.Orientation( ) == SplitOrientation::Vertical;
        if ( message.message == WM_KEYDOWN && !owner_.IsSplitterFixed( ) &&
            owner_.IsHandleCreated( ) &&
            ( message.wParam == ( vertical ? VK_LEFT : VK_UP ) ||
                message.wParam == ( vertical ? VK_RIGHT : VK_DOWN ) ) )
        {
            ::SendMessageW( owner_.GetHandle( ), message.message, message.wParam, message.lParam );
            message.handled = true;
            message.result = 0;
            return;
        }
        if ( message.message == WM_LBUTTONDOWN && !owner_.IsSplitterFixed( ) &&
            !owner_.Panel1Collapsed( ) && !owner_.Panel2Collapsed( ) && owner_.IsHandleCreated( ) )
        {
            POINT point{ GET_X_LPARAM( message.lParam ), GET_Y_LPARAM( message.lParam ) };
            if ( !::ClientToScreen( message.hwnd, &point ) ||
                !::ScreenToClient( owner_.GetHandle( ), &point ) )
            {
                ThrowLastOSError( );
            }
            if ( ::IsWindowVisible( message.hwnd ) && ::IsWindowEnabled( message.hwnd ) )
            {
                ::SetFocus( message.hwnd );
            }
            ::SendMessageW( owner_.GetHandle( ), message.message, message.wParam,
                MAKELPARAM( point.x, point.y ) );
            message.handled = true;
            message.result = 0;
            return;
        }
        if ( message.message == WM_SETCURSOR && owner_.IsHandleCreated( ) )
        {
            auto result = ::SendMessageW( owner_.GetHandle( ), message.message,
                message.wParam, message.lParam );
            if ( result )
            {
                message.handled = true;
                message.result = result;
                return;
            }
        }
        Panel::HandleMessage( message );
        if ( ( message.message == WM_SETFOCUS || message.message == WM_KILLFOCUS ) &&
            IsHandleCreated( ) && GetHandle( ) == message.hwnd )
        {
            InvalidateRect( true );
        }
    }

    SplitContainer::SplitContainer( ) : divider_( *this )
    {
        firstPanel_.SetParent( this );
        secondPanel_.SetParent( this );
        divider_.SetParent( this );
    }

    SplitContainer::~SplitContainer( )
    {
        destroying_ = true;
        EndDrag( );
    }

    void SplitContainer::EndDrag( )
    {
        dragging_ = false;
        if ( IsHandleCreated( ) && ::GetCapture( ) == GetHandle( ) )
        {
            ::ReleaseCapture( );
        }
    }

    int SplitContainer::ClampSplitterPosition( long long value, HWND handle ) const
    {
        RECT bounds{};
        if ( !::GetClientRect( handle, &bounds ) )
        {
            ThrowLastOSError( );
        }
        const int axis = orientation_ == SplitOrientation::Vertical ? bounds.right : bounds.bottom;
        const int available = ( std::max )( 0, axis - ( std::min )( splitterWidth_, axis ) );
        const int minimum = ( std::min )( firstMinimum_, available );
        const int maximum = ( std::max )( minimum, available - ( std::min )( secondMinimum_, available ) );
        return static_cast< int >( ( std::clamp )( value, static_cast< long long >( minimum ),
            static_cast< long long >( maximum ) ) );
    }

    void SplitContainer::SetPanelCollapsed( bool first, bool value )
    {
        if ( changingCollapse_ )
        {
            throw std::logic_error( "Reentrant panel collapse is not supported" );
        }
        bool& collapsed = first ? firstCollapsed_ : secondCollapsed_;
        if ( collapsed == value && !collapseUpdatePending_ )
        {
            return;
        }
        if ( value && ( first ? secondCollapsed_ : firstCollapsed_ ) )
        {
            throw std::logic_error( "Both split panels cannot be collapsed" );
        }
        struct Guard
        {
            bool& active;
            explicit Guard( bool& flag ) : active( flag ) { active = true; }
            ~Guard( ) noexcept { active = false; }
        } guard( changingCollapse_ );
        if ( value )
        {
            EndDrag( );
        }
        collapsed = value;
        collapseUpdatePending_ = true;
        firstPanel_.SetVisible( !firstCollapsed_ );
        secondPanel_.SetVisible( !secondCollapsed_ );
        divider_.SetVisible( !firstCollapsed_ && !secondCollapsed_ );
        PerformLayout( );
        InvalidateRect( true );
        collapseUpdatePending_ = false;
    }

    void SplitContainer::SetPanel1Collapsed( bool value )
    {
        SetPanelCollapsed( true, value );
    }

    void SplitContainer::SetPanel2Collapsed( bool value )
    {
        SetPanelCollapsed( false, value );
    }

    void SplitContainer::SetOrientation( SplitOrientation value )
    {
        if ( value != SplitOrientation::Vertical && value != SplitOrientation::Horizontal )
        {
            throw std::invalid_argument( "Invalid split orientation" );
        }
        if ( orientation_ != value )
        {
            EndDrag( );
            orientation_ = value;
            PerformLayout( );
            InvalidateRect( true );
        }
    }

    void SplitContainer::SetSplitterDistance( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Splitter distance must be nonnegative" );
        }
        if ( distance_ != value )
        {
            distance_ = value;
            PerformLayout( );
            InvalidateRect( true );
        }
    }

    RECT SplitContainer::SplitterRectangle( ) const noexcept
    {
        if ( !IsHandleCreated( ) || !divider_.IsHandleCreated( ) ||
            firstCollapsed_ || secondCollapsed_ )
        {
            return RECT{};
        }
        const auto& position = divider_.Position( );
        const auto& size = divider_.Size( );
        auto end = []( int start, int length )
            {
                return static_cast< LONG >( ( std::clamp )( static_cast< long long >( start ) + length,
                    static_cast< long long >( ( std::numeric_limits<LONG>::min )( ) ),
                    static_cast< long long >( ( std::numeric_limits<LONG>::max )( ) ) ) );
            };
        return RECT{ position.X( ), position.Y( ), end( position.X( ), size.Width( ) ),
            end( position.Y( ), size.Height( ) ) };
    }

    void SplitContainer::SetSplitterWidth( int value )
    {
        if ( value <= 0 )
        {
            throw std::invalid_argument( "Splitter width must be positive" );
        }
        if ( splitterWidth_ != value )
        {
            splitterWidth_ = value;
            PerformLayout( );
            InvalidateRect( true );
        }
    }

    void SplitContainer::SetIsSplitterFixed( bool value )
    {
        if ( fixed_ != value )
        {
            divider_.SetTabStop( !value );
            fixed_ = value;
            if ( fixed_ )
            {
                EndDrag( );
            }
        }
    }

    void SplitContainer::SetSplitterIncrement( int value )
    {
        if ( value <= 0 )
        {
            throw std::invalid_argument( "Splitter increment must be positive" );
        }
        splitterIncrement_ = value;
    }

    void SplitContainer::SetPanel1MinSize( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Panel minimum must be nonnegative" );
        }
        if ( firstMinimum_ != value )
        {
            firstMinimum_ = value;
            PerformLayout( );
            InvalidateRect( true );
        }
    }

    void SplitContainer::SetPanel2MinSize( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Panel minimum must be nonnegative" );
        }
        if ( secondMinimum_ != value )
        {
            secondMinimum_ = value;
            PerformLayout( );
            InvalidateRect( true );
        }
    }

    bool SplitContainer::DoLayoutChildren( const RECT& clientBounds )
    {
        if ( destroying_ )
        {
            return true;
        }
        const int width = static_cast< int >( ( std::clamp )(
            static_cast< long long >( clientBounds.right ) - clientBounds.left, 0LL,
            static_cast< long long >( ( std::numeric_limits<int>::max )( ) ) ) );
        const int height = static_cast< int >( ( std::clamp )(
            static_cast< long long >( clientBounds.bottom ) - clientBounds.top, 0LL,
            static_cast< long long >( ( std::numeric_limits<int>::max )( ) ) ) );
        if ( firstCollapsed_ || secondCollapsed_ )
        {
            effectiveDistance_ = 0;
            effectiveWidth_ = 0;
            auto& panel = firstCollapsed_ ? secondPanel_ : firstPanel_;
            if ( panel.Position( ).X( ) != 0 || panel.Position( ).Y( ) != 0 ||
                panel.Size( ).Width( ) != width || panel.Size( ).Height( ) != height )
            {
                MoveChildForLayout( panel, 0, 0, width, height );
            }
            return true;
        }
        const bool vertical = orientation_ == SplitOrientation::Vertical;
        const int axis = vertical ? width : height;
        const int divider = ( std::min )( splitterWidth_, axis );
        const int available = axis - divider;
        const int minimum = ( std::min )( firstMinimum_, available );
        const int maximum = ( std::max )( minimum, available - ( std::min )( secondMinimum_, available ) );
        const int distance = ( std::clamp )( distance_, minimum, maximum );
        effectiveDistance_ = distance;
        effectiveWidth_ = divider;
        auto handle = GetHandle( );
        auto arrange = [ this ]( Panel& panel, int x, int y, int panelWidth, int panelHeight )
            {
                if ( panel.Position( ).X( ) != x || panel.Position( ).Y( ) != y ||
                    panel.Size( ).Width( ) != panelWidth || panel.Size( ).Height( ) != panelHeight )
                {
                    MoveChildForLayout( panel, x, y, panelWidth, panelHeight );
                }
            };
        arrange( firstPanel_, 0, 0, vertical ? distance : width, vertical ? height : distance );
        if ( !IsHandleCreated( ) || GetHandle( ) != handle || IsLayoutSuspended( ) )
        {
            return true;
        }
        arrange( secondPanel_, vertical ? distance + divider : 0, vertical ? 0 : distance + divider,
            vertical ? available - distance : width, vertical ? height : available - distance );
        if ( !IsHandleCreated( ) || GetHandle( ) != handle || IsLayoutSuspended( ) )
        {
            return true;
        }
        arrange( divider_, vertical ? distance : 0, vertical ? 0 : distance,
            vertical ? divider : width, vertical ? height : divider );
        return true;
    }

    void SplitContainer::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing native split containers is not supported" );
    }

    void SplitContainer::HandleMessage( Message& message )
    {
        if ( message.message == WM_CAPTURECHANGED )
        {
            dragging_ = false;
        }
        Base::HandleMessage( message );
        if ( message.message == WM_GETDLGCODE && !message.handled && !fixed_ &&
            !firstCollapsed_ && !secondCollapsed_ )
        {
            message.handled = true;
            message.result = DLGC_WANTARROWS;
        }
    }

    void SplitContainer::DoOnMouseLeftButtonDown( Message& message )
    {
        Base::DoOnMouseLeftButtonDown( message );
        if ( message.handled || fixed_ || firstCollapsed_ || secondCollapsed_ ||
            !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        const int coordinate = orientation_ == SplitOrientation::Vertical ?
            GET_X_LPARAM( message.lParam ) : GET_Y_LPARAM( message.lParam );
        if ( coordinate >= effectiveDistance_ && coordinate - effectiveDistance_ < effectiveWidth_ )
        {
            dragOffset_ = coordinate - effectiveDistance_;
            ::SetCapture( message.hwnd );
            if ( ::GetCapture( ) != message.hwnd )
            {
                throw std::runtime_error( "Unable to capture the splitter" );
            }
            dragging_ = true;
            message.handled = true;
            message.result = 0;
        }
    }

    void SplitContainer::DoOnMouseMove( Message& message )
    {
        Base::DoOnMouseMove( message );
        if ( !message.handled && dragging_ && ::GetCapture( ) == message.hwnd )
        {
            const int coordinate = orientation_ == SplitOrientation::Vertical ?
                GET_X_LPARAM( message.lParam ) : GET_Y_LPARAM( message.lParam );
            SetSplitterDistance( ClampSplitterPosition( coordinate - dragOffset_, message.hwnd ) );
            message.handled = true;
            message.result = 0;
        }
    }

    void SplitContainer::DoOnMouseLeftButtonUp( Message& message )
    {
        Base::DoOnMouseLeftButtonUp( message );
        if ( dragging_ )
        {
            EndDrag( );
            message.handled = true;
            message.result = 0;
        }
    }

    void SplitContainer::DoOnCancelMode( Message& message )
    {
        Base::DoOnCancelMode( message );
        EndDrag( );
    }

    void SplitContainer::DoOnSetCursor( Message& message )
    {
        Base::DoOnSetCursor( message );
        if ( message.handled || fixed_ || firstCollapsed_ || secondCollapsed_ ||
            LOWORD( message.lParam ) != HTCLIENT || !IsHandleCreated( ) ||
            GetHandle( ) != message.hwnd )
        {
            return;
        }
        POINT point{};
        if ( !::GetCursorPos( &point ) || !::ScreenToClient( message.hwnd, &point ) )
        {
            ThrowLastOSError( );
        }
        const int coordinate = orientation_ == SplitOrientation::Vertical ? point.x : point.y;
        if ( coordinate >= effectiveDistance_ && coordinate - effectiveDistance_ < effectiveWidth_ )
        {
            auto cursor = ::LoadCursorW( nullptr,
                orientation_ == SplitOrientation::Vertical ? IDC_SIZEWE : IDC_SIZENS );
            if ( !cursor )
            {
                throw std::runtime_error( "Unable to load splitter cursor" );
            }
            ::SetCursor( cursor );
            message.handled = true;
            message.result = TRUE;
        }
    }

    void SplitContainer::DoOnKeyDown( Message& message )
    {
        Base::DoOnKeyDown( message );
        if ( message.handled || fixed_ || firstCollapsed_ || secondCollapsed_ ||
            !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        const bool vertical = orientation_ == SplitOrientation::Vertical;
        const bool decrease = message.wParam == ( vertical ? VK_LEFT : VK_UP );
        const bool increase = message.wParam == ( vertical ? VK_RIGHT : VK_DOWN );
        if ( decrease || increase )
        {
            const auto delta = static_cast< long long >( splitterIncrement_ ) * ( increase ? 1 : -1 );
            SetSplitterDistance( ClampSplitterPosition( effectiveDistance_ + delta, message.hwnd ) );
            message.handled = true;
            message.result = 0;
        }
    }
}