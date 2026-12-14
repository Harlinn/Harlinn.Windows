#pragma once
#ifndef HCCFLAGS_H_
#define HCCFLAGS_H_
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

#include <HCCString.h>

namespace Harlinn::Common::Core
{
    /// <summary>
    /// Stores named values for an enum or integral converter.
    /// </summary>
    /// <typeparam name="DerivedT">The converter type.</typeparam>
    /// <typeparam name="ValueT">The enum or integral value type.</typeparam>
    /// <typeparam name="StringT">The string type used for names.</typeparam>
    template<typename DerivedT, typename ValueT, typename StringT = WideString>
    class EnumBase
    {
    public:
        using DerivedType = DerivedT;
        using StringType = StringT;
        using CharType = typename StringType::value_type;
        using ValueType = ValueT;
        using IntegerType = typename std::conditional_t<std::is_enum_v<ValueType>, std::underlying_type<ValueType>, std::type_identity<ValueType>>::type;
        static_assert( std::is_integral_v<IntegerType> && !std::is_same_v<IntegerType, bool> );
    protected:
        struct Entry
        {
            StringType Name;
            IntegerType Value;
        };
    protected:
        std::vector<Entry> entries_;
    public:
        EnumBase( ) = default;

        /// <summary>
        /// Registers a name and its associated value.
        /// </summary>
        /// <param name="name">The name to register.</param>
        /// <param name="value">The value associated with the name.</param>
        /// <returns>The converter, allowing registrations to be chained.</returns>
        /// <remarks>Duplicate names and values are searched in registration order.</remarks>
        DerivedType& Add( const StringType& name, ValueType value )
        {
            entries_.emplace_back( name, static_cast< IntegerType >( value ) );
            return static_cast< DerivedType& >( *this );
        }
    protected:
        DerivedType& Add( const CharType* name, ValueType value )
        {
            return Add( StringType( name ), value );
        }
        const Entry* Find( const StringType& name ) const
        {
            size_t count = entries_.size( );
            for ( size_t i = 0; i < count; i++ )
            {
                const auto& entry = entries_[ i ];
                if ( entry.Name == name )
                {
                    return std::addressof( entry );
                }
            }
            return nullptr;
        }

        const Entry* Find( IntegerType value ) const
        {
            size_t count = entries_.size( );
            for ( size_t i = 0; i < count; i++ )
            {
                const auto& entry = entries_[ i ];
                if ( entry.Value == value )
                {
                    return std::addressof( entry );
                }
            }
            return nullptr;
        }
    };


    /// <summary>
    /// Converts bit masks to and from registered names.
    /// </summary>
    /// <typeparam name="ValueT">The enum or integral mask type.</typeparam>
    /// <typeparam name="StringT">The string type used for names.</typeparam>
    /// <remarks>Entries are considered in registration order. An entry is used only when all of its bits are present and it contributes at least one new bit.</remarks>
    template<typename ValueT, typename StringT = WideString>
    class Flags : public EnumBase<Flags<ValueT, StringT>, ValueT, StringT>
    {
    public:
        using Base = EnumBase<Flags<ValueT, StringT>, ValueT, StringT>;
        using StringType = typename Base::StringType;
        using CharType = typename Base::CharType;
        using ValueType = typename Base::ValueType;
        using IntegerType = typename Base::IntegerType;
    private:
        using Entry = typename Base::Entry;
        CharType separator_ = static_cast< CharType >( '|' );
    public:
        Flags( ) = default;
        Flags( CharType separator )
            : separator_( separator )
        { }

    public:
        /// <summary>
        /// Attempts to format a mask using the registered names.
        /// </summary>
        /// <param name="value">The mask to format.</param>
        /// <param name="result">Receives the formatted name on success; unchanged if the mask cannot be represented.</param>
        /// <returns>True if the mask can be represented; otherwise false.</returns>
        bool TryToString( ValueType value, StringType& result ) const
        {
            const auto intValue = static_cast<IntegerType>( value );
            if ( intValue == 0 )
            {
                const auto entry = Base::Find( IntegerType( 0 ) );
                if ( entry )
                {
                    result = entry->Name;
                    return true;
                }
                return false;
            }

            IntegerType processedValue = 0;
            StringType formatted;
            bool isFirst = true;
            for ( const auto& entry : Base::entries_ )
            {
                if ( entry.Value != 0 && ( intValue & entry.Value ) == entry.Value &&
                    ( processedValue & entry.Value ) != entry.Value )
                {
                    if ( !isFirst )
                    {
                        formatted.push_back( separator_ );
                    }
                    formatted.append( entry.Name.data( ), entry.Name.size( ) );
                    processedValue = static_cast<IntegerType>( processedValue | entry.Value );
                    if ( processedValue == intValue )
                    {
                        result = std::move( formatted );
                        return true;
                    }
                    isFirst = false;
                }
            }
            return false;
        }

        template<bool ThrowException>
        StringType ToString( ValueType value, const StringType& defaultResult ) const
        {
            StringType result;
            if ( TryToString( value, result ) )
            {
                return result;
            }
            if constexpr ( ThrowException )
            {
                if ( Base::entries_.empty( ) )
                {
                    throw InvalidOperationException( );
                }
                throw ArgumentException( L"value" );
            }
            return defaultResult;
        }
    public:
        StringType ToString( ValueType value, const StringType& defaultResult ) const
        {
            return ToString<false>( value, defaultResult );
        }

        StringType ToString( ValueType value ) const
        {
            return ToString<true>( value, StringType() );
        }

    public:

        bool TryParse( const StringType& str, ValueType& value ) const
        {
            const auto trimmedStr = Trim( str );
            const auto length = trimmedStr.size( );
            if ( length == 0 || Base::entries_.empty( ) )
            {
                return false;
            }

            IntegerType intValue = 0;
            bool foundPart = false;
            size_t start = 0;
            for ( size_t i = 0; i <= length; ++i )
            {
                if ( i == length || trimmedStr[ i ] == separator_ )
                {
                    if ( i != start )
                    {
                        const StringType part( trimmedStr.data( ) + start, i - start );
                        const auto entry = Base::Find( Trim( part ) );
                        if ( !entry )
                        {
                            return false;
                        }
                        intValue = static_cast<IntegerType>( intValue | entry->Value );
                        foundPart = true;
                    }
                    start = i + 1;
                }
            }
            if ( foundPart )
            {
                value = static_cast<ValueType>( intValue );
            }
            return foundPart;
        }

        ValueType Parse( const StringType& str ) const
        {
            ValueType result{};
            if ( TryParse( str, result ) == false )
            {
                throw ArgumentException( L"str" );
            }
            return result;
        }

        ValueType Parse( const StringType& str, ValueType defaultValue ) const
        {
            ValueType result{};
            if ( TryParse( str, result ) == false )
            {
                return defaultValue;
            }
            return result;
        }
    };

    /// <summary>
    /// Converts individual enum or integral values to and from registered names.
    /// </summary>
    /// <typeparam name="ValueT">The enum or integral value type.</typeparam>
    /// <typeparam name="StringT">The string type used for names.</typeparam>
    template<typename ValueT, typename StringT = WideString>
    class Enum : public EnumBase<Enum<ValueT, StringT>, ValueT, StringT>
    {
    public:
        using Base = EnumBase<Enum<ValueT, StringT>, ValueT, StringT>;
        using StringType = typename Base::StringType;
        using CharType = typename Base::CharType;
        using ValueType = typename Base::ValueType;
        using IntegerType = typename Base::IntegerType;
    private:
        using Entry = typename Base::Entry;
    public:
        Enum( ) = default;

    public:
        /// <summary>
        /// Attempts to format a registered value.
        /// </summary>
        /// <param name="value">The value to format.</param>
        /// <param name="result">Receives the registered name on success; unchanged if the value is unknown.</param>
        /// <returns>True if the value is registered; otherwise false.</returns>
        bool TryToString( ValueType value, StringType& result ) const
        {
            const auto entry = Base::Find( static_cast<IntegerType>( value ) );
            if ( !entry )
            {
                return false;
            }
            result = entry->Name;
            return true;
        }

        StringType ToString( ValueType value ) const
        {
            auto intValue = static_cast< IntegerType >( value );
            auto entry = Base::Find( intValue );
            if ( entry == nullptr)
            {
                throw ArgumentException( "value" );
            }
            return entry->Name;
        }

        StringType ToString( ValueType value, const StringType& defaultResult ) const
        {
            auto intValue = static_cast< IntegerType >( value );
            auto entry = Base::Find( intValue );
            if ( entry == nullptr )
            {
                return defaultResult;
            }
            return entry->Name;
        }

        bool TryParse( const StringType& str, ValueType& value ) const
        {
            auto trimmedStr = Trim( str );
            auto entry = Base::Find( trimmedStr );
            if ( entry )
            {
                value = static_cast< ValueType >(entry->Value);
                return true;
            }
            return false;
        }

        ValueType Parse( const StringType& str ) const
        {
            ValueType result{};
            if ( TryParse( str, result ) == false )
            {
                throw ArgumentException( L"str" );
            }
            return result;
        }

        ValueType Parse( const StringType& str, ValueType defaultValue ) const
        {
            ValueType result{};
            if ( TryParse( str, result ) == false )
            {
                return defaultValue;
            }
            return result;
        }

    };
}





#endif
