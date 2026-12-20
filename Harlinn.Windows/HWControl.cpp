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
#include <HWControl.h>
#include <HWApplication.h>
#include <HWKeys.h>
#include <limits>

namespace Harlinn::Windows
{

    // --------------------------------------------------------------------
    // Controls
    // --------------------------------------------------------------------
    Controls::Controls( Control& control )
        : control_( control )
    {

    }



    void Controls::DoOnHandleCreated( )
    {
        const auto children = items_;
        for ( auto item : children )
        {
            if ( Contains( item ) )
            {
                item->GetHandle( );
            }
        }
    }

    void Controls::DoBeforeHandleDestroy( )
    {
    }

    void Controls::Remove( const Control* control )
    {
        if ( control )
        {
            auto it = std::find( items_.begin( ), items_.end( ), control );
            if ( it != items_.end( ) )
            {
                items_.erase( it );
            }
        }
    }
    void Controls::Add( Control* control )
    {
        if ( control )
        {
            if ( Contains( control ) == false )
            {
                items_.push_back( control );
            }
        }
    }


    void Controls::DisconnectParentControl( )
    {
        for ( auto item : items_ )
        {
            item->parentControl_ = nullptr;
        }
        items_.clear( );
    }



    bool Controls::Contains( const Control* childControl ) const
    {
        bool result = false;
        if ( childControl )
        {
            auto it = std::find( items_.begin( ), items_.end( ), childControl );
            if ( it != items_.end( ) )
            {
                result = true;
            }
        }
        return result;
    }

    // --------------------------------------------------------------------
    // ControlWindowClass
    // --------------------------------------------------------------------
    class ControlWindowClass : public WindowClass
    {
    public:
        static WideString ClassName;

        ControlWindowClass( );
    };

    WideString ControlWindowClass::ClassName = WideString( L"HarlinnWindowsControlWindowClassName" );

    typedef ControlMessageDispatcher<Control> DefaultControlMessageDispatcher;

    ControlWindowClass::ControlWindowClass( )
    {
        SetName( ClassName );
        WNDPROC procedure = DefaultControlMessageDispatcher::WndProc;
        SetProcedure( procedure );

    }


    // --------------------------------------------------------------------
    // Control
    // --------------------------------------------------------------------
    UINT Control::REFLECTED_WM_COMMAND = RegisterWindowMessageW( L"Control::REFLECTED_WM_COMMAND" );
    UINT Control::REFLECTED_WM_NOTIFY = RegisterWindowMessageW( L"Control::REFLECTED_WM_NOTIFY" );
    UINT Control::REFLECTED_WM_DRAWITEM = RegisterWindowMessageW( L"Control::REFLECTED_WM_DRAWITEM" );
    UINT Control::WM_GET_CONTROL = RegisterWindowMessageW( L"Control::WM_GET_CONTROL" );


    Control::Control( )
        : handle_( 0 ),
          parentControl_(nullptr),
          id_( 0 ),
          controls_(*this),
          dock_( DockStyle::None ),
          anchorReferenceValid_( false ),
          enabled_( true ),
          visible_( true ),
          tabStop_( true ),
          recreatingHandle_( false ),
          layoutInProgress_( false ),
          layoutPending_( false ),
          layoutSuspendCount_( 0 ),
          anchorStyles_( AnchorStyles::Left | AnchorStyles::Top ),
          automaticallyAddParentlessOwnedControls_( true ),
          subclassed_( false ),
          position_( CW_USEDEFAULT, CW_USEDEFAULT ),
          size_( CW_USEDEFAULT, CW_USEDEFAULT )
    {

    }


    Control::~Control( )
    {
        SetParent( nullptr );
        DisconnectParentControl( );
        if ( handle_ )
        {
            DestroyHandle( );
        }

    }

    Control& Control::Initialize( )
    {
        this->DoOnInitialize( );
        return *this;
    }
    Control& Control::Initialize( Control* owner )
    {
        Initialize( );
        return *this;
    }

    void Control::DoOnInitialize( )
    {
        
    }


    WindowClass* Control::GetWindowClass( ) const
    {
        auto windowClass = Application::GetWindowClass( ControlWindowClass::ClassName );
        if ( !windowClass )
        {
            auto newWindowClass = std::make_unique<ControlWindowClass>( );
            windowClass = newWindowClass.get( );
            Application::RegisterWindowClass( std::move( newWindowClass ) );
        }
        return windowClass;
    }

    DWORD Control::GetStyle( ) const
    {
        DWORD result = WS_CHILD;
        if ( visible_ )
        {
            result |= WS_VISIBLE;
        }
        if ( tabStop_ )
        {
            result |= WS_TABSTOP;
        }
        if ( !enabled_ )
        {
            result |= WS_DISABLED;
        }
        return result;
    }


    DWORD Control::GetStyleEx( ) const
    {
        return 0;
    }

    Control& Control::SetWindowStyle( DWORD style )
    {
        SetWindowLong( GWL_STYLE, style );
        return *this;
    }
    Control& Control::SetWindowStyleEx( DWORD extendedStyle )
    {
        SetWindowLong( GWL_EXSTYLE, extendedStyle );
        return *this;
    }

    void Control::RecreateHandle( )
    {
        if ( controls_.items_.size( ) )
        {
            ThrowLogicError( L"RecreateHandle called for a control with children" );
        }
        if ( ( IsSubClassed( ) == false ) && ( IsValid( ) ) )
        {
            try
            {
                recreatingHandle_ = true;
                this->DoOnBeforeRecreatingHandle( );
                text_ = Text( );
                DestroyHandle( );
                GetHandle( );
                this->DoOnAfterRecreatingHandle( );
            }
            catch ( ... )
            {
                recreatingHandle_ = false;
                throw;
            }
            recreatingHandle_ = false;
        }
    }
    void Control::DoOnBeforeRecreatingHandle( )
    {
    }
    void Control::DoOnAfterRecreatingHandle( )
    {
    }



    bool Control::IsChild( ) const
    {
        bool result = ( GetStyle( ) & WS_CHILD ) != 0;
        return result;
    }
    bool Control::IsToplevel( ) const
    {
        bool result = ( GetStyle( ) & WS_CHILD ) == 0;
        return result;
    }
    bool Control::IsPopup( ) const
    {
        bool result = ( GetStyle( ) & WS_POPUP ) != 0;
        return result;
    }


    bool Control::Enabled( ) const
    {
        for ( auto control = this; control; control = control->parentControl_ )
        {
            if ( !control->enabled_ )
            {
                return false;
            }
        }
        return true;
    }
    Control& Control::SetEnabled( bool value )
    {
        if ( value != enabled_ )
        {
            enabled_ = value;
            if ( IsHandleCreated( ) )
            {
                this->DoOnSetEnabled( value );
            }
        }
        return *this;
    }

    bool Control::Visible( ) const
    {
        for ( auto control = this; control; control = control->parentControl_ )
        {
            if ( !control->visible_ )
            {
                return false;
            }
        }
        return true;
    }
    Control& Control::SetVisible( bool value )
    {
        if ( visible_ != value )
        {
            visible_ = value;
            if ( IsHandleCreated( ) )
            {
                if ( SetWindowPos( handle_,
                    nullptr,
                    0, 0, 0, 0,
                    SWP_NOSIZE
                    | SWP_NOMOVE
                    | SWP_NOZORDER
                    | SWP_NOACTIVATE
                    | ( value ? SWP_SHOWWINDOW : SWP_HIDEWINDOW ) ) == 0 )
                {
                    visible_ = !value;
                    ThrowLastOSError( );
                }
            }
            if ( parentControl_ )
            {
                parentControl_->PerformLayout( );
            }
        }
        return *this;
    }

    Control& Control::SetMargin( const LayoutInsets& value )
    {
        if ( value.left < 0 || value.top < 0 || value.right < 0 || value.bottom < 0 )
        {
            throw std::invalid_argument( "Layout margins must be nonnegative" );
        }
        if ( margin_ != value )
        {
            margin_ = value;
            if ( parentControl_ )
            {
                parentControl_->PerformLayout( );
            }
        }
        return *this;
    }

    bool Control::TabStop( ) const
    {
        return tabStop_;
    }
    Control& Control::SetTabStop( bool value )
    {
        if ( tabStop_ != value )
        {
            if ( IsHandleCreated( ) )
            {
                DWORD style = static_cast<DWORD>( GetWindowLong( GWL_STYLE ) );
                style = value ? ( style | WS_TABSTOP ) : ( style & ~WS_TABSTOP );
                SetWindowStyle( style );
            }
            tabStop_ = value;
        }
        return *this;
    }


    void Control::DoOnSetEnabled( bool theValue )
    {
        ::EnableWindow( handle_, theValue ? TRUE : FALSE );
    }

    long Control::Id( ) const
    {
        return id_;
    }
    Control& Control::SetId( long value )
    {
        if ( id_ != value )
        {
            id_ = value;
            if ( IsValid( ) )
            {
                SetWindowLong( GWL_ID, value );
            }
        }
        return *this;
    }


    HWND Control::CreateHandle( )
    {
        auto windowClass = this->GetWindowClass( );
        HWND result = nullptr;
        if ( windowClass )
        {
            auto& className = windowClass->Name( );
            if ( className.length( ) )
            {
                HWND hWndParent = 0;
                if ( parentControl_ )
                {
                    hWndParent = parentControl_->GetHandle( );
                }
                result = ::CreateWindowExW( this->GetStyleEx( ),
                                    className.c_str( ),
                                    nullptr, this->GetStyle( ),
                                    position_.X( ), position_.Y( ), size_.Width( ), size_.Height( ),
                                    hWndParent, 0, 0, (LPVOID)this );
                if ( !result )
                {
                    ThrowLastOSError( );
                }
                RECT rect = { 0, };
                if ( ::GetWindowRect( result, &rect ) )
                {
                    size_.Assign( rect.right - rect.left, rect.bottom - rect.top );
                    POINT position{ rect.left, rect.top };
                    if ( hWndParent && ( this->GetStyle( ) & WS_CHILD ) )
                    {
                        ::ScreenToClient( hWndParent, &position );
                    }
                    position_.Assign( position.x, position.y );
                }
            }
        }
        return result;
    }

    void Control::DoOnHandleCreated( )
    {
        if ( text_.length( ) )
        {
            ::SetWindowTextW( handle_, text_.c_str( ) );
        }
        cachedTextPending_ = false;
        if ( id_ )
        {
            SetWindowLong( GWLP_ID, id_ );
        }
        this->DoOnSetEnabled( enabled_ );
        controls_.DoOnHandleCreated( );
        PerformLayout( );
        OnHandleCreated( this );
    }


    void Control::DestroyHandle( )
    {
        HWND hWnd = handle_;
        if ( hWnd && ::IsWindow( hWnd ) )
        {
            this->DoBeforeHandleDestroy( );
            if ( handle_ == hWnd && ::IsWindow( hWnd ) && !::DestroyWindow( hWnd ) )
            {
                ThrowLastOSError( );
            }
        }
        if ( handle_ == hWnd )
        {
            handle_ = nullptr;
        }
    }

    void Control::DoBeforeHandleDestroy( )
    {
        OnBeforeHandleDestroy( this );
    }

    void Control::DisconnectParentControl( )
    {
        controls_.DisconnectParentControl( );
        parentControl_ = nullptr;
    }


    LRESULT CALLBACK Control::SubClassWndProc( HWND hWnd, UINT messageId, WPARAM wParam, LPARAM lParam, UINT_PTR subclassId, DWORD_PTR referenceData )
    {
        auto* control = reinterpret_cast<Control*>( referenceData );
        Message message;
        message.hwnd = hWnd;
        message.message = messageId;
        message.wParam = wParam;
        message.lParam = lParam;
        message.time = GetMessageTime( );
        DWORD pos = GetMessagePos( );
        message.pt.x = GET_X_LPARAM( pos );
        message.pt.y = GET_Y_LPARAM( pos );
        control->HandleMessage( message );
        if ( !message.handled )
        {
            message.result = ::DefSubclassProc( hWnd, messageId, wParam, lParam );
        }
        else if ( messageId == WM_NCDESTROY )
        {
            ::DefSubclassProc( hWnd, messageId, wParam, lParam );
        }
        if ( messageId == WM_NCDESTROY )
        {
            ::RemoveWindowSubclass( hWnd, SubClassWndProc, subclassId );
            UnregisterControl( hWnd );
            control->handle_ = nullptr;
            control->subclassed_ = false;
        }
        return message.result;
    }

    Control& Control::SubClass( HWND hWnd )
    {
        if ( handle_ )
        {
            ThrowLogicError( L"This control already has a window" );
        }
        if ( !hWnd || !::IsWindow( hWnd ) )
        {
            throw std::invalid_argument( "A valid window handle is required" );
        }
        if ( ::GetWindowThreadProcessId( hWnd, nullptr ) != ::GetCurrentThreadId( ) )
        {
            ThrowLogicError( L"A window can only be subclassed on its owning thread" );
        }
        if ( GetControlFromHWND( hWnd ) )
        {
            ThrowLogicError( L"Window is already associated with a control" );
        }
        const auto subclassId = reinterpret_cast<UINT_PTR>( this );
        if ( !::SetWindowSubclass( hWnd, SubClassWndProc, subclassId, reinterpret_cast<DWORD_PTR>( this ) ) )
        {
            throw std::runtime_error( "Unable to subclass the window" );
        }
        try
        {
            RegisterControl( hWnd, this );
        }
        catch ( ... )
        {
            ::RemoveWindowSubclass( hWnd, SubClassWndProc, subclassId );
            throw;
        }
        const bool previousEnabled = enabled_;
        const bool previousVisible = visible_;
        const bool previousTabStop = tabStop_;
        const auto previousPosition = position_;
        const auto previousSize = size_;
        handle_ = hWnd;
        subclassed_ = true;
        const DWORD style = static_cast<DWORD>( ::GetWindowLongW( hWnd, GWL_STYLE ) );
        enabled_ = ( style & WS_DISABLED ) == 0;
        visible_ = ( style & WS_VISIBLE ) != 0;
        tabStop_ = ( style & WS_TABSTOP ) != 0;
        try
        {
            UpdateBoundsFromWindow( hWnd );
            DoOnWindowSubClassed( );
        }
        catch ( ... )
        {
            if ( handle_ == hWnd )
            {
                ::RemoveWindowSubclass( hWnd, SubClassWndProc, subclassId );
                UnregisterControl( hWnd );
                handle_ = nullptr;
                subclassed_ = false;
                enabled_ = previousEnabled;
                visible_ = previousVisible;
                tabStop_ = previousTabStop;
                position_ = previousPosition;
                size_ = previousSize;
            }
            throw;
        }
        return *this;
    }
    bool Control::IsSubClassed( ) const
    {
        return subclassed_;
    }

    void Control::DoOnWindowSubClassed( )
    {

    }


    HWND Control::GetHandle( ) const
    {
        if ( !handle_ )
        {
            Control* self = const_cast<Control*>( this );
            if ( self->parentControl_ && !self->parentControl_->IsHandleCreated( ) )
            {
                self->parentControl_->GetHandle( );
                if ( self->handle_ )
                {
                    return self->handle_;
                }
            }
            self->handle_ = self->CreateHandle( );
            if ( !self->handle_ )
            {
                throw std::runtime_error( "Control window creation returned no handle" );
            }
            try
            {
                self->DoOnHandleCreated( );
            }
            catch ( ... )
            {
                if ( self->handle_ )
                {
                    self->DestroyHandle( );
                }
                throw;
            }
            if ( !self->handle_ )
            {
                throw std::runtime_error( "Control window was destroyed during initialization" );
            }
        }
        return handle_;
    }



    const Control& Control::GetClientRect( RECT* rectangle ) const
    {
        CheckPointerNotNull( rectangle );
        if ( ::GetClientRect( GetHandle( ), rectangle ) == FALSE )
        {
            ThrowLastOSError( );
        }
        return *this;
    }
    const Control& Control::GetClientRect( RECT& rectangle ) const
    {
        if ( ::GetClientRect( GetHandle( ), &rectangle ) == FALSE )
        {
            ThrowLastOSError( );
        }
        return *this;
    }
    RECT Control::GetClientRect( ) const
    {
        RECT result;
        if ( ::GetClientRect( GetHandle( ), &result ) == FALSE )
        {
            ThrowLastOSError( );
        }
        return result;
    }


    D2D1_SIZE_F Control::ClientSize( ) const
    {
        RECT rect;
        if ( ::GetClientRect( GetHandle( ), &rect ) == FALSE )
        {
            ThrowLastOSError( );
        }
        D2D1_SIZE_F result;
        result.width = float( rect.right - rect.left );
        result.height = float( rect.bottom - rect.top );
        return result;
    }

    UInt32 Control::GetDotsPerInch( ) const
    {
        auto result = GetDpiForWindow( GetHandle( ) );
        return result;
    }

    void Control::RegisterControl( HWND hWnd, Control* constrol )
    {
        auto& application = Application::Instance( );
        application.AddControl( hWnd, constrol );
    }

    void Control::UnregisterControl( HWND hWnd )
    {
        auto& application = Application::Instance( );
        application.RemoveControl( hWnd );
    }

    Control* Control::GetControlFromHWND( HWND hWnd )
    {
        auto& application = Application::Instance( );
        Control* result = application.GetControl( hWnd );
        return result;
    }


    Control& Control::SetParent( Control* parentControl )
    {
        auto currentParent = Parent( );
        if ( parentControl != currentParent )
        {
            if ( parentControl )
            {
                if ( parentControl == this || parentControl->IsChildOf( *this ) )
                {
                    ThrowLogicError( L"Attempted to create a cyclic parent/child control relationship." );
                }
                parentControl->Controls( ).Add( this );
                parentControl_ = parentControl;
                try
                {
                    if ( parentControl->IsValid( ) )
                    {
                        if ( IsValid( ) == false )
                        {
                            GetHandle( );
                        }
                        else
                        {
                            ::SetLastError( ERROR_SUCCESS );
                            if ( !::SetParent( handle_, parentControl->handle_ ) && ::GetLastError( ) != ERROR_SUCCESS )
                            {
                                ThrowLastOSError( );
                            }
                        }
                    }
                    else
                    {
                        this->DestroyHandle( );
                    }
                }
                catch ( ... )
                {
                    parentControl_ = currentParent;
                    parentControl->Controls( ).Remove( this );
                    throw;
                }
                if ( currentParent )
                {
                    currentParent->Controls( ).Remove( this );
                }
            }
            else if ( currentParent )
            {
                if ( handle_ )
                {
                    if ( ( this->GetStyle( ) & WS_CHILD ) == 0 )
                    {
                        ::SetLastError( ERROR_SUCCESS );
                        if ( !::SetParent( handle_, nullptr ) && ::GetLastError( ) != ERROR_SUCCESS )
                        {
                            ThrowLastOSError( );
                        }
                    }
                    else
                    {
                        this->DestroyHandle( );
                    }
                }
                currentParent->Controls( ).Remove( this );
                parentControl_ = nullptr;
            }
            anchorReferenceValid_ = false;
            CaptureAnchorReference( );
            if ( currentParent )
            {
                currentParent->PerformLayout( );
            }
            if ( parentControl_ )
            {
                parentControl_->PerformLayout( );
            }
        }
        return *this;
    }



    const Control& Control::UpdateRect( RECT& updateRectangle ) const
    {
        updateRectangle = {};
        ::GetUpdateRect( GetHandle( ), &updateRectangle, FALSE );
        return *this;
    }
    Control& Control::UpdateRect( RECT& updateRectangle, bool erase )
    {
        updateRectangle = {};
        ::GetUpdateRect( GetHandle( ), &updateRectangle, erase );
        return *this;
    }
    RECT Control::UpdateRect( ) const
    {
        RECT result{};
        UpdateRect( result );
        return result;
    }
    RECT Control::UpdateRect( bool erase )
    {
        RECT result{};
        UpdateRect( result, erase );
        return result;
    }


    /*
    BOOL CALLBACK EnumChildWindowsProcedure(HWND hWnd, LPARAM lParam)
    {
    std::vector< Control* >* vector = (std::vector< Control* >*)lParam;

    Control* control = Control::GetControlFromHWND(hWnd);
    if(control)
    {
    vector->push_back(control);
    }
    return TRUE;
    }

    std::vector< Control* > Control::GetChildren() const
    {
    std::vector< Control* > result;
    LPARAM lParam = (LPARAM)&result;

    // Even if EnumChildWindows has a return type of BOOL the return value is not used
    ::EnumChildWindows(GetHandle(),EnumChildWindowsProcedure,lParam);

    return result;
    }
    */

    bool Control::IsChildOf( const Control& parentControl ) const
    {
        bool result = false;
        auto pControl = Parent( );
        while ( pControl )
        {
            if ( pControl == &parentControl )
            {
                result = true;
                break;
            }
            pControl = pControl->Parent( );
        }
        return result;
    }

    bool Control::IsChildOf( HWND parentControl ) const
    {
        bool result = ::IsChild( parentControl, GetHandle( ) ) != FALSE;
        return result;
    }

    bool Control::IsParentOf( const Control& childControl ) const
    {
        bool result = false;
        result = childControl.IsChildOf( *this );
        return result;
    }

    bool Control::IsParentOf( HWND childControl ) const
    {
        bool result = ::IsChild( GetHandle( ), childControl ) != FALSE;
        return result;
    }

    bool Control::IsValid( ) const
    {
        bool result = false;
        if ( handle_ )
        {
            result = ::IsWindow( handle_ ) != FALSE;
        }
        return result;
    }

    bool Control::IsVisible( ) const
    {
        bool result = false;
        if ( handle_ )
        {
            result = ::IsWindowVisible( handle_ ) != FALSE;
        }
        return result;
    }

    Control& Control::InvalidateRect( bool erase )
    {
        if ( handle_ )
        {
            if ( ::InvalidateRect( handle_, nullptr, erase ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        return *this;
    }
    Control& Control::InvalidateRect( const RECT& rectangle, bool erase )
    {
        if ( handle_ )
        {
            if ( ::InvalidateRect( handle_, &rectangle, erase ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        return *this;
    }

    Control& Control::Refresh( )
    {
        if ( handle_ )
        {
            InvalidateRect( true );
            if ( !::UpdateWindow( handle_ ) )
            {
                ThrowLastOSError( );
            }
        }
        return *this;
    }

    void Control::UpdateBoundsFromWindow( HWND hWnd )
    {
        RECT rectangle{};
        if ( !::GetWindowRect( hWnd, &rectangle ) )
        {
            ThrowLastOSError( );
        }
        POINT position{ rectangle.left, rectangle.top };
        if ( ( ::GetWindowLongW( hWnd, GWL_STYLE ) & WS_CHILD ) != 0 )
        {
            HWND parent = ::GetAncestor( hWnd, GA_PARENT );
            if ( parent && !::ScreenToClient( parent, &position ) )
            {
                ThrowLastOSError( );
            }
        }
        position_.Assign( position.x, position.y );
        size_.Assign( rectangle.right - rectangle.left, rectangle.bottom - rectangle.top );
        if ( parentControl_ && !parentControl_->layoutInProgress_ )
        {
            CaptureAnchorReference( );
        }
    }

    void Control::CaptureAnchorReference( )
    {
        anchorReferenceValid_ = false;
        if ( parentControl_ && parentControl_->handle_ && handle_ && dock_ == DockStyle::None )
        {
            RECT client{};
            if ( !::GetClientRect( parentControl_->handle_, &client ) )
            {
                ThrowLastOSError( );
            }
            anchorPosition_ = position_;
            anchorSize_ = size_;
            anchorClientSize_.Assign( client.right - client.left, client.bottom - client.top );
            anchorReferenceValid_ = true;
        }
    }

    Control& Control::MoveWindow( int x, int y, int width, int height, bool repaint )
    {
        if ( handle_ )
        {
            HWND hWnd = handle_;
            if ( ::MoveWindow( hWnd, x, y, width, height, repaint ) == FALSE )
            {
                ThrowLastOSError( );
            }
            if ( handle_ == hWnd )
            {
                UpdateBoundsFromWindow( hWnd );
            }
        }
        else
        {
            position_.Assign( x, y );
            size_.Assign( width, height );
        }
        return *this;
    }

    LONG Control::SetWindowLong( int index, LONG newValue )
    {
        if ( IsValid( ) == false )
        {
            ThrowLogicError( L"Valid window handle required" );
        }
        SetLastError( 0 );

        LONG result = ::SetWindowLong( handle_, index, newValue );

        if ( result == 0 && GetLastError( ) != 0 )
        {
            ThrowLastOSError( );
        }
        return result;
    }
    LONG Control::GetWindowLong( int index ) const
    {
        if ( IsValid( ) == false )
        {
            ThrowLogicError( L"Valid window handle required" );
        }
        SetLastError( 0 );

        LONG result = ::GetWindowLong( handle_, index );

        if ( result == 0 && GetLastError( ) != 0 )
        {
            ThrowLastOSError( );
        }
        return result;
    }


    LRESULT Control::SendMessage( UINT Msg, WPARAM wParam, LPARAM lParam ) const
    {
        return ::SendMessage( GetHandle( ), Msg, wParam, lParam );
    }

    const Control& Control::PostMessage( UINT Msg, WPARAM wParam, LPARAM lParam ) const
    {
        if ( ::PostMessage( GetHandle( ), Msg, wParam, lParam ) == FALSE )
        {
            ThrowLastOSError( );
        }
        return *this;
    }

    int Control::TextLength( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return static_cast<int>( text_.size( ) );
        }
        ::SetLastError( ERROR_SUCCESS );
        int size = ::GetWindowTextLengthW( handle_ );
        if ( size == 0 && ::GetLastError( ) != ERROR_SUCCESS )
        {
            ThrowLastOSError( );
        }
        return size;
    }

    WideString Control::Text( ) const
    {
        if ( !IsHandleCreated( ) )
        {
            return text_;
        }
        const int size = TextLength( );
        if ( size == 0 )
        {
            return {};
        }
        std::vector<wchar_t> buffer( static_cast<size_t>( size ) + 1 );
        ::SetLastError( ERROR_SUCCESS );
        const int copied = ::GetWindowTextW( handle_, buffer.data( ), size + 1 );
        if ( copied == 0 && ::GetLastError( ) != ERROR_SUCCESS )
        {
            ThrowLastOSError( );
        }
        return WideString( buffer.data( ), static_cast<size_t>( copied ) );
    }


    bool Control::SetText( const WideString& text )
    {
        const auto revision = textRevision_;
        if ( handle_ && !::SetWindowTextW( handle_, text.c_str( ) ) )
        {
            return false;
        }
        if ( revision == textRevision_ )
        {
            text_ = text;
            cachedTextPending_ = handle_ == nullptr;
            ++textRevision_;
        }
        return true;
    }
    bool Control::SetText( const wchar_t* text )
    {
        return SetText( WideString( text ? text : L"" ) );
    }


    bool Control::Show( )
    {
        HWND hWnd = GetHandle( );
        visible_ = true;
        bool result = ::ShowWindow( hWnd, SW_SHOW ) != FALSE;
        if ( parentControl_ )
        {
            parentControl_->PerformLayout( );
        }
        return result;
    }

    bool Control::ValidateRect( const RECT& rectangle )
    {
        bool result = ::ValidateRect( GetHandle( ), &rectangle ) != FALSE;
        return result;
    }

    bool Control::ValidateRect( )
    {
        bool result = ::ValidateRect( GetHandle( ), nullptr ) != FALSE;
        return result;
    }

    Control& Control::SetSize( int width, int height )
    {
        if ( IsHandleCreated( ) )
        {
            MoveWindow( position_.X( ), position_.Y( ), width, height );
        }
        else
        {
            size_ = Windows::Size( width, height );
        }
        if ( parentControl_ && dock_ != DockStyle::None )
        {
            parentControl_->PerformLayout( );
        }
        return *this;
    }

    Control& Control::SetSize( const Windows::Size& size )
    {
        return SetSize( size.Width( ), size.Height( ) );
    }


    Control& Control::SetPosition( int x, int y )
    {
        if ( IsHandleCreated( ) )
        {
            MoveWindow( x, y, size_.Width( ), size_.Height( ) );
        }
        else
        {
            position_.Assign( x, y );
        }
        return *this;
    }
    Control& Control::SetPosition( const Point& position )
    {
        if ( IsHandleCreated( ) )
        {
            MoveWindow( position.X( ), position.Y( ), size_.Width( ), size_.Height( ) );
        }
        else
        {
            position_ = position;
        }
        return *this;
    }



    Control& Control::SetAnchor( AnchorStyles anchor )
    {
        if ( ( static_cast<unsigned>( anchor ) & ~15u ) != 0 )
        {
            throw std::invalid_argument( "Invalid anchor flags" );
        }
        if ( anchorStyles_ != anchor || dock_ != DockStyle::None )
        {
            anchorStyles_ = anchor;
            dock_ = DockStyle::None;
            CaptureAnchorReference( );
            if ( parentControl_ )
            {
                parentControl_->PerformLayout( );
            }
        }
        return *this;
    }

    Control& Control::SetDock( DockStyle dock )
    {
        if ( dock < DockStyle::None || dock > DockStyle::Fill )
        {
            throw std::invalid_argument( "Invalid docking mode" );
        }
        if ( dock_ != dock )
        {
            dock_ = dock;
            if ( dock != DockStyle::None )
            {
                anchorStyles_ = AnchorStyles::Left | AnchorStyles::Top;
            }
            CaptureAnchorReference( );
            if ( parentControl_ )
            {
                parentControl_->PerformLayout( );
            }
        }
        return *this;
    }

    Control& Control::SuspendLayout( )
    {
        if ( layoutSuspendCount_ == (std::numeric_limits<unsigned int>::max)( ) )
        {
            throw std::overflow_error( "Layout suspension count exhausted" );
        }
        ++layoutSuspendCount_;
        return *this;
    }

    Control& Control::ResumeLayout( bool performLayout )
    {
        if ( layoutSuspendCount_ )
        {
            --layoutSuspendCount_;
            if ( !layoutSuspendCount_ && performLayout && layoutPending_ )
            {
                PerformLayout( );
            }
        }
        return *this;
    }

    bool Control::DoLayoutChildren( const RECT& )
    {
        return false;
    }

    void Control::MoveChildForLayout( Control& child, int x, int y, int width, int height )
    {
        struct RestoreChild
        {
            Control*& slot;
            Control* previous;
            ~RestoreChild( ) noexcept { slot = previous; }
        } restore{ layoutResizingChild_, layoutResizingChild_ };
        layoutResizingChild_ = &child;
        child.MoveWindow( x, y, width, height );
    }

    Control& Control::PerformLayout( )
    {
        if ( layoutSuspendCount_ )
        {
            layoutPending_ = true;
            return *this;
        }
        if ( !handle_ || controls_.items_.empty( ) )
        {
            return *this;
        }
        if ( layoutInProgress_ )
        {
            layoutPending_ = true;
            return *this;
        }
        layoutInProgress_ = true;
        try
        {
            do
            {
                layoutPending_ = false;
                HWND hWnd = handle_;
                RECT remaining{};
                if ( !::GetClientRect( hWnd, &remaining ) )
                {
                    ThrowLastOSError( );
                }
                if ( DoLayoutChildren( remaining ) )
                {
                    if ( layoutSuspendCount_ )
                    {
                        layoutPending_ = true;
                    }
                    continue;
                }
                const int clientWidth = remaining.right - remaining.left;
                const int clientHeight = remaining.bottom - remaining.top;
                const auto children = controls_.items_;
                for ( auto it = children.rbegin( ); it != children.rend( ); ++it )
                {
                    auto* child = *it;
                    if ( !controls_.Contains( child ) || !child->visible_ )
                    {
                        continue;
                    }
                    if ( child->dock_ == DockStyle::None )
                    {
                        if ( !child->anchorReferenceValid_ )
                        {
                            child->CaptureAnchorReference( );
                            continue;
                        }
                        const auto flags = child->anchorStyles_;
                        const bool left = ( flags & AnchorStyles::Left ) != AnchorStyles::None;
                        const bool right = ( flags & AnchorStyles::Right ) != AnchorStyles::None;
                        const bool top = ( flags & AnchorStyles::Top ) != AnchorStyles::None;
                        const bool bottom = ( flags & AnchorStyles::Bottom ) != AnchorStyles::None;
                        const long long dx = static_cast<long long>( clientWidth ) - child->anchorClientSize_.Width( );
                        const long long dy = static_cast<long long>( clientHeight ) - child->anchorClientSize_.Height( );
                        auto toInt = []( long long value )
                        {
                            return static_cast<int>( (std::clamp)( value,
                                static_cast<long long>( (std::numeric_limits<int>::min)( ) ),
                                static_cast<long long>( (std::numeric_limits<int>::max)( ) ) ) );
                        };
                        long long x = child->anchorPosition_.X( );
                        long long y = child->anchorPosition_.Y( );
                        long long width = child->anchorSize_.Width( );
                        long long height = child->anchorSize_.Height( );
                        if ( left && right )
                        {
                            width = (std::max)( 0LL, width + dx );
                        }
                        else if ( right )
                        {
                            x += dx;
                        }
                        else if ( !left )
                        {
                            x += dx / 2;
                        }
                        if ( top && bottom )
                        {
                            height = (std::max)( 0LL, height + dy );
                        }
                        else if ( bottom )
                        {
                            y += dy;
                        }
                        else if ( !top )
                        {
                            y += dy / 2;
                        }
                        const int newX = toInt( x );
                        const int newY = toInt( y );
                        const int newWidth = toInt( width );
                        const int newHeight = toInt( height );
                        if ( child->position_.X( ) != newX || child->position_.Y( ) != newY ||
                            child->size_.Width( ) != newWidth || child->size_.Height( ) != newHeight )
                        {
                            child->MoveWindow( newX, newY, newWidth, newHeight );
                        }
                        if ( handle_ != hWnd || layoutSuspendCount_ )
                        {
                            layoutPending_ = layoutSuspendCount_ != 0;
                            break;
                        }
                        continue;
                    }
                    const int width = remaining.right - remaining.left;
                    const int height = remaining.bottom - remaining.top;
                    const int childWidth = (std::max)( 0, child->size_.Width( ) );
                    const int childHeight = (std::max)( 0, child->size_.Height( ) );
                    int x = remaining.left;
                    int y = remaining.top;
                    int newWidth = width;
                    int newHeight = height;
                    switch ( child->dock_ )
                    {
                        case DockStyle::Top:
                            newHeight = childHeight;
                            remaining.top += (std::min)( height, childHeight );
                            break;
                        case DockStyle::Bottom:
                            newHeight = childHeight;
                            y = remaining.bottom - childHeight;
                            remaining.bottom -= (std::min)( height, childHeight );
                            break;
                        case DockStyle::Left:
                            newWidth = childWidth;
                            remaining.left += (std::min)( width, childWidth );
                            break;
                        case DockStyle::Right:
                            newWidth = childWidth;
                            x = remaining.right - childWidth;
                            remaining.right -= (std::min)( width, childWidth );
                            break;
                        case DockStyle::Fill:
                            break;
                        default:
                            continue;
                    }
                    if ( child->position_.X( ) != x || child->position_.Y( ) != y ||
                        child->size_.Width( ) != newWidth || child->size_.Height( ) != newHeight )
                    {
                        child->MoveWindow( x, y, newWidth, newHeight );
                    }
                    if ( handle_ != hWnd || layoutSuspendCount_ )
                    {
                        layoutPending_ = layoutSuspendCount_ != 0;
                        break;
                    }
                }
            } while ( layoutPending_ && handle_ && !layoutSuspendCount_ );
        }
        catch ( ... )
        {
            layoutInProgress_ = false;
            throw;
        }
        layoutInProgress_ = false;
        return *this;
    }

    bool Control::IsInputChar( wchar_t charCode )
    {
        int mask = DLGC_WANTCHARS | DLGC_WANTALLKEYS;
        if ( charCode == (wchar_t)Keys::Tab )
        {
            mask |= DLGC_WANTTAB;
        }
        if ( IsHandleCreated( ) )
        {
            return ( SendMessage( WM_GETDLGCODE ) & mask ) != 0;
        }
        return false;
    }

    bool Control::IsInputKey( Keys keyData )
    {
        if ( ( keyData & Keys::Alt ) == Keys::Alt )
        {
            return false;
        }
        int mask = DLGC_WANTALLKEYS;
        auto keyCode = keyData & Keys::KeyCode;
        switch ( keyCode )
        {
            case Keys::Tab:
                mask |= DLGC_WANTTAB;
                break;
            case Keys::Left:
            case Keys::Right:
            case Keys::Up:
            case Keys::Down:
                mask |= DLGC_WANTARROWS;
                break;
        }

        if ( IsHandleCreated( ) )
        {
            return ( SendMessage( WM_GETDLGCODE ) & mask ) != 0;
        }
        return false;
    }

    bool Control::ProcessMnemonic( wchar_t charCode )
    {
        return false;
    }



    void Control::HandleMessage( Message& message )
    {
        if ( message.message == REFLECTED_WM_COMMAND )
        {
            this->DoOnCommand( message );
            message.result = 1;
            message.handled = true;
        }
        else if ( message.message == REFLECTED_WM_NOTIFY )
        {
            this->DoOnNotify( message );
        }
        else if ( message.message == REFLECTED_WM_DRAWITEM )
        {
            this->DoOnDrawItem( message );
        }
        else if ( message.message == WM_GET_CONTROL )
        {
            message.handled = true;
            message.result = ( Message::Result )this;
        }
        else
        {
            switch ( message.message )
            {
                case WM_CANCELMODE:
                    this->DoOnCancelMode( message );
                    break;
                case WM_CHAR:
                    this->DoOnChar( message );
                    break;
                case WM_CHARTOITEM:
                    this->DoOnCharToItem( message );
                    break;
                case WM_CLOSE:
                    this->DoOnClose( message );
                    break;
                case WM_COMPAREITEM:
                    this->DoOnCompareItem( message );
                    break;
                case WM_COMMAND:
                    if ( message.lParam != 0 )
                    {
                        HWND hWnd = (HWND)message.lParam;
                        LRESULT result = ::SendMessageW( hWnd, REFLECTED_WM_COMMAND, message.wParam, message.lParam );
                        if ( result )
                        {
                            message.result = 0;
                            message.handled = true;
                            return;
                        }
                    }
                    this->DoOnCommand( message );
                    break;
                case WM_HSCROLL:
                case WM_VSCROLL:
                {
                    auto childHandle = reinterpret_cast<HWND>( message.lParam );
                    if ( childHandle && ::GetParent( childHandle ) == message.hwnd )
                    {
                        if ( auto child = GetControlFromHWND( childHandle ) )
                        {
                            child->DoOnReflectedScroll( message );
                        }
                    }
                }
                break;
                case WM_COPYDATA:
                    this->DoOnCopyData( message );
                    break;
                case WM_DEADCHAR:
                    this->DoOnDeadChar( message );
                    break;
                case WM_DELETEITEM:
                    this->DoOnDeleteItem( message );
                    break;
                case WM_DESTROY:
                    this->DoOnDestroy( message );
                    break;
                case WM_DISPLAYCHANGE:
                    this->DoOnDisplayChange( message );
                    break;
                case WM_DRAWITEM:
                {
                    auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>( message.lParam );
                    if ( draw && draw->CtlType != ODT_MENU && draw->hwndItem &&
                         ::GetParent( draw->hwndItem ) == message.hwnd )
                    {
                        if ( auto child = GetControlFromHWND( draw->hwndItem ) )
                        {
                            Message reflected = message;
                            reflected.hwnd = draw->hwndItem;
                            reflected.message = REFLECTED_WM_DRAWITEM;
                            reflected.handled = false;
                            reflected.result = 0;
                            child->HandleMessage( reflected );
                            if ( reflected.handled )
                            {
                                message.handled = true;
                                message.result = reflected.result;
                                break;
                            }
                        }
                    }
                    this->DoOnDrawItem( message );
                }
                break;
                case WM_ENABLE:
                    enabled_ = message.wParam != FALSE;
                    this->DoOnEnable( message );
                    break;
                case WM_ENTERSIZEMOVE:
                    this->DoOnEnterSizeMove( message );
                    break;
                case WM_ERASEBKGND:
                    this->DoOnEraseBackground( message );
                    break;
                case WM_EXITSIZEMOVE:
                    this->DoOnExitSizeMove( message );
                    break;
                case WM_GETHOTKEY:
                    this->DoOnGetHotKey( message );
                    break;
                case WM_GETTEXT:
                    this->DoOnGetText( message );
                    break;
                case WM_GETTEXTLENGTH:
                    this->DoOnGetTextLength( message );
                    break;
                case WM_INITMENU:
                    this->DoOnInitMenu( message );
                    break;
                case WM_INITMENUPOPUP:
                    this->DoOnInitMenuPopup( message );
                    break;
                case WM_KEYDOWN:
                    this->DoOnKeyDown( message );
                    break;
                case WM_KEYUP:
                    this->DoOnKeyUp( message );
                    break;
                case WM_KILLFOCUS:
                    this->DoOnKillFocus( message );
                    break;
                case WM_MEASUREITEM:
                    this->DoOnMeasureItem( message );
                    break;
                case WM_MENUCOMMAND:
                    this->DoOnMenuCommand( message );
                    break;
                case WM_MOUSEMOVE:
                    this->DoOnMouseMove( message );
                    break;
                case WM_LBUTTONDOWN:
                    this->DoOnMouseLeftButtonDown( message );
                    break;
                case WM_LBUTTONUP:
                    this->DoOnMouseLeftButtonUp( message );
                    break;
                case WM_LBUTTONDBLCLK:
                    this->DoOnMouseLeftButtonDoubleClick( message );
                    break;
                case WM_RBUTTONDOWN:
                    this->DoOnMouseRightButtonDown( message );
                    break;
                case WM_RBUTTONUP:
                    this->DoOnMouseRightButtonUp( message );
                    break;
                case WM_RBUTTONDBLCLK:
                    this->DoOnMouseRightButtonDoubleClick( message );
                    break;
                case WM_MBUTTONDOWN:
                    this->DoOnMouseMiddleButtonDown( message );
                    break;
                case WM_MBUTTONUP:
                    this->DoOnMouseMiddleButtonUp( message );
                    break;
                case WM_MBUTTONDBLCLK:
                    this->DoOnMouseMiddleButtonDoubleClick( message );
                    break;
                case WM_XBUTTONDOWN:
                    this->DoOnMouseXButtonDown( message );
                    break;
                case WM_XBUTTONUP:
                    this->DoOnMouseXButtonUp( message );
                    break;
                case WM_XBUTTONDBLCLK:
                    this->DoOnMouseXButtonDoubleClick( message );
                    break;
                case WM_MOUSEWHEEL:
                case WM_MOUSEHWHEEL:
                    this->DoOnMouseWheel( message );
                    break;
                case WM_MOVE:
                    UpdateBoundsFromWindow( message.hwnd );
                    this->DoOnMove( message );
                    break;
                case WM_MOVING:
                    this->DoOnMoving( message );
                    break;
                case WM_NCACTIVATE:
                    this->DoOnNcActivate( message );
                    break;
                case WM_NCCALCSIZE:
                    this->DoOnNcCalcSize( message );
                    break;
                case WM_NCDESTROY:
                    this->DoOnNcDestroy( message );
                    break;
                case WM_NOTIFY:
                {
                    auto* nmhdr = reinterpret_cast<NMHDR*>( message.lParam );
                    if ( nmhdr && nmhdr->hwndFrom )
                    {
                        auto* child = GetControlFromHWND( nmhdr->hwndFrom );
                        if ( child )
                        {
                            Message reflected = message;
                            reflected.hwnd = nmhdr->hwndFrom;
                            reflected.message = REFLECTED_WM_NOTIFY;
                            reflected.result = 0;
                            reflected.handled = false;
                            child->HandleMessage( reflected );
                            if ( reflected.handled )
                            {
                                message.result = reflected.result;
                                message.handled = true;
                                break;
                            }
                        }
                    }
                    this->DoOnNotify( message );
                }
                break;
                case WM_PAINT:
                    this->DoOnPaint( message );
                    break;
                case WM_SETCURSOR:
                    this->DoOnSetCursor( message );
                    break;
                case WM_SETFOCUS:
                    this->DoOnSetFocus( message );
                    break;
                case WM_SETHOTKEY:
                    this->DoOnSetHotKey( message );
                    break;
                case WM_SETREDRAW:
                    this->DoOnSetRedraw( message );
                    break;
                case WM_SETTEXT:
                    this->DoOnSetText( message );
                    break;
                case WM_SHOWWINDOW:
                    if ( message.lParam == 0 )
                    {
                        bool visible = message.wParam != FALSE;
                        bool changed = visible_ != visible;
                        visible_ = visible;
                        if ( changed && parentControl_ )
                        {
                            parentControl_->PerformLayout( );
                        }
                    }
                    this->DoOnShowWindow( message );
                    break;
                case WM_SIZE:
                {
                    UpdateBoundsFromWindow( message.hwnd );
                    PerformLayout( );
                    this->DoOnSize( message );
                    if ( handle_ == message.hwnd && parentControl_ &&
                         parentControl_->layoutResizingChild_ != this )
                    {
                        parentControl_->PerformLayout( );
                    }
                    break;
                }
                case WM_SIZING:
                    this->DoOnSizing( message );
                    break;
                case WM_SYSCHAR:
                    this->DoOnSysChar( message );
                    break;
                case WM_SYSCOMMAND:
                    this->DoOnSysCommand( message );
                    break;
                case WM_SYSDEADCHAR:
                    this->DoOnSysDeadChar( message );
                    break;
                case WM_SYSKEYDOWN:
                    this->DoOnSysKeyDown( message );
                    break;
                case WM_SYSKEYUP:
                    this->DoOnSysKeyUp( message );
                    break;
                case WM_UNICHAR:
                    this->DoOnUniChar( message );
                    break;
                case WM_VKEYTOITEM:
                    this->DoOnVKeyToItem( message );
                    break;
                case WM_WINDOWPOSCHANGING:
                    this->DoOnWindowPosChanging( message );
                    break;
                case WM_WINDOWPOSCHANGED:
                    this->DoOnWindowPosChanged( message );
                    break;
            }
        }
    }

    void Control::DoOnCancelMode( Message& message )
    {
        OnCancelMode( this, message );
    }

    void Control::DoOnChar( Message& message )
    {
        OnChar( this, message );
    }

    void Control::DoOnCharToItem( Message& message )
    {
        OnCharToItem( this, message );
    }

    void Control::DoOnClose( Message& message )
    {
        OnClose( this, message );
    }

    void Control::DoOnCompareItem( Message& message )
    {
        OnCompareItem( this, message );
    }

    void Control::DoOnCommand( Message& message )
    {
        OnCommand( this, message );
    }

    void Control::DoOnReflectedScroll( Message& message )
    {
    }

    void Control::DoOnCopyData( Message& message )
    {
        OnCopyData( this, message );
    }

    void Control::DoOnDeadChar( Message& message )
    {
        OnDeadChar( this, message );
    }

    void Control::DoOnDeleteItem( Message& message )
    {
        OnDeleteItem( this, message );
    }

    void Control::DoOnDestroy( Message& message )
    {
        OnDestroy( this, message );
    }

    void Control::DoOnDisplayChange( Message& message )
    {
        OnDisplayChange( this, message );
    }

    void Control::DoOnDrawItem( Message& message )
    {
        OnDrawItem( this, message );
        if ( !message.handled )
        {
            DRAWITEMSTRUCT* drawItemStruct = (DRAWITEMSTRUCT*)message.lParam;
            if ( drawItemStruct && drawItemStruct->CtlType == ODT_MENU )
            {
                MenuItem* menuItem = (MenuItem*)drawItemStruct->itemData;
                if ( menuItem )
                {
                    menuItem->DoOnDrawItem( *drawItemStruct );
                    message.handled = true;
                    message.result = true;
                }
            }
        }
    }

    void Control::DoOnEnable( Message& message )
    {
        OnEnable( this, message );
    }

    void Control::DoOnEnterSizeMove( Message& message )
    {
        OnEnterSizeMove( this, message );
    }

    void Control::DoOnEraseBackground( Message& message )
    {
        OnEraseBackground( this, message );
    }

    void Control::DoOnExitSizeMove( Message& message )
    {
        OnExitSizeMove( this, message );
    }

    void Control::DoOnGetHotKey( Message& message )
    {
        OnGetHotKey( this, message );
    }

    void Control::DoOnGetText( Message& message )
    {
        OnGetText( this, message );
    }

    void Control::DoOnGetTextLength( Message& message )
    {
        OnGetTextLength( this, message );
    }

    void Control::DoOnInitMenu( Message& message )
    {
        OnInitMenu( this, message );
        if ( !message.handled )
        {
            HMENU hMenu = (HMENU)message.wParam;
            if ( hMenu )
            {
                auto menu = Menu::GetFromMenuMap( hMenu );
                if ( menu )
                {
                    menu->DoOnInitMenu( message );
                }
            }
        }
    }

    void Control::DoOnInitMenuPopup( Message& message )
    {
        OnInitMenuPopup( this, message );
        if ( !message.handled )
        {
            HMENU hMenu = (HMENU)message.wParam;
            if ( hMenu )
            {
                auto menu = Menu::GetFromMenuMap( hMenu );
                if ( menu )
                {
                    menu->DoOnInitMenuPopup( message );
                }
            }
        }
    }


    void Control::DoOnKeyDown( Message& message )
    {
        OnKeyDown( this, message );
    }

    void Control::DoOnKeyUp( Message& message )
    {
        OnKeyUp( this, message );
    }

    void Control::DoOnKillFocus( Message& message )
    {
        OnKillFocus( this, message );
    }

    void Control::DoOnMeasureItem( Message& message )
    {
        OnMeasureItem( this, message );
        if ( !message.handled )
        {
            MEASUREITEMSTRUCT* measureItemStruct = (MEASUREITEMSTRUCT*)message.lParam;
            if ( measureItemStruct && measureItemStruct->CtlType == ODT_MENU )
            {
                MenuItem* menuItem = (MenuItem*)measureItemStruct->itemData;
                if ( menuItem )
                {
                    menuItem->DoOnMeasureItem( *measureItemStruct );
                    message.handled = true;
                    message.result = true;
                }
            }
        }
    }

    void Control::DoOnMenuCommand( Message& message )
    {
        OnMenuCommand( this, message );
        if ( !message.handled )
        {
            HMENU hMenu = (HMENU)message.lParam;
            if ( hMenu )
            {
                auto menu = Menu::GetFromMenuMap( hMenu );
                if ( menu )
                {
                    menu->DoOnMenuCommand( message );
                }
            }
        }
    }

    void Control::DoOnMouseMove( Message& message )
    {
        OnMouseMove( this, message );
    }

    void Control::DoOnMouseLeftButtonDown( Message& message )
    {
        OnMouseLeftButtonDown( this, message );
    }

    void Control::DoOnMouseLeftButtonUp( Message& message )
    {
        OnMouseLeftButtonUp( this, message );
    }

    void Control::DoOnMouseLeftButtonDoubleClick( Message& message )
    {
        OnMouseLeftButtonDoubleClick( this, message );
    }

    void Control::DoOnMouseMiddleButtonDown( Message& message )
    {
        OnMouseMiddleButtonDown( this, message );
    }

    void Control::DoOnMouseMiddleButtonUp( Message& message )
    {
        OnMouseMiddleButtonUp( this, message );
    }

    void Control::DoOnMouseMiddleButtonDoubleClick( Message& message )
    {
        OnMouseMiddleButtonDoubleClick( this, message );
    }

    void Control::DoOnMouseRightButtonDown( Message& message )
    {
        OnMouseRightButtonDown( this, message );
    }

    void Control::DoOnMouseRightButtonUp( Message& message )
    {
        OnMouseRightButtonUp( this, message );
    }

    void Control::DoOnMouseRightButtonDoubleClick( Message& message )
    {
        OnMouseRightButtonDoubleClick( this, message );
    }

    void Control::DoOnMouseXButtonDown( Message& message )
    {
        OnMouseXButtonDown( this, message );
    }

    void Control::DoOnMouseXButtonUp( Message& message )
    {
        OnMouseXButtonUp( this, message );
    }

    void Control::DoOnMouseXButtonDoubleClick( Message& message )
    {
        OnMouseXButtonDoubleClick( this, message );
    }

    void Control::DoOnMouseWheel( Message& message )
    {
        OnMouseWheel( this, message );
    }



    void Control::DoOnMove( Message& message )
    {
        OnMove( this, message );
    }

    void Control::DoOnMoving( Message& message )
    {
        OnMoving( this, message );
    }

    void Control::DoOnNcActivate( Message& message )
    {
        OnNcActivate( this, message );
    }

    void Control::DoOnNcCalcSize( Message& message )
    {
        OnNcCalcSize( this, message );
    }

    void Control::DoOnNcDestroy( Message& message )
    {
        OnNcDestroy( this, message );
    }

    void Control::DoOnNotify( Message& message )
    {
        OnNotify( this, message );
    }

    void Control::DoOnPaint( Message& message )
    {
        OnPaint( this, message );
    }

    void Control::DoOnSetCursor( Message& message )
    {
        OnSetCursor( this, message );
    }

    void Control::DoOnSetFocus( Message& message )
    {
        OnSetFocus( this, message );
    }

    void Control::DoOnSetHotKey( Message& message )
    {
        OnSetHotKey( this, message );
    }

    void Control::DoOnSetRedraw( Message& message )
    {
        OnSetRedraw( this, message );
    }

    void Control::DoOnSetText( Message& message )
    {
        OnSetText( this, message );
    }
    void Control::DoOnShowWindow( Message& message )
    {
        OnShowWindow( this, message );
    }

    void Control::DoOnSize( Message& message )
    {
        OnSize( this, message );
    }

    void Control::DoOnSizing( Message& message )
    {
        OnSizing( this, message );
    }

    void Control::DoOnSysChar( Message& message )
    {
        OnSysChar( this, message );
    }

    void Control::DoOnSysCommand( Message& message )
    {
        OnSysCommand( this, message );
    }

    void Control::DoOnSysDeadChar( Message& message )
    {
        OnSysDeadChar( this, message );
    }

    void Control::DoOnSysKeyDown( Message& message )
    {
        OnSysKeyDown( this, message );
    }

    void Control::DoOnSysKeyUp( Message& message )
    {
        OnSysKeyUp( this, message );
    }


    void Control::DoOnUniChar( Message& message )
    {
        OnUniChar( this, message );
    }

    void Control::DoOnVKeyToItem( Message& message )
    {
        OnVKeyToItem( this, message );
    }

    void Control::DoOnWindowPosChanging( Message& message )
    {
        OnWindowPosChanging( this, message );
    }

    void Control::DoOnWindowPosChanged( Message& message )
    {
        OnWindowPosChanged( this, message );
    }

}