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
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD TextEdit::GetStyle( ) const
    {
        return Base::GetStyle( ) | static_cast< UInt32 >( editStyle_ );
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
            if ( !SendMessage( EM_GETCUEBANNER, reinterpret_cast< WPARAM >( buffer.data( ) ),
                static_cast< LPARAM >( capacity ) ) )
            {
                throw std::runtime_error( "Unable to read edit control cue banner" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) ) throw std::runtime_error( "Cue banner was not terminated" );
            auto length = static_cast< size_t >( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast< size_t >( ( std::numeric_limits<int>::max )( ) ) / 2 )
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
            reinterpret_cast< LPARAM >( text ) ) )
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
        int lineLength = static_cast< int >( SendMessage( EM_LINELENGTH, static_cast< WPARAM >( lineIndex ) ) );
        WideString text = Text( );
        auto start = static_cast< size_t >( lineIndex );
        auto length = static_cast< size_t >( lineLength );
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
        SendMessage( EM_SETSEL, 0, static_cast< LPARAM >( -1 ) );
        return *this;
    }

    WideString TextEdit::SelectedText( ) const
    {
        auto selection = Selection( );
        auto text = Text( );
        auto start = static_cast< size_t >( selection.Start( ) );
        auto end = static_cast< size_t >( selection.End( ) );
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
        SendMessage( EM_REPLACESEL, TRUE, reinterpret_cast< LPARAM >( text.c_str( ) ) );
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
        if ( theText && theText[ 0 ] )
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
        if ( theText && theText[ 0 ] )
        {
            WideString s( theText );
            Append( s );
        }
        return *this;
    }
}