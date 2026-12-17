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

#include <HODBC.h>
#include <HCCXml.h>
#include <HCCIO.h>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>
#include <ODBCTestFixture.h>

using namespace Harlinn::Common;
using namespace Harlinn::ODBC;
using namespace Harlinn;

BOOST_FIXTURE_TEST_SUITE( EnvironmentTests, LocalFixture )

BOOST_AUTO_TEST_CASE( OdbcExceptionPreservesDiagnostics )
{
    OdbcDiagnosticRecord diagnostic;
    diagnostic.sqlState = L"42S02";
    diagnostic.nativeError = 208;
    diagnostic.message = L"Invalid object name";
    const OdbcException exception( SQL_ERROR, { diagnostic } );
    const bool returnCodePreserved = exception.ReturnCode( ) == SQL_ERROR;
    const bool nativeErrorPreserved = exception.code( ).value( ) == diagnostic.nativeError;
    const bool categoryPreserved = &exception.code( ).category( ) == &OdbcErrorCategory( );
    const bool diagnosticCountPreserved = exception.Diagnostics( ).size( ) == 1;
    const bool diagnosticPreserved = diagnosticCountPreserved &&
        exception.Diagnostics( ).front( ).sqlState == diagnostic.sqlState &&
        exception.Diagnostics( ).front( ).nativeError == diagnostic.nativeError &&
        exception.Diagnostics( ).front( ).message == diagnostic.message;
    BOOST_TEST( returnCodePreserved );
    BOOST_TEST( nativeErrorPreserved );
    BOOST_TEST( categoryPreserved );
    BOOST_TEST( diagnosticCountPreserved );
    BOOST_TEST( diagnosticPreserved );
}

// --run_test=EnvironmentTests/ConstructorTest1
BOOST_AUTO_TEST_CASE( ConstructorTest1 )
{
    ODBC::Environment environment;
    BOOST_CHECK( environment.Handle( ) == ODBC::Environment::InvalidHandle );
}

// --run_test=EnvironmentTests/ConstructorTest2
BOOST_AUTO_TEST_CASE( ConstructorTest2 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );
}

// --run_test=EnvironmentTests/DriversTest1
BOOST_AUTO_TEST_CASE( DriversTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );

    auto drivers = environment.Drivers( FetchOrientation::First );
    BOOST_CHECK( drivers.size( ) > 0 );
}

// --run_test=EnvironmentTests/DataSourcesTest1
BOOST_AUTO_TEST_CASE( DataSourcesTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );

    auto dataSources = environment.DataSources( FetchOrientation::First );
    BOOST_CHECK( dataSources.size( ) > 0 );
}

// --run_test=EnvironmentTests/ConnectToDataSourceTest1
BOOST_AUTO_TEST_CASE( ConnectToDataSourceTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );

    auto connection = environment.Connect( DataSource );
    BOOST_CHECK( connection.Handle( ) != ODBC::Connection::InvalidHandle );

}

// --run_test=EnvironmentTests/ConnectionGetFunctionsTest1
BOOST_AUTO_TEST_CASE( ConnectionGetFunctionsTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );

    auto connection = environment.Connect( DataSource );
    BOOST_CHECK( connection.Handle( ) != ODBC::Connection::InvalidHandle );

    SQLUSMALLINT supportedFunctions[SQL_API_ODBC3_ALL_FUNCTIONS_SIZE];
    connection.GetFunctions( SQL_API_ODBC3_ALL_FUNCTIONS, supportedFunctions );

    bool SQLTablesSupported = SQL_FUNC_EXISTS( supportedFunctions, SQL_API_SQLTABLES );
    BOOST_CHECK( SQLTablesSupported );

}


// --run_test=EnvironmentTests/SetCurrentCatalogTest1
BOOST_AUTO_TEST_CASE( SetCurrentCatalogTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    BOOST_CHECK( environment.Handle( ) != ODBC::Environment::InvalidHandle );

    auto connection = environment.Connect( DataSource );
    BOOST_CHECK( connection.Handle( ) != ODBC::Connection::InvalidHandle );

    auto rc = connection.SetCurrentCatalog( DatabaseName );
    BOOST_CHECK( rc >= Result::Success );

    auto currentCatalog = connection.CurrentCatalog( );
    bool areEqual = currentCatalog == DatabaseName;
    BOOST_CHECK( areEqual );
}


class DateReaderTest1DateReader : public DataReader
{
    Int64 id_ = 0;
    ODBC::TimeStamp ts_;
    Int32 flags_ = 0;
    Double value_ = 0.0;
public:
    static constexpr SQLUSMALLINT ID_ID = 1;
    static constexpr SQLUSMALLINT TS_ID = 2;
    static constexpr SQLUSMALLINT FLAGS_ID = 3;
    static constexpr SQLUSMALLINT VALUE_ID = 4;

    using Base = DataReader;

    DateReaderTest1DateReader(const ODBC::Statement* statement)
        : Base( statement )
    {
        BindInt64( ID_ID, &id_, nullptr );
        BindTimeStamp( TS_ID, &ts_, nullptr );
        BindInt32( FLAGS_ID, &flags_, nullptr );
        BindDouble( VALUE_ID, &value_, nullptr );
    }

    constexpr Int64 Id( ) const noexcept
    {
        return id_;
    }
    constexpr const ODBC::TimeStamp& Timestamp( ) const noexcept
    {
        return ts_;
    }
    constexpr Int32 Flags( ) const noexcept
    {
        return flags_;
    }
    constexpr Double Value( ) const noexcept
    {
        return value_;
    }

};


// --run_test=EnvironmentTests/DateReaderTest1
BOOST_AUTO_TEST_CASE( DateReaderTest1 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    auto connection = environment.Connect( DataSource );
    auto rc = connection.SetCurrentCatalog( DatabaseName );
    auto currentCatalog = connection.CurrentCatalog( );
    bool areEqual = currentCatalog == DatabaseName;
    BOOST_CHECK( areEqual );

    auto statement = connection.CreateStatement( );
    auto reader = statement.ExecuteReader<DateReaderTest1DateReader>( L"select Id, Ts, Flags, val from TimeseriesValue1" );

    while ( reader->Read( ) )
    {
    }

}

// --run_test=EnvironmentTests/DateReaderTest2
BOOST_AUTO_TEST_CASE( DateReaderTest2 )
{
    ODBC::Environment environment = ODBC::Environment::Create( );
    auto connection = environment.Connect( DataSource );
    auto rc = connection.SetCurrentCatalog( DatabaseName );
    auto currentCatalog = connection.CurrentCatalog( );
    bool areEqual = currentCatalog == DatabaseName;
    BOOST_CHECK( areEqual );

    auto statement = connection.CreateStatement( );
    Int64 id = 2;
    statement.BindInt64Parameter( 1, &id, nullptr, ParameterDirection::Input );
    auto reader = statement.ExecuteReader<DateReaderTest1DateReader>( L"select Id, Ts, Flags, val from TimeseriesValue1 where Id = ?" );

    while ( reader->Read( ) )
    {

    }

}









BOOST_AUTO_TEST_SUITE_END( )