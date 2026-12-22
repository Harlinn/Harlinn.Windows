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
