#include "EAlienWaveGame.h"
#include <HWDXApplication.h>
#include <HWGraphics.h>
#include <HWGraphicsD3D11.h>
#include <HWGraphicsD3D11On12.h>
#include <HWGraphicsD3D12.h>
#include <HWMenu.h>

#include <algorithm>
#include <array>
#include <chrono>

using namespace Harlinn;
using namespace Harlinn::Common::Core;
using namespace Harlinn::Windows;

namespace
{
    namespace D2D = Harlinn::Windows::Graphics::D2D;
    namespace D3D11 = Harlinn::Windows::Graphics::D3D11;
    namespace D3D11On12 = Harlinn::Windows::Graphics::D3D11On12;
    namespace D3D12 = Harlinn::Windows::Graphics::D3D12;
    namespace DXGI = Harlinn::Windows::Graphics::DXGI;
    using Game = AlienWave::Game;
    using Clock = std::chrono::steady_clock;

    class AlienWaveForm final : public DXForm
    {
        Game game_;
        D3D11::Device5 device11_;
        D3D11::DeviceContext context11_;
        D3D11On12::Device2 on12_;
        D2D::Factory8 factory2d_;
        D2D::Device7 device2d_;
        D2D::DeviceContext6 context2d_;
        D2D::SolidColorBrush brush_;
        std::array<D3D11::Resource, DXContext::BACK_BUFFERS_COUNT> wrapped_;
        std::array<D2D::Bitmap1, DXContext::BACK_BUFFERS_COUNT> targets_;
        TextMenuItem* pauseItem_ = nullptr;
        Clock::time_point lastFrame_ = Clock::now( );
        bool leftArrow_ = false;
        bool rightArrow_ = false;
        bool leftKey_ = false;
        bool rightKey_ = false;
        bool fire_ = false;
        WideString title_;

    public:
        AlienWaveForm( )
        {
            SetText( L"EAlienWave" );
            SetSize( 1000, 780 );
        }

        void ShutdownGraphics( )
        {
            auto* context = Context( );
            if ( context && device11_ )
            {
                context->WaitForLastSubmittedFrame( );
                DoOnInvalidateDeviceObjects( context );
            }
        }

    protected:
        void DoOnInitialize( ) override
        {
            Base::DoOnInitialize( );
            auto menu = std::make_unique<MenuBar>( );
            auto gameMenu = menu->AddSubMenu( L"&Game" );
            gameMenu->AddMenuItem( L"&New Game", [ this ]( MenuItem* ) { NewGame( ); } );
            pauseItem_ =
                gameMenu->AddMenuItem( L"&Pause", [ this ]( MenuItem* ) { TogglePause( ); } );
            gameMenu->AddSeparator( );
            gameMenu->AddMenuItem( L"E&xit", [ this ]( MenuItem* ) { Close( ); } );
            auto helpMenu = menu->AddSubMenu( L"&Help" );
            helpMenu->AddMenuItem( L"&Controls", [ this ]( MenuItem* ) {
                ::MessageBoxW( GetHandle( ),
                    L"Move: Left/Right or A/D\nFire: Space\nPause: P\nRestart: "
                    L"Game > New Game",
                    L"EAlienWave controls", MB_OK | MB_ICONINFORMATION );
                } );
            SetMenu( std::move( menu ) );
        }

        void DoOnHandleCreated( ) override
        {
            DXForm::DoOnHandleCreated( );
            auto* context = Context( );
            if ( !context )
                throw std::runtime_error( "The Direct3D context was not created." );
            const auto client = GetClientRect( );
            const auto width = static_cast< UINT >( client.right - client.left );
            const auto height = static_cast< UINT >( client.bottom - client.top );
            DXGI_SWAP_CHAIN_DESC1 desc{};
            context->SwapChain( ).GetDesc1( &desc );
            if ( width && height && ( width != desc.Width || height != desc.Height ) )
                context->Resize( GetHandle( ), width, height );
            if ( !device11_ )
                DoOnCreateDeviceObjects( context );
        }

        void DoOnSize( Message& message ) override
        {
            Form::DoOnSize( message );
            const auto width = static_cast< UINT >( LOWORD( message.lParam ) );
            const auto height = static_cast< UINT >( HIWORD( message.lParam ) );
            if ( Context( ) && device11_ && width != 0 && height != 0 )
                Context( )->Resize( message.hwnd, width, height );
            lastFrame_ = Clock::now( );
        }

        void DoOnRenderFrame( ) override
        {
            const auto client = GetClientRect( );
            if ( client.right <= client.left || client.bottom <= client.top ||
                ::IsIconic( GetHandle( ) ) )
            {
                lastFrame_ = Clock::now( );
                if ( !::WaitMessage( ) )
                    ThrowLastOSError( );
                return;
            }
            DXForm::DoOnRenderFrame( );
        }

        void DoOnCreateDeviceObjects( DXContext* context ) override
        {
            device11_ = D3D11On12::CreateDevice( context->Device( ),
                D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                context->CommandQueue( ), context11_ );
            on12_ = device11_.As<D3D11On12::Device2>( );
            auto dxgiDevice = on12_.As<DXGI::Device>( );
            factory2d_ =
                D2D::CreateFactory<D2D::Factory8>( D2D1_FACTORY_TYPE_SINGLE_THREADED );
            device2d_ = factory2d_.CreateDevice( dxgiDevice );
            context2d_ =
                device2d_.CreateDeviceContext( D2D1_DEVICE_CONTEXT_OPTIONS_NONE );
            context2d_.SetUnitMode( D2D1_UNIT_MODE_PIXELS );
            brush_ =
                context2d_.CreateSolidColorBrush( D2D1::ColorF( D2D1::ColorF::White ) );
            const D3D11_RESOURCE_FLAGS flags{ D3D11_BIND_RENDER_TARGET };
            const auto bitmapProperties = D2D1::BitmapProperties1(
                D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                D2D1::PixelFormat( static_cast< DXGI_FORMAT >( context->Format( ) ),
                    D2D1_ALPHA_MODE_IGNORE ) );
            for ( size_t i = 0; i < wrapped_.size( ); ++i )
            {
                wrapped_[ i ] = on12_.CreateWrappedResource(
                    context->RenderTargetResources( )[ i ], flags,
                    D3D12::ResourceStates::RenderTarget, D3D12::ResourceStates::Present );
                auto surface = wrapped_[ i ].As<DXGI::Surface>( );
                targets_[ i ] =
                    context2d_.CreateBitmapFromDxgiSurface( surface, bitmapProperties );
            }
            lastFrame_ = Clock::now( );
        }

        void DoOnInvalidateDeviceObjects( DXContext* ) override
        {
            if ( context2d_ )
                context2d_.SetTarget( nullptr );
            for ( auto& target : targets_ )
                target.ResetPtr( );
            for ( auto& resource : wrapped_ )
                resource.ResetPtr( );
            brush_.ResetPtr( );
            context2d_.ResetPtr( );
            device2d_.ResetPtr( );
            factory2d_.ResetPtr( );
            on12_.ResetPtr( );
            if ( context11_ )
                context11_.Flush( );
            context11_.ResetPtr( );
            device11_.ResetPtr( );
        }

        void DoOnRender( ) override
        {
            const auto now = Clock::now( );
            const float elapsed =
                std::chrono::duration<float>( now - lastFrame_ ).count( );
            lastFrame_ = now;
            game_.Update( elapsed, leftArrow_ || leftKey_, rightArrow_ || rightKey_,
                fire_ );
            UpdateTitle( );
        }

        void DoOnFrameDone( ) override
        {
            auto* context = Context( );
            if ( !context || !on12_ || !context2d_ || !context11_ )
                throw std::logic_error(
                    "Direct2D rendering resources are not initialized." );
            context->CommandList( ).Close( );
            context->ExecuteCommandList( );
            const auto index = context->SwapChain( ).GetCurrentBackBufferIndex( );
            if ( index >= wrapped_.size( ) || !wrapped_[ index ] || !targets_[ index ] )
                throw std::logic_error(
                    "The current Direct2D back buffer is unavailable." );
            ID3D11Resource* resource =
                wrapped_[ index ].GetInterfacePointer<ID3D11Resource>( );
            on12_.AcquireWrappedResources( &resource, 1 );
            context2d_.SetTarget( targets_[ index ] );
            context2d_.BeginDraw( );
            try
            {
                DrawGame( );
                context2d_.EndDraw( );
            }
            catch ( ... )
            {
                context2d_.SetTarget( nullptr );
                on12_.ReleaseWrappedResources( &resource, 1 );
                context11_.Flush( );
                throw;
            }
            context2d_.SetTarget( nullptr );
            on12_.ReleaseWrappedResources( &resource, 1 );
            context11_.Flush( );
            context->Present( );
            context->FrameCompleted( );
        }

        void DoOnKeyDown( Message& message ) override
        {
            Base::DoOnKeyDown( message );
            switch ( message.wParam )
            {
                case VK_LEFT:
                    leftArrow_ = true;
                    break;
                case 'A':
                    leftKey_ = true;
                    break;
                case VK_RIGHT:
                    rightArrow_ = true;
                    break;
                case 'D':
                    rightKey_ = true;
                    break;
                case VK_SPACE:
                    fire_ = true;
                    break;
                case 'P':
                    if ( ( message.lParam & ( 1LL << 30 ) ) == 0 )
                        TogglePause( );
                    break;
                default:
                    return;
            }
            message.handled = true;
        }

        void DoOnKeyUp( Message& message ) override
        {
            Base::DoOnKeyUp( message );
            switch ( message.wParam )
            {
                case VK_LEFT:
                    leftArrow_ = false;
                    break;
                case 'A':
                    leftKey_ = false;
                    break;
                case VK_RIGHT:
                    rightArrow_ = false;
                    break;
                case 'D':
                    rightKey_ = false;
                    break;
                case VK_SPACE:
                    fire_ = false;
                    break;
                default:
                    return;
            }
            message.handled = true;
        }

        void DoOnKillFocus( Message& message ) override
        {
            leftArrow_ = rightArrow_ = leftKey_ = rightKey_ = fire_ = false;
            Base::DoOnKillFocus( message );
        }

    private:
        void NewGame( )
        {
            game_.Reset( );
            pauseItem_->SetChecked( false );
            lastFrame_ = Clock::now( );
            UpdateTitle( );
        }
        void TogglePause( )
        {
            game_.TogglePause( );
            pauseItem_->SetChecked( game_.Paused( ) );
            lastFrame_ = Clock::now( );
            UpdateTitle( );
        }
        void UpdateTitle( )
        {
            auto title = Format(
                L"EAlienWave  |  Score: {}  Lives: {}  Wave: {}{}", game_.Score( ),
                game_.Lives( ), game_.Wave( ),
                game_.GameOver( ) ? ( game_.Won( ) ? L"  -  Victory!" : L"  -  Game Over" )
                : ( game_.Paused( ) ? L"  -  Paused" : L"" ) );
            if ( title != title_ )
            {
                title_ = std::move( title );
                SetText( title_ );
            }
        }
        void Rectangle( float x, float y, float width, float height,
            const D2D1_COLOR_F& color )
        {
            brush_.SetColor( color );
            const D2D1_RECT_F rect{ x - width * 0.5f, y - height * 0.5f,
                                   x + width * 0.5f, y + height * 0.5f };
            context2d_.FillRectangle( rect, brush_ );
        }
        void Sprite( float x, float y, float width, float height,
            const std::array<unsigned char, 6>& rows,
            const D2D1_COLOR_F& color )
        {
            brush_.SetColor( color );
            const float cellWidth = width / 8.0f;
            const float cellHeight = height / 6.0f;
            for ( size_t row = 0; row < rows.size( ); ++row )
            {
                for ( unsigned column = 0; column < 8;)
                {
                    if ( ( rows[ row ] & ( 0x80u >> column ) ) == 0 )
                    {
                        ++column;
                        continue;
                    }
                    const unsigned start = column++;
                    while ( column < 8 && ( rows[ row ] & ( 0x80u >> column ) ) != 0 )
                        ++column;
                    const float left = x - width * 0.5f + start * cellWidth;
                    const float top =
                        y - height * 0.5f + static_cast< float >( row ) * cellHeight;
                    const D2D1_RECT_F rect{ left, top, left + ( column - start ) * cellWidth,
                                           top + cellHeight };
                    context2d_.FillRectangle( rect, brush_ );
                }
            }
        }
        void DrawGame( );
    };

    void AlienWaveForm::DrawGame( )
    {
        const auto client = GetClientRect( );
        const float width = static_cast< float >( client.right - client.left );
        const float height = static_cast< float >( client.bottom - client.top );
        const float scale = ( std::min )( width / Game::Width, height / Game::Height );
        context2d_.SetTransform(
            D2D1::Matrix3x2F::Scale( scale, scale ) *
            D2D1::Matrix3x2F::Translation( ( width - Game::Width * scale ) * 0.5f,
                ( height - Game::Height * scale ) * 0.5f ) );
        context2d_.Clear( D2D1::ColorF( 0.01f, 0.02f, 0.06f ) );
        constexpr std::array<unsigned char, 6> PlayerSprite{ 0x18, 0x18, 0x3c,
                                                            0x7e, 0xff, 0xff };
        constexpr std::array<unsigned char, 6> EnemySprite{ 0x42, 0x24, 0x7e,
                                                           0xdb, 0xff, 0x24 };
        Sprite( game_.PlayerX( ), game_.PlayerY( ), Game::PlayerWidth,
            Game::PlayerHeight, PlayerSprite,
            D2D1::ColorF( game_.Invulnerable( ) ? D2D1::ColorF::White
                : D2D1::ColorF::LimeGreen ) );
        for ( const auto& enemy : game_.Enemies( ) )
            if ( enemy.alive )
                Sprite( enemy.x, enemy.y, Game::EnemyWidth, Game::EnemyHeight, EnemySprite,
                    D2D1::ColorF( D2D1::ColorF::DeepSkyBlue ) );
        for ( const auto& shot : game_.PlayerShots( ) )
            if ( shot.alive )
                Rectangle( shot.x, shot.y, Game::ShotWidth, Game::ShotHeight,
                    D2D1::ColorF( D2D1::ColorF::Yellow ) );
        for ( const auto& shot : game_.EnemyShots( ) )
            if ( shot.alive )
                Rectangle( shot.x, shot.y, Game::ShotWidth, Game::ShotHeight,
                    D2D1::ColorF( D2D1::ColorF::OrangeRed ) );
    }
} // namespace

int APIENTRY wWinMain( HINSTANCE instance, HINSTANCE previousInstance,
    LPWSTR commandLine, int showCommand )
{
    UNREFERENCED_PARAMETER( instance );
    UNREFERENCED_PARAMETER( previousInstance );
    UNREFERENCED_PARAMETER( commandLine );
    UNREFERENCED_PARAMETER( showCommand );
    try
    {
        SetThreadDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
        auto application = std::make_shared<DXApplication>( );
        application->Start( );
        AlienWaveForm form;
        form.Initialize( );
        const auto result = application->Run( form );
        form.ShutdownGraphics( );
        application->Stop( );
        return result == -1 ? 0 : result;
    }
    catch ( const std::exception& exception )
    {
        ::MessageBoxA( nullptr, exception.what( ), "EAlienWave",
            MB_OK | MB_ICONERROR );
    }
    catch ( ... )
    {
        ::MessageBoxW( nullptr, L"An unknown error occurred.", L"EAlienWave",
            MB_OK | MB_ICONERROR );
    }
    return -1;
}
