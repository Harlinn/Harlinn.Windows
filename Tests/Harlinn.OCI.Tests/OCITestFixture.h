#pragma once
#ifndef __OCITESTFIXTURE_H__
#define __OCITESTFIXTURE_H__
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

#include <HCCRapidXml.h>

class LocalFixture
{
public:
    using WideString = Harlinn::Common::Core::WideString;

    WideString Username;
    WideString Password;
    WideString Alias;

    LocalFixture( )
        : LocalFixture( DefaultConfigurationPath( ) )
    {
    }

    explicit LocalFixture( const WideString& xmlFilename )
    {
        using namespace Harlinn::Common::Core;
        RapidXml::XmlParser<wchar_t> parser;
        parser.LoadFromFile( xmlFilename );
        auto documentElement = parser.Document( ).DocumentElement( );
        auto element = documentElement.FindElement( L"Oracle" );
        if ( !element || !element.HasAttribute( L"Username" ) || !element.HasAttribute( L"Password" ) || !element.HasAttribute( L"Alias" ) )
        {
            HCC_THROW( ArgumentException, L"OCI test configuration requires an Oracle element with Username, Password, and Alias attributes" );
        }
        Username = element.Read<WideString>( L"Username" );
        Password = element.Read<WideString>( L"Password" );
        Alias = element.Read<WideString>( L"Alias" );
    }

private:
    static WideString DefaultConfigurationPath( )
    {
        auto executable = Harlinn::Common::Core::IO::File::GetExecutableW( );
        std::wstring path( executable.data( ), executable.size( ) );
        const auto separator = path.find_last_of( L"\\/" );
        if ( separator == std::wstring::npos )
        {
            HCC_THROW( Harlinn::Common::Core::ArgumentException, L"Executable path has no parent directory" );
        }
        path.resize( separator + 1 );
        path += L"Harlinn.OCI.Tests.xml";
        return WideString( path.data( ), path.size( ) );
    }
};


#endif
