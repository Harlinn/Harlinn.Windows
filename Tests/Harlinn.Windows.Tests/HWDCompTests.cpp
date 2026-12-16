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

#include <HWDComp.h>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_SUITE( HWDCompTests )

BOOST_AUTO_TEST_CASE( DirectCompositionApiSignatures )
{
    using namespace Harlinn::Windows::Graphics::DirectComposition;
    using DeviceFactory = Device( * )( IDXGIDevice* );
    using Device2Factory = Device2( * )( IUnknown* );
    using DesktopDeviceFactory = DesktopDevice( * )( IUnknown* );
    using Device3Factory = Device3( * )( IUnknown* );
    const DeviceFactory deviceFactory = &Device::Create;
    const Device2Factory device2Factory = &Device2::Create;
    const DesktopDeviceFactory desktopDeviceFactory = &DesktopDevice::Create;
    const Device3Factory device3Factory = &Device3::Create;
    const bool factoriesAvailable = deviceFactory && device2Factory && desktopDeviceFactory && device3Factory;
    BOOST_TEST( factoriesAvailable );

    static_assert( requires( Device& device, std::span<IDCompositionTransform*> transforms, IDCompositionTransform** result )
    {
        device.CreateTransformGroup( transforms, result );
    } );
    static_assert( requires( Device2& device, std::span<IDCompositionTransform3D*> transforms, IDCompositionTransform3D** result )
    {
        device.CreateTransform3DGroup( transforms, result );
    } );
    static_assert( requires( VirtualSurface& surface, std::span<const RECT> rectangles )
    {
        surface.Trim( rectangles );
    } );
    static_assert( requires( TableTransferEffect& effect, std::span<const float> values )
    {
        effect.SetRedTable( values );
        effect.SetGreenTable( values );
        effect.SetBlueTable( values );
        effect.SetAlphaTable( values );
    } );
}

BOOST_AUTO_TEST_SUITE_END()
