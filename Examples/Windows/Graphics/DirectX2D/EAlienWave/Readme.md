# EAlienWave

A tiny alien-defense game with an interesting graphics pipeline: **Direct2D draws the
scene, while Direct3D 12 owns the window and swap chain.** D3D11On12 is the
bridge that lets both APIs work on the same back buffers.

<img src="EAlienWave-screenshot.png" alt="EAlienWave running" width='500'/>

You can play it, but the game is deliberately simple. The interesting part is
the frame hand-off between APIs: acquire a D3D12 back buffer through D3D11On12,
draw with Direct2D, release it, then present.

## Quick start

Open `Harlinn.Windows.sln`, choose **Examples > Windows > Graphics > DirectX2D >
EAlienWave**, and build the x64 configuration.

- **Left/Right** or **A/D**: move
- **Space**: fire
- **P**: pause
- **Game > New Game**: restart

Survive long enough to clear three waves. The title bar shows score, lives,
and wave. There are no image files, shaders, or asset pipeline hiding behind
the pixels.

## The five-minute tour

Start in `EAlienWave.cpp`. The `AlienWaveForm` class owns the interop objects:

- a D3D11On12 device and D3D11 context;
- a Direct2D factory, device, and device context;
- one wrapped resource and Direct2D bitmap for each swap-chain buffer.

`EAlienWaveGame.h` is intentionally separate. `AlienWave::Game` knows about
aliens, shots, lives, and fixed-step simulation, but knows nothing about
Windows, Direct2D, or Direct3D. That separation makes the rendering experiment
easy to replace with another scene.

## What happens during startup?

`wWinMain` starts `DXApplication`, creates `AlienWaveForm`, and calls
`form.Initialize()`. The form creates its menu and then lets `DXForm` create the
Direct3D 12 context and swap chain.

The important detail is the explicit call to `DXForm::DoOnHandleCreated()` in
`AlienWaveForm::DoOnHandleCreated()`. `DXForm::Base` is the ordinary Windows
`Form`; calling `Base::DoOnHandleCreated()` here would skip the DirectX setup.

After the D3D12 back buffers exist, `DoOnCreateDeviceObjects` builds the bridge:

```cpp
device11_ = D3D11On12::CreateDevice(
    context->Device(), D3D11_CREATE_DEVICE_BGRA_SUPPORT,
    context->CommandQueue(), context11_);
on12_ = device11_.As<D3D11On12::Device2>();
auto dxgiDevice = on12_.As<DXGI::Device>();
```

Direct2D is then created from that DXGI device. The `BGRA_SUPPORT` flag matters:
it enables the format support Direct2D expects when it shares resources with
D3D11On12.

## How does a D3D12 back buffer become a Direct2D target?

The swap chain gives the example D3D12 resources. Each one is wrapped as a
D3D11 render target, exposed as a DXGI surface, and converted into a Direct2D
bitmap:

```cpp
wrapped_[i] = on12_.CreateWrappedResource(
    context->RenderTargetResources()[i],
    D3D11_RESOURCE_FLAGS{D3D11_BIND_RENDER_TARGET},
    D3D12::ResourceStates::RenderTarget,
    D3D12::ResourceStates::Present);

auto surface = wrapped_[i].As<DXGI::Surface>();
targets_[i] = context2d_.CreateBitmapFromDxgiSurface(
    surface, bitmapProperties);
```

The two resource states are the contract with D3D11On12:

- `RenderTarget`: the state expected when Direct2D begins drawing;
- `Present`: the state expected after Direct2D releases the resource.

There is one pair per back buffer because the swap chain rotates through them.
Wrapping only the first buffer would work briefly, then fail when the current
index changes.

## One frame, from left to right

The default `DXContext` prepares the frame and transitions the current buffer
from `PRESENT` to `RENDER_TARGET`. `AlienWaveForm` then takes over. Its frame
sequence is:

1. Close and execute the D3D12 command list, but do not add the final
   `RENDER_TARGET -> PRESENT` barrier yet.
2. Find the current swap-chain index.
3. Acquire that wrapped resource through D3D11On12.
4. Set its Direct2D bitmap as the target and draw between `BeginDraw()` and
   `EndDraw()`.
5. Clear the target, release the wrapped resource, and flush the D3D11 context.
6. Present the swap chain and signal the D3D12 frame fence.

The hand-off is short enough to see at a glance:

```cpp
context->CommandList().Close();
context->ExecuteCommandList();
on12_.AcquireWrappedResources(&resource, 1);
context2d_.SetTarget(targets_[index]);
context2d_.BeginDraw();
DrawGame();
context2d_.EndDraw();
context2d_.SetTarget(nullptr);
on12_.ReleaseWrappedResources(&resource, 1);
context11_.Flush();
context->Present();
context->FrameCompleted();
```

The real implementation adds resource validation and exception cleanup. Those
are not decorative: if drawing throws, the wrapped resource must still be
released and the D3D11 context flushed.

## Why Direct2D here?

Direct2D is a pleasant fit for this sample because the scene is made from
rectangles and small pixel-art patterns. `DrawGame()` applies a transform that
keeps the logical 800x600 playfield centered and scaled to the client area.
The player, aliens, and projectiles are all filled rectangles; no shader code is
needed.

For a more ambitious sample, keep the same interop frame sequence and replace
`DrawGame()` with text, vector paths, sprites, or a full Direct2D UI overlay.
The D3D12 command queue and swap chain can remain unchanged.

## Resize and shutdown: the part that prevents crashes

On resize, `DXContext::Resize()` waits for submitted GPU work, invalidates the
Direct2D objects, releases the old wrapped resources and bitmaps, recreates the
swap chain, and creates a fresh set of interop objects. The example skips
zero-sized and minimized frames, and clears held keys when focus is lost.

At shutdown, `ShutdownGraphics()` waits for the last submitted frame before
releasing the D3D11On12 and Direct2D objects. The rule is simple: never destroy
or reuse a wrapped back buffer while the GPU may still be using it.

## Tests and next experiments

`EAlienWaveGameTests.vcxproj` builds the Boost.Test suite. It covers the
graphics-independent simulation, the D3D11On12 argument-forwarding regression,
and an offscreen WARP interop test that checks rendered pixels without opening
a window.

Good next experiments:

1. Add a Direct2D text score overlay.
2. Draw a translucent pause panel.
3. Replace the pixel-art rectangles with a Direct2D sprite atlas.
4. Add a D3D12 background pass before the Direct2D scene.
5. Compare the cost of drawing the same overlay with Direct2D and a D3D12
   pipeline.
