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
    // Panel
    // --------------------------------------------------------------------
    Panel::Panel( )
    {
        SetTabStop( false );
    }

    void Panel::SetPadding( const LayoutInsets& value )
    {
        if ( value.left < 0 || value.top < 0 || value.right < 0 || value.bottom < 0 )
        {
            throw std::invalid_argument( "Layout padding must be nonnegative" );
        }
        if ( padding_ != value )
        {
            padding_ = value;
            PerformLayout( );
        }
    }

    RECT Panel::PaddedClientBounds( const RECT& clientBounds ) const noexcept
    {
        RECT result = clientBounds;
        result.left = static_cast< LONG >( ( std::min )( static_cast< long long >( result.right ), static_cast< long long >( result.left ) + padding_.left ) );
        result.top = static_cast< LONG >( ( std::min )( static_cast< long long >( result.bottom ), static_cast< long long >( result.top ) + padding_.top ) );
        result.right = static_cast< LONG >( ( std::max )( static_cast< long long >( result.left ), static_cast< long long >( result.right ) - padding_.right ) );
        result.bottom = static_cast< LONG >( ( std::max )( static_cast< long long >( result.top ), static_cast< long long >( result.bottom ) - padding_.bottom ) );
        return result;
    }

    DWORD Panel::GetStyle( ) const
    {
        return Base::GetStyle( ) | WS_CLIPCHILDREN;
    }

    DWORD Panel::GetStyleEx( ) const
    {
        return Base::GetStyleEx( ) | WS_EX_CONTROLPARENT;
    }

    void Panel::DoOnEraseBackground( Message& message )
    {
        Base::DoOnEraseBackground( message );
        if ( !message.handled )
        {
            RECT bounds{};
            if ( !::GetClientRect( message.hwnd, &bounds ) || !::FillRect( reinterpret_cast< HDC >( message.wParam ), &bounds, ::GetSysColorBrush( COLOR_BTNFACE ) ) )
            {
                throw std::runtime_error( "Unable to paint panel background" );
            }
            message.handled = true;
            message.result = TRUE;
        }
    }
}