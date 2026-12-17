# EImageViewer

## Description

`EImageViewer` is a small Windows desktop image viewer that demonstrates how
to combine two parts of the Harlinn.Windows wrapper library into a single,
working Win32 application:

- **WIC imaging** (`HWImaging.h`) to decode any image format supported by the
  Windows Imaging Component (BMP, GIF, ICO, JPEG, PNG, TIFF, WEBP, WDP, and
  more).
- **Direct3D 12 rendering** (`HWGraphicsD3D12.h` / `HWDXApplication.h`) to
  upload the decoded pixels to a GPU texture and present it every frame
  through a `DXForm`-derived render loop.

The app opens a single top-level window. Use **File > Open...** (or
`Ctrl+O`) to pick an image file through the common Open dialog; the decoded
image is uploaded to a textured full-screen triangle and rendered through a
simple HLSL pixel shader (`EImageViewer.hlsl`). **View > Fit to Window** and
**View > Actual Size** toggle how the image is scaled inside the client
area, and **File > Close** releases the current image and its GPU resources.

## Developer walkthrough

This walkthrough explains how `EImageViewer` is put together.

### 1. Project layout

| File | Purpose |
|---|---|
| `EImageViewer.cpp` | Application entry point (`wWinMain`) and the `ImageViewerForm` class. |
| `EImageViewer.hlsl` | Vertex and pixel shader used to draw the decoded image as a textured triangle. |
| `EImageViewer.vcxproj` | MSBuild project; references `Harlinn.Windows.vcxproj` and copies `EImageViewer.hlsl` next to the built executable. |

### 2. Application startup

`wWinMain` follows the standard Harlinn.Windows `DXApplication` pattern:

```cpp
SetThreadDpiAwarenessContext( DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 );
auto application = std::make_shared<DXApplication>( );
application->Start( );

ImageViewerForm form;
form.Initialize( );
const auto result = application->Run( form );

application->Stop( );
```

Key points:

- `DXApplication` (declared in `HWDXApplication.h`) owns the shared
  `DXContext`, which wraps the Direct3D 12 device, command queue, swap
  chain, and descriptor heaps used by every `DXForm` in the process.
- `form.Initialize()` **must** be called before `application->Run(form)`.
  `Initialize()` invokes `DoOnInitialize()`, which is where the window's
  menu bar is built in this example. Skipping this call leaves the form
  without its menu until the underlying window handle happens to be created
  some other way.
- Any exception that escapes `wWinMain` is caught and reported with a
  message box, so startup failures (missing shader file, device creation
  failure, etc.) are visible instead of silently terminating the process.

### 3. Deriving from `DXForm`

`ImageViewerForm` derives from `DXForm` (declared in `HWDXApplication.h`),
which in turn derives from `Form` (declared in `HWForm.h`). `DXForm`
supplies the Direct3D 12 device/swap-chain lifecycle and a render-frame
callback; your subclass only needs to override a handful of hooks:

```cpp
class ImageViewerForm final : public DXForm
{
protected:
    // build UI, e.g. the menu bar
    void DoOnInitialize( ) override;
    void DoOnCreateRootSignature( DXContext*, D3D12::RootSignature& ) override;
    void DoOnCreatePipelineState( DXContext*, D3D12::PipelineState& ) override;
    void DoOnCreateDeviceObjects( DXContext* ) override;
    void DoOnInvalidateDeviceObjects( DXContext* ) override;
    void DoOnRender( ) override;
};
```

- `DoOnCreateRootSignature` and `DoOnCreatePipelineState` are called once
  the Direct3D 12 device is available. They build the root signature
  (one shader-resource-view descriptor table plus a static linear sampler)
  and the pipeline state object used to draw the image.
- `DoOnCreateDeviceObjects` / `DoOnInvalidateDeviceObjects` are called
  whenever GPU device objects need to be (re)created, for example after a
  device-lost event or a swap-chain resize. The viewer uses these to decide
  whether a pending CPU-side pixel buffer still needs to be re-uploaded to a
  freshly created texture.
- `DoOnRender` runs once per frame. It uploads a pending texture if needed,
  computes a viewport that either fits the image to the client area or
  shows it at its native size, and issues the draw call.

### 4. Loading shaders at runtime

Because the working directory at launch time is not guaranteed to be the
executable's directory, the shader path is resolved from the running
module's own path instead of being assumed:

```cpp
auto executableFilename = CurrentProcess::ExecutableFilename( );
const auto separatorPosition = executableFilename.find_last_of( L"\\/" );
executableFilename.resize( separatorPosition + 1 );
auto shaderPath = IO::Path::Combine( executableFilename, L"EImageViewer.hlsl" );
```

`CurrentProcess::ExecutableFilename()` comes from `HCCProcess.h`. The
project file copies `EImageViewer.hlsl` next to the built executable as a
custom build step, so this lookup succeeds regardless of the process's
current directory.

### 5. Decoding images with WIC (`HWImaging.h`)

Image loading happens in `LoadImage`, using an `Imaging::ImagingFactory`
created once in the form's constructor:

```cpp
auto decoder = imagingFactory_.CreateDecoderFromFilename( fileName );
auto frame = decoder.GetFrame( 0 );
auto converter = frame.Convert( GUID_WICPixelFormat32bppRGBA );
auto imageSize = converter.GetSize( );
converter.CopyPixels( stride, byteCount, pixels.data( ) );
```

Every decoded frame is converted to 32-bit RGBA so that a single Direct3D
12 texture format (`DXGI::Format::R8G8B8A8_UNORM`) can be used regardless of
the source image's native pixel format. Width, stride, and total byte count
are all validated against `UINT`/`size_t` limits before allocating the
pixel buffer, to guard against malformed or absurdly large images.

### 6. Uploading pixels to a Direct3D 12 texture

`UploadTexture` runs on the render thread the first time a new image is
ready to be displayed:

1. Create a default-heap `Tex2D` resource in the `CopyDest` state.
2. Query `GetCopyableFootprints` to size an upload-heap staging buffer.
3. Call `D3D12::UpdateSubResources` to copy the CPU pixel buffer into the
   staging buffer and record a GPU copy into the destination texture.
4. Transition the texture to `PixelShaderResource` and create a shader
   resource view at the start of the context's SRV descriptor heap.

`WaitForGpu` is called before releasing or replacing texture resources
(when loading a new image or closing the current one) to make sure the GPU
has finished using the previous texture before it is destroyed.

### 7. Building the menu bar (`HWMenu.h`)

`InitializeMenu`, called from `DoOnInitialize`, shows the standard pattern
for building a Win32 menu with Harlinn.Windows:

```cpp
auto menuBar = std::make_unique<MenuBar>( );
auto fileMenu = menuBar->AddSubMenu( L"&File" );
fileMenu->AddMenuItem( L"&Open...\tCtrl+O", [this]( MenuItem* ) { OpenImage( ); } );
closeMenuItem_ = fileMenu->AddMenuItem( L"&Close", [this]( MenuItem* ) { CloseImage( ); } );
closeMenuItem_->SetEnabled( false );
fileMenu->AddSeparator( );
fileMenu->AddMenuItem( L"E&xit", [this]( MenuItem* ) { Close( ); } );

auto viewMenu = menuBar->AddSubMenu( L"&View" );
fitMenuItem_ = viewMenu->AddMenuItem( L"&Fit to Window", [this]( MenuItem* ) { SetFitMode( true ); } );
actualSizeMenuItem_ = viewMenu->AddMenuItem( L"&Actual Size", [this]( MenuItem* ) { SetFitMode( false ); } );
fitMenuItem_->SetChecked( true );
SetMenu( std::move( menuBar ) );
```

Points worth noting:

- `MenuBar`, `AddSubMenu`, and `AddMenuItem` all come from `HWMenu.h`.
  `AddMenuItem` overloads that take a callable attach a lambda directly to
  the item's `OnClick` signal, so no separate command-ID dispatch is
  required.
- Raw pointers returned by `AddMenuItem`/`AddSubMenu` (such as
  `closeMenuItem_`, `fitMenuItem_`, and `actualSizeMenuItem_`) remain owned
  by the menu/form; they are kept around so their enabled/checked state can
  be updated later (for example, disabling **Close** until an image is
  loaded, or toggling which view mode is checked).
- `Form::SetMenu` must be called from a point in the lifecycle where the
  form's window handle will be created afterwards — in this example, from
  `DoOnInitialize`, invoked by `Initialize()` before `application->Run(form)`
  creates and shows the window.

