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
// MaskedTextBox
// --------------------------------------------------------------------
    MaskedTextBox::Editor::Editor( MaskedTextBox& owner ) : owner_( owner )
    {}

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
                const wchar_t character = static_cast< wchar_t >( message.wParam );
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
            wchar_t character = mask[ i ];
            if ( character < L' ' ) throw std::invalid_argument( "Mask contains a control character" );
            if ( character == L'\\' )
            {
                if ( ++i == mask.size( ) || mask[ i ] < L' ' )
                    throw std::invalid_argument( "Invalid mask escape" );
                positions.push_back( Position{ 0, mask[ i ], 0 } );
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
            if ( positions[ i ].kind ) positions[ i ].value = 0;
        size_t index = start;
        for ( wchar_t character : text )
        {
            if ( !character ) return false;
            while ( index < positions.size( ) && !positions[ index ].kind )
            {
                if ( skipLiterals_ && positions[ index ].literal == character ) break;
                ++index;
            }
            if ( index == positions.size( ) ) return false;
            auto& position = positions[ index ];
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
            if ( positions[ i ].value != positions_[ i ].value ) { changed = true; break; }
        positions_ = std::move( positions );
        const auto revision = changed ? ++valueRevision_ : valueRevision_;
        const auto selectionRevision = ++selectionRevision_;
        caret = index;
        auto handle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        RefreshEditor( );
        if ( selectionRevision == selectionRevision_ && handle && editor_.IsHandleCreated( ) &&
            editor_.GetHandle( ) == handle )
            editor_.SetSelection( Range( static_cast< UINT >( caret ), static_cast< UINT >( caret ) ) );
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
        size_t start = ( std::min )( static_cast< size_t >( selection.Start( ) ), positions_.size( ) );
        size_t end = ( std::min )( static_cast< size_t >( selection.End( ) ), positions_.size( ) );
        if ( start == end )
        {
            if ( backspace )
            {
                while ( start > 0 && !positions_[ start - 1 ].kind ) --start;
                if ( start > 0 ) --start;
            }
            else
            {
                while ( end < positions_.size( ) && !positions_[ end ].kind ) ++end;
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
        auto* destination = static_cast< wchar_t* >( ::GlobalLock( memory ) );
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
                auto* text = static_cast< const wchar_t* >( ::GlobalLock( data ) );
                if ( text )
                {
                    struct LockGuard { HGLOBAL handle; ~LockGuard( ) { ::GlobalUnlock( handle ); } } lock{ data };
                    const auto* end = std::find( text, text + count, L'\0' );
                    if ( end != text + count && static_cast< size_t >( end - text ) <= positions_.size( ) )
                        value.emplace( text, static_cast< size_t >( end - text ) );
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

}