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

#include <benchmark\benchmark.h>
#include <HCCList.h>
#include <HCCVector.h>
#include <boost\container\small_vector.hpp>
#include <memory>
#include <vector>

using namespace Harlinn::Common::Core;

namespace
{
    enum class ValueType
    {
        Number,
        Pointer
    };
    struct Foo
    {
        ValueType type = ValueType::Number;
        union
        {
            double number;
            void* pointer;
        };
    };
    struct Bar
    {
        ValueType type = ValueType::Number;
        union
        {
            double number;
            void* pointer;
        };
        Bar( ) : number( 0 )
        {
        }
        ~Bar( )
        {
            if ( type == ValueType::Pointer )
                delete[] static_cast<unsigned char*>( pointer );
        }
    };
    struct Counted
    {
        static size_t constructors;
        static size_t destructors;
        ValueType type = ValueType::Number;
        union
        {
            double number;
            void* pointer;
        };
        Counted( ) : number( 0 )
        {
            ++constructors;
        }
        Counted( const Counted& other ) : type( other.type ), number( other.number )
        {
            ++constructors;
        }
        ~Counted( )
        {
            if ( type == ValueType::Pointer )
                delete[] static_cast<unsigned char*>( pointer );
            ++destructors;
        }
    };
    size_t Counted::constructors = 0;
    size_t Counted::destructors = 0;
    struct Baz : std::enable_shared_from_this<Baz>
    {
        ValueType type = ValueType::Number;
        union
        {
            double number;
            void* pointer;
        };
    };

    template <typename T>
    using SmallVector = boost::container::small_vector<T, 4096>;

    template <typename Container>
    void Emplace( benchmark::State& state )
    {
        const auto count = static_cast<size_t>( state.range( 0 ) );
        for ( auto ignored : state )
        {
            Container container;
            for ( size_t i = 0; i < count; ++i )
            {
                container.emplace_back( );
            }
            benchmark::DoNotOptimize( container );
            benchmark::ClobberMemory( );
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( count ) );
    }

    template <typename Container>
    void EmplaceShared( benchmark::State& state )
    {
        const auto count = static_cast<size_t>( state.range( 0 ) );
        for ( auto ignored : state )
        {
            Container container;
            for ( size_t i = 0; i < count; ++i )
            {
                container.emplace_back( std::make_shared<Baz>( ) );
            }
            benchmark::DoNotOptimize( container );
            benchmark::ClobberMemory( );
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( count ) );
    }

    template <typename Container, bool rangeFor>
    void Iterate( benchmark::State& state )
    {
        const auto count = static_cast<size_t>( state.range( 0 ) );
        Container container;
        for ( size_t i = 0; i < count; ++i )
        {
            container.emplace_back( );
        }
        for ( auto ignored : state )
        {
            if constexpr ( rangeFor )
            {
                for ( auto& item : container )
                    benchmark::DoNotOptimize( &item );
            }
            else
            {
                const auto end = container.end( );
                for ( auto it = container.begin( ); it != end; ++it )
                    benchmark::DoNotOptimize( &*it );
            }
        }
        state.SetItemsProcessed( state.iterations( ) * static_cast<int64_t>( count ) );
    }

#define REGISTER_VALUE_BENCHMARKS( Container, Value )                                                                                                          \
    BENCHMARK_TEMPLATE( Emplace, Container<Value> )->Arg( 1024 )->Arg( 100000 );                                                                               \
    BENCHMARK_TEMPLATE( Iterate, Container<Value>, false )->Arg( 1024 )->Arg( 100000 );                                                                        \
    BENCHMARK_TEMPLATE( Iterate, Container<Value>, true )->Arg( 1024 )->Arg( 100000 )
#define REGISTER_CONTAINER_BENCHMARKS( Container )                                                                                                             \
    REGISTER_VALUE_BENCHMARKS( Container, Foo );                                                                                                               \
    REGISTER_VALUE_BENCHMARKS( Container, Bar );                                                                                                               \
    BENCHMARK_TEMPLATE( Emplace, Container<Counted> )->Arg( 1024 )->Arg( 100000 );                                                                             \
    BENCHMARK_TEMPLATE( EmplaceShared, Container<std::shared_ptr<Baz>> )->Arg( 1024 )->Arg( 100000 )

    REGISTER_CONTAINER_BENCHMARKS( List );
    REGISTER_CONTAINER_BENCHMARKS( Vector );
    REGISTER_CONTAINER_BENCHMARKS( std::vector );
    REGISTER_CONTAINER_BENCHMARKS( SmallVector );
#undef REGISTER_CONTAINER_BENCHMARKS
#undef REGISTER_VALUE_BENCHMARKS
}

BENCHMARK_MAIN( );
