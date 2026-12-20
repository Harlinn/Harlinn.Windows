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
        SYSTEMTIME now{};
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
        SYSTEMTIME value{};
        if ( SendMessage( DTM_GETSYSTEMTIME, 0, reinterpret_cast< LPARAM >( &value ) ) != GDT_VALID )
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
            SYSTEMTIME nativeValue{};
            value.AssingTo( nativeValue );
            if ( !SendMessage( DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast< LPARAM >( &nativeValue ) ) )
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
        SYSTEMTIME nativeValue{};
        value_.AssingTo( nativeValue );
        restoringValue_ = true;
        auto result = SendMessage( DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast< LPARAM >( &nativeValue ) );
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
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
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
            auto* header = reinterpret_cast< NMHDR* >( message.lParam );
            if ( header && header->code == DTN_DATETIMECHANGE )
            {
                NotifyValueChanged( );
            }
        }
    }
}