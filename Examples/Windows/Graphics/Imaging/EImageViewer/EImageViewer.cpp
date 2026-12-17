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

#include <HWDXApplication.h>
#include <HWFileDialog.h>
#include <HWImaging.h>
#include <HWMenu.h>

#include <HCCProcess.h>

#include <algorithm>
#include <array>
#include <limits>
#include <vector>

using namespace Harlinn;
using namespace Harlinn::Common::Core;
using namespace Harlinn::Windows;

namespace
{
    namespace D3D12 = Harlinn::Windows::Graphics::D3D12;
    namespace DXGI = Harlinn::Windows::Graphics::DXGI;
    namespace Imaging = Harlinn::Windows::Graphics::Imaging;

    /// <summary>
    /// Displays WIC-supported image files by uploading decoded pixels to a Direct3D
    /// 12 texture.
    /// </summary>
    class ImageViewerForm final : public DXForm
    {
        Imaging::ImagingFactory imagingFactory_;
        D3D12::Resource texture_;
        D3D12::Resource uploadBuffer_;
        std::vector<Byte> pixels_;
        WideString fileName_;
        UInt32 imageWidth_ = 0;
        UInt32 imageHeight_ = 0;
        bool uploadPending_ = false;
        bool fitToWindow_ = true;
        TextMenuItem* closeMenuItem_ = nullptr;
        TextMenuItem* fitMenuItem_ = nullptr;
        TextMenuItem* actualSizeMenuItem_ = nullptr;

    public:
        /// <summary>
        /// Initializes the image viewer and its WIC factory.
        /// </summary>
        ImageViewerForm( ) : imagingFactory_( Imaging::ImagingFactory::Create( ) )
        {
            SetText( L"EImageViewer" );
            SetSize( 1024, 768 );
        }

    protected:
        void DoOnInitialize( ) override
        {
            Base::DoOnInitialize( );
            InitializeMenu( );
        }

        void DoOnCreateRootSignature( DXContext* context, D3D12::RootSignature& rootSignature ) override
        {
            std::array descriptorRanges = { D3D12::DescriptorRange( D3D12::DescriptorRangeType::ShaderResourceView, 1, 0 ) };
            std::array rootParameters = { D3D12::RootParameter( descriptorRanges, D3D12::ShaderVisibility::Pixel ) };
            std::array staticSamplers = { D3D12::StaticSamplerDesc(
                0, D3D12::Filter::MinMagMIPLinear, D3D12::TextureAddressMode::Clamp,
                D3D12::TextureAddressMode::Clamp, D3D12::TextureAddressMode::Clamp,
                0.0f, 1, D3D12::ComparisonFunction::Always,
                D3D12::StaticBorderColor::TransparentBlack, 0.0f, D3D12_FLOAT32_MAX,
                D3D12::ShaderVisibility::Pixel ) };

            const D3D12::RootSignatureDesc desc(
                rootParameters, staticSamplers,
                D3D12::RootSignatureFlags::DenyHullShaderRootAccess |
                D3D12::RootSignatureFlags::DenyDomainShaderRootAccess |
                D3D12::RootSignatureFlags::DenyGeometryShaderRootAccess );
            rootSignature = context->Device( ).CreateRootSignature( 0, desc );
        }

        void DoOnCreatePipelineState( DXContext* context, D3D12::PipelineState& pipelineState ) override
        {
#if defined(_DEBUG)
            constexpr UINT CompileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
            constexpr UINT CompileFlags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
#endif
            auto executableFilename = CurrentProcess::ExecutableFilename( );
            const auto separatorPosition = executableFilename.find_last_of( L"\\/" );
            if ( separatorPosition == WideString::npos )
            {
                throw std::runtime_error( "Unable to determine the EImageViewer executable directory." );
            }
            executableFilename.resize( separatorPosition + 1 );
            auto shaderPath = IO::Path::Combine( executableFilename, L"EImageViewer.hlsl" );
            auto vertexShader = D3D12::CompileFromFile( shaderPath, "VSMain", "vs_5_0", CompileFlags );
            auto pixelShader = D3D12::CompileFromFile( shaderPath, "PSMain", "ps_5_0", CompileFlags );

            D3D12::GraphicsPipelineStateDesc desc;
            desc.pRootSignature = context->RootSignature( );
            desc.VS = vertexShader;
            desc.PS = pixelShader;
            desc.DepthStencilState.DepthEnable = FALSE;
            desc.DepthStencilState.StencilEnable = FALSE;
            desc.SampleMask = UINT_MAX;
            desc.PrimitiveTopologyType = D3D12::PrimitiveTopologyType::Triangle;
            desc.NumRenderTargets = 1;
            desc.RTVFormats[ 0 ] = context->Format( );
            desc.SampleDesc.Count = 1;
            pipelineState = context->Device( ).CreateGraphicsPipelineState( desc );
        }

        void DoOnInvalidateDeviceObjects( DXContext* context ) override
        {
            UNREFERENCED_PARAMETER( context );
            texture_.ResetPtr( );
            uploadBuffer_.ResetPtr( );
            uploadPending_ = pixels_.empty( ) == false;
        }

        void DoOnCreateDeviceObjects( DXContext* context ) override
        {
            UNREFERENCED_PARAMETER( context );
            uploadPending_ = pixels_.empty( ) == false;
        }

        void DoOnRender( ) override
        {
            auto context = Context( );
            if ( !context )
            {
                return;
            }

            if ( uploadPending_ )
            {
                UploadTexture( *context );
            }
            if ( !texture_ )
            {
                return;
            }

            auto clientRect = GetClientRect( );
            const auto clientWidth = clientRect.right - clientRect.left;
            const auto clientHeight = clientRect.bottom - clientRect.top;
            if ( clientWidth <= 0 || clientHeight <= 0 )
            {
                return;
            }

            const float availableWidth = static_cast< float >( clientWidth );
            const float availableHeight = static_cast< float >( clientHeight );
            float displayWidth = static_cast< float >( imageWidth_ );
            float displayHeight = static_cast< float >( imageHeight_ );
            if ( fitToWindow_ )
            {
                const float scale = std::min( availableWidth / displayWidth,
                    availableHeight / displayHeight );
                displayWidth *= scale;
                displayHeight *= scale;
            }

            D3D12::Viewport viewport;
            viewport.TopLeftX = ( availableWidth - displayWidth ) * 0.5f;
            viewport.TopLeftY = ( availableHeight - displayHeight ) * 0.5f;
            viewport.Width = displayWidth;
            viewport.Height = displayHeight;
            viewport.MinDepth = 0.0f;
            viewport.MaxDepth = 1.0f;

            D3D12::Rectangle scissorRect( 0, 0, clientWidth, clientHeight );
            const auto& commandList = context->CommandList( );
            commandList.RSSetViewports( viewport );
            commandList.RSSetScissorRects( scissorRect );
            commandList.SetGraphicsRootDescriptorTable( 0, context->ShaderResourceViewDescHeap( ).GetGPUDescriptorHandleForHeapStart_( ) );
            commandList.IASetPrimitiveTopology( D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST );
            commandList.DrawInstanced( 3, 1, 0, 0 );
        }

    private:
        void InitializeMenu( )
        {
            auto menuBar = std::make_unique<MenuBar>( );
            auto fileMenu = menuBar->AddSubMenu( L"&File" );
            fileMenu->AddMenuItem( L"&Open...\tCtrl+O", [ this ]( MenuItem* ) { OpenImage( ); } );
            closeMenuItem_ = fileMenu->AddMenuItem( L"&Close", [ this ]( MenuItem* ) { CloseImage( ); } );
            closeMenuItem_->SetEnabled( false );
            fileMenu->AddSeparator( );
            fileMenu->AddMenuItem( L"E&xit", [ this ]( MenuItem* ) { Close( ); } );

            auto viewMenu = menuBar->AddSubMenu( L"&View" );
            fitMenuItem_ = viewMenu->AddMenuItem( L"&Fit to Window", [ this ]( MenuItem* ) { SetFitMode( true ); } );
            actualSizeMenuItem_ = viewMenu->AddMenuItem( L"&Actual Size", [ this ]( MenuItem* ) { SetFitMode( false ); } );
            fitMenuItem_->SetChecked( true );
            SetMenu( std::move( menuBar ) );
        }

        void OpenImage( )
        {
            try
            {
                auto dialog = Harlinn::Windows::FileOpenDialog::Create( );
                constexpr COMDLG_FILTERSPEC Filters[ ] = {
                    { L"Image files", L"*.bmp;*.dib;*.gif;*.ico;*.jfif;*.jpe;*.jpeg;*.jpg;"
                                     L"*.png;*.tif;*.tiff;*.wdp;*.webp" },
                    { L"All files", L"*.*" } };
                dialog->SetTitle( L"Open image" );
                dialog->SetFileTypes( static_cast< UINT >( std::size( Filters ) ), Filters );
                dialog->SetOptions( dialog->GetOptions( ) | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_FORCEFILESYSTEM );
                if ( dialog->Show( GetHandle( ) ) )
                {
                    auto item = dialog->GetResult( );
                    LoadImage( item.GetDisplayName( SIGDN_FILESYSPATH ) );
                }
            }
            catch ( const std::exception& exception )
            {
                ShowError( exception.what( ) );
            }
        }

        void LoadImage( const WideString& fileName )
        {
            auto decoder = imagingFactory_.CreateDecoderFromFilename( fileName );
            if ( decoder.GetFrameCount( ) == 0 )
            {
                throw std::runtime_error( "The selected image does not contain a decodable frame." );
            }

            auto frame = decoder.GetFrame( 0 );
            auto converter = frame.Convert( GUID_WICPixelFormat32bppRGBA );
            auto imageSize = converter.GetSize( );
            const UInt32 width = imageSize.Width( );
            const UInt32 height = imageSize.Height( );
            if ( width == 0 || height == 0 )
            {
                throw std::runtime_error( "The selected image has invalid dimensions." );
            }

            constexpr UInt64 BytesPerPixel = 4;
            const UInt64 stride = static_cast< UInt64 >( width ) * BytesPerPixel;
            const UInt64 byteCount = stride * height;
            if ( stride > std::numeric_limits<UINT>::max( ) ||
                byteCount > std::numeric_limits<UINT>::max( ) ||
                byteCount > std::numeric_limits<size_t>::max( ) )
            {
                throw std::overflow_error( "The decoded image is too large for a WIC pixel buffer." );
            }

            std::vector<Byte> pixels( static_cast< size_t >( byteCount ) );
            converter.CopyPixels( static_cast< UINT >( stride ), static_cast< UINT >( byteCount ), pixels.data( ) );

            WaitForGpu( );
            texture_.ResetPtr( );
            uploadBuffer_.ResetPtr( );
            pixels_ = std::move( pixels );
            imageWidth_ = width;
            imageHeight_ = height;
            fileName_ = fileName;
            uploadPending_ = true;
            closeMenuItem_->SetEnabled( true );
            SetText( Format( L"EImageViewer - {} ({} x {})", fileName_, imageWidth_, imageHeight_ ) );
        }

        void UploadTexture( DXContext& context )
        {
            if ( pixels_.empty( ) || imageWidth_ == 0 || imageHeight_ == 0 )
            {
                uploadPending_ = false;
                return;
            }

            const auto& device = context.Device( );
            const auto& commandList = context.CommandList( );
            const auto textureDesc = D3D12::ResourceDesc::Tex2D( DXGI::Format::R8G8B8A8_UNORM, imageWidth_, imageHeight_, 1, 1 );

            texture_ = device.CreateCommittedResource( D3D12::HeapProperties( D3D12::HeapType::Default ), D3D12::HeapFlags::None, textureDesc, D3D12::ResourceStates::CopyDest );

            D3D12::PlacedSubresourceFootprint layout;
            UInt32 rowCount = 0;
            UInt64 rowSize = 0;
            UInt64 uploadSize = 0;
            device.GetCopyableFootprints( &textureDesc, 0, 1, 0, &layout, &rowCount, &rowSize, &uploadSize );

            uploadBuffer_ = device.CreateCommittedResource( D3D12::HeapProperties( D3D12::HeapType::Upload ), D3D12::HeapFlags::None, D3D12::ResourceDesc::Buffer( uploadSize ), D3D12::ResourceStates::GenericRead );

            const auto rowPitch = static_cast< LONG_PTR >( static_cast< UInt64 >( imageWidth_ ) * 4 );
            D3D12::SubResourceData sourceData( pixels_.data( ), rowPitch, rowPitch * imageHeight_ );
            const auto bytesUploaded = D3D12::UpdateSubResources( commandList, texture_, uploadBuffer_, 0, 1, uploadSize, &layout, &rowCount, &rowSize, &sourceData );
            if ( bytesUploaded == 0 )
            {
                throw std::runtime_error( "Failed to upload the image texture to Direct3D 12." );
            }

            commandList.ResourceBarrier( texture_, D3D12::ResourceStates::CopyDest, D3D12::ResourceStates::PixelShaderResource );
            device.CreateShaderResourceView( texture_, context.ShaderResourceViewDescHeap( ).GetCPUDescriptorHandleForHeapStart_( ) );
            uploadPending_ = false;
        }

        void CloseImage( )
        {
            WaitForGpu( );
            texture_.ResetPtr( );
            uploadBuffer_.ResetPtr( );
            pixels_.clear( );
            pixels_.shrink_to_fit( );
            fileName_.clear( );
            imageWidth_ = 0;
            imageHeight_ = 0;
            uploadPending_ = false;
            closeMenuItem_->SetEnabled( false );
            SetText( L"EImageViewer" );
        }

        void SetFitMode( bool fitToWindow )
        {
            fitToWindow_ = fitToWindow;
            fitMenuItem_->SetChecked( fitToWindow );
            actualSizeMenuItem_->SetChecked( !fitToWindow );
        }

        void WaitForGpu( ) const
        {
            auto context = Context( );
            if ( !context )
            {
                return;
            }

            const auto fenceValue = context->FenceLastSignaledValue( );
            if ( fenceValue != 0 && context->Fence( ).GetCompletedValue( ) < fenceValue )
            {
                context->Fence( ).SetEventOnCompletion( fenceValue, context->FenceEvent( ).GetHandle( ) );
                context->FenceEvent( ).Wait( );
            }
        }

        void ShowError( const char* message ) const noexcept
        {
            ::MessageBoxA( GetHandle( ), message, "EImageViewer", MB_OK | MB_ICONERROR );
        }
    };
} 

int APIENTRY wWinMain( HINSTANCE instance, HINSTANCE previousInstance, LPWSTR commandLine, int showCommand )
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

        ImageViewerForm form;
        form.Initialize( );
        const auto result = application->Run( form );

        application->Stop( );
        return result;
    }
    catch ( const std::exception& exception )
    {
        ::MessageBoxA( nullptr, exception.what( ), "EImageViewer", MB_OK | MB_ICONERROR );
    }
    catch ( ... )
    {
        ::MessageBoxW( nullptr, L"An unknown error occurred.", L"EImageViewer", MB_OK | MB_ICONERROR );
    }
    return -1;
}
