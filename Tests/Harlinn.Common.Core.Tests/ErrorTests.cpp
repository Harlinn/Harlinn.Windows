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

using namespace Harlinn::Common::Core;

BOOST_AUTO_TEST_SUITE( ErrorTests )

BOOST_AUTO_TEST_CASE( FormatErrorTest )
{
    const WideString noError = FormatError( ERROR_SUCCESS );
    const AnsiString noErrorA = FormatErrorA( ERROR_SUCCESS );
    BOOST_CHECK( noError.empty( ) );
    BOOST_CHECK( noErrorA.empty( ) );

    const WideString fileNotFound = FormatError( ERROR_FILE_NOT_FOUND );
    const AnsiString fileNotFoundA = FormatErrorA( ERROR_FILE_NOT_FOUND );
    BOOST_CHECK( !fileNotFound.empty( ) );
    BOOST_CHECK( !fileNotFoundA.empty( ) );
}

BOOST_AUTO_TEST_CASE( FormatHRESULTTest )
{
    const WideString success = FormatHRESULT( S_OK );
    const bool successMessageMatches = success == L"No error";
    BOOST_CHECK( successMessageMatches );

    const WideString failure = FormatHRESULT( E_FAIL );
    const bool failureContainsCode = failure.find( L"0x80004005" ) != WideString::npos;
    BOOST_CHECK( failureContainsCode );
}

BOOST_AUTO_TEST_CASE( ThrowOSErrorTest )
{
    BOOST_CHECK_NO_THROW( ThrowOSError( ERROR_SUCCESS ) );
    BOOST_CHECK_THROW( ThrowOSError( ERROR_FILE_NOT_FOUND ), SystemException );
}

BOOST_AUTO_TEST_SUITE_END( )
