#include "pch.h"
#include <HCCTaggedPtr.h>

namespace
{
    struct FirstAlternative
    {
        int value = 11;
    };

    struct SecondAlternative
    {
        int value = 22;
    };

    using TestPointer = Harlinn::Common::Core::TaggedPtr<FirstAlternative, SecondAlternative>;
} // namespace

BOOST_AUTO_TEST_SUITE( TaggedPtrTests )

BOOST_AUTO_TEST_CASE( DispatchPreservesMutableReferences )
{
    FirstAlternative first;
    SecondAlternative second;
    auto getValue = []( auto* ptr ) -> int&
    { return ptr->value; };
    static_assert( std::is_same_v<decltype( std::declval<TestPointer&>( ).Dispatch( getValue ) ), int&> );

    for ( TestPointer ptr : { TestPointer( &first ), TestPointer( &second ) } )
    {
        int& value = ptr.Dispatch( getValue );
        bool sameAddress = &value == ( ptr.Is<FirstAlternative>( ) ? &first.value : &second.value );
        BOOST_TEST( sameAddress );
        value = 37;
    }
    bool modifiedFirst = first.value == 37;
    bool modifiedSecond = second.value == 37;
    BOOST_TEST( modifiedFirst );
    BOOST_TEST( modifiedSecond );
}

BOOST_AUTO_TEST_CASE( DispatchPreservesConstReferences )
{
    FirstAlternative first;
    SecondAlternative second;
    auto getValue = []( auto* ptr ) -> const int&
    {
        static_assert( std::is_const_v<std::remove_pointer_t<decltype( ptr )>> );
        return ptr->value;
    };
    static_assert( std::is_same_v<decltype( std::declval<const TestPointer&>( ).Dispatch( getValue ) ), const int&> );

    for ( const TestPointer ptr : { TestPointer( &first ), TestPointer( &second ) } )
    {
        const int& value = ptr.Dispatch( getValue );
        bool sameAddress = &value == ( ptr.Is<FirstAlternative>( ) ? &first.value : &second.value );
        BOOST_TEST( sameAddress );
    }
}

BOOST_AUTO_TEST_CASE( DispatchPreservesRvalueReferences )
{
    SecondAlternative second;
    TestPointer ptr( &second );
    auto getValue = []( auto* value ) -> int&&
    { return std::move( value->value ); };
    static_assert( std::is_same_v<decltype( ptr.Dispatch( getValue ) ), int&&> );
    int&& value = ptr.Dispatch( getValue );
    bool sameAddress = &value == &second.value;
    BOOST_TEST( sameAddress );
}

BOOST_AUTO_TEST_CASE( DispatchSupportsCommonValuesAndVoid )
{
    FirstAlternative first;
    SecondAlternative second;
    auto getValue = []( auto* ptr )
    {
        if constexpr ( std::is_same_v<decltype( ptr ), FirstAlternative*> )
            return ptr->value;
        else
            return static_cast<double>( ptr->value );
    };
    static_assert( std::is_same_v<decltype( std::declval<TestPointer&>( ).Dispatch( getValue ) ), double> );
    bool firstValue = TestPointer( &first ).Dispatch( getValue ) == 11.;
    bool secondValue = TestPointer( &second ).Dispatch( getValue ) == 22.;
    BOOST_TEST( firstValue );
    BOOST_TEST( secondValue );
    TestPointer( &second ).Dispatch( []( auto* ptr )
                                     { ptr->value = 41; } );
    bool modified = second.value == 41;
    BOOST_TEST( modified );
}

BOOST_AUTO_TEST_CASE( DispatchSupportsMoveOnlyValues )
{
    FirstAlternative first;
    TestPointer ptr( &first );
    auto value = ptr.Dispatch( []( auto* alternative )
                               { return std::make_unique<int>( alternative->value ); } );
    bool correctValue = *value == 11;
    BOOST_TEST( correctValue );
}

BOOST_AUTO_TEST_SUITE_END( )
