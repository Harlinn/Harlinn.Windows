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
    // FlowLayoutPanel
    // --------------------------------------------------------------------
    FlowLayoutPanel::FlowLayoutPanel( ) = default;

    void FlowLayoutPanel::SetDirection( FlowDirection direction )
    {
        switch ( direction )
        {
            case FlowDirection::LeftToRight:
            case FlowDirection::RightToLeft:
            case FlowDirection::TopDown:
            case FlowDirection::BottomUp:
                break;
            default:
                throw std::invalid_argument( "Invalid flow direction" );
        }
        if ( direction_ != direction )
        {
            direction_ = direction;
            PerformLayout( );
        }
    }

    void FlowLayoutPanel::SetWrapContents( bool value )
    {
        if ( wrapContents_ != value )
        {
            wrapContents_ = value;
            PerformLayout( );
        }
    }

    bool FlowLayoutPanel::DoLayoutChildren( const RECT& clientBounds )
    {
        const auto direction = direction_;
        const bool horizontal = direction == FlowDirection::LeftToRight || direction == FlowDirection::RightToLeft;
        const bool reverse = direction == FlowDirection::RightToLeft || direction == FlowDirection::BottomUp;
        const bool wrap = wrapContents_;
        const auto bounds = PaddedClientBounds( clientBounds );
        const long long clientWidth = ( std::max )( 0LL, static_cast< long long >( bounds.right ) - bounds.left );
        const long long clientHeight = ( std::max )( 0LL, static_cast< long long >( bounds.bottom ) - bounds.top );
        const long long available = horizontal ? clientWidth : clientHeight;
        const long long limit = static_cast< long long >( ( std::numeric_limits<int>::max )( ) ) * 2;
        auto toInt = []( long long value )
            {
                return static_cast< int >( ( std::clamp )( value,
                    static_cast< long long >( ( std::numeric_limits<int>::min )( ) ),
                    static_cast< long long >( ( std::numeric_limits<int>::max )( ) ) ) );
            };
        std::vector<Control*> children;
        children.reserve( Controls( ).Count( ) );
        for ( size_t index = 0; index < Controls( ).Count( ); ++index )
        {
            children.push_back( Controls( ).At( index ) );
        }
        auto handle = GetHandle( );
        long long primary = 0;
        long long secondary = 0;
        long long lineExtent = 0;
        bool lineHasChild = false;
        for ( auto* child : children )
        {
            if ( !Controls( ).Contains( child ) || !child->LocallyVisible( ) )
            {
                continue;
            }
            const long long width = ( std::max )( 0, child->Size( ).Width( ) );
            const long long height = ( std::max )( 0, child->Size( ).Height( ) );
            const auto margin = child->Margin( );
            const long long outerWidth = width + margin.left + margin.right;
            const long long outerHeight = height + margin.top + margin.bottom;
            const long long length = horizontal ? outerWidth : outerHeight;
            const long long thickness = horizontal ? outerHeight : outerWidth;
            if ( wrap && lineHasChild && primary + length > available )
            {
                primary = 0;
                secondary = ( std::min )( limit, secondary + lineExtent );
                lineExtent = 0;
                lineHasChild = false;
            }
            const long long position = reverse ? available - primary - length : primary;
            const int x = toInt( static_cast< long long >( bounds.left ) +
                ( horizontal ? position : secondary ) + margin.left );
            const int y = toInt( static_cast< long long >( bounds.top ) +
                ( horizontal ? secondary : position ) + margin.top );
            primary = ( std::min )( limit, primary + length );
            lineExtent = ( std::max )( lineExtent, thickness );
            lineHasChild = true;
            if ( child->Position( ).X( ) != x || child->Position( ).Y( ) != y )
            {
                child->SetPosition( x, y );
            }
            if ( !IsHandleCreated( ) || GetHandle( ) != handle || IsLayoutSuspended( ) )
            {
                break;
            }
        }
        return true;
    }
}