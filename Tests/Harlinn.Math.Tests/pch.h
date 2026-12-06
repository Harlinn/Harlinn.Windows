#pragma once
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

#include <Harlinn/Math/VectorMath.h>
#include <HCCString.h>
#include <HCCTestUtils.h>
#include <pbrto/util/vecmath.h>
#include <pbrto/util/transform.h>
#include <DirectXMath.h>

#include <cmath>
#include <cstdlib>

#define BOOST_TEST_DYN_LINK
#include <boost/test/unit_test.hpp>

#include <HUTFixture.h>
#include <HUTVectorMath.h>

template<typename ValueT, size_t N >
using RandomGenerator = Harlinn::Common::Core::Test::Generators::RandomGenerator<ValueT, N>;

using Harlinn::Common::Core::Test::Deviation;

namespace Harlinn::Common::Core::Test::Generators::Internal
{
    inline constexpr size_t RangeTestSampleCount = 100'000;

    inline bool ExhaustiveRangeTestsEnabled( )
    {
        static const bool enabled = std::getenv( "HARLINN_MATH_TESTS_EXHAUSTIVE" ) != nullptr;
        return enabled;
    }

    template<typename FloatT>
    class SampledRangeGenerator : public RangeGenerator<FloatT>
    {
        using Base = RangeGenerator<FloatT>;
        size_t sampleIndex_ = 0;

    public:
        SampledRangeGenerator( FloatT lowerBound, FloatT upperBound )
            : Base( lowerBound, upperBound )
        {
        }

        FloatT operator( )( )
        {
            if ( ExhaustiveRangeTestsEnabled( ) )
            {
                return Base::operator( )( );
            }

            auto fraction = static_cast<FloatT>( sampleIndex_++ ) / static_cast<FloatT>( RangeTestSampleCount - 1 );
            return std::lerp( this->LowerBound, this->UpperBound, fraction );
        }

        bool InRange( ) const
        {
            if ( ExhaustiveRangeTestsEnabled( ) )
            {
                return Base::InRange( );
            }
            return sampleIndex_ < RangeTestSampleCount;
        }
    };
}

