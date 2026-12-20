#include "HWApplication.h"
#include "HWForm.h"
#include "HWMenu.h"
#include "HWStdCtrls.h"

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace Harlinn::Windows;

namespace
{
    struct BitmapDeleter
    {
        void operator()( HBITMAP bitmap ) const noexcept
        {
            if ( bitmap )
            {
                ::DeleteObject( bitmap );
            }
        }
    };

    using BitmapOwner = std::unique_ptr<std::remove_pointer_t<HBITMAP>, BitmapDeleter>;

    class EControlsDemoForm final : public Form
    {
        BitmapOwner sampleBitmap_;
        std::unique_ptr<TabControl> pages_;
        std::vector<std::unique_ptr<Control>> controls_;
        std::vector<Harlinn::Common::Core::SignalConnection> connections_;

        template<typename T>
        T& Add( Control& parent, int x, int y, int width, int height,
            const wchar_t* text = nullptr )
        {
            auto control = make_control<T>( &parent );
            control->SetPosition( x, y );
            control->SetSize( width, height );
            if ( text && !control->SetText( text ) )
            {
                throw std::runtime_error( "Unable to set demo control text" );
            }
            auto* result = control.get( );
            controls_.push_back( std::move( control ) );
            return *result;
        }

        void InitializeMenu( )
        {
            auto menu = std::make_unique<MenuBar>( );
            auto fileMenu = menu->AddSubMenu( L"&File" );
            fileMenu->AddMenuItem( L"E&xit", [this]( MenuItem* ) { Close( ); } );
            auto helpMenu = menu->AddSubMenu( L"&Help" );
            helpMenu->AddMenuItem( L"About", [this]( MenuItem* )
            {
                ::MessageBoxW( GetHandle( ),
                    L"EControlsDemo demonstrates the controls implemented by Harlinn.Windows.",
                    L"About EControlsDemo", MB_OK | MB_ICONINFORMATION );
            } );
            SetMenu( std::move( menu ) );
        }

        void BuildInputPage( Panel& page )
        {
            auto& heading = Add<Label>( page, 18, 12, 830, 28,
                L"Buttons, text entry, and rich text" );
            (void)heading;

            auto& button = Add<Button>( page, 20, 52, 150, 32, L"Button" );
            auto& checkBox = Add<CheckBox>( page, 190, 52, 170, 32, L"CheckBox" );
            checkBox.SetChecked( true );
            auto& radio = Add<RadioButton>( page, 380, 52, 170, 32, L"RadioButton" );
            radio.SetChecked( true );
            auto& label = Add<Label>( page, 570, 52, 230, 32, L"Label: read-only text" );
            label.SetTabStop( false );

            auto& link = Add<LinkLabel>( page, 20, 96, 300, 32,
                L"LinkLabel: <a href=\"https://example.com\">example link</a>" );
            (void)link;
            auto& textBox = Add<TextBox>( page, 340, 96, 300, 32, L"TextBox: edit this text" );
            (void)textBox;
            auto& masked = Add<MaskedTextBox>( page, 660, 96, 190, 32 );
            masked.SetMask( L"(000) 000-0000" );
            masked.SetValue( L"5551234567" );

            auto& richText = Add<RichTextBox>( page, 20, 145, 520, 190 );
            richText.SetText( L"RichTextBox\r\nEdit and format this multi-line text." );

            auto& buttonHint = Add<Label>( page, 570, 145, 270, 45,
                L"Click the button to update this sample status." );
            connections_.push_back( button.OnClick.connect( [&buttonHint]( Control* )
            {
                buttonHint.SetText( L"Button clicked: the OnClick signal ran." );
            } ) );

            auto& progress = Add<ProgressBar>( page, 570, 205, 260, 28 );
            progress.SetValue( 65 );
            auto& track = Add<TrackBar>( page, 570, 250, 260, 48 );
            track.SetMaximum( 100 );
            track.SetValue( 65 );
            auto& trackHint = Add<Label>( page, 570, 305, 260, 28,
                L"TrackBar: drag the slider to change its value." );
            connections_.push_back( track.OnValueChanged.connect( [&trackHint]( TrackBar* sender )
            {
                auto value = std::to_wstring( sender->Value( ) );
                trackHint.SetText( ( L"TrackBar value: " + value ).c_str( ) );
            } ) );
        }

        void BuildListPage( Panel& page )
        {
            Add<Label>( page, 18, 12, 830, 28, L"Lists, selection, and hierarchical data" );

            auto& combo = Add<ComboBox>( page, 20, 52, 250, 150 );
            combo.AddItem( L"ComboBox: choose a value" );
            combo.AddItem( L"First option" );
            combo.AddItem( L"Second option" );
            combo.SetSelectedIndex( 1 );

            auto& list = Add<ListBox>( page, 290, 52, 240, 150 );
            list.AddItem( L"ListBox: first item" );
            list.AddItem( L"Second item" );
            list.AddItem( L"Third item" );
            list.SetSelectedIndex( 0 );

            auto& checked = Add<CheckedListBox>( page, 550, 52, 260, 160 );
            checked.AddItem( L"CheckedListBox: enabled" );
            checked.AddItem( L"Review sample" );
            checked.AddItem( L"Complete sample" );
            checked.SetItemCheckState( 0, CheckState::Checked );

            auto& listView = Add<ListView>( page, 20, 235, 510, 270 );
            listView.SetViewMode( ListViewMode::Details );
            listView.AddColumn( L"Control", 220 );
            listView.AddColumn( L"Purpose", 250 );
            auto first = listView.AddItem( L"ListView" );
            listView.SetSubItemText( first, 1, L"Items with detail columns" );
            auto second = listView.AddItem( L"TreeView" );
            listView.SetSubItemText( second, 1, L"Hierarchical nodes" );

            auto& tree = Add<TreeView>( page, 550, 235, 300, 270 );
            auto root = tree.AddItem( L"TreeView: controls" );
            root.AddItem( L"Buttons" ).AddItem( L"Button" );
            root.AddItem( L"Lists" ).AddItem( L"ListBox" );
        }

        void BuildValuePage( Panel& page )
        {
            Add<Label>( page, 18, 12, 830, 28, L"Dates, numeric values, and progress" );

            auto& datePicker = Add<DateTimePicker>( page, 20, 52, 280, 32 );
            (void)datePicker;
            auto& calendar = Add<MonthCalendar>( page, 20, 105, 300, 220 );
            (void)calendar;

            auto& numeric = Add<NumericUpDown>( page, 360, 52, 220, 32 );
            numeric.SetRange( 0, 100 );
            numeric.SetValue( 42 );
            numeric.SetIncrement( 5 );

            auto& domain = Add<DomainUpDown>( page, 360, 105, 260, 32 );
            domain.AddItem( L"DomainUpDown: first" );
            domain.AddItem( L"Second choice" );
            domain.AddItem( L"Third choice" );
            domain.SetSelectedIndex( 0 );

            BITMAPINFO bitmapInfo{ };
            bitmapInfo.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
            bitmapInfo.bmiHeader.biWidth = 32;
            bitmapInfo.bmiHeader.biHeight = -32;
            bitmapInfo.bmiHeader.biPlanes = 1;
            bitmapInfo.bmiHeader.biBitCount = 32;
            bitmapInfo.bmiHeader.biCompression = BI_RGB;
            void* bitmapPixels = nullptr;
            sampleBitmap_.reset( ::CreateDIBSection( nullptr, &bitmapInfo, DIB_RGB_COLORS,
                &bitmapPixels, nullptr, 0 ) );
            if ( !sampleBitmap_ || !bitmapPixels )
            {
                throw std::runtime_error( "Unable to create the PictureBox sample bitmap" );
            }
            auto* pixels = static_cast<DWORD*>( bitmapPixels );
            for ( int y = 0; y < 32; ++y )
            {
                for ( int x = 0; x < 32; ++x )
                {
                    pixels[y * 32 + x] = RGB( x * 8, y * 8, 200 );
                }
            }
            auto& picture = Add<PictureBox>( page, 660, 52, 150, 120,
                L"PictureBox sample" );
            picture.SetBitmap( sampleBitmap_.get( ) );
            picture.SetSizeMode( PictureBoxSizeMode::Stretch );

            Add<Label>( page, 360, 170, 440, 60,
                L"DateTimePicker selects one date/time. MonthCalendar selects a date range. "
                L"NumericUpDown and DomainUpDown provide editable spin controls." );
        }

        void BuildContainerPage( Panel& page )
        {
            Add<Label>( page, 18, 12, 830, 28,
                L"Panels, group boxes, tab pages, and automatic layouts" );

            auto& group = Add<GroupBox>( page, 20, 50, 380, 150, L"GroupBox" );
            Add<Label>( group, 18, 38, 330, 28,
                L"A framed container for related controls." );
            auto& panel = Add<Panel>( group, 18, 78, 330, 48 );
            Add<Label>( panel, 8, 8, 300, 28, L"Panel: group and position child controls" );

            auto& flow = Add<FlowLayoutPanel>( page, 430, 50, 400, 150 );
            flow.SetPadding( LayoutInsets{ 8, 8, 8, 8 } );
            Add<Button>( flow, 0, 0, 140, 32, L"FlowLayoutPanel" );
            Add<CheckBox>( flow, 0, 0, 140, 32, L"Wraps controls" );
            Add<Label>( flow, 0, 0, 160, 32, L"In sequence" );

            auto& table = Add<TableLayoutPanel>( page, 20, 225, 380, 150 );
            table.SetColumnCount( 2 );
            table.SetRowCount( 2 );
            table.SetPadding( LayoutInsets{ 8, 8, 8, 8 } );
            Add<Label>( table, 0, 0, 160, 40, L"TableLayoutPanel" );
            Add<Button>( table, 0, 0, 150, 40, L"Cell 2" );
            Add<CheckBox>( table, 0, 0, 150, 40, L"Cell 3" );
            Add<Label>( table, 0, 0, 150, 40, L"Cell 4" );

            auto& split = Add<SplitContainer>( page, 430, 225, 400, 150 );
            split.SetSplitterDistance( 180 );
            Add<Label>( split.Panel1( ), 12, 12, 155, 32, L"SplitContainer Panel1" );
            Add<Label>( split.Panel2( ), 12, 12, 175, 32, L"Panel2: drag the divider" );

            auto& splitterGroup = Add<GroupBox>( page, 20, 405, 380, 150,
                L"Splitter: drag the edge" );
            auto& splitterTarget = Add<Panel>( splitterGroup, 0, 28, 140, 105 );
            splitterTarget.SetDock( DockStyle::Left );
            Add<Label>( splitterTarget, 8, 8, 115, 28, L"Resizable panel" );
            auto& splitter = Add<Splitter>( splitterGroup, 140, 28, 4, 105 );
            splitter.SetDock( DockStyle::Left );
            Add<Label>( splitterGroup, 160, 55, 190, 35,
                L"Splitter resizes the adjacent docked panel." );

            auto& pageControl = Add<PageControl>( page, 430, 405, 400, 150 );
            auto& firstPage = pageControl.AddPage( L"PageControl" );
            Add<Label>( firstPage, 16, 20, 340, 32, L"PageControl adds cancelable page closing." );
            auto& secondPage = pageControl.AddPage( L"Second page" );
            Add<Label>( secondPage, 16, 20, 340, 32, L"Middle-click a closable page to close it." );
        }

    protected:
        void DoOnInitialize( ) override
        {
            Base::DoOnInitialize( );
            SetText( L"EControlsDemo - Harlinn.Windows standard controls" );
            SetSize( 920, 680 );
            InitializeMenu( );

            pages_ = make_control<TabControl>( this );
            pages_->SetDock( DockStyle::Fill );
            auto& inputPage = pages_->AddPage( L"Buttons and text" );
            auto& listPage = pages_->AddPage( L"Lists and trees" );
            auto& valuePage = pages_->AddPage( L"Dates and values" );
            auto& containerPage = pages_->AddPage( L"Containers and layouts" );
            BuildInputPage( inputPage );
            BuildListPage( listPage );
            BuildValuePage( valuePage );
            BuildContainerPage( containerPage );
        }

    public:
        using Base = Form;
    };
}

int APIENTRY wWinMain( HINSTANCE, HINSTANCE, LPWSTR, int )
{
    try
    {
        auto application = std::make_shared<Harlinn::Windows::Application>( );
        application->Start( );
        const auto result = application->Run<EControlsDemoForm>( );
        application->Stop( );
        return result;
    }
    catch ( const std::exception& exception )
    {
        ::MessageBoxA( nullptr, exception.what( ), "EControlsDemo error", MB_OK | MB_ICONERROR );
    }
    catch ( ... )
    {
        ::MessageBoxW( nullptr, L"An unknown error occurred.", L"EControlsDemo error", MB_OK | MB_ICONERROR );
    }
    return 1;
}
