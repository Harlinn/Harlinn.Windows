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

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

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
