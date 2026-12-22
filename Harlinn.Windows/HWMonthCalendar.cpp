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
        SYSTEMTIME now{};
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
            SYSTEMTIME values[ 2 ]{};
            if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast< LPARAM >( values ) ) )
            {
                throw std::runtime_error( "Unable to read calendar selection" );
            }
            using Harlinn::Common::Core::DateTime;
            selectionStart_ = DateTime( DateTime::SystemTimeToTicks( values[ 0 ] ) ).Date( );
            selectionEnd_ = DateTime( DateTime::SystemTimeToTicks( values[ 1 ] ) ).Date( );
            maxSelectionCount_ = MaxSelectionCount( );
        }
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionStart( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionStart_;
        SYSTEMTIME values[ 2 ]{};
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast< LPARAM >( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[ 0 ] ) ).Date( );
    }

    Harlinn::Common::Core::DateTime MonthCalendar::SelectionEnd( ) const
    {
        if ( !IsHandleCreated( ) ) return selectionEnd_;
        SYSTEMTIME values[ 2 ]{};
        if ( !SendMessage( MCM_GETSELRANGE, 0, reinterpret_cast< LPARAM >( values ) ) )
        {
            throw std::runtime_error( "Unable to read calendar selection" );
        }
        using Harlinn::Common::Core::DateTime;
        return DateTime( DateTime::SystemTimeToTicks( values[ 1 ] ) ).Date( );
    }

    int MonthCalendar::MaxSelectionCount( ) const
    {
        if ( !IsHandleCreated( ) ) return maxSelectionCount_;
        auto count = SendMessage( MCM_GETMAXSELCOUNT );
        if ( count <= 0 ) throw std::runtime_error( "Unable to read calendar selection limit" );
        return static_cast< int >( count );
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
            SYSTEMTIME values[ 2 ]{};
            start.AssingTo( values[ 0 ] );
            end.AssingTo( values[ 1 ] );
            if ( !SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast< LPARAM >( values ) ) )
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
        SYSTEMTIME values[ 2 ]{};
        selectionStart_.AssingTo( values[ 0 ] );
        selectionEnd_.AssingTo( values[ 1 ] );
        restoringSelection_ = true;
        auto maxSet = SendMessage( MCM_SETMAXSELCOUNT, maxSelectionCount_ );
        auto selectionSet = maxSet && SendMessage( MCM_SETSELRANGE, 0, reinterpret_cast< LPARAM >( values ) );
        restoringSelection_ = false;
        if ( !selectionSet ) throw std::runtime_error( "Unable to restore calendar selection" );
        notifiedStart_ = selectionStart_;
        notifiedEnd_ = selectionEnd_;
        Base::DoOnHandleCreated( );
    }

    void MonthCalendar::DoOnWindowSubClassed( )
    {
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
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
            auto* header = reinterpret_cast< NMHDR* >( message.lParam );
            if ( header && header->code == MCN_SELCHANGE ) NotifySelectionChanged( );
        }
    }
}