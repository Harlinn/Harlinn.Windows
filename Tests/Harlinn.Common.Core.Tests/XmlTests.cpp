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

#include "pch.h"
#include <HCCRapidXml.h>
#include <HCCApplicationOptions.h>

using namespace Harlinn::Common::Core;
using namespace Harlinn::Common::Core::Xml;
namespace RapidXml = Harlinn::Common::Core::RapidXml;

namespace RapidXmlTestTypes
{
    enum class Mode { One, Two };

    bool TryParse( const WideString& text, Mode& result )
    {
        if ( text == L"two" )
        {
            result = Mode::Two;
            return true;
        }
        return false;
    }
}

BOOST_AUTO_TEST_SUITE( RapidXmlTests )

BOOST_AUTO_TEST_CASE( OwnedParsingAndDescendants )
{
    RapidXml::XmlParser<> parser;
    {
        std::string source = "<root><group><item value=\"1.5\">A &amp; B</item></group><item/></root>";
        parser.ParseCopy( source );
    }
    auto root = parser.Document( ).DocumentElement( );
    BOOST_REQUIRE( root );
    BOOST_CHECK( root.Name( ) == "root" );
    auto item = root.FindElement( "item" );
    BOOST_REQUIRE( item );
    BOOST_CHECK( item.Content<std::string>( ) == "A & B" );
    BOOST_CHECK_EQUAL( item.Read<double>( "value" ), 1.5 );
    BOOST_CHECK( !root.FindElement( "missing" ) );
    BOOST_CHECK( !root.FirstNode( std::string_view( ) ) );
    BOOST_CHECK( !root.Attribute( std::string_view( ) ) );
    parser.ParseCopy( "<new/>" );
    BOOST_CHECK( parser.Document( ).DocumentElement( ).Name( ) == "new" );
    BOOST_CHECK_THROW( parser.ParseCopy( "<x></y>" ), RapidXml::rapidxml::parse_error );
    const std::string embedded( "<x/>\0<y/>", 9 );
    BOOST_CHECK_THROW( parser.ParseCopy( embedded ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( AttributeNavigationAndConversions )
{
    RapidXml::XmlParser<> parser;
    parser.ParseCopy( "<root first=\"yes\" second=\"2.5\" third=\"text\"/>" );
    auto root = parser.Document( ).DocumentElement( );
    auto first = root.FirstAttribute( );
    auto second = first.NextAttribute( );
    auto third = root.LastAttribute( std::string_view( "third" ) );
    BOOST_REQUIRE( first );
    BOOST_REQUIRE( second );
    BOOST_REQUIRE( third );
    BOOST_CHECK( first.Read<bool>( ) );
    BOOST_CHECK_EQUAL( second.Read<float>( ), 2.5f );
    BOOST_CHECK( second.PreviousAttribute( ).Name( ) == "first" );
    BOOST_CHECK( root.FirstAttribute( std::string_view( "second" ) ).Name( ) == "second" );
    BOOST_CHECK( third.ToString<std::wstring>( ) == L"text" );
    BOOST_CHECK( third.ToString<AnsiString>( ) == "text" );
    BOOST_CHECK( !third.NextAttribute( ) );
    RapidXml::XmlNode<> empty;
    BOOST_CHECK( !empty.HasAttribute( "first" ) );
    BOOST_CHECK( !empty.Attribute( "first" ) );
}

BOOST_AUTO_TEST_CASE( OptionalConfigurationValues )
{
    RapidXml::XmlParser<wchar_t> parser;
    parser.ParseCopy( L"<options enabled=\"yes\" count=\"42\" name=\"example\" timeout=\"00:01:30\" mode=\"two\" invalid=\"bad\"/>" );
    auto root = parser.Document( ).DocumentElement( );
    auto enabled = root.Read<std::optional<bool>>( L"enabled" );
    auto count = root.Read<std::optional<int>>( L"count" );
    auto name = root.Read<std::optional<WideString>>( L"name" );
    auto timeout = root.Read<std::optional<TimeSpan>>( L"timeout" );
    BOOST_REQUIRE( enabled );
    BOOST_REQUIRE( count );
    BOOST_REQUIRE( name );
    BOOST_REQUIRE( timeout );
    BOOST_CHECK( *enabled );
    BOOST_CHECK_EQUAL( *count, 42 );
    BOOST_CHECK( *name == L"example" );
    BOOST_CHECK_EQUAL( timeout->Ticks( ), TimeSpan::FromSeconds( 90 ).Ticks( ) );
    auto mode = root.Read<std::optional<RapidXmlTestTypes::Mode>>( L"mode" );
    BOOST_CHECK( mode && *mode == RapidXmlTestTypes::Mode::Two );
    BOOST_CHECK( !root.Read<std::optional<RapidXmlTestTypes::Mode>>( L"invalid" ) );
    BOOST_CHECK( root.Attribute( L"name" ).ToString<WideString>( ) == L"example" );
    BOOST_CHECK( !root.Read<std::optional<int>>( L"missing" ) );
    BOOST_CHECK_THROW( root.Read<std::optional<TimeSpan>>( L"invalid" ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( WideInputAndNonDestructiveParsing )
{
    RapidXml::XmlParser<wchar_t> parser;
    parser.ParseCopy<RapidXml::ParsingFlags::NonDestructive>( L"<root a=\"word\"/>" );
    auto root = parser.Document( ).DocumentElement( );
    auto attribute = root.Attribute( L"a" );
    BOOST_REQUIRE( attribute );
    BOOST_CHECK( attribute.ToString<std::string>( ) == "word" );
    BOOST_CHECK( attribute.ToString<std::wstring>( ) == L"word" );
    BOOST_CHECK( !root.LastAttribute( std::wstring_view( ) ) );
}

BOOST_AUTO_TEST_CASE( LoadFromFileOwnsTextAndAcceptsPaths )
{
    wchar_t temporaryDirectory[MAX_PATH + 1] = {};
    wchar_t temporaryFile[MAX_PATH + 1] = {};
    BOOST_REQUIRE( GetTempPathW( MAX_PATH, temporaryDirectory ) );
    BOOST_REQUIRE( GetTempFileNameW( temporaryDirectory, L"rxm", 0, temporaryFile ) );
    struct FileCleanup
    {
        const wchar_t* path;
        ~FileCleanup( ) { DeleteFileW( path ); }
    } cleanup{ temporaryFile };

    const std::wstring standardPath( temporaryFile );
    const WideString path( standardPath.data( ), standardPath.size( ) );
    const AnsiString input( "\xEF\xBB\xBF<root value=\"caf\xC3\xA9\"/>" );
    IO::File::WriteAllText( path, input );

    RapidXml::XmlParser<> parser;
    parser.LoadFromFile( standardPath );
    auto root = parser.Document( ).DocumentElement( );
    BOOST_REQUIRE( root );
    BOOST_CHECK( root.Attribute( "value" ).Read<std::string>( ) == "caf\xC3\xA9" );
    parser.LoadFromFile<RapidXml::ParsingFlags::NonDestructive>( path );
    BOOST_CHECK( parser.Document( ).DocumentElement( ).Attribute( "value" ).Read<std::string>( ) == "caf\xC3\xA9" );

    RapidXml::XmlParser<wchar_t> wideParser;
    wideParser.LoadFromFile( standardPath );
    BOOST_CHECK( wideParser.Document( ).DocumentElement( ).Attribute( L"value" ).Read<std::wstring>( ) == L"caf\u00e9" );
    wideParser.LoadFromFile( path );
    BOOST_CHECK( wideParser.Document( ).DocumentElement( ).Name( ) == L"root" );

    const std::wstring embeddedPath = standardPath + std::wstring( L"\0extra", 6 );
    BOOST_CHECK_THROW( parser.LoadFromFile( embeddedPath ), std::invalid_argument );
    IO::File::WriteAllText( path, AnsiString( "<a></b>" ) );
    BOOST_CHECK_THROW( parser.LoadFromFile( path ), RapidXml::rapidxml::parse_error );
    IO::File::WriteAllText( path, AnsiString( "<a>\xFF</a>" ) );
    BOOST_CHECK_THROW( wideParser.LoadFromFile( path ), std::system_error );
    IO::File::WriteAllText( path, AnsiString( "<a/>\0<b/>", 9 ) );
    BOOST_CHECK_THROW( parser.LoadFromFile( path ), std::invalid_argument );
    BOOST_CHECK_THROW( wideParser.LoadFromFile( path ), std::invalid_argument );
}

BOOST_AUTO_TEST_CASE( LoadFromFileAcceptsNarrowPaths )
{
    char temporaryDirectory[MAX_PATH + 1] = {};
    char temporaryFile[MAX_PATH + 1] = {};
    BOOST_REQUIRE( GetTempPathA( MAX_PATH, temporaryDirectory ) );
    BOOST_REQUIRE( GetTempFileNameA( temporaryDirectory, "rxm", 0, temporaryFile ) );
    struct FileCleanup
    {
        const char* path;
        ~FileCleanup( ) { DeleteFileA( path ); }
    } cleanup{ temporaryFile };
    const std::string standardPath( temporaryFile );
    const AnsiString path( standardPath.data( ), standardPath.size( ) );
    IO::File::WriteAllText( path, AnsiString( "<root name=\"value\"/>" ) );
    RapidXml::XmlParser<> parser;
    parser.LoadFromFile( standardPath );
    BOOST_CHECK( parser.Document( ).DocumentElement( ).Attribute( "name" ).Read<std::string>( ) == "value" );
    parser.LoadFromFile( path );
    BOOST_CHECK( parser.Document( ).DocumentElement( ).Name( ) == "root" );
    RapidXml::XmlParser<wchar_t> wideParser;
    wideParser.LoadFromFile( standardPath );
    BOOST_CHECK( wideParser.Document( ).DocumentElement( ).Name( ) == L"root" );
}

BOOST_AUTO_TEST_CASE( TruncatedUtf8BomIsRejected )
{
    RapidXml::XmlParser<> parser;
    BOOST_CHECK_THROW( parser.ParseCopy( std::string( "\xEF", 1 ) ), RapidXml::rapidxml::parse_error );
    BOOST_CHECK_THROW( parser.ParseCopy( std::string( "\xEF\xBB", 2 ) ), RapidXml::rapidxml::parse_error );
}

BOOST_AUTO_TEST_SUITE_END( )

namespace
{
    class TestApplicationOptions : public ApplicationOptions
    {
    public:
        WideString name;
        int count = 0;
        void ReadFrom( const Element& element ) override
        {
            name = element.Read<WideString>( L"name" );
            count = element.Read<int>( L"count" );
        }
    };
}

BOOST_AUTO_TEST_SUITE( ApplicationOptionsTests )

BOOST_AUTO_TEST_CASE( LoadsDerivedOptionsWithoutCom )
{
    wchar_t temporaryDirectory[MAX_PATH + 1] = {};
    wchar_t temporaryFile[MAX_PATH + 1] = {};
    BOOST_REQUIRE( GetTempPathW( MAX_PATH, temporaryDirectory ) );
    BOOST_REQUIRE( GetTempFileNameW( temporaryDirectory, L"opt", 0, temporaryFile ) );
    struct FileCleanup
    {
        const wchar_t* path;
        ~FileCleanup( ) { DeleteFileW( path ); }
    } cleanup{ temporaryFile };
    const std::wstring standardPath( temporaryFile );
    const WideString path( standardPath.data( ), standardPath.size( ) );
    IO::File::WriteAllText( path, AnsiString( "<root name=\"root\" count=\"3\"><group><options name=\"caf\xC3\xA9 &amp; tea\" count=\"42\"/></group></root>" ) );

    auto root = ApplicationOptions::LoadFromFile<TestApplicationOptions>( path );
    BOOST_REQUIRE( root );
    BOOST_CHECK( root->name == L"root" );
    BOOST_CHECK_EQUAL( root->count, 3 );
    auto nested = ApplicationOptions::LoadFromFile<TestApplicationOptions>( path, WideString( L"options" ) );
    BOOST_REQUIRE( nested );
    BOOST_CHECK( nested->name == L"caf\u00e9 & tea" );
    BOOST_CHECK_EQUAL( nested->count, 42 );
    TestApplicationOptions instance;
    instance.Load( path );
    BOOST_CHECK( instance.name == L"root" );
    BOOST_CHECK_EQUAL( instance.count, 3 );
    BOOST_CHECK( !ApplicationOptions::LoadFromFile<TestApplicationOptions>( path, WideString( L"missing" ) ) );
    BOOST_CHECK( !ApplicationOptions::LoadFromFile<TestApplicationOptions>( path, WideString( L"root" ) ) );
    IO::File::WriteAllText( path, AnsiString( "<root></wrong>" ) );
    BOOST_CHECK_THROW( instance.Load( path ), RapidXml::rapidxml::parse_error );
    BOOST_CHECK_THROW( ApplicationOptions::LoadFromFile<TestApplicationOptions>( path ), RapidXml::rapidxml::parse_error );
    IO::File::WriteAllText( path, AnsiString( "" ) );
    BOOST_CHECK_THROW( instance.Load( path ), std::invalid_argument );
    BOOST_CHECK_THROW( ApplicationOptions::LoadFromFile<TestApplicationOptions>( path ), std::invalid_argument );
    BOOST_CHECK_THROW( ApplicationOptions::LoadFromFile<TestApplicationOptions>( path, WideString( L"options" ) ), std::invalid_argument );
    const WideString missing = path + L".missing";
    BOOST_CHECK( !ApplicationOptions::LoadFromFile<TestApplicationOptions>( missing ) );
    BOOST_CHECK_NO_THROW( instance.Load( missing ) );
}

BOOST_AUTO_TEST_SUITE_END( )

namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( ) 
        {
            CoInitializeEx( nullptr, COINIT_MULTITHREADED );
        }
        ~LocalFixture( ) 
        {
            CoUninitialize( );
        }
    };
}

BOOST_FIXTURE_TEST_SUITE( XmlTests, LocalFixture )

const wchar_t* XmlDoc1 = L"<?xml version=\"1.0\"?>"
L"<weather xmlns=\"x-schema:weatherSchema.xml\">"
L"  <date>2020-01-31</date>"
L"  <degrees>-7.5</degrees>"
L"</weather>";


// --run_test=XmlTests/ConstructorTest1
BOOST_AUTO_TEST_CASE( ConstructorTest1 )
{
    Dom::Document document;
    BOOST_CHECK( document == false );
}


// --run_test=XmlTests/CreateTest1
BOOST_AUTO_TEST_CASE( CreateTest1 )
{
    Dom::Document document = Dom::Document::Create();
    BOOST_CHECK( document != false );
    document.SetAsync( false );
    document.SetValidateOnParse( false );
    document.SetResolveExternals( false );
    document.SetPreserveWhiteSpace( true );
}

// --run_test=XmlTests/ConstructorTest2
BOOST_AUTO_TEST_CASE( ConstructorTest2 )
{
    Dom::Document document( XmlDoc1 );
    BOOST_CHECK( document != false );
}

// --run_test=XmlTests/DocumentElementTest1
BOOST_AUTO_TEST_CASE( DocumentElementTest1 )
{
    Dom::Document document( XmlDoc1 );
    BOOST_CHECK( document != false );

    auto documentElement = document.DocumentElement( );
    BOOST_CHECK( documentElement != false );
}

// --run_test=XmlTests/AttributesTest1
BOOST_AUTO_TEST_CASE( AttributesTest1 )
{
    Dom::Document document( XmlDoc1 );
    BOOST_CHECK( document != false );

    auto documentElement = document.DocumentElement( );
    BOOST_CHECK( documentElement != false );
    auto attributes = documentElement.Attributes( );
    BOOST_CHECK( attributes != false );
    BOOST_CHECK( attributes.size( ) == 1 );
    size_t count = 0;
    for ( auto& node : attributes )
    {
        count++;
    }
    BOOST_CHECK( count == 1);

    auto attribute = documentElement.Attribute( L"xmlns" );
    
    auto attributeValue = attribute.As<WideString>( );
    BOOST_CHECK( attributeValue == L"x-schema:weatherSchema.xml" );



}

// --run_test=XmlTests/ChildNodesTest1
BOOST_AUTO_TEST_CASE( ChildNodesTest1 )
{
    Dom::Document document( XmlDoc1 );
    BOOST_CHECK( document != false );

    auto documentElement = document.DocumentElement( );
    BOOST_CHECK( documentElement != false );
    auto children = documentElement.ChildNodes( );
    BOOST_CHECK( children.size( ) == 2 );
    size_t count = 0;
    for ( auto& node : children )
    {
        count++;
    }
    BOOST_CHECK( count == 2 );
}

// --run_test=XmlTests/LoadTest1
BOOST_AUTO_TEST_CASE( LoadTest1 )
{
    Dom::Document document = Dom::Document::Create( );
    BOOST_CHECK( document != false );
    document.SetAsync( false );
    document.SetValidateOnParse( false );
    document.SetResolveExternals( false );
    document.SetPreserveWhiteSpace( true );

    

    auto success = document.Load( L"EseOptionsTests.xml" );
    BOOST_CHECK( success );


    auto documentElement = document.DocumentElement( );
    auto list = documentElement.ElementsByTagName( L"StorageEngine" );
    BOOST_CHECK( list.size( ) > 0 );
    if ( list.size( ) )
    {
        auto element = list[0];

        auto name = element.Read<WideString>( L"Name" );
        BOOST_CHECK( name.size( ) > 0 );
        auto createPathIfNotExist = element.Read<bool>( L"CreatePathIfNotExist" );
        BOOST_CHECK( createPathIfNotExist );
        auto exceptionAction = element.Read<Ese::ExceptionAction>( L"ExceptionAction" );
        BOOST_CHECK( exceptionAction == Ese::ExceptionAction::None );

    }


}






BOOST_AUTO_TEST_SUITE_END( )