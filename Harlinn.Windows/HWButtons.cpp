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
    // ButtonBase
    // --------------------------------------------------------------------
    class ButtonWindowClass : public Windows::WindowClass
    {
    public:
        typedef Windows::WindowClass Base;
        static WideString windowClassName;
        ButtonWindowClass( const Windows::WindowClass& existingClass );
    };

    WideString ButtonWindowClass::windowClassName = WideString( L"CommonButtonWindowClassName" );

    typedef SuperClassMessageDispatcher<Button> ButtonMessageDispatcher;
    WNDPROC ButtonMessageDispatcher::ControlProcedure;

    ButtonWindowClass::ButtonWindowClass( const Windows::WindowClass& existingClass )
        : Base( existingClass )
    {
        ButtonMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ButtonMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ButtonBase::ButtonBase( )
        : Base( ),
          autoEllipsis_( false )
    {}

    WindowClass* ButtonBase::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ButtonWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::button_class_name );
            auto newWindowClass = std::make_unique<ButtonWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ButtonBase::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

    bool ButtonBase::AutoEllipsis( ) const
    {
        return autoEllipsis_;
    }
    ButtonBase& ButtonBase::SetAutoEllipsis( bool value )
    {
        autoEllipsis_ = value;
        return *this;
    }



    void ButtonBase::DoOnSetEnabled( bool theValue )
    {
        Button_Enable( this->GetHandle( ), theValue );
    }

    ButtonBase& ButtonBase::Click( )
    {
        if ( Enabled( ) && Visible( ) )
        {
            if ( IsValid( ) )
            {
                SendMessage( BM_CLICK );
            }
            else
            {
                this->DoOnClick( );
            }
        }
        return *this;
    }

    const ButtonBase& ButtonBase::GetTextMargin( RECT& margin ) const
    {
        Button_GetTextMargin( GetHandle( ), &margin );
        return *this;
    }

    RECT ButtonBase::GetTextMargin( ) const
    {
        RECT margin = { 0, };
        Button_GetTextMargin( GetHandle( ), &margin );
        return margin;
    }


    ButtonBase& ButtonBase::SetTextMargin( const RECT& margin )
    {
        Button_SetTextMargin( GetHandle( ), &margin );
        return *this;
    }

    const ButtonBase& ButtonBase::GetIdealSize( SIZE& preferredSize ) const
    {
        Button_GetIdealSize( GetHandle( ), &preferredSize );
        return *this;
    }

    SIZE ButtonBase::GetIdealSize( ) const
    {
        SIZE result = { 0, };
        Button_GetIdealSize( GetHandle( ), &result );
        return result;
    }


    void ButtonBase::DoOnClick( )
    {
        OnClick( this );
    }

    void ButtonBase::DoOnCommand( Message& message )
    {
        WORD notificationCode = HIWORD( message.wParam );
        if ( ( notificationCode == BN_CLICKED ) && ( message.message == REFLECTED_WM_COMMAND ) )
        {
            this->DoOnClick( );
        }
        Base::DoOnCommand( message );
    }

    // --------------------------------------------------------------------
    // PushButtonBase
    // --------------------------------------------------------------------
    PushButtonBase::PushButtonBase( )
        : isDefault_( false )
    {}

    bool PushButtonBase::IsDefault( ) const
    {
        return isDefault_;
    }
    PushButtonBase& PushButtonBase::SetDefault( bool value )
    {
        if ( isDefault_ != value )
        {
            isDefault_ = value;
            if ( IsValid( ) )
            {
                this->DoOnSetDefault( value );
            }
            this->DoOnDefaultChanged( value );
        }
        return *this;
    }

    void PushButtonBase::DoOnSetDefault( bool theValue )
    {}
    void PushButtonBase::DoOnDefaultChanged( bool theValue )
    {
        OnDefaultChanged( this, theValue );
    }



    // --------------------------------------------------------------------
    // Button
    // --------------------------------------------------------------------
    Button::Button( )
        : Base( )
    {

    }

    DWORD Button::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~BS_TYPEMASK ) |
            ( IsDefault( ) ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON );
    }

    void Button::DoOnSetDefault( bool theValue )
    {
        Base::DoOnSetDefault( theValue );
        if ( IsValid( ) )
        {
            SendMessage( BM_SETSTYLE, theValue ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON, TRUE );
        }
    }


    // --------------------------------------------------------------------
    // DropDownButton
    // --------------------------------------------------------------------
    DropDownButton::DropDownButton( )
        : Base( ), popupMenu_( std::make_unique<PopupMenu>( ) )
    {}

    void DropDownButton::DoOnInitialize( )
    {
        Base::DoOnInitialize( );
    }


    DWORD DropDownButton::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~BS_TYPEMASK ) |
            ( IsDefault( ) ? BS_DEFSPLITBUTTON : BS_SPLITBUTTON );
    }

    PopupMenu* DropDownButton::Menu( ) const
    {
        return popupMenu_.get( );
    }

    void DropDownButton::DoOnSetDefault( bool theValue )
    {
        Base::DoOnSetDefault( theValue );
        if ( IsValid( ) )
        {
            SendMessage( BM_SETSTYLE, theValue ? BS_DEFSPLITBUTTON : BS_SPLITBUTTON, TRUE );
        }
    }

    void DropDownButton::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* nmhdr = reinterpret_cast< NMHDR* >( message.lParam );
            if ( nmhdr && nmhdr->code == BCN_DROPDOWN )
            {
                auto* nmbcdropdown = reinterpret_cast< NMBCDROPDOWN* >( nmhdr );
                POINT pt;
                pt.x = nmbcdropdown->rcButton.left;
                pt.y = nmbcdropdown->rcButton.bottom;
                ::ClientToScreen( nmbcdropdown->hdr.hwndFrom, &pt );

                popupMenu_->Show( *this, pt, nmbcdropdown->rcButton );
                message.handled = true;
                message.result = true;
            }
        }
    }


    // --------------------------------------------------------------------
    // CommandButton
    // --------------------------------------------------------------------
    CommandButton::CommandButton( )
        : Base( )
    {

    }

    DWORD CommandButton::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~BS_TYPEMASK ) |
            ( IsDefault( ) ? BS_DEFCOMMANDLINK : BS_COMMANDLINK );
    }

    void CommandButton::DoOnSetDefault( bool theValue )
    {
        Base::DoOnSetDefault( theValue );
        if ( IsValid( ) )
        {
            SendMessage( BM_SETSTYLE, theValue ? BS_DEFCOMMANDLINK : BS_COMMANDLINK, TRUE );
        }
    }



    // --------------------------------------------------------------------
    // StateButton
    // --------------------------------------------------------------------
    StateButton::StateButton( )
        : Base( ),
        checkState_( CheckState::Unchecked ),
        allowGrayed_( false )
    {

    }

    void StateButton::DoOnHandleCreated( )
    {
        Base::DoOnHandleCreated( );
        int check = int( checkState_ );
        Button_SetCheck( GetHandle( ), check );
    }

    void StateButton::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        checkState_ = static_cast< Windows::CheckState >( ::SendMessageW( GetHandle( ), BM_GETCHECK, 0, 0 ) );
    }

    void StateButton::HandleMessage( Message& message )
    {
        Base::HandleMessage( message );
        if ( !message.handled )
        {
            switch ( message.message )
            {
                case BM_SETCHECK:
                {
                    if ( IsSubClassed( ) )
                    {
                        message.result = ::DefSubclassProc( message.hwnd, message.message,
                            message.wParam, message.lParam );
                    }
                    else
                    {
                        message.result = ::CallWindowProcW( ButtonMessageDispatcher::ControlProcedure,
                            message.hwnd, message.message, message.wParam, message.lParam );
                    }
                    message.handled = true;
                    auto theCheckState = static_cast< Windows::CheckState >(
                        ::SendMessageW( message.hwnd, BM_GETCHECK, 0, 0 ) );
                    if ( checkState_ != theCheckState )
                    {
                        checkState_ = theCheckState;
                        this->DoOnCheckStateChanged( checkState_ );
                    }
                }
                break;
            }
        }
    }


    StateButton& StateButton::SetCheckState( Windows::CheckState theCheckState )
    {
        if ( theCheckState != Windows::CheckState::Unchecked &&
            theCheckState != Windows::CheckState::Checked &&
            theCheckState != Windows::CheckState::Indeterminate )
        {
            throw std::invalid_argument( "Invalid check state" );
        }
        if ( IsValid( ) )
        {
            int check = int( theCheckState );
            Button_SetCheck( GetHandle( ), check );
        }
        else
        {
            if ( checkState_ != theCheckState )
            {
                checkState_ = theCheckState;
                this->DoOnCheckStateChanged( checkState_ );
            }
        }
        return *this;
    }
    Windows::CheckState StateButton::CheckState( ) const
    {
        return checkState_;
    }

    bool StateButton::AllowGrayed( ) const
    {
        return allowGrayed_;
    }
    StateButton& StateButton::SetAllowGrayed( bool theValue )
    {
        if ( allowGrayed_ != theValue )
        {
            allowGrayed_ = theValue;
        }
        return *this;
    }

    bool StateButton::Checked( ) const
    {
        return checkState_ != Windows::CheckState::Unchecked;
    }
    StateButton& StateButton::SetChecked( bool theValue )
    {
        SetCheckState( theValue ? Windows::CheckState::Checked : Windows::CheckState::Unchecked );
        return *this;
    }

    StateButton& StateButton::Toggle( )
    {
        if ( checkState_ == CheckState::Unchecked )
        {
            SetCheckState( CheckState::Checked );
        }
        else if ( checkState_ == CheckState::Checked )
        {
            if ( allowGrayed_ )
            {
                SetCheckState( CheckState::Indeterminate );
            }
            else
            {
                SetCheckState( CheckState::Unchecked );
            }
        }
        else
        {
            SetCheckState( CheckState::Unchecked );
        }
        return *this;
    }


    void StateButton::DoOnCheckStateChanged( Windows::CheckState theCheckState )
    {
        OnCheckStateChanged( this, theCheckState );
    }

    void StateButton::DoOnClick( )
    {
        Toggle( );
        Base::DoOnClick( );
    }



    // --------------------------------------------------------------------
    // CheckBox
    // --------------------------------------------------------------------
    CheckBox::CheckBox( )
        : Base( )
    {}

    DWORD CheckBox::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~BS_TYPEMASK ) | BS_3STATE;
    }

    // --------------------------------------------------------------------
    // RadioButton
    // --------------------------------------------------------------------
    RadioButton::RadioButton( )
        : Base( )
    {

    }


    DWORD RadioButton::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~BS_TYPEMASK ) | BS_RADIOBUTTON;
    }

    RadioButton& RadioButton::SetCheckState( Windows::CheckState theCheckState )
    {
        if ( theCheckState != Windows::CheckState::Unchecked &&
            theCheckState != Windows::CheckState::Checked )
        {
            throw std::invalid_argument( "Radio buttons require checked or unchecked state" );
        }
        if ( theCheckState == Windows::CheckState::Checked )
        {
            if ( auto parent = Parent( ) )
            {
                auto& children = parent->Controls( );
                std::vector<Control*> pending;
                pending.reserve( children.Count( ) );
                for ( size_t index = 0; index < children.Count( ); ++index )
                {
                    auto sibling = children.At( index );
                    if ( sibling != this )
                    {
                        if ( auto radio = dynamic_cast< RadioButton* >( sibling ); radio && radio->Checked( ) )
                        {
                            pending.push_back( sibling );
                        }
                    }
                }
                const bool initiallyChecked = Checked( );
                for ( size_t index = 0; index < pending.size( ); ++index )
                {
                    if ( Parent( ) != parent )
                    {
                        return *this;
                    }
                    auto sibling = pending[ index ];
                    if ( children.Contains( sibling ) )
                    {
                        if ( auto radio = dynamic_cast< RadioButton* >( sibling ); radio && radio->Checked( ) )
                        {
                            radio->SetCheckState( Windows::CheckState::Unchecked );
                            if ( Parent( ) != parent || Checked( ) != initiallyChecked )
                            {
                                return *this;
                            }
                            for ( size_t childIndex = 0; childIndex < children.Count( ); ++childIndex )
                            {
                                auto child = children.At( childIndex );
                                if ( child != this )
                                {
                                    auto selected = dynamic_cast< RadioButton* >( child );
                                    if ( selected && selected->Checked( ) &&
                                        std::find( pending.begin( ) + index + 1, pending.end( ), child ) == pending.end( ) )
                                    {
                                        return *this;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Base::SetCheckState( theCheckState );
        return *this;
    }

    void RadioButton::DoOnClick( )
    {
        SetCheckState( Windows::CheckState::Checked );
        ButtonBase::DoOnClick( );
    }
}