#pragma once
#ifndef __HCCAPPLICATIONOPTIONS_H__
#define __HCCAPPLICATIONOPTIONS_H__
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

#include <HCCDef.h>
#include <HCCIO.h>
#include <HCCRapidXml.h>

namespace Harlinn::Common::Core
{
    class ApplicationOptions : public std::enable_shared_from_this<ApplicationOptions>
    {
        static RapidXml::XmlNode<wchar_t> LoadRoot( RapidXml::XmlParser<wchar_t>& parser, const WideString& filename )
        {
            parser.LoadFromFile( filename );
            auto root = parser.Document( ).DocumentElement( );
            if ( !root )
            {
                HCC_THROW( ArgumentException, L"Configuration XML has no document element" );
            }
            return root;
        }

    public:
        using Element = RapidXml::XmlNode<wchar_t>;
        ApplicationOptions()
        { }


        ApplicationOptions( const ApplicationOptions& other ) = delete;
        ApplicationOptions( ApplicationOptions&& other ) = delete;
        ApplicationOptions& operator = ( const ApplicationOptions& other ) = delete;
        ApplicationOptions& operator = ( ApplicationOptions&& other ) = delete;

        /// <summary>
        /// Reads options from an XML element.
        /// </summary>
        /// <param name="element">A non-owning node valid only during this call; copy values needed later.</param>
        virtual void ReadFrom( const Element& element )
        {

        }

        static WideString DefaultConfigurationFilename( )
        {
            auto executable = IO::File::GetExecutableW( );
            auto result = executable + L".options";
            return result;
        }


        /// <summary>
        /// Loads options from the root element of a UTF-8 XML file if it exists.
        /// </summary>
        /// <param name="filename">The configuration file path.</param>
        /// <remarks>File, decoding, and XML parsing errors are propagated to the caller.</remarks>
        void Load( const WideString& filename )
        {
            if ( IO::File::Exist( filename ) )
            {
                RapidXml::XmlParser<wchar_t> parser;
                this->ReadFrom( LoadRoot( parser, filename ) );
            }
        }
        void Load( )
        {
            auto filename = DefaultConfigurationFilename( );
            if ( IO::File::Exist( filename ) )
            {
                Load( filename );
            }
        }


        template<typename ApplicationOptionsT = ApplicationOptions>
            requires std::is_base_of_v<ApplicationOptions, ApplicationOptionsT>
        static std::shared_ptr<ApplicationOptionsT> LoadFromFile( const WideString& filename, const WideString& elementTagName )
        {
            if ( IO::File::Exist( filename ) )
            {
                RapidXml::XmlParser<wchar_t> parser;
                auto documentElement = LoadRoot( parser, filename );
                auto element = documentElement.FindElement( std::wstring_view( elementTagName.data( ), elementTagName.size( ) ) );
                if ( element )
                {
                    auto result = std::make_shared<ApplicationOptionsT>( );
                    result->ReadFrom( element );
                    return result;
                }
            }
            return {};
        }

        template<typename ApplicationOptionsT = ApplicationOptions>
            requires std::is_base_of_v<ApplicationOptions, ApplicationOptionsT>
        static std::shared_ptr<ApplicationOptionsT> LoadFromFile( const WideString& filename )
        {
            if ( IO::File::Exist( filename ) )
            {
                RapidXml::XmlParser<wchar_t> parser;
                auto documentElement = LoadRoot( parser, filename );
                auto result = std::make_shared<ApplicationOptionsT>( );
                result->ReadFrom( documentElement );
                return result;
            }
            return {};
        }

        template<typename ApplicationOptionsT = ApplicationOptions>
            requires std::is_base_of_v<ApplicationOptions, ApplicationOptionsT>
        static std::shared_ptr<ApplicationOptionsT> LoadFromFile( )
        {
            auto filename = DefaultConfigurationFilename( );
            if ( IO::File::Exist( filename ) )
            {
                return LoadFromFile<ApplicationOptionsT>( filename );
            }
            else
            {
                return std::make_shared<ApplicationOptionsT>( );
            }
        }


    };
}

#endif
