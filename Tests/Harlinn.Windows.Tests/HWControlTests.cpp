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

#include <HWControl.h>
#include <HWForm.h>
#include <HWStdCtrls.h>
#include <richedit.h>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#pragma comment( linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"" )

using namespace Harlinn::Windows;

namespace
{
    class TestControl : public Control
    {
    protected:
        HWND CreateHandle( ) override
        {
            auto result = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP | WS_BORDER, 10, 10, 100, 100,
                                             nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
            if (!result)
            {
                Harlinn::Common::Core::ThrowLastOSError( );
            }
            return result;
        }

    public:
        using Control::GetControlFromHWND;
        using Control::HandleMessage;
        using Control::RecreateHandle;
    };

    class TestButton : public Button
    {
    public:
        using Button::GetStyle;
    };

    struct ReentrantRichTextImport
    {
        RichTextBox* editor;
        bool destroyed = false;
        bool assigned = false;
    };

    LRESULT CALLBACK DestroyRichTextAfterImport( HWND handle, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR, DWORD_PTR data )
    {
        const auto result = ::DefSubclassProc( handle, message, wParam, lParam );
        if ( message == EM_STREAMIN )
        {
            auto& state = *reinterpret_cast<ReentrantRichTextImport*>( data );
            state.destroyed = ::DestroyWindow( handle ) != FALSE;
            if ( state.destroyed ) state.assigned = state.editor->SetText( L"offline replacement" );
        }
        return result;
    }

    LRESULT CALLBACK CountTabCaptionUpdates( HWND handle, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR, DWORD_PTR data )
    {
        if ( message == TCM_SETITEMW ) ++*reinterpret_cast<int*>( data );
        return ::DefSubclassProc( handle, message, wParam, lParam );
    }

    struct ReentrantPageCapture
    {
        PageControl* pages;
        bool called = false;
    };

    LRESULT CALLBACK DisablePageOnCaptureLoss( HWND handle, UINT message, WPARAM wParam,
        LPARAM lParam, UINT_PTR, DWORD_PTR data )
    {
        if ( message == WM_CAPTURECHANGED )
        {
            auto& state = *reinterpret_cast<ReentrantPageCapture*>( data );
            if ( !state.called )
            {
                state.called = true;
                state.pages->SetPageClosable( 0, false );
                state.pages->InsertPage( 0, L"New" );
            }
        }
        return ::DefSubclassProc( handle, message, wParam, lParam );
    }

    class LastErrorStyleControl : public Panel
    {
    public:
        int styleChanges_ = 0;
    protected:
        void HandleMessage( Message& message ) override
        {
            Panel::HandleMessage( message );
            if ( message.message == WM_STYLECHANGED )
            {
                ++styleChanges_;
                ::SetLastError( ERROR_INVALID_HANDLE );
            }
        }
    };

    template<typename T>
    class RecreatedList : public T
    {
    public:
        using T::DestroyHandle;
        using T::RecreateHandle;
    };

    template<typename T>
    class NotificationTestControl : public T
    {
    public:
        using T::HandleMessage;
        using T::REFLECTED_WM_NOTIFY;
        using T::REFLECTED_WM_DRAWITEM;
    };

    class FailingControl : public TestControl
    {
    protected:
        HWND CreateHandle( ) override
        {
            throw std::runtime_error( "Test handle creation failure" );
        }
    };

    class FailingSubclassControl : public TestControl
    {
    protected:
        void DoOnWindowSubClassed( ) override
        {
            throw std::runtime_error( "Test subclass initialization failure" );
        }
    };

    class TestForm : public Form
    {
    public:
        using Form::RecreateHandle;
    };

    class ScrollObservingForm : public Form
    {
    public:
        int scrollMessages_ = 0;
        bool scrollHandled_ = false;
    protected:
        void HandleMessage( Message& message ) override
        {
            Form::HandleMessage( message );
            if ( message.message == WM_HSCROLL || message.message == WM_VSCROLL )
            {
                ++scrollMessages_;
                scrollHandled_ = message.handled;
            }
        }
    };

    class FailingInitializationForm : public Form
    {
    public:
        HWND failedHandle_ = nullptr;
        bool fail_ = true;

    protected:
        void DoOnHandleCreated( ) override
        {
            Form::DoOnHandleCreated( );
            if (fail_)
            {
                failedHandle_ = GetHandle( );
                throw std::runtime_error( "Test handle initialization failure" );
            }
        }
    };

    class RejectingForm : public Form
    {
    public:
        HWND rejectedHandle_ = nullptr;
        bool reject_ = true;

    protected:
        void HandleMessage( Message &message ) override
        {
            if (reject_ && message.message == WM_NCCREATE)
            {
                rejectedHandle_ = message.hwnd;
                message.handled = true;
                message.result = FALSE;
                return;
            }
            Form::HandleMessage( message );
        }
    };

    class ConstructedControl : public TestControl
    {
    public:
        int first_;
        int second_;
        ConstructedControl( int first, int second ) : first_( first ), second_( second )
        {
        }
    };
} // namespace

BOOST_AUTO_TEST_SUITE( HWControlTests )

BOOST_AUTO_TEST_CASE( SuccessfulStyleChangeIgnoresCallbackLastError )
{
    Form form;
    LastErrorStyleControl control;
    control.SetParent( &form );
    auto handle = control.GetHandle( );
    control.SetTabStop( true );
    bool changed = control.TabStop( ) && control.styleChanges_ > 0 &&
        ( ::GetWindowLongW( handle, GWL_STYLE ) & WS_TABSTOP ) != 0;
    BOOST_TEST( changed );
}

BOOST_AUTO_TEST_CASE( SubclassPreservesUserDataAndHandlesExternalDestruction )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"native", WS_POPUP | WS_DISABLED, 0, 0, 100, 100, nullptr,
                                     nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    constexpr LONG_PTR userData = 12345;
    ::SetWindowLongPtrW( handle, GWLP_USERDATA, userData );
    TestControl control;
    control.SubClass( handle );
    bool attached = control.IsSubClassed( ) && control.GetHandle( ) == handle;
    bool userDataPreserved = ::GetWindowLongPtrW( handle, GWLP_USERDATA ) == userData;
    bool statePreserved = !control.Enabled( ) && !control.Visible( ) && control.Text( ) == L"native";
    bool boundsPreserved = control.Position( ).X( ) == 0 && control.Position( ).Y( ) == 0 &&
                           control.Size( ).Width( ) == 100 && control.Size( ).Height( ) == 100;
    bool registered = TestControl::GetControlFromHWND( handle ) == &control;
    BOOST_TEST( attached );
    BOOST_TEST( userDataPreserved );
    BOOST_TEST( statePreserved );
    BOOST_TEST( boundsPreserved );
    BOOST_TEST( registered );
    int notifications = 0;
    control.OnMouseWheel.connect( [&]( Control *, Message & ) { ++notifications; } );
    ::SendMessageW( handle, WM_MOUSEWHEEL, 0, 0 );
    bool dispatched = notifications == 1;
    BOOST_TEST( dispatched );
    BOOST_CHECK_THROW( control.SubClass( handle ), std::logic_error );
    control.OnNcDestroy.connect( []( Control *, Message &message ) { message.handled = true; } );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool detached = !control.IsHandleCreated( ) && !control.IsSubClassed( );
    bool unregistered = TestControl::GetControlFromHWND( handle ) == nullptr;
    BOOST_TEST( destroyed );
    BOOST_TEST( detached );
    BOOST_TEST( unregistered );
}

BOOST_AUTO_TEST_CASE( SubclassTakesOwnershipAndRejectsDuplicateAttachment )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr,
                                     ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    {
        TestControl control;
        TestControl other;
        BOOST_CHECK_THROW( other.SubClass( nullptr ), std::invalid_argument );
        control.SubClass( handle );
        BOOST_CHECK_THROW( other.SubClass( handle ), std::logic_error );
        bool untouched = !other.IsHandleCreated( );
        BOOST_TEST( untouched );
    }
    bool destroyed = ::IsWindow( handle ) == FALSE;
    bool unregistered = TestControl::GetControlFromHWND( handle ) == nullptr;
    BOOST_TEST( destroyed );
    BOOST_TEST( unregistered );
}

BOOST_AUTO_TEST_CASE( FailedSubclassInitializationRestoresWindow )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr,
                                     ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    FailingSubclassControl control;
    control.SetEnabled( false );
    BOOST_CHECK_THROW( control.SubClass( handle ), std::runtime_error );
    bool detached = !control.IsHandleCreated( ) && !control.IsSubClassed( );
    bool windowAlive = ::IsWindow( handle ) != FALSE;
    bool unregistered = TestControl::GetControlFromHWND( handle ) == nullptr;
    bool stateRestored = !control.Enabled( ) && control.Visible( ) && control.TabStop( );
    BOOST_TEST( detached );
    BOOST_TEST( windowAlive );
    BOOST_TEST( unregistered );
    BOOST_TEST( stateRestored );
    ::DestroyWindow( handle );
}

BOOST_AUTO_TEST_CASE( BeforeDestroyCanDestroyNativeWindow )
{
    bool callbackDestroyed = false;
    HWND original = nullptr;
    TestForm form;
    original = form.GetHandle( );
    form.OnBeforeHandleDestroy.connect(
        [&]( Control *control )
        {
            if (control->IsHandleCreated( ) && control->GetHandle( ) == original)
            {
                callbackDestroyed = ::DestroyWindow( original ) != FALSE;
            }
        } );
    form.RecreateHandle( );
    bool recreated = form.IsHandleCreated( ) && form.IsValid( );
    BOOST_TEST( callbackDestroyed );
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( RejectedNativeCreationAllowsRetry )
{
    RejectingForm form;
    BOOST_CHECK_THROW( form.GetHandle( ), std::exception );
    bool detached = !form.IsHandleCreated( );
    bool destroyed = form.rejectedHandle_ && !::IsWindow( form.rejectedHandle_ );
    bool unregistered = TestControl::GetControlFromHWND( form.rejectedHandle_ ) == nullptr;
    BOOST_TEST( detached );
    BOOST_TEST( destroyed );
    BOOST_TEST( unregistered );
    form.reject_ = false;
    HWND handle = form.GetHandle( );
    bool retrySucceeded =
        handle && ::IsWindow( handle ) && TestControl::GetControlFromHWND( handle ) == &form;
    BOOST_TEST( retrySucceeded );
}

BOOST_AUTO_TEST_CASE( FailedHandleInitializationDestroysWindowAndAllowsRetry )
{
    FailingInitializationForm form;
    BOOST_CHECK_THROW( form.GetHandle( ), std::runtime_error );
    bool detached = !form.IsHandleCreated( );
    bool destroyed = form.failedHandle_ && !::IsWindow( form.failedHandle_ );
    bool unregistered = TestControl::GetControlFromHWND( form.failedHandle_ ) == nullptr;
    BOOST_TEST( detached );
    BOOST_TEST( destroyed );
    BOOST_TEST( unregistered );
    form.fail_ = false;
    HWND retry = form.GetHandle( );
    bool recreated = retry && ::IsWindow( retry ) && TestControl::GetControlFromHWND( retry ) == &form;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( RegisteredWindowClearsHandleWhenDestroyed )
{
    Form form;
    HWND handle = form.GetHandle( );
    bool registered = TestControl::GetControlFromHWND( handle ) == &form;
    BOOST_TEST( registered );
    form.OnNcDestroy.connect( []( Control *, Message &message ) { message.handled = true; } );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool detached = !form.IsHandleCreated( );
    bool unregistered = TestControl::GetControlFromHWND( handle ) == nullptr;
    BOOST_TEST( destroyed );
    BOOST_TEST( detached );
    BOOST_TEST( unregistered );
}

BOOST_AUTO_TEST_CASE( ButtonCommandsAreReflectedToChild )
{
    int clicks = 0;
    int parentCommands = 0;
    Form form;
    Button button;
    form.OnCommand.connect( [&]( Control *, Message & ) { ++parentCommands; } );
    button.OnClick.connect( [&]( Control * ) { ++clicks; } );
    HWND parent = form.GetHandle( );
    button.SetParent( &form );
    HWND child = button.GetHandle( );
    ::SendMessageW( parent, WM_COMMAND, MAKEWPARAM( 1, BN_CLICKED ), reinterpret_cast<LPARAM>( child ) );
    bool oneClick = clicks == 1;
    bool parentNotCalled = parentCommands == 0;
    BOOST_TEST( oneClick );
    BOOST_TEST( parentNotCalled );
}

BOOST_AUTO_TEST_CASE( PanelHostsAndLaysOutChildren )
{
    Form form;
    Panel panel;
    Button button;
    form.SetVisible( false );
    form.SetSize( 400, 300 );
    panel.SetSize( 200, 120 ).SetParent( &form );
    button.SetDock( DockStyle::Fill ).SetParent( &panel );
    int clicks = 0;
    button.OnClick.connect( [&]( Control* ) { ++clicks; } );
    bool cached = !panel.IsHandleCreated( ) && !panel.TabStop( );
    BOOST_TEST( cached );
    HWND handle = panel.GetHandle( );
    HWND child = button.GetHandle( );
    auto style = ::GetWindowLongPtrW( handle, GWL_STYLE );
    auto extended = ::GetWindowLongPtrW( handle, GWL_EXSTYLE );
    RECT client = panel.GetClientRect( );
    bool native = ::GetParent( child ) == handle && ( style & WS_CLIPCHILDREN ) != 0 &&
        ( style & WS_TABSTOP ) == 0 && ( extended & WS_EX_CONTROLPARENT ) != 0;
    bool docked = button.Position( ).X( ) == 0 && button.Position( ).Y( ) == 0 &&
        button.Size( ).Width( ) == client.right && button.Size( ).Height( ) == client.bottom;
    BOOST_TEST( native );
    BOOST_TEST( docked );
    HDC screen = ::GetDC( nullptr );
    BOOST_REQUIRE( screen != nullptr );
    HDC dc = ::CreateCompatibleDC( screen );
    HBITMAP bitmap = ::CreateCompatibleBitmap( screen, 2, 2 );
    ::ReleaseDC( nullptr, screen );
    BOOST_REQUIRE( dc != nullptr && bitmap != nullptr );
    auto oldBitmap = ::SelectObject( dc, bitmap );
    auto erased = ::SendMessageW( handle, WM_ERASEBKGND, reinterpret_cast<WPARAM>( dc ), 0 );
    bool background = erased != 0 && ::GetPixel( dc, 0, 0 ) == ::GetSysColor( COLOR_BTNFACE );
    BOOST_TEST( background );
    ::SelectObject( dc, oldBitmap );
    ::DeleteObject( bitmap );
    ::DeleteDC( dc );
    ::SendMessageW( handle, WM_COMMAND, MAKEWPARAM( 1, BN_CLICKED ), reinterpret_cast<LPARAM>( child ) );
    bool reflected = clicks == 1;
    BOOST_TEST( reflected );
    panel.SetSize( 250, 150 );
    client = panel.GetClientRect( );
    bool resized = button.Size( ).Width( ) == client.right && button.Size( ).Height( ) == client.bottom;
    BOOST_TEST( resized );
    panel.SetEnabled( false );
    bool childDisabled = !button.Enabled( ) && !::IsWindowEnabled( handle );
    BOOST_TEST( childDisabled );
}

BOOST_AUTO_TEST_CASE( SplitContainerArrangesPanelsAndEnforcesMinimums )
{
    Form form;
    SplitContainer split;
    Button child;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.SetSplitterDistance( 60 );
    split.SetSplitterWidth( 6 );
    split.SetPanel1MinSize( 20 );
    split.SetPanel2MinSize( 30 );
    child.SetDock( DockStyle::Fill ).SetParent( &split.Panel1( ) );
    bool cached = !split.IsHandleCreated( ) && split.Panel1( ).Parent( ) == &split &&
        split.Panel2( ).Parent( ) == &split;
    BOOST_TEST( cached );
    auto handle = split.GetHandle( );
    bool vertical = split.Panel1( ).Size( ).Width( ) == 60 &&
        split.Panel1( ).Size( ).Height( ) == 100 && split.Panel2( ).Position( ).X( ) == 66 &&
        split.Panel2( ).Size( ).Width( ) == 134 && child.Size( ).Width( ) == 60 &&
        ::GetParent( split.Panel2( ).GetHandle( ) ) == handle;
    BOOST_TEST( vertical );
    split.SetSize( 40, 100 );
    bool clipped = split.Panel1( ).Size( ).Width( ) == 20 &&
        split.Panel2( ).Size( ).Width( ) == 14 && split.SplitterDistance( ) == 60;
    BOOST_TEST( clipped );
    split.SetSize( 200, 100 );
    bool restored = split.Panel1( ).Size( ).Width( ) == 60 && split.Panel2( ).Size( ).Width( ) == 134;
    BOOST_TEST( restored );
    split.SetOrientation( SplitOrientation::Horizontal );
    bool horizontal = split.Panel1( ).Size( ).Height( ) == 60 &&
        split.Panel2( ).Position( ).Y( ) == 66 && split.Panel2( ).Size( ).Height( ) == 34 &&
        child.Size( ).Width( ) == 200;
    BOOST_TEST( horizontal );
    BOOST_CHECK_THROW( split.SetSplitterDistance( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( split.SetSplitterWidth( 0 ), std::invalid_argument );
    BOOST_CHECK_THROW( split.SetPanel1MinSize( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( split.SetPanel2MinSize( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( split.SetOrientation( static_cast<SplitOrientation>( 99 ) ), std::invalid_argument );
    bool unchanged = split.SplitterDistance( ) == 60 && split.SplitterWidth( ) == 6 &&
        split.Panel1MinSize( ) == 20 && split.Panel2MinSize( ) == 30 &&
        split.Orientation( ) == SplitOrientation::Horizontal;
    BOOST_TEST( unchanged );
    split.SetSize( 2, 2 );
    bool tiny = split.Panel1( ).Size( ).Height( ) == 0 && split.Panel2( ).Size( ).Height( ) == 0 &&
        split.Panel2( ).Position( ).Y( ) == 2;
    BOOST_TEST( tiny );
}

BOOST_AUTO_TEST_CASE( SplitContainerReportsLaidOutDividerBounds )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.SetSplitterDistance( 60 );
    split.SetSplitterWidth( 6 );
    const SplitContainer& readOnly = split;
    auto empty = readOnly.SplitterRectangle( );
    bool beforeCreation = empty.left == 0 && empty.top == 0 && empty.right == 0 &&
        empty.bottom == 0 && !split.IsHandleCreated( ) && &readOnly.Panel1( ) == &split.Panel1( ) &&
        &readOnly.Panel2( ) == &split.Panel2( );
    BOOST_TEST( beforeCreation );
    auto handle = split.GetHandle( );
    auto rectangle = split.SplitterRectangle( );
    bool vertical = rectangle.left == 60 && rectangle.top == 0 && rectangle.right == 66 &&
        rectangle.bottom == 100;
    BOOST_TEST( vertical );
    split.SetPanel1MinSize( 20 );
    split.SetPanel2MinSize( 30 );
    split.SetSize( 40, 100 );
    rectangle = split.SplitterRectangle( );
    bool clipped = rectangle.left == 20 && rectangle.right == 26 && split.SplitterDistance( ) == 60;
    BOOST_TEST( clipped );
    split.SuspendLayout( );
    split.SetOrientation( SplitOrientation::Horizontal );
    rectangle = split.SplitterRectangle( );
    bool suspended = rectangle.left == 20 && rectangle.top == 0 && rectangle.right == 26 &&
        rectangle.bottom == 100;
    BOOST_TEST( suspended );
    split.ResumeLayout( );
    rectangle = split.SplitterRectangle( );
    bool horizontal = rectangle.left == 0 && rectangle.top == 60 && rectangle.right == 40 &&
        rectangle.bottom == 66;
    BOOST_TEST( horizontal );
    split.SetPanel1Collapsed( true );
    rectangle = split.SplitterRectangle( );
    bool collapsed = rectangle.left == 0 && rectangle.top == 0 && rectangle.right == 0 &&
        rectangle.bottom == 0;
    BOOST_TEST( collapsed );
    split.SetPanel1Collapsed( false );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    rectangle = split.SplitterRectangle( );
    bool destroyed = rectangle.right == 0 && rectangle.bottom == 0 && !split.IsHandleCreated( );
    BOOST_TEST( destroyed );
    split.GetHandle( );
    rectangle = split.SplitterRectangle( );
    bool recreated = rectangle.left == 0 && rectangle.top == 60 && rectangle.right == 40 &&
        rectangle.bottom == 66;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( SplitContainerRejectsNativeSubclassing )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 50,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    SplitContainer split;
    BOOST_CHECK_THROW( split.SubClass( handle ), std::logic_error );
    bool intact = !split.IsHandleCreated( ) && ::IsWindow( handle ) &&
        split.Panel1( ).Parent( ) == &split && split.Panel2( ).Parent( ) == &split;
    BOOST_TEST( intact );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( SplitContainerCollapsesAndRestoresPanels )
{
    Form form;
    SplitContainer split;
    Button firstChild;
    Button secondChild;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.SetSplitterDistance( 60 );
    firstChild.SetParent( &split.Panel1( ) );
    secondChild.SetParent( &split.Panel2( ) );
    split.SetPanel1Collapsed( true );
    bool cached = split.Panel1Collapsed( ) && !split.Panel2Collapsed( ) &&
        !split.Panel1( ).LocallyVisible( ) && !split.IsHandleCreated( );
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( split.SetPanel2Collapsed( true ), std::logic_error );
    auto handle = split.GetHandle( );
    auto divider = split.Controls( ).At( 2 )->GetHandle( );
    bool collapsed = !split.Panel1( ).Visible( ) && split.Panel2( ).Visible( ) &&
        split.Panel2( ).Position( ).X( ) == 0 && split.Panel2( ).Size( ).Width( ) == 200 &&
        split.Panel2( ).Size( ).Height( ) == 100 && !::IsWindowVisible( divider ) &&
        split.SplitterDistance( ) == 60;
    BOOST_TEST( collapsed );
    ::SendMessageW( handle, WM_KEYDOWN, VK_RIGHT, 0 );
    bool notMovable = split.SplitterDistance( ) == 60;
    BOOST_TEST( notMovable );
    split.SetSize( 250, 120 );
    split.SetOrientation( SplitOrientation::Horizontal );
    bool resized = split.Panel2( ).Size( ).Width( ) == 250 && split.Panel2( ).Size( ).Height( ) == 120;
    BOOST_TEST( resized );
    split.SetPanel1Collapsed( false );
    bool restored = split.Panel1( ).Visible( ) && split.Panel2( ).Visible( ) &&
        split.Panel1( ).Size( ).Height( ) == 60 && split.Panel2( ).Position( ).Y( ) == 64 &&
        split.Panel2( ).Size( ).Height( ) == 56 && split.SplitterDistance( ) == 60;
    BOOST_TEST( restored );
    split.SetPanel2Collapsed( true );
    bool secondCollapsed = split.Panel2Collapsed( ) && !split.Panel2( ).Visible( ) &&
        split.Panel1( ).Size( ).Height( ) == 120 && !split.Controls( ).At( 2 )->LocallyVisible( );
    BOOST_TEST( secondCollapsed );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    handle = split.GetHandle( );
    bool recreated = split.Panel2Collapsed( ) && !split.Panel2( ).LocallyVisible( ) &&
        split.Panel1( ).Size( ).Height( ) == 120 &&
        !split.Controls( ).At( 2 )->LocallyVisible( );
    BOOST_TEST( recreated );
    split.SetPanel2Collapsed( false );
    bool restoredAgain = split.Panel2( ).LocallyVisible( ) && split.Controls( ).At( 2 )->LocallyVisible( ) &&
        split.Panel1( ).Size( ).Height( ) == 60 && split.Panel2( ).Position( ).Y( ) == 64;
    BOOST_TEST( restoredAgain );
}

BOOST_AUTO_TEST_CASE( SplitContainerCollapseCancelsDraggingAndRejectsReentry )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    auto handle = split.GetHandle( );
    auto divider = split.Controls( ).At( 2 )->GetHandle( );
    ::SendMessageW( divider, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 10 ) );
    bool captured = ::GetCapture( ) == handle;
    BOOST_TEST( captured );
    bool rejected = false;
    auto connection = split.Panel2( ).OnSize.connect( [&]( Control*, Message& )
    {
        try
        {
            split.SetPanel2Collapsed( true );
        }
        catch ( const std::logic_error& )
        {
            rejected = true;
        }
    } );
    split.SetPanel1Collapsed( true );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 100, 10 ) );
    bool cancelled = rejected && ::GetCapture( ) != handle && split.SplitterDistance( ) == 50 &&
        split.Panel1Collapsed( ) && !split.Panel2Collapsed( ) &&
        split.Panel2( ).Size( ).Width( ) == 200;
    BOOST_TEST( cancelled );
    connection.disconnect( );
    split.SetPanel1Collapsed( false );
    bool restored = split.Panel1( ).Size( ).Width( ) == 50 &&
        split.Controls( ).At( 2 )->LocallyVisible( );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( SplitContainerCollapseHonorsSuspensionAndTabNavigation )
{
    Form form;
    Button before;
    SplitContainer split;
    Button first;
    Button second;
    before.SetParent( &form );
    split.SetSize( 200, 100 ).SetParent( &form );
    first.SetParent( &split.Panel1( ) );
    second.SetParent( &split.Panel2( ) );
    auto formHandle = form.GetHandle( );
    auto beforeHandle = before.GetHandle( );
    auto secondHandle = second.GetHandle( );
    split.SuspendLayout( );
    split.SetPanel1Collapsed( true );
    bool suspended = split.Panel2( ).Size( ).Width( ) == 146 &&
        !split.Panel1( ).LocallyVisible( ) && !split.Controls( ).At( 2 )->LocallyVisible( );
    BOOST_TEST( suspended );
    split.ResumeLayout( );
    bool filled = split.Panel2( ).Size( ).Width( ) == 200 && split.Panel2( ).Position( ).X( ) == 0;
    BOOST_TEST( filled );
    bool skipped = ::GetNextDlgTabItem( formHandle, beforeHandle, FALSE ) == secondHandle;
    BOOST_TEST( skipped );
}

BOOST_AUTO_TEST_CASE( SplitContainerCollapsesDuringLayout )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.GetHandle( );
    bool collapsed = false;
    auto connection = split.Panel1( ).OnSize.connect( [&]( Control*, Message& )
    {
        if ( !collapsed )
        {
            collapsed = true;
            split.SetPanel1Collapsed( true );
        }
    } );
    split.SetSplitterDistance( 70 );
    bool settled = collapsed && split.Panel1Collapsed( ) && !split.Panel1( ).LocallyVisible( ) &&
        !split.Controls( ).At( 2 )->LocallyVisible( ) && split.Panel2( ).Position( ).X( ) == 0 &&
        split.Panel2( ).Size( ).Width( ) == 200 && split.SplitterDistance( ) == 70;
    BOOST_TEST( settled );
}

BOOST_AUTO_TEST_CASE( SplitterResizesAllDockEdges )
{
    for ( auto dock : { DockStyle::Left, DockStyle::Right, DockStyle::Top, DockStyle::Bottom } )
    {
        Form form;
        Panel parent;
        Panel fill;
        Splitter splitter;
        Panel target;
        parent.SetSize( 200, 200 ).SetParent( &form );
        fill.SetDock( DockStyle::Fill ).SetParent( &parent );
        splitter.SetDock( dock ).SetParent( &parent );
        target.SetSize( 50, 50 ).SetDock( dock ).SetParent( &parent );
        splitter.SetMinSize( 20 );
        splitter.SetMinExtra( 30 );
        parent.GetHandle( );
        auto handle = splitter.GetHandle( );
        const bool horizontal = dock == DockStyle::Left || dock == DockStyle::Right;
        const bool leading = dock == DockStyle::Left || dock == DockStyle::Top;
        auto point = [horizontal]( int axis )
        {
            return horizontal ? MAKELPARAM( axis, 1 ) : MAKELPARAM( 1, axis );
        };
        auto targetSize = [&] { return horizontal ? target.Size( ).Width( ) : target.Size( ).Height( ); };
        ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, point( 1 ) );
        bool captured = ::GetCapture( ) == handle;
        BOOST_TEST( captured );
        ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, point( leading ? 31 : -29 ) );
        bool grew = targetSize( ) == 80;
        BOOST_TEST( grew );
        ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, point( leading ? 1000 : -998 ) );
        bool maximum = targetSize( ) == 167 &&
            ( horizontal ? fill.Size( ).Width( ) : fill.Size( ).Height( ) ) == 30;
        BOOST_TEST( maximum );
        ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, point( leading ? -999 : 1001 ) );
        bool minimum = targetSize( ) == 20;
        BOOST_TEST( minimum );
        ::SendMessageW( handle, WM_LBUTTONUP, 0, point( 1 ) );
        bool released = ::GetCapture( ) != handle;
        BOOST_TEST( released );
    }
}

BOOST_AUTO_TEST_CASE( SplitterCancelsAndIgnoresMissingTargets )
{
    Form form;
    Panel parent;
    Panel fill;
    Splitter splitter;
    Panel target;
    parent.SetSize( 200, 100 ).SetParent( &form );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    splitter.SetParent( &parent );
    target.SetSize( 50, 50 ).SetDock( DockStyle::Left ).SetParent( &parent );
    parent.GetHandle( );
    auto handle = splitter.GetHandle( );
    BOOST_CHECK_THROW( splitter.SetMinSize( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( splitter.SetMinExtra( -1 ), std::invalid_argument );
    bool defaults = splitter.MinSize( ) == 25 && splitter.MinExtra( ) == 25 && !splitter.TabStop( );
    BOOST_TEST( defaults );
    auto beginDrag = [handle]
    {
        ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 1 ) );
        return ::GetCapture( ) == handle;
    };
    BOOST_REQUIRE( beginDrag( ) );
    ::SendMessageW( handle, WM_CANCELMODE, 0, 0 );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 31, 1 ) );
    bool cancelled = ::GetCapture( ) != handle && target.Size( ).Width( ) == 50;
    BOOST_TEST( cancelled );
    BOOST_REQUIRE( beginDrag( ) );
    splitter.SetEnabled( false );
    bool disabled = ::GetCapture( ) != handle;
    BOOST_TEST( disabled );
    splitter.SetEnabled( true );
    BOOST_REQUIRE( beginDrag( ) );
    splitter.SetVisible( false );
    bool hidden = ::GetCapture( ) != handle;
    BOOST_TEST( hidden );
    splitter.SetVisible( true );
    BOOST_REQUIRE( beginDrag( ) );
    target.SetDock( DockStyle::Right );
    splitter.SetDock( DockStyle::Right );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( -29, 1 ) );
    bool dockChanged = ::GetCapture( ) != handle && target.Size( ).Width( ) == 50;
    BOOST_TEST( dockChanged );
    BOOST_REQUIRE( beginDrag( ) );
    target.SetParent( nullptr );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 31, 1 ) );
    bool detached = ::GetCapture( ) != handle && target.Size( ).Width( ) == 50;
    BOOST_TEST( detached );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 1 ) );
    bool noCapture = ::GetCapture( ) != handle;
    BOOST_TEST( noCapture );
}

BOOST_AUTO_TEST_CASE( SplitterHonorsMinimumWhenSpaceIsInsufficient )
{
    Form form;
    Panel parent;
    Panel fill;
    Splitter splitter;
    Panel target;
    parent.SetSize( 40, 100 ).SetParent( &form );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    splitter.SetParent( &parent );
    target.SetSize( 10, 30 ).SetDock( DockStyle::Left ).SetParent( &parent );
    parent.GetHandle( );
    auto handle = splitter.GetHandle( );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 1 ) );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 11, 1 ) );
    ::SendMessageW( handle, WM_LBUTTONUP, 0, MAKELPARAM( 1, 1 ) );
    bool minimumPriority = target.Size( ).Width( ) == 25 && fill.Size( ).Width( ) == 12;
    BOOST_TEST( minimumPriority );
}

BOOST_AUTO_TEST_CASE( SplitterRejectsNativeSubclassing )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 40,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    Splitter splitter;
    BOOST_CHECK_THROW( splitter.SubClass( handle ), std::logic_error );
    bool unattached = !splitter.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( unattached );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( SplitContainerDragsAndCancelsCapture )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.SetPanel1MinSize( 20 );
    split.SetPanel2MinSize( 30 );
    auto handle = split.GetHandle( );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 51, 10 ) );
    bool captured = ::GetCapture( ) == handle;
    BOOST_TEST( captured );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 181, 10 ) );
    bool clamped = split.SplitterDistance( ) == 166 && split.Panel1( ).Size( ).Width( ) == 166 &&
        split.Panel2( ).Size( ).Width( ) == 30;
    BOOST_TEST( clamped );
    ::SendMessageW( handle, WM_LBUTTONUP, 0, MAKELPARAM( 181, 10 ) );
    bool released = ::GetCapture( ) != handle;
    BOOST_TEST( released );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 167, 10 ) );
    ::SendMessageW( handle, WM_CANCELMODE, 0, 0 );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 40, 10 ) );
    bool cancelled = ::GetCapture( ) != handle && split.SplitterDistance( ) == 166;
    BOOST_TEST( cancelled );
    split.SetOrientation( SplitOrientation::Horizontal );
    split.SetSplitterDistance( 40 );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 10, 41 ) );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 10, 11 ) );
    ::SendMessageW( handle, WM_LBUTTONUP, 0, MAKELPARAM( 10, 11 ) );
    bool horizontal = split.SplitterDistance( ) == 20 && split.Panel1( ).Size( ).Height( ) == 20;
    BOOST_TEST( horizontal );
}

BOOST_AUTO_TEST_CASE( SplitContainerKeyboardAndFixedDivider )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    split.SetPanel1MinSize( 20 );
    split.SetPanel2MinSize( 30 );
    split.SetSplitterIncrement( 10 );
    BOOST_CHECK_THROW( split.SetSplitterIncrement( 0 ), std::invalid_argument );
    bool defaults = !split.TabStop( ) && !split.IsSplitterFixed( ) && split.SplitterIncrement( ) == 10;
    BOOST_TEST( defaults );
    auto handle = split.GetHandle( );
    auto divider = split.Controls( ).At( 2 )->GetHandle( );
    bool wantsArrows = ( ::SendMessageW( divider, WM_GETDLGCODE, 0, 0 ) & DLGC_WANTARROWS ) != 0;
    BOOST_TEST( wantsArrows );
    ::SendMessageW( divider, WM_KEYDOWN, VK_RIGHT, 0 );
    ::SendMessageW( divider, WM_KEYDOWN, VK_DOWN, 0 );
    bool moved = split.SplitterDistance( ) == 60 && split.Panel1( ).Size( ).Width( ) == 60;
    BOOST_TEST( moved );
    split.SetSplitterIncrement( ( std::numeric_limits<int>::max )( ) );
    ::SendMessageW( divider, WM_KEYDOWN, VK_RIGHT, 0 );
    bool maximum = split.SplitterDistance( ) == 166 && split.Panel2( ).Size( ).Width( ) == 30;
    BOOST_TEST( maximum );
    ::SendMessageW( divider, WM_KEYDOWN, VK_LEFT, 0 );
    bool minimum = split.SplitterDistance( ) == 20 && split.Panel1( ).Size( ).Width( ) == 20;
    BOOST_TEST( minimum );
    ::SendMessageW( divider, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 10 ) );
    bool captured = ::GetCapture( ) == handle;
    BOOST_TEST( captured );
    split.SetIsSplitterFixed( true );
    ::SendMessageW( handle, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM( 80, 10 ) );
    ::SendMessageW( divider, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM( 1, 10 ) );
    ::SendMessageW( divider, WM_KEYDOWN, VK_RIGHT, 0 );
    bool locked = ::GetCapture( ) != handle && split.SplitterDistance( ) == 20 &&
        ( ::SendMessageW( divider, WM_GETDLGCODE, 0, 0 ) & DLGC_WANTARROWS ) == 0;
    BOOST_TEST( locked );
    split.SetSplitterDistance( 40 );
    split.SetOrientation( SplitOrientation::Horizontal );
    split.SetIsSplitterFixed( false );
    split.SetSplitterIncrement( 5 );
    ::SendMessageW( divider, WM_KEYDOWN, VK_DOWN, 0 );
    bool horizontal = split.SplitterDistance( ) == 45 && split.Panel1( ).Size( ).Height( ) == 45;
    BOOST_TEST( horizontal );
}

BOOST_AUTO_TEST_CASE( SplitContainerParticipatesInTabNavigation )
{
    Form form;
    Button before;
    SplitContainer split;
    Button inside;
    before.SetParent( &form );
    split.SetSize( 200, 100 ).SetParent( &form );
    inside.SetParent( &split.Panel1( ) );
    auto formHandle = form.GetHandle( );
    auto beforeHandle = before.GetHandle( );
    auto splitHandle = split.GetHandle( );
    auto insideHandle = inside.GetHandle( );
    auto dividerHandle = split.Controls( ).At( 2 )->GetHandle( );
    auto next = ::GetNextDlgTabItem( formHandle, beforeHandle, FALSE );
    auto after = ::GetNextDlgTabItem( formHandle, next, FALSE );
    bool navigated = ::GetParent( dividerHandle ) == splitHandle &&
        ( ( next == dividerHandle && after == insideHandle ) ||
          ( next == insideHandle && after == dividerHandle ) );
    BOOST_TEST( navigated );
    MSG key{ };
    key.hwnd = dividerHandle;
    key.message = WM_KEYDOWN;
    key.wParam = VK_RIGHT;
    bool dispatched = ::IsDialogMessageW( formHandle, &key ) != FALSE &&
        split.SplitterDistance( ) == 51;
    BOOST_TEST( dispatched );
    split.SetIsSplitterFixed( true );
    auto lockedNext = ::GetNextDlgTabItem( formHandle, beforeHandle, FALSE );
    bool skipped = lockedNext == insideHandle;
    BOOST_TEST( skipped );
    split.SetIsSplitterFixed( false );
    auto unlockedNext = ::GetNextDlgTabItem( formHandle, insideHandle, FALSE );
    bool restored = unlockedNext == dividerHandle ||
        ::GetNextDlgTabItem( formHandle, unlockedNext, FALSE ) == dividerHandle;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( SplitContainerHandlesReentrantLayoutAndHandleRecreation )
{
    Form form;
    SplitContainer split;
    split.SetSize( 200, 100 ).SetParent( &form );
    auto handle = split.GetHandle( );
    bool changed = false;
    auto connection = split.Panel1( ).OnSize.connect( [&]( Control*, Message& )
    {
        if ( !changed )
        {
            changed = true;
            split.SetSplitterDistance( 70 );
        }
    } );
    split.SetSplitterDistance( 80 );
    bool repeated = changed && split.SplitterDistance( ) == 70 &&
        split.Panel1( ).Size( ).Width( ) == 70 && split.Panel2( ).Position( ).X( ) == 74;
    BOOST_TEST( repeated );
    connection.disconnect( );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool destroyed = !split.IsHandleCreated( ) && !split.Panel1( ).IsHandleCreated( ) &&
        !split.Panel2( ).IsHandleCreated( );
    BOOST_TEST( destroyed );
    handle = split.GetHandle( );
    bool recreated = split.Panel1( ).Size( ).Width( ) == 70 &&
        split.Panel2( ).Position( ).X( ) == 74 && ::GetParent( split.Panel1( ).GetHandle( ) ) == handle &&
        ::GetParent( split.Panel2( ).GetHandle( ) ) == handle;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelArrangesAndWrapsChildren )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    Button third;
    form.SetVisible( false );
    panel.SetSize( 100, 70 ).SetParent( &form );
    first.SetSize( 60, 10 ).SetParent( &panel );
    second.SetSize( 50, 20 ).SetParent( &panel );
    third.SetSize( 30, 15 ).SetParent( &panel );
    bool defaults = panel.Direction( ) == FlowDirection::LeftToRight && panel.WrapContents( ) &&
        !panel.IsHandleCreated( );
    BOOST_TEST( defaults );
    panel.GetHandle( );
    bool wrapped = first.Position( ).X( ) == 0 && first.Position( ).Y( ) == 0 &&
        second.Position( ).X( ) == 0 && second.Position( ).Y( ) == 10 &&
        third.Position( ).X( ) == 50 && third.Position( ).Y( ) == 10;
    BOOST_TEST( wrapped );
    panel.SetDirection( FlowDirection::RightToLeft );
    bool rightToLeft = first.Position( ).X( ) == 40 && first.Position( ).Y( ) == 0 &&
        second.Position( ).X( ) == 50 && second.Position( ).Y( ) == 10 &&
        third.Position( ).X( ) == 20 && third.Position( ).Y( ) == 10;
    BOOST_TEST( rightToLeft );
    panel.SetDirection( FlowDirection::TopDown );
    bool topDown = first.Position( ).X( ) == 0 && first.Position( ).Y( ) == 0 &&
        second.Position( ).X( ) == 0 && second.Position( ).Y( ) == 10 &&
        third.Position( ).X( ) == 0 && third.Position( ).Y( ) == 30;
    BOOST_TEST( topDown );
    panel.SetDirection( FlowDirection::BottomUp );
    bool bottomUp = first.Position( ).Y( ) == 60 && second.Position( ).Y( ) == 40 &&
        third.Position( ).Y( ) == 25;
    BOOST_TEST( bottomUp );
    panel.SetDirection( FlowDirection::LeftToRight );
    panel.SetWrapContents( false );
    bool noWrap = second.Position( ).X( ) == 60 && third.Position( ).X( ) == 110 &&
        third.Position( ).Y( ) == 0;
    BOOST_TEST( noWrap );
    BOOST_CHECK_THROW( panel.SetDirection( static_cast<FlowDirection>( 100 ) ), std::invalid_argument );
    bool unchanged = panel.Direction( ) == FlowDirection::LeftToRight && !panel.WrapContents( );
    BOOST_TEST( unchanged );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelRespondsToSizeVisibilityAndSuspension )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    Button third;
    panel.SetSize( 100, 80 ).SetParent( &form );
    first.SetSize( 40, 10 ).SetParent( &panel );
    second.SetSize( 40, 20 ).SetParent( &panel );
    third.SetSize( 40, 15 ).SetParent( &panel );
    panel.GetHandle( );
    second.SetVisible( false );
    bool hidden = third.Position( ).X( ) == 40 && third.Position( ).Y( ) == 0;
    BOOST_TEST( hidden );
    second.SetVisible( true );
    first.SetSize( 70, 10 );
    bool resized = second.Position( ).X( ) == 0 && second.Position( ).Y( ) == 10 &&
        third.Position( ).X( ) == 40 && third.Position( ).Y( ) == 10;
    BOOST_TEST( resized );
    panel.SuspendLayout( );
    first.SetSize( 20, 10 );
    bool suspended = second.Position( ).Y( ) == 10;
    BOOST_TEST( suspended );
    panel.ResumeLayout( );
    bool resumed = second.Position( ).X( ) == 20 && second.Position( ).Y( ) == 0 &&
        third.Position( ).X( ) == 60 && third.Position( ).Y( ) == 0;
    BOOST_TEST( resumed );
    BOOL moved = ::SetWindowPos( first.GetHandle( ), nullptr, 3, 4, 80, 10,
        SWP_NOZORDER | SWP_NOACTIVATE );
    bool nativeResize = moved && second.Position( ).X( ) == 0 && second.Position( ).Y( ) == 10;
    BOOST_TEST( nativeResize );
    panel.SetSize( 130, 80 );
    bool parentResize = second.Position( ).X( ) == 80 && second.Position( ).Y( ) == 0 &&
        third.Position( ).X( ) == 0 && third.Position( ).Y( ) == 20;
    BOOST_TEST( parentResize );
    second.SetParent( nullptr );
    bool removed = third.Position( ).X( ) == 80 && third.Position( ).Y( ) == 0;
    BOOST_TEST( removed );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelUsesMarginsAndPadding )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    panel.SetSize( 100, 70 ).SetParent( &form );
    panel.SetPadding( LayoutInsets{ 5, 6, 7, 8 } );
    first.SetSize( 40, 10 ).SetMargin( LayoutInsets{ 2, 3, 4, 5 } ).SetParent( &panel );
    second.SetSize( 30, 20 ).SetMargin( LayoutInsets{ 1, 2, 3, 4 } ).SetParent( &panel );
    panel.GetHandle( );
    bool forward = first.Position( ).X( ) == 7 && first.Position( ).Y( ) == 9 &&
        second.Position( ).X( ) == 52 && second.Position( ).Y( ) == 8;
    BOOST_TEST( forward );
    panel.SetDirection( FlowDirection::RightToLeft );
    bool reverse = first.Position( ).X( ) == 49 && first.Position( ).Y( ) == 9 &&
        second.Position( ).X( ) == 14 && second.Position( ).Y( ) == 8;
    BOOST_TEST( reverse );
    panel.SetDirection( FlowDirection::TopDown );
    bool vertical = first.Position( ).X( ) == 7 && first.Position( ).Y( ) == 9 &&
        second.Position( ).X( ) == 6 && second.Position( ).Y( ) == 26;
    BOOST_TEST( vertical );
    panel.SetDirection( FlowDirection::BottomUp );
    bool bottomUp = first.Position( ).Y( ) == 47 && second.Position( ).Y( ) == 20;
    BOOST_TEST( bottomUp );
    panel.SetDirection( FlowDirection::LeftToRight );
    panel.SuspendLayout( );
    first.SetMargin( LayoutInsets{ 20, 0, 0, 0 } );
    bool suspended = second.Position( ).Y( ) == 8;
    BOOST_TEST( suspended );
    panel.ResumeLayout( );
    bool wrapped = first.Position( ).X( ) == 25 && second.Position( ).X( ) == 6 &&
        second.Position( ).Y( ) == 18;
    BOOST_TEST( wrapped );
    BOOST_CHECK_THROW( first.SetMargin( LayoutInsets{ -1, 0, 0, 0 } ), std::invalid_argument );
    BOOST_CHECK_THROW( panel.SetPadding( LayoutInsets{ 0, 0, -1, 0 } ), std::invalid_argument );
    bool unchanged = first.Margin( ).left == 20 && panel.Padding( ).right == 7;
    BOOST_TEST( unchanged );
    first.SetVisible( false );
    bool hidden = second.Position( ).X( ) == 6 && second.Position( ).Y( ) == 8;
    BOOST_TEST( hidden );
    first.SetVisible( true );
    first.SetSize( 100, 10 );
    bool oversized = first.Position( ).X( ) == 25 && second.Position( ).X( ) == 6 &&
        second.Position( ).Y( ) == 18;
    BOOST_TEST( oversized );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelRepeatsLayoutAfterReentrantInsetChanges )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    panel.SetSize( 100, 50 ).SetParent( &form );
    first.SetSize( 20, 10 ).SetParent( &panel );
    second.SetSize( 20, 10 ).SetParent( &panel );
    panel.GetHandle( );
    bool changed = false;
    auto connection = first.OnMove.connect( [&]( Control*, Message& )
    {
        if ( !changed )
        {
            changed = true;
            panel.SetPadding( LayoutInsets{ 5, 0, 5, 0 } );
            first.SetMargin( LayoutInsets{ 4, 0, 0, 0 } );
        }
    } );
    panel.SetDirection( FlowDirection::RightToLeft );
    bool correct = changed && first.Position( ).X( ) == 75 && second.Position( ).X( ) == 51;
    BOOST_TEST( correct );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelResumesInterruptedLayout )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    panel.SetSize( 100, 50 ).SetParent( &form );
    first.SetSize( 20, 10 ).SetParent( &panel );
    second.SetSize( 20, 10 ).SetParent( &panel );
    panel.GetHandle( );
    bool interrupted = false;
    auto connection = first.OnMove.connect( [&]( Control*, Message& )
    {
        if ( !interrupted )
        {
            interrupted = true;
            panel.SuspendLayout( );
        }
    } );
    panel.SetDirection( FlowDirection::RightToLeft );
    bool partial = interrupted && first.Position( ).X( ) == 80 && second.Position( ).X( ) == 20;
    BOOST_TEST( partial );
    connection.disconnect( );
    panel.ResumeLayout( );
    bool finished = first.Position( ).X( ) == 80 && second.Position( ).X( ) == 60;
    BOOST_TEST( finished );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelRepeatsLayoutAfterReentrantResize )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    Button third;
    panel.SetSize( 100, 50 ).SetParent( &form );
    first.SetSize( 20, 10 ).SetParent( &panel );
    second.SetSize( 20, 10 ).SetParent( &panel );
    third.SetSize( 20, 10 ).SetParent( &panel );
    panel.GetHandle( );
    bool resized = false;
    auto connection = second.OnMove.connect( [&]( Control*, Message& )
    {
        if ( !resized )
        {
            resized = true;
            first.SetSize( 30, 10 );
        }
    } );
    panel.SetDirection( FlowDirection::RightToLeft );
    bool correct = resized && first.Position( ).X( ) == 70 && second.Position( ).X( ) == 50 &&
        third.Position( ).X( ) == 30;
    BOOST_TEST( correct );
}

BOOST_AUTO_TEST_CASE( FlowLayoutPanelHandlesOversizedAndVerticalChildren )
{
    Form form;
    FlowLayoutPanel panel;
    Button first;
    Button second;
    Button third;
    panel.SetSize( 50, 30 ).SetParent( &form );
    first.SetSize( 70, 20 ).SetParent( &panel );
    second.SetSize( 20, 15 ).SetParent( &panel );
    third.SetSize( 10, 20 ).SetParent( &panel );
    panel.GetHandle( );
    bool oversized = first.Position( ).X( ) == 0 && first.Position( ).Y( ) == 0 &&
        second.Position( ).X( ) == 0 && second.Position( ).Y( ) == 20 &&
        third.Position( ).X( ) == 20 && third.Position( ).Y( ) == 20;
    BOOST_TEST( oversized );
    panel.SetDirection( FlowDirection::BottomUp );
    bool vertical = first.Position( ).X( ) == 0 && first.Position( ).Y( ) == 10 &&
        second.Position( ).X( ) == 70 && second.Position( ).Y( ) == 15 &&
        third.Position( ).X( ) == 90 && third.Position( ).Y( ) == 10;
    BOOST_TEST( vertical );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelArrangesAndGrowsRows )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    Button third;
    Button fourth;
    Button fifth;
    bool defaults = table.ColumnCount( ) == 1 && table.RowCount( ) == 1 &&
        !table.IsHandleCreated( );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( table.SetColumnCount( 0 ), std::invalid_argument );
    BOOST_CHECK_THROW( table.SetRowCount( -1 ), std::invalid_argument );
    bool invalidUnchanged = table.ColumnCount( ) == 1 && table.RowCount( ) == 1;
    BOOST_TEST( invalidUnchanged );
    table.SetColumnCount( 2 );
    table.SetRowCount( 2 );
    table.SetSize( 101, 61 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    third.SetParent( &table );
    fourth.SetParent( &table );
    table.GetHandle( );
    bool grid = first.Position( ).X( ) == 0 && first.Position( ).Y( ) == 0 &&
        first.Size( ).Width( ) == 51 && first.Size( ).Height( ) == 31 &&
        second.Position( ).X( ) == 51 && second.Size( ).Width( ) == 50 &&
        third.Position( ).Y( ) == 31 && third.Size( ).Height( ) == 30 &&
        fourth.Position( ).X( ) == 51 && fourth.Position( ).Y( ) == 31;
    BOOST_TEST( grid );
    fifth.SetParent( &table );
    bool grown = first.Size( ).Height( ) == 21 && third.Position( ).Y( ) == 21 &&
        fifth.Position( ).Y( ) == 41 && fifth.Size( ).Height( ) == 20 && table.RowCount( ) == 2;
    BOOST_TEST( grown );
    second.SetVisible( false );
    bool hidden = third.Position( ).X( ) == 51 && third.Position( ).Y( ) == 0 &&
        fifth.Position( ).X( ) == 51 && fifth.Position( ).Y( ) == 31;
    BOOST_TEST( hidden );
    second.SetVisible( true );
    fourth.SetParent( nullptr );
    bool removed = fifth.Position( ).X( ) == 51 && fifth.Position( ).Y( ) == 31;
    BOOST_TEST( removed );
    table.SetSize( 3, 5 );
    bool tiny = first.Size( ).Width( ) == 2 && second.Size( ).Width( ) == 1 &&
        first.Size( ).Height( ) == 3 && third.Size( ).Height( ) == 2;
    BOOST_TEST( tiny );
    table.SetColumnCount( 10 );
    bool zeroWidth = first.Size( ).Width( ) == 1 && third.Size( ).Width( ) == 1 &&
        fifth.Position( ).X( ) == 3 && fifth.Size( ).Width( ) == 0;
    BOOST_TEST( zeroWidth );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelUsesFixedAndWeightedTracks )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    Button third;
    Button fourth;
    table.SetColumnCount( 3 );
    table.SetRowCount( 2 );
    table.SetColumnStyle( 0, TableSizeMode::Absolute, 20 );
    table.SetColumnStyle( 2, TableSizeMode::Weighted, 3 );
    table.SetRowStyle( 0, TableSizeMode::Absolute, 12 );
    auto fixedStyle = table.ColumnStyle( 0 );
    auto defaultStyle = table.ColumnStyle( 1 );
    auto weightedStyle = table.ColumnStyle( 2 );
    auto rowStyle = table.RowStyle( 0 );
    bool styles = fixedStyle.mode == TableSizeMode::Absolute && fixedStyle.value == 20 &&
        defaultStyle.mode == TableSizeMode::Weighted && defaultStyle.value == 1 &&
        weightedStyle.mode == TableSizeMode::Weighted && weightedStyle.value == 3 &&
        rowStyle.mode == TableSizeMode::Absolute && rowStyle.value == 12;
    BOOST_TEST( styles );
    table.SetSize( 101, 61 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    third.SetParent( &table );
    fourth.SetParent( &table );
    table.GetHandle( );
    bool sized = first.Size( ).Width( ) == 20 && first.Size( ).Height( ) == 12 &&
        second.Position( ).X( ) == 20 && second.Size( ).Width( ) == 21 &&
        third.Position( ).X( ) == 41 && third.Size( ).Width( ) == 60 &&
        fourth.Position( ).Y( ) == 12 && fourth.Size( ).Height( ) == 49;
    BOOST_TEST( sized );
    table.SetSize( 10, 5 );
    bool clipped = first.Size( ).Width( ) == 10 && first.Size( ).Height( ) == 5 &&
        second.Position( ).X( ) == 10 && second.Size( ).Width( ) == 0 &&
        fourth.Position( ).Y( ) == 5 && fourth.Size( ).Height( ) == 0;
    BOOST_TEST( clipped );
    table.SuspendLayout( );
    table.SetColumnStyle( 0, TableSizeMode::Weighted, 1 );
    table.SetColumnStyle( 2, TableSizeMode::Weighted, 1 );
    table.SetRowStyle( 0, TableSizeMode::Weighted, 1 );
    table.SetSize( 101, 61 );
    bool suspended = first.Size( ).Width( ) == 10;
    BOOST_TEST( suspended );
    table.ResumeLayout( );
    bool restored = first.Size( ).Width( ) == 34 && second.Size( ).Width( ) == 34 &&
        third.Size( ).Width( ) == 33 && first.Size( ).Height( ) == 31 &&
        fourth.Size( ).Height( ) == 30;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelValidatesAndDiscardsTrackStyles )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    table.SetColumnCount( 2 );
    table.SetRowCount( 2 );
    table.SetColumnStyle( 1, TableSizeMode::Absolute, 90 );
    table.SetRowStyle( 1, TableSizeMode::Absolute, 40 );
    BOOST_CHECK_THROW( table.SetColumnStyle( -1, TableSizeMode::Weighted, 1 ), std::out_of_range );
    BOOST_CHECK_THROW( table.SetRowStyle( 2, TableSizeMode::Absolute, 0 ), std::out_of_range );
    BOOST_CHECK_THROW( table.SetColumnStyle( 0, TableSizeMode::Weighted, 0 ), std::invalid_argument );
    BOOST_CHECK_THROW( table.SetRowStyle( 0, TableSizeMode::Absolute, -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( table.SetRowStyle( 0, static_cast<TableSizeMode>( 8 ), 1 ), std::invalid_argument );
    BOOST_CHECK_THROW( table.ColumnStyle( 2 ), std::out_of_range );
    BOOST_CHECK_THROW( table.RowStyle( -1 ), std::out_of_range );
    bool invalidUnchanged = table.ColumnStyle( 1 ).value == 90 && table.RowStyle( 1 ).value == 40;
    BOOST_TEST( invalidUnchanged );
    table.SetColumnCount( 1 );
    table.SetRowCount( 1 );
    table.SetColumnCount( 2 );
    table.SetRowCount( 2 );
    table.SetSize( 100, 50 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    table.GetHandle( );
    bool reset = first.Size( ).Width( ) == 50 && second.Size( ).Width( ) == 50 &&
        first.Size( ).Height( ) == 25 && table.ColumnStyle( 1 ).mode == TableSizeMode::Weighted &&
        table.RowStyle( 1 ).value == 1;
    BOOST_TEST( reset );
    table.SetColumnCount( ( std::numeric_limits<int>::max )( ) );
    table.SetColumnStyle( ( std::numeric_limits<int>::max )( ) - 1, TableSizeMode::Weighted,
        ( std::numeric_limits<int>::max )( ) );
    bool sparse = first.Size( ).Width( ) == 1 && second.Size( ).Width( ) == 1;
    BOOST_TEST( sparse );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelFixedTracksAndAutomaticRows )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    Button third;
    Button fourth;
    Button fifth;
    table.SetColumnCount( 2 );
    table.SetColumnStyle( 0, TableSizeMode::Absolute, 30 );
    table.SetColumnStyle( 1, TableSizeMode::Absolute, 20 );
    table.SetRowStyle( 0, TableSizeMode::Absolute, 10 );
    table.SetSize( 100, 50 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    third.SetParent( &table );
    fourth.SetParent( &table );
    fifth.SetParent( &table );
    table.GetHandle( );
    bool fixed = first.Size( ).Width( ) == 30 && second.Position( ).X( ) == 30 &&
        second.Size( ).Width( ) == 20 && third.Position( ).Y( ) == 10 &&
        third.Size( ).Height( ) == 20 && fifth.Position( ).Y( ) == 30 &&
        fifth.Size( ).Height( ) == 20;
    BOOST_TEST( fixed );
    table.SetSize( 35, 50 );
    bool clipped = first.Size( ).Width( ) == 30 && second.Position( ).X( ) == 30 &&
        second.Size( ).Width( ) == 5;
    BOOST_TEST( clipped );
    table.SetColumnStyle( 0, TableSizeMode::Absolute, 0 );
    bool zeroFixed = first.Size( ).Width( ) == 0 && second.Position( ).X( ) == 0 &&
        second.Size( ).Width( ) == 20;
    BOOST_TEST( zeroFixed );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelUsesMarginsAndPadding )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    table.SetColumnCount( 2 );
    table.SetSize( 100, 50 ).SetParent( &form );
    table.SetPadding( LayoutInsets{ 5, 4, 7, 6 } );
    first.SetMargin( LayoutInsets{ 2, 3, 4, 5 } ).SetParent( &table );
    second.SetParent( &table );
    table.GetHandle( );
    bool inset = first.Position( ).X( ) == 7 && first.Position( ).Y( ) == 7 &&
        first.Size( ).Width( ) == 38 && first.Size( ).Height( ) == 32 &&
        second.Position( ).X( ) == 49 && second.Size( ).Width( ) == 44;
    BOOST_TEST( inset );
    table.SetColumnStyle( 0, TableSizeMode::Absolute, 20 );
    table.SetColumnStyle( 1, TableSizeMode::Weighted, 3 );
    table.SetSize( 110, 50 );
    bool styled = first.Position( ).X( ) == 7 && first.Size( ).Width( ) == 14 &&
        second.Position( ).X( ) == 25 && second.Size( ).Width( ) == 78;
    BOOST_TEST( styled );
    table.SetColumnStyle( 0, TableSizeMode::Weighted, 1 );
    table.SetSize( 100, 50 );
    table.SetColumnStyle( 1, TableSizeMode::Weighted, 1 );
    first.SetMargin( LayoutInsets{ 1000, 1000, 1000, 1000 } );
    bool clipped = first.Position( ).X( ) == 49 && first.Position( ).Y( ) == 44 &&
        first.Size( ).Width( ) == 0 && first.Size( ).Height( ) == 0;
    BOOST_TEST( clipped );
    table.SetPadding( LayoutInsets{ ( std::numeric_limits<int>::max )( ), 0,
        ( std::numeric_limits<int>::max )( ), 0 } );
    bool exhausted = first.Position( ).X( ) == 100 && first.Size( ).Width( ) == 0 &&
        second.Position( ).X( ) == 100 && second.Size( ).Width( ) == 0;
    BOOST_TEST( exhausted );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelRepeatsLayoutAfterReentrantInsetChanges )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    table.SetColumnCount( 2 );
    table.SetSize( 100, 40 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    table.GetHandle( );
    bool changed = false;
    auto connection = first.OnMove.connect( [&]( Control*, Message& )
    {
        if ( !changed )
        {
            changed = true;
            table.SetPadding( LayoutInsets{ 10, 0, 10, 0 } );
            first.SetMargin( LayoutInsets{ 2, 0, 0, 0 } );
        }
    } );
    table.SetPadding( LayoutInsets{ 5, 0, 5, 0 } );
    bool correct = changed && first.Position( ).X( ) == 12 && first.Size( ).Width( ) == 38 &&
        second.Position( ).X( ) == 50 && second.Size( ).Width( ) == 40;
    BOOST_TEST( correct );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelSuspendsAndResumesLayout )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    table.SetSize( 100, 50 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    table.GetHandle( );
    table.SuspendLayout( );
    table.SetColumnCount( 2 );
    table.SetRowCount( 2 );
    bool pending = first.Size( ).Width( ) == 100 && second.Position( ).Y( ) == 25;
    BOOST_TEST( pending );
    table.ResumeLayout( );
    bool resumed = first.Size( ).Width( ) == 50 && first.Size( ).Height( ) == 25 &&
        second.Position( ).X( ) == 50 && second.Position( ).Y( ) == 0;
    BOOST_TEST( resumed );
    table.SetColumnCount( 200 );
    bool narrowCells = first.Size( ).Width( ) == 1 && second.Size( ).Width( ) == 1;
    BOOST_TEST( narrowCells );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelHandlesReentrantRemoval )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    Button third;
    table.SetSize( 100, 40 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    third.SetParent( &table );
    table.GetHandle( );
    bool removed = false;
    auto connection = first.OnSize.connect( [&]( Control*, Message& )
    {
        if ( !removed )
        {
            removed = true;
            second.SetParent( nullptr );
        }
    } );
    table.SetColumnCount( 2 );
    bool arranged = removed && second.Parent( ) == nullptr && table.Controls( ).Count( ) == 2 &&
        first.Size( ).Width( ) == 50 && first.Size( ).Height( ) == 40 &&
        third.Position( ).X( ) == 50 && third.Size( ).Height( ) == 40;
    BOOST_TEST( arranged );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelReappliesReentrantStyleChange )
{
    Form form;
    TableLayoutPanel table;
    Button first;
    Button second;
    table.SetColumnCount( 2 );
    table.SetSize( 100, 40 ).SetParent( &form );
    first.SetParent( &table );
    second.SetParent( &table );
    table.GetHandle( );
    bool changed = false;
    auto connection = first.OnSize.connect( [&]( Control*, Message& )
    {
        if ( !changed )
        {
            changed = true;
            table.SetColumnStyle( 0, TableSizeMode::Absolute, 30 );
        }
    } );
    table.SetSize( 120, 40 );
    bool applied = changed && first.Size( ).Width( ) == 30 &&
        second.Position( ).X( ) == 30 && second.Size( ).Width( ) == 90;
    BOOST_TEST( applied );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelHostsMonthCalendar )
{
    Form form;
    TableLayoutPanel table;
    MonthCalendar calendar;
    table.SetSize( 50, 50 ).SetParent( &form );
    calendar.SetParent( &table );
    auto handle = table.GetHandle( );
    bool hosted = ::GetParent( calendar.GetHandle( ) ) == handle;
    BOOST_TEST( hosted );
}

BOOST_AUTO_TEST_CASE( TableLayoutPanelHandlesChildSizeConstraints )
{
    Form form;
    TableLayoutPanel table;
    Button constrained;
    Button other;
    table.SetColumnCount( 2 );
    table.SetSize( 100, 40 ).SetParent( &form );
    constrained.SetParent( &table );
    other.SetParent( &table );
    table.GetHandle( );
    int notifications = 0;
    bool adjusting = false;
    bool interrupted = false;
    auto connection = constrained.OnSize.connect( [&]( Control*, Message& )
    {
        ++notifications;
        if ( notifications > 8 && !interrupted )
        {
            interrupted = true;
            table.SuspendLayout( );
        }
        if ( !adjusting && constrained.Size( ).Width( ) < 40 )
        {
            adjusting = true;
            constrained.SetSize( 40, constrained.Size( ).Height( ) );
            adjusting = false;
        }
    } );
    table.SetSize( 20, 40 );
    bool stable = !interrupted && notifications > 0 && notifications <= 8 &&
        constrained.Size( ).Width( ) == 40 && other.Position( ).X( ) == 10 &&
        other.Size( ).Width( ) == 10;
    BOOST_TEST( stable );
    connection.disconnect( );
    if ( interrupted )
    {
        table.ResumeLayout( false );
    }
}

BOOST_AUTO_TEST_CASE( TabControlManagesPagesAndSelection )
{
    Form form;
    TabControl tabs;
    Button button;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    button.SetParent( &first );
    bool cached = tabs.PageCount( ) == 2 && tabs.SelectedIndex( ) == 0 &&
        tabs.PageText( 1 ) == L"Second" && first.Visible( ) && !second.Visible( ) && changes == 1;
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( tabs.SetSelectedIndex( 2 ), std::out_of_range );
    BOOST_CHECK_THROW( tabs.PageAt( -1 ), std::out_of_range );
    WideString invalid( L"a\0b", 3 );
    BOOST_CHECK_THROW( tabs.AddPage( invalid ), std::invalid_argument );
    BOOST_CHECK_THROW( tabs.SetPageText( 0, invalid ), std::invalid_argument );
    tabs.SetPageText( 0, L"Updated" );
    auto handle = tabs.GetHandle( );
    auto parent = form.GetHandle( );
    wchar_t caption[32]{ };
    TCITEMW item{ };
    item.mask = TCIF_TEXT;
    item.pszText = caption;
    item.cchTextMax = 32;
    bool captionRestored = ::SendMessageW( handle, TCM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &item ) ) && std::wstring( caption ) == L"Updated";
    BOOST_TEST( captionRestored );
    tabs.SetPageText( 0, L"Renamed" );
    bool captionUpdated = ::SendMessageW( handle, TCM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &item ) ) && std::wstring( caption ) == L"Renamed" &&
        tabs.PageText( 0 ) == L"Renamed";
    BOOST_TEST( captionUpdated );
    RECT display{ };
    BOOST_REQUIRE( ::GetClientRect( handle, &display ) != FALSE );
    ::SendMessageW( handle, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>( &display ) );
    bool native = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 2 &&
        ::GetParent( first.GetHandle( ) ) == handle && ::GetParent( button.GetHandle( ) ) == first.GetHandle( ) &&
        first.Position( ).X( ) == display.left && first.Position( ).Y( ) == display.top &&
        first.Size( ).Width( ) == display.right - display.left &&
        first.Size( ).Height( ) == display.bottom - display.top;
    BOOST_TEST( native );
    tabs.SetSelectedIndex( 1 );
    bool selected = tabs.SelectedIndex( ) == 1 && !first.Visible( ) && second.Visible( ) &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 1 && changes == 2;
    BOOST_TEST( selected );
    ::SendMessageW( handle, TCM_SETCURSEL, 0, 0 );
    NMHDR notification{ handle, 0, TCN_SELCHANGE };
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool notified = tabs.SelectedIndex( ) == 0 && first.Visible( ) && !second.Visible( ) && changes == 3;
    BOOST_TEST( notified );
    tabs.SetSize( 400, 240 );
    BOOST_REQUIRE( ::GetClientRect( handle, &display ) != FALSE );
    ::SendMessageW( handle, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>( &display ) );
    bool resized = first.Size( ).Width( ) == display.right - display.left &&
        first.Size( ).Height( ) == display.bottom - display.top;
    BOOST_TEST( resized );
    tabs.RemovePage( 0 );
    bool removed = tabs.PageCount( ) == 1 && tabs.SelectedIndex( ) == 0 &&
        tabs.PageText( 0 ) == L"Second" && second.Visible( ) && button.Parent( ) == nullptr &&
        changes == 4;
    BOOST_TEST( removed );
    tabs.SetSelectedIndex( -1 );
    bool cleared = tabs.SelectedIndex( ) == -1 && !second.Visible( ) && changes == 5;
    BOOST_TEST( cleared );
    tabs.RemovePage( 0 );
    bool empty = tabs.PageCount( ) == 0 && tabs.SelectedIndex( ) == -1 && changes == 5;
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( TabControlInsertsPagesAndPreservesSelection )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    auto& first = tabs.InsertPage( 0, L"First" );
    auto& before = tabs.InsertPage( 0, L"Before" );
    auto& after = tabs.InsertPage( 2, L"After" );
    bool cached = !tabs.IsHandleCreated( ) && tabs.PageCount( ) == 3 &&
        tabs.SelectedIndex( ) == 1 && &tabs.PageAt( 1 ) == &first && first.Visible( ) &&
        !before.Visible( ) && !after.Visible( ) && changes == 2;
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( tabs.InsertPage( -1, L"Invalid" ), std::out_of_range );
    BOOST_CHECK_THROW( tabs.InsertPage( 4, L"Invalid" ), std::out_of_range );
    WideString invalid( L"a\0b", 3 );
    BOOST_CHECK_THROW( tabs.InsertPage( 1, invalid ), std::invalid_argument );
    bool unchanged = tabs.PageCount( ) == 3 && tabs.SelectedIndex( ) == 1 && changes == 2;
    BOOST_TEST( unchanged );
    auto handle = tabs.GetHandle( );
    auto& middle = tabs.InsertPage( 1, L"Middle" );
    wchar_t caption[32]{ };
    TCITEMW item{ };
    item.mask = TCIF_TEXT;
    item.pszText = caption;
    item.cchTextMax = 32;
    bool native = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 4 &&
        ::SendMessageW( handle, TCM_GETITEMW, 1, reinterpret_cast<LPARAM>( &item ) ) &&
        std::wstring( caption ) == L"Middle" && ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 2 &&
        tabs.SelectedIndex( ) == 2 && &tabs.PageAt( 2 ) == &first && first.Visible( ) &&
        !middle.Visible( ) && ::GetParent( middle.GetHandle( ) ) == handle && changes == 3;
    BOOST_TEST( native );
    tabs.SetSelectedIndex( -1 );
    auto& unselected = tabs.InsertPage( 0, L"Unselected" );
    bool cleared = tabs.SelectedIndex( ) == -1 && !unselected.Visible( ) && !first.Visible( ) &&
        static_cast<int>( ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) ) == -1 && changes == 4;
    BOOST_TEST( cleared );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    handle = tabs.GetHandle( );
    bool restored = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 5 &&
        static_cast<int>( ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) ) == -1 &&
        tabs.PageText( 0 ) == L"Unselected" && tabs.PageText( 2 ) == L"Middle";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( TabControlSelectsOwnedPagesByIdentity )
{
    Form form;
    TabControl tabs;
    TabControl other;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    auto& foreign = other.AddPage( L"Foreign" );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    const TabControl& constTabs = tabs;
    bool initial = tabs.SelectedPage( ) == &first && constTabs.SelectedPage( ) == &first &&
        tabs.IndexOfPage( &second ) == 1 && tabs.IndexOfPage( &foreign ) == -1 &&
        tabs.IndexOfPage( nullptr ) == -1 && !tabs.IsHandleCreated( );
    BOOST_TEST( initial );
    BOOST_CHECK_THROW( tabs.SetSelectedPage( &foreign ), std::invalid_argument );
    bool unchanged = tabs.SelectedPage( ) == &first && changes == 0;
    BOOST_TEST( unchanged );
    tabs.SetSelectedPage( &second );
    tabs.SetSelectedPage( &second );
    auto handle = tabs.GetHandle( );
    bool selected = tabs.SelectedPage( ) == &second && tabs.SelectedIndex( ) == 1 &&
        !first.Visible( ) && second.Visible( ) && changes == 1 &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 1;
    BOOST_TEST( selected );
    tabs.InsertPage( 0, L"Before" );
    bool shifted = tabs.IndexOfPage( &second ) == 2 && tabs.SelectedPage( ) == &second &&
        changes == 2;
    BOOST_TEST( shifted );
    tabs.SetSelectedPage( nullptr );
    bool cleared = tabs.SelectedPage( ) == nullptr && constTabs.SelectedPage( ) == nullptr &&
        tabs.SelectedIndex( ) == -1 && !second.Visible( ) && changes == 3 &&
        static_cast<int>( ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) ) == -1;
    BOOST_TEST( cleared );
    tabs.SetSelectedPage( &second );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    handle = tabs.GetHandle( );
    tabs.SetVisible( true );
    bool identityRestored = tabs.SelectedPage( ) == &second && tabs.SelectedIndex( ) == 2;
    bool visibilityRestored = second.Visible( );
    bool countRestored = changes == 4;
    bool nativeRestored = ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 2;
    BOOST_TEST( identityRestored );
    BOOST_TEST( visibilityRestored );
    BOOST_TEST( countRestored );
    BOOST_TEST( nativeRestored );
}

BOOST_AUTO_TEST_CASE( TabControlPageSelectionAllowsReentrantRemoval )
{
    TabControl tabs;
    tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* sender )
    {
        ++changes;
        if ( changes == 1 ) sender->RemovePage( sender->SelectedIndex( ) );
    } );
    tabs.SetSelectedPage( &second );
    bool retained = tabs.PageCount( ) == 1 && tabs.SelectedPage( ) == &tabs.PageAt( 0 ) &&
        tabs.PageText( 0 ) == L"First" && changes == 2;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( TabControlInsertionDetectsRemovalFromSelectionHandler )
{
    TabControl tabs;
    auto& original = tabs.AddPage( L"Original" );
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* sender )
    {
        if ( sender->PageCount( ) == 2 )
        {
            sender->RemovePage( 0 );
        }
    } );
    BOOST_CHECK_THROW( tabs.InsertPage( 0, L"Removed" ), std::logic_error );
    bool intact = tabs.PageCount( ) == 1 && tabs.SelectedIndex( ) == 0 &&
        &tabs.PageAt( 0 ) == &original && original.Visible( );
    BOOST_TEST( intact );
}

BOOST_AUTO_TEST_CASE( PageControlClosesPagesAndRespectsCancellation )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    pages.AddPage( L"Second" );
    pages.SetSelectedIndex( 1 );
    int closingCount = 0;
    int closedCount = 0;
    int closedIndex = -1;
    bool cancel = true;
    pages.OnPageClosing.connect( [&]( PageControl*, int index, bool& canceled )
    {
        ++closingCount;
        canceled = cancel && index == 1;
    } );
    pages.OnPageClosed.connect( [&]( PageControl*, int index )
    {
        ++closedCount;
        closedIndex = index;
    } );
    bool canceled = !pages.ClosePage( 1 ) && pages.PageCount( ) == 2 &&
        pages.SelectedIndex( ) == 1 && closingCount == 1 && closedCount == 0;
    BOOST_TEST( canceled );
    BOOST_CHECK_THROW( pages.ClosePage( 2 ), std::out_of_range );
    cancel = false;
    bool closed = pages.ClosePage( 1 ) && pages.PageCount( ) == 1 &&
        pages.SelectedIndex( ) == 0 && closingCount == 2 && closedCount == 1 && closedIndex == 1;
    BOOST_TEST( closed );
    pages.RemovePage( 0 );
    bool directRemoval = closedCount == 1 && closingCount == 2;
    BOOST_TEST( directRemoval );
}

BOOST_AUTO_TEST_CASE( PageControlHonorsPageClosePermissions )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"Fixed" );
    pages.AddPage( L"Closable" );
    int closing = 0;
    int closed = 0;
    pages.OnPageClosing.connect( [&]( PageControl*, int, bool& ) { ++closing; } );
    pages.OnPageClosed.connect( [&]( PageControl*, int ) { ++closed; } );
    bool defaults = pages.PageClosable( 0 ) && pages.PageClosable( 1 );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( pages.PageClosable( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( pages.SetPageClosable( 2, false ), std::out_of_range );
    pages.SetPageClosable( 0, false );
    pages.InsertPage( 0, L"Inserted" );
    auto handle = pages.GetHandle( );
    bool blocked = !pages.PageClosable( 1 ) && !pages.ClosePage( 1 ) &&
        pages.PageCount( ) == 3 && closing == 0 && closed == 0;
    BOOST_TEST( blocked );
    RECT item{ };
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 1, reinterpret_cast<LPARAM>( &item ) ) );
    auto point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool middleBlocked = pages.PageCount( ) == 3 && closing == 0 && closed == 0 &&
        ::GetCapture( ) != handle;
    BOOST_TEST( middleBlocked );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    pages.GetHandle( );
    bool restored = !pages.PageClosable( 1 ) && pages.PageClosable( 2 );
    BOOST_TEST( restored );
    pages.SetPageClosable( 1, true );
    bool closedAfterEnabling = pages.ClosePage( 1 ) && pages.PageCount( ) == 2 &&
        closing == 1 && closed == 1;
    BOOST_TEST( closedAfterEnabling );
    pages.SetPageClosable( 0, false );
    pages.RemovePage( 0 );
    bool directRemoval = pages.PageCount( ) == 1 && closing == 1 && closed == 1;
    BOOST_TEST( directRemoval );
}

BOOST_AUTO_TEST_CASE( PageControlCancelsMiddleClickWhenPageBecomesNonclosable )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    pages.AddPage( L"Second" );
    auto handle = pages.GetHandle( );
    RECT item{ };
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>( &item ) ) );
    auto point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    int closing = 0;
    pages.OnPageClosing.connect( [&]( PageControl*, int, bool& ) { ++closing; } );
    pages.SetPageClosable( 0, false );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    bool notCaptured = ::GetCapture( ) != handle;
    BOOST_TEST( notCaptured );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    pages.SetPageClosable( 0, true );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    BOOST_REQUIRE( ::GetCapture( ) == handle );
    pages.SetPageClosable( 1, false );
    bool otherPageUnaffected = ::GetCapture( ) == handle;
    BOOST_TEST( otherPageUnaffected );
    pages.InsertPage( 0, L"New" );
    pages.SetPageClosable( 1, false );
    bool released = ::GetCapture( ) != handle;
    BOOST_TEST( released );
    pages.SetPageClosable( 1, true );
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 1, reinterpret_cast<LPARAM>( &item ) ) );
    point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool notClosed = pages.PageCount( ) == 3 && pages.PageText( 1 ) == L"First" && closing == 0;
    BOOST_TEST( notClosed );
}

BOOST_AUTO_TEST_CASE( PageControlRechecksPermissionDuringMouseCapture )
{
    Form form;
    Button previousCapture;
    PageControl pages;
    previousCapture.SetParent( &form );
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    auto handle = pages.GetHandle( );
    auto other = previousCapture.GetHandle( );
    RECT item{ };
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>( &item ) ) );
    auto point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    ReentrantPageCapture state{ &pages };
    BOOST_REQUIRE( ::SetWindowSubclass( other, DisablePageOnCaptureLoss, 1,
        reinterpret_cast<DWORD_PTR>( &state ) ) != FALSE );
    ::SetCapture( other );
    BOOST_REQUIRE( ::GetCapture( ) == other );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    bool canceled = state.called && ::GetCapture( ) != handle && pages.PageCount( ) == 2 &&
        pages.PageText( 1 ) == L"First" && !pages.PageClosable( 1 );
    BOOST_TEST( canceled );
    pages.SetPageClosable( 1, true );
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 1, reinterpret_cast<LPARAM>( &item ) ) );
    point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool retained = pages.PageCount( ) == 2 && pages.PageText( 1 ) == L"First";
    BOOST_TEST( retained );
    BOOST_REQUIRE( ::RemoveWindowSubclass( other, DisablePageOnCaptureLoss, 1 ) != FALSE );
}

BOOST_AUTO_TEST_CASE( PageControlRechecksClosePermissionAfterClosingHandler )
{
    PageControl pages;
    pages.AddPage( L"First" );
    pages.AddPage( L"Target" );
    int closed = 0;
    pages.OnPageClosed.connect( [&]( PageControl*, int ) { ++closed; } );
    auto connection = pages.OnPageClosing.connect( [&]( PageControl* sender, int index, bool& )
    {
        sender->SetPageClosable( index, false );
        sender->InsertPage( 0, L"Inserted" );
    } );
    bool blocked = !pages.ClosePage( 1 ) && pages.PageCount( ) == 3 &&
        pages.PageText( 2 ) == L"Target" && !pages.PageClosable( 2 ) && closed == 0;
    BOOST_TEST( blocked );
    connection.disconnect( );
    pages.SetPageClosable( 2, true );
    bool closedAfterEnabling = pages.ClosePage( 2 ) && pages.PageCount( ) == 2 && closed == 1;
    BOOST_TEST( closedAfterEnabling );
}

BOOST_AUTO_TEST_CASE( PageControlHandlesReentrantCollectionChanges )
{
    PageControl pages;
    pages.AddPage( L"First" );
    pages.AddPage( L"Target" );
    int closedIndex = -1;
    pages.OnPageClosed.connect( [&]( PageControl*, int index ) { closedIndex = index; } );
    auto connection = pages.OnPageClosing.connect( [&]( PageControl* sender, int index, bool& )
    {
        BOOST_CHECK_THROW( sender->ClosePage( index ), std::logic_error );
        sender->InsertPage( 0, L"Inserted" );
    } );
    bool closedShifted = pages.ClosePage( 1 ) && pages.PageCount( ) == 2 &&
        pages.PageText( 0 ) == L"Inserted" && pages.PageText( 1 ) == L"First" && closedIndex == 2;
    BOOST_TEST( closedShifted );
    connection.disconnect( );
    auto replacement = pages.OnPageClosing.connect( [&]( PageControl* sender, int index, bool& )
    {
        sender->RemovePage( index );
        sender->InsertPage( index, L"Replacement" );
    } );
    bool notReplacement = !pages.ClosePage( 0 ) && pages.PageCount( ) == 2 &&
        pages.PageText( 0 ) == L"Replacement" && closedIndex == 2;
    BOOST_TEST( notReplacement );
    replacement.disconnect( );
    auto throwing = pages.OnPageClosing.connect( []( PageControl*, int, bool& )
    {
        throw std::runtime_error( "Closing failed" );
    } );
    BOOST_CHECK_THROW( pages.ClosePage( 0 ), std::runtime_error );
    throwing.disconnect( );
    bool retry = pages.ClosePage( 0 ) && pages.PageCount( ) == 1 && pages.PageText( 0 ) == L"First";
    BOOST_TEST( retry );
}

BOOST_AUTO_TEST_CASE( PageControlMiddleClickUsesNativeTabHitTest )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    pages.AddPage( L"Second" );
    auto handle = pages.GetHandle( );
    RECT item{ };
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 1, reinterpret_cast<LPARAM>( &item ) ) );
    auto point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    pages.SetCloseOnMiddleClick( false );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool disabled = pages.PageCount( ) == 2 && !pages.CloseOnMiddleClick( ) && ::GetCapture( ) != handle;
    BOOST_TEST( disabled );
    pages.SetCloseOnMiddleClick( true );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool noPress = pages.PageCount( ) == 2;
    BOOST_TEST( noPress );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    bool captured = ::GetCapture( ) == handle;
    BOOST_REQUIRE( captured );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, MAKELPARAM( -1, -1 ) );
    bool outside = pages.PageCount( ) == 2 && ::GetCapture( ) != handle;
    BOOST_TEST( outside );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    BOOST_REQUIRE( ::GetCapture( ) == handle );
    pages.SetCloseOnMiddleClick( false );
    bool canceled = ::GetCapture( ) != handle;
    BOOST_TEST( canceled );
    pages.SetCloseOnMiddleClick( true );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    BOOST_REQUIRE( ::GetCapture( ) == handle );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool closed = pages.PageCount( ) == 1 && pages.PageText( 0 ) == L"First" &&
        ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 1 && ::GetCapture( ) != handle;
    BOOST_TEST( closed );
}

BOOST_AUTO_TEST_CASE( PageControlPressedPageRemovalReleasesCapture )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    pages.AddPage( L"Second" );
    auto handle = pages.GetHandle( );
    RECT item{ };
    BOOST_REQUIRE( ::SendMessageW( handle, TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>( &item ) ) );
    auto point = MAKELPARAM( ( item.left + item.right ) / 2, ( item.top + item.bottom ) / 2 );
    ::SendMessageW( handle, WM_MBUTTONDOWN, MK_MBUTTON, point );
    BOOST_REQUIRE( ::GetCapture( ) == handle );
    pages.RemovePage( 0 );
    pages.InsertPage( 0, L"Replacement" );
    ::SendMessageW( handle, WM_MBUTTONUP, 0, point );
    bool retained = ::GetCapture( ) != handle && pages.PageCount( ) == 2 &&
        pages.PageText( 0 ) == L"Replacement";
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( PageControlClosesAfterHandleDestruction )
{
    Form form;
    PageControl pages;
    pages.SetSize( 300, 180 ).SetParent( &form );
    pages.AddPage( L"First" );
    pages.AddPage( L"Second" );
    auto handle = pages.GetHandle( );
    bool destroyed = false;
    pages.OnPageClosing.connect( [&]( PageControl*, int, bool& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    bool closed = pages.ClosePage( 0 );
    bool offline = destroyed && closed && !pages.IsHandleCreated( ) && pages.PageCount( ) == 1 &&
        pages.SelectedIndex( ) == 0 && pages.PageText( 0 ) == L"Second";
    BOOST_TEST( offline );
    handle = pages.GetHandle( );
    pages.SetVisible( true );
    bool restored = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 1 &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 0 && pages.PageAt( 0 ).Visible( );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( TabControlRestoresPagesAfterNativeDestruction )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    tabs.SetSelectedIndex( 1 );
    auto handle = tabs.GetHandle( );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool preserved = destroyed && !tabs.IsHandleCreated( ) && tabs.PageCount( ) == 2 &&
        tabs.SelectedIndex( ) == 1 && !first.IsHandleCreated( ) && !second.IsHandleCreated( );
    BOOST_TEST( preserved );
    handle = tabs.GetHandle( );
    tabs.SetVisible( true );
    bool restored = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 2 &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 1 && !first.Visible( ) && second.Visible( );
    BOOST_TEST( restored );
    tabs.SetSelectedIndex( -1 );
    auto& third = tabs.AddPage( L"Third" );
    bool remainsUnselected = tabs.SelectedIndex( ) == -1 && !third.Visible( ) &&
        static_cast<int>( ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) ) == -1;
    BOOST_TEST( remainsUnselected );
    tabs.SetSelectedIndex( 2 );
    tabs.RemovePage( 0 );
    bool shifted = tabs.SelectedIndex( ) == 1 && &tabs.PageAt( 1 ) == &third && third.Visible( );
    BOOST_TEST( shifted );
}

BOOST_AUTO_TEST_CASE( TabControlFailedInitializationCanBeRetried )
{
    Form form;
    TabControl tabs;
    tabs.SetParent( &form );
    tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    tabs.SetSelectedIndex( 1 );
    auto connection = tabs.OnHandleCreated.connect( [&]( Control* )
    {
        throw std::runtime_error( "Test tab initialization failure" );
    } );
    BOOST_CHECK_THROW( tabs.GetHandle( ), std::runtime_error );
    bool preserved = !tabs.IsHandleCreated( ) && tabs.PageCount( ) == 2 &&
        tabs.SelectedIndex( ) == 1 && !second.IsHandleCreated( );
    BOOST_TEST( preserved );
    connection.disconnect( );
    auto handle = tabs.GetHandle( );
    bool retried = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 2 &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 1 && second.IsHandleCreated( );
    BOOST_TEST( retried );
}

BOOST_AUTO_TEST_CASE( TabControlCanRetryWhenPageDestroysHandleDuringInitialization )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    tabs.SetSelectedIndex( 1 );
    bool destroyed = false;
    auto connection = first.OnHandleCreated.connect( [&]( Control* )
    {
        destroyed = ::DestroyWindow( tabs.GetHandle( ) ) != FALSE;
    } );
    BOOST_CHECK_THROW( tabs.GetHandle( ), std::runtime_error );
    bool preserved = destroyed && !tabs.IsHandleCreated( ) && !first.IsHandleCreated( ) &&
        !second.IsHandleCreated( ) && tabs.SelectedPage( ) == &second;
    BOOST_TEST( preserved );
    connection.disconnect( );
    auto handle = tabs.GetHandle( );
    tabs.SetVisible( true );
    bool retried = ::SendMessageW( handle, TCM_GETITEMCOUNT, 0, 0 ) == 2 &&
        ::SendMessageW( handle, TCM_GETCURSEL, 0, 0 ) == 1 && second.IsHandleCreated( ) &&
        !first.Visible( ) && second.Visible( );
    BOOST_TEST( retried );
}

BOOST_AUTO_TEST_CASE( TabControlKeyboardChangesSelection )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    auto handle = tabs.GetHandle( );
    ::SendMessageW( handle, WM_KEYDOWN, VK_RIGHT, 0 );
    ::SendMessageW( handle, WM_KEYUP, VK_RIGHT, 0 );
    bool changed = tabs.SelectedIndex( ) == 1 && changes == 1 &&
        !first.Visible( ) && second.Visible( );
    BOOST_TEST( changed );
}

BOOST_AUTO_TEST_CASE( TabControlDoesNotResizePagesWhenBoundsAreUnchanged )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    tabs.AddPage( L"Second" );
    tabs.GetHandle( );
    int positionMessages = 0;
    first.OnWindowPosChanging.connect( [&]( Control*, Message& ) { ++positionMessages; } );
    tabs.SetPageText( 0, L"Another caption" );
    bool unchanged = positionMessages == 0;
    BOOST_TEST( unchanged );
    tabs.SetSize( 400, 220 );
    bool resizedOnce = positionMessages == 1;
    BOOST_TEST( resizedOnce );
}

BOOST_AUTO_TEST_CASE( TabControlSkipsUnchangedNativeCaptions )
{
    Form form;
    TabControl tabs;
    tabs.SetParent( &form );
    tabs.AddPage( L"First" );
    auto handle = tabs.GetHandle( );
    int updates = 0;
    BOOST_REQUIRE( ::SetWindowSubclass( handle, CountTabCaptionUpdates, 1,
        reinterpret_cast<DWORD_PTR>( &updates ) ) != FALSE );
    tabs.SetPageText( 0, L"First" );
    bool unchanged = updates == 0 && tabs.PageText( 0 ) == L"First";
    BOOST_TEST( unchanged );
    tabs.SetPageText( 0, L"Changed" );
    wchar_t text[32]{ };
    TCITEMW item{ };
    item.mask = TCIF_TEXT;
    item.pszText = text;
    item.cchTextMax = 32;
    bool nativeChanged = updates == 1 && tabs.PageText( 0 ) == L"Changed" &&
        ::SendMessageW( handle, TCM_GETITEMW, 0, reinterpret_cast<LPARAM>( &item ) ) &&
        std::wstring( text ) == L"Changed";
    BOOST_TEST( nativeChanged );
    BOOST_CHECK_THROW( tabs.SetPageText( -1, L"Changed" ), std::out_of_range );
    BOOST_REQUIRE( ::RemoveWindowSubclass( handle, CountTabCaptionUpdates, 1 ) != FALSE );
}

BOOST_AUTO_TEST_CASE( TabControlLayoutStopsNativeMovesAfterHandleDestruction )
{
    Form form;
    TabControl tabs;
    tabs.SetSize( 300, 180 ).SetParent( &form );
    auto& first = tabs.AddPage( L"First" );
    auto& second = tabs.AddPage( L"Second" );
    auto handle = tabs.GetHandle( );
    bool destroyed = false;
    auto connection = first.OnSize.connect( [&]( Control*, Message& )
    {
        if ( !destroyed ) destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    tabs.SetSize( 400, 220 );
    bool offline = destroyed && !tabs.IsHandleCreated( ) && !second.IsHandleCreated( ) &&
        tabs.SelectedPage( ) == &first;
    BOOST_TEST( offline );
    connection.disconnect( );
    handle = tabs.GetHandle( );
    tabs.SetVisible( true );
    RECT bounds{ };
    BOOST_REQUIRE( ::GetClientRect( handle, &bounds ) != FALSE );
    ::SendMessageW( handle, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>( &bounds ) );
    bool restored = tabs.SelectedPage( ) == &first && first.Visible( ) && !second.Visible( ) &&
        second.Size( ).Width( ) == bounds.right - bounds.left &&
        second.Size( ).Height( ) == bounds.bottom - bounds.top;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( TabControlNotificationDoesNotRecreateDestroyedHandle )
{
    Form form;
    TabControl tabs;
    tabs.SetParent( &form );
    tabs.AddPage( L"First" );
    tabs.AddPage( L"Second" );
    auto handle = tabs.GetHandle( );
    auto parent = form.GetHandle( );
    bool destroyed = false;
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    tabs.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    ::SendMessageW( handle, TCM_SETCURSEL, 1, 0 );
    NMHDR notification{ handle, 0, TCN_SELCHANGE };
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool offline = destroyed && !tabs.IsHandleCreated( ) && tabs.SelectedIndex( ) == 0 && changes == 0;
    BOOST_TEST( offline );
}

BOOST_AUTO_TEST_CASE( TabControlHonorsHandledSelectionNotification )
{
    Form form;
    TabControl tabs;
    tabs.SetParent( &form );
    tabs.AddPage( L"First" );
    tabs.AddPage( L"Second" );
    auto handle = tabs.GetHandle( );
    auto parent = form.GetHandle( );
    int changes = 0;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* ) { ++changes; } );
    tabs.OnNotify.connect( [&]( Control*, Message& message ) { message.handled = true; } );
    ::SendMessageW( handle, TCM_SETCURSEL, 1, 0 );
    NMHDR notification{ handle, 0, TCN_SELCHANGE };
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool handled = tabs.SelectedIndex( ) == 0 && changes == 0;
    BOOST_TEST( handled );
}

BOOST_AUTO_TEST_CASE( TabControlRejectsUnsafeReentryAndSubclassing )
{
    Form form;
    TabControl tabs;
    tabs.SetParent( &form );
    tabs.AddPage( L"First" );
    bool rejected = false;
    tabs.OnHandleCreated.connect( [&]( Control* )
    {
        try
        {
            tabs.AddPage( L"Reentrant" );
        }
        catch ( const std::logic_error& )
        {
            rejected = true;
        }
    } );
    tabs.GetHandle( );
    bool unchanged = rejected && tabs.PageCount( ) == 1 && tabs.SelectedIndex( ) == 0;
    BOOST_TEST( unchanged );
    HWND handle = ::CreateWindowExW( 0, WC_TABCONTROLW, L"", WS_POPUP,
        0, 0, 100, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    TabControl subclass;
    BOOST_CHECK_THROW( subclass.SubClass( handle ), std::logic_error );
    bool unattached = !subclass.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( unattached );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( TabControlSelectionHandlerCanReplaceNewPage )
{
    TabControl tabs;
    bool replaced = false;
    tabs.OnSelectedIndexChanged.connect( [&]( TabControl* sender )
    {
        if ( !replaced )
        {
            replaced = true;
            sender->RemovePage( 0 );
            sender->AddPage( L"Replacement" );
        }
    } );
    BOOST_CHECK_THROW( tabs.AddPage( L"Original" ), std::logic_error );
    bool intact = tabs.PageCount( ) == 1 && tabs.SelectedIndex( ) == 0 &&
        tabs.PageText( 0 ) == L"Replacement";
    BOOST_TEST( intact );
}

BOOST_AUTO_TEST_CASE( GroupBoxHostsChildrenAndSupportsKeyboardNavigation )
{
    Form form;
    GroupBox group;
    Button first;
    Button second;
    form.SetVisible( true );
    group.SetSize( 200, 120 ).SetParent( &form );
    first.SetParent( &group );
    second.SetParent( &group );
    bool defaults = !group.TabStop( ) && !group.IsHandleCreated( );
    BOOST_TEST( defaults );
    auto groupHandle = group.GetHandle( );
    auto firstHandle = first.GetHandle( );
    auto secondHandle = second.GetHandle( );
    auto formHandle = form.GetHandle( );
    auto style = ::GetWindowLongPtrW( groupHandle, GWL_STYLE );
    auto extended = ::GetWindowLongPtrW( groupHandle, GWL_EXSTYLE );
    bool native = ( style & BS_TYPEMASK ) == BS_GROUPBOX && ( style & WS_TABSTOP ) == 0 &&
        ( style & WS_CLIPCHILDREN ) != 0 && ( extended & WS_EX_CONTROLPARENT ) != 0 &&
        ::GetParent( firstHandle ) == groupHandle && ::GetParent( secondHandle ) == groupHandle;
    BOOST_TEST( native );
    auto next = ::GetNextDlgTabItem( formHandle, firstHandle, FALSE );
    bool navigated = next == secondHandle;
    BOOST_TEST( navigated );
    int clicks = 0;
    second.OnClick.connect( [&]( Control* ) { ++clicks; } );
    ::SendMessageW( groupHandle, WM_COMMAND, MAKEWPARAM( 1, BN_CLICKED ),
        reinterpret_cast<LPARAM>( secondHandle ) );
    bool reflected = clicks == 1;
    BOOST_TEST( reflected );
    group.SetEnabled( false );
    bool disabled = !first.Enabled( ) && !second.Enabled( );
    BOOST_TEST( disabled );
}

BOOST_AUTO_TEST_CASE( PictureBoxPaintsAndPreservesBorrowedBitmap )
{
    HDC screen = ::GetDC( nullptr );
    BOOST_REQUIRE( screen != nullptr );
    HDC source = ::CreateCompatibleDC( screen );
    HDC target = ::CreateCompatibleDC( screen );
    HBITMAP image = ::CreateCompatibleBitmap( screen, 2, 2 );
    HBITMAP canvas = ::CreateCompatibleBitmap( screen, 40, 20 );
    ::ReleaseDC( nullptr, screen );
    BOOST_REQUIRE( source && target && image && canvas );
    auto oldSource = ::SelectObject( source, image );
    auto oldTarget = ::SelectObject( target, canvas );
    HBRUSH red = ::CreateSolidBrush( RGB( 255, 0, 0 ) );
    BOOST_REQUIRE( red != nullptr );
    RECT sourceRect{ 0, 0, 2, 2 };
    ::FillRect( source, &sourceRect, red );
    ::SelectObject( source, oldSource );
    {
        Form form;
        RecreatedList<PictureBox> picture;
        picture.SetBitmap( image );
        picture.SetSizeMode( PictureBoxSizeMode::Zoom );
        picture.SetSize( 40, 20 ).SetParent( &form );
        auto handle = picture.GetHandle( );
        ::SendMessageW( handle, WM_PRINTCLIENT, reinterpret_cast<WPARAM>( target ), PRF_CLIENT );
        bool zoom = ::GetPixel( target, 0, 10 ) == ::GetSysColor( COLOR_WINDOW ) &&
            ::GetPixel( target, 20, 10 ) == RGB( 255, 0, 0 );
        BOOST_TEST( zoom );
        picture.SetSizeMode( PictureBoxSizeMode::Normal );
        ::SendMessageW( handle, WM_PRINTCLIENT, reinterpret_cast<WPARAM>( target ), PRF_CLIENT );
        bool normal = ::GetPixel( target, 0, 0 ) == RGB( 255, 0, 0 ) &&
            ::GetPixel( target, 2, 2 ) == ::GetSysColor( COLOR_WINDOW );
        BOOST_TEST( normal );
        picture.SetSizeMode( PictureBoxSizeMode::Stretch );
        ::SendMessageW( handle, WM_PRINTCLIENT, reinterpret_cast<WPARAM>( target ), PRF_CLIENT );
        bool stretched = ::GetPixel( target, 0, 10 ) == RGB( 255, 0, 0 ) &&
            ::GetPixel( target, 39, 10 ) == RGB( 255, 0, 0 );
        BOOST_TEST( stretched );
        picture.RecreateHandle( );
        bool recreated = picture.Bitmap( ) == image && picture.SizeMode( ) == PictureBoxSizeMode::Stretch;
        BOOST_TEST( recreated );
        BOOST_CHECK_THROW( picture.SetSizeMode( static_cast<PictureBoxSizeMode>( 99 ) ), std::invalid_argument );
        BOOST_CHECK_THROW( picture.SetBitmap( reinterpret_cast<HBITMAP>( red ) ), std::invalid_argument );
        bool unchanged = picture.Bitmap( ) == image && picture.SizeMode( ) == PictureBoxSizeMode::Stretch;
        BOOST_TEST( unchanged );
        picture.SetBitmap( nullptr );
        ::SendMessageW( picture.GetHandle( ), WM_PRINTCLIENT, reinterpret_cast<WPARAM>( target ), PRF_CLIENT );
        bool cleared = picture.Bitmap( ) == nullptr &&
            ::GetPixel( target, 20, 10 ) == ::GetSysColor( COLOR_WINDOW );
        BOOST_TEST( cleared );
    }
    BITMAP details{ };
    bool callerOwnsBitmap = ::GetObjectW( image, sizeof( details ), &details ) == sizeof( details );
    BOOST_TEST( callerOwnsBitmap );
    ::SelectObject( target, oldTarget );
    ::DeleteObject( red );
    ::DeleteObject( image );
    ::DeleteObject( canvas );
    ::DeleteDC( source );
    ::DeleteDC( target );
}

BOOST_AUTO_TEST_CASE( ButtonClickRespectsEffectiveVisibilityAndEnabledState )
{
    Form form;
    Button button;
    button.SetParent( &form );
    int clicks = 0;
    button.OnClick.connect( [&]( Control* ) { ++clicks; } );
    form.SetEnabled( false );
    button.Click( );
    form.SetEnabled( true );
    form.SetVisible( false );
    button.Click( );
    bool ignoredBeforeHandle = clicks == 0 && !button.IsHandleCreated( );
    BOOST_TEST( ignoredBeforeHandle );
    form.SetVisible( true );
    button.Click( );
    bool clickedBeforeHandle = clicks == 1 && !button.IsHandleCreated( );
    BOOST_TEST( clickedBeforeHandle );
    button.GetHandle( );
    button.SetEnabled( false );
    button.Click( );
    button.SetEnabled( true );
    form.SetVisible( false );
    button.Click( );
    bool ignoredAfterHandle = clicks == 1;
    BOOST_TEST( ignoredAfterHandle );
}

BOOST_AUTO_TEST_CASE( PushButtonDefaultStylesPreserveOtherFlags )
{
    Form form;
    Button button;
    DropDownButton dropDown;
    CommandButton command;
    auto verify = [&]( auto& control, DWORD normalStyle, DWORD defaultStyle )
    {
        control.SetDefault( true );
        bool initialDefault = ( control.GetStyle( ) & BS_TYPEMASK ) == defaultStyle;
        BOOST_TEST( initialDefault );
        control.SetParent( &form );
        HWND handle = control.GetHandle( );
        auto style = static_cast<DWORD>( ::GetWindowLongPtrW( handle, GWL_STYLE ) );
        bool nativeDefault = ( style & BS_TYPEMASK ) == defaultStyle;
        BOOST_TEST( nativeDefault );
        ::SetWindowLongPtrW( handle, GWL_STYLE, style | WS_DISABLED );
        control.SetDefault( false );
        style = static_cast<DWORD>( ::GetWindowLongPtrW( handle, GWL_STYLE ) );
        bool nativeNormal = ( style & BS_TYPEMASK ) == normalStyle;
        bool preserved = ( style & WS_DISABLED ) != 0;
        BOOST_TEST( nativeNormal );
        BOOST_TEST( preserved );
        control.SetDefault( true );
        style = static_cast<DWORD>( ::GetWindowLongPtrW( handle, GWL_STYLE ) );
        bool restoredDefault = ( style & BS_TYPEMASK ) == defaultStyle;
        BOOST_TEST( restoredDefault );
    };
    verify( button, BS_PUSHBUTTON, BS_DEFPUSHBUTTON );
    verify( dropDown, BS_SPLITBUTTON, BS_DEFSPLITBUTTON );
    verify( command, BS_COMMANDLINK, BS_DEFCOMMANDLINK );
}

BOOST_AUTO_TEST_CASE( CheckBoxStateMatchesNativeControlAndReentrantEvents )
{
    Form form;
    CheckBox checkBox;
    checkBox.SetCheckState( CheckState::Indeterminate );
    bool indeterminateIsChecked = checkBox.Checked( );
    BOOST_TEST( indeterminateIsChecked );
    BOOST_CHECK_THROW( checkBox.SetCheckState( static_cast<CheckState>( 99 ) ), std::invalid_argument );
    checkBox.SetParent( &form );
    HWND handle = checkBox.GetHandle( );
    bool initialState = ::SendMessageW( handle, BM_GETCHECK, 0, 0 ) == BST_INDETERMINATE;
    BOOST_TEST( initialState );
    bool observedNativeState = false;
    int events = 0;
    checkBox.OnCheckStateChanged.connect( [&]( Control*, CheckState state )
    {
        ++events;
        if ( state == CheckState::Checked )
        {
            observedNativeState = ::SendMessageW( handle, BM_GETCHECK, 0, 0 ) == BST_CHECKED;
            checkBox.SetCheckState( CheckState::Unchecked );
        }
    } );
    checkBox.SetCheckState( CheckState::Checked );
    bool stateAfterReentry = checkBox.CheckState( ) == CheckState::Unchecked &&
        ::SendMessageW( handle, BM_GETCHECK, 0, 0 ) == BST_UNCHECKED;
    bool bothEvents = events == 2;
    BOOST_TEST( observedNativeState );
    BOOST_TEST( stateAfterReentry );
    BOOST_TEST( bothEvents );
}

BOOST_AUTO_TEST_CASE( CheckBoxClickCyclesConfiguredStates )
{
    CheckBox checkBox;
    checkBox.Click( );
    bool firstChecked = checkBox.CheckState( ) == CheckState::Checked;
    checkBox.Click( );
    bool secondUnchecked = checkBox.CheckState( ) == CheckState::Unchecked;
    checkBox.SetAllowGrayed( true );
    checkBox.Click( );
    checkBox.Click( );
    bool thirdState = checkBox.CheckState( ) == CheckState::Indeterminate && checkBox.Checked( );
    checkBox.Click( );
    bool cycleComplete = checkBox.CheckState( ) == CheckState::Unchecked;
    BOOST_TEST( firstChecked );
    BOOST_TEST( secondUnchecked );
    BOOST_TEST( thirdState );
    BOOST_TEST( cycleComplete );
}

BOOST_AUTO_TEST_CASE( SubclassedCheckBoxUsesNativeState )
{
    HWND handle = ::CreateWindowExW( 0, L"BUTTON", L"", WS_POPUP | BS_3STATE,
        0, 0, 100, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, BM_SETCHECK, BST_CHECKED, 0 );
    CheckBox checkBox;
    checkBox.SubClass( handle );
    bool initialState = checkBox.CheckState( ) == CheckState::Checked && checkBox.Checked( );
    BOOST_TEST( initialState );
    checkBox.SetCheckState( CheckState::Indeterminate );
    bool statesAgree = checkBox.CheckState( ) == CheckState::Indeterminate &&
        ::SendMessageW( handle, BM_GETCHECK, 0, 0 ) == BST_INDETERMINATE;
    BOOST_TEST( statesAgree );
    ::SendMessageW( handle, BM_SETCHECK, BST_CHECKED, 0 );
    bool nativeChange = checkBox.CheckState( ) == CheckState::Checked && checkBox.Checked( );
    BOOST_TEST( nativeChange );
}

BOOST_AUTO_TEST_CASE( DropDownMenuSurvivesInitialization )
{
    DropDownButton button;
    auto menu = button.Menu( );
    bool menuCreated = menu != nullptr;
    button.Initialize( );
    bool menuPreserved = button.Menu( ) == menu;
    BOOST_TEST( menuCreated );
    BOOST_TEST( menuPreserved );
}

BOOST_AUTO_TEST_CASE( DropDownButtonStopsMenuAfterHandleDestruction )
{
    Form form;
    NotificationTestControl<DropDownButton> button;
    button.SetParent( &form );
    auto handle = button.GetHandle( );
    bool destroyed = false;
    int recreations = 0;
    button.OnHandleCreated.connect( [&]( Control* )
    {
        ++recreations;
        throw std::runtime_error( "Unexpected dropdown handle recreation" );
    } );
    button.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    NMBCDROPDOWN notification{ };
    notification.hdr.hwndFrom = handle;
    notification.hdr.code = BCN_DROPDOWN;
    Message message;
    message.hwnd = handle;
    message.message = button.REFLECTED_WM_NOTIFY;
    message.lParam = reinterpret_cast<LPARAM>( &notification );
    BOOST_CHECK_NO_THROW( button.HandleMessage( message ) );
    bool stopped = destroyed && !button.IsHandleCreated( ) && recreations == 0 && !message.handled;
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( LinkNotificationsAreReflectedAndNullSafe )
{
    NotificationTestControl<LinkLabel> link;
    NotificationTestControl<DropDownButton> button;
    int clicks = 0;
    link.OnClick.connect( [&]( LinkLabel*, NMLINK* ) { ++clicks; } );
    Message message;
    message.message = link.REFLECTED_WM_NOTIFY;
    link.HandleMessage( message );
    button.HandleMessage( message );
    bool ignoredNull = clicks == 0 && !message.handled;
    BOOST_TEST( ignoredNull );
    Form form;
    link.SetParent( &form );
    message.hwnd = link.GetHandle( );
    NMLINK notification{ };
    notification.hdr.code = NM_CLICK;
    message.message = WM_NOTIFY;
    message.lParam = reinterpret_cast<LPARAM>( &notification );
    link.HandleMessage( message );
    bool ignoredUnrelated = clicks == 0;
    BOOST_TEST( ignoredUnrelated );
    notification.hdr.hwndFrom = message.hwnd;
    message.message = link.REFLECTED_WM_NOTIFY;
    message.handled = false;
    link.HandleMessage( message );
    bool reflectedClick = clicks == 1 && message.handled && message.result == 0;
    BOOST_TEST( reflectedClick );
}

BOOST_AUTO_TEST_CASE( LinkLabelStopsClickAfterHandleDestruction )
{
    Form form;
    LinkLabel link;
    link.SetParent( &form );
    auto handle = link.GetHandle( );
    auto parent = form.GetHandle( );
    int clicks = 0;
    bool destroyed = false;
    link.OnClick.connect( [&]( LinkLabel*, NMLINK* ) { ++clicks; } );
    auto connection = link.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    NMLINK notification{ };
    notification.hdr.hwndFrom = handle;
    notification.hdr.code = NM_CLICK;
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool stopped = destroyed && !link.IsHandleCreated( ) && clicks == 0;
    BOOST_TEST( stopped );
    connection.disconnect( );
    notification.hdr.hwndFrom = link.GetHandle( );
    notification.hdr.code = NM_RETURN;
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool resumed = clicks == 1;
    BOOST_TEST( resumed );
}

BOOST_AUTO_TEST_CASE( HeaderControlInitializesBaseStateAndSignalsHandleCreation )
{
    Form form;
    RecreatedList<HeaderControl> header;
    header.Items( )->Add( L"first" );
    header.SetEnabled( false );
    header.SetParent( &form );
    int created = 0;
    bool itemsReady = true;
    header.OnHandleCreated.connect( [&]( Control* sender )
    {
        ++created;
        itemsReady = itemsReady && ::SendMessageW( sender->GetHandle( ), HDM_GETITEMCOUNT, 0, 0 ) == 1;
    } );
    auto handle = header.GetHandle( );
    bool initialized = created == 1 && itemsReady && !::IsWindowEnabled( handle );
    BOOST_TEST( initialized );
    header.RecreateHandle( );
    bool recreated = created == 2 && itemsReady && !::IsWindowEnabled( header.GetHandle( ) );
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( HeaderControlFocusedItemTracksRemoval )
{
    auto verify = []( bool native )
    {
        Form form;
        HeaderControl header;
        header.Items( )->Add( L"first" );
        header.Items( )->Add( L"second" );
        header.Items( )->Add( L"third" );
        auto* focused = header.Items( )->at( 1 );
        HDITEMW state{ };
        state.mask = HDI_STATE;
        state.state = HDIS_FOCUSED;
        focused->Assign( state );
        if ( native )
        {
            header.SetParent( &form );
            header.GetHandle( );
        }
        state.state = 0;
        header.Items( )->at( 0 )->Assign( state );
        header.Items( )->RemoveAt( 2 );
        header.Items( )->RemoveAt( 99 );
        bool unchanged = header.Items( )->FocusedIndex( ) == 1 &&
            header.Items( )->FocusedItem( ) == focused;
        BOOST_TEST( unchanged );
        header.Items( )->RemoveAt( 0 );
        bool retained = header.Items( )->FocusedIndex( ) == 0 &&
            header.Items( )->FocusedItem( ) == focused;
        BOOST_TEST( retained );
        state.state = 0;
        focused->Assign( state );
        bool unfocused = header.Items( )->FocusedIndex( ) == HeaderControlItems::npos &&
            header.Items( )->FocusedItem( ) == nullptr;
        BOOST_TEST( unfocused );
        state.state = HDIS_FOCUSED;
        focused->Assign( state );
        header.Items( )->RemoveAt( 0 );
        bool cleared = header.Items( )->FocusedIndex( ) == HeaderControlItems::npos &&
            header.Items( )->FocusedItem( ) == nullptr;
        BOOST_TEST( cleared );
    };
    verify( false );
    verify( true );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextSynchronizesWithNativeWindow )
{
    Form form;
    RecreatedList<HeaderControl> header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    item->SetText( L"cached" );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    auto nativeText = [&]
    {
        wchar_t buffer[256]{ };
        HDITEMW native{ };
        native.mask = HDI_TEXT;
        native.pszText = buffer;
        native.cchTextMax = 256;
        if ( !::SendMessageW( handle, HDM_GETITEMW, 0, reinterpret_cast<LPARAM>( &native ) ) )
            throw std::runtime_error( "Unable to read header text" );
        return std::wstring( buffer );
    };
    bool initialized = nativeText( ) == L"cached";
    BOOST_TEST( initialized );
    item->SetText( L"updated" );
    bool updated = item->Text( ) == L"updated" && nativeText( ) == L"updated";
    BOOST_TEST( updated );
    item->SetText( L"" );
    bool cleared = item->Text( ).empty( ) && nativeText( ).empty( );
    BOOST_TEST( cleared );
    item->SetText( L"restored" );
    header.RecreateHandle( );
    handle = header.GetHandle( );
    bool restored = item->Text( ) == L"restored" && nativeText( ) == L"restored";
    BOOST_TEST( restored );
    const wchar_t invalid[]{ L'a', 0, L'b' };
    BOOST_CHECK_THROW( item->SetText( WideString( invalid, 3 ) ), std::invalid_argument );
    BOOST_CHECK_THROW( header.Items( )->Add( WideString( invalid, 3 ) ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextHonorsReentrantUpdates )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    bool redirected = false;
    header.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* notification = reinterpret_cast<NMHDR*>( message.lParam );
        if ( notification && notification->code == HDN_ITEMCHANGINGW && !redirected )
        {
            redirected = true;
            item->SetText( L"newest" );
        }
    } );
    item->SetText( L"older" );
    wchar_t buffer[32]{ };
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = buffer;
    native.cchTextMax = 32;
    bool read = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE;
    bool newest = redirected && read && item->Text( ) == L"newest" &&
        std::wstring( buffer ) == L"newest";
    BOOST_TEST( newest );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextHonorsReentrantAssignment )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    bool redirected = false;
    header.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* notification = reinterpret_cast<NMHDR*>( message.lParam );
        if ( notification && notification->code == HDN_ITEMCHANGINGW && !redirected )
        {
            redirected = true;
            wchar_t text[] = L"newest";
            HDITEMW assignment{ };
            assignment.mask = HDI_TEXT;
            assignment.pszText = text;
            assignment.cchTextMax = 6;
            item->Assign( assignment );
        }
    } );
    item->SetText( L"older" );
    wchar_t buffer[32]{ };
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = buffer;
    native.cchTextMax = 32;
    bool read = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE;
    bool newest = redirected && read && item->Text( ) == L"newest" &&
        std::wstring( buffer ) == L"newest";
    BOOST_TEST( newest );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemAssignUsesBoundedText )
{
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    wchar_t text[16] = L"short";
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = text;
    native.cchTextMax = 16;
    item->Assign( native );
    bool bounded = item->Text( ) == L"short" && item->Text( ).size( ) == 5;
    BOOST_TEST( bounded );
    wchar_t exact[]{ L'a', L'b', L'c' };
    native.pszText = exact;
    native.cchTextMax = 3;
    item->Assign( native );
    bool exactLength = item->Text( ) == L"abc";
    BOOST_TEST( exactLength );
    native.cchTextMax = 0;
    item->Assign( native );
    bool empty = item->Text( ).empty( );
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemAssignReadsNativeBuffer )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    wchar_t text[64]{ };
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = text;
    native.cchTextMax = 64;
    bool retrieved = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE;
    BOOST_REQUIRE( retrieved );
    item->SetText( L"changed" );
    item->Assign( native );
    bool copied = item->Text( ) == L"first" && item->Text( ).size( ) == 5;
    BOOST_TEST( copied );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemAssignRejectsInvalidText )
{
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    wchar_t text[] = L"text";
    HDITEMW native{ };
    native.mask = HDI_TEXT | HDI_STATE;
    native.state = HDIS_FOCUSED;
    native.cchTextMax = 4;
    BOOST_CHECK_THROW( item->Assign( native ), std::invalid_argument );
    native.pszText = LPSTR_TEXTCALLBACKW;
    BOOST_CHECK_THROW( item->Assign( native ), std::invalid_argument );
    native.pszText = text;
    native.cchTextMax = -1;
    BOOST_CHECK_THROW( item->Assign( native ), std::invalid_argument );
    bool unchanged = item->Text( ) == L"first" &&
        header.Items( )->FocusedIndex( ) == HeaderControlItems::npos;
    BOOST_TEST( unchanged );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextRollsBackRejectedNativeUpdate )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    auto connection = header.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* notification = reinterpret_cast<NMHDR*>( message.lParam );
        if ( notification && notification->code == HDN_ITEMCHANGINGW )
        {
            message.handled = true;
            message.result = 1;
        }
    } );
    BOOST_CHECK_THROW( item->SetText( L"rejected" ), std::runtime_error );
    wchar_t buffer[32]{ };
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = buffer;
    native.cchTextMax = 32;
    bool read = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE;
    bool rolledBack = read && item->Text( ) == L"first" && std::wstring( buffer ) == L"first";
    BOOST_TEST( rolledBack );
    connection.disconnect( );
    item->SetText( L"rejected" );
    bool retried = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE && item->Text( ) == L"rejected" &&
        std::wstring( buffer ) == L"rejected";
    BOOST_TEST( retried );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextSurvivesNativeHandleDestruction )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    bool destroyed = false;
    auto connection = header.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* notification = reinterpret_cast<NMHDR*>( message.lParam );
        if ( notification && notification->code == HDN_ITEMCHANGEDW && !destroyed )
            destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    item->SetText( L"updated" );
    bool cached = destroyed && !header.IsHandleCreated( ) && item->Text( ) == L"updated";
    BOOST_TEST( cached );
    connection.disconnect( );
    handle = header.GetHandle( );
    wchar_t buffer[32]{ };
    HDITEMW native{ };
    native.mask = HDI_TEXT;
    native.pszText = buffer;
    native.cchTextMax = 32;
    bool restored = ::SendMessageW( handle, HDM_GETITEMW, 0,
        reinterpret_cast<LPARAM>( &native ) ) != FALSE && std::wstring( buffer ) == L"updated";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( HeaderControlItemTextDetectsReentrantRemoval )
{
    Form form;
    HeaderControl header;
    header.Items( )->Add( L"first" );
    auto* item = header.Items( )->at( 0 );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    bool removed = false;
    header.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* notification = reinterpret_cast<NMHDR*>( message.lParam );
        if ( notification && notification->code == HDN_ITEMCHANGEDW && !removed )
        {
            removed = true;
            header.Items( )->RemoveAt( 0 );
        }
    } );
    BOOST_CHECK_THROW( item->SetText( L"updated" ), std::runtime_error );
    bool empty = removed && header.Items( )->Count( ) == 0 &&
        ::SendMessageW( handle, HDM_GETITEMCOUNT, 0, 0 ) == 0;
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( HeaderControlRestoresBitmapMargin )
{
    Form form;
    RecreatedList<HeaderControl> header;
    header.SetParent( &form );
    header.SetBitmapMargin( 23 );
    auto handle = header.GetHandle( );
    bool initialized = ::SendMessageW( handle, HDM_GETBITMAPMARGIN, 0, 0 ) == 23;
    BOOST_TEST( initialized );
    header.SetBitmapMargin( 31 );
    bool updated = ::SendMessageW( handle, HDM_GETBITMAPMARGIN, 0, 0 ) == 31;
    BOOST_TEST( updated );
    header.RecreateHandle( );
    bool restored = ::SendMessageW( header.GetHandle( ), HDM_GETBITMAPMARGIN, 0, 0 ) == 31;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( HeaderControlRestoresImageLists )
{
    ImageList images( ::ImageList_Create( 8, 8, ILC_COLOR32, 1, 1 ) );
    ImageList states( ::ImageList_Create( 8, 8, ILC_COLOR32, 1, 1 ) );
    BOOST_REQUIRE( images.Value( ) != nullptr );
    BOOST_REQUIRE( states.Value( ) != nullptr );
    Form form;
    RecreatedList<HeaderControl> header;
    header.SetParent( &form );
    header.SetImageList( images );
    header.SetStateImageList( states );
    auto verify = [&]( HWND handle )
    {
        return reinterpret_cast<HIMAGELIST>( ::SendMessageW( handle, HDM_GETIMAGELIST,
            HDSIL_NORMAL, 0 ) ) == images.Value( ) &&
            reinterpret_cast<HIMAGELIST>( ::SendMessageW( handle, HDM_GETIMAGELIST,
                HDSIL_STATE, 0 ) ) == states.Value( );
    };
    bool initialized = verify( header.GetHandle( ) );
    BOOST_TEST( initialized );
    header.RecreateHandle( );
    bool restored = verify( header.GetHandle( ) );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( HeaderControlOnlyProcessesItsReflectedNotifications )
{
    Form form;
    NotificationTestControl<HeaderControl> header;
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    int draws = 0;
    header.OnCustomDraw.connect( [&]( HeaderControl*, NMCUSTOMDRAW* ) { ++draws; } );
    NMCUSTOMDRAW notification{ };
    notification.hdr.code = NM_CUSTOMDRAW;
    Message message;
    message.hwnd = handle;
    message.message = WM_NOTIFY;
    message.lParam = reinterpret_cast<LPARAM>( &notification );
    header.HandleMessage( message );
    bool ignoredChild = draws == 0;
    BOOST_TEST( ignoredChild );
    notification.hdr.hwndFrom = handle;
    message.message = header.REFLECTED_WM_NOTIFY;
    header.HandleMessage( message );
    bool reflected = draws == 1;
    BOOST_TEST( reflected );
}

BOOST_AUTO_TEST_CASE( HeaderControlStopsNotificationAfterHandleDestruction )
{
    Form form;
    NotificationTestControl<HeaderControl> header;
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    int draws = 0;
    bool destroyed = false;
    header.OnCustomDraw.connect( [&]( HeaderControl*, NMCUSTOMDRAW* ) { ++draws; } );
    auto connection = header.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    NMCUSTOMDRAW notification{ };
    notification.hdr.hwndFrom = handle;
    notification.hdr.code = NM_CUSTOMDRAW;
    Message message;
    message.hwnd = handle;
    message.message = header.REFLECTED_WM_NOTIFY;
    message.lParam = reinterpret_cast<LPARAM>( &notification );
    header.HandleMessage( message );
    bool stopped = destroyed && !header.IsHandleCreated( ) && draws == 0;
    BOOST_TEST( stopped );
    connection.disconnect( );
    message.hwnd = header.GetHandle( );
    notification.hdr.hwndFrom = message.hwnd;
    header.HandleMessage( message );
    bool resumed = draws == 1;
    BOOST_TEST( resumed );
}

BOOST_AUTO_TEST_CASE( HeaderControlStopsItemNotificationAfterReentrantRemoval )
{
    Form form;
    NotificationTestControl<HeaderControl> header;
    header.Items( )->Add( L"first" );
    header.Items( )->Add( L"second" );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    int clicks = 0;
    const HeaderControlItem* observed = nullptr;
    header.OnItemClicked.connect( [&]( HeaderControl*, NMHEADER*, HeaderControlItem& item )
    {
        ++clicks;
        observed = &item;
    } );
    NMHEADER notification{ };
    notification.hdr.hwndFrom = handle;
    notification.hdr.code = HDN_ITEMCLICK;
    notification.iItem = 0;
    auto connection = header.OnNotify.connect( [&]( Control*, Message& message )
    {
        if ( message.lParam == reinterpret_cast<LPARAM>( &notification ) )
        {
            header.Items( )->RemoveAt( 0 );
        }
    } );
    Message message;
    message.hwnd = handle;
    message.message = header.REFLECTED_WM_NOTIFY;
    message.lParam = reinterpret_cast<LPARAM>( &notification );
    header.HandleMessage( message );
    bool stopped = header.Items( )->Count( ) == 1 && clicks == 0;
    BOOST_TEST( stopped );
    connection.disconnect( );
    header.HandleMessage( message );
    bool resumed = clicks == 1 && observed == header.Items( )->at( 0 );
    BOOST_TEST( resumed );
    connection = header.OnNotify.connect( [&]( Control*, Message& current )
    {
        if ( current.lParam == reinterpret_cast<LPARAM>( &notification ) )
        {
            header.Items( )->RemoveAt( 0 );
        }
    } );
    BOOST_CHECK_NO_THROW( header.HandleMessage( message ) );
    bool empty = header.Items( )->Count( ) == 0 && clicks == 1;
    BOOST_TEST( empty );
    connection.disconnect( );
}

BOOST_AUTO_TEST_CASE( HeaderControlIgnoresNotificationsWithoutManagedItem )
{
    Form form;
    NotificationTestControl<HeaderControl> header;
    header.Items( )->Add( L"first" );
    header.SetParent( &form );
    auto handle = header.GetHandle( );
    int rawNotifications = 0;
    int itemNotifications = 0;
    header.OnNotify.connect( [&]( Control*, Message& ) { ++rawNotifications; } );
    header.OnFilterChange.connect( [&]( HeaderControl*, NMHEADER*, HeaderControlItem& )
    {
        ++itemNotifications;
    } );
    header.OnFilterButtonClicked.connect( [&]( HeaderControl*, NMHDFILTERBTNCLICK*, HeaderControlItem& )
    {
        ++itemNotifications;
    } );
    header.OnGetDispInfo.connect( [&]( HeaderControl*, NMHDDISPINFO*, HeaderControlItem& )
    {
        ++itemNotifications;
    } );
    Message message;
    message.hwnd = handle;
    message.message = header.REFLECTED_WM_NOTIFY;
    NMHEADER filter{ };
    filter.hdr.hwndFrom = handle;
    filter.hdr.code = HDN_FILTERCHANGE;
    filter.iItem = -1;
    message.lParam = reinterpret_cast<LPARAM>( &filter );
    BOOST_CHECK_NO_THROW( header.HandleMessage( message ) );
    NMHDFILTERBTNCLICK button{ };
    button.hdr.hwndFrom = handle;
    button.hdr.code = HDN_FILTERBTNCLICK;
    button.iItem = 1;
    message.lParam = reinterpret_cast<LPARAM>( &button );
    BOOST_CHECK_NO_THROW( header.HandleMessage( message ) );
    NMHDDISPINFO info{ };
    info.hdr.hwndFrom = handle;
    info.hdr.code = HDN_GETDISPINFO;
    info.iItem = -1;
    message.lParam = reinterpret_cast<LPARAM>( &info );
    BOOST_CHECK_NO_THROW( header.HandleMessage( message ) );
    bool rawOnly = rawNotifications == 3 && itemNotifications == 0;
    BOOST_TEST( rawOnly );
    filter.iItem = 0;
    message.lParam = reinterpret_cast<LPARAM>( &filter );
    header.HandleMessage( message );
    button.iItem = 0;
    message.lParam = reinterpret_cast<LPARAM>( &button );
    header.HandleMessage( message );
    info.iItem = 0;
    message.lParam = reinterpret_cast<LPARAM>( &info );
    header.HandleMessage( message );
    bool validDelivered = rawNotifications == 6 && itemNotifications == 3;
    BOOST_TEST( validDelivered );
}

BOOST_AUTO_TEST_CASE( LabelsAndLinksHaveAppropriateTabBehavior )
{
    Form form;
    Label label;
    LinkLabel link;
    form.SetVisible( true );
    label.SetParent( &form );
    link.SetParent( &form );
    bool defaults = !label.TabStop( ) && link.TabStop( );
    BOOST_TEST( defaults );
    link.SetText( L"Visit <a href=\"https://example.test/\">example</a>" );
    auto labelHandle = label.GetHandle( );
    auto linkHandle = link.GetHandle( );
    auto formHandle = form.GetHandle( );
    bool styles = !( ::GetWindowLongPtrW( labelHandle, GWL_STYLE ) & WS_TABSTOP ) &&
        ( ::GetWindowLongPtrW( linkHandle, GWL_STYLE ) & WS_TABSTOP );
    BOOST_TEST( styles );
    LITEM item{ };
    item.mask = LIF_ITEMINDEX | LIF_URL;
    item.iLink = 0;
    auto found = ::SendMessageW( linkHandle, LM_GETITEM, 0, reinterpret_cast<LPARAM>( &item ) );
    bool parsed = found && std::wstring( item.szUrl ) == L"https://example.test/";
    BOOST_TEST( parsed );
    bool navigated = ::GetNextDlgTabItem( formHandle, nullptr, FALSE ) == linkHandle;
    BOOST_TEST( navigated );
    int clicks = 0;
    bool urlMatches = false;
    link.OnClick.connect( [&]( LinkLabel*, NMLINK* notification )
    {
        ++clicks;
        urlMatches = std::wstring( notification->item.szUrl ) == L"https://example.test/";
    } );
    NMLINK notification{ };
    notification.hdr.hwndFrom = linkHandle;
    notification.hdr.code = NM_RETURN;
    notification.item = item;
    ::SendMessageW( formHandle, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool reflected = clicks == 1 && urlMatches;
    BOOST_TEST( reflected );
}

BOOST_AUTO_TEST_CASE( RadioButtonsSelectWithinTheirContainer )
{
    Form form;
    GroupBox group;
    RadioButton first;
    RadioButton second;
    RadioButton otherGroup;
    group.SetParent( &form );
    first.SetParent( &form );
    second.SetParent( &form );
    otherGroup.SetParent( &group );
    first.SetChecked( true );
    otherGroup.SetChecked( true );
    bool observedExclusive = false;
    second.OnCheckStateChanged.connect( [&]( Control*, CheckState state )
    {
        if ( state == CheckState::Checked )
        {
            observedExclusive = !first.Checked( );
        }
    } );
    second.Click( );
    bool independentGroups = !first.Checked( ) && second.Checked( ) && otherGroup.Checked( );
    BOOST_TEST( independentGroups );
    BOOST_TEST( observedExclusive );
    second.Click( );
    bool remainsSelected = second.Checked( );
    BOOST_TEST( remainsSelected );
    BOOST_CHECK_THROW( second.SetCheckState( CheckState::Indeterminate ), std::invalid_argument );
    HWND secondHandle = second.GetHandle( );
    first.SetChecked( true );
    bool nativeCleared = ::SendMessageW( secondHandle, BM_GETCHECK, 0, 0 ) == BST_UNCHECKED;
    BOOST_TEST( nativeCleared );
}

BOOST_AUTO_TEST_CASE( RadioSelectionCanBeChangedDuringSiblingNotification )
{
    Form form;
    RadioButton first;
    RadioButton second;
    first.SetParent( &form );
    second.SetParent( &form );
    bool reselect = false;
    first.OnCheckStateChanged.connect( [&]( Control*, CheckState state )
    {
        if ( reselect && state == CheckState::Unchecked )
        {
            reselect = false;
            first.SetChecked( true );
        }
    } );
    first.SetChecked( true );
    reselect = true;
    second.SetChecked( true );
    bool cachedExclusive = first.Checked( ) && !second.Checked( );
    BOOST_TEST( cachedExclusive );
    HWND firstHandle = first.GetHandle( );
    HWND secondHandle = second.GetHandle( );
    reselect = true;
    second.SetChecked( true );
    bool nativeExclusive = first.Checked( ) && !second.Checked( ) &&
        ::SendMessageW( firstHandle, BM_GETCHECK, 0, 0 ) == BST_CHECKED &&
        ::SendMessageW( secondHandle, BM_GETCHECK, 0, 0 ) == BST_UNCHECKED;
    BOOST_TEST( nativeExclusive );
}

BOOST_AUTO_TEST_CASE( RadioSelectionCanBeRedirectedToAnotherSibling )
{
    Form form;
    RadioButton first;
    RadioButton second;
    RadioButton third;
    first.SetParent( &form );
    second.SetParent( &form );
    third.SetParent( &form );
    first.SetChecked( true );
    first.OnCheckStateChanged.connect( [&]( Control*, CheckState state )
    {
        if ( state == CheckState::Unchecked )
        {
            third.SetChecked( true );
        }
    } );
    second.SetChecked( true );
    bool latestSelectionWins = !first.Checked( ) && !second.Checked( ) && third.Checked( );
    BOOST_TEST( latestSelectionWins );
}

BOOST_AUTO_TEST_CASE( MemoLinesHandleEmptyMultipleAndLongText )
{
    Form form;
    MemoEdit memo;
    memo.SetParent( &form );
    memo.GetHandle( );
    memo.SetTextLimit( 200000 );
    bool empty = memo.Line( 0 ).empty( ) && memo.Line( 10 ).empty( );
    BOOST_TEST( empty );
    bool setLines = memo.SetText( L"first\r\n\r\nthird" );
    BOOST_REQUIRE( setLines );
    bool linesMatch = memo.LineCount( ) == 3 && memo.Line( 0 ) == L"first" &&
        memo.Line( 1 ).empty( ) && memo.Line( 2 ) == L"third" && memo.Line( 3 ).empty( );
    BOOST_TEST( linesMatch );
    std::wstring longText( 70000, L'x' );
    bool setLong = memo.SetText( longText.c_str( ) );
    BOOST_REQUIRE( setLong );
    size_t reconstructed = 0;
    bool linesMatchNative = true;
    for ( int index = 0; index < memo.LineCount( ); ++index )
    {
        auto line = memo.Line( index );
        auto start = static_cast<size_t>( memo.LineIndex( index ) );
        linesMatchNative = linesMatchNative && start == reconstructed &&
            line.size( ) == static_cast<size_t>( memo.LineLength( index ) ) &&
            longText.compare( start, line.size( ), line.c_str( ) ) == 0;
        reconstructed += line.size( );
    }
    bool longTextPreserved = linesMatchNative && reconstructed == longText.size( );
    BOOST_TEST( longTextPreserved );
}

BOOST_AUTO_TEST_CASE( TextEditCueBannerRoundTripsWithoutPadding )
{
    Form form;
    TextBox textBox;
    textBox.SetParent( &form );
    textBox.SetCueBannerText( L"Enter a name" );
    auto cue = textBox.CueBannerText( );
    bool matches = cue == L"Enter a name" && cue.size( ) == 12;
    BOOST_TEST( matches );
    Harlinn::Common::Core::WideString longCue( 600, L'x' );
    textBox.SetCueBannerText( longCue );
    bool longMatches = textBox.CueBannerText( ) == longCue;
    BOOST_TEST( longMatches );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( textBox.SetCueBannerText( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    bool unchanged = textBox.CueBannerText( ) == longCue;
    BOOST_TEST( unchanged );
    textBox.SetCueBannerText( nullptr );
    bool cleared = textBox.CueBannerText( ).empty( );
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( TextEditCueBannerReportsUnsupportedMultiline )
{
    Form form;
    TextBox textBox;
    textBox.SetMultiline( true );
    textBox.SetParent( &form );
    BOOST_CHECK_THROW( textBox.SetCueBannerText( L"prompt" ), std::runtime_error );
    bool stillMultiline = textBox.Multiline( );
    BOOST_TEST( stillMultiline );
}

BOOST_AUTO_TEST_CASE( TextEditCueBannerSupportsSubclassedWindow )
{
    auto handle = ::CreateWindowExW( 0, L"EDIT", L"", WS_POPUP,
        0, 0, 200, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    TextBox textBox;
    textBox.SubClass( handle );
    textBox.SetCueBannerText( L"prompt", true );
    bool set = textBox.CueBannerText( ) == L"prompt";
    BOOST_TEST( set );
    auto changed = ::SendMessageW( handle, EM_SETCUEBANNER, FALSE,
        reinterpret_cast<LPARAM>( L"native" ) );
    bool nativeChange = changed && textBox.CueBannerText( ) == L"native";
    BOOST_TEST( nativeChange );
    auto destroyed = ::DestroyWindow( handle );
    bool detached = destroyed && !textBox.IsHandleCreated( );
    BOOST_TEST( detached );
}

BOOST_AUTO_TEST_CASE( TextEditSelectedTextCanBeReplacedAndUndone )
{
    Form form;
    TextBox textBox;
    textBox.SetParent( &form );
    bool initialized = textBox.SetText( L"first second" );
    BOOST_REQUIRE( initialized );
    textBox.SetSelection( Harlinn::Windows::Range( 6, 12 ) );
    bool selected = textBox.SelectedText( ) == L"second";
    BOOST_TEST( selected );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( textBox.SetSelectedText( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    BOOST_CHECK_THROW( textBox.ReplaceSelection( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    BOOST_CHECK_THROW( textBox.Append( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    bool unchanged = textBox.Text( ) == L"first second" && textBox.SelectedText( ) == L"second";
    BOOST_TEST( unchanged );
    textBox.SetSelectedText( L"third" );
    bool replaced = textBox.Text( ) == L"first third" && textBox.SelectedText( ).empty( ) &&
        textBox.CanUndo( );
    BOOST_TEST( replaced );
    textBox.Undo( );
    bool undone = textBox.Text( ) == L"first second";
    BOOST_TEST( undone );
    textBox.SelectAll( );
    bool all = textBox.SelectedText( ) == L"first second";
    BOOST_TEST( all );
    textBox.SetSelectedText( L"" );
    bool cleared = textBox.Text( ).empty( ) && textBox.SelectedText( ).empty( );
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( TextEditSelectedTextHandlesMultilineAndNativeLimits )
{
    Form form;
    TextBox textBox;
    textBox.SetMultiline( true );
    textBox.SetParent( &form );
    bool initialized = textBox.SetText( L"one\r\ntwo\r\nthree" );
    BOOST_REQUIRE( initialized );
    textBox.SetSelection( Harlinn::Windows::Range( 3, 10 ) );
    bool acrossLines = textBox.SelectedText( ) == L"\r\ntwo\r\n";
    BOOST_TEST( acrossLines );
    textBox.SetSelectedText( L"-" );
    bool replaced = textBox.Text( ) == L"one-three";
    BOOST_TEST( replaced );
    textBox.SetMaxLength( 12 );
    textBox.SetSelection( Harlinn::Windows::Range( 3, 4 ) );
    textBox.SetSelectedText( L"abcdefgh" );
    bool limited = textBox.Text( ) == L"oneabcdthree";
    BOOST_TEST( limited );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxValidatesAndFormatsValues )
{
    MaskedTextBox masked;
    masked.SetMask( L"(000) 000-0000" );
    bool empty = masked.DisplayText( ) == L"(___) ___-____" && !masked.MaskCompleted( ) &&
        !masked.IsHandleCreated( );
    BOOST_TEST( empty );
    bool accepted = masked.SetValue( L"(123) 456-7890" );
    bool complete = accepted && masked.Value( ) == L"1234567890" && masked.MaskCompleted( ) &&
        masked.DisplayText( ) == L"(123) 456-7890";
    BOOST_TEST( complete );
    bool rejected = !masked.SetValue( L"123X" ) && masked.Value( ) == L"1234567890";
    BOOST_TEST( rejected );
    BOOST_CHECK_THROW( masked.SetMask( L"000\\" ), std::invalid_argument );
    BOOST_CHECK_THROW( masked.SetMask( L"00\n00" ), std::invalid_argument );
    bool preserved = masked.Mask( ) == L"(000) 000-0000" && masked.Value( ) == L"1234567890";
    BOOST_TEST( preserved );
    masked.SetMask( L"L?Aa-09" );
    bool optional = masked.SetValue( L"aB3z-4" ) && masked.MaskCompleted( ) && !masked.MaskFull( ) &&
        masked.DisplayText( ) == L"aB3z-4_";
    BOOST_TEST( optional );
    masked.SetMask( L"#&C" );
    bool extraKinds = masked.SetValue( L"+!" ) && masked.MaskCompleted( ) && !masked.MaskFull( ) &&
        masked.DisplayText( ) == L"+!_" && masked.SetValue( L"-!x" ) && masked.MaskFull( );
    BOOST_TEST( extraKinds );
    bool invalidControl = !masked.SetValue( L"+\t" ) && !masked.SetValue( L"+\x7f" ) &&
        !masked.SetValue( L"+\xd800" ) && masked.DisplayText( ) == L"-!x";
    BOOST_TEST( invalidControl );
    masked.SetMask( L"\\0-0" );
    bool escaped = masked.SetValue( L"0-5" ) && masked.DisplayText( ) == L"0-5";
    BOOST_TEST( escaped );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxFormatsPartialValues )
{
    MaskedTextBox masked;
    masked.SetMask( L"(00)-00" );
    BOOST_REQUIRE( masked.SetValue( L"1_-_4" ) );
    bool values = masked.FormattedText( MaskFormat::ExcludePromptAndLiterals ) == L"14" &&
        masked.FormattedText( MaskFormat::IncludePrompt ) == L"1__4" &&
        masked.FormattedText( MaskFormat::IncludeLiterals ) == L"(1)-4" &&
        masked.FormattedText( MaskFormat::IncludePromptAndLiterals ) == L"(1_)-_4" &&
        masked.DisplayText( ) == L"(1_)-_4";
    BOOST_TEST( values );
    BOOST_CHECK_THROW( masked.FormattedText( static_cast<MaskFormat>( 100 ) ), std::invalid_argument );
    masked.SetPromptChar( L'*' );
    bool prompt = masked.FormattedText( MaskFormat::IncludePrompt ) == L"1**4" &&
        masked.FormattedText( MaskFormat::IncludePromptAndLiterals ) == L"(1*)-*4";
    BOOST_TEST( prompt );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxConfiguresLiteralSkipping )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"0-&&" );
    bool defaults = masked.SkipLiterals( ) && masked.SetValue( L"1-XY" ) &&
        masked.DisplayText( ) == L"1-XY";
    BOOST_TEST( defaults );
    masked.SetSkipLiterals( false );
    bool treatedAsData = masked.SetValue( L"1-X" ) && masked.DisplayText( ) == L"1--X";
    BOOST_TEST( treatedAsData );
    auto handle = masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 1, 1 ) );
    ::SendMessageW( editor, WM_CHAR, L'-', 0 );
    bool typedAsData = masked.DisplayText( ) == L"1--X" && masked.Selection( ).Start( ) == 3;
    BOOST_TEST( typedAsData );
    masked.SetSkipLiterals( true );
    masked.SetSelection( Harlinn::Windows::Range( 1, 1 ) );
    ::SendMessageW( editor, WM_CHAR, L'-', 0 );
    bool skipped = masked.DisplayText( ) == L"1--X" && masked.Selection( ).Start( ) == 2;
    BOOST_TEST( skipped );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    masked.GetHandle( );
    bool restored = masked.SkipLiterals( ) && masked.DisplayText( ) == L"1--X" &&
        masked.Controls( ).At( 0 )->Text( ) == L"1--X";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxPromptRoundTripsAndPreservesSelection )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00-00" );
    BOOST_REQUIRE( masked.SetValue( L"12-34" ) );
    masked.SetMask( masked.Mask( ) );
    bool sameMask = masked.Value( ) == L"1234";
    BOOST_TEST( sameMask );
    auto handle = masked.GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 1, 4 ) );
    masked.SetPromptChar( L'*' );
    bool selected = masked.Selection( ).Start( ) == 1 && masked.Selection( ).End( ) == 4 &&
        masked.Value( ) == L"1234" && masked.PromptChar( ) == L'*';
    BOOST_TEST( selected );
    bool partial = masked.SetValue( L"1*-*4" ) && masked.DisplayText( ) == L"1*-*4" &&
        masked.Value( ) == L"14" && !masked.MaskCompleted( );
    BOOST_TEST( partial );
    BOOST_CHECK_THROW( masked.SetPromptChar( L'\n' ), std::invalid_argument );
    bool unchanged = masked.PromptChar( ) == L'*' && masked.DisplayText( ) == L"1*-*4";
    BOOST_TEST( unchanged );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    masked.GetHandle( );
    bool restored = masked.Controls( ).At( 0 )->Text( ) == L"1*-*4" && masked.Value( ) == L"14";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxConfiguresPromptAndSpaceReset )
{
    MaskedTextBox masked;
    masked.SetMask( L"&&#" );
    bool defaults = masked.ResetOnPrompt( ) && masked.ResetOnSpace( );
    BOOST_TEST( defaults );
    bool reset = masked.SetValue( L"_ +" ) && masked.DisplayText( ) == L"__+" &&
        masked.Value( ) == L"+" && !masked.MaskCompleted( );
    BOOST_TEST( reset );
    masked.SetResetOnPrompt( false );
    masked.SetResetOnSpace( false );
    bool literalInput = masked.SetValue( L"_  " ) && masked.Value( ) == L"_  " &&
        masked.MaskCompleted( ) && masked.MaskFull( );
    BOOST_TEST( literalInput );
    masked.SetResetOnPrompt( true );
    masked.SetResetOnSpace( true );
    bool cleared = masked.SetValue( L"_  " ) && masked.Value( ).empty( ) && !masked.MaskFull( );
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxAppliesCaseDirectives )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L">LL-<LL-|LL-\\>0" );
    bool converted = masked.SetValue( L"aBcDeF7" ) && masked.DisplayText( ) == L"AB-cd-eF->7" &&
        masked.Value( ) == L"ABcdeF7" && masked.MaskFull( );
    BOOST_TEST( converted );
    auto handle = masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 0, 1 ) );
    ::SendMessageW( editor, WM_CHAR, L'z', 0 );
    masked.SetSelection( Harlinn::Windows::Range( 3, 4 ) );
    ::SendMessageW( editor, WM_CHAR, L'Z', 0 );
    bool typed = masked.DisplayText( ) == L"ZB-zd-eF->7";
    BOOST_TEST( typed );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    masked.GetHandle( );
    bool restored = masked.DisplayText( ) == L"ZB-zd-eF->7" &&
        masked.Controls( ).At( 0 )->Text( ) == L"ZB-zd-eF->7";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxHandlesNativeEditingAndRecreation )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00-00" );
    auto handle = masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    int rejected = 0;
    int changed = 0;
    masked.OnMaskInputRejected.connect( [&]( MaskedTextBox* ) { ++rejected; } );
    masked.OnValueChanged.connect( [&]( MaskedTextBox* ) { ++changed; } );
    for ( wchar_t character : { L'1', L'2', L'3', L'4' } )
        ::SendMessageW( editor, WM_CHAR, character, 0 );
    bool typed = masked.Value( ) == L"1234" && masked.DisplayText( ) == L"12-34" && changed == 4;
    BOOST_TEST( typed );
    masked.SetSelection( Harlinn::Windows::Range( 0, 1 ) );
    ::SendMessageW( editor, WM_CHAR, L'X', 0 );
    bool unchanged = rejected == 1 && masked.DisplayText( ) == L"12-34" && changed == 4;
    BOOST_TEST( unchanged );
    bool rejectedReplacement = !masked.ReplaceSelection( L"X" ) && masked.Selection( ).Start( ) == 0 &&
        masked.Selection( ).End( ) == 1 && masked.DisplayText( ) == L"12-34" && changed == 4;
    BOOST_TEST( rejectedReplacement );
    ::SendMessageW( editor, WM_KEYDOWN, VK_DELETE, 0 );
    bool removed = masked.DisplayText( ) == L"_2-34" && !masked.MaskCompleted( ) && changed == 5;
    BOOST_TEST( removed );
    ::SendMessageW( editor, WM_CHAR, 26, 0 );
    bool noUndo = masked.DisplayText( ) == L"_2-34" && changed == 5 &&
        ::SendMessageW( editor, EM_CANUNDO, 0, 0 ) == 0;
    BOOST_TEST( noUndo );
    masked.SetReadOnly( true );
    ::SendMessageW( editor, WM_CHAR, L'9', 0 );
    bool readOnly = masked.DisplayText( ) == L"_2-34";
    BOOST_TEST( readOnly );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    masked.GetHandle( );
    bool restored = masked.DisplayText( ) == L"_2-34" && masked.ReadOnly( ) &&
        masked.Controls( ).At( 0 )->Text( ) == L"_2-34";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxReplacesAndDeletesAcrossLiterals )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00-00" );
    BOOST_REQUIRE( masked.SetValue( L"1234" ) );
    masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 1, 4 ) );
    bool replaced = masked.ReplaceSelection( L"9-8" ) && masked.DisplayText( ) == L"19-84" &&
        masked.Selection( ).Start( ) == 4 && masked.Selection( ).End( ) == 4;
    BOOST_TEST( replaced );
    ::SendMessageW( editor, WM_CHAR, VK_BACK, 0 );
    bool firstBackspace = masked.DisplayText( ) == L"19-_4" && masked.Selection( ).Start( ) == 3;
    BOOST_TEST( firstBackspace );
    ::SendMessageW( editor, WM_CHAR, VK_BACK, 0 );
    bool secondBackspace = masked.DisplayText( ) == L"1_-_4" && masked.Selection( ).Start( ) == 1;
    BOOST_TEST( secondBackspace );
    masked.SetSelection( Harlinn::Windows::Range( 0, 5 ) );
    bool allReplaced = masked.ReplaceSelection( L"77-88" ) && masked.DisplayText( ) == L"77-88" &&
        masked.MaskCompleted( ) && masked.MaskFull( );
    BOOST_TEST( allReplaced );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxRetainsReentrantEditorChanges )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    auto handle = masked.GetHandle( );
    auto* editor = static_cast<TextBox*>( masked.Controls( ).At( 0 ) );
    int notifications = 0;
    bool replaced = false;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            masked.SetValue( L"34" );
            masked.SetSelection( Harlinn::Windows::Range( 0, 1 ) );
        }
    } );
    masked.OnValueChanged.connect( [&]( MaskedTextBox* ) { ++notifications; } );
    bool accepted = masked.SetValue( L"12" );
    auto selection = masked.Selection( );
    bool retained = accepted && replaced && masked.Value( ) == L"34" && editor->Text( ) == L"34" &&
        selection.Start( ) == 0 && selection.End( ) == 1 && notifications == 1;
    BOOST_TEST( retained );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    masked.GetHandle( );
    bool restored = masked.Value( ) == L"34" && editor->Text( ) == L"34";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxPreservesReentrantSelectionAndNotification )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    masked.GetHandle( );
    auto* editor = static_cast<TextBox*>( masked.Controls( ).At( 0 ) );
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        masked.SetSelection( Harlinn::Windows::Range( 0, 1 ) );
    } );
    masked.OnValueChanged.connect( [&]( MaskedTextBox* ) { ++notifications; } );
    bool accepted = masked.SetValue( L"12" );
    auto selection = masked.Selection( );
    bool retained = accepted && masked.Value( ) == L"12" && selection.Start( ) == 0 &&
        selection.End( ) == 1 && notifications == 1;
    BOOST_TEST( retained );
    BOOST_REQUIRE( masked.SetValue( L"" ) );
    masked.SetSelection( Harlinn::Windows::Range( 2, 2 ) );
    masked.SetPromptChar( L'*' );
    selection = masked.Selection( );
    bool promptSelection = selection.Start( ) == 0 && selection.End( ) == 1 &&
        editor->Text( ) == L"**" && notifications == 2;
    BOOST_TEST( promptSelection );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxPreservesReentrantValueDuringMaskChange )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    BOOST_REQUIRE( masked.SetValue( L"12" ) );
    masked.GetHandle( );
    auto* editor = static_cast<TextBox*>( masked.Controls( ).At( 0 ) );
    bool replaced = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            masked.SetValue( L"abc" );
        }
    } );
    masked.OnValueChanged.connect( [&]( MaskedTextBox* ) { ++notifications; } );
    masked.SetMask( L"LLL" );
    bool retained = replaced && masked.Value( ) == L"abc" && editor->Text( ) == L"abc" &&
        notifications == 1;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxNotifiesWhenNestedMaskChangeKeepsValueEmpty )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    BOOST_REQUIRE( masked.SetValue( L"12" ) );
    masked.GetHandle( );
    auto* editor = static_cast<TextBox*>( masked.Controls( ).At( 0 ) );
    bool replaced = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            masked.SetMask( L"AAA" );
        }
    } );
    masked.OnValueChanged.connect( [&]( MaskedTextBox* ) { ++notifications; } );
    masked.SetMask( L"LL" );
    bool notified = replaced && masked.Mask( ) == L"AAA" && masked.Value( ).empty( ) &&
        editor->Text( ) == L"___" && notifications == 1;
    BOOST_TEST( notified );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxKeepsNativeTextConsistentWithControlBackspace )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00-00" );
    BOOST_REQUIRE( masked.SetValue( L"1234" ) );
    masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 5, 5 ) );
    BYTE keyboard[256]{ };
    BOOST_REQUIRE( ::GetKeyboardState( keyboard ) != FALSE );
    struct KeyboardGuard
    {
        BYTE state[256];
        ~KeyboardGuard( ) { ::SetKeyboardState( state ); }
    } guard{ };
    for ( size_t i = 0; i < 256; ++i ) guard.state[i] = keyboard[i];
    keyboard[VK_CONTROL] |= 0x80;
    BOOST_REQUIRE( ::SetKeyboardState( keyboard ) != FALSE );
    ::SendMessageW( editor, WM_KEYDOWN, VK_BACK, 0 );
    ::SendMessageW( editor, WM_CHAR, 0x7f, 0 );
    bool synchronized = masked.Controls( ).At( 0 )->Text( ) == masked.DisplayText( );
    BOOST_TEST( synchronized );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxSurvivesDestructionDuringChange )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    auto handle = masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    int notifications = 0;
    bool destroyed = false;
    masked.OnValueChanged.connect( [&]( MaskedTextBox* )
    {
        ++notifications;
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    ::SendMessageW( editor, WM_CHAR, L'5', 0 );
    bool stopped = destroyed && !masked.IsHandleCreated( ) && masked.Value( ) == L"5" &&
        notifications == 1;
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( MaskedTextBoxKeepsValueWhenClipboardIsUnavailable )
{
    Form form;
    MaskedTextBox masked;
    masked.SetParent( &form );
    masked.SetMask( L"00" );
    BOOST_REQUIRE( masked.SetValue( L"12" ) );
    masked.GetHandle( );
    auto editor = masked.Controls( ).At( 0 )->GetHandle( );
    masked.SetSelection( Harlinn::Windows::Range( 0, 2 ) );
    int rejected = 0;
    masked.OnMaskInputRejected.connect( [&]( MaskedTextBox* ) { ++rejected; } );
    BOOST_REQUIRE( ::OpenClipboard( nullptr ) != FALSE );
    struct ClipboardGuard { ~ClipboardGuard( ) { ::CloseClipboard( ); } } guard;
    ::SendMessageW( editor, WM_CUT, 0, 0 );
    ::SendMessageW( editor, WM_PASTE, 0, 0 );
    BYTE keyboard[256]{ };
    BOOST_REQUIRE( ::GetKeyboardState( keyboard ) != FALSE );
    struct KeyboardGuard
    {
        BYTE state[256];
        ~KeyboardGuard( ) { ::SetKeyboardState( state ); }
    } keyboardGuard{ };
    for ( size_t i = 0; i < 256; ++i ) keyboardGuard.state[i] = keyboard[i];
    keyboard[VK_SHIFT] |= 0x80;
    BOOST_REQUIRE( ::SetKeyboardState( keyboard ) != FALSE );
    ::SendMessageW( editor, WM_KEYDOWN, VK_DELETE, 0 );
    ::SendMessageW( editor, WM_KEYDOWN, VK_INSERT, 0 );
    bool preserved = masked.Value( ) == L"12" && masked.DisplayText( ) == L"12" && rejected == 4;
    BOOST_TEST( preserved );
}

BOOST_AUTO_TEST_CASE( NumericUpDownValidatesAndClampsValues )
{
    NumericUpDown numeric;
    int changed = 0;
    numeric.OnValueChanged.connect( [&]( NumericUpDown* ) { ++changed; } );
    bool defaults = numeric.Minimum( ) == 0 && numeric.Maximum( ) == 100 && numeric.Value( ) == 0 &&
        numeric.Increment( ) == 1 && !numeric.IsHandleCreated( );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( numeric.SetRange( 10, 0 ), std::invalid_argument );
    BOOST_CHECK_THROW( numeric.SetValue( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( numeric.SetIncrement( 0 ), std::invalid_argument );
    numeric.SetValue( 50 );
    numeric.SetIncrement( 7 );
    numeric.UpButton( );
    numeric.DownButton( );
    bool stepped = numeric.Value( ) == 50 && changed == 3 && !numeric.IsHandleCreated( );
    BOOST_TEST( stepped );
    numeric.SetRange( -10, 10 );
    bool clamped = numeric.Value( ) == 10 && changed == 4;
    BOOST_TEST( clamped );
    numeric.UpButton( );
    bool noChange = numeric.Value( ) == 10 && changed == 4;
    BOOST_TEST( noChange );
    numeric.SetRange( INT_MIN, INT_MAX );
    numeric.SetValue( INT_MAX );
    numeric.SetIncrement( INT_MAX );
    numeric.UpButton( );
    numeric.DownButton( );
    numeric.DownButton( );
    numeric.DownButton( );
    bool extremes = numeric.Value( ) == INT_MIN;
    BOOST_TEST( extremes );
}

BOOST_AUTO_TEST_CASE( NumericUpDownSuppressesSupersededValueNotification )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    auto handle = numeric.GetHandle( );
    auto* editor = static_cast<TextBox*>( numeric.Controls( ).At( 0 ) );
    bool replaced = false;
    std::vector<int> notifications;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            numeric.SetValue( 34 );
        }
    } );
    numeric.OnValueChanged.connect( [&]( NumericUpDown* sender )
    {
        notifications.push_back( sender->Value( ) );
    } );
    numeric.SetValue( 12 );
    bool retained = replaced && numeric.Value( ) == 34 && editor->Text( ) == L"34" &&
        notifications.size( ) == 1 && notifications[0] == 34;
    BOOST_TEST( retained );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    numeric.GetHandle( );
    bool restored = numeric.Value( ) == 34 && editor->Text( ) == L"34" && notifications.size( ) == 1;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( NumericUpDownNotifiesWhenNestedValueIsUnchanged )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.GetHandle( );
    auto* editor = static_cast<TextBox*>( numeric.Controls( ).At( 0 ) );
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* ) { numeric.SetValue( 12 ); } );
    numeric.OnValueChanged.connect( [&]( NumericUpDown* ) { ++notifications; } );
    numeric.SetValue( 12 );
    bool notified = numeric.Value( ) == 12 && editor->Text( ) == L"12" && notifications == 1;
    BOOST_TEST( notified );
}

BOOST_AUTO_TEST_CASE( NumericUpDownEditsAndRestoresNativeControls )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.SetRange( -100, 100 );
    numeric.SetIncrement( 5 );
    int invalid = 0;
    int changed = 0;
    numeric.OnInvalidInput.connect( [&]( NumericUpDown* ) { ++invalid; } );
    numeric.OnValueChanged.connect( [&]( NumericUpDown* ) { ++changed; } );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    auto buttons = ::FindWindowExW( handle, nullptr, UPDOWN_CLASSW, nullptr );
    BOOST_REQUIRE( buttons != nullptr );
    MSG enter{ };
    enter.message = WM_KEYDOWN;
    enter.wParam = VK_RETURN;
    bool wantsEnter = ( ::SendMessageW( editor, WM_GETDLGCODE, 0,
        reinterpret_cast<LPARAM>( &enter ) ) & DLGC_WANTMESSAGE ) != 0;
    BOOST_TEST( wantsEnter );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"-42" ) != FALSE );
    bool committed = numeric.CommitEdit( ) && numeric.Value( ) == -42 && changed == 1;
    BOOST_TEST( committed );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"999" ) != FALSE );
    ::SendMessageW( editor, WM_KEYDOWN, VK_RETURN, 0 );
    bool limited = numeric.Value( ) == 100 && changed == 2;
    BOOST_TEST( limited );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"2147483648" ) != FALSE );
    bool rejected = !numeric.CommitEdit( ) && numeric.Value( ) == 100 && invalid == 1 &&
        numeric.Controls( ).At( 0 )->Text( ) == L"100";
    BOOST_TEST( rejected );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"-" ) != FALSE );
    numeric.DownButton( );
    bool noStep = numeric.Value( ) == 100 && invalid == 2;
    BOOST_TEST( noStep );
    ::SendMessageW( editor, WM_KEYDOWN, VK_DOWN, 0 );
    bool arrow = numeric.Value( ) == 95 && changed == 3;
    BOOST_TEST( arrow );
    NMUPDOWN change{ };
    change.hdr.hwndFrom = buttons;
    change.hdr.code = UDN_DELTAPOS;
    change.iDelta = 1;
    auto result = ::SendMessageW( handle, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &change ) );
    bool button = result == 1 && numeric.Value( ) == 100 && changed == 4;
    BOOST_TEST( button );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool offline = !numeric.IsHandleCreated( ) && numeric.Value( ) == 100;
    BOOST_TEST( offline );
    handle = numeric.GetHandle( );
    bool restored = numeric.Value( ) == 100 && numeric.Controls( ).At( 0 )->Text( ) == L"100" &&
        ::FindWindowExW( handle, nullptr, UPDOWN_CLASSW, nullptr ) != nullptr;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( NumericUpDownNativeButtonsWorkWhenReadOnly )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.SetReadOnly( true );
    numeric.SetValue( 50 );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    auto buttons = ::FindWindowExW( handle, nullptr, UPDOWN_CLASSW, nullptr );
    BOOST_REQUIRE( buttons != nullptr );
    RECT rect{ };
    BOOST_REQUIRE( ::GetClientRect( buttons, &rect ) != FALSE );
    bool sized = rect.right > 0 && rect.bottom > 3 && numeric.ReadOnly( ) &&
        ( ::GetWindowLongPtrW( editor, GWL_STYLE ) & ES_READONLY ) != 0;
    BOOST_REQUIRE( sized );
    const auto point = MAKELPARAM( rect.right / 2, rect.bottom / 4 );
    ::SendMessageW( buttons, WM_LBUTTONDOWN, MK_LBUTTON, point );
    ::SendMessageW( buttons, WM_LBUTTONUP, 0, point );
    bool incremented = numeric.Value( ) == 51;
    BOOST_TEST( incremented );
    const auto down = MAKELPARAM( rect.right / 2, rect.bottom * 3 / 4 );
    ::SendMessageW( buttons, WM_LBUTTONDOWN, MK_LBUTTON, down );
    ::SendMessageW( buttons, WM_LBUTTONUP, 0, down );
    bool decremented = numeric.Value( ) == 50;
    BOOST_TEST( decremented );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    numeric.GetHandle( );
    bool restored = numeric.ReadOnly( ) && numeric.Value( ) == 50;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( NumericUpDownHandlesIntegerBoundariesAndFocusLoss )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.SetRange( INT_MIN, INT_MAX );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    int invalid = 0;
    numeric.OnInvalidInput.connect( [&]( NumericUpDown* ) { ++invalid; } );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"-2147483648" ) != FALSE );
    ::SendMessageW( editor, WM_KILLFOCUS, 0, 0 );
    bool minimum = numeric.Value( ) == INT_MIN;
    BOOST_TEST( minimum );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"+2147483647" ) != FALSE );
    bool maximum = numeric.CommitEdit( ) && numeric.Value( ) == INT_MAX;
    BOOST_TEST( maximum );
    for ( auto text : { L"-2147483649", L" 1", L"1.0", L"", L"+" } )
    {
        BOOST_REQUIRE( ::SetWindowTextW( editor, text ) != FALSE );
        bool rejected = !numeric.CommitEdit( ) && numeric.Value( ) == INT_MAX &&
            numeric.Controls( ).At( 0 )->Text( ) == L"2147483647";
        BOOST_TEST( rejected );
    }
    bool reported = invalid == 5;
    BOOST_TEST( reported );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( NumericUpDownSelectionAndUndoSurviveCommit )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.SetValue( 12 );
    numeric.SelectAll( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    auto selection = numeric.Selection( );
    bool selected = selection.Start( ) == 0 && selection.End( ) == 2;
    BOOST_TEST( selected );
    ::SendMessageW( editor, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>( L"42" ) );
    numeric.SetSelection( Harlinn::Windows::Range( 1, 1 ) );
    bool committed = numeric.CommitEdit( ) && numeric.Value( ) == 42;
    BOOST_TEST( committed );
    selection = numeric.Selection( );
    bool preserved = selection.Start( ) == 1 && selection.End( ) == 1 &&
        ::SendMessageW( editor, EM_CANUNDO, 0, 0 ) != 0;
    BOOST_TEST( preserved );
    bool undone = ::SendMessageW( editor, EM_UNDO, 0, 0 ) != 0 &&
        numeric.Controls( ).At( 0 )->Text( ) == L"12" && numeric.Value( ) == 42;
    BOOST_TEST( undone );
    bool recommitted = numeric.CommitEdit( ) && numeric.Value( ) == 12;
    BOOST_TEST( recommitted );
}

BOOST_AUTO_TEST_CASE( NumericUpDownParticipatesInTabNavigation )
{
    Form form;
    Button before;
    NumericUpDown numeric;
    Button after;
    before.SetParent( &form );
    numeric.SetParent( &form );
    after.SetParent( &form );
    auto formHandle = form.GetHandle( );
    auto beforeHandle = before.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    auto afterHandle = after.GetHandle( );
    auto next = ::GetNextDlgTabItem( formHandle, beforeHandle, FALSE );
    auto following = ::GetNextDlgTabItem( formHandle, next, FALSE );
    bool navigated = ( next == editor && following == afterHandle ) ||
        ( next == afterHandle && following == editor );
    BOOST_TEST( navigated );
    numeric.FocusEditor( );
    bool focused = ::GetFocus( ) == editor;
    BOOST_TEST( focused );
}

BOOST_AUTO_TEST_CASE( NumericUpDownAccumulatesMouseWheelInput )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    numeric.SetValue( 50 );
    numeric.SetIncrement( 5 );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    auto wheel = [&editor]( short delta )
    {
        ::SendMessageW( editor, WM_MOUSEWHEEL, MAKEWPARAM( 0, static_cast<WORD>( delta ) ), 0 );
    };
    wheel( 60 );
    bool partial = numeric.Value( ) == 50;
    BOOST_TEST( partial );
    wheel( 60 );
    bool increased = numeric.Value( ) == 55;
    BOOST_TEST( increased );
    wheel( -240 );
    bool decreased = numeric.Value( ) == 45;
    BOOST_TEST( decreased );
    numeric.SetReadOnly( true );
    wheel( 120 );
    bool readOnlyStepped = numeric.Value( ) == 50;
    BOOST_TEST( readOnlyStepped );
    wheel( 60 );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    numeric.GetHandle( );
    editor = numeric.Controls( ).At( 0 )->GetHandle( );
    wheel( 60 );
    bool reset = numeric.Value( ) == 50;
    BOOST_TEST( reset );
}

BOOST_AUTO_TEST_CASE( NumericUpDownWheelStopsWhenHandleIsDestroyed )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    int notifications = 0;
    bool destroyed = false;
    numeric.OnValueChanged.connect( [&]( NumericUpDown* )
    {
        ++notifications;
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    ::SendMessageW( editor, WM_MOUSEWHEEL, MAKEWPARAM( 0, 3 * WHEEL_DELTA ), 0 );
    bool stopped = destroyed && !numeric.IsHandleCreated( ) && numeric.Value( ) == 1 &&
        notifications == 1;
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( NumericUpDownWheelStopsWhenCommitDestroysHandle )
{
    Form form;
    NumericUpDown numeric;
    numeric.SetParent( &form );
    auto handle = numeric.GetHandle( );
    auto editor = numeric.Controls( ).At( 0 )->GetHandle( );
    ::SetWindowTextW( editor, L"5" );
    int notifications = 0;
    bool destroyed = false;
    numeric.OnValueChanged.connect( [&]( NumericUpDown* )
    {
        ++notifications;
        if ( notifications == 1 ) destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    ::SendMessageW( editor, WM_MOUSEWHEEL, MAKEWPARAM( 0, 3 * WHEEL_DELTA ), 0 );
    bool stopped = destroyed && !numeric.IsHandleCreated( ) && numeric.Value( ) == 5 &&
        notifications == 1;
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( NumericUpDownRejectsNativeSubclassing )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 40,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    NumericUpDown numeric;
    BOOST_CHECK_THROW( numeric.SubClass( handle ), std::logic_error );
    bool unattached = !numeric.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( unattached );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( DomainUpDownNavigatesAndUpdatesItems )
{
    DomainUpDown domain;
    int changed = 0;
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++changed; } );
    domain.AddItem( L"Alpha" );
    domain.AddItem( L"Beta" );
    domain.AddItem( L"Alpha" );
    bool defaults = domain.ItemCount( ) == 3 && domain.ItemAt( 1 ) == L"Beta" &&
        domain.SelectedIndex( ) == -1 && !domain.IsHandleCreated( );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( domain.ItemAt( 3 ), std::out_of_range );
    BOOST_CHECK_THROW( domain.SetSelectedIndex( -2 ), std::out_of_range );
    BOOST_CHECK_THROW( domain.RemoveAt( 3 ), std::out_of_range );
    BOOST_CHECK_THROW( domain.AddItem( WideString( L"a\0b", 3 ) ), std::invalid_argument );
    BOOST_CHECK_THROW( domain.SetEditorText( WideString( L"a\0b", 3 ) ), std::invalid_argument );
    domain.DownButton( );
    domain.DownButton( );
    domain.DownButton( );
    bool navigated = domain.SelectedIndex( ) == 2 && changed == 3;
    BOOST_TEST( navigated );
    bool duplicate = domain.CommitEdit( ) && domain.SelectedIndex( ) == 2 && changed == 3;
    BOOST_TEST( duplicate );
    domain.DownButton( );
    bool clamped = domain.SelectedIndex( ) == 2 && changed == 3;
    BOOST_TEST( clamped );
    domain.SetWrap( true );
    domain.DownButton( );
    domain.UpButton( );
    bool wrapped = domain.SelectedIndex( ) == 2 && changed == 5;
    BOOST_TEST( wrapped );
    domain.RemoveAt( 0 );
    bool shifted = domain.SelectedIndex( ) == 1 && domain.ItemAt( 1 ) == L"Alpha" && changed == 6;
    BOOST_TEST( shifted );
    domain.RemoveAt( 1 );
    bool removed = domain.SelectedIndex( ) == -1 && changed == 7;
    BOOST_TEST( removed );
    domain.SetSelectedIndex( 0 );
    domain.ClearItems( );
    bool cleared = domain.ItemCount( ) == 0 && domain.SelectedIndex( ) == -1 && changed == 9;
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( DomainUpDownInsertsItemsAndPreservesSelection )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    int notifications = 0;
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.InsertItem( 0, L"First" );
    domain.InsertItem( 1, L"Third" );
    domain.InsertItem( 1, L"Second" );
    bool ordered = domain.ItemCount( ) == 3 && domain.ItemAt( 0 ) == L"First" &&
        domain.ItemAt( 1 ) == L"Second" && domain.ItemAt( 2 ) == L"Third" &&
        domain.SelectedIndex( ) == -1 && notifications == 0;
    BOOST_TEST( ordered );
    BOOST_CHECK_THROW( domain.InsertItem( 4, L"invalid" ), std::out_of_range );
    BOOST_CHECK_THROW( domain.InsertItem( 0, WideString( L"a\0b", 3 ) ), std::invalid_argument );
    bool unchanged = domain.ItemCount( ) == 3 && domain.SelectedIndex( ) == -1;
    BOOST_TEST( unchanged );
    domain.SetSelectedIndex( 1 );
    auto handle = domain.GetHandle( );
    BOOST_REQUIRE( domain.SetEditorText( L"pending" ) );
    domain.InsertItem( 3, L"Later" );
    bool afterSelection = domain.SelectedIndex( ) == 1 && notifications == 1 &&
        domain.EditorText( ) == L"pending";
    BOOST_TEST( afterSelection );
    domain.InsertItem( 1, L"Before" );
    auto selected = domain.SelectedItem( );
    bool shifted = domain.SelectedIndex( ) == 2 && selected.has_value( ) &&
        *selected == L"Second" && domain.EditorText( ) == L"pending" && notifications == 2;
    BOOST_TEST( shifted );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    domain.GetHandle( );
    bool restored = domain.SelectedIndex( ) == 2 && domain.EditorText( ) == L"Second" &&
        notifications == 2;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DomainUpDownInsertionSupersedesSelectionNotification )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool inserted = false;
    std::vector<int> notifications;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !inserted )
        {
            inserted = true;
            domain.InsertItem( 0, L"New" );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* sender )
    {
        notifications.push_back( sender->SelectedIndex( ) );
    } );
    domain.SetSelectedIndex( 1 );
    auto selected = domain.SelectedItem( );
    bool retained = inserted && domain.SelectedIndex( ) == 2 && selected.has_value( ) &&
        *selected == L"Second" && domain.EditorText( ) == L"Second" &&
        notifications.size( ) == 1 && notifications[0] == 2;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( DomainUpDownReplacesItemsAndUpdatesSelectedText )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.SetSelectedIndex( 0 );
    auto handle = domain.GetHandle( );
    int notifications = 0;
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    BOOST_REQUIRE( domain.SetEditorText( L"pending" ) );
    domain.SetItemAt( 1, L"Other" );
    domain.SetItemAt( 0, L"First" );
    bool preserved = domain.ItemAt( 1 ) == L"Other" && domain.EditorText( ) == L"pending" &&
        domain.SelectedIndex( ) == 0 && notifications == 0;
    BOOST_TEST( preserved );
    BOOST_CHECK_THROW( domain.SetItemAt( 2, L"invalid" ), std::out_of_range );
    BOOST_CHECK_THROW( domain.SetItemAt( 0, WideString( L"a\0b", 3 ) ), std::invalid_argument );
    bool rejected = domain.ItemAt( 0 ) == L"First" && domain.EditorText( ) == L"pending";
    BOOST_TEST( rejected );
    domain.SetItemAt( 0, L"Replacement" );
    auto selected = domain.SelectedItem( );
    bool replaced = selected.has_value( ) && *selected == L"Replacement" &&
        domain.EditorText( ) == L"Replacement" && domain.SelectedIndex( ) == 0 &&
        notifications == 0;
    BOOST_TEST( replaced );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    domain.GetHandle( );
    bool restored = domain.EditorText( ) == L"Replacement" && domain.ItemAt( 1 ) == L"Other";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DomainUpDownRetainsSelectionChangedDuringItemReplacement )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.SetSelectedIndex( 0 );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool replaced = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            domain.SetSelectedIndex( 1 );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.SetItemAt( 0, L"New" );
    bool retained = replaced && domain.ItemAt( 0 ) == L"New" && domain.SelectedIndex( ) == 1 &&
        domain.EditorText( ) == L"Second" && notifications == 1;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSelectsItemsByText )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"" );
    domain.AddItem( L"Alpha" );
    domain.AddItem( L"Alpha" );
    int notifications = 0;
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    bool initiallyEmpty = !domain.SelectedItem( ).has_value( );
    BOOST_TEST( initiallyEmpty );
    domain.SetSelectedItem( WideString( L"" ) );
    auto selected = domain.SelectedItem( );
    bool emptyItem = selected.has_value( ) && selected->empty( ) &&
        domain.SelectedIndex( ) == 0 && notifications == 1;
    BOOST_TEST( emptyItem );
    domain.SetSelectedIndex( 2 );
    domain.SetSelectedItem( WideString( L"Alpha" ) );
    selected = domain.SelectedItem( );
    bool firstDuplicate = selected.has_value( ) && *selected == L"Alpha" &&
        domain.SelectedIndex( ) == 1 && notifications == 3;
    BOOST_TEST( firstDuplicate );
    auto handle = domain.GetHandle( );
    BOOST_REQUIRE( domain.SetEditorText( L"pending" ) );
    domain.SetSelectedItem( WideString( L"alpha" ) );
    bool missingUnchanged = domain.SelectedIndex( ) == 1 && domain.EditorText( ) == L"pending" &&
        notifications == 3;
    BOOST_TEST( missingUnchanged );
    domain.SetSelectedItem( WideString( L"Alpha" ) );
    bool sameItemRestoresText = domain.EditorText( ) == L"Alpha" && notifications == 3;
    BOOST_TEST( sameItemRestoresText );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    domain.GetHandle( );
    bool restored = domain.SelectedItem( ).has_value( ) && *domain.SelectedItem( ) == L"Alpha" &&
        domain.EditorText( ) == L"Alpha";
    BOOST_TEST( restored );
    domain.SetSelectedItem( std::nullopt );
    bool cleared = !domain.SelectedItem( ).has_value( ) && domain.SelectedIndex( ) == -1 &&
        domain.EditorText( ).empty( ) && notifications == 4;
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSuppressesSupersededSelectionNotifications )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.AddItem( L"Third" );
    auto handle = domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool replaced = false;
    std::vector<int> notifications;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            domain.SetSelectedIndex( 2 );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* sender )
    {
        notifications.push_back( sender->SelectedIndex( ) );
    } );
    domain.SetSelectedIndex( 1 );
    bool retained = replaced && domain.SelectedIndex( ) == 2 && editor->Text( ) == L"Third" &&
        notifications.size( ) == 1 && notifications[0] == 2;
    BOOST_TEST( retained );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    domain.GetHandle( );
    bool restored = domain.SelectedIndex( ) == 2 && editor->Text( ) == L"Third" &&
        notifications.size( ) == 1;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSuppressesSupersededClearNotification )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.SetSelectedIndex( 0 );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool replaced = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            domain.AddItem( L"Replacement" );
            domain.SetSelectedIndex( 0 );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.ClearItems( );
    bool retained = replaced && domain.ItemCount( ) == 1 && domain.SelectedIndex( ) == 0 &&
        editor->Text( ) == L"Replacement" && notifications == 1;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSuppressesSupersededRemovalNotification )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.SetSelectedIndex( 0 );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool replaced = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            domain.SetSelectedIndex( 0 );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.RemoveAt( 0 );
    bool retained = replaced && domain.ItemCount( ) == 1 && domain.SelectedIndex( ) == 0 &&
        editor->Text( ) == L"Second" && notifications == 1;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( DomainUpDownNotifiesWhenNestedSelectionIsUnchanged )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* ) { domain.SetSelectedIndex( 0 ); } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.SetSelectedIndex( 0 );
    bool notified = domain.SelectedIndex( ) == 0 && editor->Text( ) == L"First" &&
        notifications == 1;
    BOOST_TEST( notified );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSuppressesSelectionSupersededByCommit )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool replaced = false;
    bool committed = false;
    int notifications = 0;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !replaced )
        {
            replaced = true;
            domain.SetEditorText( L"First" );
            committed = domain.CommitEdit( );
        }
    } );
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* ) { ++notifications; } );
    domain.SetSelectedIndex( 1 );
    bool retained = replaced && committed && domain.SelectedIndex( ) == 0 &&
        editor->Text( ) == L"First" && notifications == 1;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( DomainUpDownSupportsNativeEditingAndRecreation )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.SetSelectedIndex( 0 );
    BOOST_REQUIRE( domain.SetEditorText( L"offline" ) );
    auto handle = domain.GetHandle( );
    bool offlinePreserved = domain.EditorText( ) == L"offline" && domain.SelectedIndex( ) == 0;
    BOOST_TEST( offlinePreserved );
    auto editor = domain.Controls( ).At( 0 )->GetHandle( );
    auto buttons = ::FindWindowExW( handle, nullptr, UPDOWN_CLASSW, nullptr );
    BOOST_REQUIRE( buttons != nullptr );
    bool textSet = domain.SetEditorText( L"Second" );
    BOOST_REQUIRE( textSet );
    domain.SetSelection( Harlinn::Windows::Range( 1, 3 ) );
    auto selection = domain.Selection( );
    bool pending = domain.EditorText( ) == L"Second" && domain.SelectedIndex( ) == 0 &&
        selection.Start( ) == 1 && selection.End( ) == 3;
    BOOST_TEST( pending );
    ::SendMessageW( editor, WM_KEYDOWN, VK_RETURN, 0 );
    bool committed = domain.SelectedIndex( ) == 1;
    BOOST_TEST( committed );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"unmatched" ) != FALSE );
    bool unmatched = !domain.CommitEdit( ) && domain.SelectedIndex( ) == -1 &&
        domain.Controls( ).At( 0 )->Text( ) == L"unmatched";
    BOOST_TEST( unmatched );
    ::SendMessageW( editor, WM_KEYDOWN, VK_DOWN, 0 );
    bool selected = domain.SelectedIndex( ) == 0 && domain.Controls( ).At( 0 )->Text( ) == L"First";
    BOOST_TEST( selected );
    domain.SetReadOnly( true );
    RECT rect{ };
    BOOST_REQUIRE( ::GetClientRect( buttons, &rect ) != FALSE );
    const auto down = MAKELPARAM( rect.right / 2, rect.bottom * 3 / 4 );
    ::SendMessageW( buttons, WM_LBUTTONDOWN, MK_LBUTTON, down );
    ::SendMessageW( buttons, WM_LBUTTONUP, 0, down );
    bool stepped = domain.SelectedIndex( ) == 1 && domain.ReadOnly( );
    BOOST_TEST( stepped );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    handle = domain.GetHandle( );
    bool restored = domain.SelectedIndex( ) == 1 && domain.Controls( ).At( 0 )->Text( ) == L"Second" &&
        ::FindWindowExW( handle, nullptr, UPDOWN_CLASSW, nullptr ) != nullptr;
    BOOST_TEST( restored );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    BOOST_REQUIRE( domain.SetEditorText( L"after destruction" ) );
    domain.GetHandle( );
    bool replacedOffline = domain.EditorText( ) == L"after destruction" && domain.SelectedIndex( ) == 1;
    BOOST_TEST( replacedOffline );
}

BOOST_AUTO_TEST_CASE( DomainUpDownDiscardsTextWhenEditorCallbackDestroysHandle )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"Selected" );
    domain.SetSelectedIndex( 0 );
    auto handle = domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool destroyed = false;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !destroyed ) destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    bool textSet = domain.SetEditorText( L"pending" );
    bool wasDestroyed = textSet && destroyed && !domain.IsHandleCreated( );
    BOOST_TEST( wasDestroyed );
    domain.GetHandle( );
    bool restored = domain.SelectedIndex( ) == 0 && domain.EditorText( ) == L"Selected";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DomainUpDownPreservesOfflineTextSetDuringEditorCallback )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"Selected" );
    domain.SetSelectedIndex( 0 );
    auto handle = domain.GetHandle( );
    auto* editor = static_cast<TextBox*>( domain.Controls( ).At( 0 ) );
    bool destroyed = false;
    bool offlineSet = false;
    editor->OnTextChanged.connect( [&]( TextBox* )
    {
        if ( !destroyed )
        {
            destroyed = ::DestroyWindow( handle ) != FALSE;
            if ( destroyed ) offlineSet = domain.SetEditorText( L"offline replacement" );
        }
    } );
    bool textSet = domain.SetEditorText( L"pending" );
    bool cached = textSet && destroyed && offlineSet && !domain.IsHandleCreated( ) &&
        domain.EditorText( ) == L"offline replacement";
    BOOST_TEST( cached );
    domain.GetHandle( );
    bool restored = domain.SelectedIndex( ) == 0 && domain.EditorText( ) == L"offline replacement";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DomainUpDownWheelStopsWhenCommitDestroysHandle )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.SetSelectedIndex( 0 );
    auto handle = domain.GetHandle( );
    auto editor = domain.Controls( ).At( 0 )->GetHandle( );
    BOOST_REQUIRE( ::SetWindowTextW( editor, L"Second" ) != FALSE );
    int notifications = 0;
    bool destroyed = false;
    domain.OnSelectedItemChanged.connect( [&]( DomainUpDown* )
    {
        ++notifications;
        if ( notifications == 1 ) destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    ::SendMessageW( editor, WM_MOUSEWHEEL, MAKEWPARAM( 0, 3 * WHEEL_DELTA ), 0 );
    bool stopped = destroyed && !domain.IsHandleCreated( ) && domain.SelectedIndex( ) == 1 &&
        notifications == 1;
    BOOST_TEST( stopped );
}

BOOST_AUTO_TEST_CASE( DomainUpDownAccumulatesWheelAndResetsOnDestroy )
{
    Form form;
    DomainUpDown domain;
    domain.SetParent( &form );
    domain.AddItem( L"First" );
    domain.AddItem( L"Second" );
    domain.AddItem( L"Third" );
    domain.SetSelectedIndex( 1 );
    auto handle = domain.GetHandle( );
    auto editor = domain.Controls( ).At( 0 )->GetHandle( );
    auto wheel = [&]( short delta )
    {
        ::SendMessageW( editor, WM_MOUSEWHEEL, MAKEWPARAM( 0, static_cast<WORD>( delta ) ), 0 );
    };
    wheel( 60 );
    bool partial = domain.SelectedIndex( ) == 1;
    BOOST_TEST( partial );
    wheel( 60 );
    bool up = domain.SelectedIndex( ) == 0;
    BOOST_TEST( up );
    wheel( -240 );
    bool down = domain.SelectedIndex( ) == 2;
    BOOST_TEST( down );
    wheel( 60 );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    domain.GetHandle( );
    editor = domain.Controls( ).At( 0 )->GetHandle( );
    wheel( 60 );
    bool reset = domain.SelectedIndex( ) == 2;
    BOOST_TEST( reset );
}

BOOST_AUTO_TEST_CASE( DomainUpDownRejectsNativeSubclassing )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 40,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    DomainUpDown domain;
    BOOST_CHECK_THROW( domain.SubClass( handle ), std::logic_error );
    bool unattached = !domain.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( unattached );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( RichTextBoxStreamsAndRestoresDocument )
{
    Form form;
    RichTextBox editor;
    editor.SetParent( &form );
    editor.SetReadOnly( true );
    bool cached = !editor.IsHandleCreated( ) && editor.ReadOnly( );
    BOOST_TEST( cached );
    bool plain = editor.SetText( L"old text" );
    BOOST_REQUIRE( plain );
    const std::string input = "{\\rtf1\\ansi plain \\b bold\\b0  text}";
    editor.SetRtf( input );
    auto handle = editor.GetHandle( );
    auto rtf = editor.Rtf( );
    bool loaded = editor.Text( ) == L"plain bold text" && rtf.find( "\\b " ) != std::string::npos &&
        editor.ReadOnly( );
    BOOST_TEST( loaded );
    editor.SetRtf( rtf );
    bool roundTrip = editor.Text( ) == L"plain bold text" && editor.ReadOnly( );
    BOOST_TEST( roundTrip );
    BOOST_CHECK_THROW( editor.SetRtf( "not rtf" ), std::invalid_argument );
    BOOST_CHECK_THROW( editor.SetRtf( std::string( "{\\rtf\0bad", 9 ) ), std::invalid_argument );
    bool unchanged = editor.Text( ) == L"plain bold text";
    BOOST_TEST( unchanged );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool saved = !editor.IsHandleCreated( ) && editor.ReadOnly( ) && editor.Text( ) == L"plain bold text";
    BOOST_TEST( saved );
    handle = editor.GetHandle( );
    auto restoredRtf = editor.Rtf( );
    bool restored = editor.Text( ) == L"plain bold text" &&
        restoredRtf.find( "\\b " ) != std::string::npos && editor.ReadOnly( );
    BOOST_TEST( restored );
    editor.SetReadOnly( false );
    bool writable = !editor.ReadOnly( );
    BOOST_TEST( writable );
}

BOOST_AUTO_TEST_CASE( RichTextBoxHandlesOfflinePlainTextAndLongDocuments )
{
    Form form;
    RichTextBox editor;
    editor.SetParent( &form );
    std::string input = "{\\rtf1\\ansi " + std::string( 50000, 'x' ) + "}";
    editor.SetRtf( input );
    bool longText = editor.Text( ).size( ) == 50000 && editor.Rtf( ).size( ) > 50000;
    BOOST_TEST( longText );
    editor.SetSelection( Harlinn::Windows::Range( 0, 50000 ) );
    const auto selectedRtf = editor.SelectedRtf( );
    ::SendMessageW( editor.GetHandle( ), EM_EXLIMITTEXT, 0, 100000 );
    editor.SetSelectedRtf( selectedRtf );
    bool selectionRoundTrip = editor.Text( ).size( ) == 50000 && selectedRtf.size( ) > 50000;
    BOOST_TEST( selectionRoundTrip );
    auto handle = editor.GetHandle( );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool cleared = editor.SetText( L"" );
    BOOST_REQUIRE( cleared );
    handle = editor.GetHandle( );
    bool empty = editor.Text( ).empty( );
    BOOST_TEST( empty );
    editor.SetRtf( "{\\rtf1\\ansi \\b old}" );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    Control& base = editor;
    bool assigned = base.SetText( L"replacement" );
    BOOST_REQUIRE( assigned );
    editor.GetHandle( );
    bool replaced = editor.Text( ) == L"replacement";
    BOOST_TEST( replaced );
}

BOOST_AUTO_TEST_CASE( RichTextBoxRejectsNativeSubclassing )
{
    HWND handle = ::CreateWindowExW( 0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 40,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    RichTextBox editor;
    BOOST_CHECK_THROW( editor.SubClass( handle ), std::logic_error );
    bool unattached = !editor.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( unattached );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
}

BOOST_AUTO_TEST_CASE( RichTextBoxKeepsReentrantOfflineText )
{
    Form form;
    RichTextBox editor;
    editor.SetParent( &form );
    auto handle = editor.GetHandle( );
    ReentrantRichTextImport state{ &editor };
    BOOST_REQUIRE( ::SetWindowSubclass( handle, DestroyRichTextAfterImport, 1,
        reinterpret_cast<DWORD_PTR>( &state ) ) != FALSE );
    editor.SetRtf( "{\\rtf1\\ansi imported}" );
    bool callbackRan = state.destroyed && state.assigned && !editor.IsHandleCreated( );
    BOOST_REQUIRE( callbackRan );
    bool cached = editor.Text( ) == L"offline replacement";
    BOOST_TEST( cached );
    editor.GetHandle( );
    bool restored = editor.Text( ) == L"offline replacement";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( RichTextBoxTransfersSelectedRtf )
{
    Form form;
    RichTextBox source;
    RichTextBox destination;
    source.SetParent( &form );
    destination.SetParent( &form );
    source.SetRtf( "{\\rtf1\\ansi a \\b bold\\b0  z}" );
    source.SetSelection( Harlinn::Windows::Range( 2, 6 ) );
    const auto selectedRtf = source.SelectedRtf( );
    bool selectionPreserved = source.SelectedText( ) == L"bold" && source.SelectionBold( ) == true &&
        selectedRtf.starts_with( "{\\rtf" ) && selectedRtf.find( '\0' ) == std::string::npos;
    BOOST_TEST( selectionPreserved );
    destination.SetRtf( "{\\rtf1\\ansi before after}" );
    destination.SetSelection( Harlinn::Windows::Range( 7, 12 ) );
    BOOST_CHECK_THROW( destination.SetSelectedRtf( "invalid" ), std::invalid_argument );
    BOOST_CHECK_THROW( destination.SetSelectedRtf( std::string( "{\\rtf\0bad", 9 ) ),
        std::invalid_argument );
    bool unchanged = destination.Text( ) == L"before after" && destination.SelectedText( ) == L"after";
    BOOST_TEST( unchanged );
    destination.SetSelectedRtf( selectedRtf );
    bool replaced = destination.Text( ) == L"before bold";
    BOOST_TEST( replaced );
    destination.SetSelection( Harlinn::Windows::Range( 7, 11 ) );
    bool formatted = destination.SelectedText( ) == L"bold" && destination.SelectionBold( ) == true;
    BOOST_TEST( formatted );
    destination.SetSelection( Harlinn::Windows::Range( 0, 6 ) );
    bool prefixUnchanged = destination.SelectedText( ) == L"before" && destination.SelectionBold( ) == false;
    BOOST_TEST( prefixUnchanged );
    destination.SetSelection( Harlinn::Windows::Range( 11, 11 ) );
    destination.SetSelectedRtf( "{\\rtf1\\ansi !}" );
    bool inserted = destination.Text( ) == L"before bold!";
    BOOST_TEST( inserted );
    destination.SetReadOnly( true );
    destination.SetSelection( Harlinn::Windows::Range( 0, 6 ) );
    destination.SetSelectedRtf( "{\\rtf1\\ansi after}" );
    bool readOnlyReplacement = destination.ReadOnly( ) && destination.Text( ) == L"after bold!";
    BOOST_TEST( readOnlyReplacement );
}

BOOST_AUTO_TEST_CASE( RichTextBoxSelectionAndFormatting )
{
    Form form;
    RichTextBox editor;
    editor.SetParent( &form );
    editor.SetRtf( "{\\rtf1\\ansi first\\par second\\par third}" );
    editor.SetSelection( Harlinn::Windows::Range( 6, 12 ) );
    auto selection = editor.Selection( );
    bool selected = selection.Start( ) == 6 && selection.End( ) == 12 &&
        editor.SelectedText( ) == L"second";
    BOOST_TEST( selected );
    editor.SetSelectionBold( true );
    bool bold = editor.SelectionBold( ) == true;
    BOOST_TEST( bold );
    editor.SelectAll( );
    bool mixed = !editor.SelectionBold( ).has_value( );
    BOOST_TEST( mixed );
    bool allText = editor.SelectedText( ) == L"first\rsecond\rthird";
    BOOST_TEST( allText );
    editor.SetSelection( Harlinn::Windows::Range( 6, 12 ) );
    editor.SetSelectedText( L"middle" );
    bool replaced = editor.Text( ) == L"first\r\nmiddle\r\nthird";
    BOOST_TEST( replaced );
    bool undone = editor.CanUndo( ) && editor.Undo( ) && editor.CanRedo( ) &&
        editor.Text( ) == L"first\r\nsecond\r\nthird";
    BOOST_TEST( undone );
    bool redone = editor.Redo( ) && editor.Text( ) == L"first\r\nmiddle\r\nthird";
    BOOST_TEST( redone );
    editor.ClearUndo( );
    bool historyCleared = !editor.CanUndo( ) && !editor.CanRedo( ) && !editor.Undo( ) && !editor.Redo( );
    BOOST_TEST( historyCleared );
    BOOST_CHECK_THROW( editor.SetSelectedText( WideString( L"a\0b", 3 ) ), std::invalid_argument );
    BOOST_CHECK_THROW( editor.SetSelection( Harlinn::Windows::Range( 0, UINT_MAX ) ), std::out_of_range );
    editor.SetSelection( Harlinn::Windows::Range( 999, 1000 ) );
    selection = editor.Selection( );
    bool clamped = selection.Start( ) == 18 && selection.End( ) == 18 && editor.SelectedText( ).empty( );
    BOOST_TEST( clamped );
    auto handle = editor.GetHandle( );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    editor.SetSelection( Harlinn::Windows::Range( 6, 12 ) );
    bool persisted = editor.SelectedText( ) == L"middle" && editor.SelectionBold( ) == true;
    BOOST_TEST( persisted );
    editor.SetSelectionBold( false );
    bool unbold = editor.SelectionBold( ) == false;
    BOOST_TEST( unbold );
}

BOOST_AUTO_TEST_CASE( TextBoxPropertiesAndNativeChanges )
{
    Form form;
    TextBox textBox;
    bool defaults = !textBox.Multiline( ) && !textBox.ReadOnly( ) &&
        textBox.MaxLength( ) == 32767 && !textBox.IsHandleCreated( );
    BOOST_TEST( defaults );
    textBox.SetMaxLength( 12 );
    textBox.SetReadOnly( true );
    bool setInitial = textBox.SetText( L"initial" );
    BOOST_REQUIRE( setInitial );
    textBox.SetParent( &form );
    HWND handle = textBox.GetHandle( );
    bool nativeProperties = textBox.ReadOnly( ) &&
        ::SendMessageW( handle, EM_GETLIMITTEXT, 0, 0 ) == 12 && textBox.Text( ) == L"initial";
    BOOST_TEST( nativeProperties );
    int notifications = 0;
    textBox.OnTextChanged.connect( [&]( TextBox* sender )
    {
        if ( sender->Text( ) == L"changed" )
        {
            ++notifications;
        }
    } );
    bool setChanged = textBox.SetText( L"changed" );
    bool eventReceived = setChanged && notifications == 1;
    BOOST_TEST( eventReceived );
    textBox.SetMultiline( true );
    handle = textBox.GetHandle( );
    bool recreated = textBox.Multiline( ) && textBox.ReadOnly( ) && textBox.MaxLength( ) == 12 &&
        textBox.Text( ) == L"changed" &&
        ( ::GetWindowLongPtrW( handle, GWL_STYLE ) & ES_MULTILINE ) != 0;
    BOOST_TEST( recreated );
    textBox.SetReadOnly( false );
    textBox.SetMaxLength( 5 );
    textBox.SetText( L"" );
    ::SendMessageW( handle, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>( L"12345678" ) );
    bool inputLimited = !textBox.ReadOnly( ) && textBox.Text( ) == L"12345";
    BOOST_TEST( inputLimited );
    textBox.SetMultiline( false );
    bool restoredSingleLine = !textBox.Multiline( ) && textBox.Text( ) == L"12345" &&
        textBox.MaxLength( ) == 5 && !textBox.ReadOnly( );
    BOOST_TEST( restoredSingleLine );
    textBox.SetTextLimit( 0 );
    textBox.SetMultiline( true );
    bool unlimitedPreserved = textBox.MaxLength( ) == 0 && textBox.Text( ) == L"12345";
    BOOST_TEST( unlimitedPreserved );
}

BOOST_AUTO_TEST_CASE( TextBoxFailedModeChangePreservesExistingState )
{
    Form form;
    TextBox textBox;
    textBox.SetParent( &form );
    textBox.SetText( L"existing" );
    auto handle = textBox.GetHandle( );
    auto connection = textBox.OnBeforeHandleDestroy.connect( [&]( Control* )
    {
        throw std::runtime_error( "Test destruction failure" );
    } );
    BOOST_CHECK_THROW( textBox.SetMultiline( true ), std::runtime_error );
    bool preserved = textBox.IsHandleCreated( ) && textBox.GetHandle( ) == handle &&
        !textBox.Multiline( ) && textBox.Text( ) == L"existing" &&
        ( ::GetWindowLongPtrW( handle, GWL_STYLE ) & ES_MULTILINE ) == 0;
    BOOST_TEST( preserved );
    connection.disconnect( );
    textBox.SetMultiline( true );
    bool retry = textBox.Multiline( ) &&
        ( ::GetWindowLongPtrW( textBox.GetHandle( ), GWL_STYLE ) & ES_MULTILINE ) != 0 &&
        textBox.Text( ) == L"existing";
    BOOST_TEST( retry );
}

BOOST_AUTO_TEST_CASE( TextBoxFailedNewHandleRestoresPreviousMode )
{
    Form form;
    TextBox textBox;
    textBox.SetParent( &form );
    textBox.SetText( L"existing" );
    textBox.GetHandle( );
    auto connection = textBox.OnHandleCreated.connect( [&]( Control* )
    {
        throw std::runtime_error( "Test creation failure" );
    } );
    BOOST_CHECK_THROW( textBox.SetMultiline( true ), std::runtime_error );
    bool rolledBack = !textBox.IsHandleCreated( ) && !textBox.Multiline( );
    BOOST_TEST( rolledBack );
    connection.disconnect( );
    auto handle = textBox.GetHandle( );
    bool restored = textBox.Text( ) == L"existing" &&
        ( ::GetWindowLongPtrW( handle, GWL_STYLE ) & ES_MULTILINE ) == 0;
    BOOST_TEST( restored );
    textBox.SetMultiline( true );
    bool retried = textBox.Multiline( ) && textBox.Text( ) == L"existing" &&
        ( ::GetWindowLongPtrW( textBox.GetHandle( ), GWL_STYLE ) & ES_MULTILINE ) != 0;
    BOOST_TEST( retried );
}

BOOST_AUTO_TEST_CASE( TextBoxModeChangeWithChildrenLeavesModeUnchanged )
{
    Form form;
    TextBox textBox;
    Button child;
    textBox.SetParent( &form );
    child.SetParent( &textBox );
    BOOST_CHECK_THROW( textBox.SetMultiline( true ), std::logic_error );
    bool unchanged = !textBox.Multiline( ) && !textBox.IsHandleCreated( );
    BOOST_TEST( unchanged );
    child.SetParent( nullptr );
    textBox.SetMultiline( true );
    bool retried = textBox.Multiline( ) && !textBox.IsHandleCreated( );
    BOOST_TEST( retried );
}

BOOST_AUTO_TEST_CASE( TextBoxTracksNativeAndBaseTextLimits )
{
    Form form;
    TextBox textBox;
    textBox.SetMaxLength( 0 );
    textBox.SetParent( &form );
    auto handle = textBox.GetHandle( );
    ::SendMessageW( handle, EM_SETLIMITTEXT, 23, 0 );
    bool nativeChange = textBox.MaxLength( ) == 23;
    BOOST_TEST( nativeChange );
    textBox.SetMultiline( true );
    handle = textBox.GetHandle( );
    bool restored = textBox.MaxLength( ) == 23 &&
        ::SendMessageW( handle, EM_GETLIMITTEXT, 0, 0 ) == 23;
    BOOST_TEST( restored );
    TextEdit& base = textBox;
    base.SetTextLimit( 7 );
    bool baseChange = textBox.MaxLength( ) == 7;
    BOOST_TEST( baseChange );
    textBox.SetMultiline( false );
    handle = textBox.GetHandle( );
    bool baseRestored = textBox.MaxLength( ) == 7 &&
        ::SendMessageW( handle, EM_GETLIMITTEXT, 0, 0 ) == 7;
    BOOST_TEST( baseRestored );
    ::SendMessageW( handle, EM_SETLIMITTEXT, 0, 0 );
    bool nativeUnlimited = textBox.MaxLength( ) == 0;
    BOOST_TEST( nativeUnlimited );
    textBox.SetMultiline( true );
    bool unlimitedRestored = textBox.MaxLength( ) == 0;
    BOOST_TEST( unlimitedRestored );
}

BOOST_AUTO_TEST_CASE( SubclassedTextBoxAdoptsNativeSettings )
{
    HWND handle = ::CreateWindowExW( 0, L"EDIT", L"external", WS_POPUP | ES_MULTILINE | ES_READONLY,
        0, 0, 100, 50, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, EM_SETLIMITTEXT, 42, 0 );
    TextBox textBox;
    textBox.SubClass( handle );
    bool adopted = textBox.Multiline( ) && textBox.ReadOnly( ) && textBox.MaxLength( ) == 42 &&
        textBox.Text( ) == L"external";
    BOOST_TEST( adopted );
    BOOST_CHECK_THROW( textBox.SetMultiline( false ), std::logic_error );
    ::SendMessageW( handle, EM_SETLIMITTEXT, 19, 0 );
    bool nativeLimit = textBox.MaxLength( ) == 19;
    BOOST_TEST( nativeLimit );
    ::SendMessageW( handle, EM_SETLIMITTEXT, 0, 0 );
    bool unlimited = textBox.MaxLength( ) == 0;
    BOOST_TEST( unlimited );
    textBox.SetReadOnly( false );
    bool changed = !textBox.ReadOnly( ) &&
        ( ::GetWindowLongPtrW( handle, GWL_STYLE ) & ES_READONLY ) == 0;
    BOOST_TEST( changed );
}

BOOST_AUTO_TEST_CASE( DateTimePickerValuesNotificationsAndRecreation )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    RecreatedList<DateTimePicker> picker;
    DateTime first( 2024, 2, 29, 12, 34, 56, 789 );
    DateTime second( 2025, 6, 15, 11, 22, 33, 456 );
    int events = 0;
    picker.OnValueChanged.connect( [&]( DateTimePicker* sender )
    {
        ++events;
        if ( sender->Value( ).Ticks( ) == second.Ticks( ) )
        {
            sender->SetValue( first );
        }
    } );
    picker.SetValue( first );
    picker.SetValue( first );
    bool cached = !picker.IsHandleCreated( ) && picker.Value( ).Ticks( ) == first.Ticks( ) && events == 1;
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( picker.SetValue( DateTime( 1752, 12, 31 ) ), std::out_of_range );
    BOOST_CHECK_THROW( picker.SetValue( DateTime( 9999, 1, 1 ) ), std::out_of_range );
    BOOST_CHECK_THROW( picker.SetValue( DateTime( first.Ticks( ) + 1 ) ), std::invalid_argument );
    picker.SetParent( &form );
    auto handle = picker.GetHandle( );
    bool restored = picker.Value( ).Ticks( ) == first.Ticks( ) && events == 1;
    BOOST_TEST( restored );
    picker.SetValue( second );
    bool reentrant = picker.Value( ).Ticks( ) == first.Ticks( ) && events == 3;
    BOOST_TEST( reentrant );
    SYSTEMTIME native{ };
    DateTime third( 2023, 5, 3, 9, 8, 7, 6 );
    third.AssingTo( native );
    auto success = ::SendMessageW( handle, DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>( &native ) );
    NMDATETIMECHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = DTN_DATETIMECHANGE;
    notification.dwFlags = GDT_VALID;
    notification.st = native;
    ::SendMessageW( form.GetHandle( ), WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool nativeChange = success && picker.Value( ).Ticks( ) == third.Ticks( ) && events == 4;
    BOOST_TEST( nativeChange );
    picker.RecreateHandle( );
    bool recreated = picker.Value( ).Ticks( ) == third.Ticks( ) && events == 4;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( DateTimePickerHonorsHandledNativeNotification )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    DateTimePicker picker;
    picker.SetValue( DateTime( 2024, 1, 1 ) );
    picker.SetParent( &form );
    auto handle = picker.GetHandle( );
    auto parent = form.GetHandle( );
    int events = 0;
    picker.OnValueChanged.connect( [&]( DateTimePicker* ) { ++events; } );
    auto connection = picker.OnNotify.connect( [&]( Control*, Message& message )
    {
        message.handled = true;
    } );
    SYSTEMTIME value{ };
    DateTime( 2025, 2, 3 ).AssingTo( value );
    BOOST_REQUIRE( ::SendMessageW( handle, DTM_SETSYSTEMTIME, GDT_VALID,
        reinterpret_cast<LPARAM>( &value ) ) != FALSE );
    NMDATETIMECHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = DTN_DATETIMECHANGE;
    notification.dwFlags = GDT_VALID;
    notification.st = value;
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool handled = events == 0 && picker.Value( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( handled );
    connection.disconnect( );
    picker.SetValue( DateTime( 2026, 3, 4 ) );
    bool resumed = events == 1 && picker.Value( ).Ticks( ) == DateTime( 2026, 3, 4 ).Ticks( );
    BOOST_TEST( resumed );
}

BOOST_AUTO_TEST_CASE( DateTimePickerStopsNotificationAfterHandleDestruction )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    DateTimePicker picker;
    picker.SetValue( DateTime( 2024, 1, 1 ) );
    picker.SetParent( &form );
    auto handle = picker.GetHandle( );
    auto parent = form.GetHandle( );
    int events = 0;
    picker.OnValueChanged.connect( [&]( DateTimePicker* ) { ++events; } );
    auto suppress = picker.OnNotify.connect( [&]( Control*, Message& message ) { message.handled = true; } );
    SYSTEMTIME value{ };
    DateTime( 2025, 2, 3 ).AssingTo( value );
    BOOST_REQUIRE( ::SendMessageW( handle, DTM_SETSYSTEMTIME, GDT_VALID,
        reinterpret_cast<LPARAM>( &value ) ) != FALSE );
    suppress.disconnect( );
    bool destroyed = false;
    auto connection = picker.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    NMDATETIMECHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = DTN_DATETIMECHANGE;
    notification.dwFlags = GDT_VALID;
    notification.st = value;
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool offline = destroyed && !picker.IsHandleCreated( ) && events == 0 &&
        picker.Value( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( offline );
    connection.disconnect( );
    picker.GetHandle( );
    bool restored = events == 0 && picker.Value( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( DateTimePickerRangeAndSubclassLifecycle )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    DateTimePicker picker;
    DateTime minimum( 1753, 1, 1 );
    DateTime maximum( 9998, 12, 31, 23, 59, 59, 999 );
    picker.SetValue( minimum );
    picker.SetParent( &form );
    picker.GetHandle( );
    bool minimumAccepted = picker.Value( ).Ticks( ) == minimum.Ticks( );
    BOOST_TEST( minimumAccepted );
    picker.SetValue( maximum );
    bool maximumAccepted = picker.Value( ).Ticks( ) == maximum.Ticks( );
    BOOST_TEST( maximumAccepted );

    HWND handle = ::CreateWindowExW( 0, DATETIMEPICK_CLASSW, L"", WS_POPUP,
        0, 0, 200, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    SYSTEMTIME native{ };
    DateTime original( 2020, 1, 2, 3, 4, 5, 6 );
    original.AssingTo( native );
    auto success = ::SendMessageW( handle, DTM_SETSYSTEMTIME, GDT_VALID, reinterpret_cast<LPARAM>( &native ) );
    BOOST_REQUIRE( success != 0 );
    DateTimePicker adopted;
    adopted.SubClass( handle );
    bool adoptedValue = adopted.Value( ).Ticks( ) == original.Ticks( );
    BOOST_TEST( adoptedValue );
    ::DestroyWindow( handle );
    bool captured = !adopted.IsHandleCreated( ) && adopted.Value( ).Ticks( ) == original.Ticks( );
    BOOST_TEST( captured );
}

BOOST_AUTO_TEST_CASE( DateTimePickerRejectsOptionalNativeState )
{
    HWND handle = ::CreateWindowExW( 0, DATETIMEPICK_CLASSW, L"", WS_POPUP | DTS_SHOWNONE,
        0, 0, 200, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    DateTimePicker picker;
    BOOST_CHECK_THROW( picker.SubClass( handle ), std::logic_error );
    bool preserved = !picker.IsHandleCreated( ) && ::IsWindow( handle );
    BOOST_TEST( preserved );
    ::DestroyWindow( handle );
}

BOOST_AUTO_TEST_CASE( TreeViewAppendsRootNodesWithNativeText )
{
    Form form;
    TreeView tree;
    tree.SetParent( &form );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( tree.AddItem( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    bool notCreated = !tree.IsHandleCreated( );
    BOOST_TEST( notCreated );
    tree.AddItem( L"first" );
    tree.AddItem( L"second" );
    auto handle = tree.GetHandle( );
    auto first = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_ROOT, 0 ) );
    auto second = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_NEXT,
        reinterpret_cast<LPARAM>( first ) ) );
    BOOST_REQUIRE( first != nullptr && second != nullptr );
    wchar_t buffer[32]{ };
    TVITEMW item{ };
    item.mask = TVIF_TEXT;
    item.hItem = first;
    item.pszText = buffer;
    item.cchTextMax = 32;
    auto firstRead = ::SendMessageW( handle, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
    bool firstText = firstRead && std::wstring( buffer ) == L"first";
    BOOST_TEST( firstText );
    item.hItem = second;
    auto secondRead = ::SendMessageW( handle, TVM_GETITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
    bool secondText = secondRead && std::wstring( buffer ) == L"second";
    BOOST_TEST( secondText );
}

BOOST_AUTO_TEST_CASE( TreeViewNodesSupportHierarchyAndNativeChanges )
{
    Form form;
    RecreatedList<TreeView> tree;
    tree.SetParent( &form );
    TreeViewItem unbound( tree, L"unbound" );
    BOOST_CHECK_THROW( unbound.Text( ), std::logic_error );
    BOOST_CHECK_THROW( unbound.AddItem( L"invalid" ), std::logic_error );
    auto root = tree.AddItem( L"root" );
    auto child = root.AddItem( L"child" );
    auto sibling = root.AddItem( L"sibling" );
    auto grandchild = child.AddItem( L"grandchild" );
    auto handle = tree.GetHandle( );
    auto nativeRoot = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_ROOT, 0 ) );
    auto nativeChild = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_CHILD,
        reinterpret_cast<LPARAM>( nativeRoot ) ) );
    auto nativeSibling = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_NEXT,
        reinterpret_cast<LPARAM>( nativeChild ) ) );
    auto nativeGrandchild = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM,
        TVGN_CHILD, reinterpret_cast<LPARAM>( nativeChild ) ) );
    bool hierarchy = nativeRoot && nativeChild && nativeSibling && nativeGrandchild &&
        root.Text( ) == L"root" && child.Text( ) == L"child" && sibling.Text( ) == L"sibling" &&
        grandchild.Text( ) == L"grandchild";
    BOOST_TEST( hierarchy );
    Harlinn::Common::Core::WideString longText( 600, L'x' );
    child.SetText( longText );
    bool longTextPreserved = child.Text( ) == longText;
    BOOST_TEST( longTextPreserved );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( child.SetText( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    BOOST_CHECK_THROW( child.AddItem( Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    wchar_t replacement[] = L"native";
    TVITEMW item{ };
    item.mask = TVIF_TEXT;
    item.hItem = nativeChild;
    item.pszText = replacement;
    auto changed = ::SendMessageW( handle, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
    bool nativeChange = changed && child.Text( ) == L"native";
    BOOST_TEST( nativeChange );
    root.SetExpanded( true );
    bool expanded = root.Expanded( );
    BOOST_TEST( expanded );
    root.SetExpanded( false );
    bool collapsed = !root.Expanded( );
    BOOST_TEST( collapsed );
    child.Select( );
    bool selected = child.Selected( ) && !sibling.Selected( ) &&
        reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_CARET, 0 ) ) == nativeChild;
    BOOST_TEST( selected );
    sibling.Select( );
    sibling.Select( );
    bool changedSelection = sibling.Selected( ) && !child.Selected( );
    BOOST_TEST( changedSelection );
    auto copy = child;
    bool checkedDuringDeletion = false;
    auto connection = tree.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header && ( header->code == TVN_DELETEITEMW || header->code == TVN_DELETEITEMA ) )
        {
            try
            {
                copy.Text( );
            }
            catch ( const std::logic_error& )
            {
                checkedDuringDeletion = true;
            }
        }
    } );
    child.Remove( );
    connection.disconnect( );
    bool deletedNode = sibling.Text( ) == L"sibling" && sibling.Selected( );
    BOOST_TEST( deletedNode );
    BOOST_TEST( checkedDuringDeletion );
    BOOST_CHECK_THROW( child.Text( ), std::logic_error );
    BOOST_CHECK_THROW( copy.Text( ), std::logic_error );
    BOOST_CHECK_THROW( grandchild.AddItem( L"invalid" ), std::logic_error );
    auto replacementNode = root.AddItem( L"replacement" );
    bool replacementValid = replacementNode.Text( ) == L"replacement";
    BOOST_TEST( replacementValid );
    BOOST_CHECK_THROW( copy.Text( ), std::logic_error );
    BOOST_CHECK_THROW( grandchild.Text( ), std::logic_error );
    auto nativeDeleted = ::SendMessageW( handle, TVM_DELETEITEM, 0,
        reinterpret_cast<LPARAM>( nativeSibling ) );
    bool nativeDeletionSucceeded = nativeDeleted != 0 && root.Text( ) == L"root";
    BOOST_TEST( nativeDeletionSucceeded );
    BOOST_CHECK_THROW( sibling.Text( ), std::logic_error );
    tree.RecreateHandle( );
    auto fresh = tree.AddItem( L"fresh" );
    bool freshValid = fresh.Text( ) == L"fresh";
    BOOST_TEST( freshValid );
    BOOST_CHECK_THROW( root.Text( ), std::logic_error );
    BOOST_CHECK_THROW( sibling.SetExpanded( true ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( TreeViewNativeCollapseResetInvalidatesDescendants )
{
    Form form;
    TreeView tree;
    tree.SetParent( &form );
    auto root = tree.AddItem( L"root" );
    auto child = root.AddItem( L"child" );
    auto grandchild = child.AddItem( L"grandchild" );
    auto otherRoot = tree.AddItem( L"other" );
    auto handle = tree.GetHandle( );
    auto nativeRoot = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_ROOT, 0 ) );
    root.SetExpanded( true );
    auto result = ::SendMessageW( handle, TVM_EXPAND, TVE_COLLAPSE | TVE_COLLAPSERESET,
        reinterpret_cast<LPARAM>( nativeRoot ) );
    bool reset = result != 0 && root.Text( ) == L"root" && otherRoot.Text( ) == L"other";
    BOOST_TEST( reset );
    auto replacement = root.AddItem( L"replacement" );
    bool valid = replacement.Text( ) == L"replacement";
    BOOST_TEST( valid );
    BOOST_CHECK_THROW( child.Text( ), std::logic_error );
    BOOST_CHECK_THROW( grandchild.Text( ), std::logic_error );
    auto cleared = ::SendMessageW( handle, TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>( TVI_ROOT ) );
    bool clearedTree = cleared != 0 && ::SendMessageW( handle, TVM_GETCOUNT, 0, 0 ) == 0;
    BOOST_TEST( clearedTree );
    auto fresh = tree.AddItem( L"fresh" );
    bool freshValid = fresh.Text( ) == L"fresh";
    BOOST_TEST( freshValid );
    BOOST_CHECK_THROW( root.Text( ), std::logic_error );
    BOOST_CHECK_THROW( otherRoot.Text( ), std::logic_error );
    BOOST_CHECK_THROW( replacement.Text( ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( TreeViewSubclassInvalidatesDeletedNodes )
{
    auto handle = ::CreateWindowExW( 0, WC_TREEVIEWW, L"", WS_POPUP,
        0, 0, 200, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    TreeView tree;
    tree.SubClass( handle );
    auto root = tree.AddItem( L"root" );
    auto child = root.AddItem( L"child" );
    auto sibling = tree.AddItem( L"other" );
    auto nativeRoot = reinterpret_cast<HTREEITEM>( ::SendMessageW( handle, TVM_GETNEXTITEM, TVGN_ROOT, 0 ) );
    auto deleted = ::SendMessageW( handle, TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>( nativeRoot ) );
    auto fresh = tree.AddItem( L"fresh" );
    bool survivors = deleted && sibling.Text( ) == L"other" && fresh.Text( ) == L"fresh";
    BOOST_TEST( survivors );
    BOOST_CHECK_THROW( root.Text( ), std::logic_error );
    BOOST_CHECK_THROW( child.Text( ), std::logic_error );
    auto destroyed = ::DestroyWindow( handle );
    bool detached = destroyed && !tree.IsHandleCreated( );
    BOOST_TEST( detached );
    BOOST_CHECK_THROW( fresh.Text( ), std::logic_error );
}

BOOST_AUTO_TEST_CASE( ListViewModesPreserveNativeStylesAndSurviveRecreation )
{
    Form form;
    RecreatedList<ListView> list;
    bool defaults = list.ViewMode( ) == ListViewMode::LargeIcon && !list.IsHandleCreated( );
    BOOST_TEST( defaults );
    list.SetViewMode( ListViewMode::Details );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    auto originalStyle = ::GetWindowLongPtrW( handle, GWL_STYLE );
    bool details = list.ViewMode( ) == ListViewMode::Details &&
        ( originalStyle & LVS_TYPEMASK ) == LVS_REPORT;
    BOOST_TEST( details );
    for ( auto mode : { ListViewMode::SmallIcon, ListViewMode::List, ListViewMode::LargeIcon } )
    {
        list.SetViewMode( mode );
        auto style = ::GetWindowLongPtrW( handle, GWL_STYLE );
        constexpr LONG_PTR stableStyles = WS_CHILD | WS_VISIBLE | WS_DISABLED | WS_TABSTOP;
        bool correct = list.ViewMode( ) == mode &&
            ( style & LVS_TYPEMASK ) == static_cast<LONG_PTR>( mode ) &&
            ( style & stableStyles ) == ( originalStyle & stableStyles );
        BOOST_TEST( correct );
    }
    BOOST_CHECK_THROW( list.SetViewMode( static_cast<ListViewMode>( 42 ) ), std::invalid_argument );
    bool unchanged = list.ViewMode( ) == ListViewMode::LargeIcon;
    BOOST_TEST( unchanged );
    list.SetViewMode( ListViewMode::List );
    list.RecreateHandle( );
    bool recreated = list.ViewMode( ) == ListViewMode::List &&
        ( ::GetWindowLongPtrW( list.GetHandle( ), GWL_STYLE ) & LVS_TYPEMASK ) == LVS_LIST;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( ListViewAdoptsAndCapturesNativeMode )
{
    HWND handle = ::CreateWindowExW( 0, WC_LISTVIEWW, L"", WS_POPUP | LVS_REPORT,
        0, 0, 200, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ListView list;
    list.SubClass( handle );
    list.AddItem( L"adopted item" );
    list.SetItemSelected( 0, true );
    bool adopted = list.ViewMode( ) == ListViewMode::Details && list.ItemCount( ) == 1;
    BOOST_TEST( adopted );
    list.SetViewMode( ListViewMode::SmallIcon );
    ::DestroyWindow( handle );
    bool captured = !list.IsHandleCreated( ) && list.ViewMode( ) == ListViewMode::SmallIcon &&
        list.ItemCount( ) == 1 && list.ItemText( 0 ) == L"adopted item" && list.IsItemSelected( 0 );
    BOOST_TEST( captured );
}

BOOST_AUTO_TEST_CASE( ListViewColumnsSurviveNativeChangesAndRecreation )
{
    Form form;
    RecreatedList<ListView> list;
    Harlinn::Common::Core::WideString longText( 600, L'c' );
    int first = list.AddColumn( L"name", 100 );
    int second = list.AddColumn( longText, 200 );
    list.SetColumnWidth( 0, 120 );
    bool cached = first == 0 && second == 1 && list.ColumnCount( ) == 2 &&
        list.ColumnText( 1 ) == longText && list.ColumnWidth( 0 ) == 120 && !list.IsHandleCreated( );
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( list.AddColumn( L"bad", -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( list.ColumnText( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( list.SetColumnWidth( 2, 1 ), std::out_of_range );
    BOOST_CHECK_THROW( list.SetColumnWidth( 0, -1 ), std::invalid_argument );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    bool restored = list.ColumnCount( ) == 2 && list.ColumnText( 0 ) == L"name" &&
        list.ColumnText( 1 ) == longText && list.ColumnWidth( 0 ) == 120;
    BOOST_TEST( restored );
    list.SetViewMode( ListViewMode::Details );
    auto changed = ::SendMessageW( handle, LVM_SETCOLUMNWIDTH, 0, 150 );
    list.RecreateHandle( );
    bool captured = changed && list.ColumnCount( ) == 2 && list.ColumnWidth( 0 ) == 150 &&
        list.ColumnText( 1 ) == longText;
    BOOST_TEST( captured );
    list.RemoveColumn( 0 );
    list.RecreateHandle( );
    bool removed = list.ColumnCount( ) == 1 && list.ColumnText( 0 ) == longText &&
        list.ColumnWidth( 0 ) == 200;
    BOOST_TEST( removed );
}

BOOST_AUTO_TEST_CASE( ListViewSubitemsSurviveCreationAndNativeChanges )
{
    Form form;
    RecreatedList<ListView> list;
    list.SetViewMode( ListViewMode::Details );
    list.AddColumn( L"name", 100 );
    list.AddColumn( L"first", 100 );
    list.AddColumn( L"second", 100 );
    list.AddItem( L"primary" );
    Harlinn::Common::Core::WideString longText( 600, L'x' );
    list.SetSubItemText( 0, 1, longText );
    bool cached = list.SubItemText( 0, 1 ) == longText && list.SubItemText( 0, 2 ).empty( );
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( list.SubItemText( -1, 1 ), std::out_of_range );
    BOOST_CHECK_THROW( list.SubItemText( 0, 0 ), std::out_of_range );
    BOOST_CHECK_THROW( list.SetSubItemText( 0, 3, L"bad" ), std::out_of_range );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( list.SetSubItemText( 0, 1, Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    bool restored = list.ItemText( 0 ) == L"primary" && list.SubItemText( 0, 1 ) == longText;
    BOOST_TEST( restored );
    wchar_t nativeText[] = L"native";
    LVITEMW item{ };
    item.iSubItem = 2;
    item.pszText = nativeText;
    auto changed = ::SendMessageW( handle, LVM_SETITEMTEXTW, 0, reinterpret_cast<LPARAM>( &item ) );
    list.RecreateHandle( );
    bool captured = changed && list.SubItemText( 0, 1 ) == longText &&
        list.SubItemText( 0, 2 ) == L"native";
    BOOST_TEST( captured );
    list.SetSubItemText( 0, 1, L"" );
    bool empty = list.SubItemText( 0, 1 ).empty( );
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( ListViewColumnRemovalPreservesExpectedSubitems )
{
    Form form;
    RecreatedList<ListView> list;
    list.SetViewMode( ListViewMode::Details );
    list.AddColumn( L"a", 100 );
    list.AddColumn( L"b", 100 );
    list.AddColumn( L"c", 100 );
    list.AddItem( L"primary" );
    list.SetSubItemText( 0, 1, L"one" );
    list.SetSubItemText( 0, 2, L"two" );
    list.RemoveColumn( 1 );
    bool cachedShift = list.ItemText( 0 ) == L"primary" && list.SubItemText( 0, 1 ) == L"two";
    BOOST_TEST( cachedShift );
    list.AddColumn( L"c", 100 );
    list.SetSubItemText( 0, 2, L"discard" );
    list.RemoveColumn( 0 );
    list.AddColumn( L"new", 100 );
    bool cachedPrimary = list.ItemText( 0 ) == L"primary" && list.SubItemText( 0, 1 ) == L"two" &&
        list.SubItemText( 0, 2 ).empty( );
    BOOST_TEST( cachedPrimary );
    list.SetParent( &form );
    list.GetHandle( );
    list.SetSubItemText( 0, 2, L"discard" );
    list.RemoveColumn( 0 );
    list.AddColumn( L"new", 100 );
    bool nativePrimary = list.ItemText( 0 ) == L"primary" && list.SubItemText( 0, 1 ) == L"two" &&
        list.SubItemText( 0, 2 ).empty( );
    BOOST_TEST( nativePrimary );
    list.SetSubItemText( 0, 2, L"shifted" );
    list.RemoveColumn( 1 );
    list.RecreateHandle( );
    bool nativeShift = list.ItemText( 0 ) == L"primary" && list.SubItemText( 0, 1 ) == L"shifted";
    BOOST_TEST( nativeShift );
    list.AddItem( L"second" );
    list.SetItemSelected( 1, true );
    list.RemoveColumn( 1 );
    list.RemoveColumn( 0 );
    list.RecreateHandle( );
    bool noColumns = list.ColumnCount( ) == 0 && list.ItemText( 0 ) == L"primary" &&
        list.ItemText( 1 ) == L"second" && list.IsItemSelected( 1 );
    BOOST_TEST( noColumns );
    list.AddColumn( L"name", 100 );
    list.AddColumn( L"new", 100 );
    bool noStaleText = list.SubItemText( 0, 1 ).empty( ) && list.SubItemText( 1, 1 ).empty( );
    BOOST_TEST( noStaleText );
}

BOOST_AUTO_TEST_CASE( ListViewSubitemsSurviveFailedCreation )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddColumn( L"name", 100 );
    list.AddColumn( L"detail", 100 );
    list.AddItem( L"primary" );
    list.SetSubItemText( 0, 1, L"cached" );
    list.SetParent( &form );
    bool fail = true;
    list.OnHandleCreated.connect( [&]( Control* )
    {
        if ( fail )
        {
            list.SetSubItemText( 0, 1, L"transient" );
            throw std::runtime_error( "Test list view initialization failure" );
        }
    } );
    BOOST_CHECK_THROW( list.GetHandle( ), std::runtime_error );
    bool retained = !list.IsHandleCreated( ) && list.SubItemText( 0, 1 ) == L"cached";
    BOOST_TEST( retained );
    fail = false;
    list.GetHandle( );
    bool restored = list.SubItemText( 0, 1 ) == L"cached";
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( ListViewSubitemsFollowItemChanges )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddColumn( L"name", 100 );
    list.AddColumn( L"detail", 100 );
    list.AddItem( L"first" );
    list.AddItem( L"second" );
    list.SetSubItemText( 0, 1, L"first detail" );
    list.SetSubItemText( 1, 1, L"second detail" );
    list.SetItemSelected( 1, true );
    list.RemoveItem( 0 );
    bool cached = list.ItemText( 0 ) == L"second" && list.SubItemText( 0, 1 ) == L"second detail" &&
        list.IsItemSelected( 0 );
    BOOST_TEST( cached );
    list.SetParent( &form );
    list.GetHandle( );
    list.AddItem( L"third" );
    list.SetSubItemText( 1, 1, L"third detail" );
    list.RemoveItem( 0 );
    list.RecreateHandle( );
    bool shifted = list.ItemCount( ) == 1 && list.ItemText( 0 ) == L"third" &&
        list.SubItemText( 0, 1 ) == L"third detail" && list.SelectedIndices( ).empty( );
    BOOST_TEST( shifted );
    list.ClearItems( );
    list.AddItem( L"new" );
    bool cleared = list.SubItemText( 0, 1 ).empty( );
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( ListViewItemsSurviveHandleRecreation )
{
    Form form;
    RecreatedList<ListView> list;
    Harlinn::Common::Core::WideString longText( 600, L'x' );
    auto first = list.AddItem( L"first" );
    auto second = list.AddItem( longText );
    list.AddItem( L"last" );
    list.RemoveItem( 0 );
    bool cached = first == 0 && second == 1 && list.ItemCount( ) == 2 &&
        list.ItemText( 0 ) == longText && !list.IsHandleCreated( );
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( list.ItemText( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( list.RemoveItem( 2 ), std::out_of_range );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( list.AddItem( Harlinn::Common::Core::WideString( invalid, 3 ) ), std::invalid_argument );
    list.SetParent( &form );
    list.GetHandle( );
    bool restored = list.ItemCount( ) == 2 && list.ItemText( 0 ) == longText &&
        list.ItemText( 1 ) == L"last";
    BOOST_TEST( restored );
    list.AddItem( L"native" );
    list.RemoveItem( 1 );
    list.RecreateHandle( );
    bool recreated = list.ItemCount( ) == 2 && list.ItemText( 0 ) == longText &&
        list.ItemText( 1 ) == L"native";
    BOOST_TEST( recreated );
    list.ClearItems( );
    list.RecreateHandle( );
    bool cleared = list.ItemCount( ) == 0;
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( ListViewItemTextCanBeEditedBeforeAndAfterCreation )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddItem( L"original" );
    list.SetItemText( 0, L"cached" );
    bool cached = list.ItemText( 0 ) == L"cached" && !list.IsHandleCreated( );
    BOOST_TEST( cached );
    const wchar_t invalid[] = { L'a', 0, L'b' };
    BOOST_CHECK_THROW( list.SetItemText( -1, L"invalid" ), std::out_of_range );
    BOOST_CHECK_THROW( list.SetItemText( 0, Harlinn::Common::Core::WideString( invalid, 3 ) ),
        std::invalid_argument );
    list.SetParent( &form );
    list.GetHandle( );
    Harlinn::Common::Core::WideString longText( 600, L'z' );
    list.SetItemText( 0, longText );
    bool native = list.ItemText( 0 ) == longText;
    BOOST_TEST( native );
    list.RecreateHandle( );
    bool restored = list.ItemText( 0 ) == longText;
    BOOST_TEST( restored );
    list.SetItemText( 0, L"" );
    bool empty = list.ItemText( 0 ).empty( );
    BOOST_TEST( empty );
}

BOOST_AUTO_TEST_CASE( ListViewSelectionNotificationsTrackNativeAndReentrantChanges )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddItem( L"first" );
    list.AddItem( L"second" );
    std::vector<std::vector<int>> observations;
    bool redirect = false;
    list.OnSelectedIndicesChanged.connect( [&]( ListView* sender )
    {
        observations.push_back( sender->SelectedIndices( ) );
        if ( redirect && sender->IsItemSelected( 0 ) )
        {
            redirect = false;
            sender->SetItemSelected( 1, true );
        }
    } );
    list.SetItemSelected( 0, true );
    list.SetItemSelected( 0, true );
    bool cached = observations == std::vector<std::vector<int>>{ { 0 } };
    BOOST_TEST( cached );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    list.RecreateHandle( );
    handle = list.GetHandle( );
    bool noRestoreEvent = observations.size( ) == 1;
    BOOST_TEST( noRestoreEvent );
    list.SetItemSelected( 0, false );
    redirect = true;
    LVITEMW item{ };
    item.stateMask = LVIS_SELECTED;
    item.state = LVIS_SELECTED;
    auto result = ::SendMessageW( handle, LVM_SETITEMSTATE, 0, reinterpret_cast<LPARAM>( &item ) );
    bool nativeAndReentrant = result && observations ==
        std::vector<std::vector<int>>{ { 0 }, { }, { 0 }, { 0, 1 } };
    BOOST_TEST( nativeAndReentrant );
    list.SetItemSelected( 1, true );
    bool noDuplicate = observations.size( ) == 4;
    BOOST_TEST( noDuplicate );
    list.ClearItems( );
    bool cleared = !observations.empty( ) && observations.back( ).empty( );
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( ListViewHonorsHandledSelectionNotification )
{
    Form form;
    ListView list;
    list.AddItem( L"first" );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    int events = 0;
    list.OnSelectedIndicesChanged.connect( [&]( ListView* ) { ++events; } );
    auto connection = list.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header && header->code == LVN_ITEMCHANGED ) message.handled = true;
    } );
    LVITEMW item{ };
    item.stateMask = LVIS_SELECTED;
    item.state = LVIS_SELECTED;
    BOOST_REQUIRE( ::SendMessageW( handle, LVM_SETITEMSTATE, 0,
        reinterpret_cast<LPARAM>( &item ) ) != FALSE );
    bool handled = list.IsItemSelected( 0 ) && events == 0;
    BOOST_TEST( handled );
    connection.disconnect( );
    list.SetItemSelected( 0, false );
    list.SetItemSelected( 0, true );
    bool resumed = list.IsItemSelected( 0 ) && events == 1;
    BOOST_TEST( resumed );
}

BOOST_AUTO_TEST_CASE( ListViewStopsSelectionNotificationAfterHandleDestruction )
{
    Form form;
    ListView list;
    list.AddItem( L"first" );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    int events = 0;
    bool destroying = false;
    bool destroyed = false;
    list.OnSelectedIndicesChanged.connect( [&]( ListView* ) { ++events; } );
    auto connection = list.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header && header->code == LVN_ITEMCHANGED && !destroying )
        {
            destroying = true;
            destroyed = ::DestroyWindow( handle ) != FALSE;
        }
    } );
    LVITEMW item{ };
    item.stateMask = LVIS_SELECTED;
    item.state = LVIS_SELECTED;
    ::SendMessageW( handle, LVM_SETITEMSTATE, 0, reinterpret_cast<LPARAM>( &item ) );
    bool offline = destroyed && !list.IsHandleCreated( ) && list.IsItemSelected( 0 ) && events == 0;
    BOOST_TEST( offline );
    connection.disconnect( );
    list.GetHandle( );
    bool restored = list.IsItemSelected( 0 ) && events == 0;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( ListViewSetterStopsNotificationAfterHandleDestruction )
{
    Form form;
    ListView list;
    list.AddItem( L"first" );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    int events = 0;
    bool destroying = false;
    bool destroyed = false;
    list.OnSelectedIndicesChanged.connect( [&]( ListView* ) { ++events; } );
    auto connection = list.OnNotify.connect( [&]( Control*, Message& message )
    {
        auto* header = reinterpret_cast<NMHDR*>( message.lParam );
        if ( header && header->code == LVN_ITEMCHANGED && !destroying )
        {
            destroying = true;
            destroyed = ::DestroyWindow( handle ) != FALSE;
        }
    } );
    list.SetItemSelected( 0, true );
    bool offline = destroyed && !list.IsHandleCreated( ) && list.IsItemSelected( 0 ) && events == 0;
    BOOST_TEST( offline );
    connection.disconnect( );
    list.GetHandle( );
    bool restored = list.IsItemSelected( 0 ) && events == 0;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( ListViewSelectionNotificationsSurviveFailedInitialization )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddItem( L"item" );
    list.SetParent( &form );
    int events = 0;
    bool fail = true;
    list.OnSelectedIndicesChanged.connect( [&]( ListView* ) { ++events; } );
    list.OnHandleCreated.connect( [&]( Control* )
    {
        if ( fail )
        {
            list.SetItemSelected( 0, true );
            throw std::runtime_error( "Test list view initialization failure" );
        }
    } );
    BOOST_CHECK_THROW( list.GetHandle( ), std::runtime_error );
    bool rolledBack = events == 1 && !list.IsHandleCreated( ) && !list.IsItemSelected( 0 );
    BOOST_TEST( rolledBack );
    list.SetItemSelected( 0, true );
    bool notified = events == 2 && list.IsItemSelected( 0 );
    BOOST_TEST( notified );
    fail = false;
    list.GetHandle( );
    bool restored = events == 2 && list.IsItemSelected( 0 );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( ListViewSelectionTracksItemsAndSurvivesRecreation )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddItem( L"first" );
    list.AddItem( L"second" );
    list.AddItem( L"third" );
    list.SetItemSelected( 2, true );
    list.SetItemSelected( 0, true );
    list.SetItemSelected( 0, true );
    bool cached = list.SelectedIndices( ) == std::vector<int>{ 0, 2 } &&
        list.IsItemSelected( 0 ) && !list.IsItemSelected( 1 );
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( list.SetItemSelected( -1, true ), std::out_of_range );
    BOOST_CHECK_THROW( list.IsItemSelected( 3 ), std::out_of_range );
    list.RemoveItem( 0 );
    bool shifted = list.SelectedIndices( ) == std::vector<int>{ 1 };
    BOOST_TEST( shifted );
    list.SetItemSelected( 0, true );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    bool restored = list.SelectedIndices( ) == std::vector<int>{ 0, 1 };
    BOOST_TEST( restored );
    list.SetItemSelected( 0, false );
    LVITEMW item{ };
    item.stateMask = LVIS_SELECTED;
    item.state = LVIS_SELECTED;
    auto selected = ::SendMessageW( handle, LVM_SETITEMSTATE, 0, reinterpret_cast<LPARAM>( &item ) );
    bool native = selected && list.SelectedIndices( ) == std::vector<int>{ 0, 1 };
    BOOST_TEST( native );
    list.RecreateHandle( );
    bool recreated = list.SelectedIndices( ) == std::vector<int>{ 0, 1 };
    BOOST_TEST( recreated );
    list.RemoveItem( 0 );
    bool nativeShifted = list.SelectedIndices( ) == std::vector<int>{ 0 };
    BOOST_TEST( nativeShifted );
    list.ClearItems( );
    list.RecreateHandle( );
    bool cleared = list.SelectedIndices( ).empty( ) && list.ItemCount( ) == 0;
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( ListViewItemsSurviveFailedCreationAndNativeInsertion )
{
    Form form;
    RecreatedList<ListView> list;
    list.AddColumn( L"column", 123 );
    list.AddItem( L"cached" );
    list.SetItemSelected( 0, true );
    list.SetParent( &form );
    bool fail = true;
    list.OnHandleCreated.connect( [&]( Control* )
    {
        if ( fail ) throw std::runtime_error( "Test list view initialization failure" );
    } );
    BOOST_CHECK_THROW( list.GetHandle( ), std::runtime_error );
    bool retained = !list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemText( 0 ) == L"cached" && list.IsItemSelected( 0 ) &&
        list.ColumnCount( ) == 1 && list.ColumnText( 0 ) == L"column" && list.ColumnWidth( 0 ) == 123;
    BOOST_TEST( retained );
    fail = false;
    auto handle = list.GetHandle( );
    wchar_t text[] = L"native";
    LVITEMW item{ };
    item.mask = LVIF_TEXT;
    item.iItem = 1;
    item.pszText = text;
    auto inserted = ::SendMessageW( handle, LVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>( &item ) );
    BOOST_REQUIRE( inserted == 1 );
    list.RecreateHandle( );
    bool captured = list.ItemCount( ) == 2 && list.ItemText( 1 ) == L"native" && list.IsItemSelected( 0 ) &&
        list.ColumnCount( ) == 1 && list.ColumnText( 0 ) == L"column" && list.ColumnWidth( 0 ) == 123;
    BOOST_TEST( captured );
}

BOOST_AUTO_TEST_CASE( ListViewRejectsVirtualSubclass )
{
    HWND handle = ::CreateWindowExW( 0, WC_LISTVIEWW, L"", WS_POPUP | LVS_OWNERDATA,
        0, 0, 200, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ListView list;
    list.AddItem( L"cached" );
    BOOST_CHECK_THROW( list.SubClass( handle ), std::logic_error );
    bool preserved = !list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemText( 0 ) == L"cached" && ::IsWindow( handle );
    BOOST_TEST( preserved );
    ::DestroyWindow( handle );
    handle = ::CreateWindowExW( 0, WC_LISTVIEWW, L"", WS_POPUP,
        0, 0, 200, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    BOOST_CHECK_THROW( list.SubClass( handle ), std::logic_error );
    bool cachedPreserved = !list.IsHandleCreated( ) && list.ItemText( 0 ) == L"cached" && ::IsWindow( handle );
    BOOST_TEST( cachedPreserved );
    ::DestroyWindow( handle );
}

BOOST_AUTO_TEST_CASE( MonthCalendarSelectionPersistsAndNotifies )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    RecreatedList<MonthCalendar> calendar;
    DateTime first( 2024, 2, 27 );
    DateTime last( 2024, 3, 3 );
    int events = 0;
    calendar.OnSelectionChanged.connect( [&]( MonthCalendar* ) { ++events; } );
    calendar.SetSelectionRange( first, last );
    calendar.SetSelectionRange( first, last );
    bool cached = !calendar.IsHandleCreated( ) && calendar.SelectionStart( ).Ticks( ) == first.Ticks( ) &&
        calendar.SelectionEnd( ).Ticks( ) == last.Ticks( ) && calendar.MaxSelectionCount( ) == 7 && events == 1;
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( calendar.SetSelectionRange( last, first ), std::invalid_argument );
    BOOST_CHECK_THROW( calendar.SetSelectionRange( first, first.AddTicks( 1 ) ), std::invalid_argument );
    BOOST_CHECK_THROW( calendar.SetSelectionRange( first, first.AddDays( 7 ) ), std::out_of_range );
    BOOST_CHECK_THROW( calendar.SetMaxSelectionCount( 5 ), std::out_of_range );
    BOOST_CHECK_THROW( calendar.SetMaxSelectionCount( 0 ), std::out_of_range );
    calendar.SetMaxSelectionCount( 14 );
    calendar.SetParent( &form );
    HWND handle = calendar.GetHandle( );
    bool restored = calendar.SelectionStart( ).Ticks( ) == first.Ticks( ) &&
        calendar.SelectionEnd( ).Ticks( ) == last.Ticks( ) && calendar.MaxSelectionCount( ) == 14 && events == 1;
    BOOST_TEST( restored );
    DateTime next( 2025, 1, 15 );
    SYSTEMTIME values[2]{ };
    next.AssingTo( values[0] );
    next.AssingTo( values[1] );
    auto success = ::SendMessageW( handle, MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) );
    NMSELCHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = MCN_SELCHANGE;
    notification.stSelStart = values[0];
    notification.stSelEnd = values[1];
    ::SendMessageW( form.GetHandle( ), WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool nativeChange = success && calendar.SelectionStart( ).Ticks( ) == next.Ticks( ) &&
        calendar.SelectionEnd( ).Ticks( ) == next.Ticks( ) && events == 2;
    BOOST_TEST( nativeChange );
    calendar.RecreateHandle( );
    bool recreated = calendar.SelectionStart( ).Ticks( ) == next.Ticks( ) &&
        calendar.SelectionEnd( ).Ticks( ) == next.Ticks( ) && calendar.MaxSelectionCount( ) == 14 && events == 2;
    BOOST_TEST( recreated );
}

BOOST_AUTO_TEST_CASE( MonthCalendarHonorsHandledNativeNotification )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    MonthCalendar calendar;
    calendar.SetSelectionRange( DateTime( 2024, 1, 1 ), DateTime( 2024, 1, 1 ) );
    calendar.SetParent( &form );
    auto handle = calendar.GetHandle( );
    auto parent = form.GetHandle( );
    int events = 0;
    calendar.OnSelectionChanged.connect( [&]( MonthCalendar* ) { ++events; } );
    auto connection = calendar.OnNotify.connect( [&]( Control*, Message& message )
    {
        message.handled = true;
    } );
    SYSTEMTIME values[2]{ };
    DateTime( 2025, 2, 3 ).AssingTo( values[0] );
    values[1] = values[0];
    BOOST_REQUIRE( ::SendMessageW( handle, MCM_SETSELRANGE, 0,
        reinterpret_cast<LPARAM>( values ) ) != FALSE );
    NMSELCHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = MCN_SELCHANGE;
    notification.stSelStart = values[0];
    notification.stSelEnd = values[1];
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool handled = events == 0 && calendar.SelectionStart( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( handled );
    connection.disconnect( );
    calendar.SetSelectionRange( DateTime( 2026, 3, 4 ), DateTime( 2026, 3, 4 ) );
    bool resumed = events == 1 && calendar.SelectionStart( ).Ticks( ) == DateTime( 2026, 3, 4 ).Ticks( );
    BOOST_TEST( resumed );
}

BOOST_AUTO_TEST_CASE( MonthCalendarStopsNotificationAfterHandleDestruction )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    MonthCalendar calendar;
    calendar.SetSelectionRange( DateTime( 2024, 1, 1 ), DateTime( 2024, 1, 1 ) );
    calendar.SetParent( &form );
    auto handle = calendar.GetHandle( );
    auto parent = form.GetHandle( );
    int events = 0;
    calendar.OnSelectionChanged.connect( [&]( MonthCalendar* ) { ++events; } );
    auto suppress = calendar.OnNotify.connect( [&]( Control*, Message& message ) { message.handled = true; } );
    SYSTEMTIME values[2]{ };
    DateTime( 2025, 2, 3 ).AssingTo( values[0] );
    values[1] = values[0];
    BOOST_REQUIRE( ::SendMessageW( handle, MCM_SETSELRANGE, 0,
        reinterpret_cast<LPARAM>( values ) ) != FALSE );
    suppress.disconnect( );
    bool destroyed = false;
    auto connection = calendar.OnNotify.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    NMSELCHANGE notification{ };
    notification.nmhdr.hwndFrom = handle;
    notification.nmhdr.code = MCN_SELCHANGE;
    notification.stSelStart = values[0];
    notification.stSelEnd = values[1];
    ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool offline = destroyed && !calendar.IsHandleCreated( ) && events == 0 &&
        calendar.SelectionStart( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( offline );
    connection.disconnect( );
    calendar.GetHandle( );
    bool restored = events == 0 && calendar.SelectionStart( ).Ticks( ) == DateTime( 2025, 2, 3 ).Ticks( );
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( MonthCalendarBoundariesAndSubclassLifecycle )
{
    using Harlinn::Common::Core::DateTime;
    Form form;
    MonthCalendar calendar;
    DateTime minimum( 1753, 1, 1 );
    DateTime maximum( 9998, 12, 31 );
    BOOST_CHECK_THROW( calendar.SetSelectionRange( DateTime( 1752, 12, 31 ), minimum ), std::out_of_range );
    BOOST_CHECK_THROW( calendar.SetSelectionRange( maximum, DateTime( 9999, 1, 1 ) ), std::out_of_range );
    calendar.SetSelectionRange( minimum, minimum );
    calendar.SetParent( &form );
    calendar.GetHandle( );
    bool minimumAccepted = calendar.SelectionStart( ).Ticks( ) == minimum.Ticks( );
    BOOST_TEST( minimumAccepted );
    calendar.SetSelectionRange( maximum, maximum );
    bool maximumAccepted = calendar.SelectionStart( ).Ticks( ) == maximum.Ticks( );
    BOOST_TEST( maximumAccepted );

    HWND native = ::CreateWindowExW( 0, MONTHCAL_CLASSW, L"", WS_POPUP | MCS_MULTISELECT,
        0, 0, 240, 180, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( native != nullptr );
    SYSTEMTIME values[2]{ };
    DateTime selected( 2022, 6, 12 );
    selected.AssingTo( values[0] );
    selected.AssingTo( values[1] );
    auto success = ::SendMessageW( native, MCM_SETSELRANGE, 0, reinterpret_cast<LPARAM>( values ) );
    BOOST_REQUIRE( success != 0 );
    MonthCalendar adopted;
    adopted.SubClass( native );
    bool adoptedValue = adopted.SelectionStart( ).Ticks( ) == selected.Ticks( );
    BOOST_TEST( adoptedValue );
    ::DestroyWindow( native );
    bool captured = !adopted.IsHandleCreated( ) && adopted.SelectionStart( ).Ticks( ) == selected.Ticks( );
    BOOST_TEST( captured );

    native = ::CreateWindowExW( 0, MONTHCAL_CLASSW, L"", WS_POPUP,
        0, 0, 240, 180, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( native != nullptr );
    MonthCalendar incompatible;
    BOOST_CHECK_THROW( incompatible.SubClass( native ), std::logic_error );
    bool preserved = !incompatible.IsHandleCreated( ) && ::IsWindow( native );
    BOOST_TEST( preserved );
    ::DestroyWindow( native );
}

BOOST_AUTO_TEST_CASE( MonthCalendarAllowsReentrantSelectionChanges )
{
    using Harlinn::Common::Core::DateTime;
    MonthCalendar calendar;
    DateTime first( 2024, 1, 1 );
    DateTime second( 2024, 1, 2 );
    int events = 0;
    calendar.OnSelectionChanged.connect( [&]( MonthCalendar* sender )
    {
        ++events;
        if ( sender->SelectionStart( ).Ticks( ) == first.Ticks( ) )
        {
            sender->SetSelectionRange( second, second );
        }
    } );
    calendar.SetSelectionRange( first, first );
    bool reentrant = events == 2 && calendar.SelectionStart( ).Ticks( ) == second.Ticks( ) &&
        calendar.SelectionEnd( ).Ticks( ) == second.Ticks( );
    BOOST_TEST( reentrant );
}

BOOST_AUTO_TEST_CASE( CheckedListItemsAndInputRemainSynchronized )
{
    Form form;
    RecreatedList<CheckedListBox> list;
    ListControl& items = list;
    int events = 0;
    list.OnItemCheckChanged.connect( [&]( CheckedListBox*, int, CheckState ) { ++events; } );
    items.AddItem( L"first" );
    items.AddItem( L"second" );
    items.AddItem( L"third" );
    list.SetItemCheckState( 1, CheckState::Indeterminate );
    list.SetItemCheckState( 2, CheckState::Checked );
    items.RemoveItem( 0 );
    bool cached = list.ItemCheckState( 0 ) == CheckState::Indeterminate &&
        list.ItemCheckState( 1 ) == CheckState::Checked && events == 2;
    BOOST_TEST( cached );
    BOOST_CHECK_THROW( list.ItemCheckState( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( list.SetItemCheckState( 0, static_cast<CheckState>( 8 ) ), std::invalid_argument );
    list.SetParent( &form );
    list.SetSize( 200, 100 );
    HWND handle = list.GetHandle( );
    auto style = ::GetWindowLongPtrW( handle, GWL_STYLE );
    bool ownerDraw = ( style & LBS_OWNERDRAWFIXED ) && ( style & LBS_HASSTRINGS );
    BOOST_TEST( ownerDraw );
    list.SetSelectedIndex( 0 );
    ::SendMessageW( handle, WM_KEYDOWN, VK_SPACE, 0 );
    bool keyboard = list.ItemCheckState( 0 ) == CheckState::Unchecked && events == 3;
    BOOST_TEST( keyboard );
    RECT itemRect{ };
    auto rectResult = ::SendMessageW( handle, LB_GETITEMRECT, 1, reinterpret_cast<LPARAM>( &itemRect ) );
    BOOST_REQUIRE( rectResult != LB_ERR );
    ::SendMessageW( handle, WM_LBUTTONDOWN, MK_LBUTTON,
        MAKELPARAM( 4, itemRect.top + 2 ) );
    ::SendMessageW( handle, WM_LBUTTONUP, 0, MAKELPARAM( 4, itemRect.top + 2 ) );
    bool mouse = list.ItemCheckState( 1 ) == CheckState::Unchecked && events == 4;
    BOOST_TEST( mouse );
    list.SetItemCheckState( 1, CheckState::Checked );
    list.RecreateHandle( );
    bool recreated = list.ItemCount( ) == 2 && list.ItemText( 1 ) == L"third" &&
        list.ItemCheckState( 1 ) == CheckState::Checked;
    BOOST_TEST( recreated );
    items.ClearItems( );
    items.AddItem( L"new" );
    bool cleared = list.ItemCount( ) == 1 && list.ItemCheckState( 0 ) == CheckState::Unchecked;
    BOOST_TEST( cleared );
}

BOOST_AUTO_TEST_CASE( CheckedListStopsInputAfterHandleDestruction )
{
    auto verify = []( bool mouse )
    {
        Form form;
        NotificationTestControl<CheckedListBox> list;
        list.AddItem( L"item" );
        list.SetSelectedIndex( 0 );
        list.SetSize( 200, 100 );
        list.SetParent( &form );
        auto handle = list.GetHandle( );
        int created = 0;
        int changes = 0;
        bool destroyed = false;
        list.OnHandleCreated.connect( [&]( Control* ) { ++created; } );
        list.OnItemCheckChanged.connect( [&]( CheckedListBox*, int, CheckState ) { ++changes; } );
        auto destroy = [&]( Control*, Message& ) { destroyed = ::DestroyWindow( handle ) != FALSE; };
        auto connection = mouse ? list.OnMouseLeftButtonDown.connect( destroy ) :
            list.OnKeyDown.connect( destroy );
        Message message;
        message.hwnd = handle;
        message.message = mouse ? WM_LBUTTONDOWN : WM_KEYDOWN;
        message.wParam = mouse ? MK_LBUTTON : VK_SPACE;
        message.lParam = mouse ? MAKELPARAM( 4, 2 ) : 0;
        list.HandleMessage( message );
        bool stopped = destroyed && !list.IsHandleCreated( ) && created == 0 && changes == 0 &&
            list.ItemCheckState( 0 ) == CheckState::Unchecked;
        BOOST_TEST( stopped );
        connection.disconnect( );
        handle = list.GetHandle( );
        ::SendMessageW( handle, WM_KEYDOWN, VK_SPACE, 0 );
        bool resumed = created == 1 && changes == 1 &&
            list.ItemCheckState( 0 ) == CheckState::Checked;
        BOOST_TEST( resumed );
    };
    verify( false );
    verify( true );
}

BOOST_AUTO_TEST_CASE( CheckedListDoesNotRecreateHandleDuringInitializationCallback )
{
    Form form;
    CheckedListBox list;
    list.AddItem( L"item" );
    list.SetParent( &form );
    int created = 0;
    bool destroyed = false;
    auto connection = list.OnHandleCreated.connect( [&]( Control* sender )
    {
        ++created;
        if ( created == 1 ) destroyed = ::DestroyWindow( sender->GetHandle( ) ) != FALSE;
    } );
    BOOST_CHECK_THROW( list.GetHandle( ), std::runtime_error );
    bool stopped = destroyed && created == 1 && !list.IsHandleCreated( ) && list.ItemCount( ) == 1;
    BOOST_TEST( stopped );
    connection.disconnect( );
    list.GetHandle( );
    bool restored = list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemCheckState( 0 ) == CheckState::Unchecked;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( CheckedListStopsDrawingAfterHandleDestruction )
{
    Form form;
    NotificationTestControl<CheckedListBox> list;
    list.AddItem( L"item" );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    auto dc = ::CreateCompatibleDC( nullptr );
    BOOST_REQUIRE( dc != nullptr );
    bool destroyed = false;
    list.OnDrawItem.connect( [&]( Control*, Message& )
    {
        destroyed = ::DestroyWindow( handle ) != FALSE;
    } );
    DRAWITEMSTRUCT draw{ };
    draw.CtlType = ODT_LISTBOX;
    draw.hwndItem = handle;
    draw.hDC = dc;
    draw.itemID = 0;
    draw.rcItem = RECT{ 0, 0, 100, 20 };
    Message message;
    message.hwnd = handle;
    message.message = list.REFLECTED_WM_DRAWITEM;
    message.lParam = reinterpret_cast<LPARAM>( &draw );
    list.HandleMessage( message );
    bool stopped = destroyed && !list.IsHandleCreated( ) && !message.handled;
    BOOST_TEST( stopped );
    ::DeleteDC( dc );
}

BOOST_AUTO_TEST_CASE( CheckedListRejectsExternalWindowSubclassing )
{
    CheckedListBox list;
    list.AddItem( L"cached" );
    HWND handle = ::CreateWindowExW( 0, L"LISTBOX", L"", WS_POPUP, 0, 0, 100, 100,
        nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    BOOST_CHECK_THROW( list.SubClass( handle ), std::logic_error );
    bool preserved = !list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemCheckState( 0 ) == CheckState::Unchecked && ::IsWindow( handle );
    BOOST_TEST( preserved );
    ::DestroyWindow( handle );
}

BOOST_AUTO_TEST_CASE( CheckedListCheckNotificationsAllowReentrancy )
{
    CheckedListBox list;
    list.AddItem( L"item" );
    std::vector<CheckState> observed;
    list.OnItemCheckChanged.connect( [&]( CheckedListBox* sender, int index, CheckState state )
    {
        observed.push_back( sender->ItemCheckState( index ) );
        if ( state == CheckState::Checked )
        {
            sender->SetItemCheckState( index, CheckState::Indeterminate );
        }
    } );
    list.SetItemCheckState( 0, CheckState::Checked );
    list.SetItemCheckState( 0, CheckState::Indeterminate );
    bool reentrant = observed.size( ) == 2 && observed[0] == CheckState::Checked &&
        observed[1] == CheckState::Indeterminate && list.ItemCheckState( 0 ) == CheckState::Indeterminate;
    BOOST_TEST( reentrant );
}

BOOST_AUTO_TEST_CASE( CheckedListDrawMessagesReflectAndPreserveParentFallback )
{
    Form form;
    CheckedListBox list;
    list.SetParent( &form );
    list.AddItem( L"item" );
    auto parent = form.GetHandle( );
    auto handle = list.GetHandle( );
    int childDraws = 0;
    int parentDraws = 0;
    list.OnDrawItem.connect( [&]( Control*, Message& ) { ++childDraws; } );
    form.OnDrawItem.connect( [&]( Control*, Message& message )
    {
        ++parentDraws;
        message.handled = true;
        message.result = 23;
    } );
    HDC dc = ::CreateCompatibleDC( nullptr );
    BOOST_REQUIRE( dc != nullptr );
    HDC screen = ::GetDC( nullptr );
    BOOST_REQUIRE( screen != nullptr );
    HBITMAP bitmap = ::CreateCompatibleBitmap( screen, 120, 40 );
    ::ReleaseDC( nullptr, screen );
    BOOST_REQUIRE( bitmap != nullptr );
    auto oldBitmap = ::SelectObject( dc, bitmap );
    DRAWITEMSTRUCT draw{ };
    draw.CtlType = ODT_LISTBOX;
    draw.hwndItem = handle;
    draw.hDC = dc;
    draw.itemID = 0;
    draw.rcItem = { 0, 0, 120, 30 };
    auto result = ::SendMessageW( parent, WM_DRAWITEM, 0, reinterpret_cast<LPARAM>( &draw ) );
    bool reflected = result == TRUE && childDraws == 1 && parentDraws == 0 &&
        ::GetPixel( dc, 119, 29 ) == ::GetSysColor( COLOR_WINDOW );
    BOOST_TEST( reflected );
    draw.hwndItem = nullptr;
    result = ::SendMessageW( parent, WM_DRAWITEM, 0, reinterpret_cast<LPARAM>( &draw ) );
    bool fallback = result == 23 && childDraws == 1 && parentDraws == 1;
    BOOST_TEST( fallback );
    ::SelectObject( dc, oldBitmap );
    ::DeleteObject( bitmap );
    ::DeleteDC( dc );
}

BOOST_AUTO_TEST_CASE( ListAndComboItemsSurviveHandleRecreation )
{
    Form form;
    RecreatedList<ListBox> list;
    RecreatedList<ComboBox> combo;
    auto verify = [&]( auto& control )
    {
        bool noHandle = !control.IsHandleCreated( );
        int first = control.AddItem( L"first" );
        int second = control.AddItem( L"second" );
        control.AddItem( L"third" );
        control.SetSelectedIndex( 1 );
        bool cached = noHandle && first == 0 && second == 1 && control.ItemCount( ) == 3 &&
            control.SelectedIndex( ) == 1 && control.ItemText( 1 ) == L"second" &&
            !control.IsHandleCreated( );
        BOOST_TEST( cached );
        BOOST_CHECK_THROW( control.ItemText( -1 ), std::out_of_range );
        BOOST_CHECK_THROW( control.RemoveItem( 3 ), std::out_of_range );
        BOOST_CHECK_THROW( control.SetSelectedIndex( -2 ), std::out_of_range );
        const wchar_t invalidText[] = { L'a', 0, L'b' };
        Harlinn::Common::Core::WideString invalid( invalidText, 3 );
        BOOST_CHECK_THROW( control.AddItem( invalid ), std::invalid_argument );
        control.SetParent( &form );
        control.GetHandle( );
        bool nativeItems = control.ItemCount( ) == 3 && control.ItemText( 2 ) == L"third" &&
            control.SelectedIndex( ) == 1;
        BOOST_TEST( nativeItems );
        control.RemoveItem( 0 );
        control.AddItem( L"fourth" );
        control.SetSelectedIndex( 2 );
        control.RecreateHandle( );
        bool restored = control.ItemCount( ) == 3 && control.ItemText( 0 ) == L"second" &&
            control.ItemText( 2 ) == L"fourth" && control.SelectedIndex( ) == 2;
        BOOST_TEST( restored );
        control.ClearItems( );
        bool cleared = control.ItemCount( ) == 0 && control.SelectedIndex( ) == -1;
        BOOST_TEST( cleared );
        control.RecreateHandle( );
        bool remainsEmpty = control.ItemCount( ) == 0 && control.SelectedIndex( ) == -1;
        BOOST_TEST( remainsEmpty );
    };
    verify( list );
    verify( combo );
}

BOOST_AUTO_TEST_CASE( ListItemsSurviveFailedCreationAndNativeChanges )
{
    Form form;
    RecreatedList<ListBox> list;
    list.AddItem( L"cached" );
    list.SetSelectedIndex( 0 );
    list.SetParent( &form );
    bool fail = true;
    list.OnHandleCreated.connect( [&]( Control* )
    {
        if ( fail )
        {
            throw std::runtime_error( "Test list initialization failure" );
        }
    } );
    BOOST_CHECK_THROW( list.GetHandle( ), std::runtime_error );
    bool cacheRetained = !list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemText( 0 ) == L"cached" && list.SelectedIndex( ) == 0;
    BOOST_TEST( cacheRetained );
    fail = false;
    HWND handle = list.GetHandle( );
    ::SendMessageW( handle, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>( L"native" ) );
    ::SendMessageW( handle, LB_SETCURSEL, 1, 0 );
    list.RecreateHandle( );
    bool nativeChangesRetained = list.ItemCount( ) == 2 && list.ItemText( 1 ) == L"native" &&
        list.SelectedIndex( ) == 1;
    BOOST_TEST( nativeChangesRetained );
}

BOOST_AUTO_TEST_CASE( ListItemsSurviveExternalHandleDestruction )
{
    auto verify = []<typename T>( UINT setSelection )
    {
        Form form;
        T list;
        list.AddItem( L"cached" );
        list.SetParent( &form );
        auto handle = list.GetHandle( );
        list.AddItem( L"native" );
        ::SendMessageW( handle, setSelection, 1, 0 );
        bool destroyed = ::DestroyWindow( handle ) != FALSE;
        bool cached = destroyed && !list.IsHandleCreated( ) && list.ItemCount( ) == 2 &&
            list.ItemText( 1 ) == L"native" && list.SelectedIndex( ) == 1;
        BOOST_TEST( cached );
        list.GetHandle( );
        bool restored = list.ItemCount( ) == 2 && list.ItemText( 1 ) == L"native" &&
            list.SelectedIndex( ) == 1;
        BOOST_TEST( restored );
    };
    verify.operator()<ListBox>( LB_SETCURSEL );
    verify.operator()<ComboBox>( CB_SETCURSEL );
    verify.operator()<CheckedListBox>( LB_SETCURSEL );
}

BOOST_AUTO_TEST_CASE( CheckedListRetainsChecksAfterExternalHandleDestruction )
{
    Form form;
    CheckedListBox list;
    list.AddItem( L"first" );
    list.SetParent( &form );
    auto handle = list.GetHandle( );
    list.AddItem( L"second" );
    list.SetItemCheckState( 1, CheckState::Indeterminate );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool cached = list.ItemCount( ) == 2 && list.ItemCheckState( 1 ) == CheckState::Indeterminate;
    BOOST_TEST( cached );
    list.GetHandle( );
    bool restored = list.ItemText( 1 ) == L"second" &&
        list.ItemCheckState( 1 ) == CheckState::Indeterminate;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( SubclassedStringListRetainsItemsAfterExternalDestruction )
{
    HWND handle = ::CreateWindowExW( 0, L"LISTBOX", L"", WS_POPUP | LBS_HASSTRINGS,
        0, 0, 100, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>( L"native" ) );
    ::SendMessageW( handle, LB_SETCURSEL, 0, 0 );
    Form form;
    ListBox list;
    list.SubClass( handle );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool cached = !list.IsHandleCreated( ) && list.ItemCount( ) == 1 &&
        list.ItemText( 0 ) == L"native" && list.SelectedIndex( ) == 0;
    BOOST_TEST( cached );
    list.SetParent( &form );
    list.GetHandle( );
    bool restored = list.ItemCount( ) == 1 && list.ItemText( 0 ) == L"native" &&
        list.SelectedIndex( ) == 0;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( ListRejectsOwnerDrawnItemsWithoutStrings )
{
    HWND handle = ::CreateWindowExW( 0, L"LISTBOX", L"", WS_POPUP | LBS_OWNERDRAWFIXED,
        0, 0, 100, 100, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, LB_ADDSTRING, 0, 123 );
    ListBox list;
    list.SubClass( handle );
    BOOST_CHECK_THROW( list.ItemText( 0 ), std::logic_error );
    BOOST_CHECK_THROW( list.AddItem( L"text" ), std::logic_error );
    BOOST_REQUIRE( ::DestroyWindow( handle ) != FALSE );
    bool detached = !list.IsHandleCreated( );
    BOOST_TEST( detached );
}

BOOST_AUTO_TEST_CASE( ListSelectionNotificationsCoverManagedAndNativeChanges )
{
    Form form;
    ListBox list;
    ComboBox combo;
    auto verify = [&]( auto& control, UINT setSelection, WORD notification )
    {
        std::vector<int> selections;
        control.OnSelectedIndexChanged.connect( [&]( ListControl* sender )
        {
            selections.push_back( sender->SelectedIndex( ) );
        } );
        control.AddItem( L"first" );
        control.AddItem( L"second" );
        control.SetSelectedIndex( 0 );
        control.SetSelectedIndex( 0 );
        control.SetParent( &form );
        HWND child = control.GetHandle( );
        HWND parent = form.GetHandle( );
        ::SendMessageW( child, setSelection, 1, 0 );
        ::SendMessageW( parent, WM_COMMAND, MAKEWPARAM( 0, notification ),
            reinterpret_cast<LPARAM>( child ) );
        control.ClearItems( );
        bool eventSequence = selections == std::vector<int>{ 0, 1, -1 };
        BOOST_TEST( eventSequence );
    };
    verify( list, LB_SETCURSEL, LBN_SELCHANGE );
    verify( combo, CB_SETCURSEL, CBN_SELCHANGE );
}

BOOST_AUTO_TEST_CASE( ListSelectionCommandsHonorHandledAndDestroyedControls )
{
    auto verify = []<typename T>( UINT setSelection, WORD notification )
    {
        Form form;
        RecreatedList<T> list;
        list.AddItem( L"first" );
        list.AddItem( L"second" );
        list.SetParent( &form );
        auto handle = list.GetHandle( );
        auto parent = form.GetHandle( );
        std::vector<int> selections;
        list.OnSelectedIndexChanged.connect( [&]( ListControl* sender )
        {
            selections.push_back( sender->SelectedIndex( ) );
        } );
        auto command = [&]
        {
            ::SendMessageW( parent, WM_COMMAND, MAKEWPARAM( 0, notification ),
                reinterpret_cast<LPARAM>( handle ) );
        };
        auto handled = list.OnCommand.connect( [&]( Control*, Message& message )
        {
            message.handled = true;
        } );
        ::SendMessageW( handle, setSelection, 0, 0 );
        command( );
        bool ignored = list.SelectedIndex( ) == 0 && selections.empty( );
        BOOST_TEST( ignored );
        handled.disconnect( );
        command( );
        bool resumed = selections == std::vector<int>{ 0 };
        BOOST_TEST( resumed );
        auto destroy = list.OnCommand.connect( [&]( Control*, Message& ) { list.DestroyHandle( ); } );
        ::SendMessageW( handle, setSelection, 1, 0 );
        command( );
        bool stopped = !list.IsHandleCreated( ) && list.SelectedIndex( ) == 1 &&
            selections == std::vector<int>{ 0 };
        BOOST_TEST( stopped );
        destroy.disconnect( );
        handle = list.GetHandle( );
        bool restored = list.SelectedIndex( ) == 1 && selections == std::vector<int>{ 0 };
        BOOST_TEST( restored );
        bool nativeDestroyed = false;
        auto nativeDestroy = list.OnCommand.connect( [&]( Control*, Message& )
        {
            nativeDestroyed = ::DestroyWindow( handle ) != FALSE;
        } );
        ::SendMessageW( handle, setSelection, 0, 0 );
        command( );
        bool nativeStopped = nativeDestroyed && !list.IsHandleCreated( ) &&
            list.SelectedIndex( ) == 0 && selections == std::vector<int>{ 0 };
        BOOST_TEST( nativeStopped );
        nativeDestroy.disconnect( );
        list.GetHandle( );
        bool nativeRestored = list.SelectedIndex( ) == 0 && selections == std::vector<int>{ 0 };
        BOOST_TEST( nativeRestored );
    };
    verify.operator()<ListBox>( LB_SETCURSEL, LBN_SELCHANGE );
    verify.operator()<ComboBox>( CB_SETCURSEL, CBN_SELCHANGE );
    verify.operator()<CheckedListBox>( LB_SETCURSEL, LBN_SELCHANGE );
}

BOOST_AUTO_TEST_CASE( ListSelectionChangeCanReenter )
{
    Form form;
    ListBox list;
    list.AddItem( L"first" );
    list.AddItem( L"second" );
    std::vector<int> selections;
    list.OnSelectedIndexChanged.connect( [&]( ListControl* sender )
    {
        auto selected = sender->SelectedIndex( );
        selections.push_back( selected );
        if ( selected == 0 )
        {
            sender->SetSelectedIndex( 1 );
        }
    } );
    list.SetSelectedIndex( 0 );
    bool cachedReentry = list.SelectedIndex( ) == 1 && selections == std::vector<int>{ 0, 1 };
    BOOST_TEST( cachedReentry );
    list.SetParent( &form );
    list.GetHandle( );
    selections.clear( );
    list.SetSelectedIndex( 0 );
    bool nativeReentry = list.SelectedIndex( ) == 1 && selections == std::vector<int>{ 0, 1 };
    BOOST_TEST( nativeReentry );
}

BOOST_AUTO_TEST_CASE( ProgressBarRangeAndValueSurviveRecreation )
{
    Form form;
    RecreatedList<ProgressBar> progress;
    bool defaults = progress.Minimum( ) == 0 && progress.Maximum( ) == 100 &&
        progress.Value( ) == 0 && progress.Step( ) == 10 && !progress.IsHandleCreated( );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( progress.SetMinimum( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( progress.SetMaximum( -1 ), std::out_of_range );
    BOOST_CHECK_THROW( progress.SetValue( 101 ), std::out_of_range );
    progress.SetMinimum( 10 );
    progress.SetMaximum( 100000 );
    progress.SetValue( 90000 );
    progress.SetStep( 20000 );
    progress.PerformStep( );
    bool clampedMaximum = progress.Value( ) == 100000;
    BOOST_TEST( clampedMaximum );
    progress.SetStep( -20000 );
    progress.PerformStep( );
    progress.SetParent( &form );
    HWND handle = progress.GetHandle( );
    PBRANGE range{ };
    ::SendMessageW( handle, PBM_GETRANGE, TRUE, reinterpret_cast<LPARAM>( &range ) );
    bool nativeState = range.iLow == 10 && range.iHigh == 100000 &&
        ::SendMessageW( handle, PBM_GETPOS, 0, 0 ) == 80000;
    BOOST_TEST( nativeState );
    ::SendMessageW( handle, PBM_STEPIT, 0, 0 );
    bool nativeStep = ::SendMessageW( handle, PBM_GETPOS, 0, 0 ) == 60000;
    BOOST_TEST( nativeStep );
    ::SendMessageW( handle, PBM_SETPOS, 60000, 0 );
    progress.RecreateHandle( );
    bool restored = progress.Minimum( ) == 10 && progress.Maximum( ) == 100000 &&
        progress.Value( ) == 60000 && progress.Step( ) == -20000;
    BOOST_TEST( restored );
    handle = progress.GetHandle( );
    ::SendMessageW( handle, PBM_SETRANGE32, 20, 200 );
    ::SendMessageW( handle, PBM_SETPOS, 150, 0 );
    bool nativeRange = progress.Minimum( ) == 20 && progress.Maximum( ) == 200 &&
        progress.Value( ) == 150;
    BOOST_TEST( nativeRange );
    progress.SetValue( 151 );
    progress.RecreateHandle( );
    bool nativeRangeRestored = progress.Minimum( ) == 20 && progress.Maximum( ) == 200 &&
        progress.Value( ) == 151;
    BOOST_TEST( nativeRangeRestored );
    progress.SetMaximum( 5 );
    bool rangeAdjusted = progress.Minimum( ) == 5 && progress.Maximum( ) == 5 &&
        progress.Value( ) == 5;
    BOOST_TEST( rangeAdjusted );
    progress.SetStep( ( std::numeric_limits<int>::min )( ) );
    progress.PerformStep( );
    bool clampedMinimum = progress.Value( ) == 5;
    BOOST_TEST( clampedMinimum );
}

BOOST_AUTO_TEST_CASE( SubclassedProgressBarUsesNativeRange )
{
    HWND handle = ::CreateWindowExW( 0, PROGRESS_CLASSW, L"", WS_POPUP,
        0, 0, 100, 20, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, PBM_SETRANGE32, 25, 300 );
    ::SendMessageW( handle, PBM_SETPOS, 275, 0 );
    ProgressBar progress;
    progress.SubClass( handle );
    bool adopted = progress.Minimum( ) == 25 && progress.Maximum( ) == 300 &&
        progress.Value( ) == 275;
    BOOST_TEST( adopted );
    progress.SetValue( 299 );
    bool synchronized = ::SendMessageW( handle, PBM_GETPOS, 0, 0 ) == 299;
    BOOST_TEST( synchronized );
    BOOST_CHECK_THROW( progress.SetValue( 301 ), std::out_of_range );
}

BOOST_AUTO_TEST_CASE( ProgressBarIncrementAndNativeStep )
{
    Form form;
    RecreatedList<ProgressBar> progress;
    progress.Increment( ( std::numeric_limits<int>::max )( ) );
    bool clampedHigh = progress.Value( ) == 100;
    BOOST_TEST( clampedHigh );
    progress.Increment( ( std::numeric_limits<int>::min )( ) );
    bool clampedLow = progress.Value( ) == 0;
    BOOST_TEST( clampedLow );
    progress.SetParent( &form );
    auto handle = progress.GetHandle( );
    ::SendMessageW( handle, PBM_SETSTEP, 7, 0 );
    bool nativeStep = progress.Step( ) == 7;
    BOOST_TEST( nativeStep );
    progress.PerformStep( );
    bool incremented = progress.Value( ) == 7;
    BOOST_TEST( incremented );
    ::SendMessageW( handle, PBM_SETSTEP, static_cast<WPARAM>( -4 ), 0 );
    progress.RecreateHandle( );
    bool restored = progress.Step( ) == -4 && progress.Value( ) == 7 &&
        static_cast<int>( ::SendMessageW( progress.GetHandle( ), PBM_GETSTEP, 0, 0 ) ) == -4;
    BOOST_TEST( restored );
    progress.PerformStep( );
    bool decremented = progress.Value( ) == 3;
    BOOST_TEST( decremented );
    progress.Increment( ( std::numeric_limits<int>::max )( ) );
    bool nativeClampedHigh = progress.Value( ) == 100;
    BOOST_TEST( nativeClampedHigh );
    progress.Increment( ( std::numeric_limits<int>::min )( ) );
    bool nativeClampedLow = progress.Value( ) == 0;
    BOOST_TEST( nativeClampedLow );
}

BOOST_AUTO_TEST_CASE( ProgressBarSubclassAdoptsNativeStep )
{
    HWND handle = ::CreateWindowExW( 0, PROGRESS_CLASSW, L"", WS_POPUP,
        0, 0, 100, 20, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, PBM_SETSTEP, 17, 0 );
    ProgressBar progress;
    progress.SubClass( handle );
    bool adopted = progress.Step( ) == 17;
    BOOST_TEST( adopted );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool retained = destroyed && progress.Step( ) == 17;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( ProgressBarPreservesStateAfterNativeDestruction )
{
    Form form;
    ProgressBar progress;
    progress.SetParent( &form );
    HWND handle = progress.GetHandle( );
    ::SendMessageW( handle, PBM_SETRANGE32, 10, 500 );
    ::SendMessageW( handle, PBM_SETPOS, 345, 0 );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool retained = destroyed && !progress.IsHandleCreated( ) && progress.Minimum( ) == 10 &&
        progress.Maximum( ) == 500 && progress.Value( ) == 345;
    BOOST_TEST( retained );
    progress.GetHandle( );
    bool restored = progress.Minimum( ) == 10 && progress.Maximum( ) == 500 &&
        progress.Value( ) == 345;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( TrackBarSupportsFullWidthRangeAndHandleLifecycle )
{
    Form form;
    RecreatedList<TrackBar> track;
    bool defaults = track.Minimum( ) == 0 && track.Maximum( ) == 10 && track.Value( ) == 0 &&
        !track.IsHandleCreated( );
    BOOST_TEST( defaults );
    track.SetMinimum( -100000 );
    track.SetMaximum( 100000 );
    track.SetValue( -75000 );
    BOOST_CHECK_THROW( track.SetValue( 100001 ), std::out_of_range );
    track.SetParent( &form );
    HWND handle = track.GetHandle( );
    bool nativeRange = static_cast<int>( ::SendMessageW( handle, TBM_GETRANGEMIN, 0, 0 ) ) == -100000 &&
        ::SendMessageW( handle, TBM_GETRANGEMAX, 0, 0 ) == 100000 &&
        static_cast<int>( ::SendMessageW( handle, TBM_GETPOS, 0, 0 ) ) == -75000;
    BOOST_TEST( nativeRange );
    ::SendMessageW( handle, TBM_SETPOS, TRUE, 75000 );
    track.RecreateHandle( );
    bool retained = track.Minimum( ) == -100000 && track.Maximum( ) == 100000 &&
        track.Value( ) == 75000;
    BOOST_TEST( retained );
    track.SetMinimum( 200000 );
    bool raised = track.Minimum( ) == 200000 && track.Maximum( ) == 200000 &&
        track.Value( ) == 200000;
    BOOST_TEST( raised );
    track.SetMaximum( -200000 );
    bool lowered = track.Minimum( ) == -200000 && track.Maximum( ) == -200000 &&
        track.Value( ) == -200000;
    BOOST_TEST( lowered );
    bool destroyed = ::DestroyWindow( track.GetHandle( ) ) != FALSE;
    bool afterDestruction = destroyed && !track.IsHandleCreated( ) && track.Value( ) == -200000;
    BOOST_TEST( afterDestruction );
}

BOOST_AUTO_TEST_CASE( TrackBarAdoptsSubclassedNativeState )
{
    HWND handle = ::CreateWindowExW( 0, TRACKBAR_CLASSW, L"", WS_POPUP,
        0, 0, 100, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, TBM_SETRANGEMIN, FALSE, -20 );
    ::SendMessageW( handle, TBM_SETRANGEMAX, FALSE, 50 );
    ::SendMessageW( handle, TBM_SETPOS, TRUE, 12 );
    TrackBar track;
    track.SubClass( handle );
    bool adopted = track.Minimum( ) == -20 && track.Maximum( ) == 50 && track.Value( ) == 12;
    BOOST_TEST( adopted );
    track.SetValue( -10 );
    bool nativeValue = static_cast<int>( ::SendMessageW( handle, TBM_GETPOS, 0, 0 ) ) == -10;
    BOOST_TEST( nativeValue );
    BOOST_CHECK_THROW( track.SetValue( -21 ), std::out_of_range );
}

BOOST_AUTO_TEST_CASE( TrackBarKeyboardIncrementsSurviveHandleLifecycle )
{
    Form form;
    RecreatedList<TrackBar> track;
    bool defaults = track.SmallChange( ) == 1 && track.LargeChange( ) == 5 &&
        !track.IsHandleCreated( );
    BOOST_TEST( defaults );
    BOOST_CHECK_THROW( track.SetSmallChange( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( track.SetLargeChange( -1 ), std::invalid_argument );
    track.SetSmallChange( 0 );
    track.SetLargeChange( 0 );
    bool preCreationZeros = track.SmallChange( ) == 0 && track.LargeChange( ) == 0;
    BOOST_TEST( preCreationZeros );
    track.SetMaximum( 100 );
    track.SetSmallChange( 3 );
    track.SetLargeChange( 12 );
    track.SetParent( &form );
    auto handle = track.GetHandle( );
    bool nativeIncrements = ::SendMessageW( handle, TBM_GETLINESIZE, 0, 0 ) == 3 &&
        ::SendMessageW( handle, TBM_GETPAGESIZE, 0, 0 ) == 12;
    BOOST_TEST( nativeIncrements );
    BOOST_CHECK_THROW( track.SetSmallChange( -1 ), std::invalid_argument );
    BOOST_CHECK_THROW( track.SetLargeChange( -1 ), std::invalid_argument );
    bool invalidUnchanged = track.SmallChange( ) == 3 && track.LargeChange( ) == 12;
    BOOST_TEST( invalidUnchanged );
    ::SendMessageW( handle, WM_KEYDOWN, VK_RIGHT, 0 );
    ::SendMessageW( handle, WM_KEYUP, VK_RIGHT, 0 );
    bool smallMovement = track.Value( ) == 3;
    BOOST_TEST( smallMovement );
    ::SendMessageW( handle, WM_KEYDOWN, VK_NEXT, 0 );
    ::SendMessageW( handle, WM_KEYUP, VK_NEXT, 0 );
    bool pageMovement = track.Value( ) == 15;
    BOOST_TEST( pageMovement );
    ::SendMessageW( handle, TBM_SETLINESIZE, 0, 4 );
    ::SendMessageW( handle, TBM_SETPAGESIZE, 0, 14 );
    track.RecreateHandle( );
    bool retained = track.SmallChange( ) == 4 && track.LargeChange( ) == 14 &&
        track.Value( ) == 15;
    BOOST_TEST( retained );
    track.SetSmallChange( 0 );
    track.SetLargeChange( 0 );
    bool zeros = track.SmallChange( ) == 0 && track.LargeChange( ) == 0;
    BOOST_TEST( zeros );
    track.RecreateHandle( );
    bool zerosRetained = track.SmallChange( ) == 0 && track.LargeChange( ) == 0;
    BOOST_TEST( zerosRetained );
    TrackBar initiallyZero;
    initiallyZero.SetSmallChange( 0 );
    initiallyZero.SetLargeChange( 0 );
    initiallyZero.SetParent( &form );
    initiallyZero.GetHandle( );
    bool zerosCreated = initiallyZero.SmallChange( ) == 0 && initiallyZero.LargeChange( ) == 0;
    BOOST_TEST( zerosCreated );
}

BOOST_AUTO_TEST_CASE( TrackBarSubclassAdoptsKeyboardIncrements )
{
    HWND handle = ::CreateWindowExW( 0, TRACKBAR_CLASSW, L"", WS_POPUP,
        0, 0, 100, 30, nullptr, nullptr, ::GetModuleHandleW( nullptr ), nullptr );
    BOOST_REQUIRE( handle != nullptr );
    ::SendMessageW( handle, TBM_SETLINESIZE, 0, 7 );
    ::SendMessageW( handle, TBM_SETPAGESIZE, 0, 8 );
    TrackBar track;
    track.SubClass( handle );
    bool adopted = track.SmallChange( ) == 7 && track.LargeChange( ) == 8;
    BOOST_TEST( adopted );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    bool retained = destroyed && track.SmallChange( ) == 7 && track.LargeChange( ) == 8;
    BOOST_TEST( retained );
}

BOOST_AUTO_TEST_CASE( TrackBarNotifiesChangesAndReflectsScroll )
{
    ScrollObservingForm form;
    Form otherForm;
    RecreatedList<TrackBar> track;
    TrackBar otherTrack;
    std::vector<int> values;
    int scrolls = 0;
    track.OnValueChanged.connect( [&]( TrackBar* sender )
    {
        auto value = sender->Value( );
        values.push_back( value );
        if ( value == 3 )
        {
            sender->SetValue( 4 );
        }
    } );
    track.OnScroll.connect( [&]( TrackBar* ) { ++scrolls; } );
    track.SetValue( 2 );
    track.SetValue( 2 );
    track.SetValue( 3 );
    track.SetMaximum( 2 );
    bool managedEvents = values == std::vector<int>{ 2, 3, 4, 2 } && scrolls == 0;
    BOOST_TEST( managedEvents );
    track.SetMaximum( 10 );
    track.SetParent( &form );
    HWND handle = track.GetHandle( );
    HWND parent = form.GetHandle( );
    otherTrack.SetParent( &otherForm );
    HWND otherHandle = otherTrack.GetHandle( );
    ::SendMessageW( handle, TBM_SETPOS, TRUE, 6 );
    ::SendMessageW( parent, WM_HSCROLL, MAKEWPARAM( TB_THUMBTRACK, 0 ),
        reinterpret_cast<LPARAM>( handle ) );
    ::SendMessageW( parent, WM_HSCROLL, MAKEWPARAM( TB_ENDTRACK, 0 ),
        reinterpret_cast<LPARAM>( handle ) );
    bool userEvents = values == std::vector<int>{ 2, 3, 4, 2, 6 } && scrolls == 2;
    bool parentStillReceives = form.scrollMessages_ == 2 && !form.scrollHandled_;
    BOOST_TEST( userEvents );
    BOOST_TEST( parentStillReceives );
    ::SendMessageW( handle, TBM_SETPOS, TRUE, 3 );
    ::SendMessageW( parent, WM_VSCROLL, MAKEWPARAM( TB_THUMBTRACK, 0 ),
        reinterpret_cast<LPARAM>( handle ) );
    bool verticalReentry = track.Value( ) == 4 &&
        values == std::vector<int>{ 2, 3, 4, 2, 6, 3, 4 } && scrolls == 3;
    BOOST_TEST( verticalReentry );
    ::SendMessageW( parent, WM_VSCROLL, MAKEWPARAM( TB_THUMBTRACK, 0 ),
        reinterpret_cast<LPARAM>( otherHandle ) );
    ::SendMessageW( parent, WM_HSCROLL, 0, 0 );
    bool ignoresUnrelated = scrolls == 3 && form.scrollMessages_ == 5;
    BOOST_TEST( ignoresUnrelated );
    track.RecreateHandle( );
    bool noRecreationEvent = values == std::vector<int>{ 2, 3, 4, 2, 6, 3, 4 };
    BOOST_TEST( noRecreationEvent );
}

BOOST_AUTO_TEST_CASE( TrackBarKeyboardInputRaisesEvents )
{
    Form form;
    TrackBar track;
    track.SetParent( &form );
    HWND handle = track.GetHandle( );
    int changed = 0;
    int scrolled = 0;
    track.OnValueChanged.connect( [&]( TrackBar* ) { ++changed; } );
    track.OnScroll.connect( [&]( TrackBar* ) { ++scrolled; } );
    ::SendMessageW( handle, WM_KEYDOWN, VK_RIGHT, 0 );
    ::SendMessageW( handle, WM_KEYUP, VK_RIGHT, 0 );
    bool moved = track.Value( ) == 1 && changed == 1 && scrolled >= 1;
    BOOST_TEST( moved );
}

BOOST_AUTO_TEST_CASE( NativeBoundsStaySynchronized )
{
    Form form;
    form.SetVisible( false );
    HWND handle = form.GetHandle( );
    BOOL moved = ::SetWindowPos( handle, nullptr, 120, 140, 320, 240, SWP_NOZORDER | SWP_NOACTIVATE );
    BOOST_REQUIRE( moved != FALSE );
    RECT rectangle{ };
    BOOST_REQUIRE( ::GetWindowRect( handle, &rectangle ) != FALSE );
    bool positionMatches = form.Position( ).X( ) == rectangle.left && form.Position( ).Y( ) == rectangle.top;
    bool sizeMatches = form.Size( ).Width( ) == rectangle.right - rectangle.left &&
                       form.Size( ).Height( ) == rectangle.bottom - rectangle.top;
    BOOST_TEST( positionMatches );
    BOOST_TEST( sizeMatches );
    form.SetSize( 350, 260 );
    RECT resized{ };
    BOOST_REQUIRE( ::GetWindowRect( handle, &resized ) != FALSE );
    bool positionPreserved = resized.left == rectangle.left && resized.top == rectangle.top;
    bool resizedCorrectly = form.Size( ).Width( ) == resized.right - resized.left &&
                            form.Size( ).Height( ) == resized.bottom - resized.top;
    BOOST_TEST( positionPreserved );
    BOOST_TEST( resizedCorrectly );

    Button child;
    child.SetParent( &form );
    HWND childHandle = child.GetHandle( );
    BOOL childMoved = ::SetWindowPos( childHandle, nullptr, 25, 35, 100, 40, SWP_NOZORDER | SWP_NOACTIVATE );
    BOOST_REQUIRE( childMoved != FALSE );
    RECT childRect{ };
    BOOST_REQUIRE( ::GetWindowRect( childHandle, &childRect ) != FALSE );
    POINT childPosition{ childRect.left, childRect.top };
    BOOST_REQUIRE( ::ScreenToClient( handle, &childPosition ) != FALSE );
    bool childMatches =
        child.Position( ).X( ) == childPosition.x && child.Position( ).Y( ) == childPosition.y;
    BOOST_TEST( childMatches );
}

BOOST_AUTO_TEST_CASE( DockedChildrenFollowClientBoundsAndVisibility )
{
    Form parent;
    Button fill;
    Button right;
    Button left;
    Button bottom;
    Button top;
    parent.SetVisible( false );
    parent.SetSize( 640, 480 );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    right.SetSize( 50, 10 ).SetDock( DockStyle::Right ).SetParent( &parent );
    left.SetSize( 40, 10 ).SetDock( DockStyle::Left ).SetParent( &parent );
    bottom.SetSize( 10, 30 ).SetDock( DockStyle::Bottom ).SetParent( &parent );
    top.SetSize( 10, 20 ).SetDock( DockStyle::Top ).SetParent( &parent );
    parent.PerformLayout( );
    bool noHandle = !parent.IsHandleCreated( );
    BOOST_TEST( noHandle );
    BOOST_CHECK_THROW( fill.SetDock( static_cast<DockStyle>( 99 ) ), std::invalid_argument );
    bool dockUnchanged = fill.Dock( ) == DockStyle::Fill;
    BOOST_TEST( dockUnchanged );
    parent.GetHandle( );
    RECT client = parent.GetClientRect( );
    int width = client.right;
    int height = client.bottom;
    bool topBounds = top.Position( ).X( ) == 0 && top.Position( ).Y( ) == 0 &&
                     top.Size( ).Width( ) == width && top.Size( ).Height( ) == 20;
    bool bottomBounds = bottom.Position( ).Y( ) == height - 30 && bottom.Size( ).Height( ) == 30;
    bool leftBounds = left.Position( ).X( ) == 0 && left.Position( ).Y( ) == 20 &&
                      left.Size( ).Width( ) == 40 && left.Size( ).Height( ) == height - 50;
    bool rightBounds = right.Position( ).X( ) == width - 50 && right.Size( ).Width( ) == 50;
    bool fillBounds = fill.Position( ).X( ) == 40 && fill.Position( ).Y( ) == 20 &&
                      fill.Size( ).Width( ) == width - 90 && fill.Size( ).Height( ) == height - 50;
    BOOST_TEST( topBounds );
    BOOST_TEST( bottomBounds );
    BOOST_TEST( leftBounds );
    BOOST_TEST( rightBounds );
    BOOST_TEST( fillBounds );
    RECT nativeFill{ };
    BOOST_REQUIRE( ::GetWindowRect( fill.GetHandle( ), &nativeFill ) != FALSE );
    POINT nativePosition{ nativeFill.left, nativeFill.top };
    BOOST_REQUIRE( ::ScreenToClient( parent.GetHandle( ), &nativePosition ) != FALSE );
    bool nativeMatches = nativePosition.x == fill.Position( ).X( ) &&
                         nativePosition.y == fill.Position( ).Y( ) &&
                         nativeFill.right - nativeFill.left == fill.Size( ).Width( ) &&
                         nativeFill.bottom - nativeFill.top == fill.Size( ).Height( );
    BOOST_TEST( nativeMatches );
    top.SetVisible( false );
    bool hiddenRelayout = fill.Position( ).Y( ) == 0 && fill.Size( ).Height( ) == height - 30;
    BOOST_TEST( hiddenRelayout );
    top.SetVisible( true );
    parent.SetSize( 700, 500 );
    client = parent.GetClientRect( );
    bool resized = fill.Size( ).Width( ) == client.right - 90 &&
                   fill.Size( ).Height( ) == client.bottom - 50 &&
                   right.Position( ).X( ) == client.right - 50;
    BOOST_TEST( resized );
    top.SetSize( 10, 35 );
    bool thicknessChanged = fill.Position( ).Y( ) == 35 && fill.Size( ).Height( ) == client.bottom - 65;
    BOOST_TEST( thicknessChanged );
    right.SetParent( nullptr );
    bool detachedRelayout = fill.Size( ).Width( ) == client.right - 40;
    BOOST_TEST( detachedRelayout );
}

BOOST_AUTO_TEST_CASE( DockLayoutHandlesOversizedEdges )
{
    Form parent;
    Button fill;
    Button left;
    parent.SetVisible( false );
    parent.SetSize( 450, 300 );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    left.SetSize( 1000, 20 ).SetDock( DockStyle::Left ).SetParent( &parent );
    parent.GetHandle( );
    RECT client = parent.GetClientRect( );
    bool noNegativeSpace =
        left.Size( ).Width( ) == 1000 && fill.Size( ).Width( ) == 0 && fill.Position( ).X( ) == client.right;
    BOOST_TEST( noNegativeSpace );
    left.SetDock( DockStyle::None );
    bool fillsAvailableSpace = fill.Position( ).X( ) == 0 && fill.Size( ).Width( ) == client.right;
    BOOST_TEST( fillsAvailableSpace );
}

BOOST_AUTO_TEST_CASE( DockLayoutHandlesReentrantVisibilityChange )
{
    Form parent;
    Button fill;
    Button left;
    Button top;
    parent.SetVisible( false );
    parent.SetSize( 500, 300 );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    left.SetSize( 40, 20 ).SetDock( DockStyle::Left ).SetParent( &parent );
    top.SetSize( 20, 25 ).SetDock( DockStyle::Top ).SetParent( &parent );
    parent.GetHandle( );
    bool changed = false;
    auto connection = top.OnSize.connect(
        [&]( Control *, Message & )
        {
            if (!changed)
            {
                changed = true;
                left.SetVisible( false );
            }
        } );
    parent.SetSize( 620, 340 );
    RECT client = parent.GetClientRect( );
    bool relayout = changed && !left.Visible( ) && fill.Position( ).X( ) == 0 &&
                    fill.Position( ).Y( ) == 25 && fill.Size( ).Width( ) == client.right &&
                    fill.Size( ).Height( ) == client.bottom - 25;
    BOOST_TEST( relayout );
    connection.disconnect( );
}

BOOST_AUTO_TEST_CASE( AnchorsTrackParentResizesWithoutDrift )
{
    Form parent;
    Button fixed;
    Button lowerRight;
    Button stretched;
    Button centered;
    parent.SetVisible( false );
    parent.SetSize( 500, 300 );
    fixed.MoveWindow( 10, 15, 60, 25 ).SetParent( &parent );
    lowerRight.MoveWindow( 80, 90, 60, 25 )
        .SetAnchor( AnchorStyles::Right | AnchorStyles::Bottom )
        .SetParent( &parent );
    stretched.MoveWindow( 20, 40, 100, 30 )
        .SetAnchor( AnchorStyles::Left | AnchorStyles::Right | AnchorStyles::Top | AnchorStyles::Bottom )
        .SetParent( &parent );
    centered.MoveWindow( 150, 100, 50, 20 ).SetAnchor( AnchorStyles::None ).SetParent( &parent );
    parent.GetHandle( );
    RECT original = parent.GetClientRect( );
    int fixedX = fixed.Position( ).X( );
    int lowerX = lowerRight.Position( ).X( );
    int lowerY = lowerRight.Position( ).Y( );
    int stretchWidth = stretched.Size( ).Width( );
    int stretchHeight = stretched.Size( ).Height( );
    int centerX = centered.Position( ).X( );
    int centerY = centered.Position( ).Y( );
    parent.SetSize( 601, 361 );
    RECT resizedClient = parent.GetClientRect( );
    int dx = resizedClient.right - original.right;
    int dy = resizedClient.bottom - original.bottom;
    bool fixedPreserved = fixed.Position( ).X( ) == fixedX;
    bool moved = lowerRight.Position( ).X( ) == lowerX + dx && lowerRight.Position( ).Y( ) == lowerY + dy;
    bool resized =
        stretched.Size( ).Width( ) == stretchWidth + dx && stretched.Size( ).Height( ) == stretchHeight + dy;
    bool centeredCorrectly =
        centered.Position( ).X( ) == centerX + dx / 2 && centered.Position( ).Y( ) == centerY + dy / 2;
    BOOST_TEST( fixedPreserved );
    BOOST_TEST( moved );
    BOOST_TEST( resized );
    BOOST_TEST( centeredCorrectly );
    parent.SetSize( 500, 300 );
    bool restored = lowerRight.Position( ).X( ) == lowerX && lowerRight.Position( ).Y( ) == lowerY &&
                    stretched.Size( ).Width( ) == stretchWidth &&
                    stretched.Size( ).Height( ) == stretchHeight && centered.Position( ).X( ) == centerX &&
                    centered.Position( ).Y( ) == centerY;
    BOOST_TEST( restored );
    lowerRight.SetPosition( 35, 45 );
    parent.SetSize( 550, 330 );
    RECT next = parent.GetClientRect( );
    bool rebased = lowerRight.Position( ).X( ) == 35 + next.right - original.right &&
                   lowerRight.Position( ).Y( ) == 45 + next.bottom - original.bottom;
    BOOST_TEST( rebased );
    BOOST_CHECK_THROW( lowerRight.SetAnchor( static_cast<AnchorStyles>( 16 ) ), std::invalid_argument );
    bool unchanged = lowerRight.Anchor( ) == ( AnchorStyles::Right | AnchorStyles::Bottom );
    BOOST_TEST( unchanged );
}

BOOST_AUTO_TEST_CASE( AnchorsRecoverAfterHiddenResizeAndDockChanges )
{
    Form parent;
    Button child;
    parent.SetVisible( false );
    parent.SetSize( 500, 300 );
    child.MoveWindow( 30, 40, 100, 25 )
        .SetAnchor( AnchorStyles::Right | AnchorStyles::Bottom )
        .SetParent( &parent );
    parent.GetHandle( );
    RECT original = parent.GetClientRect( );
    int x = child.Position( ).X( );
    int y = child.Position( ).Y( );
    child.SetVisible( false );
    parent.SetSize( 620, 340 );
    child.SetVisible( true );
    RECT resized = parent.GetClientRect( );
    bool caughtUp = child.Position( ).X( ) == x + resized.right - original.right &&
                    child.Position( ).Y( ) == y + resized.bottom - original.bottom;
    BOOST_TEST( caughtUp );
    child.SetDock( DockStyle::Fill );
    bool dockWins = child.Dock( ) == DockStyle::Fill && child.Size( ).Width( ) == resized.right &&
                    child.Size( ).Height( ) == resized.bottom;
    BOOST_TEST( dockWins );
    child.SetAnchor( AnchorStyles::Right | AnchorStyles::Bottom );
    bool anchorWins = child.Dock( ) == DockStyle::None;
    BOOST_TEST( anchorWins );
    parent.SetSize( 650, 360 );
    RECT next = parent.GetClientRect( );
    bool newReference = child.Position( ).X( ) == next.right - resized.right &&
                        child.Position( ).Y( ) == next.bottom - resized.bottom;
    BOOST_TEST( newReference );
}

BOOST_AUTO_TEST_CASE( AnchoredSizeRecoversAfterClamping )
{
    Form parent;
    Button child;
    parent.SetVisible( false );
    parent.SetSize( 700, 500 );
    child.MoveWindow( 20, 20, 100, 60 )
        .SetAnchor( AnchorStyles::Left | AnchorStyles::Right | AnchorStyles::Top | AnchorStyles::Bottom )
        .SetParent( &parent );
    parent.GetHandle( );
    int initialWidth = child.Size( ).Width( );
    int initialHeight = child.Size( ).Height( );
    parent.SetSize( 200, 150 );
    bool clamped = child.Size( ).Width( ) == 0 && child.Size( ).Height( ) == 0;
    BOOST_TEST( clamped );
    parent.SetSize( 700, 500 );
    bool restored = child.Size( ).Width( ) == initialWidth && child.Size( ).Height( ) == initialHeight;
    BOOST_TEST( restored );
}

BOOST_AUTO_TEST_CASE( LayoutSuspensionBatchesAndDefersWork )
{
    Form parent;
    Button fill;
    parent.SetVisible( false );
    parent.SetSize( 500, 300 );
    parent.SuspendLayout( );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    bool noHandle = !parent.IsHandleCreated( );
    BOOST_TEST( noHandle );
    parent.GetHandle( );
    int originalWidth = fill.Size( ).Width( );
    parent.SuspendLayout( );
    parent.SetSize( 600, 350 );
    bool stillDeferred = fill.Size( ).Width( ) == originalWidth;
    BOOST_TEST( stillDeferred );
    parent.ResumeLayout( );
    bool nestedDeferred = fill.Size( ).Width( ) == originalWidth;
    BOOST_TEST( nestedDeferred );
    parent.ResumeLayout( );
    RECT client = parent.GetClientRect( );
    bool applied = fill.Size( ).Width( ) == client.right && fill.Size( ).Height( ) == client.bottom;
    BOOST_TEST( applied );
    parent.SuspendLayout( );
    parent.SetSize( 650, 400 );
    parent.ResumeLayout( false );
    bool explicitlyDeferred = fill.Size( ).Width( ) == client.right;
    BOOST_TEST( explicitlyDeferred );
    parent.PerformLayout( );
    client = parent.GetClientRect( );
    bool explicitlyApplied = fill.Size( ).Width( ) == client.right && fill.Size( ).Height( ) == client.bottom;
    BOOST_TEST( explicitlyApplied );
    parent.ResumeLayout( );
}

BOOST_AUTO_TEST_CASE( SuspendingDuringLayoutDefersRemainingChildren )
{
    Form parent;
    Button fill;
    Button top;
    parent.SetVisible( false );
    parent.SetSize( 500, 300 );
    fill.SetDock( DockStyle::Fill ).SetParent( &parent );
    top.SetSize( 40, 20 ).SetDock( DockStyle::Top ).SetParent( &parent );
    parent.GetHandle( );
    int previousWidth = fill.Size( ).Width( );
    bool suspended = false;
    auto connection = top.OnSize.connect(
        [&]( Control *, Message & )
        {
            if (!suspended)
            {
                suspended = true;
                parent.SuspendLayout( );
            }
        } );
    parent.SetSize( 600, 350 );
    bool deferred = suspended && fill.Size( ).Width( ) == previousWidth;
    BOOST_TEST( deferred );
    parent.ResumeLayout( );
    RECT client = parent.GetClientRect( );
    bool resumed = fill.Size( ).Width( ) == client.right && fill.Size( ).Height( ) == client.bottom - 20;
    BOOST_TEST( resumed );
    connection.disconnect( );
}

BOOST_AUTO_TEST_CASE( NotificationsPreserveChildResultAndFallBackToParent )
{
    Form form;
    Button button;
    HWND parent = form.GetHandle( );
    button.SetParent( &form );
    HWND child = button.GetHandle( );
    int childCalls = 0;
    int parentCalls = 0;
    bool childHandles = true;
    LRESULT childResult = 0;
    button.OnNotify.connect(
        [&]( Control *, Message &message )
        {
            ++childCalls;
            message.handled = childHandles;
            message.result = childResult;
        } );
    form.OnNotify.connect(
        [&]( Control *, Message &message )
        {
            ++parentCalls;
            message.handled = true;
            message.result = 37;
        } );
    NMHDR notification{ };
    notification.hwndFrom = child;
    notification.code = NM_CUSTOMDRAW;
    LRESULT zero = ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    childResult = 42;
    LRESULT nonzero = ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    childHandles = false;
    LRESULT fallback = ::SendMessageW( parent, WM_NOTIFY, 0, reinterpret_cast<LPARAM>( &notification ) );
    bool childResults = zero == 0 && nonzero == 42;
    bool parentResult = fallback == 37;
    bool dispatchCounts = childCalls == 3 && parentCalls == 1;
    BOOST_TEST( childResults );
    BOOST_TEST( parentResult );
    BOOST_TEST( dispatchCounts );
}

BOOST_AUTO_TEST_CASE( CachedStateDoesNotCreateHandle )
{
    TestControl control;
    control.SetText( L"before creation" );
    control.SetEnabled( false );
    control.SetTabStop( false );
    control.Refresh( );
    bool notFocused = !control.Focused( );
    bool noHandle = !control.IsHandleCreated( );
    bool textMatches = control.Text( ) == L"before creation";
    bool lengthMatches = control.TextLength( ) == 15;
    bool disabled = !control.Enabled( );
    BOOST_TEST( noHandle );
    BOOST_TEST( notFocused );
    BOOST_TEST( textMatches );
    BOOST_TEST( lengthMatches );
    BOOST_TEST( disabled );
}

BOOST_AUTO_TEST_CASE( FocusQueriesDoNotCreateHandlesAndRespectWindowState )
{
    Form parent;
    Button child;
    child.SetParent( &parent );
    bool noFocusOrHandle = !parent.ContainsFocus( ) && !child.ContainsFocus( ) && !parent.CanFocus( ) &&
                           !child.CanFocus( ) && !parent.IsHandleCreated( );
    BOOST_TEST( noFocusOrHandle );
    parent.SetVisible( false );
    HWND parentHandle = parent.GetHandle( );
    HWND childHandle = child.GetHandle( );
    bool hiddenCannotFocus = !parent.CanFocus( ) && !child.CanFocus( );
    BOOST_TEST( hiddenCannotFocus );
    ::ShowWindow( parentHandle, SW_SHOWNOACTIVATE );
    bool visibleCanFocus = parent.CanFocus( ) && child.CanFocus( );
    BOOST_TEST( visibleCanFocus );
    ::SetFocus( childHandle );
    bool childFocused = child.Focused( ) && child.ContainsFocus( ) && parent.ContainsFocus( );
    BOOST_TEST( childFocused );
    parent.SetEnabled( false );
    bool disabledCannotFocus = !parent.CanFocus( ) && !child.CanFocus( );
    BOOST_TEST( disabledCannotFocus );
}

BOOST_AUTO_TEST_CASE( ChildFirstCreationDoesNotDuplicateNativeWindow )
{
    Form parent;
    Button child;
    child.SetParent( &parent );
    int created = 0;
    child.OnHandleCreated.connect( [&]( Control * ) { ++created; } );
    HWND handle = child.GetHandle( );
    HWND parentHandle = parent.GetHandle( );
    HWND firstChild = ::GetWindow( parentHandle, GW_CHILD );
    bool oneWindow = firstChild == handle && ::GetWindow( firstChild, GW_HWNDNEXT ) == nullptr;
    bool oneNotification = created == 1;
    bool registered = TestControl::GetControlFromHWND( handle ) == &child;
    BOOST_TEST( oneWindow );
    BOOST_TEST( oneNotification );
    BOOST_TEST( registered );
}

BOOST_AUTO_TEST_CASE( ChildCreationMayDetachSibling )
{
    Form parent;
    Button first;
    Button removed;
    Button last;
    first.SetParent( &parent );
    removed.SetParent( &parent );
    last.SetParent( &parent );
    first.OnHandleCreated.connect( [&]( Control * ) { removed.SetParent( nullptr ); } );
    parent.GetHandle( );
    bool firstCreated = first.IsHandleCreated( );
    bool lastCreated = last.IsHandleCreated( );
    bool removedDetached = !removed.HasParent( ) && !removed.IsHandleCreated( );
    bool collectionMatches = parent.Controls( ).Count( ) == 2 && parent.Controls( ).At( 0 ) == &first &&
                             parent.Controls( ).At( 1 ) == &last;
    BOOST_TEST( firstCreated );
    BOOST_TEST( lastCreated );
    BOOST_TEST( removedDetached );
    BOOST_TEST( collectionMatches );
}

BOOST_AUTO_TEST_CASE( EffectiveStateFollowsParentsWithoutLosingLocalState )
{
    Form parent;
    Button child;
    child.SetParent( &parent );
    parent.SetEnabled( false );
    parent.SetVisible( false );
    bool inheritedBeforeCreation =
        !child.Enabled( ) && !child.Visible( ) && !parent.IsHandleCreated( ) && !child.IsHandleCreated( );
    BOOST_TEST( inheritedBeforeCreation );
    parent.GetHandle( );
    HWND handle = child.GetHandle( );
    bool localStyles = ( ::GetWindowLongW( handle, GWL_STYLE ) & ( WS_DISABLED | WS_VISIBLE ) ) == WS_VISIBLE;
    BOOST_TEST( localStyles );
    parent.SetEnabled( true );
    parent.SetVisible( true );
    bool restored = child.Enabled( ) && child.Visible( ) && ::IsWindowEnabled( handle );
    BOOST_TEST( restored );
    child.SetEnabled( false );
    child.SetVisible( false );
    parent.SetEnabled( false );
    parent.SetVisible( false );
    parent.SetEnabled( true );
    parent.SetVisible( true );
    bool localSettingsPreserved = !child.Enabled( ) && !child.Visible( );
    BOOST_TEST( localSettingsPreserved );
}

BOOST_AUTO_TEST_CASE( TwoArgumentFactoryUsesMutableParent )
{
    TestControl parent;
    auto child = make_control<ConstructedControl>( &parent, 3, 7 );
    bool parentMatches = child->Parent( ) == &parent && parent.Controls( ).Contains( child.get( ) );
    bool argumentsMatch = child->first_ == 3 && child->second_ == 7;
    BOOST_TEST( parentMatches );
    BOOST_TEST( argumentsMatch );
}

BOOST_AUTO_TEST_CASE( DirectNativeStateChangesUpdateManagedState )
{
    Form parent;
    Button child;
    parent.SetVisible( false );
    child.SetParent( &parent );
    HWND handle = parent.GetHandle( );
    child.GetHandle( );
    ::EnableWindow( handle, FALSE );
    bool disabled = !parent.Enabled( ) && !child.Enabled( );
    BOOST_TEST( disabled );
    ::EnableWindow( handle, TRUE );
    bool enabled = parent.Enabled( ) && child.Enabled( );
    BOOST_TEST( enabled );
    ::ShowWindow( handle, SW_SHOWNOACTIVATE );
    bool shown = parent.Visible( ) && child.Visible( );
    BOOST_TEST( shown );
    ::ShowWindow( handle, SW_HIDE );
    bool hidden = !parent.Visible( ) && !child.Visible( );
    BOOST_TEST( hidden );
}

BOOST_AUTO_TEST_CASE( FailedNativeVisibilityChangeRestoresState )
{
    TestControl control;
    HWND handle = control.GetHandle( );
    bool destroyed = ::DestroyWindow( handle ) != FALSE;
    BOOST_TEST( destroyed );
    BOOST_CHECK_THROW( control.SetVisible( false ), std::exception );
    bool visiblePreserved = control.Visible( );
    BOOST_TEST( visiblePreserved );
}

BOOST_AUTO_TEST_CASE( NativeEnabledTextAndTabStyle )
{
    TestControl control;
    control.SetEnabled( false );
    control.SetText( L"initial" );
    HWND handle = control.GetHandle( );
    bool disabled = !::IsWindowEnabled( handle );
    bool textMatches = control.Text( ) == L"initial";
    BOOST_TEST( disabled );
    BOOST_TEST( textMatches );
    control.SetEnabled( true );
    bool enabled = ::IsWindowEnabled( handle ) != FALSE;
    BOOST_TEST( enabled );
    control.SetTabStop( false );
    LONG style = ::GetWindowLongW( handle, GWL_STYLE );
    bool borderPreserved = ( style & WS_BORDER ) != 0;
    bool tabOff = ( style & WS_TABSTOP ) == 0;
    BOOST_TEST( borderPreserved );
    BOOST_TEST( tabOff );
    control.SetTabStop( true );
    style = ::GetWindowLongW( handle, GWL_STYLE );
    bool tabOn = ( style & WS_TABSTOP ) != 0;
    BOOST_TEST( tabOn );
    control.SetText( L"updated" );
    bool updated = control.Text( ) == L"updated";
    BOOST_TEST( updated );
}

BOOST_AUTO_TEST_CASE( ButtonStyleRespectsCachedState )
{
    TestButton button;
    button.SetVisible( false );
    button.SetTabStop( false );
    DWORD style = button.GetStyle( );
    bool hidden = ( style & WS_VISIBLE ) == 0;
    bool noTabStop = ( style & WS_TABSTOP ) == 0;
    bool child = ( style & WS_CHILD ) != 0;
    BOOST_TEST( hidden );
    BOOST_TEST( noTabStop );
    BOOST_TEST( child );
}

BOOST_AUTO_TEST_CASE( RecreateHandlePreservesTextAndRaisesLifecycleEvents )
{
    int created = 0;
    int destroying = 0;
    TestControl control;
    control.OnHandleCreated.connect( [&]( Control * ) { ++created; } );
    control.OnBeforeHandleDestroy.connect( [&]( Control * ) { ++destroying; } );
    HWND handle = control.GetHandle( );
    ::SetWindowTextW( handle, L"native text" );
    control.RecreateHandle( );
    bool textPreserved = control.Text( ) == L"native text";
    bool lifecycle = created == 2 && destroying == 1;
    bool valid = control.IsValid( );
    BOOST_TEST( textPreserved );
    BOOST_TEST( lifecycle );
    BOOST_TEST( valid );
}

BOOST_AUTO_TEST_CASE( ParentRelationsCanBeRemovedAndCyclesRejected )
{
    TestControl parent;
    TestControl child;
    child.SetParent( &parent );
    bool attached = child.Parent( ) == &parent && parent.Controls( ).Contains( &child );
    bool indexed = parent.Controls( ).Count( ) == 1 && parent.Controls( ).At( 0 ) == &child;
    BOOST_TEST( attached );
    BOOST_TEST( indexed );
    BOOST_CHECK_THROW( parent.Controls( ).At( 1 ), std::out_of_range );
    BOOST_CHECK_THROW( parent.SetParent( &child ), std::logic_error );
    BOOST_CHECK_THROW( parent.SetParent( &parent ), std::logic_error );
    child.SetParent( nullptr );
    bool detached = !child.HasParent( ) && !parent.Controls( ).Contains( &child );
    BOOST_TEST( detached );
    child.SetParent( &parent );
    bool reattached = child.Parent( ) == &parent && parent.Controls( ).Contains( &child );
    BOOST_TEST( reattached );
}

BOOST_AUTO_TEST_CASE( FailedReparentingPreservesOriginalRelationship )
{
    TestControl originalParent;
    TestControl newParent;
    FailingControl child;
    child.SetParent( &originalParent );
    newParent.GetHandle( );
    BOOST_CHECK_THROW( child.SetParent( &newParent ), std::runtime_error );
    bool originalPreserved =
        child.Parent( ) == &originalParent && originalParent.Controls( ).Contains( &child );
    bool newParentUnchanged = !newParent.Controls( ).Contains( &child );
    BOOST_TEST( originalPreserved );
    BOOST_TEST( newParentUnchanged );
}

BOOST_AUTO_TEST_CASE( DestroyingParentPreservesGrandchildRelationship )
{
    TestControl child;
    TestControl grandchild;
    {
        TestControl parent;
        child.SetParent( &parent );
        grandchild.SetParent( &child );
    }
    bool detached = !child.HasParent( );
    bool stillAttached = grandchild.Parent( ) == &child && child.Controls( ).Contains( &grandchild );
    BOOST_TEST( detached );
    BOOST_TEST( stillAttached );
}

BOOST_AUTO_TEST_CASE( ReparentWindowWithNoPreviousNativeParent )
{
    TestControl parent;
    TestControl child;
    HWND parentHandle = parent.GetHandle( );
    HWND childHandle = child.GetHandle( );
    child.SetParent( &parent );
    bool nativeParentMatches = ::GetAncestor( childHandle, GA_PARENT ) == parentHandle;
    bool managedParentMatches = child.Parent( ) == &parent && parent.Controls( ).Contains( &child );
    BOOST_TEST( nativeParentMatches );
    BOOST_TEST( managedParentMatches );
    child.SetParent( nullptr );
    bool detached = !child.HasParent( ) && !child.IsHandleCreated( );
    BOOST_TEST( detached );
}

BOOST_AUTO_TEST_CASE( EmptyUpdateRegionIsNotAnError )
{
    TestControl control;
    HWND handle = control.GetHandle( );
    ::ShowWindow( handle, SW_SHOWNOACTIVATE );
    ::UpdateWindow( handle );
    ::ValidateRect( handle, nullptr );
    ::SetLastError( ERROR_ACCESS_DENIED );
    RECT rect = control.UpdateRect( );
    bool empty = ::IsRectEmpty( &rect ) != FALSE;
    BOOST_TEST( empty );
    RECT update{ 1, 2, 20, 30 };
    control.InvalidateRect( update );
    rect = control.UpdateRect( );
    bool matches = ::EqualRect( &rect, &update ) != FALSE;
    BOOST_TEST( matches );
    control.Refresh( );
    rect = control.UpdateRect( );
    bool refreshed = ::IsRectEmpty( &rect ) != FALSE;
    BOOST_TEST( refreshed );
}

BOOST_AUTO_TEST_CASE( MenuAndMouseWheelMessagesAreDispatched )
{
    TestControl control;
    int popupCount = 0;
    int wheelCount = 0;
    control.OnInitMenuPopup.connect( [&]( Control *, Message & ) { ++popupCount; } );
    control.OnMouseWheel.connect( [&]( Control *, Message & ) { ++wheelCount; } );
    Message message{ };
    message.message = WM_INITMENUPOPUP;
    control.HandleMessage( message );
    message.message = WM_MOUSEWHEEL;
    control.HandleMessage( message );
    message.message = WM_MOUSEHWHEEL;
    control.HandleMessage( message );
    bool popupDispatched = popupCount == 1;
    bool wheelsDispatched = wheelCount == 2;
    BOOST_TEST( popupDispatched );
    BOOST_TEST( wheelsDispatched );
}

BOOST_AUTO_TEST_SUITE_END( )
