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

    {
    }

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
    {
    }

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
    {
    }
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
    {
    }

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
        return popupMenu_.get();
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
            auto* nmhdr = reinterpret_cast<NMHDR*>( message.lParam );
            if ( nmhdr && nmhdr->code == BCN_DROPDOWN )
            {
                auto* nmbcdropdown = reinterpret_cast<NMBCDROPDOWN*>( nmhdr );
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
        checkState_ = static_cast<Windows::CheckState>( ::SendMessageW( GetHandle( ), BM_GETCHECK, 0, 0 ) );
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
                    auto theCheckState = static_cast<Windows::CheckState>(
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
    {
    }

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
                        if ( auto radio = dynamic_cast<RadioButton*>( sibling ); radio && radio->Checked( ) )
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
                    auto sibling = pending[index];
                    if ( children.Contains( sibling ) )
                    {
                        if ( auto radio = dynamic_cast<RadioButton*>( sibling ); radio && radio->Checked( ) )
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
                                    auto selected = dynamic_cast<RadioButton*>( child );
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

    // --------------------------------------------------------------------
    // DateTimePicker
    // --------------------------------------------------------------------
    class DateTimePickerWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        DateTimePickerWindowClass( const WindowClass& existingClass );
    };

    WideString DateTimePickerWindowClass::windowClassName = WideString( L"CommonDateTimePickerWindowClassName" );

    typedef SuperClassMessageDispatcher<DateTimePicker> DateTimePickerMessageDispatcher;
    WNDPROC DateTimePickerMessageDispatcher::ControlProcedure;

    DateTimePickerWindowClass::DateTimePickerWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        DateTimePickerMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = DateTimePickerMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    DateTimePicker::DateTimePicker( )
        : Base( )
    {
        SYSTEMTIME now{ };
        ::GetLocalTime( &now );
        value_ = Harlinn::Common::Core::DateTime(
            Harlinn::Common::Core::DateTime::SystemTimeToTicks( now ) );
        notifiedValue_ = value_;
    }

    WindowClass* DateTimePicker::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( DateTimePickerWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::datetimepick_class_name );
            auto newWindowClass = std::make_unique<DateTimePickerWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }


    DWORD DateTimePicker::GetStyle( ) const
    {
        return Base::GetStyle( );
    }

    Harlinn::Common::Core::DateTime DateTimePicker::Value( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return value_;
        }
        SYSTEMTIME value{ };
        if ( SendMessage( DTM_GETSYSTEMTIME, 0, reinterpret_cast<LPARAM>( &value ) ) != GDT_VALID )
        {
            throw std::runtime_error( "Date time picker has no valid selected value" );
        }
        return Harlinn::Common::Core::DateTime(
            Harlinn::Common::Core::DateTime::SystemTimeToTicks( value ) );
    }

    void DateTimePicker::CaptureValue( )
    {
        if ( IsHandleCreated( ) )
        {
            value_ = Value( );
        }
    }

    void DateTimePicker::NotifyValueChanged( )
    {
        auto value = Value( );
        value_ = value;
        if ( notifiedValue_.Ticks( ) != value.Ticks( ) )
        {
            notifiedValue_ = value;
            OnValueChanged( this );
        }
    }

    void DateTimePicker::SetValue( Harlinn::Common::Core::DateTime value )
    {
        using Harlinn::Common::Core::DateTime;
        auto minimum = DateTime( 1753, 1, 1 ).Ticks( );
        auto maximum = DateTime( 9998, 12, 31, 23, 59, 59, 999 ).Ticks( );
        if ( value.Ticks( ) < minimum || value.Ticks( ) > maximum )
        {
            throw std::out_of_range( "Date time picker value is outside the supported range" );
        }
        if ( value.Ticks( ) % DateTime::TicksPerMillisecond != 0 )
        {
            throw std::invalid_argument( "Date time picker value must have millisecond precision" );
        }
        notifiedValue_ = Value( );
        if ( IsHandleCreated( ) )
        {
            SYSTEMTIME nativeValue{ };
            value.AssingTo( nativeValue );
            if ( !SendMessage( DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>( &nativeValue ) ) )
            {
                throw std::runtime_error( "Unable to set date time picker value" );
            }
        }
        else
        {
            value_ = value;
        }
        NotifyValueChanged( );
    }

    void DateTimePicker::DoOnHandleCreated( )
    {
        SYSTEMTIME nativeValue{ };
        value_.AssingTo( nativeValue );
        restoringValue_ = true;
        auto result = SendMessage( DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>( &nativeValue ) );
        restoringValue_ = false;
        if ( !result )
        {
            throw std::runtime_error( "Unable to restore date time picker value" );
        }
        notifiedValue_ = value_;
        Base::DoOnHandleCreated( );
    }

    void DateTimePicker::DoOnWindowSubClassed( )
    {
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        if ( style & DTS_SHOWNONE )
        {
            throw std::logic_error( "Date time pickers with an optional value are not supported" );
        }
        Base::DoOnWindowSubClassed( );
        CaptureValue( );
        notifiedValue_ = value_;
    }

    void DateTimePicker::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureValue( );
    }

    void DateTimePicker::DoOnDestroy( Message& message )
    {
        CaptureValue( );
        Base::DoOnDestroy( message );
    }

    void DateTimePicker::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY && !restoringValue_ )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == DTN_DATETIMECHANGE )
            {
                NotifyValueChanged( );
            }
        }
    }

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
        result.left = static_cast<LONG>( ( std::min )( static_cast<long long>( result.right ),
            static_cast<long long>( result.left ) + padding_.left ) );
        result.top = static_cast<LONG>( ( std::min )( static_cast<long long>( result.bottom ),
            static_cast<long long>( result.top ) + padding_.top ) );
        result.right = static_cast<LONG>( ( std::max )( static_cast<long long>( result.left ),
            static_cast<long long>( result.right ) - padding_.right ) );
        result.bottom = static_cast<LONG>( ( std::max )( static_cast<long long>( result.top ),
            static_cast<long long>( result.bottom ) - padding_.bottom ) );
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
            RECT bounds{ };
            if ( !::GetClientRect( message.hwnd, &bounds ) ||
                 !::FillRect( reinterpret_cast<HDC>( message.wParam ), &bounds,
                     ::GetSysColorBrush( COLOR_BTNFACE ) ) )
            {
                throw std::runtime_error( "Unable to paint panel background" );
            }
            message.handled = true;
            message.result = TRUE;
        }
    }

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
        if ( value < 0 ) throw std::invalid_argument( "Splitter minimum must be nonnegative" );
        minSize_ = value;
    }

    void Splitter::SetMinExtra( int value )
    {
        if ( value < 0 ) throw std::invalid_argument( "Splitter extra space must be nonnegative" );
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
              ( reinterpret_cast<const WINDOWPOS*>( message.lParam )->flags & SWP_HIDEWINDOW ) ) )
        {
            EndDrag( );
        }
        Base::HandleMessage( message );
    }

    void Splitter::DoOnMouseLeftButtonDown( Message& message )
    {
        Base::DoOnMouseLeftButtonDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        auto* target = FindTarget( );
        if ( !target ) return;
        const auto dock = Dock( );
        const int offset = dock == DockStyle::Left || dock == DockStyle::Right ?
            GET_X_LPARAM( message.lParam ) : GET_Y_LPARAM( message.lParam );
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
            if ( ::GetCapture( ) == message.hwnd ) ::ReleaseCapture( );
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
             !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        auto* target = FindTarget( );
        auto* parent = Parent( );
        if ( !target || target->GetHandle( ) != dragTarget_ || !parent || !parent->IsHandleCreated( ) ||
             parent->GetHandle( ) != dragParent_ || Dock( ) != dragDock_ )
        {
            EndDrag( );
            return;
        }
        RECT bounds{ };
        if ( !::GetClientRect( parent->GetHandle( ), &bounds ) ) ThrowLastOSError( );
        const auto dock = Dock( );
        const bool horizontal = dock == DockStyle::Left || dock == DockStyle::Right;
        const bool leading = dock == DockStyle::Left || dock == DockStyle::Top;
        const long long coordinate = horizontal ? GET_X_LPARAM( message.lParam ) :
            GET_Y_LPARAM( message.lParam );
        const long long current = horizontal ? target->Size( ).Width( ) : target->Size( ).Height( );
        const long long position = horizontal ? Position( ).X( ) : Position( ).Y( );
        const long long thickness = horizontal ? Size( ).Width( ) : Size( ).Height( );
        const long long limit = horizontal ? bounds.right : bounds.bottom;
        const long long space = leading ? limit - position - thickness : position;
        const long long maximum = ( std::max )( static_cast<long long>( minSize_ ),
            current + space - minExtra_ );
        const long long requested = current + ( coordinate - dragOffset_ ) * ( leading ? 1 : -1 );
        const int size = static_cast<int>( ( std::clamp )( requested,
            static_cast<long long>( minSize_ ), ( std::min )( maximum,
                static_cast<long long>( ( std::numeric_limits<int>::max )( ) ) ) ) );
        if ( size != current )
        {
            if ( horizontal ) target->SetSize( size, target->Size( ).Height( ) );
            else target->SetSize( target->Size( ).Width( ), size );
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
        if ( message.handled || LOWORD( message.lParam ) != HTCLIENT || !FindTarget( ) ) return;
        const auto dock = Dock( );
        auto cursor = ::LoadCursorW( nullptr,
            dock == DockStyle::Left || dock == DockStyle::Right ? IDC_SIZEWE : IDC_SIZENS );
        if ( !cursor ) throw std::runtime_error( "Unable to load splitter cursor" );
        ::SetCursor( cursor );
        message.handled = true;
        message.result = TRUE;
    }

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
            RECT bounds{ };
            if ( !::GetClientRect( message.hwnd, &bounds ) )
            {
                ThrowLastOSError( );
            }
            PAINTSTRUCT paint{ };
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
        RECT bounds{ };
        if ( !::GetClientRect( handle, &bounds ) )
        {
            ThrowLastOSError( );
        }
        const int axis = orientation_ == SplitOrientation::Vertical ? bounds.right : bounds.bottom;
        const int available = ( std::max )( 0, axis - ( std::min )( splitterWidth_, axis ) );
        const int minimum = ( std::min )( firstMinimum_, available );
        const int maximum = ( std::max )( minimum, available - ( std::min )( secondMinimum_, available ) );
        return static_cast<int>( ( std::clamp )( value, static_cast<long long>( minimum ),
            static_cast<long long>( maximum ) ) );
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
            return RECT{ };
        }
        const auto& position = divider_.Position( );
        const auto& size = divider_.Size( );
        auto end = []( int start, int length )
        {
            return static_cast<LONG>( ( std::clamp )( static_cast<long long>( start ) + length,
                static_cast<long long>( ( std::numeric_limits<LONG>::min )( ) ),
                static_cast<long long>( ( std::numeric_limits<LONG>::max )( ) ) ) );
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
        const int width = static_cast<int>( ( std::clamp )(
            static_cast<long long>( clientBounds.right ) - clientBounds.left, 0LL,
            static_cast<long long>( ( std::numeric_limits<int>::max )( ) ) ) );
        const int height = static_cast<int>( ( std::clamp )(
            static_cast<long long>( clientBounds.bottom ) - clientBounds.top, 0LL,
            static_cast<long long>( ( std::numeric_limits<int>::max )( ) ) ) );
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
        auto arrange = [this]( Panel& panel, int x, int y, int panelWidth, int panelHeight )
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
        POINT point{ };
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
            const auto delta = static_cast<long long>( splitterIncrement_ ) * ( increase ? 1 : -1 );
            SetSplitterDistance( ClampSplitterPosition( effectiveDistance_ + delta, message.hwnd ) );
            message.handled = true;
            message.result = 0;
        }
    }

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
        const bool horizontal = direction == FlowDirection::LeftToRight ||
            direction == FlowDirection::RightToLeft;
        const bool reverse = direction == FlowDirection::RightToLeft ||
            direction == FlowDirection::BottomUp;
        const bool wrap = wrapContents_;
        const auto bounds = PaddedClientBounds( clientBounds );
        const long long clientWidth = ( std::max )( 0LL,
            static_cast<long long>( bounds.right ) - bounds.left );
        const long long clientHeight = ( std::max )( 0LL,
            static_cast<long long>( bounds.bottom ) - bounds.top );
        const long long available = horizontal ? clientWidth : clientHeight;
        const long long limit = static_cast<long long>( ( std::numeric_limits<int>::max )( ) ) * 2;
        auto toInt = []( long long value )
        {
            return static_cast<int>( ( std::clamp )( value,
                static_cast<long long>( ( std::numeric_limits<int>::min )( ) ),
                static_cast<long long>( ( std::numeric_limits<int>::max )( ) ) ) );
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
            const int x = toInt( static_cast<long long>( bounds.left ) +
                ( horizontal ? position : secondary ) + margin.left );
            const int y = toInt( static_cast<long long>( bounds.top ) +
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
            std::erase_if( columnStyles_, [value]( const TrackStyle& style )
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
            std::erase_if( rowStyles_, [value]( const TrackStyle& style )
            {
                return style.index >= value;
            } );
            PerformLayout( );
        }
    }

    void TableLayoutPanel::SetTrackStyle( std::vector<TrackStyle>& styles, int count,
        int index, TableSizeMode mode, int value )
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
        auto it = std::lower_bound( styles.begin( ), styles.end( ), index,
            []( const TrackStyle& style, int position ) { return style.index < position; } );
        const bool present = it != styles.end( ) && it->index == index;
        if ( mode == TableSizeMode::Weighted && value == 1 )
        {
            if ( !present ) return;
            styles.erase( it );
        }
        else if ( present )
        {
            if ( it->mode == mode && it->value == value ) return;
            it->mode = mode;
            it->value = value;
        }
        else
        {
            styles.insert( it, TrackStyle{ index, mode, value } );
        }
        PerformLayout( );
    }

    TableTrackSize TableLayoutPanel::GetTrackStyle( const std::vector<TrackStyle>& styles,
        int count, int index )
    {
        if ( index < 0 || index >= count )
        {
            throw std::out_of_range( "Invalid table track index" );
        }
        auto it = std::lower_bound( styles.begin( ), styles.end( ), index,
            []( const TrackStyle& style, int position ) { return style.index < position; } );
        return it != styles.end( ) && it->index == index ?
            TableTrackSize{ it->mode, it->value } : TableTrackSize{ };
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
        Amount weight = static_cast<Amount>( count );
        for ( const auto& style : styles )
        {
            --weight;
            if ( style.mode == TableSizeMode::Absolute )
            {
                fixed = ( std::min )( static_cast<Amount>( extent ),
                    fixed + static_cast<Amount>( style.value ) );
            }
            else
            {
                if ( weight > ( std::numeric_limits<Amount>::max )( ) - style.value )
                {
                    throw std::overflow_error( "Table track weights overflow" );
                }
                weight += static_cast<Amount>( style.value );
            }
        }
        const Amount available = static_cast<Amount>( extent ) - fixed;
        Amount assigned = 0;
        if ( weight )
        {
            assigned = ( static_cast<Amount>( count ) - styles.size( ) ) * ( available / weight );
            for ( const auto& style : styles )
            {
                if ( style.mode == TableSizeMode::Weighted )
                {
                    assigned += available * static_cast<Amount>( style.value ) / weight;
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
            if ( styleIndex < styles.size( ) && static_cast<size_t>( styles[styleIndex].index ) == index )
            {
                style = &styles[styleIndex++];
            }
            Amount size = 0;
            if ( style && style->mode == TableSizeMode::Absolute )
            {
                size = ( std::min )( fixedLeft, static_cast<Amount>( style->value ) );
                fixedLeft -= size;
            }
            else if ( weight )
            {
                const Amount trackWeight = style ? static_cast<Amount>( style->value ) : 1;
                size = available * trackWeight / weight;
                if ( extra )
                {
                    ++size;
                    --extra;
                }
            }
            result.push_back( result.back( ) + static_cast<int>( size ) );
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
        const auto columns = static_cast<size_t>( columnCount_ );
        const auto requiredRows = children.size( ) / columns + ( children.size( ) % columns != 0 );
        const auto rows = ( std::max )( static_cast<size_t>( rowCount_ ), requiredRows );
        const auto bounds = PaddedClientBounds( clientBounds );
        const auto maxDimension = static_cast<long long>( ( std::numeric_limits<int>::max )( ) );
        const auto width = static_cast<size_t>( ( std::clamp )(
            static_cast<long long>( bounds.right ) - bounds.left, 0LL, maxDimension ) );
        const auto height = static_cast<size_t>( ( std::clamp )(
            static_cast<long long>( bounds.bottom ) - bounds.top, 0LL, maxDimension ) );
        const auto columnBounds = CalculateBoundaries( width, columns,
            ( std::min )( columns, children.size( ) ), columnStyles_ );
        const auto rowBounds = CalculateBoundaries( height, rows, requiredRows, rowStyles_ );
        auto handle = GetHandle( );
        for ( size_t index = 0; index < children.size( ); ++index )
        {
            auto* child = children[index];
            if ( !Controls( ).Contains( child ) || !child->LocallyVisible( ) )
            {
                continue;
            }
            const auto column = index % columns;
            const auto row = index / columns;
            const auto margin = child->Margin( );
            const int cellWidth = columnBounds[column + 1] - columnBounds[column];
            const int cellHeight = rowBounds[row + 1] - rowBounds[row];
            const int left = ( std::min )( cellWidth, margin.left );
            const int top = ( std::min )( cellHeight, margin.top );
            const int right = ( std::min )( cellWidth - left, margin.right );
            const int bottom = ( std::min )( cellHeight - top, margin.bottom );
            const int x = bounds.left + columnBounds[column] + left;
            const int y = bounds.top + rowBounds[row] + top;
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

    // --------------------------------------------------------------------
    // TabControl
    // --------------------------------------------------------------------
    class TabPageChangeGuard
    {
        bool& active_;
    public:
        TabPageChangeGuard( bool& active, bool conflicting ) : active_( active )
        {
            if ( active || conflicting )
            {
                throw std::logic_error( "Reentrant tab page changes are not supported" );
            }
            active_ = true;
        }
        ~TabPageChangeGuard( ) noexcept
        {
            active_ = false;
        }
    };

    class TabControlWindowClass : public WindowClass
    {
    public:
        static WideString windowClassName;
        TabControlWindowClass( const WindowClass& existingClass );
    };

    WideString TabControlWindowClass::windowClassName = WideString( L"CommonTabControlWindowClassName" );
    typedef SuperClassMessageDispatcher<TabControl> TabControlMessageDispatcher;
    WNDPROC TabControlMessageDispatcher::ControlProcedure;

    TabControlWindowClass::TabControlWindowClass( const WindowClass& existingClass )
        : WindowClass( existingClass )
    {
        TabControlMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        SetProcedure( TabControlMessageDispatcher::WndProc );
    }

    TabControl::TabControl( ) = default;

    WindowClass* TabControl::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( TabControlWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto nativeClass = Application::GetWindowClass( WindowClass::tabcontrol_class_name );
            if ( !nativeClass )
            {
                throw std::runtime_error( "Native tab control class is unavailable" );
            }
            auto newWindowClass = std::make_unique<TabControlWindowClass>( *nativeClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD TabControl::GetStyle( ) const
    {
        return Base::GetStyle( ) | WS_CLIPCHILDREN;
    }

    DWORD TabControl::GetStyleEx( ) const
    {
        return Base::GetStyleEx( ) | WS_EX_CONTROLPARENT;
    }

    int TabControl::PageCount( ) const noexcept
    {
        return static_cast<int>( pages_.size( ) );
    }

    Panel& TabControl::PageAt( int index )
    {
        std::as_const( *this ).PageAt( index );
        return *pages_[static_cast<size_t>( index )].panel;
    }

    const Panel& TabControl::PageAt( int index ) const
    {
        if ( index < 0 || index >= PageCount( ) )
        {
            throw std::out_of_range( "Invalid tab page index" );
        }
        return *pages_[static_cast<size_t>( index )].panel;
    }

    int TabControl::IndexOfPage( const Panel* page ) const noexcept
    {
        if ( !page ) return -1;
        const auto position = std::find_if( pages_.begin( ), pages_.end( ),
            [page]( const Page& entry ) { return entry.panel.get( ) == page; } );
        return position == pages_.end( ) ? -1 : static_cast<int>( position - pages_.begin( ) );
    }

    WideString TabControl::PageText( int index ) const
    {
        PageAt( index );
        return pages_[static_cast<size_t>( index )].text;
    }

    void TabControl::SetPageText( int index, const WideString& text )
    {
        TabPageChangeGuard guard( changingPages_, updatingPages_ );
        PageAt( index );
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tab caption contains an embedded null" );
        }
        if ( pages_[static_cast<size_t>( index )].text == text ) return;
        WideString replacement = text;
        if ( IsHandleCreated( ) )
        {
            TCITEMW item{ };
            item.mask = TCIF_TEXT;
            item.pszText = replacement.data( );
            if ( !SendMessage( TCM_SETITEMW, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to set native tab caption" );
            }
        }
        pages_[static_cast<size_t>( index )].text = std::move( replacement );
        UpdatePages( );
    }

    Panel& TabControl::AddPage( const WideString& text )
    {
        return InsertPage( PageCount( ), text );
    }

    Panel& TabControl::InsertPage( int index, const WideString& text )
    {
        const int count = PageCount( );
        if ( index < 0 || index > count )
        {
            throw std::out_of_range( "Invalid tab page insertion index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Tab caption contains an embedded null" );
        }
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many tab pages" );
        }
        Panel* result = nullptr;
        std::weak_ptr<char> lifetime;
        bool selectionChanged = false;
        {
            TabPageChangeGuard guard( changingPages_, updatingPages_ );
            auto panel = std::make_unique<Panel>( );
            panel->SetVisible( false );
            auto position = pages_.insert( pages_.begin( ) + index,
                Page{ text, std::move( panel ), std::make_shared<char>( ) } );
            lifetime = position->lifetime;
            bool inserted = false;
            try
            {
                if ( IsHandleCreated( ) )
                {
                    TCITEMW item{ };
                    item.mask = TCIF_TEXT;
                    item.pszText = const_cast<wchar_t*>( position->text.c_str( ) );
                    if ( SendMessage( TCM_INSERTITEMW, index, reinterpret_cast<LPARAM>( &item ) ) != index )
                    {
                        throw std::runtime_error( "Unable to add native tab item" );
                    }
                    inserted = true;
                }
                position->panel->SetParent( this );
            }
            catch ( ... )
            {
                bool removed = !inserted || SendMessage( TCM_DELETEITEM, index ) != 0;
                pages_.erase( pages_.begin( ) + index );
                if ( !removed )
                {
                    throw std::runtime_error( "Unable to roll back native tab insertion" );
                }
                if ( inserted )
                {
                    SendMessage( TCM_SETCURSEL, static_cast<WPARAM>( selectedIndex_ ) );
                }
                throw;
            }
            result = position->panel.get( );
            if ( count == 0 )
            {
                selectedIndex_ = 0;
                selectionChanged = true;
            }
            else if ( selectedIndex_ >= index )
            {
                ++selectedIndex_;
                selectionChanged = true;
            }
            if ( IsHandleCreated( ) )
            {
                SendMessage( TCM_SETCURSEL, static_cast<WPARAM>( selectedIndex_ ) );
            }
            UpdatePages( );
        }
        if ( selectionChanged )
        {
            OnSelectedIndexChanged( this );
            if ( lifetime.expired( ) )
            {
                throw std::logic_error( "The added tab page was removed by a selection handler" );
            }
        }
        return *result;
    }

    void TabControl::RemovePage( int index )
    {
        bool changed = false;
        {
            TabPageChangeGuard guard( changingPages_, updatingPages_ );
            PageAt( index );
            if ( IsHandleCreated( ) && !SendMessage( TCM_DELETEITEM, index ) )
            {
                throw std::runtime_error( "Unable to remove native tab item" );
            }
            pages_.erase( pages_.begin( ) + index );
            int selected = selectedIndex_;
            if ( selected == index )
            {
                selected = pages_.empty( ) ? -1 : ( std::min )( index, PageCount( ) - 1 );
            }
            else if ( selected > index )
            {
                --selected;
            }
            changed = selected != selectedIndex_ || index == selectedIndex_;
            selectedIndex_ = selected;
            if ( IsHandleCreated( ) )
            {
                SendMessage( TCM_SETCURSEL, static_cast<WPARAM>( selectedIndex_ ) );
            }
            UpdatePages( );
        }
        if ( changed )
        {
            OnSelectedIndexChanged( this );
        }
    }

    int TabControl::SelectedIndex( ) const noexcept
    {
        return selectedIndex_;
    }

    void TabControl::SetSelectedIndex( int index )
    {
        if ( index < -1 || index >= PageCount( ) )
        {
            throw std::out_of_range( "Invalid selected tab page index" );
        }
        if ( selectedIndex_ != index )
        {
            {
                TabPageChangeGuard guard( changingPages_, updatingPages_ );
                selectedIndex_ = index;
                if ( IsHandleCreated( ) )
                {
                    SendMessage( TCM_SETCURSEL, static_cast<WPARAM>( index ) );
                }
                UpdatePages( );
            }
            OnSelectedIndexChanged( this );
        }
    }

    Panel* TabControl::SelectedPage( ) noexcept
    {
        return selectedIndex_ < 0 ? nullptr : pages_[static_cast<size_t>( selectedIndex_ )].panel.get( );
    }

    const Panel* TabControl::SelectedPage( ) const noexcept
    {
        return selectedIndex_ < 0 ? nullptr : pages_[static_cast<size_t>( selectedIndex_ )].panel.get( );
    }

    void TabControl::SetSelectedPage( const Panel* page )
    {
        const int index = IndexOfPage( page );
        if ( page && index < 0 ) throw std::invalid_argument( "Page is not owned by this tab control" );
        SetSelectedIndex( index );
    }

    void TabControl::UpdatePages( )
    {
        TabPageChangeGuard guard( updatingPages_, false );
        const auto handle = IsHandleCreated( ) ? GetHandle( ) : nullptr;
        RECT bounds{ };
        if ( handle )
        {
            if ( !::GetClientRect( handle, &bounds ) )
            {
                ThrowLastOSError( );
            }
            ::SendMessageW( handle, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>( &bounds ) );
        }
        const int width = ( std::max )( 0L, bounds.right - bounds.left );
        const int height = ( std::max )( 0L, bounds.bottom - bounds.top );
        for ( int index = 0; index < PageCount( ); ++index )
        {
            auto& page = *pages_[static_cast<size_t>( index )].panel;
            page.SetVisible( index == selectedIndex_ );
            if ( handle && IsHandleCreated( ) && GetHandle( ) == handle &&
                 ( page.Position( ).X( ) != bounds.left || page.Position( ).Y( ) != bounds.top ||
                   page.Size( ).Width( ) != width || page.Size( ).Height( ) != height ) )
            {
                MoveChildForLayout( page, bounds.left, bounds.top, width, height );
            }
        }
    }

    void TabControl::DoOnHandleCreated( )
    {
        TabPageChangeGuard guard( changingPages_, updatingPages_ );
        for ( int index = 0; index < PageCount( ); ++index )
        {
            TCITEMW item{ };
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t*>( pages_[static_cast<size_t>( index )].text.c_str( ) );
            if ( SendMessage( TCM_INSERTITEMW, index, reinterpret_cast<LPARAM>( &item ) ) != index )
            {
                throw std::runtime_error( "Unable to restore native tab item" );
            }
        }
        SendMessage( TCM_SETCURSEL, static_cast<WPARAM>( selectedIndex_ ) );
        UpdatePages( );
        Base::DoOnHandleCreated( );
        UpdatePages( );
    }

    void TabControl::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Subclassing native tab controls is not supported" );
    }

    void TabControl::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == TCN_SELCHANGE )
            {
                auto index = static_cast<int>( SendMessage( TCM_GETCURSEL ) );
                SetSelectedIndex( index );
            }
        }
    }

    void TabControl::DoOnSize( Message& message )
    {
        Base::DoOnSize( message );
        UpdatePages( );
    }

    // --------------------------------------------------------------------
    // PageControl
    // --------------------------------------------------------------------
    PageControl::PageControl( ) = default;

    PageControl::~PageControl( )
    {
        CancelMiddleClick( );
    }

    void PageControl::SetCloseOnMiddleClick( bool value )
    {
        closeOnMiddleClick_ = value;
        if ( !value ) CancelMiddleClick( );
    }

    bool PageControl::PageClosable( int index ) const
    {
        PageAt( index );
        return pages_[static_cast<size_t>( index )].closable;
    }

    void PageControl::SetPageClosable( int index, bool value )
    {
        PageAt( index );
        auto& page = pages_[static_cast<size_t>( index )];
        page.closable = value;
        if ( !value && middleClickCaptured_ && pressedPage_.lock( ) == page.lifetime )
            CancelMiddleClick( );
    }

    int PageControl::HitTestPage( LPARAM position ) const
    {
        TCHITTESTINFO hit{ };
        hit.pt.x = GET_X_LPARAM( position );
        hit.pt.y = GET_Y_LPARAM( position );
        const int index = static_cast<int>( SendMessage( TCM_HITTEST, 0, reinterpret_cast<LPARAM>( &hit ) ) );
        return index >= 0 && index < PageCount( ) && ( hit.flags & TCHT_ONITEM ) ? index : -1;
    }

    void PageControl::CancelMiddleClick( )
    {
        const bool pending = middleClickCaptured_;
        middleClickCaptured_ = false;
        pressedPage_.reset( );
        if ( pending && IsHandleCreated( ) && ::GetCapture( ) == GetHandle( ) )
        {
            ::ReleaseCapture( );
        }
    }

    void PageControl::HandleMessage( Message& message )
    {
        if ( message.message == WM_CAPTURECHANGED )
        {
            middleClickCaptured_ = false;
            pressedPage_.reset( );
        }
        else if ( message.message == WM_CANCELMODE || message.message == WM_DESTROY ||
            ( ( message.message == WM_ENABLE || message.message == WM_SHOWWINDOW ) && !message.wParam ) ||
            ( message.message == WM_WINDOWPOSCHANGING && message.lParam &&
              ( reinterpret_cast<const WINDOWPOS*>( message.lParam )->flags & SWP_HIDEWINDOW ) ) )
        {
            CancelMiddleClick( );
        }
        Base::HandleMessage( message );
    }

    bool PageControl::ClosePage( int index )
    {
        if ( closingPage_ )
        {
            throw std::logic_error( "Reentrant page closing is not supported" );
        }
        PageAt( index );
        if ( !pages_[static_cast<size_t>( index )].closable ) return false;
        std::weak_ptr<char> lifetime = pages_[static_cast<size_t>( index )].lifetime;
        struct Guard
        {
            bool& active;
            explicit Guard( bool& value ) : active( value ) { active = true; }
            ~Guard( ) noexcept { active = false; }
        } guard( closingPage_ );
        bool cancel = false;
        OnPageClosing( this, index, cancel );
        if ( cancel || lifetime.expired( ) ) return false;
        auto identity = lifetime.lock( );
        auto position = std::find_if( pages_.begin( ), pages_.end( ),
            [&identity]( const Page& page ) { return page.lifetime == identity; } );
        if ( position == pages_.end( ) || !position->closable ) return false;
        const int currentIndex = static_cast<int>( position - pages_.begin( ) );
        RemovePage( currentIndex );
        OnPageClosed( this, currentIndex );
        return true;
    }

    void PageControl::DoOnMouseMiddleButtonDown( Message& message )
    {
        Base::DoOnMouseMiddleButtonDown( message );
        if ( message.handled || !closeOnMiddleClick_ || !IsHandleCreated( ) ||
             GetHandle( ) != message.hwnd || !Visible( ) || !Enabled( ) ) return;
        const int index = HitTestPage( message.lParam );
        if ( index < 0 || !pages_[static_cast<size_t>( index )].closable ) return;
        std::weak_ptr<char> identity = pages_[static_cast<size_t>( index )].lifetime;
        ::SetCapture( message.hwnd );
        if ( ::GetCapture( ) != message.hwnd )
        {
            throw std::runtime_error( "Unable to capture page control mouse input" );
        }
        const auto pressed = identity.lock( );
        const auto position = std::find_if( pages_.begin( ), pages_.end( ),
            [&pressed]( const Page& page ) { return page.lifetime == pressed; } );
        if ( !IsHandleCreated( ) || GetHandle( ) != message.hwnd || !pressed ||
             position == pages_.end( ) || !position->closable || !closeOnMiddleClick_ ||
             !Visible( ) || !Enabled( ) )
        {
            if ( ::GetCapture( ) == message.hwnd ) ::ReleaseCapture( );
            return;
        }
        pressedPage_ = identity;
        middleClickCaptured_ = true;
        message.handled = true;
        message.result = 0;
    }

    void PageControl::DoOnMouseMiddleButtonUp( Message& message )
    {
        Base::DoOnMouseMiddleButtonUp( message );
        if ( message.handled )
        {
            CancelMiddleClick( );
            return;
        }
        auto identity = pressedPage_.lock( );
        const bool captured = ::GetCapture( ) == message.hwnd;
        CancelMiddleClick( );
        if ( !identity || !captured || !closeOnMiddleClick_ || !IsHandleCreated( ) ||
             GetHandle( ) != message.hwnd || !Visible( ) || !Enabled( ) ) return;
        const int index = HitTestPage( message.lParam );
        if ( index >= 0 && pages_[static_cast<size_t>( index )].lifetime == identity )
        {
            message.handled = true;
            message.result = 0;
            ClosePage( index );
        }
    }

    // --------------------------------------------------------------------
    // GroupBox
    // --------------------------------------------------------------------
    class GroupBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        GroupBoxWindowClass( const WindowClass& existingClass );
    };

    WideString GroupBoxWindowClass::windowClassName = WideString( L"CommonGroupBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<GroupBox> GroupBoxMessageDispatcher;
    WNDPROC GroupBoxMessageDispatcher::ControlProcedure;

    GroupBoxWindowClass::GroupBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        GroupBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = GroupBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    GroupBox::GroupBox( )
        : Base( )
    {
        SetTabStop( false );
    }

    WindowClass* GroupBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( GroupBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::button_class_name );
            auto newWindowClass = std::make_unique<GroupBoxWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }


    DWORD GroupBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | BS_GROUPBOX | WS_CLIPCHILDREN;
    }

    DWORD GroupBox::GetStyleEx( ) const
    {
        return Base::GetStyleEx( ) | WS_EX_CONTROLPARENT;
    }

    // --------------------------------------------------------------------
    // Label
    // --------------------------------------------------------------------
    class LabelWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        LabelWindowClass( const WindowClass& existingClass );
    };

    WideString LabelWindowClass::windowClassName = WideString( L"CommonLabelWindowClassName" );

    typedef SuperClassMessageDispatcher<Label> LabelMessageDispatcher;
    WNDPROC LabelMessageDispatcher::ControlProcedure;

    LabelWindowClass::LabelWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        LabelMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = LabelMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    Label::Label( )
        : Base( )
    {
        SetTabStop( false );
    }

    WindowClass* Label::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( LabelWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::static_class_name );
            auto newWindowClass = std::make_unique<LabelWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD Label::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    // --------------------------------------------------------------------
    // PictureBox
    // --------------------------------------------------------------------
    PictureBox::PictureBox( )
    {
        SetTabStop( false );
    }

    void PictureBox::SetBitmap( HBITMAP bitmap )
    {
        BITMAP details{ };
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
        RECT client{ };
        if ( !dc || !::GetClientRect( GetHandle( ), &client ) ||
             !::FillRect( dc, &client, ::GetSysColorBrush( COLOR_WINDOW ) ) )
        {
            throw std::runtime_error( "Unable to paint picture box background" );
        }
        if ( !bitmap_ || client.right <= 0 || client.bottom <= 0 ) return;
        BITMAP details{ };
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
            if ( static_cast<long long>( client.right ) * height <=
                 static_cast<long long>( client.bottom ) * width )
            {
                height = static_cast<int>( static_cast<long long>( height ) * client.right / width );
                width = client.right;
            }
            else
            {
                width = static_cast<int>( static_cast<long long>( width ) * client.bottom / height );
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
            DrawBitmap( reinterpret_cast<HDC>( message.wParam ) );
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
            PAINTSTRUCT paint{ };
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

    // --------------------------------------------------------------------
    // LinkLabel
    // --------------------------------------------------------------------
    class LinkLabelWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        LinkLabelWindowClass( const WindowClass& existingClass );
    };

    WideString LinkLabelWindowClass::windowClassName = WideString( L"CommonLinkLabelWindowClassName" );

    typedef SuperClassMessageDispatcher<LinkLabel> LinkLabelMessageDispatcher;
    WNDPROC LinkLabelMessageDispatcher::ControlProcedure;

    LinkLabelWindowClass::LinkLabelWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        LinkLabelMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = LinkLabelMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    LinkLabel::LinkLabel( )
        : Base( )
    {
        SetTabStop( true );
    }

    WindowClass* LinkLabel::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( LinkLabelWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::link_class_name );
            if ( !windowsWindowClass || !windowsWindowClass->Procedure( ) )
            {
                throw std::runtime_error( "SysLink requires Windows common controls version 6" );
            }
            auto newWindowClass = std::make_unique<LinkLabelWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD LinkLabel::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    void LinkLabel::DoOnClick( NMLINK* pNMLINK )
    {
        OnClick( this, pNMLINK );
    }

    void LinkLabel::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && ( header->code == NM_CLICK || header->code == NM_RETURN ) )
            {
                this->DoOnClick( reinterpret_cast<NMLINK*>( header ) );
                message.handled = true;
                message.result = 0;
            }
        }
    }



    // --------------------------------------------------------------------
    // ListControl
    // --------------------------------------------------------------------
    ListControl::ListControl( )
        : Base( )
    {
    }

    bool ListControl::UsesComboBoxMessages( ) const noexcept
    {
        return false;
    }

    void ListControl::PrepareItemAdd( ) { }
    void ListControl::OnItemAdded( int index ) { }
    void ListControl::OnItemRemoved( int index ) { }
    void ListControl::OnItemsCleared( ) { }

    bool ListControl::HasStringItems( ) const
    {
        if ( !IsHandleCreated( ) ) return true;
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        const bool combo = UsesComboBoxMessages( );
        DWORD ownerDraw = combo ? ( CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE ) :
            ( LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE );
        DWORD hasStrings = combo ? CBS_HASSTRINGS : LBS_HASSTRINGS;
        return !( style & ownerDraw ) || ( style & hasStrings ) != 0;
    }

    void ListControl::RequireStringItems( ) const
    {
        if ( !HasStringItems( ) )
        {
            throw std::logic_error( "Owner-drawn list does not contain strings" );
        }
    }

    void ListControl::NotifySelectionChanged( )
    {
        auto selected = SelectedIndex( );
        if ( notifiedIndex_ != selected )
        {
            notifiedIndex_ = selected;
            OnSelectedIndexChanged( this );
        }
    }

    int ListControl::ItemCount( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return static_cast<int>( items_.size( ) );
        }
        auto count = SendMessage( UsesComboBoxMessages( ) ? CB_GETCOUNT : LB_GETCOUNT );
        if ( count < 0 )
        {
            throw std::runtime_error( "Unable to get list item count" );
        }
        return static_cast<int>( count );
    }

    WideString ListControl::ItemText( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list item index" );
        }
        if ( !IsHandleCreated( ) )
        {
            return items_[static_cast<size_t>( index )];
        }
        RequireStringItems( );
        const bool combo = UsesComboBoxMessages( );
        auto length = SendMessage( combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN, index );
        if ( length < 0 )
        {
            throw std::runtime_error( "Unable to get list item length" );
        }
        std::vector<wchar_t> buffer( static_cast<size_t>( length ) + 1 );
        auto copied = SendMessage( combo ? CB_GETLBTEXT : LB_GETTEXT, index,
            reinterpret_cast<LPARAM>( buffer.data( ) ) );
        if ( copied < 0 || copied > length )
        {
            throw std::runtime_error( "Unable to get list item text" );
        }
        return WideString( buffer.data( ), static_cast<size_t>( copied ) );
    }

    int ListControl::AddItem( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List item contains an embedded null" );
        }
        PrepareItemAdd( );
        if ( !IsHandleCreated( ) )
        {
            if ( items_.size( ) >= static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) )
            {
                throw std::length_error( "Too many list items" );
            }
            items_.push_back( text );
            auto index = static_cast<int>( items_.size( ) - 1 );
            OnItemAdded( index );
            return index;
        }
        RequireStringItems( );
        auto result = SendMessage( UsesComboBoxMessages( ) ? CB_ADDSTRING : LB_ADDSTRING, 0,
            reinterpret_cast<LPARAM>( text.c_str( ) ) );
        if ( result < 0 )
        {
            throw std::runtime_error( "Unable to add list item" );
        }
        auto index = static_cast<int>( result );
        OnItemAdded( index );
        return index;
    }

    void ListControl::RemoveItem( int index )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list item index" );
        }
        if ( IsHandleCreated( ) )
        {
            if ( SendMessage( UsesComboBoxMessages( ) ? CB_DELETESTRING : LB_DELETESTRING, index ) < 0 )
            {
                throw std::runtime_error( "Unable to remove list item" );
            }
        }
        else
        {
            items_.erase( items_.begin( ) + index );
            if ( selectedIndex_ == index )
            {
                selectedIndex_ = -1;
            }
            else if ( selectedIndex_ > index )
            {
                --selectedIndex_;
            }
        }
        OnItemRemoved( index );
        NotifySelectionChanged( );
    }

    void ListControl::ClearItems( )
    {
        if ( IsHandleCreated( ) )
        {
            SendMessage( UsesComboBoxMessages( ) ? CB_RESETCONTENT : LB_RESETCONTENT );
        }
        else
        {
            items_.clear( );
            selectedIndex_ = -1;
        }
        OnItemsCleared( );
        NotifySelectionChanged( );
    }

    int ListControl::SelectedIndex( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return selectedIndex_;
        }
        return static_cast<int>( SendMessage( UsesComboBoxMessages( ) ? CB_GETCURSEL : LB_GETCURSEL ) );
    }

    void ListControl::SetSelectedIndex( int index )
    {
        if ( index < -1 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list selection index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_SETCURSEL : LB_SETCURSEL,
                static_cast<WPARAM>( index ) );
            if ( index >= 0 && result < 0 )
            {
                throw std::runtime_error( "Unable to select list item" );
            }
        }
        else
        {
            selectedIndex_ = index;
        }
        NotifySelectionChanged( );
    }

    void ListControl::DoOnHandleCreated( )
    {
        restoringItems_ = true;
        for ( const auto& item : items_ )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_ADDSTRING : LB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>( item.c_str( ) ) );
            if ( result < 0 )
            {
                throw std::runtime_error( "Unable to restore list item" );
            }
        }
        if ( selectedIndex_ >= 0 )
        {
            auto result = SendMessage( UsesComboBoxMessages( ) ? CB_SETCURSEL : LB_SETCURSEL,
                static_cast<WPARAM>( selectedIndex_ ) );
            if ( result < 0 )
            {
                throw std::runtime_error( "Unable to restore list selection" );
            }
        }
        notifiedIndex_ = selectedIndex_;
        Base::DoOnHandleCreated( );
        restoringItems_ = false;
    }

    void ListControl::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        notifiedIndex_ = SelectedIndex( );
    }

    void ListControl::DoOnCommand( Message& message )
    {
        Base::DoOnCommand( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_COMMAND &&
             HIWORD( message.wParam ) == ( UsesComboBoxMessages( ) ? CBN_SELCHANGE : LBN_SELCHANGE ) )
        {
            NotifySelectionChanged( );
        }
    }

    void ListControl::CaptureItems( )
    {
        if ( IsHandleCreated( ) && !restoringItems_ )
        {
            std::vector<WideString> items;
            auto count = ItemCount( );
            items.reserve( static_cast<size_t>( count ) );
            for ( int index = 0; index < count; ++index )
            {
                items.push_back( ItemText( index ) );
            }
            auto selected = SelectedIndex( );
            items_ = std::move( items );
            selectedIndex_ = selected;
        }
    }

    void ListControl::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureItems( );
    }

    void ListControl::DoOnDestroy( Message& message )
    {
        if ( HasStringItems( ) ) CaptureItems( );
        Base::DoOnDestroy( message );
    }


    // --------------------------------------------------------------------
    // ComboBox
    // --------------------------------------------------------------------
    class ComboBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ComboBoxWindowClass( const WindowClass& existingClass );
    };

    WideString ComboBoxWindowClass::windowClassName = WideString( L"CommonComboBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<ComboBox> ComboBoxMessageDispatcher;
    WNDPROC ComboBoxMessageDispatcher::ControlProcedure;

    ComboBoxWindowClass::ComboBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ComboBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ComboBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ComboBox::ComboBox( )
        : Base( )
    {

    }

    bool ComboBox::UsesComboBoxMessages( ) const noexcept
    {
        return true;
    }

    WindowClass* ComboBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ComboBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            WNDCLASSEXW nativeClass{ };
            nativeClass.cbSize = sizeof( nativeClass );
            if ( !::GetClassInfoExW( nullptr, WC_COMBOBOXW, &nativeClass ) )
            {
                ThrowLastOSError( );
            }
            WindowClass windowsWindowClass( nativeClass );
            auto newWindowClass = std::make_unique<ComboBoxWindowClass>( windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ComboBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | CBS_DROPDOWN;
    }


    // --------------------------------------------------------------------
    // ListBox
    // --------------------------------------------------------------------
    class ListBoxWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ListBoxWindowClass( const WindowClass& existingClass );
    };

    WideString ListBoxWindowClass::windowClassName = WideString( L"CommonListBoxWindowClassName" );

    typedef SuperClassMessageDispatcher<ListBox> ListBoxMessageDispatcher;
    WNDPROC ListBoxMessageDispatcher::ControlProcedure;

    ListBoxWindowClass::ListBoxWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ListBoxMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ListBoxMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ListBox::ListBox( )
        : Base( )
    {

    }

    WindowClass* ListBox::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ListBoxWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::listbox_class_name );
            auto newWindowClass = std::make_unique<ListBoxWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ListBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | LBS_NOTIFY | WS_VSCROLL;
    }

    // --------------------------------------------------------------------
    // CheckedListBox
    // --------------------------------------------------------------------
    CheckedListBox::CheckedListBox( )
        : Base( )
    {
    }


    DWORD CheckedListBox::GetStyle( ) const
    {
        return Base::GetStyle( ) | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS;
    }

    void CheckedListBox::PrepareItemAdd( )
    {
        if ( checks_.size( ) != static_cast<size_t>( ItemCount( ) ) )
        {
            throw std::logic_error( "Checked list items were modified outside the list API" );
        }
        if ( checks_.size( ) == checks_.capacity( ) )
        {
            auto capacity = checks_.capacity( );
            auto maxSize = checks_.max_size( );
            auto next = capacity > maxSize / 2 ? maxSize : ( std::max )( size_t( 1 ), capacity * 2 );
            checks_.reserve( next );
        }
    }

    void CheckedListBox::OnItemAdded( int index )
    {
        checks_.insert( checks_.begin( ) + index, Windows::CheckState::Unchecked );
    }

    void CheckedListBox::OnItemRemoved( int index )
    {
        if ( static_cast<size_t>( index ) >= checks_.size( ) )
        {
            throw std::logic_error( "Checked list items were modified outside the list API" );
        }
        checks_.erase( checks_.begin( ) + index );
    }

    void CheckedListBox::OnItemsCleared( )
    {
        checks_.clear( );
    }

    Windows::CheckState CheckedListBox::ItemCheckState( int index ) const
    {
        if ( index < 0 || static_cast<size_t>( index ) >= checks_.size( ) || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid checked list item index" );
        }
        return checks_[static_cast<size_t>( index )];
    }

    void CheckedListBox::SetItemCheckState( int index, Windows::CheckState state )
    {
        if ( state != Windows::CheckState::Unchecked && state != Windows::CheckState::Checked &&
             state != Windows::CheckState::Indeterminate )
        {
            throw std::invalid_argument( "Invalid check state" );
        }
        auto previous = ItemCheckState( index );
        if ( previous != state )
        {
            checks_[static_cast<size_t>( index )] = state;
            if ( IsHandleCreated( ) )
            {
                RECT rect{ };
                if ( SendMessage( LB_GETITEMRECT, index, reinterpret_cast<LPARAM>( &rect ) ) != LB_ERR )
                {
                    ::InvalidateRect( GetHandle( ), &rect, FALSE );
                }
            }
            OnItemCheckChanged( this, index, state );
        }
    }

    void CheckedListBox::ToggleItem( int index )
    {
        auto state = ItemCheckState( index );
        SetItemCheckState( index, state == Windows::CheckState::Unchecked ?
            Windows::CheckState::Checked : Windows::CheckState::Unchecked );
    }

    void CheckedListBox::DoOnHandleCreated( )
    {
        auto handle = GetHandle( );
        Base::DoOnHandleCreated( );
        if ( !IsHandleCreated( ) || GetHandle( ) != handle ) return;
        auto dc = ::GetDC( handle );
        if ( !dc )
        {
            throw std::runtime_error( "Unable to measure checked list font" );
        }
        auto font = reinterpret_cast<HFONT>( SendMessage( WM_GETFONT ) );
        auto oldFont = font ? ::SelectObject( dc, font ) : nullptr;
        TEXTMETRICW metrics{ };
        auto measured = ::GetTextMetricsW( dc, &metrics );
        if ( oldFont )
        {
            ::SelectObject( dc, oldFont );
        }
        ::ReleaseDC( GetHandle( ), dc );
        if ( !measured )
        {
            throw std::runtime_error( "Unable to measure checked list font" );
        }
        auto height = ( std::min )( 255L,
            ( std::max )( static_cast<LONG>( ::GetSystemMetrics( SM_CYMENUCHECK ) ), metrics.tmHeight ) + 4 );
        if ( SendMessage( LB_SETITEMHEIGHT, 0, height ) == LB_ERR )
        {
            throw std::runtime_error( "Unable to set checked list item height" );
        }
    }

    void CheckedListBox::DoOnWindowSubClassed( )
    {
        throw std::logic_error( "Checked list boxes cannot subclass existing windows" );
    }

    void CheckedListBox::DoOnKeyDown( Message& message )
    {
        Base::DoOnKeyDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.wParam == VK_SPACE )
        {
            auto index = SelectedIndex( );
            if ( index >= 0 && static_cast<size_t>( index ) < checks_.size( ) )
            {
                ToggleItem( index );
                message.handled = true;
                message.result = 0;
            }
        }
    }

    void CheckedListBox::DoOnMouseLeftButtonDown( Message& message )
    {
        Base::DoOnMouseLeftButtonDown( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        auto hit = SendMessage( LB_ITEMFROMPOINT, 0, message.lParam );
        int index = LOWORD( hit );
        int x = GET_X_LPARAM( message.lParam );
        if ( HIWORD( hit ) == 0 && x >= 0 && x < ::GetSystemMetrics( SM_CXMENUCHECK ) + 6 &&
             static_cast<size_t>( index ) < checks_.size( ) )
        {
            ToggleItem( index );
        }
    }

    void CheckedListBox::DoOnDrawItem( Message& message )
    {
        Base::DoOnDrawItem( message );
        if ( message.handled || message.message != REFLECTED_WM_DRAWITEM ||
             !IsHandleCreated( ) || GetHandle( ) != message.hwnd )
        {
            return;
        }
        auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>( message.lParam );
        if ( !draw || draw->CtlType != ODT_LISTBOX || !draw->hDC )
        {
            return;
        }
        bool selected = ( draw->itemState & ODS_SELECTED ) != 0;
        bool disabled = ( draw->itemState & ODS_DISABLED ) != 0 || !::IsWindowEnabled( draw->hwndItem );
        int background = selected ? COLOR_HIGHLIGHT : COLOR_WINDOW;
        int foreground = disabled ? COLOR_GRAYTEXT : ( selected ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT );
        ::FillRect( draw->hDC, &draw->rcItem, ::GetSysColorBrush( background ) );
        if ( draw->itemID != static_cast<UINT>( -1 ) && draw->itemID < checks_.size( ) )
        {
            RECT box = draw->rcItem;
            int width = ::GetSystemMetrics( SM_CXMENUCHECK );
            int height = ::GetSystemMetrics( SM_CYMENUCHECK );
            box.left += 2;
            box.top += ( box.bottom - box.top - height ) / 2;
            box.right = box.left + width;
            box.bottom = box.top + height;
            auto state = checks_[draw->itemID];
            UINT flags = state == Windows::CheckState::Indeterminate ? DFCS_BUTTON3STATE : DFCS_BUTTONCHECK;
            if ( state != Windows::CheckState::Unchecked ) flags |= DFCS_CHECKED;
            if ( disabled ) flags |= DFCS_INACTIVE;
            ::DrawFrameControl( draw->hDC, &box, DFC_BUTTON, flags );
            auto text = ItemText( static_cast<int>( draw->itemID ) );
            RECT textRect = draw->rcItem;
            textRect.left = box.right + 4;
            auto oldColor = ::SetTextColor( draw->hDC, ::GetSysColor( foreground ) );
            int oldMode = ::SetBkMode( draw->hDC, TRANSPARENT );
            ::DrawTextW( draw->hDC, text.c_str( ), static_cast<int>( text.size( ) ), &textRect,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS );
            ::SetBkMode( draw->hDC, oldMode );
            ::SetTextColor( draw->hDC, oldColor );
        }
        if ( draw->itemState & ODS_FOCUS )
        {
            RECT focus = draw->rcItem;
            ::DrawFocusRect( draw->hDC, &focus );
        }
        message.handled = true;
        message.result = TRUE;
    }

    // --------------------------------------------------------------------
    // HeaderControlItem
    // --------------------------------------------------------------------
    HeaderControlItem::HeaderControlItem( HeaderControlItems* theHeaderControlItems )
        : items_( theHeaderControlItems ),
          mask_( HeaderControlItemMask::None ),
          dimension_( 0 ),
          format_( HeaderControlItemFormat::Default ),
          imageIndex_( I_IMAGENONE ),
          order_( -1 ),
          filterType_( HeaderControlItemFilterType::None )
    {
    }


    HeaderControlItem::HeaderControlItem( HeaderControlItems* theHeaderControlItems, const WideString& theText )
        : items_( theHeaderControlItems ),
          mask_( HeaderControlItemMask::None ),
          dimension_( 50 ),
          format_( HeaderControlItemFormat::Default ),
          imageIndex_( I_IMAGENONE ),
          order_( -1 ),
          filterType_( HeaderControlItemFilterType::None ),
          text_( theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Header item contains an embedded null" );
        }
    }

    bool HeaderControlItem::IsHandleCreated( ) const
    {
        return items_->headerControl_->IsHandleCreated( );
    }

    HWND HeaderControlItem::GetControlHandle( ) const
    {
        return items_->headerControl_->GetHandle( );
    }

    HeaderControl* HeaderControlItem::GetControl( ) const
    {
        return items_->headerControl_;
    }





    WideString HeaderControlItem::Text( ) const
    {
        return text_;
    }
    HeaderControlItem& HeaderControlItem::SetText( const WideString& theText )
    {
        if ( theText.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Header item contains an embedded null" );
        }
        if ( text_ == theText ) return *this;
        auto lastApplied = text_;
        text_ = theText;
        ++textUpdateState_->revision;
        if ( !IsHandleCreated( ) || textUpdateState_->updating ) return *this;

        struct UpdateGuard
        {
            std::weak_ptr<TextUpdateState> state;
            ~UpdateGuard( )
            {
                if ( auto current = state.lock( ) ) current->updating = false;
            }
        };
        textUpdateState_->updating = true;
        UpdateGuard guard{ textUpdateState_ };
        auto* control = GetControl( );
        auto handle = GetControlHandle( );
        for ( ;; )
        {
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast<size_t>( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            auto revision = textUpdateState_->revision;
            auto text = text_;
            HDITEMW item{ };
            item.mask = HDI_TEXT;
            item.pszText = text.data( );
            auto result = ::SendMessageW( handle, HDM_SETITEMW, static_cast<WPARAM>( index ),
                reinterpret_cast<LPARAM>( &item ) );
            auto state = guard.state.lock( );
            if ( !state ) throw std::runtime_error( "Header item was removed during text update" );
            if ( !control->IsHandleCreated( ) || control->GetHandle( ) != handle ) break;
            if ( !result )
            {
                text_ = std::move( lastApplied );
                ++state->revision;
                throw std::runtime_error( "Unable to set header item text" );
            }
            if ( state->revision == revision ) break;
            lastApplied = std::move( text );
        }
        return *this;
    }



    HeaderControlItem& HeaderControlItem::Assign( const HDITEMW& item )
    {
        std::optional<WideString> assignedText;
        if ( item.mask & HDI_TEXT )
        {
            if ( !item.pszText || item.pszText == LPSTR_TEXTCALLBACKW || item.cchTextMax < 0 )
            {
                throw std::invalid_argument( "Invalid header item text buffer" );
            }
            const auto length = static_cast<size_t>( item.cchTextMax );
            const auto end = std::find( item.pszText, item.pszText + length, L'\0' );
            assignedText.emplace( item.pszText, static_cast<size_t>( end - item.pszText ) );
        }
        if ( item.mask & HDI_BITMAP )
        {
            if ( item.hbm )
            {
                bitmap_ = BitmapHandle( item.hbm, false );
            }
            else
            {
                bitmap_.Close();
            }
        }
        if ( item.mask & HDI_FORMAT )
        {
            format_ = HeaderControlItemFormat( item.fmt );
        }
        if ( item.mask & HDI_FILTER )
        {

        }
        if ( item.mask & HDI_HEIGHT )
        {
            dimension_ = item.cxy;
        }
        if ( item.mask & HDI_IMAGE )
        {
            imageIndex_ = item.iImage;
        }
        if ( item.mask & HDI_LPARAM )
        {

        }
        if ( item.mask & HDI_ORDER )
        {
            order_ = item.iOrder;
        }

        if ( item.mask & HDI_STATE )
        {
            auto index = IndexOf( );
            if ( item.state & HDIS_FOCUSED )
            {
                items_->focusedIndex_ = index;
            }
            else if ( index != HeaderControlItems::npos && items_->focusedIndex_ == index )
            {
                items_->focusedIndex_ = HeaderControlItems::npos;
            }
        }
        if ( assignedText && text_ != *assignedText )
        {
            text_ = std::move( *assignedText );
            ++textUpdateState_->revision;
        }


        return *this;
    }


    const HeaderControlItem& HeaderControlItem::AssignTo( HDITEMW& item ) const
    {
        if ( bitmap_ )
        {
            item.hbm = bitmap_;
            item.mask |= HDI_BITMAP;
        }
        else
        {
            item.mask &= ~HDI_BITMAP;
        }
        item.mask |= HDI_FORMAT;
        item.fmt = int( format_ );
        if ( items_->headerControl_->imageList_ )
        {
            item.iImage = imageIndex_;
            item.mask |= HDI_IMAGE;
        }
        else
        {
            item.mask &= ~HDI_IMAGE;
        }
        if ( dimension_ > 0 )
        {
            item.mask |= HDI_HEIGHT;
            item.cxy = dimension_;
        }
        else
        {
            item.mask &= ~HDI_HEIGHT;
        }
        if ( order_ >= 0 )
        {
            item.mask |= HDI_ORDER;
            item.iOrder = order_;
        }
        else
        {
            item.mask &= ~HDI_ORDER;
        }
        if ( text_.empty( ) == false )
        {
            item.mask |= HDI_TEXT;
            item.pszText = (LPWSTR)text_.c_str( );
            item.cchTextMax = int( text_.length( ) );
        }
        else
        {
            item.mask &= ~HDI_TEXT;
        }
        return *this;
    }

    size_t HeaderControlItem::IndexOf( ) const
    {
        return items_->IndexOf( this );
    }

    void HeaderControlItem::DoOnBeginDrag( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnBeginFilterEdit( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnBeginTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnDividerDoubleClick( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnDropDown( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnEndDrag( NMHEADER* pNMHEADER )
    {
    }

    void HeaderControlItem::DoOnEndFilterEdit( NMHEADER* pNMHEADER )
    {
    }

    void HeaderControlItem::DoOnEndTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK )
    {
    }
    void HeaderControlItem::DoOnFilterChange( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO )
    {
    }
    void HeaderControlItem::DoOnItemChanged( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemChanging( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemDoubleClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemKeyDown( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemStateIconClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnTrack( NMHEADER* pNMHEADER )
    {
    }
    void HeaderControlItem::DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW )
    {
    }
    void HeaderControlItem::DoOnRightClicked( const Point& mousePosition )
    {
    }


    void HeaderControlItem::InsertHDITEM( )
    {
        if ( IsHandleCreated( ) )
        {
            HWND hWnd = GetControlHandle( );
            auto index = IndexOf( );
            if ( index == HeaderControlItems::npos || index > static_cast<size_t>( INT_MAX ) )
            {
                throw std::runtime_error( "Header item is not in the control" );
            }
            HDITEMW hditem = { 0, };
            this->AssignTo( hditem );
            if ( Header_InsertItem( hWnd, static_cast<int>( index ), &hditem ) == -1 )
            {
                auto* control = GetControl( );
                if ( !control->IsHandleCreated( ) || control->GetHandle( ) != hWnd ) return;
                ThrowLastOSError( );
            }
        }
    }
    void HeaderControlItem::UpdateHDITEM( )
    {
        if ( IsHandleCreated( ) )
        {
            HWND hWnd = GetControlHandle( );
            int index = int( IndexOf( ) );
            HDITEMW hditem = { 0, };
            this->AssignTo( hditem );
            if ( Header_SetItem( hWnd, index, &hditem ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
    }
    void HeaderControlItem::DeleteHDITEM( )
    {
        auto index = IndexOf( );
        items_->RemoveAt( index );
    }

    // --------------------------------------------------------------------
    // HeaderControlItems
    // --------------------------------------------------------------------
    HeaderControlItems::HeaderControlItems( HeaderControl* theHeaderControl )
        : headerControl_( theHeaderControl ), focusedIndex_( npos )
    {

    }

    void HeaderControlItems::DoOnHandleCreated( )
    {
        std::vector<HeaderControlItem*> snapshot;
        snapshot.reserve( items_.size( ) );
        for ( auto& item : items_ ) snapshot.emplace_back( item.get( ) );
        for ( auto* item : snapshot )
        {
            if ( !headerControl_->IsHandleCreated( ) ) break;
            if ( item && IndexOf( item ) != npos ) item->InsertHDITEM( );
        }
    }


    HeaderControlItems::size_type HeaderControlItems::Count( ) const
    {
        return items_.size( );
    }

    HeaderControlItems::size_type HeaderControlItems::IndexOf( const HeaderControlItem* theItem ) const
    {
        if ( theItem )
        {
            for ( size_type i = 0; i < items_.size( ); i++ )
            {
                auto item = items_.at( i ).get();
                if ( item )
                {
                    if ( item == theItem )
                    {
                        return i;
                    }
                }
            }
        }
        return npos;
    }

    HeaderControlItems::size_type HeaderControlItems::IndexOf( const HeaderControlItem& theItem ) const
    {
        return IndexOf( &theItem );
    }

    const HeaderControlItem* HeaderControlItems::FocusedItem( ) const
    {
        if ( focusedIndex_ < items_.size( ) )
        {
            return items_.at( focusedIndex_ ).get();
        }
        return nullptr;
    }

    HeaderControlItem* HeaderControlItems::FocusedItem( )
    {
        if ( focusedIndex_ < items_.size( ) )
        {
            return items_.at( focusedIndex_ ).get();
        }
        return nullptr;
    }

    HeaderControlItems::size_type HeaderControlItems::FocusedIndex( ) const
    {
        return focusedIndex_;
    }


    const HeaderControlItem* HeaderControlItems::Add( const WideString& headerText )
    {
        auto newItem = std::make_unique<HeaderControlItem>( this, headerText );
        auto result = newItem.get( );
        items_.push_back( std::move( newItem ) );
        ++revision_;
        try
        {
            result->InsertHDITEM( );
        }
        catch ( ... )
        {
            if ( auto index = IndexOf( result ); index != npos )
            {
                items_.erase( items_.begin( ) + index );
                if ( focusedIndex_ == index ) focusedIndex_ = npos;
                else if ( focusedIndex_ != npos && focusedIndex_ > index ) --focusedIndex_;
                ++revision_;
            }
            throw;
        }
        return result;
    }
    const HeaderControlItem* HeaderControlItems::Add( const WideString& headerText, HorizontalAlignment alignment )
    {
        auto newItem = std::make_unique<HeaderControlItem>( this, headerText );
        auto result = newItem.get( );
        result->format_ |= HeaderControlItemFormat( int( alignment ) );
        items_.push_back( std::move( newItem ) );
        ++revision_;
        try
        {
            result->InsertHDITEM( );
        }
        catch ( ... )
        {
            if ( auto index = IndexOf( result ); index != npos )
            {
                items_.erase( items_.begin( ) + index );
                if ( focusedIndex_ == index ) focusedIndex_ = npos;
                else if ( focusedIndex_ != npos && focusedIndex_ > index ) --focusedIndex_;
                ++revision_;
            }
            throw;
        }
        return result;
    }

    HeaderControlItems& HeaderControlItems::RemoveAt( size_type index )
    {
        if ( index < items_.size( ) )
        {
            items_.erase( items_.begin( ) + index );
            if ( focusedIndex_ == index )
            {
                focusedIndex_ = npos;
            }
            else if ( focusedIndex_ != npos && focusedIndex_ > index )
            {
                --focusedIndex_;
            }
            ++revision_;
            if ( headerControl_->IsHandleCreated( ) )
            {
                HWND hWnd = headerControl_->GetHandle( );
                if ( Header_DeleteItem( hWnd, int( index ) ) == FALSE )
                {
                    ThrowLastOSError( );
                }
            }
        }
        return *this;
    }



    // --------------------------------------------------------------------
    // HeaderControl
    // --------------------------------------------------------------------
    class HeaderControlWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        HeaderControlWindowClass( const WindowClass& existingClass );
    };

    WideString HeaderControlWindowClass::windowClassName = WideString( L"CommonHeaderControlWindowClassName" );

    typedef SuperClassMessageDispatcher<HeaderControl> HeaderControlMessageDispatcher;
    WNDPROC HeaderControlMessageDispatcher::ControlProcedure;

    HeaderControlWindowClass::HeaderControlWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        HeaderControlMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = HeaderControlMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }


    HeaderControl::HeaderControl( )
        : Base( ),
          items_( new HeaderControlItems( this ) ),
          bitmapMargin_( DefaultBitmapMargin( ) )
    {

    }

    HeaderControl::~HeaderControl( )
    {
        delete items_;
    }

    WindowClass* HeaderControl::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( HeaderControlWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::header_class_name );
            auto newWindowClass = std::make_unique<HeaderControlWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD HeaderControl::GetStyle( ) const
    {
        return Base::GetStyle( );
    }


    const Windows::ImageList& HeaderControl::ImageList( ) const
    {
        return imageList_;
    }

    HeaderControl& HeaderControl::SetImageList( const Windows::ImageList& theImageList )
    {
        imageList_ = Windows::ImageList(theImageList.Value(),false);
        if ( IsHandleCreated( ) )
        {
            if ( imageList_ )
            {
                Header_SetImageList( GetHandle( ), imageList_.Value( ) );
            }
            else
            {
                Header_SetImageList( GetHandle( ), nullptr );
            }
        }
        return *this;
    }

    const Windows::ImageList& HeaderControl::StateImageList( ) const
    {
        return stateImageList_;
    }
    HeaderControl& HeaderControl::SetStateImageList( const Windows::ImageList& theImageList )
    {
        stateImageList_ = Windows::ImageList(theImageList.Value(), false);
        if ( IsHandleCreated( ) )
        {
            if ( stateImageList_ )
            {
                Header_SetStateImageList( GetHandle( ), stateImageList_.Value( ) );
            }
            else
            {
                Header_SetStateImageList( GetHandle( ), nullptr );
            }
        }
        return *this;
    }




    Rectangle HeaderControl::GetItemRectangle( size_t theIndex ) const
    {
        Rectangle result;
        if ( SendMessage( HDM_GETITEMRECT, WPARAM( theIndex ), LPARAM( &result ) ) == 0 )
        {
            ThrowLastOSError( );
        }
        return result;
    }
    Rectangle HeaderControl::GetItemRectangle( const HeaderControlItem* theItem ) const
    {
        if ( theItem == nullptr )
        {
            ThrowArgumentNull( L"theItem" );
        }
        auto index = items_->IndexOf( theItem );
        if ( index == HeaderControlItems::npos )
        {
            ThrowArgumentNull( L"theItem is not an HeaderControlItem belonging to this HeaderControl" );
        }
        return GetItemRectangle( index );
    }
    Rectangle HeaderControl::GetItemRectangle( const HeaderControlItem& theItem ) const
    {
        auto index = items_->IndexOf( theItem );
        if ( index == HeaderControlItems::npos )
        {
            ThrowArgumentNull( L"theItem is not an HeaderControlItem belonging to this HeaderControl" );
        }
        return GetItemRectangle( index );
    }

    int HeaderControl::DefaultBitmapMargin( )
    {
        return Environment::SystemMetrics::EdgeBorderWidth( ) * 3;
    }


    HeaderControl& HeaderControl::SetBitmapMargin( int theMargin )
    {
        bitmapMargin_ = theMargin;
        if ( IsHandleCreated( ) )
        {
            SendMessage( HDM_SETBITMAPMARGIN, theMargin );
        }
        return *this;
    }


    void HeaderControl::DoOnHandleCreated( )
    {
        auto handle = GetHandle( );
        Header_SetImageList( handle, imageList_.Value( ) );
        Header_SetStateImageList( handle, stateImageList_.Value( ) );
        SendMessage( HDM_SETBITMAPMARGIN, bitmapMargin_ );
        items_->DoOnHandleCreated( );
        Base::DoOnHandleCreated( );
    }
    void HeaderControl::DoOnWindowSubClassed( )
    {
    }

    void HeaderControl::DoOnBeginDrag( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginDrag( pNMHEADER );
        OnBeginDrag( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnBeginFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginFilterEdit( pNMHEADER );
        OnBeginFilterEdit( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnBeginTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnBeginTrack( pNMHEADER );
        OnBeginTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnDividerDoubleClick( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnDividerDoubleClick( pNMHEADER );
        OnDividerDoubleClick( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnDropDown( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnDropDown( pNMHEADER );
        OnDropDown( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnEndDrag( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndDrag( pNMHEADER );
        OnEndDrag( this, pNMHEADER, item );
    }

    void HeaderControl::DoOnEndFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndFilterEdit( pNMHEADER );
        OnEndFilterEdit( this, pNMHEADER, item );
    }

    void HeaderControl::DoOnEndTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnEndTrack( pNMHEADER );
        OnEndTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK, HeaderControlItem& item )
    {
        item.DoOnFilterButtonClicked( pNMHDFILTERBTNCLICK );
        OnFilterButtonClicked( this, pNMHDFILTERBTNCLICK, item );
    }
    void HeaderControl::DoOnFilterChange( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnFilterChange( pNMHEADER );
        OnFilterChange( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO, HeaderControlItem& item )
    {
        item.DoOnGetDispInfo( pNMHDDISPINFO );
        OnGetDispInfo( this, pNMHDDISPINFO, item );
    }
    void HeaderControl::DoOnItemChanged( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemChanged( pNMHEADER );
        OnItemChanged( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemChanging( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemChanging( pNMHEADER );
        OnItemChanging( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemClicked( pNMHEADER );
        OnItemClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemDoubleClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemDoubleClicked( pNMHEADER );
        OnItemDoubleClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemKeyDown( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemKeyDown( pNMHEADER );
        OnItemKeyDown( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemStateIconClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemStateIconClicked( pNMHEADER );
        OnItemStateIconClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnItemOverflowButtonClicked( pNMHEADER );
        OnItemOverflowButtonClicked( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnTrack( NMHEADER* pNMHEADER, HeaderControlItem& item )
    {
        item.DoOnTrack( pNMHEADER );
        OnTrack( this, pNMHEADER, item );
    }
    void HeaderControl::DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW )
    {
        OnCustomDraw( this, pNMCUSTOMDRAW );
    }
    void HeaderControl::DoOnRightClicked( const Point& mousePosition )
    {
        OnRightClicked( this, mousePosition );
    }
    void HeaderControl::DoOnCaptureReleased( const Point& mousePosition )
    {
        OnCaptureReleased( this, mousePosition );
    }


    void HeaderControl::DoOnNotify( Message& message )
    {
        const auto revision = items_->revision_;
        Base::DoOnNotify( message );
        if ( message.handled || message.message != REFLECTED_WM_NOTIFY ||
             !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( items_->revision_ == revision )
        {
            NMHDR* pNMHDR = (NMHDR*)message.lParam;
            if ( pNMHDR )
            {
                std::optional<int> itemIndex;
                switch ( pNMHDR->code )
                {
                    case HDN_FILTERBTNCLICK:
                        itemIndex = reinterpret_cast<NMHDFILTERBTNCLICK*>( pNMHDR )->iItem;
                        break;
                    case HDN_GETDISPINFO:
                        itemIndex = reinterpret_cast<NMHDDISPINFO*>( pNMHDR )->iItem;
                        break;
                    case HDN_BEGINDRAG:
                    case HDN_BEGINFILTEREDIT:
                    case HDN_BEGINTRACK:
                    case HDN_DIVIDERDBLCLICK:
                    case HDN_DROPDOWN:
                    case HDN_ENDDRAG:
                    case HDN_ENDFILTEREDIT:
                    case HDN_ENDTRACK:
                    case HDN_FILTERCHANGE:
                    case HDN_ITEMCHANGED:
                    case HDN_ITEMCHANGING:
                    case HDN_ITEMCLICK:
                    case HDN_ITEMDBLCLICK:
                    case HDN_ITEMKEYDOWN:
                    case HDN_ITEMSTATEICONCLICK:
                    case HDN_OVERFLOWCLICK:
                    case HDN_TRACK:
                        itemIndex = reinterpret_cast<NMHEADER*>( pNMHDR )->iItem;
                        break;
                }
                if ( itemIndex && ( *itemIndex < 0 ||
                     static_cast<size_t>( *itemIndex ) >= items_->items_.size( ) ) )
                {
                    return;
                }
                switch ( pNMHDR->code )
                {
                    case HDN_BEGINDRAG:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get();
                        this->DoOnBeginDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_BEGINTRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnBeginTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DIVIDERDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDividerDoubleClick( pNMHEADER, *item );
                    }
                    break;
                    case HDN_DROPDOWN:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnDropDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDDRAG:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndDrag( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDFILTEREDIT:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndFilterEdit( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ENDTRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnEndTrack( pNMHEADER, *item );
                    }
                    break;
                    case HDN_FILTERBTNCLICK:
                    {
                        NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK = (NMHDFILTERBTNCLICK*)pNMHDR;
                        auto item = items_->items_.at( pNMHDFILTERBTNCLICK->iItem ).get( );
                        this->DoOnFilterButtonClicked( pNMHDFILTERBTNCLICK, *item );
                    }
                    break;
                    case HDN_FILTERCHANGE:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnFilterChange( pNMHEADER, *item );
                    }
                    break;
                    case HDN_GETDISPINFO:
                    {
                        NMHDDISPINFO* pNMHDDISPINFO = (NMHDDISPINFO*)pNMHDR;
                        auto item = items_->items_.at( pNMHDDISPINFO->iItem ).get( );
                        this->DoOnGetDispInfo( pNMHDDISPINFO, *item );
                    }
                    break;
                    case HDN_ITEMCHANGED:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanged( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCHANGING:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemChanging( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMDBLCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemDoubleClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMKEYDOWN:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemKeyDown( pNMHEADER, *item );
                    }
                    break;
                    case HDN_ITEMSTATEICONCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemStateIconClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_OVERFLOWCLICK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnItemOverflowButtonClicked( pNMHEADER, *item );
                    }
                    break;
                    case HDN_TRACK:
                    {
                        NMHEADER* pNMHEADER = (NMHEADER*)pNMHDR;
                        auto item = items_->items_.at( pNMHEADER->iItem ).get( );
                        this->DoOnTrack( pNMHEADER, *item );
                    }
                    break;
                    case NM_CUSTOMDRAW:
                    {
                        NMCUSTOMDRAW* pNMCUSTOMDRAW = (NMCUSTOMDRAW*)pNMHDR;
                        this->DoOnCustomDraw( pNMCUSTOMDRAW );
                    }
                    break;
                    case NM_RCLICK:
                    {
                        Point pt( message.pt );
                        this->DoOnRightClicked( pt );
                    }
                    break;
                    case NM_RELEASEDCAPTURE:
                    {
                        Point pt( message.pt );
                        this->DoOnCaptureReleased( pt );
                    }
                    break;
                };
            }
        }
    }



    // --------------------------------------------------------------------
    // ListView
    // --------------------------------------------------------------------
    class ListViewWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        ListViewWindowClass( const WindowClass& existingClass );
    };

    WideString ListViewWindowClass::windowClassName = WideString( L"CommonListViewWindowClassName" );

    typedef SuperClassMessageDispatcher<ListView> ListViewMessageDispatcher;
    WNDPROC ListViewMessageDispatcher::ControlProcedure;

    ListViewWindowClass::ListViewWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        ListViewMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = ListViewMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    ListView::ListView( )
        : Base( )
    {

    }

    WindowClass* ListView::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ListViewWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::listview_class_name );
            auto newWindowClass = std::make_unique<ListViewWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD ListView::GetStyle( ) const
    {
        return ( Base::GetStyle( ) & ~LVS_TYPEMASK ) | static_cast<DWORD>( viewMode_ );
    }

    ListViewMode ListView::ViewMode( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return viewMode_;
        }
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        return static_cast<ListViewMode>( style & LVS_TYPEMASK );
    }

    void ListView::SetViewMode( ListViewMode mode )
    {
        if ( mode != ListViewMode::LargeIcon && mode != ListViewMode::Details &&
             mode != ListViewMode::SmallIcon && mode != ListViewMode::List )
        {
            throw std::invalid_argument( "Invalid list view mode" );
        }
        if ( IsHandleCreated( ) )
        {
            auto handle = GetHandle( );
            auto style = ::GetWindowLongPtrW( handle, GWL_STYLE );
            auto newStyle = ( style & ~static_cast<LONG_PTR>( LVS_TYPEMASK ) ) |
                static_cast<LONG_PTR>( mode );
            if ( style != newStyle )
            {
                ::SetLastError( ERROR_SUCCESS );
                if ( !::SetWindowLongPtrW( handle, GWL_STYLE, newStyle ) && ::GetLastError( ) != ERROR_SUCCESS )
                {
                    ThrowLastOSError( );
                }
                ::InvalidateRect( handle, nullptr, TRUE );
            }
        }
        viewMode_ = mode;
    }

    int ListView::ColumnCount( ) const
    {
        if ( !IsHandleCreated( ) ) return static_cast<int>( columns_.size( ) );
        auto header = reinterpret_cast<HWND>( SendMessage( LVM_GETHEADER ) );
        if ( !header )
        {
            LVCOLUMNW column{ };
            column.mask = LVCF_WIDTH;
            int count = 0;
            while ( SendMessage( LVM_GETCOLUMNW, count, reinterpret_cast<LPARAM>( &column ) ) )
            {
                if ( count == ( std::numeric_limits<int>::max )( ) )
                {
                    throw std::length_error( "Too many list view columns" );
                }
                ++count;
            }
            return count;
        }
        auto count = ::SendMessageW( header, HDM_GETITEMCOUNT, 0, 0 );
        if ( count < 0 || count > ( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view column count" );
        }
        return static_cast<int>( count );
    }

    WideString ListView::ColumnText( int index ) const
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( !IsHandleCreated( ) ) return columns_[static_cast<size_t>( index )].text;
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVCOLUMNW column{ };
            column.mask = LVCF_TEXT;
            column.pszText = buffer.data( );
            column.cchTextMax = static_cast<int>( capacity );
            if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
            {
                throw std::runtime_error( "Unable to read list view column text" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) )
            {
                throw std::runtime_error( "List view column text was not terminated" );
            }
            auto length = static_cast<size_t>( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "List view column text is too long" );
            }
            capacity *= 2;
        }
    }

    int ListView::ColumnWidth( int index ) const
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( !IsHandleCreated( ) ) return columns_[static_cast<size_t>( index )].width;
        LVCOLUMNW column{ };
        column.mask = LVCF_WIDTH;
        if ( !SendMessage( LVM_GETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
        {
            throw std::runtime_error( "Unable to read list view column width" );
        }
        return column.cx;
    }

    int ListView::AddColumn( const WideString& text, int width )
    {
        if ( width < 0 || text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "Invalid list view column text or width" );
        }
        auto count = ColumnCount( );
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many list view columns" );
        }
        if ( !IsHandleCreated( ) )
        {
            columns_.push_back( Column{ text, width } );
            return count;
        }
        LVCOLUMNW column{ };
        column.mask = LVCF_TEXT | LVCF_WIDTH;
        column.pszText = const_cast<wchar_t*>( text.c_str( ) );
        column.cx = width;
        auto result = SendMessage( LVM_INSERTCOLUMNW, count, reinterpret_cast<LPARAM>( &column ) );
        if ( result < 0 ) throw std::runtime_error( "Unable to add list view column" );
        if ( count > 0 )
        {
            for ( int index = 0, itemCount = ItemCount( ); index < itemCount; ++index )
            {
                SetSubItemText( index, count, L"" );
            }
        }
        return static_cast<int>( result );
    }

    void ListView::SetColumnWidth( int index, int width )
    {
        if ( index < 0 || index >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( width < 0 ) throw std::invalid_argument( "Invalid list view column width" );
        if ( IsHandleCreated( ) )
        {
            LVCOLUMNW column{ };
            column.mask = LVCF_WIDTH;
            column.cx = width;
            if ( !SendMessage( LVM_SETCOLUMNW, index, reinterpret_cast<LPARAM>( &column ) ) )
            {
                throw std::runtime_error( "Unable to set list view column width" );
            }
        }
        else
        {
            columns_[static_cast<size_t>( index )].width = width;
        }
    }

    void ListView::RemoveColumn( int index )
    {
        auto columnCount = ColumnCount( );
        if ( index < 0 || index >= columnCount )
        {
            throw std::out_of_range( "Invalid list view column index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto itemCount = ItemCount( );
            std::vector<Item> items;
            items.reserve( static_cast<size_t>( itemCount ) );
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                Item item{ ItemText( itemIndex ), { } };
                for ( int column = 1; column < columnCount; ++column )
                {
                    if ( column != index ) item.subitems.push_back( ReadItemText( itemIndex, column ) );
                }
                if ( index == 0 && !item.subitems.empty( ) ) item.subitems.pop_back( );
                items.push_back( std::move( item ) );
            }
            if ( !SendMessage( LVM_DELETECOLUMN, index ) )
            {
                throw std::runtime_error( "Unable to remove list view column" );
            }
            for ( int itemIndex = 0; itemIndex < itemCount; ++itemIndex )
            {
                const auto& item = items[static_cast<size_t>( itemIndex )];
                SetItemText( itemIndex, item.text );
                for ( size_t subitem = 0; subitem < item.subitems.size( ); ++subitem )
                {
                    SetSubItemText( itemIndex, static_cast<int>( subitem + 1 ), item.subitems[subitem] );
                }
            }
        }
        else
        {
            columns_.erase( columns_.begin( ) + index );
            for ( auto& item : items_ )
            {
                if ( index == 0 )
                {
                    auto remaining = columns_.empty( ) ? size_t( 0 ) : columns_.size( ) - 1;
                    if ( item.subitems.size( ) > remaining ) item.subitems.resize( remaining );
                }
                else if ( static_cast<size_t>( index ) <= item.subitems.size( ) )
                {
                    item.subitems.erase( item.subitems.begin( ) + index - 1 );
                }
            }
        }
    }

    int ListView::ItemCount( ) const
    {
        if ( !IsHandleCreated( ) ) return static_cast<int>( items_.size( ) );
        auto count = SendMessage( LVM_GETITEMCOUNT );
        if ( count < 0 || count > ( std::numeric_limits<int>::max )( ) )
        {
            throw std::runtime_error( "Unable to read list view item count" );
        }
        return static_cast<int>( count );
    }

    WideString ListView::ItemText( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( !IsHandleCreated( ) ) return items_[static_cast<size_t>( index )].text;
        return ReadItemText( index, 0 );
    }

    WideString ListView::ReadItemText( int index, int subitem ) const
    {
        size_t capacity = 256;
        for ( ;; )
        {
            std::vector<wchar_t> buffer( capacity );
            LVITEMW item{ };
            item.iSubItem = subitem;
            item.pszText = buffer.data( );
            item.cchTextMax = static_cast<int>( capacity );
            auto length = SendMessage( LVM_GETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) );
            if ( length < 0 || static_cast<size_t>( length ) >= capacity )
            {
                throw std::runtime_error( "Unable to read list view item text" );
            }
            if ( static_cast<size_t>( length ) < capacity - 1 )
            {
                return WideString( buffer.data( ), static_cast<size_t>( length ) );
            }
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
            {
                throw std::length_error( "List view item text is too long" );
            }
            capacity *= 2;
        }
    }

    void ListView::SetItemText( int index, const WideString& text )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view item contains an embedded null" );
        }
        if ( IsHandleCreated( ) )
        {
            LVITEMW item{ };
            item.iSubItem = 0;
            item.pszText = const_cast<wchar_t*>( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view item text" );
            }
        }
        else
        {
            items_[static_cast<size_t>( index )].text = text;
        }
    }

    WideString ListView::SubItemText( int index, int columnIndex ) const
    {
        if ( index < 0 || index >= ItemCount( ) || columnIndex <= 0 || columnIndex >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view item or subitem index" );
        }
        if ( IsHandleCreated( ) ) return ReadItemText( index, columnIndex );
        const auto& subitems = items_[static_cast<size_t>( index )].subitems;
        auto offset = static_cast<size_t>( columnIndex - 1 );
        return offset < subitems.size( ) ? subitems[offset] : WideString( );
    }

    void ListView::SetSubItemText( int index, int columnIndex, const WideString& text )
    {
        if ( index < 0 || index >= ItemCount( ) || columnIndex <= 0 || columnIndex >= ColumnCount( ) )
        {
            throw std::out_of_range( "Invalid list view item or subitem index" );
        }
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view subitem contains an embedded null" );
        }
        if ( IsHandleCreated( ) )
        {
            LVITEMW item{ };
            item.iSubItem = columnIndex;
            item.pszText = const_cast<wchar_t*>( text.c_str( ) );
            if ( !SendMessage( LVM_SETITEMTEXTW, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to set list view subitem text" );
            }
        }
        else
        {
            auto& subitems = items_[static_cast<size_t>( index )].subitems;
            auto offset = static_cast<size_t>( columnIndex - 1 );
            if ( offset >= subitems.size( ) ) subitems.resize( offset + 1 );
            subitems[offset] = text;
        }
    }

    int ListView::AddItem( const WideString& text )
    {
        if ( text.find( L'\0' ) != WideString::npos )
        {
            throw std::invalid_argument( "List view item contains an embedded null" );
        }
        auto count = ItemCount( );
        if ( count == ( std::numeric_limits<int>::max )( ) )
        {
            throw std::length_error( "Too many list view items" );
        }
        if ( !IsHandleCreated( ) )
        {
            items_.push_back( Item{ text, { } } );
            return count;
        }
        LVITEMW item{ };
        item.mask = LVIF_TEXT;
        item.iItem = count;
        item.pszText = const_cast<wchar_t*>( text.c_str( ) );
        auto result = SendMessage( LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
        if ( result < 0 ) throw std::runtime_error( "Unable to add list view item" );
        return static_cast<int>( result );
    }

    void ListView::RemoveItem( int index )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            if ( !SendMessage( LVM_DELETEITEM, index ) )
            {
                throw std::runtime_error( "Unable to remove list view item" );
            }
        }
        else
        {
            items_.erase( items_.begin( ) + index );
            auto it = std::lower_bound( selectedIndices_.begin( ), selectedIndices_.end( ), index );
            if ( it != selectedIndices_.end( ) && *it == index )
            {
                it = selectedIndices_.erase( it );
            }
            for ( ; it != selectedIndices_.end( ); ++it ) --*it;
        }
        NotifySelectionChanged( );
    }

    void ListView::ClearItems( )
    {
        if ( IsHandleCreated( ) )
        {
            if ( !SendMessage( LVM_DELETEALLITEMS ) )
            {
                throw std::runtime_error( "Unable to clear list view items" );
            }
        }
        else
        {
            items_.clear( );
            selectedIndices_.clear( );
        }
        NotifySelectionChanged( );
    }

    std::vector<int> ListView::SelectedIndices( ) const
    {
        if ( !IsHandleCreated( ) ) return selectedIndices_;
        std::vector<int> selected;
        int index = -1;
        while ( ( index = static_cast<int>( SendMessage( LVM_GETNEXTITEM,
            static_cast<WPARAM>( index ), LVNI_SELECTED ) ) ) >= 0 )
        {
            selected.push_back( index );
        }
        return selected;
    }

    bool ListView::IsItemSelected( int index ) const
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            return ( SendMessage( LVM_GETITEMSTATE, index, LVIS_SELECTED ) & LVIS_SELECTED ) != 0;
        }
        return std::binary_search( selectedIndices_.begin( ), selectedIndices_.end( ), index );
    }

    void ListView::SetItemSelected( int index, bool selected )
    {
        if ( index < 0 || index >= ItemCount( ) )
        {
            throw std::out_of_range( "Invalid list view item index" );
        }
        if ( IsHandleCreated( ) )
        {
            auto handle = GetHandle( );
            LVITEMW item{ };
            item.stateMask = LVIS_SELECTED;
            item.state = selected ? LVIS_SELECTED : 0;
            if ( !SendMessage( LVM_SETITEMSTATE, index, reinterpret_cast<LPARAM>( &item ) ) )
            {
                throw std::runtime_error( "Unable to change list view selection" );
            }
            if ( !IsHandleCreated( ) || GetHandle( ) != handle ) return;
        }
        else
        {
            auto it = std::lower_bound( selectedIndices_.begin( ), selectedIndices_.end( ), index );
            if ( selected && ( it == selectedIndices_.end( ) || *it != index ) )
            {
                selectedIndices_.insert( it, index );
            }
            else if ( !selected && it != selectedIndices_.end( ) && *it == index )
            {
                selectedIndices_.erase( it );
            }
        }
        NotifySelectionChanged( );
    }

    void ListView::NotifySelectionChanged( )
    {
        if ( IsHandleCreated( ) && suppressSelectionNotifications_ ) return;
        auto selected = SelectedIndices( );
        if ( notifiedIndices_ != selected )
        {
            notifiedIndices_ = std::move( selected );
            OnSelectedIndicesChanged( this );
        }
    }

    void ListView::CaptureItems( )
    {
        if ( IsHandleCreated( ) && !restoringItems_ )
        {
            auto count = ItemCount( );
            auto columnCount = ColumnCount( );
            std::vector<Item> items;
            items.reserve( static_cast<size_t>( count ) );
            for ( int index = 0; index < count; ++index )
            {
                Item item{ ItemText( index ), { } };
                for ( int column = 1; column < columnCount; ++column )
                {
                    item.subitems.push_back( ReadItemText( index, column ) );
                }
                items.push_back( std::move( item ) );
            }
            auto selected = SelectedIndices( );
            std::vector<Column> columns;
            columns.reserve( static_cast<size_t>( columnCount ) );
            for ( int index = 0; index < columnCount; ++index )
            {
                columns.push_back( Column{ ColumnText( index ), ColumnWidth( index ) } );
            }
            items_ = std::move( items );
            selectedIndices_ = std::move( selected );
            columns_ = std::move( columns );
        }
    }

    void ListView::DoOnHandleCreated( )
    {
        restoringItems_ = true;
        suppressSelectionNotifications_ = true;
        for ( const auto& column : columns_ )
        {
            AddColumn( column.text, column.width );
        }
        for ( const auto& item : items_ )
        {
            auto index = AddItem( item.text );
            for ( size_t column = 0; column < item.subitems.size( ); ++column )
            {
                SetSubItemText( index, static_cast<int>( column + 1 ), item.subitems[column] );
            }
        }
        for ( int index : selectedIndices_ )
        {
            SetItemSelected( index, true );
        }
        notifiedIndices_ = SelectedIndices( );
        suppressSelectionNotifications_ = false;
        Base::DoOnHandleCreated( );
        restoringItems_ = false;
    }

    void ListView::DoOnWindowSubClassed( )
    {
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        if ( style & LVS_OWNERDATA )
        {
            throw std::logic_error( "Virtual list views are not supported" );
        }
        if ( !items_.empty( ) || !columns_.empty( ) )
        {
            throw std::logic_error( "Cannot subclass a list view with cached items or columns" );
        }
        Base::DoOnWindowSubClassed( );
        viewMode_ = ViewMode( );
        notifiedIndices_ = SelectedIndices( );
        suppressSelectionNotifications_ = false;
    }

    void ListView::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        if ( IsHandleCreated( ) )
        {
            viewMode_ = ViewMode( );
            CaptureItems( );
        }
    }

    void ListView::DoOnDestroy( Message& message )
    {
        if ( IsHandleCreated( ) )
        {
            viewMode_ = ViewMode( );
            CaptureItems( );
            if ( restoringItems_ )
            {
                notifiedIndices_ = selectedIndices_;
            }
        }
        suppressSelectionNotifications_ = true;
        Base::DoOnDestroy( message );
    }

    void ListView::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == LVN_ITEMCHANGED )
            {
                auto* change = reinterpret_cast<NMLISTVIEW*>( header );
                if ( ( change->uChanged & LVIF_STATE ) &&
                     ( ( change->uOldState ^ change->uNewState ) & LVIS_SELECTED ) )
                {
                    NotifySelectionChanged( );
                }
            }
        }
    }

    // --------------------------------------------------------------------
    // MonthCalendar
    // --------------------------------------------------------------------
    class MonthCalendarWindowClass : public WindowClass
    {
    public:
        typedef WindowClass Base;
        static WideString windowClassName;
        MonthCalendarWindowClass( const WindowClass& existingClass );
    };

    WideString MonthCalendarWindowClass::windowClassName = WideString( L"CommonMonthCalendarWindowClassName" );

    typedef SuperClassMessageDispatcher<MonthCalendar> MonthCalendarMessageDispatcher;
    WNDPROC MonthCalendarMessageDispatcher::ControlProcedure;

    MonthCalendarWindowClass::MonthCalendarWindowClass( const WindowClass& existingClass )
        : Base( existingClass )
    {
        MonthCalendarMessageDispatcher::ControlProcedure = existingClass.Procedure( );
        SetName( windowClassName );
        WNDPROC procedure = MonthCalendarMessageDispatcher::WndProc;
        SetProcedure( procedure );
    }

    MonthCalendar::MonthCalendar( )
        : Base( )
    {
        SYSTEMTIME now{ };
        ::GetLocalTime( &now );
        now.wHour = now.wMinute = now.wSecond = now.wMilliseconds = 0;
        selectionStart_ = Harlinn::Common::Core::DateTime(
            Harlinn::Common::Core::DateTime::SystemTimeToTicks( now ) );
        selectionEnd_ = notifiedStart_ = notifiedEnd_ = selectionStart_;
    }

    WindowClass* MonthCalendar::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( MonthCalendarWindowClass::windowClassName );
        if ( !windowClass )
        {
            auto windowsWindowClass = Application::GetWindowClass( WindowClass::monthcal_class_name );
            auto newWindowClass = std::make_unique<MonthCalendarWindowClass>( *windowsWindowClass );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD MonthCalendar::GetStyle( ) const
    {
        return Base::GetStyle( ) | MCS_MULTISELECT;
    }

    void MonthCalendar::CaptureSelection( )
    {
        if ( IsHandleCreated( ) )
        {
            SYSTEMTIME values[2]{ };
            if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
            {
                throw std::runtime_error( "Unable to read calendar selection" );
            }
            using Harlinn::Common::Core::DateTime;
            selectionStart_ = DateTime( DateTime::SystemTimeToTicks( values[0] ) ).Date( );
            selectionEnd_ = DateTime( DateTime::SystemTimeToTicks( values[1] ) ).Date( );
            maxSelectionCount_ = MaxSelectionCount( );
        }
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionStart( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionStart_;
        SYSTEMTIME values[2]{ };
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[0] ) ).Date( );
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionEnd( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionEnd_;
        SYSTEMTIME values[2]{ };
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[1] ) ).Date( );
    }

    int MonthCalendar::MaxSelectionCount( ) const
    {
        if ( !IsHandleCreated( ) ) return maxSelectionCount_;
        auto count = SendMessage( MCM_GETMAXSELCOUNT );
        if ( count <= 0 ) throw std::runtime_error( "Unable to read calendar selection limit" );
        return static_cast<int>( count );
    }

    void MonthCalendar::NotifySelectionChanged( )
    {
        CaptureSelection( );
        if ( notifiedStart_.Ticks( ) != selectionStart_.Ticks( ) ||
             notifiedEnd_.Ticks( ) != selectionEnd_.Ticks( ) )
        {
            notifiedStart_ = selectionStart_;
            notifiedEnd_ = selectionEnd_;
            OnSelectionChanged( this );
        }
    }

    void MonthCalendar::SetSelectionRange( Harlinn::Common::Core::DateTime start,
        Harlinn::Common::Core::DateTime end )
    {
        using Harlinn::Common::Core::DateTime;
        auto minimum = DateTime( 1753, 1, 1 ).Ticks( );
        auto maximum = DateTime( 9998, 12, 31 ).Ticks( );
        if ( start.Ticks( ) < minimum || start.Ticks( ) > maximum ||
             end.Ticks( ) < minimum || end.Ticks( ) > maximum )
        {
            throw std::out_of_range( "Calendar date is outside the supported range" );
        }
        if ( start.Ticks( ) % DateTime::TicksPerDay || end.Ticks( ) % DateTime::TicksPerDay ||
             start.Ticks( ) > end.Ticks( ) )
        {
            throw std::invalid_argument( "Calendar selection must be an ordered range of dates" );
        }
        if ( ( end.Ticks( ) - start.Ticks( ) ) / DateTime::TicksPerDay + 1 > MaxSelectionCount( ) )
        {
            throw std::out_of_range( "Calendar selection exceeds the maximum count" );
        }
        notifiedStart_ = SelectionStart( );
        notifiedEnd_ = SelectionEnd( );
        if ( IsHandleCreated( ) )
        {
            SYSTEMTIME values[2]{ };
            start.AssingTo( values[0] );
            end.AssingTo( values[1] );
            if ( !SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) ) )
            {
                throw std::runtime_error( "Unable to set calendar selection" );
            }
        }
        else
        {
            selectionStart_ = start;
            selectionEnd_ = end;
        }
        NotifySelectionChanged( );
    }

    void MonthCalendar::SetMaxSelectionCount( int value )
    {
        using Harlinn::Common::Core::DateTime;
        if ( value <= 0 || ( SelectionEnd( ).Ticks( ) - SelectionStart( ).Ticks( ) ) /
            DateTime::TicksPerDay + 1 > value )
        {
            throw std::out_of_range( "Invalid calendar maximum selection count" );
        }
        if ( IsHandleCreated( ) && !SendMessage( MCM_SETMAXSELCOUNT, value ) )
        {
            throw std::runtime_error( "Unable to set calendar selection limit" );
        }
        maxSelectionCount_ = value;
    }

    void MonthCalendar::DoOnHandleCreated( )
    {
        SYSTEMTIME values[2]{ };
        selectionStart_.AssingTo( values[0] );
        selectionEnd_.AssingTo( values[1] );
        restoringSelection_ = true;
        auto maxSet = SendMessage( MCM_SETMAXSELCOUNT, maxSelectionCount_ );
        auto selectionSet = maxSet && SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) );
        restoringSelection_ = false;
        if ( !selectionSet ) throw std::runtime_error( "Unable to restore calendar selection" );
        notifiedStart_ = selectionStart_;
        notifiedEnd_ = selectionEnd_;
        Base::DoOnHandleCreated( );
    }

    void MonthCalendar::DoOnWindowSubClassed( )
    {
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        if ( !( style & MCS_MULTISELECT ) )
        {
            throw std::logic_error( "Calendar must support range selection" );
        }
        Base::DoOnWindowSubClassed( );
        CaptureSelection( );
        notifiedStart_ = selectionStart_;
        notifiedEnd_ = selectionEnd_;
    }

    void MonthCalendar::DoBeforeHandleDestroy( )
    {
        Base::DoBeforeHandleDestroy( );
        CaptureSelection( );
    }

    void MonthCalendar::DoOnDestroy( Message& message )
    {
        CaptureSelection( );
        Base::DoOnDestroy( message );
    }

    void MonthCalendar::DoOnNotify( Message& message )
    {
        Base::DoOnNotify( message );
        if ( message.handled || !IsHandleCreated( ) || GetHandle( ) != message.hwnd ) return;
        if ( message.message == REFLECTED_WM_NOTIFY && !restoringSelection_ )
        {
            auto* header = reinterpret_cast<NMHDR*>( message.lParam );
            if ( header && header->code == MCN_SELCHANGE ) NotifySelectionChanged( );
        }
    }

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
            Application::RegisterWindowClass( std::move(newWindowClass) );
        }
        return windowClass;
    }

    DWORD TextEdit::GetStyle( ) const
    {
        return Base::GetStyle( ) | static_cast<UInt32>( editStyle_ );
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
            if ( !SendMessage( EM_GETCUEBANNER, reinterpret_cast<WPARAM>( buffer.data( ) ),
                static_cast<LPARAM>( capacity ) ) )
            {
                throw std::runtime_error( "Unable to read edit control cue banner" );
            }
            auto end = std::find( buffer.begin( ), buffer.end( ), L'\0' );
            if ( end == buffer.end( ) ) throw std::runtime_error( "Cue banner was not terminated" );
            auto length = static_cast<size_t>( end - buffer.begin( ) );
            if ( length < capacity - 1 ) return WideString( buffer.data( ), length );
            if ( capacity > static_cast<size_t>( ( std::numeric_limits<int>::max )( ) ) / 2 )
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
            reinterpret_cast<LPARAM>( text ) ) )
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
        int lineLength = static_cast<int>( SendMessage( EM_LINELENGTH, static_cast<WPARAM>( lineIndex ) ) );
        WideString text = Text( );
        auto start = static_cast<size_t>( lineIndex );
        auto length = static_cast<size_t>( lineLength );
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
        SendMessage( EM_SETSEL, 0, static_cast<LPARAM>( -1 ) );
        return *this;
    }

    WideString TextEdit::SelectedText( ) const
    {
        auto selection = Selection( );
        auto text = Text( );
        auto start = static_cast<size_t>( selection.Start( ) );
        auto end = static_cast<size_t>( selection.End( ) );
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
        SendMessage( EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>( text.c_str( ) ) );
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
        if ( theText && theText[0] )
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
        if ( theText && theText[0] )
        {
            WideString s( theText );
            Append( s );
        }
        return *this;
    }



    // --------------------------------------------------------------------
    // TextBox
    // --------------------------------------------------------------------
    TextBox::TextBox( ) = default;

    DWORD TextBox::GetStyle( ) const
    {
        DWORD style = Base::GetStyle( ) | ES_AUTOHSCROLL;
        if ( multiline_ )
        {
            style |= ES_MULTILINE | ES_AUTOVSCROLL;
        }
        if ( readOnly_ )
        {
            style |= ES_READONLY;
        }
        return style;
    }

    void TextBox::HandleMessage( Message& message )
    {
        Base::HandleMessage( message );
        if ( message.message == EM_SETLIMITTEXT && !message.handled )
        {
            maxLength_ = static_cast<unsigned int>( message.wParam );
        }
    }

    void TextBox::DoOnHandleCreated( )
    {
        SendMessage( EM_SETLIMITTEXT, maxLength_ );
        Base::DoOnHandleCreated( );
    }

    void TextBox::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        multiline_ = ( style & ES_MULTILINE ) != 0;
        readOnly_ = ( style & ES_READONLY ) != 0;
        maxLength_ = static_cast<unsigned int>( SendMessage( EM_GETLIMITTEXT ) );
    }

    void TextBox::DoOnBeforeRecreatingHandle( )
    {
        Base::DoOnBeforeRecreatingHandle( );
        readOnly_ = ReadOnly( );
    }

    void TextBox::DoOnCommand( Message& message )
    {
        Base::DoOnCommand( message );
        if ( message.message == REFLECTED_WM_COMMAND && HIWORD( message.wParam ) == EN_CHANGE )
        {
            OnTextChanged( this );
        }
    }

    bool TextBox::Multiline( ) const
    {
        return multiline_;
    }

    void TextBox::SetMultiline( bool value )
    {
        if ( multiline_ != value )
        {
            if ( IsSubClassed( ) )
            {
                throw std::logic_error( "Cannot change multiline mode on a subclassed edit" );
            }
            struct ModeRollback
            {
                TextBox& control;
                bool& mode;
                bool previous;
                bool committed = false;
                ~ModeRollback( ) noexcept
                {
                    if ( !committed )
                    {
                        if ( control.IsHandleCreated( ) )
                        {
                            mode = ( ::GetWindowLongPtrW( control.GetHandle( ), GWL_STYLE ) & ES_MULTILINE ) != 0;
                        }
                        else
                        {
                            mode = previous;
                        }
                    }
                }
            } rollback{ *this, multiline_, multiline_ };
            multiline_ = value;
            RecreateHandle( );
            rollback.committed = true;
        }
    }

    bool TextBox::ReadOnly( ) const
    {
        if ( IsHandleCreated( ) )
        {
            return ( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) & ES_READONLY ) != 0;
        }
        return readOnly_;
    }

    void TextBox::SetReadOnly( bool value )
    {
        if ( IsHandleCreated( ) && !SendMessage( EM_SETREADONLY, value ? TRUE : FALSE ) )
        {
            throw std::runtime_error( "Unable to set edit control read-only state" );
        }
        readOnly_ = value;
    }

    unsigned int TextBox::MaxLength( ) const
    {
        return maxLength_;
    }

    void TextBox::SetMaxLength( unsigned int value )
    {
        maxLength_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( EM_SETLIMITTEXT, value );
        }
    }

    TextBox& TextBox::SetTextLimit( UINT value )
    {
        SetMaxLength( value );
        return *this;
    }

    // --------------------------------------------------------------------
    // MaskedTextBox
    // --------------------------------------------------------------------
    MaskedTextBox::Editor::Editor( MaskedTextBox& owner ) : owner_( owner )
    {
    }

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
                const wchar_t character = static_cast<wchar_t>( message.wParam );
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
            wchar_t character = mask[i];
            if ( character < L' ' ) throw std::invalid_argument( "Mask contains a control character" );
            if ( character == L'\\' )
            {
                if ( ++i == mask.size( ) || mask[i] < L' ' )
                    throw std::invalid_argument( "Invalid mask escape" );
                positions.push_back( Position{ 0, mask[i], 0 } );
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
            if ( positions[i].kind ) positions[i].value = 0;
        size_t index = start;
        for ( wchar_t character : text )
        {
            if ( !character ) return false;
            while ( index < positions.size( ) && !positions[index].kind )
            {
                if ( skipLiterals_ && positions[index].literal == character ) break;
                ++index;
            }
            if ( index == positions.size( ) ) return false;
            auto& position = positions[index];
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
            if ( positions[i].value != positions_[i].value ) { changed = true; break; }
        positions_ = std::move( positions );
        const auto revision = changed ? ++valueRevision_ : valueRevision_;
        const auto selectionRevision = ++selectionRevision_;
        caret = index;
        auto handle = editor_.IsHandleCreated( ) ? editor_.GetHandle( ) : nullptr;
        RefreshEditor( );
        if ( selectionRevision == selectionRevision_ && handle && editor_.IsHandleCreated( ) &&
             editor_.GetHandle( ) == handle )
            editor_.SetSelection( Range( static_cast<UINT>( caret ), static_cast<UINT>( caret ) ) );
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
        size_t start = ( std::min )( static_cast<size_t>( selection.Start( ) ), positions_.size( ) );
        size_t end = ( std::min )( static_cast<size_t>( selection.End( ) ), positions_.size( ) );
        if ( start == end )
        {
            if ( backspace )
            {
                while ( start > 0 && !positions_[start - 1].kind ) --start;
                if ( start > 0 ) --start;
            }
            else
            {
                while ( end < positions_.size( ) && !positions_[end].kind ) ++end;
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
        auto* destination = static_cast<wchar_t*>( ::GlobalLock( memory ) );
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
                auto* text = static_cast<const wchar_t*>( ::GlobalLock( data ) );
                if ( text )
                {
                    struct LockGuard { HGLOBAL handle; ~LockGuard( ) { ::GlobalUnlock( handle ); } } lock{ data };
                    const auto* end = std::find( text, text + count, L'\0' );
                    if ( end != text + count && static_cast<size_t>( end - text ) <= positions_.size( ) )
                        value.emplace( text, static_cast<size_t>( end - text ) );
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
