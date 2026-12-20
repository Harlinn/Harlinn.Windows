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
    // TableLayoutPanel
    // --------------------------------------------------------------------
    TableLayoutPanel::TableLayoutPanel( ) = default;

    void TableLayoutPanel::SetColumnCount( int value )
    {
        if ( value <= 0 )
        {
            throw std::invalid_argument( "Table column count must be positive" );
        }
        if ( columnCount_ != value )
        {
            columnCount_ = value;
            std::erase_if( columnStyles_, [ value ]( const TrackStyle& style )
                {
                    return style.index >= value;
                } );
            PerformLayout( );
        }
    }

    void TableLayoutPanel::SetRowCount( int value )
    {
        if ( value <= 0 )
        {
            throw std::invalid_argument( "Table row count must be positive" );
        }
        if ( rowCount_ != value )
        {
            rowCount_ = value;
            std::erase_if( rowStyles_, [ value ]( const TrackStyle& style )
                {
                    return style.index >= value;
                } );
            PerformLayout( );
        }
    }

    void TableLayoutPanel::SetTrackStyle( std::vector<TrackStyle>& styles, int count, int index, TableSizeMode mode, int value )
    {
        if ( index < 0 || index >= count )
        {
            throw std::out_of_range( "Invalid table track index" );
        }
        if ( ( mode != TableSizeMode::Absolute && mode != TableSizeMode::Weighted ) ||
            value < 0 || ( mode == TableSizeMode::Weighted && value == 0 ) )
        {
            throw std::invalid_argument( "Invalid table track style" );
        }
        auto it = std::lower_bound( styles.begin( ), styles.end( ), index, []( const TrackStyle& style, int position ) { return style.index < position; } );
        const bool present = it != styles.end( ) && it->index == index;
        if ( mode == TableSizeMode::Weighted && value == 1 )
        {
            if ( !present )
            {
                return;
            }
            styles.erase( it );
        }
        else if ( present )
        {
            if ( it->mode == mode && it->value == value )
            {
                return;
            }
            it->mode = mode;
            it->value = value;
        }
        else
        {
            styles.insert( it, TrackStyle{ index, mode, value } );
        }
        PerformLayout( );
    }

    TableTrackSize TableLayoutPanel::GetTrackStyle( const std::vector<TrackStyle>& styles, int count, int index )
    {
        if ( index < 0 || index >= count )
        {
            throw std::out_of_range( "Invalid table track index" );
        }
        auto it = std::lower_bound( styles.begin( ), styles.end( ), index, []( const TrackStyle& style, int position ) { return style.index < position; } );
        return it != styles.end( ) && it->index == index ? TableTrackSize{ it->mode, it->value } : TableTrackSize{};
    }

    TableTrackSize TableLayoutPanel::ColumnStyle( int index ) const
    {
        return GetTrackStyle( columnStyles_, columnCount_, index );
    }

    void TableLayoutPanel::SetColumnStyle( int index, TableSizeMode mode, int value )
    {
        SetTrackStyle( columnStyles_, columnCount_, index, mode, value );
    }

    TableTrackSize TableLayoutPanel::RowStyle( int index ) const
    {
        return GetTrackStyle( rowStyles_, rowCount_, index );
    }

    void TableLayoutPanel::SetRowStyle( int index, TableSizeMode mode, int value )
    {
        SetTrackStyle( rowStyles_, rowCount_, index, mode, value );
    }

    std::vector<int> TableLayoutPanel::CalculateBoundaries( size_t extent, size_t count,
        size_t needed, const std::vector<TrackStyle>& styles )
    {
        using Amount = std::uint64_t;
        Amount fixed = 0;
        Amount weight = static_cast< Amount >( count );
        for ( const auto& style : styles )
        {
            --weight;
            if ( style.mode == TableSizeMode::Absolute )
            {
                fixed = ( std::min )( static_cast< Amount >( extent ),
                    fixed + static_cast< Amount >( style.value ) );
            }
            else
            {
                if ( weight > ( std::numeric_limits<Amount>::max )( ) - style.value )
                {
                    throw std::overflow_error( "Table track weights overflow" );
                }
                weight += static_cast< Amount >( style.value );
            }
        }
        const Amount available = static_cast< Amount >( extent ) - fixed;
        Amount assigned = 0;
        if ( weight )
        {
            assigned = ( static_cast< Amount >( count ) - styles.size( ) ) * ( available / weight );
            for ( const auto& style : styles )
            {
                if ( style.mode == TableSizeMode::Weighted )
                {
                    assigned += available * static_cast< Amount >( style.value ) / weight;
                }
            }
        }
        Amount extra = weight ? available - assigned : 0;
        Amount fixedLeft = fixed;
        std::vector<int> result;
        result.reserve( needed + 1 );
        result.push_back( 0 );
        size_t styleIndex = 0;
        for ( size_t index = 0; index < needed; ++index )
        {
            const TrackStyle* style = nullptr;
            if ( styleIndex < styles.size( ) && static_cast< size_t >( styles[ styleIndex ].index ) == index )
            {
                style = &styles[ styleIndex++ ];
            }
            Amount size = 0;
            if ( style && style->mode == TableSizeMode::Absolute )
            {
                size = ( std::min )( fixedLeft, static_cast< Amount >( style->value ) );
                fixedLeft -= size;
            }
            else if ( weight )
            {
                const Amount trackWeight = style ? static_cast< Amount >( style->value ) : 1;
                size = available * trackWeight / weight;
                if ( extra )
                {
                    ++size;
                    --extra;
                }
            }
            result.push_back( result.back( ) + static_cast< int >( size ) );
        }
        return result;
    }

    bool TableLayoutPanel::DoLayoutChildren( const RECT& clientBounds )
    {
        std::vector<Control*> children;
        children.reserve( Controls( ).Count( ) );
        for ( size_t index = 0; index < Controls( ).Count( ); ++index )
        {
            auto* child = Controls( ).At( index );
            if ( child->LocallyVisible( ) )
            {
                children.push_back( child );
            }
        }
        const auto columns = static_cast< size_t >( columnCount_ );
        const auto requiredRows = children.size( ) / columns + ( children.size( ) % columns != 0 );
        const auto rows = ( std::max )( static_cast< size_t >( rowCount_ ), requiredRows );
        const auto bounds = PaddedClientBounds( clientBounds );
        const auto maxDimension = static_cast< long long >( ( std::numeric_limits<int>::max )( ) );
        const auto width = static_cast< size_t >( ( std::clamp )(
            static_cast< long long >( bounds.right ) - bounds.left, 0LL, maxDimension ) );
        const auto height = static_cast< size_t >( ( std::clamp )(
            static_cast< long long >( bounds.bottom ) - bounds.top, 0LL, maxDimension ) );
        const auto columnBounds = CalculateBoundaries( width, columns,
            ( std::min )( columns, children.size( ) ), columnStyles_ );
        const auto rowBounds = CalculateBoundaries( height, rows, requiredRows, rowStyles_ );
        auto handle = GetHandle( );
        for ( size_t index = 0; index < children.size( ); ++index )
        {
            auto* child = children[ index ];
            if ( !Controls( ).Contains( child ) || !child->LocallyVisible( ) )
            {
                continue;
            }
            const auto column = index % columns;
            const auto row = index / columns;
            const auto margin = child->Margin( );
            const int cellWidth = columnBounds[ column + 1 ] - columnBounds[ column ];
            const int cellHeight = rowBounds[ row + 1 ] - rowBounds[ row ];
            const int left = ( std::min )( cellWidth, margin.left );
            const int top = ( std::min )( cellHeight, margin.top );
            const int right = ( std::min )( cellWidth - left, margin.right );
            const int bottom = ( std::min )( cellHeight - top, margin.bottom );
            const int x = bounds.left + columnBounds[ column ] + left;
            const int y = bounds.top + rowBounds[ row ] + top;
            const int childWidth = cellWidth - left - right;
            const int childHeight = cellHeight - top - bottom;
            if ( child->Position( ).X( ) != x || child->Position( ).Y( ) != y ||
                child->Size( ).Width( ) != childWidth || child->Size( ).Height( ) != childHeight )
            {
                MoveChildForLayout( *child, x, y, childWidth, childHeight );
            }
            if ( !IsHandleCreated( ) || GetHandle( ) != handle || IsLayoutSuspended( ) )
            {
                break;
            }
        }
        return true;
    }
}