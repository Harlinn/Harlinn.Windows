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
    // Splitter
    // --------------------------------------------------------------------
    Splitter::Splitter( )
    {
        SetSize( 3, 3 );
        SetDock( DockStyle::Left );
    }

    Splitter::~Splitter( )
    {
        EndDrag( );
    }

    DWORD Splitter::GetStyleEx( ) const
    {
        return Control::GetStyleEx( );
    }

    void Splitter::SetMinSize( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Splitter minimum must be nonnegative" );
        }
        minSize_ = value;
    }

    void Splitter::SetMinExtra( int value )
    {
        if ( value < 0 )
        {
            throw std::invalid_argument( "Splitter extra space must be nonnegative" );
        }
        minExtra_ = value;
    }

    Control* Splitter::FindTarget( ) const
    {
        auto* parent = Parent( );
        const auto dock = Dock( );
        if ( !parent || !IsHandleCreated( ) || !Visible( ) || !Enabled( ) ||
            ( dock != DockStyle::Left && dock != DockStyle::Right &&
                dock != DockStyle::Top && dock != DockStyle::Bottom ) )
        {
            return nullptr;
        }
        const long long x = Position( ).X( );
        const long long y = Position( ).Y( );
        const long long right = x + Size( ).Width( );
        const long long bottom = y + Size( ).Height( );
        const auto& children = parent->Controls( );
        for ( size_t i = 0; i < children.Count( ); ++i )
        {
            auto* child = children.At( i );
            if ( child == this || child->Dock( ) != dock || !child->LocallyVisible( ) ||
                !child->IsHandleCreated( ) )
            {
                continue;
            }
            const long long cx = child->Position( ).X( );
            const long long cy = child->Position( ).Y( );
            const long long cr = cx + child->Size( ).Width( );
            const long long cb = cy + child->Size( ).Height( );
            const bool verticalOverlap = cy < bottom && cb > y;
            const bool horizontalOverlap = cx < right && cr > x;
            if ( ( dock == DockStyle::Left && cr == x && verticalOverlap ) ||
                ( dock == DockStyle::Right && cx == right && verticalOverlap ) ||
                ( dock == DockStyle::Top && cb == y && horizontalOverlap ) ||
                ( dock == DockStyle::Bottom && cy == bottom && horizontalOverlap ) )
            {
                return child;
            }
        }
        return nullptr;
    }

    void Splitter::EndDrag( )
    {
        dragging_ = false;
        dragTarget_ = nullptr;
        dragParent_ = nullptr;
        dragDock_ = DockStyle::None;
        if ( IsHandleCreated( ) && ::GetCapture( ) == GetHandle( ) )
        {
            ::ReleaseCapture( );
        }
    }

    void Splitter::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing native splitters is not supported" );
    }

    void Splitter::HandleMessage( Message& message )
    {
        if ( message.message == WM_CAPTURECHANGED )
        {
            dragging_ = false;
            dragTarget_ = nullptr;
            dragParent_ = nullptr;
            dragDock_ = DockStyle::None;
        }
        else if ( message.message == WM_DESTROY ||
            ( ( message.message == WM_ENABLE || message.message == WM_SHOWWINDOW ) && !message.wParam ) ||
            ( message.message == WM_WINDOWPOSCHANGING && message.lParam &&
                ( reinterpret_cast< const WINDOWPOS* >( message.lParam )->flags & SWP_HIDEWINDOW ) ) )
        {
            EndDrag( );
        }
        Base::HandleMessage( message );
    }

    void Splitter::DoOnMouseLeftButtonDown( Message& message )
    {
        Base::DoOnMouseLeftButtonDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        auto* target = FindTarget( );
        if ( !target )
        {
            return;
        }
        const auto dock = Dock( );
        const int offset = dock == DockStyle::Left || dock == DockStyle::Right ? GET_X_LPARAM( message.lParam ) : GET_Y_LPARAM( message.lParam );
        const auto targetHandle = target->GetHandle( );
        const auto parentHandle = Parent( )->GetHandle( );
        ::SetCapture( message.hwnd );
        if ( ::GetCapture( ) != message.hwnd )
        {
            throw std::runtime_error( "Unable to capture the splitter" );
        }
        if ( !IsHandleCreated( ) || GetHandle( ) != message.hwnd || FindTarget( ) != target ||
            !Parent( ) || !Parent( )->IsHandleCreated( ) || Parent( )->GetHandle( ) != parentHandle ||
            Dock( ) != dock )
        {
            if ( ::GetCapture( ) == message.hwnd )
            {
                ::ReleaseCapture( );
            }
            return;
        }
        dragOffset_ = offset;
        dragTarget_ = targetHandle;
        dragParent_ = parentHandle;
        dragDock_ = dock;
        dragging_ = true;
        message.handled = true;
        message.result = 0;
    }

    void Splitter::DoOnMouseMove( Message& message )
    {
        Base::DoOnMouseMove( message );
        if ( message.handled || !dragging_ || ::GetCapture( ) != message.hwnd ||
            !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        auto* target = FindTarget( );
        auto* parent = Parent( );
        if ( !target || target->GetHandle( ) != dragTarget_ || !parent || !parent->IsHandleCreated( ) ||
            parent->GetHandle( ) != dragParent_ || Dock( ) != dragDock_ )
        {
            EndDrag( );
            return;
        }
        RECT bounds{};
        if ( !::GetClientRect( parent->GetHandle( ), &bounds ) ) 
        {
            ThrowLastOSError( );
        }
        const auto dock = Dock( );
        const bool horizontal = dock == DockStyle::Left || dock == DockStyle::Right;
        const bool leading = dock == DockStyle::Left || dock == DockStyle::Top;
        const long long coordinate = horizontal ? GET_X_LPARAM( message.lParam ) : GET_Y_LPARAM( message.lParam );
        const long long current = horizontal ? target->Size( ).Width( ) : target->Size( ).Height( );
        const long long position = horizontal ? Position( ).X( ) : Position( ).Y( );
        const long long thickness = horizontal ? Size( ).Width( ) : Size( ).Height( );
        const long long limit = horizontal ? bounds.right : bounds.bottom;
        const long long space = leading ? limit - position - thickness : position;
        const long long maximum = ( std::max )( static_cast< long long >( minSize_ ), current + space - minExtra_ );
        const long long requested = current + ( coordinate - dragOffset_ ) * ( leading ? 1 : -1 );

        const int size = static_cast< int >( ( std::clamp )( requested, static_cast< long long >( minSize_ ), ( std::min )( maximum, static_cast< long long >( ( std::numeric_limits<int>::max )( ) ) ) ) );
        if ( size != current )
        {
            if ( horizontal )
            {
                target->SetSize( size, target->Size( ).Height( ) );
            }
            else
            {
                target->SetSize( target->Size( ).Width( ), size );
            }
        }
        message.handled = true;
        message.result = 0;
    }

    void Splitter::DoOnMouseLeftButtonUp( Message& message )
    {
        Base::DoOnMouseLeftButtonUp( message );
        if ( dragging_ )
        {
            EndDrag( );
            message.handled = true;
            message.result = 0;
        }
    }

    void Splitter::DoOnCancelMode( Message& message )
    {
        Base::DoOnCancelMode( message );
        EndDrag( );
    }

    void Splitter::DoOnSetCursor( Message& message )
    {
        Base::DoOnSetCursor( message );
        if ( message.handled || LOWORD( message.lParam ) != HTCLIENT || !FindTarget( ) )
        {
            return;
        }
        const auto dock = Dock( );
        auto cursor = ::LoadCursorW( nullptr, dock == DockStyle::Left || dock == DockStyle::Right ? IDC_SIZEWE : IDC_SIZENS );
        if ( !cursor )
        {
            throw std::runtime_error( "Unable to load splitter cursor" );
        }
        ::SetCursor( cursor );
        message.handled = true;
        message.result = TRUE;
    }

}