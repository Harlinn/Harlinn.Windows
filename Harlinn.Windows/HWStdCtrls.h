#pragma once
#ifndef __HWSTDCTRLS_H__
#define __HWSTDCTRLS_H__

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

#include <HCCSignal.h>

#include <HWControl.h>
#include <HWMenu.h>
#include <HCCDateTime.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Harlinn::Windows
{
    class Range
    {
        UINT start_;
        UINT end_;
    public:
        constexpr Range( ) noexcept
            : start_( 0 ), end_( 0 )
        {
        }

        constexpr Range( UINT start, UINT end ) noexcept
            : start_( start ), end_( end )
        {
            if ( end_ < start_ )
            {
                std::swap( start_, end_ );
            }
        }

        constexpr UINT Start( ) const noexcept { return start_; }
        constexpr void SetStart( UINT value ) noexcept { start_ = value; if ( end_ < start_ ) { end_ = start_; } }
        constexpr UINT End( ) const noexcept { return end_; }
        constexpr void SetEnd( UINT value ) { end_ = value; if ( end_ < start_ ) { start_ = end_; } }

        constexpr void SetRange( UINT start, UINT end ) noexcept
        {
            start_ = start;
            end_ = end;
            if ( end_ < start_ )
            {
                std::swap( start_, end_ );
            }
        }

        constexpr UINT Length( ) const noexcept { return end_ - start_; }


    };


    enum class CheckState : int
    {
        Unchecked = 0x0000,
        Checked = 0x0001,
        Indeterminate = 0x0002
    };

    /// <summary>
    /// Specifies the palette for an ImageList
    /// </summary>
    enum class ImageListColor : int
    {
        /// <summary>
        /// Use the default behavior if none of the other flags is specified. 
        /// Typically, the default is Color4, but for older display drivers, 
        /// the default is ColorDDB.
        /// </summary>
        ColorDefault = 0x00000000,
        /// <summary>
        /// Use a 4-bit (16-color) device-independent bitmap (DIB) section as 
        /// the bitmap for the image list.
        /// </summary>
        Color4 = 0x00000004,
        /// <summary>
        /// Use an 8-bit DIB section. The colors used for the color table are 
        /// the same colors as the halftone palette.
        /// </summary>
        Color8 = 0x00000008,
        /// <summary>
        /// Use a 16-bit (32/64k-color) DIB section.
        /// </summary>
        Color16 = 0x00000010,
        /// <summary>
        /// Use a 24-bit DIB section.
        /// </summary>
        Color24 = 0x00000018,
        /// <summary>
        /// Use a 32-bit DIB section.
        /// </summary>
        Color32 = 0x00000020,
        /// <summary>
        /// Use a device-dependent bitmap.
        /// </summary>
        ColorDDB = 0x000000FE
    };

    /// <summary>
    /// Specifies the flags for an ImageList
    /// </summary>
    enum class ImageListFlags : int
    {
        /// <summary>
        /// Use a mask. The image list contains two bitmaps, one of which 
        /// is a monochrome bitmap used as a mask. If this value is not 
        /// included, the image list contains only one bitmap.
        /// </summary>
        Mask = 0x00000001,
        /// <summary>
        /// Mirror the icons contained, if the process is mirrored
        /// </summary>
        Mirror = 0x00002000,
        /// <summary>
        /// Causes the mirroring code to mirror each item when inserting a 
        /// set of images, versus the whole strip.
        /// </summary>
        PerItemMirror = 0x00008000,
        /// <summary>
        /// Imagelist should accept smaller than set images and apply 
        /// original size based on image added.
        /// </summary>
        OriginalSize = 0x00010000,
        /// <summary>
        /// Imagelist should enable use of the high quality scaler.
        /// </summary>
        HighQualityScale = 0x00020000
    };
    DEFINE_ENUM_FLAG_OPERATORS( ImageListFlags )

    /// <summary>
    /// Flags used for drawing ImageList elements
    /// </summary>
    enum class ImageListDrawFlags : int
    {
        Normal = 0x00000000,
        Transparent = 0x00000001,
        Mask = 0x00000010,
        Image = 0x00000020,
        Rop = 0x00000040,
        /// <summary>
        /// Draws the image, blending 25 percent with the 
        /// system highlight color, or the blend color specified by rgbFg. 
        /// This value has no effect if the image list does not contain a mask.
        /// </summary>
        Blend25 = 0x00000002,
        /// <summary>
        /// Draws the image, blending 50 percent with the 
        /// system highlight color, or the blend color specified by rgbFg. 
        /// This value has no effect if the image list does not contain a mask.
        /// </summary>
        Blend50 = 0x00000004,

        OverlayMask = 0x00000F00,
        PreserveAlpha = 0x00001000,
        Scale = 0x00002000,
        DpiScale = 0x00004000,
        Async = 0x00008000,
        Selected = 0x00000004,
        Focus = 0x00000002,
        Blend = 0x00000004
    };
    DEFINE_ENUM_FLAG_OPERATORS( ImageListDrawFlags )

    /// <summary>
    /// Flags for loading an ImageList
    /// </summary>
    enum class ImageListLoadFlags : int
    {
        /// <summary>
        /// Uses the color format of the display.
        /// </summary>
        DefaultColor = 0x00000000,
        /// <summary>
        /// Loads the image in black and white.
        /// </summary>
        Monochrome = 0x00000001,
        /// <summary>
        /// Loads the image from the file specified by the name parameter.
        /// </summary>
        LoadFromFile = 0x00000010,
        /// <summary>
        /// Retrieves the color value of the first pixel in the image and 
        /// replaces the corresponding entry in the color table with the default 
        /// window color (the COLOR_WINDOW display color). All pixels in the 
        /// image that use that color become the default window value color. 
        /// This value applies only to images that have a corresponding color table.
        /// </summary>
        LoadTransparent = 0x00000020,
        /// <summary>
        /// Uses the width or height specified by the system metric values 
        /// for cursors and icons if the cx parameter is set to zero. If 
        /// this value is not specified and cx is set to zero, the function 
        /// sets the size to the one specified in the resource. If the resource 
        /// contains multiple images, the function sets the size to that of 
        /// the first image.
        /// </summary>
        DefaultSize = 0x00000040,
        /// <summary>
        /// Searches the color table for the image and replaces the following 
        /// shades of gray with the corresponding three-dimensional color:
        /// <ul>
        /// <li>Dk Gray: RGB(128, 128, 128)COLOR_3DSHADOW</li>
        /// <li>Gray: RGB(192, 192, 192)COLOR_3DFACE</li>
        /// <li>Lt Gray: RGB(223, 223, 223)COLOR_3DLIGHT</li>
        /// </ul>
        /// </summary>
        LoadMap3DColors = 0x00001000,
        /// <summary>
        /// Causes the function to return a DIB section bitmap rather than a 
        /// compatible bitmap when the uType parameter specifies IMAGE_BITMAP. 
        /// LR_CREATEDIBSECTION is useful for loading a bitmap without mapping 
        /// it to the colors of the display device.
        /// </summary>
        CreateDibSection = 0x00002000,
        /// <summary>
        /// Shares the image handle if the image is loaded multiple times. 
        /// Do not use this value for images that have nontraditional sizes 
        /// that might change after loading or for images that are loaded 
        /// from a file.
        /// </summary>
        Shared = 0x00008000
    };
    DEFINE_ENUM_FLAG_OPERATORS( ImageListLoadFlags )

    // --------------------------------------------------------------------
    // ImageList
    // --------------------------------------------------------------------
    class ImageList : public Handle<ImageList, HIMAGELIST>
    {
        static HIMAGELIST CreateImageList( int elementWidth, int elementHeight, int count, int growBy, ImageListFlags flags, ImageListColor color )
        {
            int flagsValue = int( flags ) | int( color );
            HIMAGELIST result = ImageList_Create( elementWidth, elementHeight, flagsValue, count, growBy );
            if ( !result )
            {
                ThrowLastOSError( );
            }
            return result;
        }
    public:
        using Base = Handle<ImageList, HIMAGELIST>;
        ImageList( ImageList&& ) noexcept = default;
        ImageList& operator = ( ImageList&& ) noexcept = default;
        ~ImageList( ) noexcept override { Close( ); }
        constexpr ImageList( ) noexcept
        {
        }

        constexpr explicit ImageList( HIMAGELIST handle, bool closeHandle = true ) noexcept
            : Base( handle, closeHandle )
        { }

        /// <summary>
        /// Creates a new image list
        /// </summary>
        /// <param name="elementWidth">
        /// The width, in pixels, of each image
        /// </param>
        /// <param name="elementHeight">
        /// The height, in pixels, of each image
        /// </param>
        /// <param name="count">
        /// The number of images that the image list initially contains.
        /// </param>
        /// <param name="growBy">
        /// The number of images by which the image list can grow when the system needs to
        /// make room for new images. This parameter represents the number of new images
        /// that the resized image list can contain.
        /// </param>
        /// <param name="flags">
        /// A set of bit flags that specify the type of image list to create.
        /// </param>
        /// <param name="color">
        /// Specifies the color-depth of the imagelist
        /// </param>
        ImageList( int elementWidth, int elementHeight, int count, int growBy, ImageListFlags flags, ImageListColor color )
            : Base( CreateImageList( elementWidth, elementHeight, count, growBy, flags, color ), true )
        { }

        /// <summary>
        /// Destroys the image list.
        /// </summary>
        void Close( ) noexcept
        {
            const bool shouldClose = OwnsHandle( ) && IsValid( );
            const auto handle = Detach( );
            if ( shouldClose )
            {
                ImageList_Destroy( handle );
            }
        }

        /// <summary>
        /// Adds an image or images to an image list.
        /// </summary>
        /// <param name="bitmap">
        /// A handle to the bitmap that contains the image or images. The number of images
        /// is inferred from the width of the bitmap.
        /// </param>
        /// <returns>
        /// Returns the index of the first new image
        /// </returns>
        int Add( const BitmapHandle& bitmap ) const
        {
            auto result = ImageList_Add( Value( ), bitmap, nullptr );
            if ( result < 0 )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        /// <summary>
        /// Adds an image or images to an image list.
        /// </summary>
        /// <param name="bitmap">
        /// A handle to the bitmap that contains the image or images. The number of images
        /// is inferred from the width of the bitmap.
        /// </param>
        /// <param name="mask">
        /// A handle to the bitmap that contains the mask. If no mask is used with the
        /// image list, this parameter is ignored.
        /// </param>
        /// <returns>
        /// Returns the index of the first new image
        /// </returns>
        int Add( const BitmapHandle& bitmap, const BitmapHandle& mask ) const
        {
            auto result = ImageList_Add( Value( ), bitmap, mask );
            if ( result < 0 )
            {
                ThrowLastOSError( );
            }
            return result;
        }

        /// <summary>
        /// Adds an image or images to an image list, generating a mask from the specified
        /// bitmap.
        /// </summary>
        /// <param name="bitmap">
        /// A handle to the bitmap that contains one or more images. The number of images
        /// is inferred from the width of the bitmap.
        /// </param>
        /// <param name="maskColor">
        /// The color used to generate the mask. Each pixel of this color in the specified
        /// bitmap is changed to black, and the corresponding bit in the mask is set to 1.
        /// </param>
        /// <returns>
        /// Returns the index of the first new image
        /// </returns>
        int Add( const BitmapHandle& bitmap, COLORREF maskColor ) const
        {
            auto result = ImageList_AddMasked( Value( ), bitmap, maskColor );
            if ( result < 0 )
            {
                ThrowLastOSError( );
            }
            return result;
        }
        /// <summary>
        /// The source image is copied to the destination image's index. This operation
        /// results in multiple instances of a given image
        /// </summary>
        /// <param name="indexOfDestinationImage">
        /// The zero-based index of the image to be used as the destination of the copy
        /// operation.
        /// </param>
        /// <param name="indexOfSourceImage">
        /// The zero-based index of the image to be used as the source of the copy
        /// operation.
        /// </param>
        void Move( int indexOfDestinationImage, int indexOfSourceImage ) const
        {
            if ( indexOfDestinationImage != indexOfSourceImage )
            {
                if ( ImageList_Copy( Value( ), indexOfDestinationImage, Value( ), indexOfSourceImage, ILCF_MOVE ) == 0 )
                {
                    ThrowLastOSError( );
                }
            }
        }
        /// <summary>
        /// The source and destination images exchange positions within the image list.
        /// </summary>
        /// <param name="indexOfFirstImage">
        /// The zero-based index of the first image
        /// </param>
        /// <param name="indexOfSecondImage">
        /// The zero-based index of the second image
        /// </param>
        void Swap( int indexOfFirstImage, int indexOfSecondImage ) const
        {
            if ( indexOfFirstImage != indexOfSecondImage )
            {
                if ( ImageList_Copy( Value( ), indexOfFirstImage, Value( ), indexOfSecondImage, ILCF_SWAP ) == 0 )
                {
                    ThrowLastOSError( );
                }
            }
        }

        /// <summary>
        /// Creates a duplicate of an existing image list.
        /// </summary>
        /// <returns>
        /// the duplicate
        /// </returns>
        ImageList Clone( ) const
        {
            HIMAGELIST hImageList = ImageList_Duplicate( Value( ) );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, true );
            return result;
        }

        /// <summary>
        /// Begins dragging an image
        /// </summary>
        /// <param name="indexOfTrackImage">
        /// The index of the image to drag.
        /// </param>
        /// <param name="dxHotspot">
        /// The x-coordinate of the location of the drag position relative to the
        /// upper-left corner of the image.
        /// </param>
        /// <param name="dyHotspot">
        /// The y-coordinate of the location of the drag position relative to the
        /// upper-left corner of the image.
        /// </param>
        void BeginDrag( int indexOfTrackImage, int dxHotspot, int dyHotspot ) const
        {
            if ( ImageList_BeginDrag( Value( ), indexOfTrackImage, dxHotspot, dyHotspot ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Begins dragging an image
        /// </summary>
        /// <param name="indexOfTrackImage">
        /// The index of the image to drag.
        /// </param>
        /// <param name="hotspot">
        /// The x and y coordinates of the location of the drag position relative to the
        /// upper-left corner of the image.
        /// </param>
        void BeginDrag( int indexOfTrackImage, const POINT& hotspot ) const
        {
            BeginDrag( indexOfTrackImage, hotspot.x, hotspot.y );
        }
        /// <summary>
        /// Begins dragging an image
        /// </summary>
        /// <param name="indexOfTrackImage">
        /// The index of the image to drag.
        /// </param>
        /// <param name="hotspot">
        /// The x and y coordinates of the location of the drag position relative to the
        /// upper-left corner of the image.
        /// </param>
        void BeginDrag( int indexOfTrackImage, const Point& hotspot ) const
        {
            BeginDrag( indexOfTrackImage, hotspot.X(), hotspot.Y() );
        }

        /// <summary>
        /// Displays the drag image at the specified position within the window.
        /// </summary>
        /// <param name="hwndLock">
        /// A handle to the window that owns the drag image.
        /// </param>
        /// <param name="x">
        /// The x-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the window, not the client area.
        /// </param>
        /// <param name="y">
        /// The y-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the window, not the client area.
        /// </param>
        static void DragEnter( HWND hwndLock, int x, int y ) 
        {
            if ( ImageList_DragEnter( hwndLock, x, y ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Displays the drag image at the specified position within the control.
        /// </summary>
        /// <param name="control">
        /// The control that owns the drag image.
        /// </param>
        /// <param name="x">
        /// The x-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the control, not the client area.
        /// </param>
        /// <param name="y">
        /// The y-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the control, not the client area.
        /// </param>
        static void DragEnter( Control& control, int x, int y )
        {
            DragEnter( control.GetHandle( ), x, y );
        }
        /// <summary>
        /// Unlocks the specified window and hides the drag image, allowing the window to
        /// be updated.
        /// </summary>
        /// <param name="hwndLock">
        /// A handle to the window that owns the drag image
        /// </param>
        static void DragLeave( HWND hwndLock )
        {
            if ( ImageList_DragLeave( hwndLock ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Unlocks the specified control and hides the drag image, allowing the control
        /// to be updated.
        /// </summary>
        /// <param name="control">
        /// The Control that owns the drag image
        /// </param>
        static void DragLeave( Control& control )
        {
            DragLeave( control.GetHandle( ) );
        }

        /// <summary>
        /// Moves the image that is being dragged during a drag-and-drop 
        /// operation. This function is typically called in response to a 
        /// WM_MOUSEMOVE message.
        /// </summary>
        /// <param name="x">
        /// The x-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the window, not the client area.
        /// </param>
        /// <param name="y">
        /// The y-coordinate at which to display the drag image. The coordinate is
        /// relative to the upper-left corner of the window, not the client area.
        /// </param>
        static void DragMove( int x, int y )
        {
            if ( ImageList_DragMove( x, y ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Shows or hides the image being dragged.
        /// </summary>
        /// <param name="showImage">
        /// A value specifying whether to show or hide the image being dragged. Specify
        /// true to show the image or false to hide the image.
        /// </param>
        static void DragShowNolock( bool showImage )
        {
            if ( ImageList_DragShowNolock( showImage ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Ends a drag operation.
        /// </summary>
        static void EndDrag( )
        {
            ImageList_EndDrag( );
        }
        /// <summary>
        /// Retrieves the temporary image list that is used for the drag image. 
        /// The function also retrieves the current drag position and the offset 
        /// of the drag image relative to the drag position.
        /// </summary>
        /// <param name="ppt">
        /// A pointer to a POINT structure that receives the current drag position. Can be
        /// nullptr.
        /// </param>
        /// <param name="pptHotspot">
        /// A pointer to a POINT structure that receives the offset of the drag image
        /// relative to the drag position. Can be nullptr.
        /// </param>
        /// <remarks>
        /// The temporary image list is destroyed when the EndDrag function is called. 
        /// To begin a drag operation, use the ImageList::BeginDrag function.
        /// </remarks>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList GetDragImage( POINT* ppt, POINT* pptHotspot )
        {
            HIMAGELIST hImageList = ImageList_GetDragImage( ppt, pptHotspot );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, false );
            return result;
        }

        /// <summary>
        /// Retrieves the temporary image list that is used for the drag image. 
        /// The function also retrieves the current drag position and the offset 
        /// of the drag image relative to the drag position.
        /// </summary>
        /// <param name="ppt">
        /// A pointer to a Point object that receives the current drag position. Can be
        /// nullptr.
        /// </param>
        /// <param name="pptHotspot">
        /// A pointer to a Point object that receives the offset of the drag image
        /// relative to the drag position. Can be nullptr.
        /// </param>
        /// <remarks>
        /// The temporary image list is destroyed when the EndDrag function is called. 
        /// To begin a drag operation, use the ImageList::BeginDrag function.
        /// </remarks>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList GetDragImage( Point* ppt, Point* pptHotspot )
        {
            return GetDragImage( ( POINT* )ppt, ( POINT* )pptHotspot );
        }

        /// <summary>
        /// Draws an image list item in the specified device context.
        /// </summary>
        /// <param name="indexOfImage">
        /// The index of the image to draw.
        /// </param>
        /// <param name="hDC">
        /// A handle to the destination device context.
        /// </param>
        /// <param name="x">
        /// The x-coordinate at which to draw within the specified device context.
        /// </param>
        /// <param name="y">
        /// The y-coordinate at which to draw within the specified device context.
        /// </param>
        /// <param name="flags">
        /// The drawing style and, optionally, the overlay image.
        /// </param>
        void Draw( int indexOfImage, HDC hDC, int x, int y, ImageListDrawFlags flags ) const
        {
            if ( ImageList_Draw( Value( ), indexOfImage, hDC, x, y, UINT( flags ) ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Draws an image list item in the specified device context. The function uses
        /// the specified drawing style and blends the image with the specified color.
        /// </summary>
        /// <param name="indexOfImage">
        /// The index of the image to draw.
        /// </param>
        /// <param name="hDC">
        /// A handle to the destination device context.
        /// </param>
        /// <param name="x">
        /// The x-coordinate at which to draw within the specified device context.
        /// </param>
        /// <param name="y">
        /// The y-coordinate at which to draw within the specified device context.
        /// </param>
        /// <param name="dx">
        /// The width of the portion of the image to draw relative to the upper-left
        /// corner of the image. If dx and dy are zero, the function draws the entire
        /// image. The function does not ensure that the parameters are valid.
        /// </param>
        /// <param name="dy">
        /// The height of the portion of the image to draw, relative to the upper-left
        /// corner of the image. If dx and dy are zero, the function draws the entire
        /// image. The function does not ensure that the parameters are valid.
        /// </param>
        /// <param name="background">
        /// The background color of the image. This parameter can be an
        /// application-defined RGB value or one of the following values:
        /// <ul>
        /// <li>CLR_NONE: No background color. The image is drawn transparently.</li>
        /// <li>CLR_DEFAULT: The default background color. The image is drawn using the
        /// background color of the image list.</li>
        /// </ul>
        /// </param>
        /// <param name="foreground">
        /// The foreground color of the image. This parameter can be an
        /// application-defined RGB value or one of the following values:
        /// <ul>
        /// <li>CLR_NONE: No blend color. The image is blended with the color of the
        /// destination device context.</li>
        /// <li>CLR_DEFAULT: The default foreground color. The image is drawn using the
        /// system highlight color as the foreground color.</li>
        /// </ul>
        /// </param>
        /// <param name="flags">
        /// </param>
        void Draw( int indexOfImage, HDC hDC, int x, int y, int dx, int dy, COLORREF background, COLORREF foreground, ImageListDrawFlags flags ) const
        {
            if ( ImageList_DrawEx( Value( ), indexOfImage, hDC, x, y, dx, dy, background, foreground, UINT( flags ) ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Draws an image list image based on an IMAGELISTDRAWPARAMS structure.
        /// </summary>
        /// <param name="imagelistDrawOarams">
        /// A pointer to an IMAGELISTDRAWPARAMS
        /// structure that contains information about the draw operation.
        /// </param>
        static void Draw( const IMAGELISTDRAWPARAMS* imagelistDrawOarams )
        {
            if ( ImageList_DrawIndirect( const_cast<IMAGELISTDRAWPARAMS*>( imagelistDrawOarams ) ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Draws an image list image based on an IMAGELISTDRAWPARAMS structure.
        /// </summary>
        /// <param name="imagelistDrawParams">
        /// A reference to an IMAGELISTDRAWPARAMS
        /// structure that contains information about the draw operation.
        /// </param>
        static void Draw( const IMAGELISTDRAWPARAMS& imagelistDrawParams )
        {
            Draw( &imagelistDrawParams );
        }

        /// <summary>
        /// Retrieves the current background color for an image list.
        /// </summary>
        /// <returns>
        /// The return value is the background color.
        /// </returns>
        COLORREF GetBkColor( ) const
        {
            return ImageList_GetBkColor( Value( ) );
        }
        /// <summary>
        /// Retrieves the current background color for an image list.
        /// </summary>
        /// <returns>
        /// The return value is the background color.
        /// </returns>
        COLORREF BackgroundColor( ) const
        {
            return GetBkColor( );
        }

        /// <summary>
        /// Creates an icon from an image and mask in an image list.
        /// </summary>
        /// <param name="indexOfImage">
        /// An index of the image.
        /// </param>
        /// <param name="flags">
        /// A combination of flags that specify the drawing style
        /// </param>
        /// <returns>
        /// Returns the handle to the icon
        /// </returns>
        IconHandle GetIcon( int indexOfImage, ImageListDrawFlags flags = ImageListDrawFlags::Normal ) const
        {
            auto hIcon = ImageList_GetIcon( Value( ), indexOfImage, UINT( flags ) );
            if ( !hIcon )
            {
                ThrowLastOSError( );
            }
            IconHandle result( hIcon, true );
            return result;
        }

        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="x">
        /// A pointer to an integer variable that receives the width, in pixels, of each
        /// image.
        /// </param>
        /// <param name="y">
        /// A pointer to an integer variable that receives the height, in pixels, of each
        /// image.
        /// </param>
        void GetIconSize( int* x, int* y ) const
        {
            if ( ImageList_GetIconSize( Value( ), x, y ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }
        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="size">
        /// A reference to a SIZE structure that receives the width and height, in pixels,
        /// of each image.
        /// </param>
        void GetIconSize( SIZE& size ) const
        {
            GetIconSize( (Int32*)&size.cx, (Int32*)&size.cy );
        }
        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="size">
        /// A reference to a Size object that receives the width and height, in pixels, of
        /// each image.
        /// </param>
        void GetIconSize( Size& size ) const
        {
            GetIconSize( reinterpret_cast<SIZE&>( size ) );
        }

        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <returns>
        /// A Size object with the width and height, in pixels, of each image.
        /// </returns>
        Size GetIconSize( ) const
        {
            Size size;
            GetIconSize( size );
            return size;
        }

        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="x">
        /// A pointer to an integer variable that receives the width, in pixels, of each
        /// image.
        /// </param>
        /// <param name="y">
        /// A pointer to an integer variable that receives the height, in pixels, of each
        /// image.
        /// </param>
        void GetImageSize( int* x, int* y ) const
        {
            GetIconSize( x, y );
        }
        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="size">
        /// A reference to a SIZE structure that receives the width and height, in pixels,
        /// of each image.
        /// </param>
        void GetImageSize( SIZE& size ) const
        {
            GetIconSize( (Int32*)&size.cx, (Int32*)&size.cy );
        }
        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <param name="size">
        /// A reference to a Size object that receives the width and height, in pixels, of
        /// each image.
        /// </param>
        void GetImageSize( Size& size ) const
        {
            GetIconSize( reinterpret_cast<SIZE&>( size ) );
        }

        /// <summary>
        /// Retrieves the dimensions of images in an image list. All images in an image
        /// list have the same dimensions.
        /// </summary>
        /// <returns>
        /// A Size object with the width and height, in pixels, of each image.
        /// </returns>
        Size GetImageSize( ) const
        {
            return GetIconSize( );
        }

        /// <summary>
        /// Retrieves the number of images in an image list.
        /// </summary>
        /// <returns>
        /// Returns the number of images.
        /// </returns>
        int Count( ) const
        {
            return ImageList_GetImageCount( Value( ) );
        }

        /// <summary>
        /// Retrieves information about an image.
        /// </summary>
        /// <remarks>
        /// An application should not call DeleteObject to destroy the 
        /// bitmaps retrieved by GetImageInfo. The system destroys the 
        /// bitmaps when the imagelist is desroyed.
        /// </remarks>
        /// <param name="imageIndex">
        /// The index of the image.
        /// </param>
        /// <param name="imageinfo">
        /// A reference to an IMAGEINFO structure that receives information 
        /// about the image. The information in this structure can be used 
        /// to directly manipulate the bitmaps for the image.
        /// </param>
        void GetImageInfo( int imageIndex, IMAGEINFO& imageinfo ) const
        {
            if ( ImageList_GetImageInfo( Value( ), imageIndex, &imageinfo ) == FALSE )
            {
                ThrowLastOSError( );
            }
        }

        /// <summary>
        /// Retrieves information about an image.
        /// </summary>
        /// <remarks>
        /// An application should not call DeleteObject to destroy the 
        /// bitmaps retrieved by GetImageInfo. The system destroys the 
        /// bitmaps when the imagelist is desroyed.
        /// </remarks>
        /// <param name="imageIndex">
        /// The index of the image.
        /// </param>
        /// <param name="imageinfo">
        /// A pointer to an IMAGEINFO structure that receives information 
        /// about the image. The information in this structure can be used 
        /// to directly manipulate the bitmaps for the image.
        /// </param>
        void GetImageInfo( int imageIndex, IMAGEINFO* imageinfo ) const
        {
            GetImageInfo( imageIndex, *imageinfo );
        }
        
        /// <summary>
        /// Creates an image list from the specified bitmap.
        /// </summary>
        /// <param name="hInstance">
        /// A handle to the instance that contains the resource.
        /// </param>
        /// <param name="name">
        /// The address of a null-terminated string that contains the name of the image
        /// resource in the module
        /// </param>
        /// <param name="imageWidth">
        /// The width of each image. The height of each image and the initial number of
        /// images are inferred by the dimensions of the specified resource.
        /// </param>
        /// <param name="growBy">
        /// The number of images by which the image list can grow when the system needs to
        /// make room for new images. This parameter represents the number of new images
        /// that the resized image list can contain.
        /// </param>
        /// <param name="maskColor">
        /// The color used to generate a mask. Each pixel of this color in the specified
        /// bitmap, cursor, or icon is changed to black, and the corresponding bit in the
        /// mask is set to 1. If this parameter is the CLR_NONE value, no mask is
        /// generated. If this parameter is the CLR_DEFAULT value, the color of the pixel
        /// at the upper-left corner of the image is treated as the mask color.
        /// </param>
        /// <param name="flags">
        /// Flags that specify how to load the image
        /// </param>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList Load( HINSTANCE hInstance, const wchar_t* name, int imageWidth, int growBy, COLORREF maskColor, ImageListLoadFlags flags )
        {
            HIMAGELIST hImageList = ImageList_LoadImageW( hInstance, name, imageWidth, growBy, maskColor, IMAGE_BITMAP, UINT( flags ) );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, int( flags & ImageListLoadFlags::Shared ) != 0 ? false : true );
            return result;
        }
        /// <summary>
        /// Creates an image list from the specified bitmap.
        /// </summary>
        /// <param name="name">
        /// The address of a null-terminated string that names the file containing the
        /// image to load.
        /// </param>
        /// <param name="imageWidth">
        /// The width of each image. The height of each image and the initial number of
        /// images are inferred by the dimensions of the specified resource.
        /// </param>
        /// <param name="growBy">
        /// The number of images by which the image list can grow when the system needs to
        /// make room for new images. This parameter represents the number of new images
        /// that the resized image list can contain.
        /// </param>
        /// <param name="maskColor">
        /// The color used to generate a mask. Each pixel of this color in the specified
        /// bitmap, cursor, or icon is changed to black, and the corresponding bit in the
        /// mask is set to 1. If this parameter is the CLR_NONE value, no mask is
        /// generated. If this parameter is the CLR_DEFAULT value, the color of the pixel
        /// at the upper-left corner of the image is treated as the mask color.
        /// </param>
        /// <param name="flags">
        /// Flags that specify how to load the image
        /// </param>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList LoadFromFile( const wchar_t* name, int imageWidth, int growBy, COLORREF maskColor, ImageListLoadFlags flags )
        {
            flags |= ImageListLoadFlags::LoadFromFile;
            HIMAGELIST hImageList = ImageList_LoadImageW( nullptr, name, imageWidth, growBy, maskColor, IMAGE_BITMAP, UINT( flags ) );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, int( flags & ImageListLoadFlags::Shared ) != 0 ? false : true );
            return result;
        }
        /// <summary>
        /// Creates an image list from the specified bitmap.
        /// </summary>
        /// <param name="name">
        /// The address of a null-terminated string that names the file containing the
        /// image to load.
        /// </param>
        /// <param name="imageWidth">
        /// The width of each image. The height of each image and the initial number of
        /// images are inferred by the dimensions of the specified resource.
        /// </param>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList LoadFromFile( const wchar_t* name, int imageWidth )
        {
            ImageListLoadFlags flags = ImageListLoadFlags::LoadFromFile;
            HIMAGELIST hImageList = ImageList_LoadImageW( nullptr, name, imageWidth, 1, CLR_DEFAULT, IMAGE_BITMAP, UINT( flags ) );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, true );
            return result;
        }
        /// <summary>
        /// Creates a new image by combining two existing images. The function also 
        /// creates a new image list in which to store the image.
        /// </summary>
        /// <param name="himl1">
        /// A handle to the first image list.
        /// </param>
        /// <param name="i1">
        /// The index of the first existing image.
        /// </param>
        /// <param name="himl2">
        /// A handle to the second image list.
        /// </param>
        /// <param name="i2">
        /// The index of the second existing image.
        /// </param>
        /// <param name="dx">
        /// The x-offset of the second image relative to the first image.
        /// </param>
        /// <param name="dy">
        /// The y-offset of the second image relative to the first image.
        /// </param>
        /// <returns>
        /// Returns the handle to the new image list
        /// </returns>
        static ImageList Merge( HIMAGELIST himl1, int i1, HIMAGELIST himl2, int i2, int dx, int dy )
        {
            HIMAGELIST hImageList = ImageList_Merge( himl1, i1, himl2, i2, dx, dy );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, true );
            return result;
        }
        /// <summary>
        /// Creates a new image by combining two existing images. The function also 
        /// creates a new image list in which to store the image.
        /// </summary>
        /// <param name="i1">
        /// The index of the first existing image.
        /// </param>
        /// <param name="himl2">
        /// A handle to the second image list.
        /// </param>
        /// <param name="i2">
        /// The index of the second existing image.
        /// </param>
        /// <param name="dx">
        /// The x-offset of the second image relative to the first image.
        /// </param>
        /// <param name="dy">
        /// The y-offset of the second image relative to the first image.
        /// </param>
        /// <returns>
        /// Returns the handle to the new image list
        /// </returns>
        ImageList Merge( int i1, HIMAGELIST himl2, int i2, int dx, int dy ) const
        {
            return Merge( Value( ), i1, himl2, i2, dx, dy );
        }

        /// <summary>
        /// Reads an image list from a stream.
        /// </summary>
        /// <param name="stream">
        /// A pointer to the stream
        /// </param>
        /// <returns>
        /// Returns the handle to the image list
        /// </returns>
        static ImageList Read( LPSTREAM stream )
        {
            HIMAGELIST hImageList = ImageList_Read( stream );
            if ( !hImageList )
            {
                ThrowLastOSError( );
            }
            ImageList result( hImageList, true );
            return result;
        }

        /// <summary>
        /// Removes an image from the image list.
        /// </summary>
        /// <param name="index">
        /// The index of the image to remove. If this parameter is -1, the function
        /// removes all images.
        /// </param>
        /// <returns>
        /// Returns true if successful, or false if not.
        /// </returns>
        bool Remove( int index ) const
        {
            return ImageList_Remove( Value( ), index ) != 0;
        }


        /// <summary>
        /// Replaces an image in the image list with a new image.
        /// </summary>
        /// <param name="index">
        /// The index of the image to replace
        /// </param>
        /// <param name="image">
        /// The handle to the bitmap that contains the new image.
        /// </param>
        /// <param name="mask">
        /// The handle to the bitmap that contains the mask. If no mask is used with the
        /// image list, this parameter is ignored.
        /// </param>
        /// <returns>
        /// Returns true if successful, or false otherwise
        /// </returns>
        bool Replace( int index, HBITMAP image, HBITMAP mask ) const
        {
            return ImageList_Replace( Value( ), index, image, mask ) != 0;
        }


        /// <summary>
        /// Replaces an image with an icon or cursor.
        /// </summary>
        /// <param name="index">
        /// The index of the image to replace. If index is -1, the function appends the
        /// image to the end of the list.
        /// </param>
        /// <param name="icon">
        /// The handle to the icon or cursor that contains the bitmap and mask for the new
        /// image.
        /// </param>
        /// <returns>
        /// Returns the index of the image if successful, or -1 if not.
        /// </returns>
        int Replace( int index, HICON icon ) const
        {
            return ImageList_ReplaceIcon( Value( ), index, icon );
        }

        /// <summary>
        /// Sets the background color for an image list. This function only works 
        /// if you add an icon or use Add with a black and white bitmap. Without a mask, 
        /// the entire image is drawn; hence the background color is not visible.
        /// </summary>
        /// <param name="newBackgroundColor">
        /// The background color to set. This parameter can be the value returned from
        /// ColorRef::None( ),
        /// CLR_NONE, value; in which case, images are drawn transparently using the mask.
        /// </param>
        /// <returns>
        /// Returns the previous background color if successful, or CLR_NONE otherwise.
        /// </returns>
        ColorRef SetBkColor( const ColorRef& newBackgroundColor ) const
        {
            return ImageList_SetBkColor( Value( ), newBackgroundColor );
        }

        /*
        int SetColorTable( int start, int len, RGBQUAD* prgb )
        {
            return ImageList_SetColorTable( Value( ), start, len, prgb );
        }
        */


    };

    // --------------------------------------------------------------------
    // ButtonBase
    // --------------------------------------------------------------------
    class ButtonBase : public Control
    {
        bool autoEllipsis_;
    public:
        using Base=Control;

        HW_EXPORT ButtonBase( );
    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    public:


        HW_EXPORT bool AutoEllipsis( ) const;
        HW_EXPORT ButtonBase& SetAutoEllipsis( bool theValue );

        /// <summary>
        /// Performs a click when the button and its ancestors are enabled and visible.
        /// </summary>
        /// <returns>
        /// This button.
        /// </returns>
        HW_EXPORT ButtonBase& Click( );
        HW_EXPORT const ButtonBase& GetTextMargin( RECT& margin ) const;
        HW_EXPORT RECT GetTextMargin( ) const;
        HW_EXPORT ButtonBase& SetTextMargin( const RECT& margin );

        HW_EXPORT const ButtonBase& GetIdealSize( SIZE& preferredSize ) const;
        HW_EXPORT SIZE GetIdealSize( ) const;

        Harlinn::Common::Core::Signal<void( Control* sender )> OnClick;

    protected:
        HW_EXPORT virtual void DoOnSetEnabled( bool theValue );

        HW_EXPORT virtual void DoOnClick( );
        HW_EXPORT virtual void DoOnCommand( Message& message );


    };

    // --------------------------------------------------------------------
    // PushButtonBase
    // --------------------------------------------------------------------
    class PushButtonBase : public ButtonBase
    {
        bool isDefault_;
    public:
        using Base=ButtonBase;

        HW_EXPORT PushButtonBase( );

        HW_EXPORT bool IsDefault( ) const;
        HW_EXPORT PushButtonBase& SetDefault( bool theValue );

        Harlinn::Common::Core::Signal<void( Control* sender, bool theValue )> OnDefaultChanged;
    protected:
        HW_EXPORT virtual void DoOnSetDefault( bool theValue );
        HW_EXPORT virtual void DoOnDefaultChanged( bool theValue );

    };


    // --------------------------------------------------------------------
    // Button
    // --------------------------------------------------------------------
    class Button : public PushButtonBase
    {
    public:
        using Base=PushButtonBase;
        HW_EXPORT Button( );
        HW_EXPORT virtual DWORD GetStyle( ) const;
    protected:
        HW_EXPORT virtual void DoOnSetDefault( bool theValue );
    };


    // --------------------------------------------------------------------
    // DropDownButton
    // --------------------------------------------------------------------
    class DropDownButton : public PushButtonBase
    {
        std::unique_ptr<PopupMenu> popupMenu_;
    public:
        using Base=PushButtonBase;
        HW_EXPORT DropDownButton( );
        HW_EXPORT virtual DWORD GetStyle( ) const;

        HW_EXPORT PopupMenu* Menu( ) const;
    protected:
        HW_EXPORT virtual void DoOnInitialize( );
        HW_EXPORT virtual void DoOnSetDefault( bool theValue );

        HW_EXPORT virtual void DoOnNotify( Message& message );
    };

    // --------------------------------------------------------------------
    // CommandButton
    // --------------------------------------------------------------------
    class CommandButton : public PushButtonBase
    {
    public:
        using Base=PushButtonBase;
        HW_EXPORT CommandButton( );
        HW_EXPORT virtual DWORD GetStyle( ) const;
    protected:
        HW_EXPORT virtual void DoOnSetDefault( bool theValue );
    };


    // --------------------------------------------------------------------
    // StateButton
    // --------------------------------------------------------------------
    class StateButton : public ButtonBase
    {
        CheckState checkState_;
        bool allowGrayed_;
    public:
        using Base=ButtonBase;
        HW_EXPORT StateButton( );

        /// <summary>
        /// Sets the check state of this button.
        /// </summary>
        /// <param name="theCheckState">
        /// The check state to apply.
        /// </param>
        /// <returns>
        /// This button.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The check state is invalid or unsupported by the button.
        /// </exception>
        HW_EXPORT virtual StateButton& SetCheckState( Windows::CheckState theCheckState );
        HW_EXPORT Windows::CheckState CheckState( ) const;

        HW_EXPORT bool AllowGrayed( ) const;
        HW_EXPORT StateButton& SetAllowGrayed( bool theValue = true );

        HW_EXPORT bool Checked( ) const;
        HW_EXPORT StateButton& SetChecked( bool theValue );
        HW_EXPORT StateButton& Toggle( );

        HW_EXPORT virtual void HandleMessage( Message& message );
        Harlinn::Common::Core::Signal<void( Control* sender, Windows::CheckState theCheckState )> OnCheckStateChanged;
    protected:
        HW_EXPORT virtual void DoOnHandleCreated( );
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT virtual void DoOnCheckStateChanged( Windows::CheckState theCheckState );
        HW_EXPORT virtual void DoOnClick( );
    };

    // --------------------------------------------------------------------
    // CheckBox
    // --------------------------------------------------------------------
    class CheckBox : public StateButton
    {

    public:
        using Base=StateButton;
        HW_EXPORT CheckBox( );
    protected:
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };

    // --------------------------------------------------------------------
    // RadioButton
    // --------------------------------------------------------------------
    class RadioButton : public StateButton
    {
    public:
        using Base=StateButton;
        HW_EXPORT RadioButton( );

        /// <summary>
        /// Sets the radio button state and clears checked siblings in its parent.
        /// </summary>
        /// <param name="theCheckState">
        /// Checked or unchecked; indeterminate is not supported.
        /// </param>
        /// <returns>
        /// This radio button.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The requested state is not checked or unchecked.
        /// </exception>
        HW_EXPORT RadioButton& SetCheckState( Windows::CheckState theCheckState ) override;
    protected:
        HW_EXPORT virtual DWORD GetStyle( ) const;
        HW_EXPORT void DoOnClick( ) override;
    };


    /// <summary>
    /// A native date and time picker with a single selected value.
    /// </summary>
    /// <remarks>
    /// Values have millisecond precision and are preserved across managed handle
    /// recreation. The optional unchecked state of a native picker is not supported.
    /// </remarks>
    class DateTimePicker : public Control
    {
        Harlinn::Common::Core::DateTime value_;
        Harlinn::Common::Core::DateTime notifiedValue_;
        bool restoringValue_ = false;
        HW_EXPORT void CaptureValue( );
        HW_EXPORT void NotifyValueChanged( );
    public:
        using Base=Control;

        /// <summary>
        /// Constructs a picker initialized to the current local date and time.
        /// </summary>
        HW_EXPORT DateTimePicker( );

        /// <summary>
        /// Gets the selected local date and time.
        /// </summary>
        /// <returns>
        /// The selected value, with millisecond precision.
        /// </returns>
        HW_EXPORT Harlinn::Common::Core::DateTime Value( ) const;

        /// <summary>
        /// Sets the selected local date and time.
        /// </summary>
        /// <param name="value">
        /// A millisecond-aligned value between 1753-01-01 and the end of 9998-12-31.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The value is outside the supported native range.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The value has sub-millisecond precision.
        /// </exception>
        HW_EXPORT void SetValue( Harlinn::Common::Core::DateTime value );

        /// <summary>
        /// Occurs after the selected value changes through the API or a native
        /// notification.
        /// </summary>
        Harlinn::Common::Core::Signal<void( DateTimePicker* sender )> OnValueChanged;
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
    };


    /// <summary>
    /// A container for grouping and laying out child controls.
    /// </summary>
    /// <remarks>
    /// Children use the inherited docking and anchoring layout. The panel is not itself
    /// a tab stop; keyboard navigation can enter its child controls.
    /// </remarks>
    class Panel : public Control
    {
        LayoutInsets padding_;
    public:
        using Base = Control;

        /// <summary>
        /// Constructs an empty panel.
        /// </summary>
        HW_EXPORT Panel( );

        /// <summary>
        /// Gets the inner padding used by flow and table layouts.
        /// </summary>
        /// <returns>
        /// The nonnegative padding in pixels.
        /// </returns>
        const LayoutInsets& Padding( ) const noexcept { return padding_; }

        /// <summary>
        /// Sets the inner padding used by flow and table layouts.
        /// </summary>
        /// <param name="value">
        /// Nonnegative pixel values for each side.
        /// </param>
        /// <remarks>
        /// The default panel docking and anchoring layout does not use this property.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// An inset is negative.
        /// </exception>
        HW_EXPORT void SetPadding( const LayoutInsets& value );
    protected:
        HW_EXPORT RECT PaddedClientBounds( const RECT& clientBounds ) const noexcept;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT DWORD GetStyleEx( ) const override;
        HW_EXPORT void DoOnEraseBackground( Message& message ) override;
    };

    /// <summary>
    /// A draggable separator that resizes an adjacent edge-docked sibling.
    /// </summary>
    /// <remarks>
    /// Dock the splitter and its target to the same edge, with the target laid out first.
    /// The target is found from current bounds and must touch the splitter. Dragging
    /// resizes it immediately. Parent layouts that do not honor docking are unsupported.
    /// The splitter does not own its target and is not a keyboard tab stop.
    /// </remarks>
    class Splitter : public Panel
    {
        int minSize_ = 25;
        int minExtra_ = 25;
        int dragOffset_ = 0;
        HWND dragTarget_ = nullptr;
        HWND dragParent_ = nullptr;
        DockStyle dragDock_ = DockStyle::None;
        bool dragging_ = false;
        HW_EXPORT Control* FindTarget( ) const;
        HW_EXPORT void EndDrag( );
    protected:
        HW_EXPORT DWORD GetStyleEx( ) const override;
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnMouseLeftButtonDown( Message& message ) override;
        HW_EXPORT void DoOnMouseLeftButtonUp( Message& message ) override;
        HW_EXPORT void DoOnMouseMove( Message& message ) override;
        HW_EXPORT void DoOnCancelMode( Message& message ) override;
        HW_EXPORT void DoOnSetCursor( Message& message ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs a left-docked splitter three pixels wide.
        /// </summary>
        HW_EXPORT Splitter( );

        /// <summary>
        /// Releases any mouse capture held by the splitter.
        /// </summary>
        HW_EXPORT ~Splitter( ) override;

        /// <summary>
        /// Gets the minimum target size used when dragging.
        /// </summary>
        /// <returns>
        /// The minimum size in pixels.
        /// </returns>
        int MinSize( ) const noexcept { return minSize_; }

        /// <summary>
        /// Sets the minimum target size used when dragging.
        /// </summary>
        /// <param name="value">
        /// A nonnegative number of pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The value is negative.
        /// </exception>
        HW_EXPORT void SetMinSize( int value );

        /// <summary>
        /// Gets the minimum space left beyond the splitter while dragging.
        /// </summary>
        /// <returns>
        /// The minimum space in pixels.
        /// </returns>
        int MinExtra( ) const noexcept { return minExtra_; }

        /// <summary>
        /// Sets the minimum space left beyond the splitter while dragging.
        /// </summary>
        /// <param name="value">
        /// A nonnegative number of pixels.
        /// </param>
        /// <remarks>
        /// Space is measured to the parent client edge, not to other docked siblings.
        /// If both minimums cannot fit, the target minimum takes priority.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The value is negative.
        /// </exception>
        HW_EXPORT void SetMinExtra( int value );
    };

    /// <summary>
    /// Specifies the orientation of a split container's divider.
    /// </summary>
    enum class SplitOrientation
    {
        /// <summary>
        /// Places the panels side by side, separated by a vertical divider.
        /// </summary>
        Vertical,
        /// <summary>
        /// Places the panels above and below a horizontal divider.
        /// </summary>
        Horizontal
    };

    /// <summary>
    /// Hosts two panels separated by a movable divider.
    /// </summary>
    /// <remarks>
    /// The panels are owned by the container; do not delete, hide, or reparent them.
    /// Add content to the panels rather than directly to the split container. The
    /// requested distance is retained when the container is too small to display it.
    /// Minimum sizes are clipped when necessary, giving the first panel priority. Panel
    /// padding is ignored. When unlocked, the divider is a tab stop and moves with the
    /// arrow keys on its axis. Collapsing either panel hides it and the divider while
    /// the other panel fills the client. If a collapse update fails, its requested
    /// state is retained; retry the setter to finish. Subclassing an existing native
    /// window is not supported.
    /// </remarks>
    class SplitContainer : public Panel
    {
        class Divider : public Panel
        {
            SplitContainer& owner_;
        protected:
            DWORD GetStyleEx( ) const override;
            void HandleMessage( Message& message ) override;
        public:
            explicit Divider( SplitContainer& owner );
        };
        Panel firstPanel_;
        Panel secondPanel_;
        Divider divider_;
        SplitOrientation orientation_ = SplitOrientation::Vertical;
        int distance_ = 50;
        int splitterWidth_ = 4;
        int firstMinimum_ = 0;
        int secondMinimum_ = 0;
        int effectiveDistance_ = 0;
        int effectiveWidth_ = 0;
        int dragOffset_ = 0;
        int splitterIncrement_ = 1;
        bool dragging_ = false;
        bool fixed_ = false;
        bool firstCollapsed_ = false;
        bool secondCollapsed_ = false;
        bool changingCollapse_ = false;
        bool collapseUpdatePending_ = false;
        bool destroying_ = false;
        HW_EXPORT void SetPanelCollapsed( bool first, bool value );
        HW_EXPORT void EndDrag( );
        HW_EXPORT int ClampSplitterPosition( long long value, HWND handle ) const;
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnMouseLeftButtonDown( Message& message ) override;
        HW_EXPORT void DoOnMouseLeftButtonUp( Message& message ) override;
        HW_EXPORT void DoOnMouseMove( Message& message ) override;
        HW_EXPORT void DoOnCancelMode( Message& message ) override;
        HW_EXPORT void DoOnSetCursor( Message& message ) override;
        HW_EXPORT void DoOnKeyDown( Message& message ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs a split container with a vertical divider.
        /// </summary>
        HW_EXPORT SplitContainer( );

        /// <summary>
        /// Destroys the container and its owned panels.
        /// </summary>
        HW_EXPORT ~SplitContainer( ) override;

        /// <summary>
        /// Gets the first owned panel.
        /// </summary>
        /// <returns>
        /// The left or top panel.
        /// </returns>
        Panel& Panel1( ) noexcept { return firstPanel_; }

        /// <summary>
        /// Gets the first owned panel without modifying it.
        /// </summary>
        /// <returns>
        /// The left or top panel.
        /// </returns>
        const Panel& Panel1( ) const noexcept { return firstPanel_; }

        /// <summary>
        /// Gets the second owned panel.
        /// </summary>
        /// <returns>
        /// The right or bottom panel.
        /// </returns>
        Panel& Panel2( ) noexcept { return secondPanel_; }

        /// <summary>
        /// Gets the second owned panel without modifying it.
        /// </summary>
        /// <returns>
        /// The right or bottom panel.
        /// </returns>
        const Panel& Panel2( ) const noexcept { return secondPanel_; }

        /// <summary>
        /// Gets whether the first panel is collapsed.
        /// </summary>
        /// <returns>
        /// True when the first panel is collapsed.
        /// </returns>
        bool Panel1Collapsed( ) const noexcept { return firstCollapsed_; }

        /// <summary>
        /// Collapses or restores the first panel.
        /// </summary>
        /// <param name="value">
        /// True to collapse the panel.
        /// </param>
        /// <exception cref="std::logic_error">
        /// Both panels cannot be collapsed, or a collapse change is already in progress.
        /// </exception>
        HW_EXPORT void SetPanel1Collapsed( bool value );

        /// <summary>
        /// Gets whether the second panel is collapsed.
        /// </summary>
        /// <returns>
        /// True when the second panel is collapsed.
        /// </returns>
        bool Panel2Collapsed( ) const noexcept { return secondCollapsed_; }

        /// <summary>
        /// Collapses or restores the second panel.
        /// </summary>
        /// <param name="value">
        /// True to collapse the panel.
        /// </param>
        /// <exception cref="std::logic_error">
        /// Both panels cannot be collapsed, or a collapse change is already in progress.
        /// </exception>
        HW_EXPORT void SetPanel2Collapsed( bool value );

        /// <summary>
        /// Gets the divider orientation.
        /// </summary>
        /// <returns>
        /// The orientation.
        /// </returns>
        SplitOrientation Orientation( ) const noexcept { return orientation_; }

        /// <summary>
        /// Changes the divider orientation.
        /// </summary>
        /// <param name="value">
        /// A defined divider orientation.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The orientation is invalid.
        /// </exception>
        HW_EXPORT void SetOrientation( SplitOrientation value );

        /// <summary>
        /// Gets the requested distance from the leading edge to the divider.
        /// </summary>
        /// <returns>
        /// The requested distance in pixels.
        /// </returns>
        int SplitterDistance( ) const noexcept { return distance_; }

        /// <summary>
        /// Sets the requested distance from the leading edge to the divider.
        /// </summary>
        /// <param name="value">
        /// A nonnegative distance in pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The distance is negative.
        /// </exception>
        HW_EXPORT void SetSplitterDistance( int value );

        /// <summary>
        /// Gets the divider's current bounds in client coordinates.
        /// </summary>
        /// <returns>
        /// The laid-out divider rectangle, or an empty rectangle before handle creation
        /// or while a panel is collapsed.
        /// </returns>
        /// <remarks>
        /// While layout is suspended, the rectangle reflects the last completed layout.
        /// Its position can differ from SplitterDistance when panel sizes are
        /// constrained.
        /// </remarks>
        HW_EXPORT RECT SplitterRectangle( ) const noexcept;

        /// <summary>
        /// Gets the requested divider thickness.
        /// </summary>
        /// <returns>
        /// The thickness in pixels.
        /// </returns>
        int SplitterWidth( ) const noexcept { return splitterWidth_; }

        /// <summary>
        /// Sets the requested divider thickness.
        /// </summary>
        /// <param name="value">
        /// A positive thickness in pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The thickness is not positive.
        /// </exception>
        HW_EXPORT void SetSplitterWidth( int value );

        /// <summary>
        /// Gets whether user interaction can move the divider.
        /// </summary>
        /// <returns>
        /// True when the divider is fixed.
        /// </returns>
        bool IsSplitterFixed( ) const noexcept { return fixed_; }

        /// <summary>
        /// Enables or disables moving the divider by mouse or keyboard.
        /// </summary>
        /// <param name="value">
        /// True to prevent user-initiated movement.
        /// </param>
        /// <remarks>
        /// Programmatic changes remain available. Locking ends an active drag.
        /// </remarks>
        HW_EXPORT void SetIsSplitterFixed( bool value );

        /// <summary>
        /// Gets the keyboard movement increment.
        /// </summary>
        /// <returns>
        /// The increment in pixels.
        /// </returns>
        int SplitterIncrement( ) const noexcept { return splitterIncrement_; }

        /// <summary>
        /// Sets the keyboard movement increment.
        /// </summary>
        /// <param name="value">
        /// A positive increment in pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The increment is not positive.
        /// </exception>
        HW_EXPORT void SetSplitterIncrement( int value );

        /// <summary>
        /// Gets the first panel's minimum size along the split axis.
        /// </summary>
        /// <returns>
        /// The minimum size in pixels.
        /// </returns>
        int Panel1MinSize( ) const noexcept { return firstMinimum_; }

        /// <summary>
        /// Sets the first panel's minimum size along the split axis.
        /// </summary>
        /// <param name="value">
        /// A nonnegative minimum in pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The minimum is negative.
        /// </exception>
        HW_EXPORT void SetPanel1MinSize( int value );

        /// <summary>
        /// Gets the second panel's minimum size along the split axis.
        /// </summary>
        /// <returns>
        /// The minimum size in pixels.
        /// </returns>
        int Panel2MinSize( ) const noexcept { return secondMinimum_; }

        /// <summary>
        /// Sets the second panel's minimum size along the split axis.
        /// </summary>
        /// <param name="value">
        /// A nonnegative minimum in pixels.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The minimum is negative.
        /// </exception>
        HW_EXPORT void SetPanel2MinSize( int value );
    };

    /// <summary>
    /// Specifies the direction in which a flow layout arranges children.
    /// </summary>
    enum class FlowDirection
    {
        /// <summary>
        /// Arranges each row from left to right.
        /// </summary>
        LeftToRight,
        /// <summary>
        /// Arranges each row from right to left.
        /// </summary>
        RightToLeft,
        /// <summary>
        /// Arranges each column from top to bottom.
        /// </summary>
        TopDown,
        /// <summary>
        /// Arranges each column from bottom to top.
        /// </summary>
        BottomUp
    };

    /// <summary>
    /// Arranges child controls sequentially in rows or columns.
    /// </summary>
    /// <remarks>
    /// Children are non-owning and retain their sizes. Locally hidden children are
    /// excluded. The flow layout uses panel padding and each child's margin. Child
    /// docking and anchoring are not applied. Wrapping starts another row or column
    /// when the next child does not fit. Oversized children occupy a row or column by
    /// themselves.
    /// </remarks>
    class FlowLayoutPanel : public Panel
    {
        FlowDirection direction_ = FlowDirection::LeftToRight;
        bool wrapContents_ = true;
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs a left-to-right flow panel with wrapping enabled.
        /// </summary>
        HW_EXPORT FlowLayoutPanel( );

        /// <summary>
        /// Gets the direction in which children are arranged.
        /// </summary>
        /// <returns>
        /// The flow direction.
        /// </returns>
        FlowDirection Direction( ) const noexcept { return direction_; }

        /// <summary>
        /// Sets the direction in which children are arranged.
        /// </summary>
        /// <param name="direction">
        /// One of the defined flow directions.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The direction is not defined.
        /// </exception>
        HW_EXPORT void SetDirection( FlowDirection direction );

        /// <summary>
        /// Gets whether children wrap to another row or column.
        /// </summary>
        /// <returns>
        /// True when wrapping is enabled.
        /// </returns>
        bool WrapContents( ) const noexcept { return wrapContents_; }

        /// <summary>
        /// Enables or disables wrapping to another row or column.
        /// </summary>
        /// <param name="value">
        /// True to enable wrapping.
        /// </param>
        HW_EXPORT void SetWrapContents( bool value );
    };

    /// <summary>
    /// Specifies how a table row or column is sized.
    /// </summary>
    enum class TableSizeMode
    {
        /// <summary>
        /// Reserves a fixed number of pixels.
        /// </summary>
        Absolute,
        /// <summary>
        /// Shares remaining space according to a positive integer weight.
        /// </summary>
        Weighted
    };

    /// <summary>
    /// Describes a table track's sizing mode and value.
    /// </summary>
    struct TableTrackSize
    {
        /// <summary>
        /// The fixed or weighted sizing mode.
        /// </summary>
        TableSizeMode mode = TableSizeMode::Weighted;
        /// <summary>
        /// The pixel count or positive weight.
        /// </summary>
        int value = 1;
    };

    /// <summary>
    /// Arranges child controls in a grid of rows and columns.
    /// </summary>
    /// <remarks>
    /// Locally visible children fill cells in collection order, from left to right and
    /// then top to bottom. Additional rows use the default weight of one. Fixed tracks
    /// are allocated first and clipped in order if they exceed the available space.
    /// Remaining pixels are shared by weighted tracks; rounding pixels go to the first
    /// weighted tracks. If every track is fixed, unused space remains at the end of the
    /// grid. Panel padding reduces the grid area; child margins reduce the assigned cell
    /// bounds. Children are non-owning; native size constraints may prevent an exact
    /// cell fit. Docking, anchoring, spans, and automatic sizing are not applied.
    /// </remarks>
    class TableLayoutPanel : public Panel
    {
        struct TrackStyle
        {
            int index;
            TableSizeMode mode;
            int value;
        };
        int columnCount_ = 1;
        int rowCount_ = 1;
        std::vector<TrackStyle> columnStyles_;
        std::vector<TrackStyle> rowStyles_;

        HW_EXPORT void SetTrackStyle( std::vector<TrackStyle>& styles, int count, int index, TableSizeMode mode, int value );
        HW_EXPORT static TableTrackSize GetTrackStyle( const std::vector<TrackStyle>& styles, int count, int index );
        HW_EXPORT static std::vector<int> CalculateBoundaries( size_t extent, size_t count, size_t needed, const std::vector<TrackStyle>& styles );
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs a table with one column and at least one row.
        /// </summary>
        HW_EXPORT TableLayoutPanel( );

        /// <summary>
        /// Gets the number of columns.
        /// </summary>
        /// <returns>
        /// The positive column count.
        /// </returns>
        int ColumnCount( ) const noexcept { return columnCount_; }

        /// <summary>
        /// Sets the number of columns and rearranges the children.
        /// </summary>
        /// <param name="value">
        /// The positive number of columns.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The count is not positive.
        /// </exception>
        HW_EXPORT void SetColumnCount( int value );

        /// <summary>
        /// Gets the minimum number of rows.
        /// </summary>
        /// <returns>
        /// The positive minimum row count.
        /// </returns>
        int RowCount( ) const noexcept { return rowCount_; }

        /// <summary>
        /// Sets the minimum number of rows and rearranges the children.
        /// </summary>
        /// <param name="value">
        /// The positive minimum number of rows.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The count is not positive.
        /// </exception>
        HW_EXPORT void SetRowCount( int value );

        /// <summary>
        /// Gets the sizing mode and value of a column.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <returns>
        /// The configured style, or weight one for an unconfigured column.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is outside the configured columns.
        /// </exception>
        HW_EXPORT TableTrackSize ColumnStyle( int index ) const;

        /// <summary>
        /// Configures one column's size.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <param name="mode">
        /// Fixed pixels or a share of the remaining width.
        /// </param>
        /// <param name="value">
        /// A nonnegative pixel count or a positive weight, respectively.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is outside the configured columns.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The mode or value is invalid.
        /// </exception>
        /// <remarks>
        /// Reducing the column count discards styles for removed columns.
        /// </remarks>
        HW_EXPORT void SetColumnStyle( int index, TableSizeMode mode, int value );

        /// <summary>
        /// Gets the sizing mode and value of a configured minimum row.
        /// </summary>
        /// <param name="index">
        /// The zero-based row index within the configured minimum row count.
        /// </param>
        /// <returns>
        /// The configured style, or weight one for an unconfigured row.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is outside the configured minimum rows.
        /// </exception>
        HW_EXPORT TableTrackSize RowStyle( int index ) const;

        /// <summary>
        /// Configures one of the minimum rows.
        /// </summary>
        /// <param name="index">
        /// The zero-based row index within the configured minimum row count.
        /// </param>
        /// <param name="mode">
        /// Fixed pixels or a share of the remaining height.
        /// </param>
        /// <param name="value">
        /// A nonnegative pixel count or a positive weight, respectively.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is outside the configured minimum rows.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The mode or value is invalid.
        /// </exception>
        /// <remarks>
        /// Reducing the row count discards styles for removed rows.
        /// </remarks>
        HW_EXPORT void SetRowStyle( int index, TableSizeMode mode, int value );
    };

    /// <summary>
    /// A tab control that owns a collection of panel pages.
    /// </summary>
    /// <remarks>
    /// Page references remain valid until their page is removed or this control is
    /// destroyed. Do not delete, reparent, or directly change the visibility of the
    /// owned pages. Manage tab captions and selection through this class, not native
    /// tab-control messages. Page collection and selection changes during page layout
    /// or initialization throw std::logic_error. Native handle destruction preserves
    /// the managed pages and selection. Managed handle recreation is unavailable while
    /// pages are attached. Subclassing existing native tab controls is not supported.
    /// </remarks>
    class TabControl : public Control
    {
        friend class PageControl;
        struct Page
        {
            WideString text;
            std::unique_ptr<Panel> panel;
            std::shared_ptr<char> lifetime;
            bool closable = true;
        };
        std::vector<Page> pages_;
        int selectedIndex_ = -1;
        bool changingPages_ = false;
        bool updatingPages_ = false;
        HW_EXPORT void UpdatePages( );
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT DWORD GetStyleEx( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
        HW_EXPORT void DoOnSize( Message& message ) override;

        void EnsureValidIndex( int index ) const
        {
            if ( index < -1 || index >= PageCount( ) )
            {
                throw std::out_of_range( "Invalid selected tab page index" );
            }
        }

    public:
        using Base = Control;

        /// <summary>
        /// Constructs an empty tab control.
        /// </summary>
        HW_EXPORT TabControl( );

        /// <summary>
        /// Gets the number of pages.
        /// </summary>
        /// <returns>
        /// The page count.
        /// </returns>
        HW_EXPORT int PageCount( ) const noexcept;

        /// <summary>
        /// Gets an owned page by index.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <returns>
        /// A reference to the page panel.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT Panel& PageAt( int index );

        /// <summary>
        /// Gets an owned page by index without modifying it.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <returns>
        /// A const reference to the page panel.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT const Panel& PageAt( int index ) const;

        /// <summary>
        /// Finds an owned page by identity.
        /// </summary>
        /// <param name="page">
        /// The page to find, or null.
        /// </param>
        /// <returns>
        /// The zero-based index, or minus one if the page is not owned by this control.
        /// </returns>
        HW_EXPORT int IndexOfPage( const Panel* page ) const noexcept;

        /// <summary>
        /// Gets a page caption.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <returns>
        /// The caption.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT WideString PageText( int index ) const;

        /// <summary>
        /// Changes a page caption.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <param name="text">
        /// The caption, without embedded null characters.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The caption contains an embedded null character.
        /// </exception>
        HW_EXPORT void SetPageText( int index, const WideString& text );

        /// <summary>
        /// Appends a page and selects it when the control was empty.
        /// </summary>
        /// <param name="text">
        /// The caption, without embedded null characters.
        /// </param>
        /// <returns>
        /// A reference to the newly owned page panel.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The caption contains an embedded null character.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// The page is removed by a selection change handler before this method returns.
        /// </exception>
        HW_EXPORT Panel& AddPage( const WideString& text );

        /// <summary>
        /// Inserts a page at the specified index.
        /// </summary>
        /// <param name="index">
        /// The zero-based insertion index, from zero through the current page count.
        /// </param>
        /// <param name="text">
        /// The caption, without embedded null characters.
        /// </param>
        /// <returns>
        /// A reference to the newly owned page panel.
        /// </returns>
        /// <remarks>
        /// Inserting the first page selects it. Otherwise the selected page is preserved,
        /// and an index change raises OnSelectedIndexChanged. A cleared selection remains
        /// cleared.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The insertion index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The caption contains an embedded null character.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// The page is removed by a selection change handler before this method returns.
        /// </exception>
        HW_EXPORT Panel& InsertPage( int index, const WideString& text );

        /// <summary>
        /// Removes a page and destroys its panel.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT void RemovePage( int index );

        /// <summary>
        /// Gets the selected page index, or minus one when there is no selection.
        /// </summary>
        /// <returns>
        /// The selected page index.
        /// </returns>
        HW_EXPORT int SelectedIndex( ) const noexcept;

        /// <summary>
        /// Selects a page or clears the selection.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index, or minus one to clear the selection.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT void SetSelectedIndex( int index );

        /// <summary>
        /// Gets the selected owned page.
        /// </summary>
        /// <returns>
        /// The selected page, or null when no page is selected.
        /// </returns>
        /// <remarks>
        /// The pointer is invalidated when its page is removed or the control is
        /// destroyed.
        /// </remarks>
        HW_EXPORT Panel* SelectedPage( ) noexcept;

        /// <summary>
        /// Gets the selected owned page without modifying it.
        /// </summary>
        /// <returns>
        /// The selected page, or null when no page is selected.
        /// </returns>
        /// <remarks>
        /// The pointer is invalidated when its page is removed or the control is
        /// destroyed.
        /// </remarks>
        HW_EXPORT const Panel* SelectedPage( ) const noexcept;

        /// <summary>
        /// Selects an owned page or clears the selection.
        /// </summary>
        /// <param name="page">
        /// An owned page, or null to clear the selection.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The page is not owned by this control.
        /// </exception>
        /// <remarks>
        /// Selection handlers may subsequently remove the page or change the selection.
        /// </remarks>
        HW_EXPORT void SetSelectedPage( const Panel* page );

        /// <summary>
        /// Occurs when the selected page or its index changes through the API or user
        /// input.
        /// </summary>
        Harlinn::Common::Core::Signal<void( TabControl* sender )> OnSelectedIndexChanged;
    };

    /// <summary>
    /// A tabbed page host with cancelable page closing.
    /// </summary>
    /// <remarks>
    /// This extends TabControl with close requests and optional middle-click closing.
    /// It does not provide the close buttons, themes, or full feature set of
    /// XtraTabControl. Direct RemovePage calls bypass close permissions and events.
    /// Page ownership and layout follow TabControl's rules. Nested close requests are
    /// rejected.
    /// </remarks>
    class PageControl : public TabControl
    {
        bool closeOnMiddleClick_ = true;
        bool closingPage_ = false;
        bool middleClickCaptured_ = false;
        std::weak_ptr<char> pressedPage_;
        HW_EXPORT int HitTestPage( LPARAM position ) const;
        HW_EXPORT void CancelMiddleClick( );
    protected:
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnMouseMiddleButtonDown( Message& message ) override;
        HW_EXPORT void DoOnMouseMiddleButtonUp( Message& message ) override;
    public:
        using Base = TabControl;

        /// <summary>
        /// Constructs an empty page control.
        /// </summary>
        HW_EXPORT PageControl( );

        /// <summary>
        /// Releases any mouse capture held for a pending middle-click.
        /// </summary>
        HW_EXPORT ~PageControl( ) override;

        /// <summary>
        /// Gets whether a middle-click on a tab requests its closure.
        /// </summary>
        /// <returns>
        /// True when middle-click closing is enabled.
        /// </returns>
        bool CloseOnMiddleClick( ) const noexcept { return closeOnMiddleClick_; }

        /// <summary>
        /// Enables or disables middle-click page closing.
        /// </summary>
        /// <param name="value">
        /// True to enable middle-click closing.
        /// </param>
        HW_EXPORT void SetCloseOnMiddleClick( bool value );

        /// <summary>
        /// Gets whether a page can be closed through a close request.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <returns>
        /// True if the page can be closed; newly added pages are closable by default.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The page index is invalid.
        /// </exception>
        HW_EXPORT bool PageClosable( int index ) const;

        /// <summary>
        /// Enables or disables close requests for a page.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <param name="value">
        /// True to permit close requests.
        /// </param>
        /// <remarks>
        /// Disabling closure cancels a pending middle-click on this page.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The page index is invalid.
        /// </exception>
        HW_EXPORT void SetPageClosable( int index, bool value );

        /// <summary>
        /// Requests closure of a page and raises cancelable closing and closed events.
        /// </summary>
        /// <param name="index">
        /// The zero-based page index.
        /// </param>
        /// <returns>
        /// True if this request removed the page; false if it was not closable, canceled,
        /// or already removed.
        /// </returns>
        /// <remarks>
        /// A non-closable page does not raise closing or closed events. A closing handler
        /// may modify the collection or make the requested page non-closable. If the
        /// page still exists and is closable, it is removed at its current index. A
        /// closed event receives that index. Handler exceptions propagate. An exception
        /// after removal does not restore the page and can prevent the closed event from
        /// being raised.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The page index is invalid.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// A close request is already in progress.
        /// </exception>
        HW_EXPORT bool ClosePage( int index );

        /// <summary>
        /// Occurs before a page closes; set cancel to true to prevent the removal.
        /// </summary>
        Harlinn::Common::Core::Signal<void( PageControl* sender, int index, bool& cancel )> OnPageClosing;

        /// <summary>
        /// Occurs after a close request removes a page, with its index at removal.
        /// </summary>
        Harlinn::Common::Core::Signal<void( PageControl* sender, int index )> OnPageClosed;
    };

    /// <summary>
    /// A framed container with a caption and child controls.
    /// </summary>
    /// <remarks>
    /// The group box is not a tab stop by default; keyboard navigation can enter its
    /// children. Children use the inherited docking and anchoring layout.
    /// </remarks>
    class GroupBox : public Control
    {
    public:
        using Base=Control;

        /// <summary>
        /// Constructs an empty group box.
        /// </summary>
        HW_EXPORT GroupBox( );
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT DWORD GetStyleEx( ) const override;
    };


    /// <summary>
    /// Displays read-only text and is not a tab stop by default.
    /// </summary>
    class Label : public Control
    {
    public:
        using Base=Control;

        /// <summary>
        /// Constructs a label.
        /// </summary>
        HW_EXPORT Label( );
    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };


    /// <summary>
    /// Specifies how a picture box displays its bitmap.
    /// </summary>
    enum class PictureBoxSizeMode
    {
        /// <summary>
        /// Displays the bitmap at its original size.
        /// </summary>
        Normal,
        /// <summary>
        /// Stretches the bitmap to the client area.
        /// </summary>
        Stretch,
        /// <summary>
        /// Fits the bitmap while preserving its aspect ratio.
        /// </summary>
        Zoom
    };

    /// <summary>
    /// Displays a borrowed GDI bitmap in a child control.
    /// </summary>
    /// <remarks>
    /// The caller retains ownership of the bitmap and must keep it valid until it is
    /// replaced, cleared, or the picture box is destroyed. The bitmap must not be
    /// selected into another device context while the picture box draws. Handle
    /// recreation preserves the bitmap and display mode. Existing native windows
    /// cannot be subclassed.
    /// </remarks>
    class PictureBox : public Control
    {
        HBITMAP bitmap_ = nullptr;
        PictureBoxSizeMode sizeMode_ = PictureBoxSizeMode::Normal;
        HW_EXPORT void DrawBitmap( HDC dc );
    public:
        using Base = Control;

        /// <summary>
        /// Constructs an empty picture box.
        /// </summary>
        HW_EXPORT PictureBox( );

        /// <summary>
        /// Gets the borrowed bitmap handle.
        /// </summary>
        /// <returns>
        /// The bitmap, or null when no bitmap is displayed.
        /// </returns>
        HBITMAP Bitmap( ) const noexcept { return bitmap_; }

        /// <summary>
        /// Sets the bitmap without taking ownership.
        /// </summary>
        /// <param name="bitmap">
        /// A valid bitmap handle, or null to clear the image.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The handle does not identify a valid bitmap.
        /// </exception>
        HW_EXPORT void SetBitmap( HBITMAP bitmap );

        /// <summary>
        /// Gets the bitmap display mode.
        /// </summary>
        /// <returns>
        /// The current display mode.
        /// </returns>
        PictureBoxSizeMode SizeMode( ) const noexcept { return sizeMode_; }

        /// <summary>
        /// Sets the bitmap display mode.
        /// </summary>
        /// <param name="mode">
        /// Normal, Stretch, or Zoom.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The display mode is invalid.
        /// </exception>
        HW_EXPORT void SetSizeMode( PictureBoxSizeMode mode );
    protected:
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnPaint( Message& message ) override;
        HW_EXPORT void DoOnSize( Message& message ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
    };

    /// <summary>
    /// Displays native SysLink text with keyboard-accessible hyperlinks.
    /// </summary>
    /// <remarks>
    /// Use native SysLink anchor markup in the control text. Link activation is reported
    /// through OnClick; opening a link is the application's responsibility. The process
    /// must activate version 6 of the Windows common controls, typically with a manifest.
    /// </remarks>
    class LinkLabel : public Label
    {
    public:
        using Base=Label;

        /// <summary>
        /// Constructs a link label that participates in keyboard navigation.
        /// </summary>
        HW_EXPORT LinkLabel( );

        /// <summary>
        /// Occurs when the user activates a link with the mouse or keyboard.
        /// </summary>
        Harlinn::Common::Core::Signal<void( LinkLabel* sender, NMLINK* pNMLINK )> OnClick;
    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;

        HW_EXPORT virtual void DoOnClick( NMLINK* pNMLINK );
        HW_EXPORT virtual void DoOnNotify( Message& message );
    };

    /// <summary>
    /// Provides string-item and single-selection operations for list controls.
    /// </summary>
    /// <remarks>
    /// Item and selection state is retained when a string-list handle is destroyed and
    /// recreated. Native owner-drawn controls must use the corresponding string-storage
    /// style for item operations and state preservation.
    /// </remarks>
    class ListControl : public Control
    {
        std::vector<WideString> items_;
        int selectedIndex_ = -1;
        int notifiedIndex_ = -1;
        bool restoringItems_ = false;
        HW_EXPORT bool HasStringItems( ) const;
        HW_EXPORT void RequireStringItems( ) const;
        HW_EXPORT void CaptureItems( );
        HW_EXPORT void NotifySelectionChanged( );
    protected:
        HW_EXPORT virtual bool UsesComboBoxMessages( ) const noexcept;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnCommand( Message& message ) override;
        HW_EXPORT virtual void PrepareItemAdd( );
        HW_EXPORT virtual void OnItemAdded( int index );
        HW_EXPORT virtual void OnItemRemoved( int index );
        HW_EXPORT virtual void OnItemsCleared( );
    public:
        using Base=Control;
        HW_EXPORT ListControl( );

        /// <summary>
        /// Gets the number of items.
        /// </summary>
        /// <returns>
        /// The number of items in the control.
        /// </returns>
        HW_EXPORT int ItemCount( ) const;

        /// <summary>
        /// Gets an item's text.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <returns>
        /// The item's text.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is not valid.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// The native owner-drawn control does not store strings.
        /// </exception>
        HW_EXPORT WideString ItemText( int index ) const;

        /// <summary>
        /// Appends a string item.
        /// </summary>
        /// <param name="text">
        /// The item text, which must not contain embedded null characters.
        /// </param>
        /// <returns>
        /// The zero-based index of the new item.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        /// <exception cref="std::logic_error">
        /// The native owner-drawn control does not store strings.
        /// </exception>
        HW_EXPORT int AddItem( const WideString& text );

        /// <summary>
        /// Removes an item by index.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is not valid.
        /// </exception>
        HW_EXPORT void RemoveItem( int index );

        /// <summary>
        /// Removes all items and clears the selection.
        /// </summary>
        HW_EXPORT void ClearItems( );

        /// <summary>
        /// Gets the selected item index.
        /// </summary>
        /// <returns>
        /// The zero-based index, or -1 if there is no selection.
        /// </returns>
        HW_EXPORT int SelectedIndex( ) const;

        /// <summary>
        /// Selects one item or clears the selection.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index, or -1 to clear the selection.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is less than -1 or is not a valid item index.
        /// </exception>
        HW_EXPORT void SetSelectedIndex( int index );

        /// <summary>
        /// Occurs when the selected index changes through this API or a user action.
        /// </summary>
        Harlinn::Common::Core::Signal<void( ListControl* sender )> OnSelectedIndexChanged;
    };

    // --------------------------------------------------------------------
    // ComboBox
    // --------------------------------------------------------------------
    class ComboBox : public ListControl
    {
    public:
        using Base=ListControl;
        HW_EXPORT ComboBox( );

    protected:
        HW_EXPORT bool UsesComboBoxMessages( ) const noexcept override;
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };


    // --------------------------------------------------------------------
    // ListBox
    // --------------------------------------------------------------------
    class ListBox : public ListControl
    {
    public:
        using Base=ListControl;
        HW_EXPORT ListBox( );

    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };


    /// <summary>
    /// A single-selection list displaying a check box for each string item.
    /// </summary>
    /// <remarks>
    /// Add and remove items through the list APIs, not native list-box messages.
    /// Subclassing an existing native window is not supported.
    /// </remarks>
    class CheckedListBox : public ListBox
    {
        std::vector<Windows::CheckState> checks_;
        HW_EXPORT void ToggleItem( int index );
    public:
        using Base=ListBox;

        /// <summary>
        /// Constructs an empty checked list.
        /// </summary>
        HW_EXPORT CheckedListBox( );

        /// <summary>
        /// Gets the check state of an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <returns>
        /// The item's check state.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT Windows::CheckState ItemCheckState( int index ) const;

        /// <summary>
        /// Sets the check state of an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="state">
        /// The new check state.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The state is invalid.
        /// </exception>
        HW_EXPORT void SetItemCheckState( int index, Windows::CheckState state );

        /// <summary>
        /// Occurs after an item's check state changes.
        /// </summary>
        Harlinn::Common::Core::Signal<void( CheckedListBox* sender, int index,
            Windows::CheckState state )> OnItemCheckChanged;
    protected:
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnDrawItem( Message& message ) override;
        HW_EXPORT void DoOnKeyDown( Message& message ) override;
        HW_EXPORT void DoOnMouseLeftButtonDown( Message& message ) override;
        HW_EXPORT void PrepareItemAdd( ) override;
        HW_EXPORT void OnItemAdded( int index ) override;
        HW_EXPORT void OnItemRemoved( int index ) override;
        HW_EXPORT void OnItemsCleared( ) override;
    };


    enum class HeaderControlItemMask : UINT
    {
        None = 0,
        Width = 0x0001,
        Height = 0x0001,
        Text = 0x0002,
        Format = 0x0004,
        LParam = 0x0008,
        Bitmap = 0x0010,
        Image = 0x0020,
        DiSetItem = 0x0040,
        Order = 0x0080,
        Filter = 0x0100,
        State = 0x0200
    };
    DEFINE_ENUM_FLAG_OPERATORS( HeaderControlItemMask )



    enum class HeaderControlItemFormat : int
    {
        Default = 0,
        Left = 0x0000,
        Right = 0x0001,
        Center = 0x0002,
        AlignmentMask = 0x0003,
        RTLReading = 0x0004,
        Bitmap = 0x2000,
        String = 0x4000,
        OwnerDraw = 0x8000,
        Image = 0x0800,
        BitmapOnRight = 0x1000,
        SortUp = 0x0400,
        SortDown = 0x0200,
        CheckBox = 0x0040,
        Checked = 0x0080,
        FixedWidth = 0x0100,
        SplitButton = 0x1000000
    };
    DEFINE_ENUM_FLAG_OPERATORS( HeaderControlItemFormat )

    enum class HeaderControlItemFilterType
    {
        String = HDFT_ISSTRING,
        Number = HDFT_ISNUMBER,
        DateTime = HDFT_ISDATE,
        None = HDFT_HASNOVALUE
    };

    class HeaderControl;
    class HeaderControlItems;
    // --------------------------------------------------------------------
    // HeaderControlItem
    // --------------------------------------------------------------------
    class HeaderControlItem
    {
        friend class HeaderControl;
        friend class HeaderControlItems;
        struct TextUpdateState
        {
            size_t revision = 0;
            bool updating = false;
        };
        HeaderControlItems* items_;
        std::shared_ptr<TextUpdateState> textUpdateState_ = std::make_shared<TextUpdateState>( );

        HeaderControlItemMask mask_;
        int dimension_;
        WideString text_;
        BitmapHandle bitmap_;
        HeaderControlItemFormat format_;
        int     imageIndex_;
        int     order_;
        HeaderControlItemFilterType filterType_;
        WideString  textFilter_;
        int intFilter_;
        SYSTEMTIME timeFilter_;

        bool IsHandleCreated( ) const;
        HWND GetControlHandle( ) const;
        HeaderControl* GetControl( ) const;

    public:

        HW_EXPORT HeaderControlItem( HeaderControlItems* theHeaderControlItems );
        HW_EXPORT HeaderControlItem( HeaderControlItems* theHeaderControlItems, const WideString& theText );

        const HeaderControlItems* Items( ) const { return items_; }
        HeaderControlItems* Items( ) { return items_; }

        /// <summary>
        /// Gets the managed item caption.
        /// </summary>
        /// <returns>
        /// The item caption.
        /// </returns>
        HW_EXPORT WideString Text( ) const;

        /// <summary>
        /// Changes the managed and native item caption.
        /// </summary>
        /// <param name="theText">
        /// The caption, without embedded null characters.
        /// </param>
        /// <returns>
        /// This item.
        /// </returns>
        /// <remarks>
        /// Nested changes from native callbacks supersede the earlier caption.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The caption contains an embedded null character.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native update fails or a callback removes the item.
        /// </exception>
        HW_EXPORT HeaderControlItem& SetText( const WideString& theText );

        /// <summary>
        /// Copies supported fields from a native header item into the managed item.
        /// </summary>
        /// <param name="item">
        /// The native item and the mask identifying the fields to copy.
        /// </param>
        /// <returns>
        /// This item.
        /// </returns>
        /// <remarks>
        /// When HDI_TEXT is set, the buffer must contain at least cchTextMax
        /// characters. Text is read up to the first null or cchTextMax characters,
        /// whichever comes first. This updates managed state; it does not directly
        /// update the native header.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The text buffer is null, a callback sentinel, or has a negative capacity.
        /// </exception>
        HW_EXPORT HeaderControlItem& Assign( const HDITEMW& item );
        HW_EXPORT const HeaderControlItem& AssignTo( HDITEMW& item ) const;

        HW_EXPORT size_t IndexOf( ) const;

        HW_EXPORT HeaderControlItem& ClearFilter( );

    protected:
        HW_EXPORT virtual void DoOnBeginDrag( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnBeginFilterEdit( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnBeginTrack( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnDividerDoubleClick( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnDropDown( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnEndDrag( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnEndFilterEdit( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnEndTrack( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK );
        HW_EXPORT virtual void DoOnFilterChange( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO );
        HW_EXPORT virtual void DoOnItemChanged( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemChanging( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemClicked( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemDoubleClicked( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemKeyDown( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemStateIconClicked( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnTrack( NMHEADER* pNMHEADER );
        HW_EXPORT virtual void DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW );
        HW_EXPORT virtual void DoOnRightClicked( const Point& mousePosition );

    private:
        HW_EXPORT void InsertHDITEM( );
        HW_EXPORT void UpdateHDITEM( );
        HW_EXPORT void DeleteHDITEM( );
    };

    // --------------------------------------------------------------------
    // HeaderControlItems
    // --------------------------------------------------------------------
    class HeaderControlItems
    {
    public:
        typedef size_t size_type;
        typedef HeaderControlItem* value_type;
        typedef std::vector<std::unique_ptr< HeaderControlItem >> vector;
        typedef vector::const_iterator const_iterator;
        typedef vector::iterator iterator;

        static const size_type npos = SIZE_T_MAX; //UINT64_MAX;
    private:
        friend class HeaderControlItem;
        friend class HeaderControl;
        HeaderControl* headerControl_;
        vector items_;
        size_type focusedIndex_;
        size_type revision_ = 0;

        void DoOnHandleCreated( );
    public:
        HW_EXPORT HeaderControlItems( HeaderControl* theHeaderControl );

        iterator begin( ) { return items_.begin( ); }
        iterator end( ) { return items_.end( ); }

        const_iterator begin( ) const { return items_.begin( ); }
        const_iterator end( ) const { return items_.end( ); }

        const_iterator cbegin( ) const { return items_.cbegin( ); }
        const_iterator cend( ) const { return items_.cend( ); }

        HeaderControlItem* at( size_type index ) { return items_.at( index ).get(); }
        const HeaderControlItem* at( size_type index ) const { return items_.at( index ).get(); }

        HeaderControlItem* operator[]( size_type index ) { return items_[index].get(); }
        const HeaderControlItem* operator[]( size_type index ) const { return items_[index].get( ); }

        HW_EXPORT size_type Count( ) const;
        HW_EXPORT size_type count( ) const { return Count( ); }
        HW_EXPORT size_type size( ) const { return Count( ); }

        HW_EXPORT size_type IndexOf( const HeaderControlItem* theItem ) const;
        HW_EXPORT size_type IndexOf( const HeaderControlItem& theItem ) const;

        HW_EXPORT const HeaderControlItem* FocusedItem( ) const;
        HW_EXPORT HeaderControlItem* FocusedItem( );

        HW_EXPORT size_type FocusedIndex( ) const;

        HW_EXPORT const HeaderControlItem* Add( const WideString& headerText );
        HW_EXPORT const HeaderControlItem* Add( const WideString& headerText, HorizontalAlignment alignment );
        HW_EXPORT HeaderControlItems& RemoveAt( size_type index );



    };

    // --------------------------------------------------------------------
    // HeaderControl
    // --------------------------------------------------------------------
    class HeaderControl : public Control
    {
        friend class HeaderControlItem;
        HeaderControlItems* items_;
        ImageList imageList_;
        ImageList stateImageList_;
        int bitmapMargin_;
    public:
        typedef Control Base;
        HW_EXPORT HeaderControl( );
        HW_EXPORT virtual ~HeaderControl( );


        HW_EXPORT const Windows::ImageList& ImageList( ) const;
        HW_EXPORT HeaderControl& SetImageList( const Windows::ImageList& theImageList );

        HW_EXPORT const Windows::ImageList& StateImageList( ) const;
        HW_EXPORT HeaderControl& SetStateImageList( const Windows::ImageList& theImageList );

        HW_EXPORT Rectangle GetItemRectangle( size_t theIndex ) const;
        HW_EXPORT Rectangle GetItemRectangle( const HeaderControlItem* theItem ) const;
        HW_EXPORT Rectangle GetItemRectangle( const HeaderControlItem& theItem ) const;

        HW_EXPORT static int DefaultBitmapMargin( );
        HW_EXPORT HeaderControl& SetBitmapMargin( int theMargin );


        const HeaderControlItems* Items( ) const { return items_; };
        HeaderControlItems* Items( ) { return items_; };

        // Item-specific signals require an index in Items(); OnNotify receives the raw notification.
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnBeginDrag;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnBeginFilterEdit;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnBeginTrack;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnDividerDoubleClick;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnDropDown;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnEndDrag;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnEndFilterEdit;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnEndTrack;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK, HeaderControlItem& item ) > OnFilterButtonClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnFilterChange;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHDDISPINFO* pNMHDDISPINFO, HeaderControlItem& item ) > OnGetDispInfo;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemChanged;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemChanging;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemDoubleClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemKeyDown;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemStateIconClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnItemOverflowButtonClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMHEADER* pNMHEADER, HeaderControlItem& item ) > OnTrack;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, NMCUSTOMDRAW* pNMCUSTOMDRAW ) > OnCustomDraw;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, const Point& mousePosition ) > OnRightClicked;
        Harlinn::Common::Core::Signal<void( HeaderControl* sender, const Point& mousePosition ) > OnCaptureReleased;

    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;

        HW_EXPORT virtual void DoOnHandleCreated( );
        HW_EXPORT virtual void DoOnWindowSubClassed( );

        HW_EXPORT virtual void DoOnBeginDrag( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnBeginFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnBeginTrack( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnDividerDoubleClick( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnDropDown( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnEndDrag( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnEndFilterEdit( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnEndTrack( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnFilterButtonClicked( NMHDFILTERBTNCLICK* pNMHDFILTERBTNCLICK, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnFilterChange( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnGetDispInfo( NMHDDISPINFO* pNMHDDISPINFO, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemChanged( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemChanging( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemClicked( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemDoubleClicked( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemKeyDown( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemStateIconClicked( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnItemOverflowButtonClicked( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnTrack( NMHEADER* pNMHEADER, HeaderControlItem& item );
        HW_EXPORT virtual void DoOnCustomDraw( NMCUSTOMDRAW* pNMCUSTOMDRAW );
        HW_EXPORT virtual void DoOnRightClicked( const Point& mousePosition );
        HW_EXPORT virtual void DoOnCaptureReleased( const Point& mousePosition );

        HW_EXPORT virtual void DoOnNotify( Message& message );
    };

    /// <summary>
    /// Specifies a standard native list-view presentation.
    /// </summary>
    enum class ListViewMode : DWORD
    {
        /// <summary>
        /// Displays large icons.
        /// </summary>
        LargeIcon = LVS_ICON,
        /// <summary>
        /// Displays rows with columns.
        /// </summary>
        Details = LVS_REPORT,
        /// <summary>
        /// Displays small icons.
        /// </summary>
        SmallIcon = LVS_SMALLICON,
        /// <summary>
        /// Displays a compact list.
        /// </summary>
        List = LVS_LIST
    };

    /// <summary>
    /// A native list view with configurable standard presentation modes.
    /// </summary>
    /// <remarks>
    /// Item text, visible subitem text, selection, column text and width, and view mode
    /// survive managed handle recreation. Other native item and column attributes are
    /// not restored. Virtual owner-data list views and subclassing with cached items
    /// or columns are not supported.
    /// </remarks>
    class ListView : public Control
    {
        struct Column
        {
            WideString text;
            int width;
        };
        struct Item
        {
            WideString text;
            std::vector<WideString> subitems;
        };
        ListViewMode viewMode_ = ListViewMode::LargeIcon;
        std::vector<Column> columns_;
        std::vector<Item> items_;
        std::vector<int> selectedIndices_;
        std::vector<int> notifiedIndices_;
        bool restoringItems_ = false;
        bool suppressSelectionNotifications_ = false;
        HW_EXPORT WideString ReadItemText( int index, int subitem ) const;
        HW_EXPORT void CaptureItems( );
        HW_EXPORT void NotifySelectionChanged( );
    public:
        using Base=Control;

        /// <summary>
        /// Constructs an empty list view in large-icon mode.
        /// </summary>
        HW_EXPORT ListView( );

        /// <summary>
        /// Gets the current native presentation mode.
        /// </summary>
        /// <returns>
        /// The standard list-view mode.
        /// </returns>
        HW_EXPORT ListViewMode ViewMode( ) const;

        /// <summary>
        /// Changes the native presentation mode.
        /// </summary>
        /// <param name="mode">
        /// The standard presentation mode.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The mode is not one of the supported standard modes.
        /// </exception>
        /// <remarks>
        /// The mode is preserved across managed handle recreation.
        /// </remarks>
        HW_EXPORT void SetViewMode( ListViewMode mode );

        /// <summary>
        /// Gets the number of detail columns.
        /// </summary>
        /// <returns>
        /// The number of columns.
        /// </returns>
        HW_EXPORT int ColumnCount( ) const;

        /// <summary>
        /// Gets the text of a detail column.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <returns>
        /// The column heading.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT WideString ColumnText( int index ) const;

        /// <summary>
        /// Gets a detail column's width in pixels.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <returns>
        /// The column width in pixels.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT int ColumnWidth( int index ) const;

        /// <summary>
        /// Appends a detail column.
        /// </summary>
        /// <param name="text">
        /// The heading, without embedded null characters.
        /// </param>
        /// <param name="width">
        /// The nonnegative width in pixels.
        /// </param>
        /// <returns>
        /// The index of the new column.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The heading contains an embedded null or the width is negative.
        /// </exception>
        HW_EXPORT int AddColumn( const WideString& text, int width );

        /// <summary>
        /// Sets the width of a detail column in pixels.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <param name="width">
        /// The nonnegative width in pixels.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The width is negative.
        /// </exception>
        HW_EXPORT void SetColumnWidth( int index, int width );

        /// <summary>
        /// Removes a detail column.
        /// </summary>
        /// <param name="index">
        /// The zero-based column index.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        /// <remarks>
        /// Removing column zero retains primary text and discards the last subitem.
        /// Removing another column discards its subitem and shifts subsequent subitems.
        /// </remarks>
        HW_EXPORT void RemoveColumn( int index );

        /// <summary>
        /// Gets the number of items.
        /// </summary>
        /// <returns>
        /// The item count.
        /// </returns>
        HW_EXPORT int ItemCount( ) const;

        /// <summary>
        /// Gets the primary text of an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <returns>
        /// The item text.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT WideString ItemText( int index ) const;

        /// <summary>
        /// Sets the primary text of an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="text">
        /// The new text, without embedded null characters.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT void SetItemText( int index, const WideString& text );

        /// <summary>
        /// Gets the text of an item's detail subitem.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="columnIndex">
        /// The column index, greater than zero and less than ColumnCount.
        /// </param>
        /// <returns>
        /// The subitem text, or an empty string if none has been set.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// An index is invalid.
        /// </exception>
        HW_EXPORT WideString SubItemText( int index, int columnIndex ) const;

        /// <summary>
        /// Sets the text of an item's detail subitem.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="columnIndex">
        /// The column index, greater than zero and less than ColumnCount.
        /// </param>
        /// <param name="text">
        /// The new text, without embedded null characters.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// An index is invalid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT void SetSubItemText( int index, int columnIndex, const WideString& text );

        /// <summary>
        /// Adds an item with primary text.
        /// </summary>
        /// <param name="text">
        /// The item text, without embedded null characters.
        /// </param>
        /// <returns>
        /// The zero-based index of the inserted item.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT int AddItem( const WideString& text );

        /// <summary>
        /// Removes an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT void RemoveItem( int index );

        /// <summary>
        /// Removes all items.
        /// </summary>
        HW_EXPORT void ClearItems( );

        /// <summary>
        /// Gets the selected item indices in ascending order.
        /// </summary>
        /// <returns>
        /// The indices of all selected items.
        /// </returns>
        HW_EXPORT std::vector<int> SelectedIndices( ) const;

        /// <summary>
        /// Gets whether an item is selected.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <returns>
        /// True if the item is selected.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT bool IsItemSelected( int index ) const;

        /// <summary>
        /// Selects or deselects an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="selected">
        /// True to select the item; false to deselect it.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is invalid.
        /// </exception>
        HW_EXPORT void SetItemSelected( int index, bool selected );

        /// <summary>
        /// Occurs when the selected indices change through the API or native
        /// notifications.
        /// </summary>
        /// <remarks>
        /// Handlers can query SelectedIndices for the current selection. Native
        /// operations may generate more than one notification while changing multiple
        /// items.
        /// </remarks>
        Harlinn::Common::Core::Signal<void( ListView* sender )> OnSelectedIndicesChanged;
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
    };


    /// <summary>
    /// A calendar supporting selection of one date or a contiguous range of dates.
    /// </summary>
    /// <remarks>
    /// Selection dates are local calendar dates without a time component. The
    /// selection and maximum selection count survive managed handle recreation.
    /// </remarks>
    class MonthCalendar : public Control
    {
        Harlinn::Common::Core::DateTime selectionStart_;
        Harlinn::Common::Core::DateTime selectionEnd_;
        Harlinn::Common::Core::DateTime notifiedStart_;
        Harlinn::Common::Core::DateTime notifiedEnd_;
        int maxSelectionCount_ = 7;
        bool restoringSelection_ = false;
        HW_EXPORT void CaptureSelection( );
        HW_EXPORT void NotifySelectionChanged( );
    public:
        using Base=Control;

        /// <summary>
        /// Constructs a calendar selecting the current local date.
        /// </summary>
        HW_EXPORT MonthCalendar( );

        /// <summary>
        /// Gets the first selected date.
        /// </summary>
        /// <returns>
        /// The first selected date at midnight.
        /// </returns>
        HW_EXPORT Harlinn::Common::Core::DateTime SelectionStart( ) const;

        /// <summary>
        /// Gets the last selected date.
        /// </summary>
        /// <returns>
        /// The last selected date at midnight.
        /// </returns>
        HW_EXPORT Harlinn::Common::Core::DateTime SelectionEnd( ) const;

        /// <summary>
        /// Sets the inclusive selected date range.
        /// </summary>
        /// <param name="start">
        /// The first date, at midnight and no earlier than 1753-01-01.
        /// </param>
        /// <param name="end">
        /// The last date, at midnight and no later than 9998-12-31.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// A date contains a time component or the range is reversed.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// A date or the range length is outside the supported limits.
        /// </exception>
        HW_EXPORT void SetSelectionRange( Harlinn::Common::Core::DateTime start,
            Harlinn::Common::Core::DateTime end );

        /// <summary>
        /// Gets the maximum number of dates that may be selected.
        /// </summary>
        /// <returns>
        /// The maximum inclusive selection length in days.
        /// </returns>
        HW_EXPORT int MaxSelectionCount( ) const;

        /// <summary>
        /// Sets the maximum number of dates that may be selected.
        /// </summary>
        /// <param name="value">
        /// A positive day count not smaller than the current selection.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The count is not positive or is smaller than the current selection.
        /// </exception>
        HW_EXPORT void SetMaxSelectionCount( int value );

        /// <summary>
        /// Occurs after the selected range changes through the API or user interaction.
        /// </summary>
        Harlinn::Common::Core::Signal<void( MonthCalendar* sender )> OnSelectionChanged;
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
    };


    // --------------------------------------------------------------------
    // TreeEditBase
    // --------------------------------------------------------------------
    class TreeEditBase : public Control
    {
    public:
        using Base=Control ;
        HW_EXPORT TreeEditBase( );
    };


    // --------------------------------------------------------------------
    // EditBase
    // --------------------------------------------------------------------
    class EditBase : public Control
    {
    public:
        using Base=Control;

        HW_EXPORT EditBase( );
    };


    // --------------------------------------------------------------------
    // TextEditBase
    // --------------------------------------------------------------------
    class TextEditBase : public EditBase
    {
    public:
        using Base=EditBase;
        HW_EXPORT TextEditBase( );
    };

    enum class TextEditStyles : UInt32
    {
        AlignLeft = ES_LEFT,
        AlignCenter = ES_CENTER,
        AlignRight = ES_RIGHT,
        MultiLine = ES_MULTILINE,
        ConvertToUpperCase = ES_UPPERCASE,
        ConvertToLowerCase = ES_LOWERCASE,
        Password = ES_PASSWORD,
        AutomaticVerticalScroll = ES_AUTOVSCROLL,
        AutomaticHorizontalScroll = ES_AUTOHSCROLL,
        AlwaysShowSelection = ES_NOHIDESEL,
        OEMConvert = ES_OEMCONVERT,
        ReadOnly = ES_READONLY,
        WantReturn = ES_WANTRETURN,
        Numeric = ES_NUMBER
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( TextEditStyles, UInt32 );

    // --------------------------------------------------------------------
    // TextEdit
    // --------------------------------------------------------------------
    class TextEdit : public TextEditBase
    {
        TextEditStyles editStyle_ = TextEditStyles::AlignLeft;
    public:
        using Base=TextEditBase;
        HW_EXPORT TextEdit( TextEditStyles editStyle = TextEditStyles::AlignLeft );



        HW_EXPORT bool CanUndo( ) const;
        HW_EXPORT TextEdit& Undo( );

        HW_EXPORT TextEdit& EmptyUndoBuffer( );
        HW_EXPORT TextEdit& FmtLines( bool addSoftLinebreaks );

        /// <summary>
        /// Gets the cue-banner text from the native edit control.
        /// </summary>
        /// <returns>
        /// The cue-banner text, or an empty string when no text is configured.
        /// </returns>
        /// <exception cref="std::runtime_error">
        /// The native control could not provide the cue-banner text.
        /// </exception>
        HW_EXPORT WideString CueBannerText( ) const;

        /// <summary>
        /// Sets the native edit control's cue-banner text.
        /// </summary>
        /// <param name="theText">
        /// The cue text, without embedded null characters.
        /// </param>
        /// <param name="displayWhileFocused">
        /// True to display the cue while the control has focus.
        /// </param>
        /// <returns>
        /// This edit control.
        /// </returns>
        /// <remarks>
        /// Native cue banners require common-controls version 6 and are not supported on
        /// multiline or rich edit controls. The cue does not survive handle recreation.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native control could not set the cue banner.
        /// </exception>
        HW_EXPORT TextEdit& SetCueBannerText( const WideString& theText, bool displayWhileFocused = false );

        /// <summary>
        /// Sets the native edit control's cue-banner text.
        /// </summary>
        /// <param name="theText">
        /// A null-terminated string, or null to clear the cue.
        /// </param>
        /// <param name="displayWhileFocused">
        /// True to display the cue while the control has focus.
        /// </param>
        /// <returns>
        /// This edit control.
        /// </returns>
        /// <remarks>
        /// Native cue banners require common-controls version 6 and are not supported on
        /// multiline or rich edit controls. The cue does not survive handle recreation.
        /// </remarks>
        /// <exception cref="std::runtime_error">
        /// The native control could not set the cue banner.
        /// </exception>
        HW_EXPORT TextEdit& SetCueBannerText( const wchar_t* theText, bool displayWhileFocused = false );

        HW_EXPORT int GetFirstVisibleLine( ) const;
        HW_EXPORT UINT TextLimit( ) const;
        HW_EXPORT TextEdit& SetTextLimit( UINT theValue );


        HW_EXPORT int LineIndex( int theIndex ) const;
        HW_EXPORT int LineLength( int theIndex ) const;
        HW_EXPORT WideString Line( int theIndex ) const;
        HW_EXPORT int LineCount( ) const;
        HW_EXPORT bool IsModified( ) const;

        HW_EXPORT wchar_t PasswordChar( ) const;
        HW_EXPORT TextEdit& SetPasswordChar( wchar_t theValue );

        HW_EXPORT Range Selection( ) const;
        HW_EXPORT TextEdit& SetSelection( const Range& selectionRange );

        /// <summary>
        /// Selects all text in the edit control.
        /// </summary>
        /// <returns>
        /// This edit control.
        /// </returns>
        HW_EXPORT TextEdit& SelectAll( );

        /// <summary>
        /// Gets the currently selected text.
        /// </summary>
        /// <returns>
        /// The selected text, or an empty string when the selection is empty.
        /// </returns>
        /// <exception cref="std::runtime_error">
        /// The text changed while the selection was being read.
        /// </exception>
        HW_EXPORT WideString SelectedText( ) const;

        /// <summary>
        /// Replaces the selected text and allows the edit to be undone.
        /// </summary>
        /// <param name="text">
        /// The replacement text, without embedded null characters.
        /// </param>
        /// <returns>
        /// This edit control.
        /// </returns>
        /// <remarks>
        /// The native text limit can truncate the replacement. The native message does
        /// not report whether the full text was inserted.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT TextEdit& SetSelectedText( const WideString& text );

        /// <summary>
        /// Replaces the selected text without adding the edit to the undo buffer.
        /// </summary>
        /// <param name="theText">
        /// The replacement text, without embedded null characters.
        /// </param>
        /// <returns>
        /// This edit control.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT TextEdit& ReplaceSelection( const WideString& theText );
        HW_EXPORT TextEdit& ReplaceSelection( const wchar_t* theText );

        /// <summary>
        /// Appends text while preserving the selection.
        /// </summary>
        /// <param name="theText">
        /// The text to append, without embedded null characters.
        /// </param>
        /// <returns>
        /// This edit control.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT TextEdit& Append( const WideString& theText );
        HW_EXPORT TextEdit& Append( const wchar_t* theText );



    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;

        HW_EXPORT virtual void DoOnSetEnabled( bool theValue );

    };

    /// <summary>
    /// A native plain-text edit control with configurable input behavior.
    /// </summary>
    class TextBox : public TextEdit
    {
        bool multiline_ = false;
        bool readOnly_ = false;
        unsigned int maxLength_ = 32767;
    protected:
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnBeforeRecreatingHandle( ) override;
        HW_EXPORT void DoOnCommand( Message& message ) override;
    public:
        using Base = TextEdit;

        /// <summary>
        /// Constructs a single-line text box.
        /// </summary>
        HW_EXPORT TextBox( );

        /// <summary>
        /// Gets whether the text box accepts multiple lines.
        /// </summary>
        /// <returns>
        /// True for a multiline text box.
        /// </returns>
        HW_EXPORT bool Multiline( ) const;

        /// <summary>
        /// Changes multiline mode, recreating an existing native window.
        /// </summary>
        /// <param name="value">
        /// True to accept multiple lines.
        /// </param>
        /// <remarks>
        /// If recreation fails, the mode reflects the surviving native window, or its
        /// previous value if no window survives.
        /// </remarks>
        /// <exception cref="std::logic_error">
        /// The control is subclassed or contains child controls.
        /// </exception>
        HW_EXPORT void SetMultiline( bool value );

        /// <summary>
        /// Gets whether user editing is disabled.
        /// </summary>
        /// <returns>
        /// True when the text box is read-only.
        /// </returns>
        HW_EXPORT bool ReadOnly( ) const;

        /// <summary>
        /// Enables or disables user editing without preventing programmatic changes.
        /// </summary>
        /// <param name="value">
        /// True to prevent user editing.
        /// </param>
        HW_EXPORT void SetReadOnly( bool value );

        /// <summary>
        /// Gets the maximum user-entered text length.
        /// </summary>
        /// <returns>
        /// The configured character limit, or zero for the native unlimited setting.
        /// </returns>
        /// <remarks>
        /// Changes made with the native EM_SETLIMITTEXT message are reflected in this
        /// value and retained across managed handle recreation.
        /// </remarks>
        HW_EXPORT unsigned int MaxLength( ) const;

        /// <summary>
        /// Sets the maximum user-entered text length without truncating existing text.
        /// </summary>
        /// <param name="value">
        /// The character limit, or zero for the native unlimited setting.
        /// </param>
        HW_EXPORT void SetMaxLength( unsigned int value );

        /// <summary>
        /// Sets the maximum user-entered text length.
        /// </summary>
        /// <param name="value">
        /// The character limit, or zero for the native unlimited setting.
        /// </param>
        /// <returns>
        /// This text box.
        /// </returns>
        HW_EXPORT TextBox& SetTextLimit( UINT value );

        /// <summary>
        /// Occurs when the native edit control reports a text change.
        /// </summary>
        Harlinn::Common::Core::Signal<void( TextBox* sender )> OnTextChanged;
    };

    /// <summary>
    /// Specifies which mask characters appear in formatted output.
    /// </summary>
    enum class MaskFormat
    {
        /// <summary>
        /// Include only entered characters.
        /// </summary>
        ExcludePromptAndLiterals,
        /// <summary>
        /// Include entered characters and prompts for empty positions.
        /// </summary>
        IncludePrompt,
        /// <summary>
        /// Include entered characters and mask literals.
        /// </summary>
        IncludeLiterals,
        /// <summary>
        /// Include entered characters, prompts, and literals.
        /// </summary>
        IncludePromptAndLiterals
    };

    /// <summary>
    /// A fixed-position masked editor backed by a native single-line text box.
    /// </summary>
    /// <remarks>
    /// Supported mask characters are 0 and 9 for required and optional ASCII digits,
    /// L and ? for required and optional ASCII letters, A and a for required and optional
    /// ASCII letters or digits, # for optional digits, sign or space, and &amp; and C for
    /// required and optional printable UTF-16 code units, excluding surrogates.
    /// The directives &gt;, &lt;, and | apply uppercase, lowercase, or unchanged Windows
    /// character mapping to later input positions.
    /// A backslash escapes the next mask character; other characters are literals.
    /// Empty positions display the prompt character. By default, entering the prompt
    /// or a space resets a position. Input replaces positions without shifting them.
    /// Undo, IME, drag-and-drop, localized masks, and direct manipulation of the owned
    /// child are not supported. The inherited panel text is separate from the editor
    /// text.
    /// </remarks>
    class MaskedTextBox : public Panel
    {
        class Editor : public TextBox
        {
            MaskedTextBox& owner_;
        protected:
            void HandleMessage( Message& message ) override;
        public:
            explicit Editor( MaskedTextBox& owner );
        };
        enum class CaseMode : unsigned char { Unchanged, Upper, Lower };
        struct Position
        {
            wchar_t kind = 0;
            wchar_t literal = 0;
            wchar_t value = 0;
            CaseMode caseMode = CaseMode::Unchanged;
        };
        Editor editor_;
        WideString mask_;
        std::vector<Position> positions_;
        wchar_t promptChar_ = L'_';
        bool resetOnPrompt_ = true;
        bool resetOnSpace_ = true;
        bool skipLiterals_ = true;
        bool destroying_ = false;
        std::uint64_t valueRevision_ = 0;
        std::uint64_t selectionRevision_ = 0;
        HW_EXPORT bool ReplaceInput( size_t start, size_t end, const WideString& text, size_t& caret );
        HW_EXPORT void RefreshEditor( );
        HW_EXPORT void DeleteSelection( bool backspace );
        HW_EXPORT bool CopySelection( );
        HW_EXPORT void Paste( );
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
    public:
        using Base = Panel;
        /// <summary>
        /// Constructs an empty masked editor.
        /// </summary>
        HW_EXPORT MaskedTextBox( );
        /// <summary>
        /// Destroys the editor.
        /// </summary>
        HW_EXPORT ~MaskedTextBox( ) override;
        /// <summary>
        /// Gets the mask expression.
        /// </summary>
        /// <returns>
        /// The current mask expression.
        /// </returns>
        const WideString& Mask( ) const noexcept { return mask_; }
        /// <summary>
        /// Sets the mask and clears entered characters when it changes.
        /// </summary>
        /// <param name="mask">
        /// The mask expression, without control characters.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The mask contains a control character or ends with an escape.
        /// </exception>
        /// <exception cref="std::length_error">
        /// The mask is too long for the native editor.
        /// </exception>
        HW_EXPORT void SetMask( const WideString& mask );
        /// <summary>
        /// Gets entered characters in mask order, excluding literals and empty positions.
        /// </summary>
        /// <returns>
        /// The entered characters.
        /// </returns>
        HW_EXPORT WideString Value( ) const;
        /// <summary>
        /// Replaces all input with unformatted or literal-containing text.
        /// </summary>
        /// <remarks>
        /// When SkipLiterals is true, matching literals are consumed greedily.
        /// Otherwise, literals in the mask are skipped and input is matched against
        /// editable positions. Empty positions require prompt characters when
        /// ResetOnPrompt is enabled.
        /// </remarks>
        /// <param name="value">
        /// Characters to place in the mask.
        /// </param>
        /// <returns>
        /// True if every character was accepted; otherwise the existing value is
        /// unchanged.
        /// </returns>
        HW_EXPORT bool SetValue( const WideString& value );
        /// <summary>
        /// Gets the displayed text including literals and prompt characters.
        /// </summary>
        /// <returns>
        /// The formatted text.
        /// </returns>
        HW_EXPORT WideString DisplayText( ) const;
        /// <summary>
        /// Gets the mask text with the requested prompt and literal inclusion.
        /// </summary>
        /// <param name="format">
        /// The prompt and literal inclusion mode.
        /// </param>
        /// <returns>
        /// The formatted text in mask order.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The format value is not recognized.
        /// </exception>
        HW_EXPORT WideString FormattedText( MaskFormat format ) const;
        /// <summary>
        /// Gets the character displayed for empty editable positions.
        /// </summary>
        /// <returns>
        /// The prompt character, initially underscore.
        /// </returns>
        wchar_t PromptChar( ) const noexcept { return promptChar_; }
        /// <summary>
        /// Changes the character displayed for empty editable positions.
        /// </summary>
        /// <param name="value">
        /// A printable, non-surrogate UTF-16 code unit.
        /// </param>
        /// <remarks>
        /// Changing the prompt does not change the stored value. The ResetOnPrompt
        /// setting determines whether entering the prompt clears an editable position.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The character is a control character or surrogate.
        /// </exception>
        HW_EXPORT void SetPromptChar( wchar_t value );
        /// <summary>
        /// Gets whether entering the prompt clears an editable position.
        /// </summary>
        /// <returns>
        /// True when prompt input resets a position.
        /// </returns>
        bool ResetOnPrompt( ) const noexcept { return resetOnPrompt_; }
        /// <summary>
        /// Controls whether entering the prompt clears an editable position.
        /// </summary>
        /// <param name="value">
        /// True to clear a position; false to validate the prompt as ordinary input.
        /// </param>
        void SetResetOnPrompt( bool value ) noexcept { resetOnPrompt_ = value; }
        /// <summary>
        /// Gets whether entering a space clears an editable position.
        /// </summary>
        /// <returns>
        /// True when a space resets a position.
        /// </returns>
        bool ResetOnSpace( ) const noexcept { return resetOnSpace_; }
        /// <summary>
        /// Controls whether entering a space clears an editable position.
        /// </summary>
        /// <param name="value">
        /// True to clear a position; false to validate a space as ordinary input.
        /// </param>
        void SetResetOnSpace( bool value ) noexcept { resetOnSpace_ = value; }
        /// <summary>
        /// Gets whether a matching input literal is consumed instead of treated as data.
        /// </summary>
        /// <returns>
        /// True when matching literals are consumed; the default is true.
        /// </returns>
        bool SkipLiterals( ) const noexcept { return skipLiterals_; }
        /// <summary>
        /// Controls whether matching input literals are consumed.
        /// </summary>
        /// <param name="value">
        /// True to consume matching literals; false to treat input as editable data.
        /// </param>
        void SetSkipLiterals( bool value ) noexcept { skipLiterals_ = value; }
        /// <summary>
        /// Tests whether all required positions have been filled.
        /// </summary>
        /// <returns>
        /// True if every required position is filled.
        /// </returns>
        HW_EXPORT bool MaskCompleted( ) const noexcept;
        /// <summary>
        /// Tests whether all editable positions, including optional ones, are filled.
        /// </summary>
        /// <returns>
        /// True if every editable position is filled.
        /// </returns>
        HW_EXPORT bool MaskFull( ) const noexcept;
        /// <summary>
        /// Gets whether editing is disabled.
        /// </summary>
        /// <returns>
        /// True when the editor is read-only.
        /// </returns>
        HW_EXPORT bool ReadOnly( ) const;
        /// <summary>
        /// Enables or disables user editing.
        /// </summary>
        /// <param name="value">
        /// True to disable user editing.
        /// </param>
        HW_EXPORT void SetReadOnly( bool value );
        /// <summary>
        /// Focuses the native editor.
        /// </summary>
        /// <returns>
        /// The previously focused window, or null.
        /// </returns>
        HW_EXPORT HWND FocusEditor( ) const;
        /// <summary>
        /// Gets the editor selection in displayed character positions.
        /// </summary>
        /// <returns>
        /// The selected range.
        /// </returns>
        HW_EXPORT Range Selection( ) const;
        /// <summary>
        /// Sets the editor selection in displayed character positions.
        /// </summary>
        /// <param name="selection">
        /// The range to select.
        /// </param>
        HW_EXPORT void SetSelection( const Range& selection );
        /// <summary>
        /// Replaces the selected positions with validated input.
        /// </summary>
        /// <param name="text">
        /// Unformatted or literal-containing text, using the same rules as SetValue.
        /// </param>
        /// <returns>
        /// True if all input was accepted; false leaves the value and selection
        /// unchanged.
        /// </returns>
        HW_EXPORT bool ReplaceSelection( const WideString& text );
        /// <summary>
        /// Occurs when entered positions change, including when a new mask clears them.
        /// </summary>
        /// <remarks>
        /// If a synchronous editor callback changes the value again, the superseded outer
        /// update does not raise an additional notification.
        /// </remarks>
        Harlinn::Common::Core::Signal<void( MaskedTextBox* sender )> OnValueChanged;
        /// <summary>
        /// Occurs when input is rejected or a clipboard operation fails.
        /// </summary>
        Harlinn::Common::Core::Signal<void( MaskedTextBox* sender )> OnMaskInputRejected;
    };

    /// <summary>
    /// An integer editor with native increment and decrement buttons.
    /// </summary>
    /// <remarks>
    /// This initial implementation supports signed 32-bit integers, not decimal values,
    /// localized number formats, hexadecimal notation, or accelerated increments.
    /// The editor is owned by this control; do not reparent or modify its child controls.
    /// Input consists of ASCII digits with an optional leading sign and no whitespace.
    /// Pending text is committed on focus loss, Enter, or before stepping. The editor
    /// steps once per mouse-wheel notch, accumulating partial notches. Invalid input is
    /// reverted and reported by OnInvalidInput. Uncommitted text is not retained across
    /// native window destruction. Subclassing is not supported.
    /// </remarks>
    class NumericUpDown : public Panel
    {
        class Editor : public TextBox
        {
            NumericUpDown& owner_;
        protected:
            void HandleMessage( Message& message ) override;
        public:
            explicit Editor( NumericUpDown& owner );
        };
        Editor editor_;
        HWND buttons_ = nullptr;
        int minimum_ = 0;
        int maximum_ = 100;
        int value_ = 0;
        int increment_ = 1;
        int wheelDelta_ = 0;
        bool destroying_ = false;
        std::uint64_t valueRevision_ = 0;
        HW_EXPORT void UpdateEditor( );
        HW_EXPORT void Step( bool up );
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs an integer editor with range zero through one hundred.
        /// </summary>
        HW_EXPORT NumericUpDown( );

        /// <summary>
        /// Destroys the editor and its native buttons.
        /// </summary>
        HW_EXPORT ~NumericUpDown( ) override;

        /// <summary>
        /// Gets the minimum permitted value.
        /// </summary>
        /// <returns>
        /// The inclusive minimum.
        /// </returns>
        int Minimum( ) const noexcept { return minimum_; }

        /// <summary>
        /// Gets the maximum permitted value.
        /// </summary>
        /// <returns>
        /// The inclusive maximum.
        /// </returns>
        int Maximum( ) const noexcept { return maximum_; }

        /// <summary>
        /// Changes the range and clamps the current value if necessary.
        /// </summary>
        /// <param name="minimum">
        /// The inclusive minimum.
        /// </param>
        /// <param name="maximum">
        /// The inclusive maximum, not smaller than the minimum.
        /// </param>
        /// <remarks>
        /// Any pending editor text is discarded.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The range is reversed.
        /// </exception>
        HW_EXPORT void SetRange( int minimum, int maximum );

        /// <summary>
        /// Gets the last committed value.
        /// </summary>
        /// <returns>
        /// The committed value. Pending editor text is not parsed.
        /// </returns>
        int Value( ) const noexcept { return value_; }

        /// <summary>
        /// Sets the value, discarding pending editor text.
        /// </summary>
        /// <param name="value">
        /// A value within the current range.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The value is outside the range.
        /// </exception>
        HW_EXPORT void SetValue( int value );

        /// <summary>
        /// Gets whether direct text editing is disabled.
        /// </summary>
        /// <returns>
        /// True when the text editor is read-only.
        /// </returns>
        HW_EXPORT bool ReadOnly( ) const;

        /// <summary>
        /// Enables or disables direct text editing.
        /// </summary>
        /// <param name="value">
        /// True to disable text editing; the buttons and arrow keys remain usable.
        /// </param>
        HW_EXPORT void SetReadOnly( bool value );

        /// <summary>
        /// Sets keyboard focus to the numeric text editor.
        /// </summary>
        /// <returns>
        /// The previously focused window, or null if there was none.
        /// </returns>
        /// <remarks>
        /// Creates the native control if necessary. Focus remains subject to normal
        /// Windows visibility, enablement, and thread restrictions.
        /// </remarks>
        HW_EXPORT HWND FocusEditor( ) const;

        /// <summary>
        /// Gets the selected range in the numeric text editor.
        /// </summary>
        /// <returns>
        /// The selection's start and end character positions.
        /// </returns>
        HW_EXPORT Range Selection( ) const;

        /// <summary>
        /// Selects a range in the numeric text editor.
        /// </summary>
        /// <param name="selection">
        /// The character range to select, clamped by the native editor.
        /// </param>
        HW_EXPORT void SetSelection( const Range& selection );

        /// <summary>
        /// Selects all text in the numeric editor.
        /// </summary>
        HW_EXPORT void SelectAll( );

        /// <summary>
        /// Gets the amount used for each step.
        /// </summary>
        /// <returns>
        /// The positive increment.
        /// </returns>
        int Increment( ) const noexcept { return increment_; }

        /// <summary>
        /// Sets the amount used for each step.
        /// </summary>
        /// <param name="value">
        /// A positive increment.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The increment is not positive.
        /// </exception>
        HW_EXPORT void SetIncrement( int value );

        /// <summary>
        /// Commits the editor text, clamping valid integers to the range.
        /// </summary>
        /// <returns>
        /// True for valid signed 32-bit input; false if invalid input was reverted.
        /// </returns>
        HW_EXPORT bool CommitEdit( );

        /// <summary>
        /// Commits pending text and increases the value by one increment.
        /// </summary>
        HW_EXPORT void UpButton( );

        /// <summary>
        /// Commits pending text and decreases the value by one increment.
        /// </summary>
        HW_EXPORT void DownButton( );

        /// <summary>
        /// Occurs after the committed value changes.
        /// </summary>
        /// <remarks>
        /// If a synchronous editor callback changes the value again, the superseded outer
        /// update does not raise an additional notification.
        /// </remarks>
        Harlinn::Common::Core::Signal<void( NumericUpDown* sender )> OnValueChanged;

        /// <summary>
        /// Occurs after invalid editor text has been reverted.
        /// </summary>
        Harlinn::Common::Core::Signal<void( NumericUpDown* sender )> OnInvalidInput;
    };

    /// <summary>
    /// Displays and navigates a collection of text values using an editor and spin
    /// buttons.
    /// </summary>
    /// <remarks>
    /// Items retain insertion order. Up moves toward the first item, and down moves
    /// toward the last. Editable text is matched exactly and case-sensitively on
    /// commit; unmatched text clears the selection and remains visible until another
    /// item is selected. On native-window recreation, pending text is replaced by the
    /// selected item unless new editor text was explicitly supplied while offline.
    /// Sorting, autocomplete, and object-valued items are not supported. Do not
    /// reparent the owned editor. Subclassing an existing native window is not
    /// supported.
    /// </remarks>
    class DomainUpDown : public Panel
    {
        class Editor : public TextBox
        {
            DomainUpDown& owner_;
        protected:
            void HandleMessage( Message& message ) override;
        public:
            explicit Editor( DomainUpDown& owner );
        };
        Editor editor_;
        std::vector<WideString> items_;
        HWND buttons_ = nullptr;
        int selectedIndex_ = -1;
        int wheelDelta_ = 0;
        std::uint64_t selectionRevision_ = 0;
        bool wrap_ = false;
        bool resetEditorOnCreate_ = false;
        bool destroying_ = false;
        HW_EXPORT void UpdateEditor( );
        HW_EXPORT void Step( bool up );
    protected:
        HW_EXPORT bool DoLayoutChildren( const RECT& clientBounds ) override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnNotify( Message& message ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
    public:
        using Base = Panel;

        /// <summary>
        /// Constructs an empty domain editor.
        /// </summary>
        HW_EXPORT DomainUpDown( );
        /// <summary>
        /// Destroys the editor and native buttons.
        /// </summary>
        HW_EXPORT ~DomainUpDown( ) override;
        /// <summary>
        /// Gets the number of items.
        /// </summary>
        /// <returns>
        /// The item count.
        /// </returns>
        size_t ItemCount( ) const noexcept { return items_.size( ); }
        /// <summary>
        /// Gets a copy of an item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <returns>
        /// The item text.
        /// </returns>
        /// <exception cref="std::out_of_range">
        /// The index is not valid.
        /// </exception>
        HW_EXPORT WideString ItemAt( size_t index ) const;
        /// <summary>
        /// Replaces the text of an existing item.
        /// </summary>
        /// <param name="index">
        /// The zero-based item index.
        /// </param>
        /// <param name="text">
        /// The replacement text, which must not contain embedded null characters.
        /// </param>
        /// <remarks>
        /// Changing the selected item replaces pending editor text without changing the
        /// selected index. An unchanged value leaves pending editor text untouched.
        /// The replacement itself does not raise OnSelectedItemChanged.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The index is not valid.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The selected item's editor text could not be updated.
        /// </exception>
        HW_EXPORT void SetItemAt( size_t index, const WideString& text );
        /// <summary>
        /// Appends an item without changing the selection.
        /// </summary>
        /// <param name="text">
        /// The item text, which must not contain embedded null characters.
        /// </param>
        HW_EXPORT void AddItem( const WideString& text );
        /// <summary>
        /// Inserts an item at the specified position.
        /// </summary>
        /// <param name="index">
        /// The zero-based insertion position, from zero through the item count.
        /// </param>
        /// <param name="text">
        /// The item text, which must not contain embedded null characters.
        /// </param>
        /// <remarks>
        /// Insertion before or at the selected index preserves the selected item and
        /// pending editor text, shifts the index, and raises OnSelectedItemChanged.
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// The insertion position exceeds the item count.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The item text contains an embedded null character.
        /// </exception>
        /// <exception cref="std::length_error">
        /// The item count has reached its limit.
        /// </exception>
        HW_EXPORT void InsertItem( size_t index, const WideString& text );
        /// <summary>
        /// Removes an item, clearing the selection if it was selected.
        /// </summary>
        /// <param name="index">
        /// The zero-based index to remove.
        /// </param>
        HW_EXPORT void RemoveAt( size_t index );
        /// <summary>
        /// Removes all items and clears the selection and editor text.
        /// </summary>
        HW_EXPORT void ClearItems( );
        /// <summary>
        /// Gets the selected item index.
        /// </summary>
        /// <returns>
        /// The zero-based index, or minus one if no item is selected.
        /// </returns>
        int SelectedIndex( ) const noexcept { return selectedIndex_; }
        /// <summary>
        /// Selects an item, discarding pending editor text.
        /// </summary>
        /// <param name="index">
        /// A valid zero-based index, or minus one to clear the selection.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The index is outside the permitted range.
        /// </exception>
        HW_EXPORT void SetSelectedIndex( int index );
        /// <summary>
        /// Gets a copy of the selected item.
        /// </summary>
        /// <returns>
        /// The selected text, or an empty optional if no item is selected.
        /// </returns>
        HW_EXPORT std::optional<WideString> SelectedItem( ) const;
        /// <summary>
        /// Selects the first item equal to the specified text.
        /// </summary>
        /// <param name="value">
        /// The item text, or an empty optional to clear the selection.
        /// </param>
        /// <remarks>
        /// Matching is exact and case-sensitive. If no item matches, the selection and
        /// editor text are unchanged. Selecting an item discards pending editor text.
        /// </remarks>
        HW_EXPORT void SetSelectedItem( const std::optional<WideString>& value );
        /// <summary>
        /// Gets whether stepping wraps at either end of the item list.
        /// </summary>
        /// <returns>
        /// True when wrapping is enabled.
        /// </returns>
        bool Wrap( ) const noexcept { return wrap_; }
        /// <summary>
        /// Enables or disables wrapping.
        /// </summary>
        /// <param name="value">
        /// True to wrap at either end.
        /// </param>
        void SetWrap( bool value ) noexcept { wrap_ = value; }
        /// <summary>
        /// Gets whether direct text editing is disabled.
        /// </summary>
        /// <returns>
        /// True if the editor is read-only.
        /// </returns>
        HW_EXPORT bool ReadOnly( ) const;
        /// <summary>
        /// Enables or disables direct text editing; navigation remains available.
        /// </summary>
        /// <param name="value">
        /// True to disable text editing.
        /// </param>
        HW_EXPORT void SetReadOnly( bool value );
        /// <summary>
        /// Focuses the native text editor.
        /// </summary>
        /// <returns>
        /// The previously focused window, or null.
        /// </returns>
        HW_EXPORT HWND FocusEditor( ) const;
        /// <summary>
        /// Gets the current editor text, including uncommitted text.
        /// </summary>
        /// <returns>
        /// The editor text.
        /// </returns>
        HW_EXPORT WideString EditorText( ) const;
        /// <summary>
        /// Changes the editor text without committing the selection.
        /// </summary>
        /// <param name="text">
        /// Text without embedded null characters.
        /// </param>
        /// <returns>
        /// True if the text was set successfully.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT bool SetEditorText( const WideString& text );
        /// <summary>
        /// Gets the selected range in the editor.
        /// </summary>
        /// <returns>
        /// The selection's start and end character positions.
        /// </returns>
        HW_EXPORT Range Selection( ) const;
        /// <summary>
        /// Selects a range of editor text.
        /// </summary>
        /// <param name="selection">
        /// The character range, clamped by the native editor.
        /// </param>
        HW_EXPORT void SetSelection( const Range& selection );
        /// <summary>
        /// Selects all editor text.
        /// </summary>
        HW_EXPORT void SelectAll( );
        /// <summary>
        /// Matches editor text to an exactly equal item, preserving an existing match.
        /// </summary>
        /// <returns>
        /// True if an item matched; false if the text is unmatched.
        /// </returns>
        HW_EXPORT bool CommitEdit( );
        /// <summary>
        /// Commits text and moves toward the first item.
        /// </summary>
        HW_EXPORT void UpButton( );
        /// <summary>
        /// Commits text and moves toward the last item.
        /// </summary>
        HW_EXPORT void DownButton( );
        /// <summary>
        /// Occurs when the selected index changes.
        /// </summary>
        /// <remarks>
        /// A synchronous editor callback that changes the selection supersedes the outer
        /// update, which does not raise an additional notification.
        /// </remarks>
        Harlinn::Common::Core::Signal<void( DomainUpDown* sender )> OnSelectedItemChanged;
    };

    /// <summary>
    /// A native multiline rich-text editor with RTF import and export.
    /// </summary>
    /// <remarks>
    /// RTF, selection and formatting operations create the native window if necessary.
    /// The document is preserved across native window destruction and recreation;
    /// undo and redo history is not preserved. Subclassing existing windows is not
    /// supported. The Rich Edit parser determines which RTF constructs are supported.
    /// </remarks>
    class RichTextBox : public Control
    {
        std::string savedRtf_;
        bool hasSavedRtf_ = false;
        bool readOnly_ = false;
        HW_EXPORT std::string ReadRtf( HWND handle, bool selection = false ) const;
        HW_EXPORT void WriteRtf( HWND handle, const std::string& value, bool selection = false );
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT DWORD GetStyle( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
    public:
        using Base = Control;

        /// <summary>
        /// Constructs a multiline rich-text editor.
        /// </summary>
        HW_EXPORT RichTextBox( );

        /// <summary>
        /// Gets the complete document as RTF bytes.
        /// </summary>
        /// <returns>
        /// The RTF representation generated by the native editor.
        /// </returns>
        /// <exception cref="std::runtime_error">
        /// The native editor could not stream the document.
        /// </exception>
        HW_EXPORT std::string Rtf( ) const;

        /// <summary>
        /// Replaces the document with RTF bytes.
        /// </summary>
        /// <param name="value">
        /// An RTF document beginning with the RTF header, without embedded null bytes.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The input does not start with the RTF header or contains a null byte.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native editor could not stream the document.
        /// </exception>
        /// <remarks>
        /// The native parser may accept incomplete RTF or discard unsupported formatting.
        /// A streaming error can leave the native document partially modified.
        /// </remarks>
        HW_EXPORT void SetRtf( const std::string& value );

        /// <summary>
        /// Gets the selected content as an RTF document.
        /// </summary>
        /// <returns>
        /// The native editor's RTF representation of the selection.
        /// </returns>
        /// <remarks>
        /// Selecting to the native end-of-document position can include the final
        /// paragraph mark, which may insert a newline when the RTF is imported.
        /// </remarks>
        /// <exception cref="std::runtime_error">
        /// The native editor could not stream the selection.
        /// </exception>
        HW_EXPORT std::string SelectedRtf( ) const;

        /// <summary>
        /// Replaces the selection with formatted RTF content.
        /// </summary>
        /// <param name="value">
        /// An RTF document beginning with the RTF header, without embedded null bytes.
        /// </param>
        /// <remarks>
        /// The native parser may accept incomplete RTF or discard unsupported formatting.
        /// The native text limit can truncate the replacement, and a streaming error can
        /// leave the document partially modified.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The input does not start with the RTF header or contains a null byte.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native editor could not stream the selection.
        /// </exception>
        HW_EXPORT void SetSelectedRtf( const std::string& value );

        /// <summary>
        /// Gets whether the native editor can undo an operation.
        /// </summary>
        /// <returns>
        /// True when undo is available.
        /// </returns>
        HW_EXPORT bool CanUndo( ) const;

        /// <summary>
        /// Undoes the most recent undoable operation.
        /// </summary>
        /// <returns>
        /// True when an operation was undone.
        /// </returns>
        HW_EXPORT bool Undo( );

        /// <summary>
        /// Gets whether the native editor can redo an operation.
        /// </summary>
        /// <returns>
        /// True when redo is available.
        /// </returns>
        HW_EXPORT bool CanRedo( ) const;

        /// <summary>
        /// Redoes the most recently undone operation.
        /// </summary>
        /// <returns>
        /// True when an operation was redone.
        /// </returns>
        HW_EXPORT bool Redo( );

        /// <summary>
        /// Clears the native undo and redo history.
        /// </summary>
        HW_EXPORT void ClearUndo( );

        /// <summary>
        /// Gets the selected range in native rich-edit character positions.
        /// </summary>
        /// <returns>
        /// The selection's start and end positions.
        /// </returns>
        /// <remarks>
        /// Positions use the native rich-edit representation, where a paragraph break
        /// occupies one position. These positions are not offsets into Text().
        /// </remarks>
        HW_EXPORT Range Selection( ) const;

        /// <summary>
        /// Selects a range using native rich-edit character positions.
        /// </summary>
        /// <param name="selection">
        /// The range to select. Positions beyond the document are clamped by the editor.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// A position exceeds the native signed character-position limit.
        /// </exception>
        HW_EXPORT void SetSelection( const Range& selection );

        /// <summary>
        /// Selects the entire document.
        /// </summary>
        HW_EXPORT void SelectAll( );

        /// <summary>
        /// Gets the selected plain text from the native editor.
        /// </summary>
        /// <returns>
        /// The selected text, using native rich-edit paragraph separators.
        /// </returns>
        /// <exception cref="std::runtime_error">
        /// The editor could not retrieve the selection.
        /// </exception>
        HW_EXPORT WideString SelectedText( ) const;

        /// <summary>
        /// Replaces the selected text and makes the replacement undoable.
        /// </summary>
        /// <param name="text">
        /// Replacement text without embedded null characters.
        /// </param>
        /// <remarks>
        /// The native text limit may truncate the replacement.
        /// </remarks>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT void SetSelectedText( const WideString& text );

        /// <summary>
        /// Gets whether the selection has bold character formatting.
        /// </summary>
        /// <returns>
        /// True or false when the formatting is uniform; an empty value when it is mixed.
        /// </returns>
        HW_EXPORT std::optional<bool> SelectionBold( ) const;

        /// <summary>
        /// Applies or removes bold formatting from the selection or insertion point.
        /// </summary>
        /// <param name="value">
        /// True to apply bold formatting.
        /// </param>
        /// <exception cref="std::runtime_error">
        /// The native editor could not apply the formatting.
        /// </exception>
        HW_EXPORT void SetSelectionBold( bool value );

        /// <summary>
        /// Gets whether user editing is disabled.
        /// </summary>
        /// <returns>
        /// True when the editor is read-only.
        /// </returns>
        HW_EXPORT bool ReadOnly( ) const;

        /// <summary>
        /// Enables or disables user editing without preventing programmatic changes.
        /// </summary>
        /// <param name="value">
        /// True to prevent user editing.
        /// </param>
        HW_EXPORT void SetReadOnly( bool value );
    };

    // --------------------------------------------------------------------
    // MemoEdit
    // --------------------------------------------------------------------
    class MemoEdit : public TextEdit
    {
    public:
        using Base=TextEdit;
        HW_EXPORT MemoEdit( );

        HW_EXPORT int FirstVisibleLine( ) const;
        HW_EXPORT MemoEdit& AppendLine( const WideString& theText );
        HW_EXPORT MemoEdit& AppendLine( const wchar_t* theText );
    protected:
        HW_EXPORT virtual DWORD GetStyle( ) const;
        /*
        HW_EXPORT virtual WideString Text() const;
        protected:
        HW_EXPORT HLOCAL GetHandle() const;
        */
    };


    // --------------------------------------------------------------------
    // HotKey
    // --------------------------------------------------------------------
    class HotKey : public TextEditBase
    {
    public:
        using Base=TextEditBase;
        HW_EXPORT HotKey( );

    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };


    /// <summary>
    /// Displays progress within an inclusive, nonnegative range.
    /// </summary>
    class ProgressBar : public Control
    {
        int minimum_ = 0;
        int maximum_ = 100;
        int value_ = 0;
        int step_ = 10;
        HW_EXPORT void ApplyRange( );
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
    public:
        using Base = Control;

        /// <summary>
        /// Constructs a progress bar with a range of 0 to 100 and a step of 10.
        /// </summary>
        HW_EXPORT ProgressBar( );

        /// <summary>
        /// Gets the minimum value.
        /// </summary>
        /// <returns>
        /// The inclusive minimum.
        /// </returns>
        HW_EXPORT int Minimum( ) const;

        /// <summary>
        /// Sets the minimum and adjusts the maximum and value if necessary.
        /// </summary>
        /// <param name="value">
        /// A nonnegative minimum.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The minimum is negative.
        /// </exception>
        HW_EXPORT void SetMinimum( int value );

        /// <summary>
        /// Gets the maximum value.
        /// </summary>
        /// <returns>
        /// The inclusive maximum.
        /// </returns>
        HW_EXPORT int Maximum( ) const;

        /// <summary>
        /// Sets the maximum and adjusts the minimum and value if necessary.
        /// </summary>
        /// <param name="value">
        /// A nonnegative maximum.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The maximum is negative.
        /// </exception>
        HW_EXPORT void SetMaximum( int value );

        /// <summary>
        /// Gets the current progress value.
        /// </summary>
        /// <returns>
        /// The current value.
        /// </returns>
        HW_EXPORT int Value( ) const;

        /// <summary>
        /// Sets the current progress value.
        /// </summary>
        /// <param name="value">
        /// A value within the current range.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The value is outside the current range.
        /// </exception>
        HW_EXPORT void SetValue( int value );

        /// <summary>
        /// Gets the increment used by PerformStep.
        /// </summary>
        /// <returns>
        /// The signed step size.
        /// </returns>
        HW_EXPORT int Step( ) const;

        /// <summary>
        /// Sets the increment used by PerformStep.
        /// </summary>
        /// <param name="value">
        /// The signed step size.
        /// </param>
        HW_EXPORT void SetStep( int value );

        /// <summary>
        /// Changes the value by the specified amount, clamped to the current range.
        /// </summary>
        /// <param name="value">
        /// The signed amount to add.
        /// </param>
        HW_EXPORT void Increment( int value );

        /// <summary>
        /// Changes the value by the configured step, clamped to the current range.
        /// </summary>
        HW_EXPORT void PerformStep( );
    };

    /// <summary>
    /// A native slider control with an inclusive integer range.
    /// </summary>
    /// <remarks>
    /// User scroll notifications are reflected from the parent control. Keyboard
    /// increments default to one and five, and native changes are retained on managed
    /// handle recreation.
    /// </remarks>
    class TrackBar : public Control
    {
        int minimum_ = 0;
        int maximum_ = 10;
        int value_ = 0;
        int notifiedValue_ = 0;
        int smallChange_ = 1;
        int largeChange_ = 5;
        HW_EXPORT void ApplyRange( );
        HW_EXPORT void CaptureState( );
        HW_EXPORT void NotifyValueChanged( );
    protected:
        HW_EXPORT WindowClass* GetWindowClass( ) const override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
        HW_EXPORT void DoBeforeHandleDestroy( ) override;
        HW_EXPORT void DoOnDestroy( Message& message ) override;
        HW_EXPORT void DoOnReflectedScroll( Message& message ) override;
    public:
        using Base = Control;

        /// <summary>
        /// Constructs a slider with a range from zero to ten.
        /// </summary>
        HW_EXPORT TrackBar( );

        /// <summary>
        /// Gets the inclusive minimum value.
        /// </summary>
        /// <returns>
        /// The minimum value.
        /// </returns>
        HW_EXPORT int Minimum( ) const;

        /// <summary>
        /// Sets the minimum and adjusts the maximum and value if necessary.
        /// </summary>
        /// <param name="value">
        /// The inclusive minimum value.
        /// </param>
        HW_EXPORT void SetMinimum( int value );

        /// <summary>
        /// Gets the inclusive maximum value.
        /// </summary>
        /// <returns>
        /// The maximum value.
        /// </returns>
        HW_EXPORT int Maximum( ) const;

        /// <summary>
        /// Sets the maximum and adjusts the minimum and value if necessary.
        /// </summary>
        /// <param name="value">
        /// The inclusive maximum value.
        /// </param>
        HW_EXPORT void SetMaximum( int value );

        /// <summary>
        /// Gets the slider value.
        /// </summary>
        /// <returns>
        /// The current value.
        /// </returns>
        HW_EXPORT int Value( ) const;

        /// <summary>
        /// Sets the slider value.
        /// </summary>
        /// <param name="value">
        /// A value inside the current range.
        /// </param>
        /// <exception cref="std::out_of_range">
        /// The value is outside the current range.
        /// </exception>
        HW_EXPORT void SetValue( int value );

        /// <summary>
        /// Gets the increment used by the arrow keys.
        /// </summary>
        /// <returns>
        /// The nonnegative increment.
        /// </returns>
        HW_EXPORT int SmallChange( ) const;

        /// <summary>
        /// Sets the increment used by the arrow keys.
        /// </summary>
        /// <param name="value">
        /// The nonnegative increment.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The increment is negative.
        /// </exception>
        HW_EXPORT void SetSmallChange( int value );

        /// <summary>
        /// Gets the increment used by the Page Up and Page Down keys.
        /// </summary>
        /// <returns>
        /// The nonnegative increment.
        /// </returns>
        HW_EXPORT int LargeChange( ) const;

        /// <summary>
        /// Sets the increment used by the Page Up and Page Down keys.
        /// </summary>
        /// <param name="value">
        /// The nonnegative increment.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// The increment is negative.
        /// </exception>
        HW_EXPORT void SetLargeChange( int value );

        /// <summary>
        /// Occurs when the slider value changes through this API or a user scroll.
        /// </summary>
        Harlinn::Common::Core::Signal<void( TrackBar* sender )> OnValueChanged;

        /// <summary>
        /// Occurs when the parent receives a native scroll notification from this slider.
        /// </summary>
        Harlinn::Common::Core::Signal<void( TrackBar* sender )> OnScroll;
    };

    // --------------------------------------------------------------------
    // ScrollBar
    // --------------------------------------------------------------------
    class ScrollBar : public Control
    {
    public:
        using Base = Control;
        HW_EXPORT ScrollBar( );

    protected:
        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };

    // --------------------------------------------------------------------
    // HScrollBar
    // --------------------------------------------------------------------
    class HScrollBar : public ScrollBar
    {
    public:
        using Base=ScrollBar;
        HW_EXPORT HScrollBar( );
    protected:
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };

    // --------------------------------------------------------------------
    // VScrollBar
    // --------------------------------------------------------------------
    class VScrollBar : public ScrollBar
    {
    public:
        using Base=ScrollBar;
        HW_EXPORT VScrollBar( );
    protected:
        HW_EXPORT virtual DWORD GetStyle( ) const;
    };





    // --------------------------------------------------------------------
    // Timer
    // --------------------------------------------------------------------
    class Timer
    {
        TimeSpan interval_;
        bool enabled_;

        friend class TimerControl;
        class TimerControl : public Control
        {
            Timer& timer_;
            UINT_PTR timerId_;
            static UINT_PTR TimerID_;
            bool stoppingTimer_;
        public:
            using Base=Control;
            HW_EXPORT TimerControl( Timer& timer );

            HW_EXPORT virtual void HandleMessage( Message& message );

            HW_EXPORT void StopTimer( );
            HW_EXPORT void StartTimer( );
        protected:
            HW_EXPORT virtual DWORD GetStyle( ) const;
            HW_EXPORT virtual HWND CreateHandle( );
            HW_EXPORT virtual void DoBeforeHandleDestroy( );

        };

        std::unique_ptr<TimerControl> timerControl_;

    public:

        HW_EXPORT Timer( );

        HW_EXPORT TimeSpan Interval( ) const;
        HW_EXPORT Timer& SetInterval( const TimeSpan& interval );

        HW_EXPORT bool Enabled( ) const;
        HW_EXPORT Timer& SetEnabled( bool value = true );

        Harlinn::Common::Core::Signal<void( Timer* sender )> OnTick;
    protected:
        HW_EXPORT virtual void DoOnTick( );

    };

    enum class TreeViewStyles : unsigned short
    {
        HasButtons = TVS_HASBUTTONS,
        HasLines = TVS_HASLINES,
        LinesAtRoot = TVS_LINESATROOT,
        EditLabels = TVS_EDITLABELS,
        DisableDragDrom = TVS_DISABLEDRAGDROP,
        ShowSelectAlways = TVS_SHOWSELALWAYS,
        RtlReading = TVS_RTLREADING,
        NoToolTips = TVS_NOTOOLTIPS,
        CheckBoxes = TVS_CHECKBOXES,
        TrackSelect = TVS_TRACKSELECT,
        SingleExpand = TVS_SINGLEEXPAND,
        InfoTip = TVS_INFOTIP,
        FullRowSelect = TVS_FULLROWSELECT,
        NoScroll = TVS_NOSCROLL,
        NonEvenHeight = TVS_NONEVENHEIGHT,
        NoHorizontalScroll = TVS_NOHSCROLL
    };
    HCC_DEFINE_ENUM_FLAG_OPERATORS( TreeViewStyles, unsigned short );

    class TreeViewItem;
    /// <summary>
    /// Displays a native hierarchical tree control.
    /// </summary>
    /// <remarks>
    /// Nodes are stored by the native control and do not survive managed handle
    /// recreation. TreeViewItem objects are non-owning references to those nodes.
    /// </remarks>
    class TreeView : public TreeEditBase
    {
        friend class TreeViewItem;
        struct NodeState
        {
            HTREEITEM handle = nullptr;
            bool valid = false;
        };
        size_t nodeGeneration_ = 0;
        std::vector<std::weak_ptr<NodeState>> nodeStates_;
        HW_EXPORT void InvalidateNodes( HWND window, HTREEITEM parent, bool includeParent );
        HW_EXPORT TreeViewItem InsertItem( HTREEITEM parent, const WideString& text );
    protected:
        HW_EXPORT void HandleMessage( Message& message ) override;
        HW_EXPORT void DoOnHandleCreated( ) override;
        HW_EXPORT void DoOnWindowSubClassed( ) override;
    public:

        using Base=TreeEditBase;

        HW_EXPORT TreeView( );
        HW_EXPORT ~TreeView( );

        HW_EXPORT virtual WindowClass* GetWindowClass( ) const;
        HW_EXPORT virtual DWORD GetStyle( ) const;

        /// <summary>
        /// Appends a root node to the tree, creating the native handle if necessary.
        /// </summary>
        /// <param name="theText">
        /// The node text, without embedded null characters.
        /// </param>
        /// <returns>
        /// An object representing the inserted node.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native control could not insert the node.
        /// </exception>
        HW_EXPORT TreeViewItem AddItem( const WideString& theText );
    };

    /// <summary>
    /// A non-owning reference to a native tree node.
    /// </summary>
    /// <remarks>
    /// The tree must outlive this object. Deleting the node or an ancestor, or
    /// destroying or recreating the tree's window, invalidates the reference and all
    /// its copies. Deletion requests invalidate affected references before the native
    /// operation runs, including when that operation fails. Constructed objects are
    /// unbound until returned by TreeView::AddItem or AddItem. Operations verify
    /// membership by traversing the tree, with linear worst-case cost.
    /// </remarks>
    class TreeViewItem
    {
        friend class TreeView;

        HTREEITEM handle_;
        TreeView& treeView_;
        WideString text_;
        HWND treeHandle_ = nullptr;
        size_t treeGeneration_ = 0;
        std::shared_ptr<TreeView::NodeState> nodeState_;
        HW_EXPORT HWND RequireNode( ) const;
    public:
        /// <summary>
        /// Constructs an unbound item associated with a tree.
        /// </summary>
        /// <param name="treeView">
        /// The tree that must outlive this object.
        /// </param>
        /// <param name="text">
        /// The item's initial text.
        /// </param>
        HW_EXPORT TreeViewItem( Windows::TreeView& treeView, const WideString& text );

        /// <summary>
        /// Appends a child node.
        /// </summary>
        /// <param name="text">
        /// The child text, without embedded null characters.
        /// </param>
        /// <returns>
        /// A non-owning reference to the inserted node.
        /// </returns>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT TreeViewItem AddItem( const WideString& text ) const;

        /// <summary>
        /// Gets the current native node text.
        /// </summary>
        /// <returns>
        /// The text of the node.
        /// </returns>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        HW_EXPORT WideString Text( ) const;

        /// <summary>
        /// Sets the native node text.
        /// </summary>
        /// <param name="text">
        /// The new text, without embedded null characters.
        /// </param>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        /// <exception cref="std::invalid_argument">
        /// The text contains an embedded null character.
        /// </exception>
        HW_EXPORT void SetText( const WideString& text );

        /// <summary>
        /// Gets whether the node is expanded.
        /// </summary>
        /// <returns>
        /// True when its children are expanded.
        /// </returns>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        HW_EXPORT bool Expanded( ) const;

        /// <summary>
        /// Expands or collapses the node.
        /// </summary>
        /// <param name="expanded">
        /// True to expand; false to collapse.
        /// </param>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native control could not change the expansion state.
        /// </exception>
        HW_EXPORT void SetExpanded( bool expanded );

        /// <summary>
        /// Gets whether this node is selected.
        /// </summary>
        /// <returns>
        /// True when this node is the current selection.
        /// </returns>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        HW_EXPORT bool Selected( ) const;

        /// <summary>
        /// Selects this node, replacing the current selection.
        /// </summary>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native control did not select the node.
        /// </exception>
        HW_EXPORT void Select( );

        /// <summary>
        /// Removes this node and all its descendants from the tree.
        /// </summary>
        /// <remarks>
        /// All references to the removed nodes become invalid.
        /// </remarks>
        /// <exception cref="std::logic_error">
        /// This item is unbound or its native node no longer exists.
        /// </exception>
        /// <exception cref="std::runtime_error">
        /// The native control could not remove the node.
        /// </exception>
        HW_EXPORT void Remove( );
    protected:
        const Windows::TreeView& TreeView( ) const
        {
            return treeView_;
        }
    };

}

#endif
