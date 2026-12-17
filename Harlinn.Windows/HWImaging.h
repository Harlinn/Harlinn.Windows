#pragma once
#ifndef __HWIMAGING_H__
#define __HWIMAGING_H__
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

#include <HWDef.h>
#include <HWHandles.h>
#include <HCCError.h>
#include <HCCString.h>
#include <HCCComImpl.h>
#include <limits>

namespace Harlinn::Windows
{
    class Control;
    class BitmapHandle;
    using Unknown = Common::Core::Unknown;
}

namespace Harlinn::Windows::Graphics
{
    namespace Imaging
    {




#define HW_IMAGING_STANDARD_METHODS_IMPL( classType, baseClassType , interfaceType, baseInterfaceType ) \
    public: \
    typedef interfaceType InterfaceType; \
    typedef baseInterfaceType BaseInterfaceType; \
    private: \
     InterfaceType * GetInterface() const { if(!unknown_) { ThrowNoInterface(); } return reinterpret_cast< InterfaceType *>( unknown_ ); } \
    public: \
    classType () \
     : baseClassType ( ) \
     {} \
    explicit classType (interfaceType * theInterface, bool addref = false ) \
     : baseClassType ( reinterpret_cast< baseInterfaceType *>( theInterface ), addref ) \
     {} \
    protected: \
    classType (REFIID iid, const Unknown& theUnknown, bool throwIfNoInterface = true ) \
     : baseClassType ( iid, reinterpret_cast< const baseClassType & > (theUnknown), throwIfNoInterface ) \
     { } \
    public: \
    classType ( const Unknown& theUnknown, bool throwIfNoInterface = true ) \
     : baseClassType ( __uuidof(interfaceType), reinterpret_cast< const baseClassType & > (theUnknown), throwIfNoInterface ) \
     { } \
    classType ( ImagingFactory* theFactory, interfaceType * theInterface ) \
     : baseClassType ( theFactory, reinterpret_cast< baseInterfaceType *>( theInterface ) ) \
     { } \
    classType (const classType & other) \
     : baseClassType ( reinterpret_cast< const baseClassType & > (other) ) \
     { } \
    classType (classType && other) noexcept \
     : baseClassType ( reinterpret_cast< baseClassType && >( other ) ) \
     { } \
    classType & operator = (const classType & other) \
     { \
       baseClassType :: operator = ( reinterpret_cast< const baseClassType & > (other) ); \
       return *this; \
     } \
    classType & operator = (classType && other) noexcept \
     { \
       baseClassType :: operator = ( reinterpret_cast< baseClassType && > (other) ); \
       return *this; \
     } \
    operator interfaceType * ( ) const\
     { \
       return reinterpret_cast< interfaceType * >( unknown_ ); \
     }


        typedef UINT32 Color;
        /// <summary>
        /// Represents a rectangle for Windows Imaging Component (WIC) API.
        /// </summary>
        class Rectangle
        {
            INT x;
            INT y;
            INT width;
            INT height;
        public:
            Rectangle( )
                : x( 0 ), y( 0 ), width( 0 ), height( 0 )
            {}

            Rectangle( const POINT& pt )
                : x( pt.x ), y( pt.y ), width( 0 ), height( 0 )
            {}

            Rectangle( const SIZE& size )
                : x( 0 ), y( 0 ), width( size.cx ), height( size.cy )
            {}

            Rectangle( const POINT& pt, const SIZE& size )
                : x( pt.x ), y( pt.y ), width( size.cx ), height( size.cy )
            {}

            int X( ) const
            {
                return x;
            }
            Rectangle& SetX( int theValue )
            {
                x = theValue;
                return *this;
            }
            int Y( ) const
            {
                return y;
            }
            Rectangle& SetY( int theValue )
            {
                y = theValue;
                return *this;
            }

            int Width( ) const
            {
                return width;
            }
            Rectangle& SetWidth( int theWidth )
            {
                width = theWidth;
                return *this;
            }
            int Height( ) const
            {
                return height;
            }
            Rectangle& SetHeight( int theValue )
            {
                height = theValue;
                return *this;
            }


            operator WICRect& ( )
            {
                return *( ( WICRect* )&x );
            }
            operator const WICRect& ( ) const
            {
                return *( ( WICRect* )&x );
            }

            //operator WICRect* () { return ((WICRect*)&x); }
            operator WICRect* ( ) const
            {
                return ( ( WICRect* )&x );
            }
        };


        class Size
        {
            UINT width;
            UINT height;
        public:
            Size( )
                : width( 0 ), height( 0 )
            {}


            Size( UINT theWidth, UINT theHeight )
                : width( theWidth ), height( theHeight )
            {}

            explicit Size( UINT theValue )
                : width( theValue ), height( theValue )
            {}

            Size( const POINT& pt )
                : width( UINT( pt.x ) ), height( UINT( pt.y ) )
            {}

            Size( const SIZE& size )
                : width( UINT( size.cx ) ), height( UINT( size.cy ) )
            {}

            Size( const Size& size )
                : width( size.width ), height( size.height )
            {}

            Size& operator = ( const SIZE& size )
            {
                width = UINT( size.cx );
                height = UINT( size.cy );
                return *this;
            }

            Size& operator = ( const POINT& pt )
            {
                width = UINT( pt.x );
                height = UINT( pt.y );
                return *this;
            }

            Size& operator = ( const Size& size )
            {
                width = size.width;
                height = size.height;
                return *this;
            }


            UINT Width( ) const
            {
                return width;
            }
            Size& SetWidth( UINT theWidth )
            {
                width = theWidth;
                return *this;
            }
            UINT Height( ) const
            {
                return height;
            }
            Size& SetHeight( UINT theValue )
            {
                height = theValue;
                return *this;
            }
            Size& Set( UINT theWidth, UINT theHeight )
            {
                width = theWidth;
                height = theHeight;
                return *this;
            }

        };


        class Resolution
        {
            double dpiX;
            double dpiY;
        public:
            Resolution( )
                : dpiX( 0.0 ), dpiY( 0.0 )
            {}

            Resolution( double x, double y )
                : dpiX( x ), dpiY( y )
            {}

            double X( ) const
            {
                return dpiX;
            }
            Resolution& SetX( double theValue )
            {
                dpiX = theValue;
                return *this;
            }
            double Y( ) const
            {
                return dpiY;
            }
            Resolution& SetY( double theValue )
            {
                dpiY = theValue;
                return *this;
            }
            Resolution& Set( double theXValue, double theYValue )
            {
                dpiX = theXValue;
                dpiY = theYValue;
                return *this;
            }

        };


        enum class ColorContextType
        {
            Uninitialized = 0,
            Profile = 0x1,
            ExifColorSpace = 0x2
        };

        enum class BitmapCreateCacheOption : DWORD
        {
            NoCache = 0,
            CacheOnDemand = 0x1,
            CacheOnLoad = 0x2
        };

        enum class DecodeOptions : DWORD
        {
            CacheOnDemand = 0,
            CacheOnLoad = 0x1
        };

        enum class BitmapEncoderCacheOption : DWORD
        {
            InMemory = 0,
            TempFile = 0x1,
            NoCache = 0x2
        };

        enum class ComponentType : DWORD
        {
            Decoder = 0x1,
            Encoder = 0x2,
            PixelFormatConverter = 0x4,
            MetadataReader = 0x8,
            MetadataWriter = 0x10,
            PixelFormat = 0x20,
            AllComponents = 0x3f
        };

        enum class ComponentEnumerateOptions : DWORD
        {
            Default = 0,
            Refresh = 0x1,
            Disabled = 0x80000000,
            Unsigned = 0x40000000,
            BuiltInOnly = 0x20000000
        };


        struct BitmapPattern
        {
            unsigned long long Position;
            unsigned long Length;
            BYTE* Pattern;
            BYTE* Mask;
            BOOL EndOfStream;
        };

        enum class BitmapInterpolationMode : DWORD
        {
            NearestNeighbor = 0,
            Linear = 0x1,
            Cubic = 0x2,
            Fant = 0x3
        };

        enum class BitmapPaletteType : DWORD
        {
            Custom = 0,
            MedianCut = 0x1,
            FixedBW = 0x2,
            FixedHalftone8 = 0x3,
            FixedHalftone27 = 0x4,
            FixedHalftone64 = 0x5,
            FixedHalftone125 = 0x6,
            FixedHalftone216 = 0x7,
            FixedWebPalette = WICBitmapPaletteTypeFixedHalftone216,
            FixedHalftone252 = 0x8,
            FixedHalftone256 = 0x9,
            FixedGray4 = 0xa,
            FixedGray16 = 0xb,
            FixedGray256 = 0xc
        };


        enum class BitmapDitherType : DWORD
        {
            None = 0,
            Solid = 0,
            Ordered4x4 = 0x1,
            Ordered8x8 = 0x2,
            Ordered16x16 = 0x3,
            Spiral4x4 = 0x4,
            Spiral8x8 = 0x5,
            DualSpiral4x4 = 0x6,
            DualSpiral8x8 = 0x7,
            ErrorDiffusion = 0x8
        };

        enum class BitmapAlphaChannelOption : DWORD
        {
            UseAlpha = 0,
            UsePremultipliedAlpha = 0x1,
            IgnoreAlpha = 0x2
        };

        enum class BitmapTransformOptions : DWORD
        {
            Rotate0 = 0,
            Rotate90 = 0x1,
            Rotate180 = 0x2,
            Rotate270 = 0x3,
            FlipHorizontal = 0x8,
            FlipVertical = 0x10
        };

        enum class BitmapLockFlags : DWORD
        {
            Read = 0x1,
            Write = 0x2,
        };

        enum class BitmapDecoderCapabilities : DWORD
        {
            SameEncoder = 0x1,
            CanDecodeAllImages = 0x2,
            CanDecodeSomeImages = 0x4,
            CanEnumerateMetadata = 0x8,
            CanDecodeThumbnail = 0x10
        };

        enum class ProgressOperation : DWORD
        {
            WICProgressOperationCopyPixels = 0x1,
            WICProgressOperationWritePixels = 0x2,
            WICProgressOperationAll = 0xffff
        };

        enum class WICProgressNotification : DWORD
        {
            Begin = 0x10000,
            End = 0x20000,
            Frequent = 0x40000,
            All = 0xffff0000
        };

        enum class ComponentSigning : DWORD
        {
            Signed = 0x1,
            Unsigned = 0x2,
            Safe = 0x4,
            Disabled = 0x80000000
        };

        enum class GifLogicalScreenDescriptorProperties : DWORD
        {
            Signature = 0x1,
            Width = 0x2,
            Height = 0x3,
            GlobalColorTableFlag = 0x4,
            ColorResolution = 0x5,
            SortFlag = 0x6,
            GlobalColorTableSize = 0x7,
            BackgroundColorIndex = 0x8,
            PixelAspectRatio = 0x9
        };

        enum class GifImageDescriptorProperties : DWORD
        {
            Left = 0x1,
            Top = 0x2,
            Width = 0x3,
            Height = 0x4,
            LocalColorTableFlag = 0x5,
            InterlaceFlag = 0x6,
            SortFlag = 0x7,
            LocalColorTableSize = 0x8
        };

        enum class GifGraphicControlExtensionProperties : DWORD
        {
            Disposal = 0x1,
            UserInputFlag = 0x2,
            TransparencyFlag = 0x3,
            Delay = 0x4,
            TransparentColorIndex = 0x5
        };

        enum class GifApplicationExtensionProperties : DWORD
        {
            Application = 0x1,
            Data = 0x2
        };

        enum class GifCommentExtensionProperties : DWORD
        {
            Text = 0x1
        };

        enum class JpegCommentProperties : DWORD
        {
            Text = 0x1
        };

        enum class JpegLuminanceProperties : DWORD
        {
            Table = 0x1
        };

        enum class JpegChrominanceProperties : DWORD
        {
            Table = 0x1
        };

        enum class EightBIMIptcProperties : DWORD
        {
            PString = 0,
            EmbeddedIPTC = 0x1,
        };

        enum class EightBIMResolutionInfoProperties : DWORD
        {
            PString = 0x1,
            HResolution = 0x2,
            HResolutionUnit = 0x3,
            WidthUnit = 0x4,
            VResolution = 0x5,
            VResolutionUnit = 0x6,
            HeightUnit = 0x7,
        };

        enum class EightBIMIptcDigestProperties : DWORD
        {
            PString = 0x1,
            IptcDigest = 0x2
        };

        enum class PngGamaProperties : DWORD
        {
            Gamma = 0x1
        };

        enum class PngBkgdProperties : DWORD
        {
            BackgroundColor = 0x1
        };

        enum class PngItxtProperties : DWORD
        {
            Keyword = 0x1,
            CompressionFlag = 0x2,
            LanguageTag = 0x3,
            TranslatedKeyword = 0x4,
            Text = 0x5
        };

        enum class PngChrmProperties : DWORD
        {
            WhitePointX = 0x1,
            WhitePointY = 0x2,
            RedX = 0x3,
            RedY = 0x4,
            GreenX = 0x5,
            GreenY = 0x6,
            BlueX = 0x7,
            BlueY = 0x8
        };

        enum class PngHistProperties : DWORD
        {
            Frequencies = 0x1
        };

        enum class PngIccpProperties : DWORD
        {
            ProfileName = 0x1,
            ProfileData = 0x2
        };

        enum class PngSrgbProperties : DWORD
        {
            RenderingIntent = 0x1
        };

        enum class PngTimeProperties : DWORD
        {
            Year = 0x1,
            Month = 0x2,
            Day = 0x3,
            Hour = 0x4,
            Minute = 0x5,
            Second = 0x6
        };

        enum class SectionAccessLevel : DWORD
        {
            Read = 0x1,
            ReadWrite = 0x3
        };

        enum class PixelFormatNumericRepresentation : DWORD
        {
            Unspecified = 0,
            Indexed = 0x1,
            UnsignedInteger = 0x2,
            SignedInteger = 0x3,
            Fixed = 0x4,
            Float = 0x5
        };

        struct ImageParameters
        {
            D2D1_PIXEL_FORMAT PixelFormat;
            FLOAT DpiX;
            FLOAT DpiY;
            FLOAT Top;
            FLOAT Left;
            UINT32 PixelWidth;
            UINT32 PixelHeight;
        };

        class BitmapSource;
        class ImagingFactory;
        class ImagingObject : public Unknown
        {
            ImagingFactory* factory_ = nullptr;
        protected:
            ImagingFactory* Factory( ) const
            {
                return factory_;
            }
        public:
            typedef Unknown Base;

            ImagingObject( )
                : Base( ),
                factory_( nullptr )
            {}
            explicit ImagingObject( IUnknown* theInterface, bool addref = false )
                : Base( reinterpret_cast< IUnknown* >( theInterface ), addref ),
                factory_( nullptr )
            {}

            ImagingObject( ImagingFactory* theFactory, IUnknown* theInterface )
                : Base( reinterpret_cast< IUnknown* >( theInterface ) ),
                factory_( theFactory )
            {}
        protected:
            ImagingObject( REFIID iid, const Unknown& theUnknown, bool throwIfNoInterface = true )
                : Base( iid, theUnknown, throwIfNoInterface )
            {}
        public:
            ImagingObject( const ImagingObject& other )
                : Base( reinterpret_cast< const Base& > ( other ) ),
                factory_( other.factory_ )
            {}
            ImagingObject( ImagingObject&& other ) noexcept
                : Base( reinterpret_cast< Base&& >( other ) ),
                factory_( other.factory_ )
            {
                other.factory_ = nullptr;
            }
            ImagingObject& operator = ( const ImagingObject& other )
            {
                Base :: operator = ( reinterpret_cast< const Base& > ( other ) );
                factory_ = other.factory_;
                return *this;
            }
            ImagingObject& operator = ( ImagingObject&& other ) noexcept
            {
                Base :: operator = ( reinterpret_cast< Base&& > ( other ) );
                std::swap( factory_, other.factory_ );
                return *this;
            }



        };

        /// <summary>
        /// Exposes methods for accessing and building a color table, primarily for indexed pixel formats.
        /// </summary>
        class Palette : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( Palette, ImagingObject, IWICPalette, IUnknown )

                HW_EXPORT const Palette& InitializePredefined( BitmapPaletteType ePaletteType, bool addTransparentColor ) const;

            HW_EXPORT const Palette& InitializeCustom( Color* pColors, UINT cCount ) const;
            HW_EXPORT const Palette& InitializeCustom( const std::vector< Color >& theColors ) const;
            HW_EXPORT const Palette& InitializeCustom( std::shared_ptr<const std::vector< Color >>& theColors ) const;

            HW_EXPORT const Palette& InitializeFromBitmap( const BitmapSource& theSurface, UINT cCount, bool addTransparentColor ) const;

            HW_EXPORT const Palette& InitializeFromPalette( const Palette& thePalette ) const;

            HW_EXPORT BitmapPaletteType Type( ) const;

            HW_EXPORT UINT GetColorCount( ) const;

            HW_EXPORT std::shared_ptr<std::vector< Color > > Colors( ) const;

            HW_EXPORT bool IsBlackWhite( ) const;
            HW_EXPORT bool IsGrayscale( ) const;
            HW_EXPORT bool HasAlpha( ) const;
        };


        class FormatConverter;
        class BitmapScaler;
        class BitmapClipper;
        class BitmapFlipRotator;
        class ColorTransform;
        class Bitmap;

        /// <summary>
        /// Exposes methods that refers to a source from which pixels are retrieved, but cannot be written back to.
        /// </summary>
        class BitmapSource : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapSource, ImagingObject, IWICBitmapSource, IUnknown )

            const BitmapSource& GetSize( UINT* puiWidth, UINT* puiHeight ) const;
            Size GetSize( ) const;
            const BitmapSource& GetPixelFormat( WICPixelFormatGUID* pPixelFormat ) const;
            WICPixelFormatGUID GetPixelFormat( ) const;
            const BitmapSource& GetResolution( double* pDpiX, double* pDpiY ) const;
            Resolution GetResolution( ) const;

            const BitmapSource& CopyPalette( Palette& theTargetPalette ) const;
            Palette CopyPalette( ) const;


            const BitmapSource& CopyPixels( Rectangle& rectangle, UINT bytePerStride, UINT bufferSize, BYTE* pbBuffer ) const;
            const BitmapSource& CopyPixels( UINT bytePerStride, UINT bufferSize, BYTE* pbBuffer ) const;

            FormatConverter Convert( REFGUID dstFormat, BitmapDitherType dither, const Palette& thePalette, double alphaThresholdPercent, BitmapPaletteType paletteTranslate ) const;
            FormatConverter Convert( REFGUID dstFormat ) const;
            FormatConverter Convert( ) const;
            BitmapScaler Scale( UINT uiWidth, UINT uiHeight, BitmapInterpolationMode mode = BitmapInterpolationMode::Fant ) const;
            BitmapScaler Scale( const Size& size, BitmapInterpolationMode mode = BitmapInterpolationMode::Fant ) const;
            BitmapClipper Clip( const Rectangle& reactangle ) const;
            BitmapFlipRotator Rotate( BitmapTransformOptions options ) const;
            Bitmap ToBitmap( ) const;

            BitmapHandle AsBitmapHandle( ) const;


        };

        /// <summary>
        /// Represents a BitmapSource that converts the image data from one 
        /// pixel format to another, handling dithering and halftoning to 
        /// indexed formats, palette translation and alpha thresholding.
        /// </summary>
        class FormatConverter : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( FormatConverter, BitmapSource, IWICFormatConverter, IWICBitmapSource )

            const FormatConverter& Initialize( const BitmapSource& theSource, REFGUID dstFormat, BitmapDitherType dither, const Palette& thePalette, double alphaThresholdPercent, BitmapPaletteType paletteTranslate ) const;
            const FormatConverter& Initialize( const BitmapSource& theSource, REFGUID dstFormat, double alphaThresholdPercent, BitmapPaletteType paletteTranslate ) const;

            bool CanConvert( REFGUID  srcPixelFormat, REFGUID  dstPixelFormat ) const;

        };

        /// <summary>
        /// Represents a resized version of the input bitmap using a resampling or filtering algorithm.
        /// </summary>
        class BitmapScaler : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapScaler, BitmapSource, IWICBitmapScaler, IWICBitmapSource )

            const BitmapScaler& Initialize( const BitmapSource& theSource, UINT uiWidth, UINT uiHeight, BitmapInterpolationMode mode = BitmapInterpolationMode::Fant ) const;
            const BitmapScaler& Initialize( const BitmapSource& theSource, const Size& theSize, BitmapInterpolationMode mode = BitmapInterpolationMode::Fant ) const;
        };

        /// <summary>
        /// Exposes methods that produce a clipped version of the input bitmap for a specified rectangular region of interest.
        /// </summary>
        class BitmapClipper : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapClipper, BitmapSource, IWICBitmapClipper, IWICBitmapSource )

            const BitmapClipper& Initialize( const BitmapSource& theSource, const Rectangle& reactangle ) const;

        };

        /// <summary>
        /// Exposes methods that produce a flipped (horizontal or vertical) 
        /// and/or rotated (by 90 degree increments) bitmap source. The flip 
        /// is done before the rotation.
        /// </summary>
        class BitmapFlipRotator : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapFlipRotator, BitmapSource, IWICBitmapFlipRotator, IWICBitmapSource )

            const BitmapFlipRotator& Initialize( const BitmapSource& theSource, BitmapTransformOptions options ) const;

        };

        /// <summary>
        /// Exposes methods that support the Lock method.
        /// </summary>
        class BitmapLock : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapLock, ImagingObject, IWICBitmapLock, IUnknown )

            const BitmapLock& GetSize( UINT* puiWidth, UINT* puiHeight ) const;
            Size GetSize( ) const;

            const BitmapLock& GetStride( UINT* pcbStride ) const;
            UINT GetStride( ) const;

            const BitmapLock& GetDataPointer( UINT* pcbBufferSize, BYTE** ppbData ) const;

            const BitmapLock& GetPixelFormat( GUID* pPixelFormat ) const;
            GUID GetPixelFormat( ) const;

        };

        /// <summary>
        /// Defines methods that add the concept of writeability and static 
        /// in-memory representations of bitmaps to BitmapSource.
        /// </summary>
        class Bitmap : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( Bitmap, BitmapSource, IWICBitmap, IWICBitmapSource )

            BitmapLock Lock( const Rectangle& lockRectangle, DWORD flags ) const;
            const Bitmap& SetPalette( const Palette& thePalette ) const;
            const Bitmap& SetResolution( double dpiX, double dpiY ) const;
            const Bitmap& SetResolution( const Resolution& resolution ) const;

        };

        /// <summary>
        /// Exposes methods for color management.
        /// </summary>
        class ColorContext : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ColorContext, ImagingObject, IWICColorContext, IUnknown )

            const ColorContext& InitializeFromFilename( LPCWSTR theFilename ) const;
            const ColorContext& InitializeFromFilename( const WideString& theFilename ) const;

            const ColorContext& InitializeFromMemory( const BYTE* theBuffer, UINT theBufferSize ) const;

            const ColorContext& InitializeFromExifColorSpace( UINT value ) const;

            ColorContextType GetType( ) const;

            const ColorContext& GetProfileBytes( UINT bufferSize, BYTE* pbBuffer, UINT* actualNumberOfBytesCopied ) const;

            UINT GetExifColorSpace( ) const;

        };

        /// <summary>
        /// Exposes methods that transforms a BitmapSource from one color context to another.
        /// </summary>
        class ColorTransform : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ColorTransform, BitmapSource, IWICColorTransform, IWICBitmapSource )

            const ColorTransform& Initialize( const BitmapSource& theBitmapSource, const ColorContext& theContextSource, const ColorContext& theContextDest, REFGUID pixelFmtDest ) const;

        };


        class MetadataQueryWriter;
        /// <summary>
        /// Exposes methods used for in-place metadata editing. A fast 
        /// metadata encoder enables you to add and remove metadata to 
        /// an image without having to fully re-encode the image.
        /// </summary>
        class FastMetadataEncoder : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( FastMetadataEncoder, ImagingObject, IWICFastMetadataEncoder, IUnknown )

            const FastMetadataEncoder& Commit( ) const;
            MetadataQueryWriter GetMetadataQueryWriter( ) const;

        };

        /// <summary>
        /// Represents a Windows Imaging Component (WIC) stream for 
        /// referencing imaging and metadata content.
        /// </summary>
        class Stream : public ImagingObject /*IStream*/
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( Stream, ImagingObject, IWICStream, IUnknown )

            const Stream& InitializeFromIStream( IStream* theStream ) const;
            const Stream& InitializeFromFilename( LPCWSTR theFileName, DWORD theDesiredAccess ) const;
            const Stream& InitializeFromMemory( BYTE* theBuffer, DWORD theBufferSize ) const;
            const Stream& InitializeFromIStreamRegion( IStream* theStream, unsigned long long theOffset, unsigned long long theMaxSize ) const;

        };

        /// <summary>
        /// Exposes methods that provide enumeration services for individual metadata items.
        /// </summary>
        class EnumMetadataItem : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( EnumMetadataItem, ImagingObject, IWICEnumMetadataItem, IUnknown )

            bool Next( ULONG celt,
                    PROPVARIANT* rgeltSchema,
                    PROPVARIANT* rgeltId,
                    PROPVARIANT* rgeltValue,
                    ULONG* pceltFetched ) const;

            const EnumMetadataItem& Skip( ULONG celt ) const;
            const EnumMetadataItem& Reset( ) const;
            EnumMetadataItem Clone( ) const;
        };

        /// <summary>
        /// Exposes methods for retrieving metadata blocks and items from a decoder or its image frames using a metadata query expression.
        /// </summary>
        class MetadataQueryReader : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( MetadataQueryReader, ImagingObject, IWICMetadataQueryReader, IUnknown )

            const MetadataQueryReader& GetContainerFormat( GUID* pguidContainerFormat ) const;
            GUID GetContainerFormat( ) const;

            const MetadataQueryReader& GetLocation( UINT cchMaxLength, WCHAR* wzNamespace, UINT* pcchActualLength ) const;
            WideString GetLocation( ) const;

            const MetadataQueryReader& GetMetadataByName( LPCWSTR wzName, PROPVARIANT* pvarValue ) const;
            const MetadataQueryReader& GetMetadataByName( const WideString& theName, PROPVARIANT* pvarValue ) const;


            EnumString GetEnumerator( ) const;

        };

        /// <summary>
        /// Exposes methods for setting or removing metadata blocks 
        /// and items to an encoder or its image frames using a 
        /// metadata query expression.
        /// </summary>
        class MetadataQueryWriter : public MetadataQueryReader
        {
        public:
            typedef MetadataQueryReader Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( MetadataQueryWriter, MetadataQueryReader, IWICMetadataQueryWriter, IWICMetadataQueryReader )

            const MetadataQueryWriter& SetMetadataByName( LPCWSTR wzName, const PROPVARIANT* pvarValue ) const;
            const MetadataQueryWriter& RemoveMetadataByName( LPCWSTR wzName ) const;
        };


        class BitmapFrameEncode;
        class BitmapEncoderInfo;
        /// <summary>
        /// Defines methods for setting an encoder's properties such as thumbnails, frames, and palettes.
        /// </summary>
        class BitmapEncoder : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapEncoder, ImagingObject, IWICBitmapEncoder, IUnknown )

            const BitmapEncoder& Initialize( IStream* theStream, BitmapEncoderCacheOption cacheOption ) const;

            const BitmapEncoder& GetContainerFormat( GUID* pguidContainerFormat ) const;
            GUID GetContainerFormat( ) const;

            BitmapEncoderInfo GetEncoderInfo( ) const;

            const BitmapEncoder& SetColorContexts( std::shared_ptr< std::vector<ColorContext> > colorContexts ) const;

            const BitmapEncoder& SetPalette( const Palette& thePalette ) const;

            const BitmapEncoder& SetThumbnail( const BitmapSource& theThumbnail ) const;

            const BitmapEncoder& SetPreview( const BitmapSource& thePreview ) const;

            BitmapFrameEncode CreateNewFrame( IPropertyBag2** ppIEncoderOptions ) const;
            BitmapFrameEncode CreateNewFrame( PropertyBag2& encoderOptions ) const;
            BitmapFrameEncode CreateNewFrame( ) const;

            const BitmapEncoder& Commit( ) const;

            MetadataQueryWriter GetMetadataQueryWriter( ) const;

        };

        /// <summary>
        /// Represents an encoder's individual image frames.
        /// </summary>
        class BitmapFrameEncode : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapFrameEncode, ImagingObject, IWICBitmapFrameEncode, IUnknown )

            const BitmapFrameEncode& Initialize( ) const;
            const BitmapFrameEncode& Initialize( IPropertyBag2* pIEncoderOptions ) const;

            const BitmapFrameEncode& SetSize( UINT uiWidth, UINT uiHeight ) const;
            const BitmapFrameEncode& SetSize( const Size& size ) const;

            const BitmapFrameEncode& SetResolution( double dpiX, double dpiY ) const;
            const BitmapFrameEncode& SetResolution( const Resolution& resolution ) const;

            const BitmapFrameEncode& SetPixelFormat( GUID* pPixelFormat ) const;
            const BitmapFrameEncode& SetPixelFormat( const GUID& thePixelFormat ) const;

            const BitmapFrameEncode& SetColorContexts( std::shared_ptr< std::vector<ColorContext> > colorContexts ) const;

            const BitmapFrameEncode& SetPalette( const Palette& thePalette ) const;

            const BitmapFrameEncode& SetThumbnail( const BitmapSource& theThumbnail ) const;

            const BitmapFrameEncode& WritePixels( UINT lineCount, UINT cbStride, UINT cbBufferSize, BYTE* pbPixels ) const;

            const BitmapFrameEncode& WriteSource( const BitmapSource& theBitmapSource, const Rectangle& rectangle ) const;
            const BitmapFrameEncode& WriteSource( const BitmapSource& theBitmapSource ) const;

            const BitmapFrameEncode& Commit( ) const;

            MetadataQueryWriter GetMetadataQueryWriter( ) const;

        };

        /// <summary>
        /// Encodes ID2D1Image interfaces to an BitmapEncoder. The input 
        /// images can be larger than the maximum device texture size.
        /// </summary>
        class ImageEncoder : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ImageEncoder, ImagingObject, IWICImageEncoder, IUnknown )

            const ImageEncoder& WriteFrame( ID2D1Image* pImage, const BitmapFrameEncode& theFrameEncoder, const ImageParameters& theImageParameters ) const;
            const ImageEncoder& WriteFrameThumbnail( ID2D1Image* pImage, const BitmapFrameEncode& theFrameEncoder, const ImageParameters& theImageParameters ) const;
            const ImageEncoder& WriteThumbnail( ID2D1Image* pImage, const BitmapEncoder& theEncoder, const ImageParameters& theImageParameters ) const;
        };



        class BitmapDecoderInfo;
        class BitmapFrameDecode;
        /// <summary>
        /// Exposes methods that represent a decoder. The class 
        /// provides access to the decoder's properties such as 
        /// global thumbnails (if supported), frames, and palette.
        /// </summary>
        class BitmapDecoder : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapDecoder, ImagingObject, IWICBitmapDecoder, IUnknown )

            DWORD QueryCapability( IStream* theStream ) const;

            const BitmapDecoder& Initialize( IStream* theStream, DecodeOptions cacheOptions ) const;

            const BitmapDecoder& GetContainerFormat( GUID* pguidContainerFormat ) const;
            GUID GetContainerFormat( ) const;

            BitmapDecoderInfo GetDecoderInfo( ) const;

            const BitmapDecoder& CopyPalette( Palette& theTargetPalette ) const;
            Palette CopyPalette( ) const;

            MetadataQueryReader GetMetadataQueryReader( ) const;

            BitmapSource GetPreview( ) const;

            std::shared_ptr< std::vector<ColorContext> >  GetColorContexts( ) const;

            BitmapSource GetThumbnail( ) const;

            UINT GetFrameCount( ) const;

            BitmapFrameDecode GetFrame( UINT index ) const;

        };

        /// <summary>
        /// Exposes methods for offloading certain operations to the underlying BitmapSource implementation.
        /// </summary>
        class BitmapSourceTransform : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapSourceTransform, ImagingObject, IWICBitmapSourceTransform, IUnknown )

            const BitmapSourceTransform& CopyPixels( const Rectangle& rectangle, UINT uiWidth, UINT uiHeight, WICPixelFormatGUID* pguidDstFormat, BitmapTransformOptions dstTransform, UINT nStride, UINT cbBufferSize, BYTE* pbBuffer ) const;

            const BitmapSourceTransform& GetClosestSize( UINT* puiWidth, UINT* puiHeight ) const;

            const BitmapSourceTransform& GetClosestPixelFormat( WICPixelFormatGUID* pguidDstFormat ) const;

            bool DoesSupportTransform( BitmapTransformOptions dstTransform ) const;

        };

        /// <summary>
        /// Defines methods for decoding individual image frames of an encoded file.
        /// </summary>
        class BitmapFrameDecode : public BitmapSource
        {
        public:
            typedef BitmapSource Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapFrameDecode, BitmapSource, IWICBitmapFrameDecode, IWICBitmapSource )

            MetadataQueryReader GetMetadataQueryReader( ) const;

            std::shared_ptr< std::vector<ColorContext> > GetColorContexts( ) const;

            BitmapSource GetThumbnail( ) const;

        };

        /// <summary>
        /// Exposes methods for obtaining information about and controlling progressive decoding.
        /// </summary>
        class ProgressiveLevelControl : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ProgressiveLevelControl, ImagingObject, IWICProgressiveLevelControl, IUnknown )

            UINT GetLevelCount( ) const;
            UINT GetCurrentLevel( ) const;
            const ProgressiveLevelControl& SetCurrentLevel( UINT theLevel ) const;

        };


        class ProgressCallback : public Com::ObjectBase<ProgressCallback, IWICProgressCallback>
        {
        public:
            typedef Com::ObjectBase<ProgressCallback, IWICProgressCallback> Base;
            virtual HRESULT STDMETHODCALLTYPE Notify( ULONG uFrameNum, WICProgressOperation operation, double dblProgress );
        };

        /// <summary>
        /// Exposes methods used for progress notification for encoders and decoders.
        /// </summary>
        class BitmapCodecProgressNotification : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapCodecProgressNotification, ImagingObject, IWICBitmapCodecProgressNotification, IUnknown )

            const BitmapCodecProgressNotification& RegisterProgressNotification( PFNProgressNotification pfnProgressNotification, LPVOID pvData, DWORD dwProgressFlags ) const;

        };

        /// <summary>
        /// Exposes methods that provide component information.
        /// </summary>
        class ComponentInfo : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ComponentInfo, ImagingObject, IWICComponentInfo, IUnknown )

            ComponentType GetComponentType( ) const;

            const ComponentInfo& GetCLSID( CLSID* pclsid ) const;
            CLSID GetCLSID( ) const;

            DWORD GetSigningStatus( ) const;

            WideString GetAuthor( ) const;

            const ComponentInfo& GetVendorGUID( GUID* pguidVendor ) const;
            GUID GetVendorGUID( ) const;

            WideString GetVersion( ) const;

            WideString GetSpecVersion( ) const;

            WideString GetFriendlyName( ) const;

        };

        class FormatConverter;
        /// <summary>
        /// Exposes methods that provide information about a pixel format converter.
        /// </summary>
        class FormatConverterInfo : public ComponentInfo
        {
        public:
            typedef ComponentInfo Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( FormatConverterInfo, ComponentInfo, IWICFormatConverterInfo, IWICComponentInfo )

            std::shared_ptr< std::vector<WICPixelFormatGUID> > GetPixelFormats( ) const;
            FormatConverter CreateInstance( ) const;
        };


        /// <summary>
        /// Exposes methods that provide information about a particular codec.
        /// </summary>
        class BitmapCodecInfo : public ComponentInfo
        {
        public:
            typedef ComponentInfo Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapCodecInfo, ComponentInfo, IWICBitmapCodecInfo, IWICComponentInfo )

            const BitmapCodecInfo& GetContainerFormat( GUID* pguidContainerFormat ) const;
            GUID GetContainerFormat( ) const;

            std::shared_ptr< std::vector<WICPixelFormatGUID> > GetPixelFormats( ) const;

            WideString GetColorManagementVersion( ) const;

            WideString GetDeviceManufacturer( ) const;

            WideString GetDeviceModels( ) const;

            WideString GetMimeTypes( ) const;

            WideString GetFileExtensions( ) const;

            bool DoesSupportAnimation( ) const;

            bool DoesSupportChromakey( ) const;

            bool DoesSupportLossless( ) const;

            bool DoesSupportMultiframe( ) const;

            bool MatchesMimeType( LPCWSTR wzMimeType ) const;
            bool MatchesMimeType( const WideString& theMimeType ) const;

        };

        /// <summary>
        /// Exposes methods that provide information about an encoder.
        /// </summary>
        class BitmapEncoderInfo : public BitmapCodecInfo
        {
        public:
            typedef BitmapCodecInfo Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapEncoderInfo, BitmapCodecInfo, IWICBitmapEncoderInfo, IWICBitmapCodecInfo )

            BitmapEncoder CreateInstance( ) const;

        };


        /// <summary>
        /// Exposes methods that provide information about a decoder.
        /// </summary>
        class BitmapDecoderInfo : public BitmapCodecInfo
        {
        public:
            typedef BitmapCodecInfo Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( BitmapDecoderInfo, BitmapCodecInfo, IWICBitmapDecoderInfo, IWICBitmapCodecInfo )

            std::shared_ptr< std::vector<BitmapPattern> > GetPatterns( ) const;

            bool MatchesPattern( IStream* theStream ) const;

            BitmapDecoder CreateInstance( ) const;

        };

        /// <summary>
        /// Exposes methods that provide information about a pixel format.
        /// </summary>
        class PixelFormatInfo : public ComponentInfo
        {
        public:
            typedef ComponentInfo Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( PixelFormatInfo, ComponentInfo, IWICPixelFormatInfo, IWICComponentInfo )

            const PixelFormatInfo& GetFormatGUID( GUID* pFormat ) const;

            ColorContext GetColorContext( ) const;

            UINT GetBitsPerPixel( ) const;

            UINT GetChannelCount( ) const;

            std::shared_ptr< std::vector<BYTE> > GetChannelMask( UINT uiChannelIndex ) const;

            // IWICPixelFormatInfo2
            //bool SupportsTransparency( ) const;

            //PixelFormatNumericRepresentation GetNumericRepresentation( ) const;

        };

        /// <summary>
        /// Exposes methods used to create components for the Windows Imaging Component (WIC) 
        /// such as decoders, encoders and pixel format converters.
        /// </summary>
        class ImagingFactory : public ImagingObject
        {
        public:
            typedef ImagingObject Base;
            HW_IMAGING_STANDARD_METHODS_IMPL( ImagingFactory, ImagingObject, IWICImagingFactory, IUnknown )

            HW_EXPORT static ImagingFactory Create( );

            BitmapDecoder CreateDecoderFromFilename( LPCWSTR theFilename, const GUID* pguidVendor, DWORD dwDesiredAccess, DecodeOptions metadataOptions ) const;
            BitmapDecoder CreateDecoderFromFilename( LPCWSTR theFilename, DWORD dwDesiredAccess, DecodeOptions metadataOptions ) const;
            BitmapDecoder CreateDecoderFromFilename( LPCWSTR theFilename ) const;

            BitmapDecoder CreateDecoderFromFilename( const WideString& theFilename, const GUID* pguidVendor, DWORD dwDesiredAccess, DecodeOptions metadataOptions ) const;
            BitmapDecoder CreateDecoderFromFilename( const WideString& theFilename, DWORD dwDesiredAccess, DecodeOptions metadataOptions ) const;
            BitmapDecoder CreateDecoderFromFilename( const WideString& theFilename ) const;


            BitmapDecoder CreateDecoderFromStream( IStream* theStream, const GUID* pguidVendor, DecodeOptions metadataOptions ) const;
            BitmapDecoder CreateDecoderFromStream( IStream* theStream, DecodeOptions metadataOptions ) const;

            BitmapDecoder CreateDecoderFromFileHandle( ULONG_PTR hFile, const GUID* pguidVendor, DecodeOptions metadataOptions ) const;

            ComponentInfo CreateComponentInfo( REFCLSID clsidComponent ) const;

            BitmapDecoder CreateDecoder( REFGUID guidContainerFormat, const GUID* pguidVendor ) const;

            BitmapEncoder CreateEncoder( REFGUID guidContainerFormat, const GUID* pguidVendor ) const;

            BitmapEncoder CreateBMPEncoder( ) const;
            BitmapEncoder CreatePNGEncoder( ) const;
            BitmapEncoder CreateICOEncoder( ) const;
            BitmapEncoder CreateJPEGEncoder( ) const;
            BitmapEncoder CreateTIFFEncoder( ) const;
            BitmapEncoder CreateGIFEncoder( ) const;
            BitmapEncoder CreateWMPEncoder( ) const;


            Palette CreatePalette( ) const;

            FormatConverter CreateFormatConverter( ) const;

            BitmapScaler CreateBitmapScaler( ) const;

            BitmapClipper CreateBitmapClipper( ) const;

            BitmapFlipRotator CreateBitmapFlipRotator( ) const;

            Stream CreateStream( ) const;

            ColorContext CreateColorContext( ) const;

            ColorTransform CreateColorTransformer( ) const;

            Bitmap CreateBitmap( UINT uiWidth, UINT uiHeight, REFWICPixelFormatGUID pixelFormat, BitmapCreateCacheOption option ) const;

            Bitmap CreateBitmapFromSource( const BitmapSource& theBitmapSource, BitmapCreateCacheOption option ) const;

            Bitmap CreateBitmapFromSourceRect( const BitmapSource& theBitmapSource, UINT x, UINT y, UINT width, UINT height ) const;

            Bitmap CreateBitmapFromMemory( UINT uiWidth, UINT uiHeight, REFWICPixelFormatGUID pixelFormat, UINT cbStride, UINT cbBufferSize, BYTE* pbBuffer ) const;

            Bitmap CreateBitmapFromHBITMAP( HBITMAP hBitmap, HPALETTE hPalette, BitmapAlphaChannelOption options ) const;

            Bitmap CreateBitmapFromHICON( HICON hIcon ) const;

            const ImagingFactory& CreateComponentEnumerator( DWORD componentTypes, DWORD options, IEnumUnknown** ppIEnumUnknown ) const;

            FastMetadataEncoder CreateFastMetadataEncoderFromDecoder( const BitmapDecoder& theDecoder ) const;

            FastMetadataEncoder CreateFastMetadataEncoderFromFrameDecode( const BitmapFrameDecode& theFrameDecoder ) const;

            MetadataQueryWriter CreateQueryWriter( REFGUID guidMetadataFormat, const GUID* pguidVendor ) const;

            MetadataQueryWriter CreateQueryWriterFromReader( const MetadataQueryReader& theQueryReader, const GUID* pguidVendor ) const;

        };

        // Inline implementations
        // -----------------------------------------------------------------
        // Palette
        // -----------------------------------------------------------------
        inline const Palette& Palette::InitializePredefined( BitmapPaletteType ePaletteType, bool addTransparentColor ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializePredefined( WICBitmapPaletteType( ePaletteType ), addTransparentColor );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Palette& Palette::InitializeCustom( Color* pColors, UINT cCount ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeCustom( pColors, cCount );
            CheckHRESULT( hr );
            return *this;
        }

        inline const Palette& Palette::InitializeCustom( const std::vector<Color>& theColors ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeCustom( ( WICColor* )theColors.data( ), UINT( theColors.size( ) ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Palette& Palette::InitializeCustom( std::shared_ptr<const std::vector<Color>>& theColors ) const
        {
            if ( !theColors )
            {
                ThrowPointerIsNULL( );
            }
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeCustom( ( WICColor* )theColors->data( ),
                UINT( theColors->size( ) ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Palette&
            Palette::InitializeFromBitmap( const BitmapSource& theSurface,
                UINT cCount,
                bool addTransparentColor ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromBitmap( theSurface, cCount,
                addTransparentColor );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Palette&
            Palette::InitializeFromPalette( const Palette& thePalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromPalette( thePalette );
            CheckHRESULT( hr );
            return *this;
        }

        inline BitmapPaletteType Palette::Type( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BitmapPaletteType result;
            auto hr = pInterface->GetType( ( WICBitmapPaletteType* )&result );
            CheckHRESULT( hr );
            return result;
        }
        inline UINT Palette::GetColorCount( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            UINT result;
            auto hr = pInterface->GetColorCount( &result );
            CheckHRESULT( hr );
            return result;
        }
        inline std::shared_ptr<std::vector<Color>> Palette::Colors( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto count = GetColorCount( );
            auto result = std::make_shared<std::vector<Color>>( size_t( count ) );
            auto hr = pInterface->GetColors( count, result->data( ), &count );
            CheckHRESULT( hr );
            return result;
        }
        inline bool Palette::IsBlackWhite( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result;
            auto hr = pInterface->IsBlackWhite( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool Palette::IsGrayscale( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result;
            auto hr = pInterface->IsGrayscale( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool Palette::HasAlpha( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result;
            auto hr = pInterface->HasAlpha( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        // -----------------------------------------------------------------
        // BitmapSource
        // -----------------------------------------------------------------
        inline const BitmapSource& BitmapSource::GetSize( UINT* puiWidth, UINT* puiHeight ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetSize( puiWidth, puiHeight );
            CheckHRESULT( hr );
            return *this;
        }

        inline Size BitmapSource::GetSize( ) const
        {
            UINT width = 0;
            UINT height = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetSize( &width, &height );
            CheckHRESULT( hr );
            return Size( width, height );
        }
        inline const BitmapSource&
            BitmapSource::GetPixelFormat( WICPixelFormatGUID* pPixelFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetPixelFormat( pPixelFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline WICPixelFormatGUID BitmapSource::GetPixelFormat( ) const
        {
            WICPixelFormatGUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetPixelFormat( &result );
            CheckHRESULT( hr );
            return result;
        }
        inline const BitmapSource&
            BitmapSource::GetResolution( double* pDpiX, double* pDpiY ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetResolution( pDpiX, pDpiY );
            CheckHRESULT( hr );
            return *this;
        }
        inline Resolution BitmapSource::GetResolution( ) const
        {
            double dpiX, dpiY;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetResolution( &dpiX, &dpiY );
            CheckHRESULT( hr );
            return Resolution( dpiX, dpiY );
        }

        inline const BitmapSource&
            BitmapSource::CopyPalette( Palette& theTargetPalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPalette( theTargetPalette );
            CheckHRESULT( hr );
            return *this;
        }

        inline Palette BitmapSource::CopyPalette( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }

            Palette thePalette = factory->CreatePalette( );
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPalette( thePalette );
            CheckHRESULT( hr );
            return thePalette;
        }
        inline const BitmapSource&
            BitmapSource::CopyPixels( Rectangle& rectangle, UINT bytePerStride,
                UINT bufferSize, BYTE* pbBuffer ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPixels( rectangle, bytePerStride, bufferSize,
                pbBuffer );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapSource&
            BitmapSource::CopyPixels( UINT bytePerStride, UINT bufferSize,
                BYTE* pbBuffer ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPixels( nullptr, bytePerStride, bufferSize,
                pbBuffer );
            CheckHRESULT( hr );
            return *this;
        }

        inline FormatConverter
            BitmapSource::Convert( REFGUID dstFormat, BitmapDitherType dither,
                const Palette& thePalette,
                double alphaThresholdPercent,
                BitmapPaletteType paletteTranslate ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            FormatConverter result = factory->CreateFormatConverter( );
            result.Initialize( *this, dstFormat, dither, thePalette,
                alphaThresholdPercent, paletteTranslate );
            return result;
        }

        inline FormatConverter BitmapSource::Convert( REFGUID dstFormat ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            FormatConverter result = factory->CreateFormatConverter( );
            result.Initialize( *this, dstFormat, 0.0, BitmapPaletteType::Custom );
            return result;
        }
        inline FormatConverter BitmapSource::Convert( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            FormatConverter result = factory->CreateFormatConverter( );
            result.Initialize( *this, GUID_WICPixelFormat32bppBGR, 0.0,
                BitmapPaletteType::Custom );
            return result;
        }
        inline BitmapScaler
            BitmapSource::Scale( UINT uiWidth, UINT uiHeight,
                BitmapInterpolationMode mode ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            BitmapScaler result = factory->CreateBitmapScaler( );
            result.Initialize( *this, uiWidth, uiHeight, mode );
            return result;
        }
        inline BitmapScaler
            BitmapSource::Scale( const Size& size,
                BitmapInterpolationMode mode ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            BitmapScaler result = factory->CreateBitmapScaler( );
            result.Initialize( *this, size.Width( ), size.Height( ), mode );
            return result;
        }
        inline BitmapClipper
            BitmapSource::Clip( const Rectangle& reactangle ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            BitmapClipper result = factory->CreateBitmapClipper( );
            result.Initialize( *this, reactangle );
            return result;
        }
        inline BitmapFlipRotator
            BitmapSource::Rotate( BitmapTransformOptions options ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            BitmapFlipRotator result = factory->CreateBitmapFlipRotator( );
            result.Initialize( *this, options );
            return result;
        }

        inline Bitmap BitmapSource::ToBitmap( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            auto result = factory->CreateBitmapFromSource(
                *this, BitmapCreateCacheOption::CacheOnDemand );
            return result;
        }

        inline BitmapHandle BitmapSource::AsBitmapHandle( ) const
        {
            auto pixelFormat = GetPixelFormat( );
            if ( IsEqualGUID( GUID_WICPixelFormat32bppBGR, pixelFormat ) == FALSE )
            {
                return Convert( ).AsBitmapHandle( );
            }

            UINT width = 0;
            UINT height = 0;
            GetSize( &width, &height );

            if ( width > static_cast< UINT >( std::numeric_limits<LONG>::max( ) ) ||
                height > static_cast< UINT >( std::numeric_limits<LONG>::max( ) ) )
            {
                throw std::out_of_range(
                    "The bitmap dimensions exceed the supported GDI range." );
            }

            constexpr UINT BytesPerPixel = 4;
            const auto strideSize =
                static_cast< unsigned long long >( width ) * BytesPerPixel;
            const auto imageByteCount = strideSize * height;
            if ( strideSize > std::numeric_limits<UINT>::max( ) ||
                imageByteCount > std::numeric_limits<UINT>::max( ) )
            {
                throw std::overflow_error(
                    "The bitmap buffer size exceeds the WIC CopyPixels limit." );
            }

            BITMAPINFO bitmapInfo{};
            bitmapInfo.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
            bitmapInfo.bmiHeader.biWidth = static_cast< LONG >( width );
            bitmapInfo.bmiHeader.biHeight = -static_cast< LONG >( height );
            bitmapInfo.bmiHeader.biPlanes = 1;
            bitmapInfo.bmiHeader.biBitCount = 32;
            bitmapInfo.bmiHeader.biCompression = BI_RGB;

            BYTE* imageBits = nullptr;
            HBITMAP bitmap = CreateDIBSection(
                nullptr, &bitmapInfo, DIB_RGB_COLORS,
                reinterpret_cast< void** >( &imageBits ), nullptr, 0 );
            if ( !bitmap )
            {
                ThrowLastOSError( );
            }

            BitmapHandle result( bitmap, true );
            CopyPixels( static_cast< UINT >( strideSize ),
                static_cast< UINT >( imageByteCount ), imageBits );
            return result;
        }

        // -----------------------------------------------------------------
        // FormatConverter
        // -----------------------------------------------------------------
        inline const FormatConverter&
            FormatConverter::Initialize( const BitmapSource& theSource,
                REFGUID dstFormat, BitmapDitherType dither,
                const Palette& thePalette,
                double alphaThresholdPercent,
                BitmapPaletteType paletteTranslate ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize(
                theSource, dstFormat, WICBitmapDitherType( dither ), thePalette,
                alphaThresholdPercent, WICBitmapPaletteType( paletteTranslate ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const FormatConverter&
            FormatConverter::Initialize( const BitmapSource& theSource,
                REFGUID dstFormat,
                double alphaThresholdPercent,
                BitmapPaletteType paletteTranslate ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize(
                theSource, dstFormat, WICBitmapDitherTypeNone, nullptr,
                alphaThresholdPercent, WICBitmapPaletteType( paletteTranslate ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline bool FormatConverter::CanConvert( REFGUID srcPixelFormat,
            REFGUID dstPixelFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr =
                pInterface->CanConvert( srcPixelFormat, dstPixelFormat, &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        // -----------------------------------------------------------------
        // BitmapScaler
        // -----------------------------------------------------------------
        inline const BitmapScaler&
            BitmapScaler::Initialize( const BitmapSource& theSource, UINT uiWidth,
                UINT uiHeight,
                BitmapInterpolationMode mode ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( theSource, uiWidth, uiHeight,
                WICBitmapInterpolationMode( mode ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapScaler&
            BitmapScaler::Initialize( const BitmapSource& theSource,
                const Size& theSize,
                BitmapInterpolationMode mode ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( theSource, theSize.Width( ),
                theSize.Height( ),
                WICBitmapInterpolationMode( mode ) );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // BitmapClipper
        // -----------------------------------------------------------------
        inline const BitmapClipper&
            BitmapClipper::Initialize( const BitmapSource& theSource,
                const Rectangle& reactangle ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( theSource, reactangle );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // BitmapFlipRotator
        // -----------------------------------------------------------------
        inline const BitmapFlipRotator&
            BitmapFlipRotator::Initialize( const BitmapSource& theSource,
                BitmapTransformOptions options ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( theSource,
                WICBitmapTransformOptions( options ) );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // BitmapLock
        // -----------------------------------------------------------------
        inline const BitmapLock& BitmapLock::GetSize( UINT* puiWidth,
            UINT* puiHeight ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetSize( puiWidth, puiHeight );
            CheckHRESULT( hr );
            return *this;
        }
        inline Size BitmapLock::GetSize( ) const
        {
            UINT width = 0;
            UINT height = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetSize( &width, &height );
            CheckHRESULT( hr );
            return Size( width, height );
        }

        inline const BitmapLock& BitmapLock::GetStride( UINT* pcbStride ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetStride( pcbStride );
            CheckHRESULT( hr );
            return *this;
        }
        inline UINT BitmapLock::GetStride( ) const
        {
            UINT stride;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetStride( &stride );
            CheckHRESULT( hr );
            return stride;
        }
        inline const BitmapLock&
            BitmapLock::GetDataPointer( UINT* pcbBufferSize, BYTE** ppbData ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetDataPointer( pcbBufferSize, ppbData );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapLock&
            BitmapLock::GetPixelFormat( GUID* pPixelFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetPixelFormat( pPixelFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline GUID BitmapLock::GetPixelFormat( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetPixelFormat( &result );
            CheckHRESULT( hr );
            return result;
        }

        // -----------------------------------------------------------------
        // Bitmap
        // -----------------------------------------------------------------
        inline BitmapLock Bitmap::Lock( const Rectangle& lockRectangle,
            DWORD flags ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapLock* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Lock( lockRectangle, flags, &result );
            CheckHRESULT( hr );
            return BitmapLock( factory, result );
        }
        inline const Bitmap&
            Bitmap::SetPalette( const Palette& thePalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPalette( thePalette );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Bitmap& Bitmap::SetResolution( double dpiX,
            double dpiY ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetResolution( dpiX, dpiY );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Bitmap&
            Bitmap::SetResolution( const Resolution& resolution ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetResolution( resolution.X( ), resolution.Y( ) );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // ColorContext
        // -----------------------------------------------------------------
        inline const ColorContext&
            ColorContext::InitializeFromFilename( LPCWSTR theFilename ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromFilename( theFilename );
            CheckHRESULT( hr );
            return *this;
        }
        inline const ColorContext& ColorContext::InitializeFromFilename(
            const WideString& theFilename ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromFilename( theFilename.c_str( ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const ColorContext&
            ColorContext::InitializeFromMemory( const BYTE* theBuffer,
                UINT theBufferSize ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromMemory( theBuffer, theBufferSize );
            CheckHRESULT( hr );
            return *this;
        }
        inline const ColorContext&
            ColorContext::InitializeFromExifColorSpace( UINT value ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromExifColorSpace( value );
            CheckHRESULT( hr );
            return *this;
        }
        inline ColorContextType ColorContext::GetType( ) const
        {
            ColorContextType result = ColorContextType::Uninitialized;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetType( ( WICColorContextType* )&result );
            CheckHRESULT( hr );
            return result;
        }
        inline const ColorContext&
            ColorContext::GetProfileBytes( UINT bufferSize, BYTE* pbBuffer,
                UINT* actualNumberOfBytesCopied ) const
        {
            ColorContextType result = ColorContextType::Uninitialized;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetProfileBytes( bufferSize, pbBuffer,
                actualNumberOfBytesCopied );
            CheckHRESULT( hr );
            return *this;
        }
        inline UINT ColorContext::GetExifColorSpace( ) const
        {
            UINT result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetExifColorSpace( &result );
            CheckHRESULT( hr );
            return result;
        }

        // -----------------------------------------------------------------
        // ColorTransform
        // -----------------------------------------------------------------
        inline const ColorTransform&
            ColorTransform::Initialize( const BitmapSource& theBitmapSource,
                const ColorContext& theContextSource,
                const ColorContext& theContextDest,
                REFGUID pixelFmtDest ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( theBitmapSource, theContextSource,
                theContextDest, pixelFmtDest );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // Stream
        // -----------------------------------------------------------------
        inline const Stream&
            Stream::InitializeFromIStream( IStream* theStream ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromIStream( theStream );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Stream&
            Stream::InitializeFromFilename( LPCWSTR theFileName,
                DWORD theDesiredAccess ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr =
                pInterface->InitializeFromFilename( theFileName, theDesiredAccess );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Stream&
            Stream::InitializeFromMemory( BYTE* theBuffer,
                DWORD theBufferSize ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromMemory( theBuffer, theBufferSize );
            CheckHRESULT( hr );
            return *this;
        }
        inline const Stream& Stream::InitializeFromIStreamRegion(
            IStream* theStream, unsigned long long theOffset,
            unsigned long long theMaxSize ) const
        {
            ULARGE_INTEGER offset;
            ULARGE_INTEGER maxSize;
            offset.QuadPart = theOffset;
            maxSize.QuadPart = theMaxSize;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->InitializeFromIStreamRegion( theStream, offset,
                maxSize );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // EnumMetadataItem
        // -----------------------------------------------------------------
        inline bool EnumMetadataItem::Next( ULONG celt, PROPVARIANT* rgeltSchema,
            PROPVARIANT* rgeltId,
            PROPVARIANT* rgeltValue,
            ULONG* pceltFetched ) const
        {
            InterfaceType* pInterface = GetInterface( );
            ULONG numberOfElementsFetched = 0;
            auto hr = pInterface->Next( celt, rgeltSchema, rgeltId, rgeltValue,
                &numberOfElementsFetched );
            if ( SUCCEEDED( hr ) )
            {
                if ( pceltFetched )
                {
                    *pceltFetched = numberOfElementsFetched;
                }
                return true;
            }
            return false;
        }

        inline const EnumMetadataItem&
            EnumMetadataItem::Skip( ULONG celt ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Skip( celt );
            CheckHRESULT( hr );
            return *this;
        }
        inline const EnumMetadataItem& EnumMetadataItem::Reset( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Reset( );
            CheckHRESULT( hr );
            return *this;
        }
        inline EnumMetadataItem EnumMetadataItem::Clone( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            InterfaceType* pClone = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Clone( &pClone );
            CheckHRESULT( hr );
            EnumMetadataItem result( factory, pClone );
            return result;
        }

        // -----------------------------------------------------------------
        // MetadataQueryReader
        // -----------------------------------------------------------------
        inline const MetadataQueryReader&
            MetadataQueryReader::GetContainerFormat(
                GUID* pguidContainerFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( pguidContainerFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline GUID MetadataQueryReader::GetContainerFormat( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( &result );
            CheckHRESULT( hr );
            return result;
        }
        inline const MetadataQueryReader&
            MetadataQueryReader::GetLocation( UINT cchMaxLength, WCHAR* wzNamespace,
                UINT* pcchActualLength ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetLocation( cchMaxLength, wzNamespace,
                pcchActualLength );
            CheckHRESULT( hr );
            return *this;
        }
        inline WideString MetadataQueryReader::GetLocation( ) const
        {
            UINT actualLength = 0;
            WCHAR buffer[ 512 ];
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetLocation( sizeof( buffer ) / sizeof( WCHAR ),
                buffer, &actualLength );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actualLength ) );
        }
        inline const MetadataQueryReader&
            MetadataQueryReader::GetMetadataByName( LPCWSTR wzName,
                PROPVARIANT* pvarValue ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataByName( wzName, pvarValue );
            CheckHRESULT( hr );
            return *this;
        }
        inline const MetadataQueryReader&
            MetadataQueryReader::GetMetadataByName( const WideString& theName,
                PROPVARIANT* pvarValue ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataByName( theName.c_str( ), pvarValue );
            CheckHRESULT( hr );
            return *this;
        }

        inline EnumString MetadataQueryReader::GetEnumerator( ) const
        {
            IEnumString* result;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetEnumerator( &result );
            CheckHRESULT( hr );
            return EnumString( result );
        }

        // -----------------------------------------------------------------
        // MetadataQueryWriter
        // -----------------------------------------------------------------
        inline const MetadataQueryWriter&
            MetadataQueryWriter::SetMetadataByName(
                LPCWSTR wzName, const PROPVARIANT* pvarValue ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetMetadataByName( wzName, pvarValue );
            CheckHRESULT( hr );
            return *this;
        }
        inline const MetadataQueryWriter&
            MetadataQueryWriter::RemoveMetadataByName( LPCWSTR wzName ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->RemoveMetadataByName( wzName );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // BitmapEncoder
        // -----------------------------------------------------------------
        inline const BitmapEncoder&
            BitmapEncoder::Initialize( IStream* theStream,
                BitmapEncoderCacheOption cacheOption ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize(
                theStream, WICBitmapEncoderCacheOption( cacheOption ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapEncoder&
            BitmapEncoder::GetContainerFormat( GUID* pguidContainerFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( pguidContainerFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline GUID BitmapEncoder::GetContainerFormat( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline BitmapEncoderInfo BitmapEncoder::GetEncoderInfo( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapEncoderInfo* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetEncoderInfo( &result );
            CheckHRESULT( hr );
            return BitmapEncoderInfo( factory, result );
        }

        inline const BitmapEncoder& BitmapEncoder::SetColorContexts(
            std::shared_ptr<std::vector<ColorContext>> colorContexts ) const
        {
            InterfaceType* pInterface = GetInterface( );
            std::vector<IWICColorContext*> contexts;
            contexts.reserve( colorContexts->size( ) );
            for ( auto it = colorContexts->begin( ); it != colorContexts->end( );
                it++ )
            {
                contexts.push_back( *it );
            }
            auto hr = pInterface->SetColorContexts( UINT( contexts.size( ) ),
                contexts.data( ) );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapEncoder&
            BitmapEncoder::SetPalette( const Palette& thePalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPalette( thePalette );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapEncoder&
            BitmapEncoder::SetThumbnail( const BitmapSource& theThumbnail ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetThumbnail( theThumbnail );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapEncoder&
            BitmapEncoder::SetPreview( const BitmapSource& thePreview ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPreview( thePreview );
            CheckHRESULT( hr );
            return *this;
        }
        inline BitmapFrameEncode
            BitmapEncoder::CreateNewFrame( IPropertyBag2** ppIEncoderOptions ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapFrameEncode* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateNewFrame( &result, ppIEncoderOptions );
            CheckHRESULT( hr );
            return BitmapFrameEncode( factory, result );
        }

        inline BitmapFrameEncode
            BitmapEncoder::CreateNewFrame( PropertyBag2& encoderOptions ) const
        {
            IPropertyBag2* itf = nullptr;
            auto result = CreateNewFrame( &itf );
            encoderOptions = itf;
            return result;
        }

        inline BitmapFrameEncode BitmapEncoder::CreateNewFrame( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapFrameEncode* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateNewFrame( &result, nullptr );
            CheckHRESULT( hr );
            return BitmapFrameEncode( factory, result );
        }
        inline const BitmapEncoder& BitmapEncoder::Commit( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Commit( );
            CheckHRESULT( hr );
            return *this;
        }
        inline MetadataQueryWriter
            BitmapEncoder::GetMetadataQueryWriter( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICMetadataQueryWriter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataQueryWriter( &result );
            CheckHRESULT( hr );
            return MetadataQueryWriter( factory, result );
        }

        // -----------------------------------------------------------------
        // BitmapFrameEncode
        // -----------------------------------------------------------------
        inline const BitmapFrameEncode& BitmapFrameEncode::Initialize( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( nullptr );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapFrameEncode&
            BitmapFrameEncode::Initialize( IPropertyBag2* pIEncoderOptions ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Initialize( pIEncoderOptions );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetSize( UINT uiWidth, UINT uiHeight ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetSize( uiWidth, uiHeight );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetSize( const Size& size ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetSize( size.Width( ), size.Height( ) );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetResolution( double dpiX, double dpiY ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetResolution( dpiX, dpiY );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetResolution( const Resolution& resolution ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetResolution( resolution.X( ), resolution.Y( ) );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetPixelFormat( GUID* pPixelFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPixelFormat( pPixelFormat );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetPixelFormat( const GUID& thePixelFormat ) const
        {
            auto pixelFormat = thePixelFormat;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPixelFormat( &pixelFormat );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode& BitmapFrameEncode::SetColorContexts(
            std::shared_ptr<std::vector<ColorContext>> colorContexts ) const
        {
            InterfaceType* pInterface = GetInterface( );
            std::vector<IWICColorContext*> contexts;
            contexts.reserve( colorContexts->size( ) );
            for ( auto it = colorContexts->begin( ); it != colorContexts->end( );
                it++ )
            {
                contexts.push_back( *it );
            }
            auto hr = pInterface->SetColorContexts( UINT( contexts.size( ) ),
                contexts.data( ) );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::SetPalette( const Palette& thePalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetPalette( thePalette );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapFrameEncode& BitmapFrameEncode::SetThumbnail(
            const BitmapSource& theThumbnail ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->SetThumbnail( theThumbnail );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::WritePixels( UINT lineCount, UINT cbStride,
                UINT cbBufferSize,
                BYTE* pbPixels ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->WritePixels( lineCount, cbStride, cbBufferSize,
                pbPixels );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode&
            BitmapFrameEncode::WriteSource( const BitmapSource& theBitmapSource,
                const Rectangle& rectangle ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->WriteSource( theBitmapSource, rectangle );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapFrameEncode& BitmapFrameEncode::WriteSource(
            const BitmapSource& theBitmapSource ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->WriteSource( theBitmapSource, nullptr );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapFrameEncode& BitmapFrameEncode::Commit( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->Commit( );
            CheckHRESULT( hr );
            return *this;
        }

        inline MetadataQueryWriter
            BitmapFrameEncode::GetMetadataQueryWriter( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICMetadataQueryWriter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataQueryWriter( &result );
            CheckHRESULT( hr );
            return MetadataQueryWriter( factory, result );
        }

        // -----------------------------------------------------------------
        // ImageEncoder
        // -----------------------------------------------------------------
        inline const ImageEncoder& ImageEncoder::WriteFrame(
            ID2D1Image* pImage, const BitmapFrameEncode& theFrameEncoder,
            const ImageParameters& theImageParameters ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr =
                pInterface->WriteFrame( pImage, theFrameEncoder,
                    ( WICImageParameters* )&theImageParameters );
            CheckHRESULT( hr );
            return *this;
        }

        inline const ImageEncoder& ImageEncoder::WriteFrameThumbnail(
            ID2D1Image* pImage, const BitmapFrameEncode& theFrameEncoder,
            const ImageParameters& theImageParameters ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->WriteFrameThumbnail(
                pImage, theFrameEncoder,
                ( WICImageParameters* )&theImageParameters );
            CheckHRESULT( hr );
            return *this;
        }

        inline const ImageEncoder& ImageEncoder::WriteThumbnail(
            ID2D1Image* pImage, const BitmapEncoder& theEncoder,
            const ImageParameters& theImageParameters ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->WriteThumbnail(
                pImage, theEncoder, ( WICImageParameters* )&theImageParameters );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // BitmapDecoder
        // -----------------------------------------------------------------
        inline DWORD BitmapDecoder::QueryCapability( IStream* theStream ) const
        {
            DWORD result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->QueryCapability( theStream, &result );
            CheckHRESULT( hr );
            return result;
        }
        inline const BitmapDecoder&
            BitmapDecoder::Initialize( IStream* theStream,
                DecodeOptions cacheOptions ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr =
                pInterface->Initialize( theStream, WICDecodeOptions( cacheOptions ) );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapDecoder&
            BitmapDecoder::GetContainerFormat( GUID* pguidContainerFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( pguidContainerFormat );
            CheckHRESULT( hr );
            return *this;
        }

        inline GUID BitmapDecoder::GetContainerFormat( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline BitmapDecoderInfo BitmapDecoder::GetDecoderInfo( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapDecoderInfo* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetDecoderInfo( &result );
            CheckHRESULT( hr );
            return BitmapDecoderInfo( factory, result );
        }

        inline const BitmapDecoder&
            BitmapDecoder::CopyPalette( Palette& theTargetPalette ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPalette( theTargetPalette );
            CheckHRESULT( hr );
            return *this;
        }

        inline Palette BitmapDecoder::CopyPalette( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }

            Palette thePalette = factory->CreatePalette( );
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPalette( thePalette );
            CheckHRESULT( hr );
            return thePalette;
        }

        inline MetadataQueryReader
            BitmapDecoder::GetMetadataQueryReader( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICMetadataQueryReader* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataQueryReader( &result );
            CheckHRESULT( hr );
            return MetadataQueryReader( factory, result );
        }

        inline BitmapSource BitmapDecoder::GetPreview( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapSource* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetPreview( &result );
            CheckHRESULT( hr );
            return BitmapSource( factory, result );
        }

        inline std::shared_ptr<std::vector<ColorContext>>
            BitmapDecoder::GetColorContexts( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            auto result = std::make_shared<std::vector<ColorContext>>( );

            IWICColorContext* colorContexts[ 128 ];
            UINT actual = 0;
            InterfaceType* pInterface = GetInterface( );

            auto hr = pInterface->GetColorContexts( 128, colorContexts, &actual );
            CheckHRESULT( hr );

            for ( UINT i = 0; i < actual; i++ )
            {
                result->push_back( ColorContext( factory, colorContexts[ i ] ) );
            }
            return result;
        }

        inline BitmapSource BitmapDecoder::GetThumbnail( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapSource* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetThumbnail( &result );
            CheckHRESULT( hr );
            return BitmapSource( factory, result );
        }

        inline UINT BitmapDecoder::GetFrameCount( ) const
        {
            UINT result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetFrameCount( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline BitmapFrameDecode BitmapDecoder::GetFrame( UINT index ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapFrameDecode* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetFrame( index, &result );
            CheckHRESULT( hr );
            return BitmapFrameDecode( factory, result );
        }

        // -----------------------------------------------------------------
        // BitmapSourceTransform
        // -----------------------------------------------------------------
        inline const BitmapSourceTransform& BitmapSourceTransform::CopyPixels(
            const Rectangle& rectangle, UINT uiWidth, UINT uiHeight,
            WICPixelFormatGUID* pguidDstFormat,
            BitmapTransformOptions dstTransform, UINT nStride,
            UINT cbBufferSize, BYTE* pbBuffer ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CopyPixels(
                rectangle, uiWidth, uiHeight, pguidDstFormat,
                WICBitmapTransformOptions( dstTransform ), nStride, cbBufferSize,
                pbBuffer );
            CheckHRESULT( hr );
            return *this;
        }

        inline const BitmapSourceTransform&
            BitmapSourceTransform::GetClosestSize( UINT* puiWidth,
                UINT* puiHeight ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetClosestSize( puiWidth, puiHeight );
            CheckHRESULT( hr );
            return *this;
        }
        inline const BitmapSourceTransform&
            BitmapSourceTransform::GetClosestPixelFormat(
                WICPixelFormatGUID* pguidDstFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetClosestPixelFormat( pguidDstFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline bool BitmapSourceTransform::DoesSupportTransform(
            BitmapTransformOptions dstTransform ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->DoesSupportTransform(
                WICBitmapTransformOptions( dstTransform ), &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        // -----------------------------------------------------------------
        // BitmapFrameDecode
        // -----------------------------------------------------------------
        inline MetadataQueryReader
            BitmapFrameDecode::GetMetadataQueryReader( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICMetadataQueryReader* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetMetadataQueryReader( &result );
            CheckHRESULT( hr );
            return MetadataQueryReader( factory, result );
        }

        inline std::shared_ptr<std::vector<ColorContext>>
            BitmapFrameDecode::GetColorContexts( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            auto result = std::make_shared<std::vector<ColorContext>>( );

            IWICColorContext* colorContexts[ 128 ];
            UINT actual = 0;
            InterfaceType* pInterface = GetInterface( );

            auto hr = pInterface->GetColorContexts( 128, colorContexts, &actual );
            CheckHRESULT( hr );

            for ( UINT i = 0; i < actual; i++ )
            {
                result->push_back( ColorContext( factory, colorContexts[ i ] ) );
            }
            return result;
        }

        inline BitmapSource BitmapFrameDecode::GetThumbnail( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapSource* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetThumbnail( &result );
            CheckHRESULT( hr );
            return BitmapSource( factory, result );
        }

        // -----------------------------------------------------------------
        // BitmapCodecProgressNotification
        // -----------------------------------------------------------------
        inline const BitmapCodecProgressNotification&
            BitmapCodecProgressNotification::RegisterProgressNotification(
                PFNProgressNotification pfnProgressNotification, LPVOID pvData,
                DWORD dwProgressFlags ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->RegisterProgressNotification(
                pfnProgressNotification, pvData, dwProgressFlags );
            CheckHRESULT( hr );
            return *this;
        }

        // -----------------------------------------------------------------
        // ComponentInfo
        // -----------------------------------------------------------------
        inline ComponentType ComponentInfo::GetComponentType( ) const
        {
            ComponentType result;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetComponentType( ( WICComponentType* )&result );
            CheckHRESULT( hr );
            return result;
        }
        inline const ComponentInfo&
            ComponentInfo::GetCLSID( CLSID* pclsid ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetCLSID( pclsid );
            CheckHRESULT( hr );
            return *this;
        }
        inline CLSID ComponentInfo::GetCLSID( ) const
        {
            CLSID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetCLSID( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline DWORD ComponentInfo::GetSigningStatus( ) const
        {
            DWORD result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetSigningStatus( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline WideString ComponentInfo::GetAuthor( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetAuthor( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }

        inline const ComponentInfo&
            ComponentInfo::GetVendorGUID( GUID* pguidVendor ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetVendorGUID( pguidVendor );
            CheckHRESULT( hr );
            return *this;
        }
        inline GUID ComponentInfo::GetVendorGUID( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetVendorGUID( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline WideString ComponentInfo::GetVersion( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetVersion( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }

        inline WideString ComponentInfo::GetSpecVersion( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetSpecVersion( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }

        inline WideString ComponentInfo::GetFriendlyName( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetFriendlyName( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }

        // -----------------------------------------------------------------
        // FormatConverterInfo
        // -----------------------------------------------------------------
        inline std::shared_ptr<std::vector<WICPixelFormatGUID>>
            FormatConverterInfo::GetPixelFormats( ) const
        {
            auto result = std::make_shared<std::vector<WICPixelFormatGUID>>( );
            InterfaceType* pInterface = GetInterface( );
            WICPixelFormatGUID buffer[ 64 ];
            UINT actual = 0;
            auto hr = pInterface->GetPixelFormats( 64, buffer, &actual );
            CheckHRESULT( hr );

            for ( UINT i = 0; i < actual; i++ )
            {
                result->push_back( buffer[ i ] );
            }

            return result;
        }
        inline FormatConverter FormatConverterInfo::CreateInstance( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICFormatConverter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateInstance( &result );
            CheckHRESULT( hr );
            return FormatConverter( factory, result );
        }

        // -----------------------------------------------------------------
        // BitmapCodecInfo
        // -----------------------------------------------------------------
        inline const BitmapCodecInfo&
            BitmapCodecInfo::GetContainerFormat( GUID* pguidContainerFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( pguidContainerFormat );
            CheckHRESULT( hr );
            return *this;
        }
        inline GUID BitmapCodecInfo::GetContainerFormat( ) const
        {
            GUID result = {
                0,
            };
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetContainerFormat( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline std::shared_ptr<std::vector<WICPixelFormatGUID>>
            BitmapCodecInfo::GetPixelFormats( ) const
        {
            auto result = std::make_shared<std::vector<WICPixelFormatGUID>>( );
            InterfaceType* pInterface = GetInterface( );
            WICPixelFormatGUID buffer[ 64 ];
            UINT actual = 0;
            auto hr = pInterface->GetPixelFormats( 64, buffer, &actual );
            CheckHRESULT( hr );

            for ( UINT i = 0; i < actual; i++ )
            {
                result->push_back( buffer[ i ] );
            }

            return result;
        }

        inline WideString BitmapCodecInfo::GetColorManagementVersion( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr =
                pInterface->GetColorManagementVersion( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }
        inline WideString BitmapCodecInfo::GetDeviceManufacturer( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetDeviceManufacturer( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }
        inline WideString BitmapCodecInfo::GetDeviceModels( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetDeviceModels( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }
        inline WideString BitmapCodecInfo::GetMimeTypes( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetMimeTypes( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }
        inline WideString BitmapCodecInfo::GetFileExtensions( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            WCHAR buffer[ 1024 ];
            UINT actual = 0;
            auto hr = pInterface->GetFileExtensions( 1024, buffer, &actual );
            CheckHRESULT( hr );
            return WideString( buffer, size_t( actual ) );
        }

        inline bool BitmapCodecInfo::DoesSupportAnimation( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->DoesSupportAnimation( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        inline bool BitmapCodecInfo::DoesSupportChromakey( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->DoesSupportChromakey( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool BitmapCodecInfo::DoesSupportLossless( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->DoesSupportLossless( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool BitmapCodecInfo::DoesSupportMultiframe( ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->DoesSupportMultiframe( &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool BitmapCodecInfo::MatchesMimeType( LPCWSTR wzMimeType ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->MatchesMimeType( wzMimeType, &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }
        inline bool
            BitmapCodecInfo::MatchesMimeType( const WideString& theMimeType ) const
        {
            InterfaceType* pInterface = GetInterface( );
            BOOL result = FALSE;
            auto hr = pInterface->MatchesMimeType( theMimeType.c_str( ), &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        // -----------------------------------------------------------------
        // BitmapEncoderInfo
        // -----------------------------------------------------------------
        inline BitmapEncoder BitmapEncoderInfo::CreateInstance( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapEncoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateInstance( &result );
            CheckHRESULT( hr );
            return BitmapEncoder( factory, result );
        }

        // -----------------------------------------------------------------
        // BitmapDecoderInfo
        // -----------------------------------------------------------------
        inline std::shared_ptr<std::vector<BitmapPattern>>
            BitmapDecoderInfo::GetPatterns( ) const
        {

            InterfaceType* pInterface = GetInterface( );

            UINT actual = 0;
            UINT actualBufferSize = 0;
            auto hr =
                pInterface->GetPatterns( 0, nullptr, &actual, &actualBufferSize );
            CheckHRESULT( hr );
            auto result = std::make_shared<std::vector<BitmapPattern>>( actual );

            hr = pInterface->GetPatterns( actual,
                ( WICBitmapPattern* )result->data( ),
                &actual, &actualBufferSize );
            CheckHRESULT( hr );
            return result;
        }

        inline bool
            BitmapDecoderInfo::MatchesPattern( IStream* theStream ) const
        {
            BOOL result = FALSE;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->MatchesPattern( theStream, &result );
            CheckHRESULT( hr );
            return result != FALSE;
        }

        inline BitmapDecoder BitmapDecoderInfo::CreateInstance( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateInstance( &result );
            CheckHRESULT( hr );
            return BitmapDecoder( factory, result );
        }

        // -----------------------------------------------------------------
        // PixelFormatInfo
        // -----------------------------------------------------------------
        inline const PixelFormatInfo&
            PixelFormatInfo::GetFormatGUID( GUID* pFormat ) const
        {
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetFormatGUID( pFormat );
            CheckHRESULT( hr );
            return *this;
        }

        inline ColorContext PixelFormatInfo::GetColorContext( ) const
        {
            ImagingFactory* factory = Factory( );
            if ( !factory )
            {
                ThrowLogicError( L"ImagingFactory is not assigned" );
            }
            IWICColorContext* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetColorContext( &result );
            CheckHRESULT( hr );
            return ColorContext( factory, result );
        }

        inline UINT PixelFormatInfo::GetBitsPerPixel( ) const
        {
            UINT result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetBitsPerPixel( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline UINT PixelFormatInfo::GetChannelCount( ) const
        {
            UINT result = 0;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->GetChannelCount( &result );
            CheckHRESULT( hr );
            return result;
        }

        inline std::shared_ptr<std::vector<BYTE>>
            PixelFormatInfo::GetChannelMask( UINT uiChannelIndex ) const
        {
            UINT actual;
            BYTE buffer[ 512 ];
            InterfaceType* pInterface = GetInterface( );
            auto hr =
                pInterface->GetChannelMask( uiChannelIndex, 512, buffer, &actual );
            CheckHRESULT( hr );
            auto result =
                std::make_shared<std::vector<BYTE>>( buffer, buffer + actual );
            return result;
        }

        // IWICPixelFormatInfo2
        inline // bool PixelFormatInfo::SupportsTransparency( ) const

            //  PixelFormatNumericRepresentation
            //  PixelFormatInfo::GetNumericRepresentation( ) const

            // -----------------------------------------------------------------
            // ImagingFactory
            // -----------------------------------------------------------------

            ImagingFactory ImagingFactory::Create( )
        {
            IWICImagingFactory* pIWICFactory = nullptr;
            HRESULT hr = CoCreateInstance( CLSID_WICImagingFactory1, nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS( &pIWICFactory ) );
            CheckHRESULT( hr );

            ImagingFactory result( pIWICFactory );
            return result;
        }

        inline BitmapDecoder ImagingFactory::CreateDecoderFromFilename(
            LPCWSTR theFilename, const GUID* pguidVendor, DWORD dwDesiredAccess,
            DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename, pguidVendor, dwDesiredAccess,
                WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder ImagingFactory::CreateDecoderFromFilename(
            LPCWSTR theFilename, DWORD dwDesiredAccess,
            DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename, nullptr, dwDesiredAccess,
                WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder
            ImagingFactory::CreateDecoderFromFilename( LPCWSTR theFilename ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename, nullptr, GENERIC_READ,
                WICDecodeMetadataCacheOnDemand, &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder ImagingFactory::CreateDecoderFromFilename(
            const WideString& theFilename, const GUID* pguidVendor,
            DWORD dwDesiredAccess, DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename.c_str( ), pguidVendor, dwDesiredAccess,
                WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder ImagingFactory::CreateDecoderFromFilename(
            const WideString& theFilename, DWORD dwDesiredAccess,
            DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename.c_str( ), nullptr, dwDesiredAccess,
                WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder ImagingFactory::CreateDecoderFromFilename(
            const WideString& theFilename ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFilename(
                theFilename.c_str( ), nullptr, GENERIC_READ,
                WICDecodeMetadataCacheOnDemand, &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapDecoder ImagingFactory::CreateDecoderFromStream(
            IStream* theStream, const GUID* pguidVendor,
            DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromStream(
                theStream, pguidVendor, WICDecodeOptions( metadataOptions ),
                &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }
        inline BitmapDecoder ImagingFactory::CreateDecoderFromStream(
            IStream* theStream, DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromStream(
                theStream, nullptr, WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapDecoder ImagingFactory::CreateDecoderFromFileHandle(
            ULONG_PTR hFile, const GUID* pguidVendor,
            DecodeOptions metadataOptions ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoderFromFileHandle(
                hFile, pguidVendor, WICDecodeOptions( metadataOptions ), &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }

        inline ComponentInfo
            ImagingFactory::CreateComponentInfo( REFCLSID clsidComponent ) const
        {
            IWICComponentInfo* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateComponentInfo( clsidComponent, &result );
            CheckHRESULT( hr );
            return ComponentInfo( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapDecoder
            ImagingFactory::CreateDecoder( REFGUID guidContainerFormat,
                const GUID* pguidVendor ) const
        {
            IWICBitmapDecoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateDecoder( guidContainerFormat, pguidVendor,
                &result );
            CheckHRESULT( hr );
            return BitmapDecoder( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapEncoder
            ImagingFactory::CreateEncoder( REFGUID guidContainerFormat,
                const GUID* pguidVendor ) const
        {
            IWICBitmapEncoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateEncoder( guidContainerFormat, pguidVendor,
                &result );
            CheckHRESULT( hr );
            return BitmapEncoder( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapEncoder ImagingFactory::CreateBMPEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatBmp, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreatePNGEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatPng, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreateICOEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatIco, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreateJPEGEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatJpeg, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreateTIFFEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatTiff, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreateGIFEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatGif, nullptr );
        }
        inline BitmapEncoder ImagingFactory::CreateWMPEncoder( ) const
        {
            return CreateEncoder( GUID_ContainerFormatWmp, nullptr );
        }

        inline Palette ImagingFactory::CreatePalette( ) const
        {
            IWICPalette* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreatePalette( &result );
            CheckHRESULT( hr );
            return Palette( const_cast< ImagingFactory* >( this ), result );
        }

        inline FormatConverter ImagingFactory::CreateFormatConverter( ) const
        {
            IWICFormatConverter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateFormatConverter( &result );
            CheckHRESULT( hr );
            return FormatConverter( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapScaler ImagingFactory::CreateBitmapScaler( ) const
        {
            IWICBitmapScaler* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapScaler( &result );
            CheckHRESULT( hr );
            return BitmapScaler( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapClipper ImagingFactory::CreateBitmapClipper( ) const
        {
            IWICBitmapClipper* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapClipper( &result );
            CheckHRESULT( hr );
            return BitmapClipper( const_cast< ImagingFactory* >( this ), result );
        }

        inline BitmapFlipRotator
            ImagingFactory::CreateBitmapFlipRotator( ) const
        {
            IWICBitmapFlipRotator* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFlipRotator( &result );
            CheckHRESULT( hr );
            return BitmapFlipRotator( const_cast< ImagingFactory* >( this ), result );
        }

        inline Stream ImagingFactory::CreateStream( ) const
        {
            IWICStream* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateStream( &result );
            CheckHRESULT( hr );
            return Stream( const_cast< ImagingFactory* >( this ), result );
        }

        inline ColorContext ImagingFactory::CreateColorContext( ) const
        {
            IWICColorContext* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateColorContext( &result );
            CheckHRESULT( hr );
            return ColorContext( const_cast< ImagingFactory* >( this ), result );
        }

        inline ColorTransform ImagingFactory::CreateColorTransformer( ) const
        {
            IWICColorTransform* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateColorTransformer( &result );
            CheckHRESULT( hr );
            return ColorTransform( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap
            ImagingFactory::CreateBitmap( UINT uiWidth, UINT uiHeight,
                REFWICPixelFormatGUID pixelFormat,
                BitmapCreateCacheOption option ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmap( uiWidth, uiHeight, pixelFormat,
                WICBitmapCreateCacheOption( option ),
                &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap ImagingFactory::CreateBitmapFromSource(
            const BitmapSource& theBitmapSource,
            BitmapCreateCacheOption option ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFromSource(
                theBitmapSource, WICBitmapCreateCacheOption( option ), &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap ImagingFactory::CreateBitmapFromSourceRect(
            const BitmapSource& theBitmapSource, UINT x, UINT y, UINT width,
            UINT height ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFromSourceRect(
                theBitmapSource, x, y, width, height, &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap ImagingFactory::CreateBitmapFromMemory(
            UINT uiWidth, UINT uiHeight, REFWICPixelFormatGUID pixelFormat,
            UINT cbStride, UINT cbBufferSize, BYTE* pbBuffer ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFromMemory(
                uiWidth, uiHeight, pixelFormat, cbStride, cbBufferSize, pbBuffer,
                &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap ImagingFactory::CreateBitmapFromHBITMAP(
            HBITMAP hBitmap, HPALETTE hPalette,
            BitmapAlphaChannelOption options ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFromHBITMAP(
                hBitmap, hPalette, WICBitmapAlphaChannelOption( options ), &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline Bitmap ImagingFactory::CreateBitmapFromHICON( HICON hIcon ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateBitmapFromHICON( hIcon, &result );
            CheckHRESULT( hr );
            return Bitmap( const_cast< ImagingFactory* >( this ), result );
        }

        inline const ImagingFactory& ImagingFactory::CreateComponentEnumerator(
            DWORD componentTypes, DWORD options,
            IEnumUnknown** ppIEnumUnknown ) const
        {
            IWICBitmap* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateComponentEnumerator(
                componentTypes, options, ppIEnumUnknown );
            CheckHRESULT( hr );
            return *this;
        }

        inline FastMetadataEncoder
            ImagingFactory::CreateFastMetadataEncoderFromDecoder(
                const BitmapDecoder& theDecoder ) const
        {
            IWICFastMetadataEncoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateFastMetadataEncoderFromDecoder( theDecoder,
                &result );
            CheckHRESULT( hr );
            return FastMetadataEncoder( const_cast< ImagingFactory* >( this ),
                result );
        }

        inline FastMetadataEncoder
            ImagingFactory::CreateFastMetadataEncoderFromFrameDecode(
                const BitmapFrameDecode& theFrameDecoder ) const
        {
            IWICFastMetadataEncoder* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateFastMetadataEncoderFromFrameDecode(
                theFrameDecoder, &result );
            CheckHRESULT( hr );
            return FastMetadataEncoder( const_cast< ImagingFactory* >( this ),
                result );
        }

        inline MetadataQueryWriter
            ImagingFactory::CreateQueryWriter( REFGUID guidMetadataFormat,
                const GUID* pguidVendor ) const
        {
            IWICMetadataQueryWriter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateQueryWriter( guidMetadataFormat,
                pguidVendor, &result );
            CheckHRESULT( hr );
            return MetadataQueryWriter( const_cast< ImagingFactory* >( this ),
                result );
        }

        inline MetadataQueryWriter ImagingFactory::CreateQueryWriterFromReader(
            const MetadataQueryReader& theQueryReader,
            const GUID* pguidVendor ) const
        {
            IWICMetadataQueryWriter* result = nullptr;
            InterfaceType* pInterface = GetInterface( );
            auto hr = pInterface->CreateQueryWriterFromReader(
                theQueryReader, pguidVendor, &result );
            CheckHRESULT( hr );
            return MetadataQueryWriter( const_cast< ImagingFactory* >( this ),
                result );
        }

    }; // namespace Imaging
} // namespace Harlinn::Windows::Graphics

#endif
