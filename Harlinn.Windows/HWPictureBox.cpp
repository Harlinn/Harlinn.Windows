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
    // PictureBox
    // --------------------------------------------------------------------
    PictureBox::PictureBox( )
    {
        SetTabStop( false );
    }

    void PictureBox::SetBitmap( HBITMAP bitmap )
    {
        BITMAP details{};
        if ( bitmap && ( ::GetObjectW( bitmap, sizeof( details ), &details ) != sizeof( details ) ||
            details.bmWidth <= 0 || details.bmHeight <= 0 ) )
        {
            throw std::invalid_argument( "A valid bitmap is required" );
        }
        if ( bitmap_ != bitmap )
        {
            bitmap_ = bitmap;
            if ( IsHandleCreated( ) ) ::InvalidateRect( GetHandle( ), nullptr, TRUE );
        }
    }

    void PictureBox::SetSizeMode( PictureBoxSizeMode mode )
    {
        if ( mode != PictureBoxSizeMode::Normal && mode != PictureBoxSizeMode::Stretch &&
            mode != PictureBoxSizeMode::Zoom )
        {
            throw std::invalid_argument( "Invalid picture box size mode" );
        }
        if ( sizeMode_ != mode )
        {
            sizeMode_ = mode;
            if ( IsHandleCreated( ) ) ::InvalidateRect( GetHandle( ), nullptr, TRUE );
        }
    }

    void PictureBox::DrawBitmap( HDC dc )
    {
        RECT client{};
        if ( !dc || !::GetClientRect( GetHandle( ), &client ) ||
            !::FillRect( dc, &client, ::GetSysColorBrush( COLOR_WINDOW ) ) )
        {
            throw std::runtime_error( "Unable to paint picture box background" );
        }
        if ( !bitmap_ || client.right <= 0 || client.bottom <= 0 ) return;
        BITMAP details{};
        if ( ::GetObjectW( bitmap_, sizeof( details ), &details ) != sizeof( details ) )
        {
            throw std::runtime_error( "Picture box bitmap is no longer valid" );
        }
        auto memory = ::CreateCompatibleDC( dc );
        if ( !memory ) throw std::runtime_error( "Unable to create picture box drawing context" );
        auto previous = ::SelectObject( memory, bitmap_ );
        if ( !previous || previous == HGDI_ERROR )
        {
            ::DeleteDC( memory );
            throw std::runtime_error( "Unable to select picture box bitmap" );
        }
        int width = details.bmWidth;
        int height = details.bmHeight;
        int x = 0;
        int y = 0;
        if ( sizeMode_ == PictureBoxSizeMode::Stretch )
        {
            width = client.right;
            height = client.bottom;
        }
        else if ( sizeMode_ == PictureBoxSizeMode::Zoom )
        {
            if ( static_cast< long long >( client.right ) * height <=
                static_cast< long long >( client.bottom ) * width )
            {
                height = static_cast< int >( static_cast< long long >( height ) * client.right / width );
                width = client.right;
            }
            else
            {
                width = static_cast< int >( static_cast< long long >( width ) * client.bottom / height );
                height = client.bottom;
            }
            width = ( std::max )( width, 1 );
            height = ( std::max )( height, 1 );
            x = ( client.right - width ) / 2;
            y = ( client.bottom - height ) / 2;
        }
        auto drawn = ::StretchBlt( dc, x, y, width, height, memory, 0, 0,
            details.bmWidth, details.bmHeight, SRCCOPY );
        ::SelectObject( memory, previous );
        ::DeleteDC( memory );
        if ( !drawn ) throw std::runtime_error( "Unable to draw picture box bitmap" );
    }

    void PictureBox::HandleMessage( Message& message )
    {
        if ( message.message == WM_PRINTCLIENT )
        {
            DrawBitmap( reinterpret_cast< HDC >( message.wParam ) );
            message.handled = true;
            message.result = 0;
        }
        else
        {
            Base::HandleMessage( message );
        }
    }

    void PictureBox::DoOnPaint( Message& message )
    {
        Base::DoOnPaint( message );
        if ( !message.handled )
        {
            PAINTSTRUCT paint{};
            auto dc = ::BeginPaint( message.hwnd, &paint );
            try
            {
                DrawBitmap( dc );
            }
            catch ( ... )
            {
                ::EndPaint( message.hwnd, &paint );
                throw;
            }
            ::EndPaint( message.hwnd, &paint );
            message.handled = true;
            message.result = 0;
        }
    }

    void PictureBox::DoOnSize( Message& message )
    {
        Base::DoOnSize( message );
        ::InvalidateRect( message.hwnd, nullptr, TRUE );
    }

    void PictureBox::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Picture boxes cannot subclass existing windows" );
    }

}