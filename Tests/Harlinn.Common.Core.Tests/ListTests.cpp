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
#include "HCCList.h"
#include "HCCVector.h"

using namespace Harlinn::Common;
using namespace Harlinn::Common::Core;

template<typename T>
using small_vector = boost::container::small_vector<T, 4096>;

namespace
{
    class LocalFixture
    {
    public:
        LocalFixture( )
        {
        }
        ~LocalFixture( )
        {
        }
    };

    enum class FooBarType
    {
        Number,
        Pointer
    };

    struct Foo
    { 
        FooBarType type = FooBarType::Number;
        union
        {
            double dbl;
            void* ptr;
        };
    };
    struct Bar
    {
        FooBarType type = FooBarType::Number;
        union
        {
            double dbl;
            void* ptr;
        };
        Bar( )
        {
        }
        ~Bar()
        { 
            if ( type == FooBarType::Pointer )
            {
                Byte* p = reinterpret_cast<Byte*>( ptr );
                delete[] p;
            }
        }
    };


    struct Baz : public std::enable_shared_from_this<Baz>
    {
        FooBarType type = FooBarType::Number;
        union
        {
            double dbl;
            void* ptr;
        };
    };


    struct Counted
    {
        static Int64 ctor;
        static Int64 dtor;
        FooBarType type;
        union
        {
            double dbl;
            void* ptr;
        };
        Counted( )
            : type( FooBarType::Number ), dbl(0.0)
        {
            ctor++;
        }
        Counted( const Counted& other )
            : type( other.type ), dbl( other.dbl )
        {
            ctor++;
        }


        ~Counted( )
        {
            if ( type == FooBarType::Pointer )
            {
                Byte* p = reinterpret_cast<Byte*>( ptr );
                delete[] p;
            }
            dtor++;
        }
    };

    Int64 Counted::ctor = 0; 
    Int64 Counted::dtor = 0;

}




BOOST_FIXTURE_TEST_SUITE( ListTests, LocalFixture )


template<typename ContainerT>
void EmplaceBackContainerTestImpl( )
{
    constexpr int Iterations = 2;
    constexpr int ItemCount = 4097;
    for ( int i = 0; i < Iterations; i++ )
    {
        ContainerT container;
        for ( int j = 0; j < ItemCount; j++ )
        {
            container.emplace_back( );
        }
        BOOST_CHECK( container.size() == ItemCount );
    }
}


// --run_test=ListTests/EmplaceBackContainerTest1
BOOST_AUTO_TEST_CASE( EmplaceBackContainerTest1 )
{
    EmplaceBackContainerTestImpl<List<Foo>>( );
    EmplaceBackContainerTestImpl<List<Bar>>( );
    EmplaceBackContainerTestImpl<Vector<Foo>>( );
    EmplaceBackContainerTestImpl<Vector<Bar>>( );
    EmplaceBackContainerTestImpl<std::vector<Foo>>( );
    EmplaceBackContainerTestImpl<std::vector<Bar>>( );
    EmplaceBackContainerTestImpl<small_vector<Foo>>( );
    EmplaceBackContainerTestImpl<small_vector<Bar>>( );
}

// --run_test=ListTests/EmplaceBackContainerTest2
BOOST_AUTO_TEST_CASE( EmplaceBackContainerTest2 )
{
    Counted::ctor = 0;
    Counted::dtor = 0;
    EmplaceBackContainerTestImpl<List<Counted>>( );
    bool listBalanced = Counted::ctor == Counted::dtor;
    BOOST_TEST( listBalanced );

    Counted::ctor = 0;
    Counted::dtor = 0;
    EmplaceBackContainerTestImpl<Vector<Counted>>( );
    bool vectorBalanced = Counted::ctor == Counted::dtor;
    BOOST_TEST( vectorBalanced );

    Counted::ctor = 0;
    Counted::dtor = 0;
    EmplaceBackContainerTestImpl<std::vector<Counted>>( );
    bool stdVectorBalanced = Counted::ctor == Counted::dtor;
    BOOST_TEST( stdVectorBalanced );

    Counted::ctor = 0;
    Counted::dtor = 0;
    EmplaceBackContainerTestImpl<small_vector<Counted>>( );
    bool smallVectorBalanced = Counted::ctor == Counted::dtor;
    BOOST_TEST( smallVectorBalanced );
}

template<typename ContainerT>
void EmplaceBackContainerTest3Impl( )
{
    constexpr int Iterations = 2;
    constexpr int ItemCount = 4097;
    for ( int i = 0; i < Iterations; i++ )
    {
        ContainerT container;
        for ( int j = 0; j < ItemCount; j++ )
        {
            container.emplace_back( std::make_shared<Baz>( ) );
        }
        BOOST_REQUIRE( container.size( ) == ItemCount );
        auto first = container.begin( );
        auto second = first;
        ++second;
        bool distinctValues = *first && *second && *first != *second;
        bool allPresent = true;
        for ( const auto& value : container )
        {
            allPresent = allPresent && static_cast<bool>( value );
        }
        BOOST_TEST( distinctValues );
        BOOST_TEST( allPresent );
    }
}


// --run_test=ListTests/EmplaceBackContainerTest3
BOOST_AUTO_TEST_CASE( EmplaceBackContainerTest3 )
{
    EmplaceBackContainerTest3Impl<List<std::shared_ptr<Baz>>>( );
    EmplaceBackContainerTest3Impl<Vector<std::shared_ptr<Baz>>>( );
    EmplaceBackContainerTest3Impl<std::vector<std::shared_ptr<Baz>>>( );
    EmplaceBackContainerTest3Impl<small_vector<std::shared_ptr<Baz>>>( );
}



template<typename ContainerT>
void IteratorContainerTestImpl1( )
{
    constexpr int OuterIterations = 2;
    constexpr int Iterations = 2;
    constexpr int ItemCount = 4097;
    for ( int i = 0; i < OuterIterations; i++ )
    {
        ContainerT container;
        for ( int j = 0; j < ItemCount; j++ )
        {
            container.emplace_back( );
        }
        BOOST_CHECK( container.size( ) == ItemCount );
        int value = 0;
        for ( auto& entry : container )
        {
            entry.dbl = static_cast<double>( value++ );
        }
        auto itEnd = container.end( );
        for ( int j = 0; j < Iterations; j++ )
        {
            int expected = 0;
            bool ordered = true;
            for( auto it = container.begin(); it != itEnd; ++it )
            {
                ordered = ordered && it->dbl == static_cast<double>( expected++ );
            }
            bool complete = ordered && expected == ItemCount;
            BOOST_TEST( complete );
        }
    }
}

// --run_test=ListTests/IteratorContainerTest1
BOOST_AUTO_TEST_CASE( IteratorContainerTest1 )
{
    IteratorContainerTestImpl1<List<Foo>>( );
    IteratorContainerTestImpl1<List<Bar>>( );
    IteratorContainerTestImpl1<Vector<Foo>>( );
    IteratorContainerTestImpl1<Vector<Bar>>( );
    IteratorContainerTestImpl1<std::vector<Foo>>( );
    IteratorContainerTestImpl1<std::vector<Bar>>( );
    IteratorContainerTestImpl1<small_vector<Foo>>( );
    IteratorContainerTestImpl1<small_vector<Bar>>( );
}

template<typename ContainerT>
void IteratorContainerTestImpl2( )
{
    constexpr int OuterIterations = 2;
    constexpr int Iterations = 2;
    constexpr int ItemCount = 4097;
    for ( int i = 0; i < OuterIterations; i++ )
    {
        ContainerT container;
        for ( int j = 0; j < ItemCount; j++ )
        {
            container.emplace_back( );
        }
        BOOST_CHECK( container.size( ) == ItemCount );
        int value = 0;
        for ( auto& entry : container )
        {
            entry.dbl = static_cast<double>( value++ );
        }
        for ( int j = 0; j < Iterations; j++ )
        {
            int expected = 0;
            bool ordered = true;
            for ( auto& entry : container )
            {
                ordered = ordered && entry.dbl == static_cast<double>( expected++ );
            }
            bool complete = ordered && expected == ItemCount;
            BOOST_TEST( complete );
        }
    }
}

// --run_test=ListTests/IteratorContainerTest2
BOOST_AUTO_TEST_CASE( IteratorContainerTest2 )
{
    IteratorContainerTestImpl2<List<Foo>>( );
    IteratorContainerTestImpl2<List<Bar>>( );
    IteratorContainerTestImpl2<Vector<Foo>>( );
    IteratorContainerTestImpl2<Vector<Bar>>( );
    IteratorContainerTestImpl2<std::vector<Foo>>( );
    IteratorContainerTestImpl2<std::vector<Bar>>( );
    IteratorContainerTestImpl2<small_vector<Foo>>( );
    IteratorContainerTestImpl2<small_vector<Bar>>( );
}


BOOST_AUTO_TEST_SUITE_END( )

