#pragma once
#ifndef HARLINN_COMMON_CORE_HCCBINARY_H_
#define HARLINN_COMMON_CORE_HCCBINARY_H_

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

#include <HCCIterator.h>
#include <HCCLib.h>
#include <HCCExport.h>
#include <HCCBufferAlgorithms.h>
#include <atomic>
#include <iterator>
#include <new>
#include <stdexcept>
#include <vector>

namespace Harlinn::Common::Core
{
    /// <summary>
    /// A reference-counted, copy-on-write buffer of arbitrary bytes.
    /// </summary>
    /// <remarks>
    /// All bytes, including zero, are data. Comparisons use unsigned-byte lexicographic order.
    /// Copies share storage until mutation, unless a writable view has been exposed; subsequent
    /// copies then own independent storage. As with other containers, mutation may invalidate views.
    /// Concurrent access to the same Binary object requires external synchronization.
    /// </remarks>
    class Binary
    {
        struct Data
        {
            size_t referenceCount_ = 1;
            size_t size_ = 0;
            size_t capacity_ = 0;
            bool writableViewExposed_ = false;
#pragma warning(push)
#pragma warning(disable:4200)
            Byte buffer_[ 0 ];
#pragma warning(pop)

            size_t AddRef( ) noexcept
            {
                return std::atomic_ref<size_t>( referenceCount_ ).fetch_add( 1, std::memory_order_relaxed ) + 1;
            }

            size_t DecRef( ) noexcept
            {
                return std::atomic_ref<size_t>( referenceCount_ ).fetch_sub( 1, std::memory_order_acq_rel ) - 1;
            }

            size_t ReferenceCount( ) noexcept
            {
                return std::atomic_ref<size_t>( referenceCount_ ).load( std::memory_order_acquire );
            }

            constexpr bool Contains( const Byte* ptr ) noexcept
            {
                return Internal::BufferAlgorithms<Byte>::Contains( buffer_, size_, ptr );
            }
            constexpr bool Contains( const Byte* ptr, size_t startPosition ) noexcept
            {
                return Internal::BufferAlgorithms<Byte>::Contains( buffer_, size_, ptr, startPosition );
            }
        };
    public:
        using value_type = Byte;

        using pointer = Byte*;
        using const_pointer = const Byte*;
        using reference = Byte&;
        using const_reference = const Byte&;
        using size_type = size_t;
        using difference_type = ptrdiff_t;

        using iterator = Internal::PointerIterator<Binary>;
        using const_iterator = Internal::ConstPointerIterator<Binary>;
        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;


        static constexpr size_type npos = MAXUINT64;
        static constexpr size_type AllocationGranularity = 64;
        
        static constexpr size_t BufferHeaderSize = offsetof( Data, buffer_ );
    private:
        Data* data_ = nullptr;

        static constexpr size_type MaximumLength = Internal::BufferAlgorithms<Byte>::MaximumLength( BufferHeaderSize, AllocationGranularity );

        static size_type CheckedLengthSum( size_type first, size_type second )
        {
            if ( !Internal::BufferAlgorithms<Byte>::CanAdd( first, second, MaximumLength ) )
            {
                throw std::length_error( "Binary length exceeds the maximum supported size" );
            }
            return first + second;
        }

        static constexpr size_type AllocationByteCountForLengthNotZero( size_type length ) noexcept
        {
            return Internal::BufferAlgorithms<Byte>::AllocationSize( length, BufferHeaderSize, AllocationGranularity );
        }

        static Data* Allocate( size_type size, size_type capacity )
        {
            CheckedLengthSum( capacity, 0 );
            const auto allocationByteCount = AllocationByteCountForLengthNotZero( capacity );
            auto* memory = malloc( allocationByteCount );
            if ( !memory )
            {
                throw std::bad_alloc( );
            }
            auto* data = ::new ( memory ) Data;
            data->size_ = size;
            data->capacity_ = ( std::min )( allocationByteCount - BufferHeaderSize, MaximumLength );
            return data;
        }

        static Data* Allocate( size_type size )
        {
            return Allocate( size, size );
        }

        static void ReleaseData( Data* data )
        {
            if ( data && data->DecRef( ) == 0 )
            {
                data->~Data( );
                free( data );
            }
        }

        Byte* ExtendIntoNewBuffer( size_t extendSize )
        {
            auto currentSize = data_->size_;
            auto newSize = currentSize + extendSize;
            auto newData = Allocate( newSize, ( std::max )( newSize, data_->capacity_ ) );
            if ( currentSize )
            {
                memcpy( newData->buffer_, data_->buffer_, currentSize );
            }
            auto* tmp = data_;
            data_ = newData;
            ReleaseData( tmp );
            return &newData->buffer_[ currentSize ];
        }

        Byte* ExtendCurrentBuffer( size_t extendSize )
        {
            auto currentSize = data_->size_;
            data_->size_ += extendSize;
            return &data_->buffer_[ currentSize ];
        }

        Byte* Extend( size_t extendSize )
        {
            const auto newSize = CheckedLengthSum( data_ ? data_->size_ : 0, extendSize );
            if ( data_ )
            {
                if ( data_->ReferenceCount( ) == 1 && newSize <= data_->capacity_ )
                {
                    return ExtendCurrentBuffer( extendSize );
                }
                return ExtendIntoNewBuffer( extendSize );
            }
            data_ = Allocate( extendSize );
            return data_->buffer_;
        }

        void RangeCheck( const_iterator position ) const
        {
            if ( ToIndex( position ) == size( ) )
            {
                throw std::out_of_range( "position >= end()" );
            }
        }



        Byte* Erase( size_t offset, size_t numberOfCharactersToErase )
        {
            if ( !data_ )
            {
                return nullptr;
            }
            const auto currentSize = data_->size_;
            if ( offset >= currentSize )
            {
                return data_->buffer_ + currentSize;
            }
            const auto count = ( std::min )( numberOfCharactersToErase, currentSize - offset );
            if ( !count )
            {
                return data_->buffer_ + offset;
            }
            const auto newSize = currentSize - count;
            const auto remainingSize = currentSize - offset - count;
            if ( data_->ReferenceCount( ) == 1 )
            {
                if ( remainingSize )
                {
                    memmove( data_->buffer_ + offset, data_->buffer_ + offset + count, remainingSize );
                }
                data_->size_ = newSize;
            }
            else
            {
                auto* replacement = Allocate( newSize, data_->capacity_ );
                CopyBytes( replacement->buffer_, data_->buffer_, offset );
                CopyBytes( replacement->buffer_ + offset, data_->buffer_ + offset + count, remainingSize );
                ReleaseData( data_ );
                data_ = replacement;
            }
            return data_->buffer_ + offset;
        }


        static void ValidateSource( const Byte* source, size_type size )
        {
            if ( size && !source )
            {
                throw std::invalid_argument( "Binary source cannot be null" );
            }
        }

        static void CopyBytes( Byte* destination, const Byte* source, size_type size ) noexcept
        {
            if ( size )
            {
                memcpy( destination, source, size );
            }
        }

        static size_type RangeLength( const Byte* first, const Byte* last )
        {
            if ( first == last )
            {
                return 0;
            }
            if ( !first || !last || std::less<const Byte*>{}( last, first ) )
            {
                throw std::invalid_argument( "Invalid Binary source range" );
            }
            return static_cast<size_type>( last - first );
        }

        static Data* Initialize( const Byte* string, size_type size )
        {
            ValidateSource( string, size );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string, size );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( size_type size )
        {
            if ( size )
            {
                Data* data = Allocate( size );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( const Byte* string1, size_type size1, const Byte* string2, size_type size2 )
        {
            auto size = CheckedLengthSum( size1, size2 );
            ValidateSource( string1, size1 );
            ValidateSource( string2, size2 );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string1, size1 );
                CopyBytes( data->buffer_ + size1, string2, size2 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( Byte value, size_type count, const Byte* string2, size_type size2 )
        {
            auto size = CheckedLengthSum( count, size2 );
            ValidateSource( string2, size2 );
            if ( size )
            {
                Data* data = Allocate( size );
                memset( data->buffer_, value, count );
                CopyBytes( data->buffer_ + count, string2, size2 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( const Byte* string1, size_type size1, Byte value, size_type count )
        {
            auto size = CheckedLengthSum( size1, count );
            ValidateSource( string1, size1 );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string1, size1 );
                memset( data->buffer_ + size1, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }



        static Data* Initialize( const Byte* string1, size_type size1, const Byte* string2, size_type size2, const Byte* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, size2 ), size3 );
            ValidateSource( string1, size1 );
            ValidateSource( string2, size2 );
            ValidateSource( string3, size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string1, size1 );
                CopyBytes( data->buffer_ + size1, string2, size2 );
                CopyBytes( data->buffer_ + size1 + size2, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( Byte value, size_type count, const Byte* string2, size_type size2, const Byte* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( count, size2 ), size3 );
            ValidateSource( string2, size2 );
            ValidateSource( string3, size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                memset( data->buffer_, value, count );
                CopyBytes( data->buffer_ + count, string2, size2 );
                CopyBytes( data->buffer_ + count + size2, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }


        static Data* Initialize( const Byte* string1, size_type size1, Byte value, size_type count, const Byte* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, count ), size3 );
            ValidateSource( string1, size1 );
            ValidateSource( string3, size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string1, size1 );
                memset( data->buffer_ + size1, value, count );
                CopyBytes( data->buffer_ + size1 + count, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* Initialize( const Byte* string1, size_type size1, const Byte* string2, size_type size2, Byte value, size_type count )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, size2 ), count );
            ValidateSource( string1, size1 );
            ValidateSource( string2, size2 );
            if ( size )
            {
                Data* data = Allocate( size );
                CopyBytes( data->buffer_, string1, size1 );
                CopyBytes( data->buffer_ + size1, string2, size2 );
                memset( data->buffer_ + size1 + size2, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }



        template<typename InputIt>
        static Data* Initialize( InputIt first, InputIt last )
        {
            std::vector<Byte> values;
            for ( ; first != last; ++first )
            {
                values.push_back( *first );
            }
            return Initialize( values.data( ), values.size( ) );
        }



        static Data* Initialize( size_type count, Byte value )
        {
            if ( count )
            {
                Data* data = Allocate( count );
                memset( data->buffer_, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        static Data* CopyData( Data* source )
        {
            if ( !source )
            {
                return nullptr;
            }
            if ( source->writableViewExposed_ )
            {
                auto* copy = Allocate( source->size_, source->capacity_ );
                CopyBytes( copy->buffer_, source->buffer_, source->size_ );
                return copy;
            }
            source->AddRef( );
            return source;
        }

        iterator WritableIterator( Byte* position ) noexcept
        {
            if ( data_ )
            {
                data_->writableViewExposed_ = true;
            }
            return iterator( position );
        }
    public:
        constexpr Binary( ) noexcept = default;

        explicit Binary( const Byte* buffer, size_type size )
            : data_( Initialize( buffer, size ) )
        {
        }

        explicit Binary( size_type size )
            : data_( Initialize( size ) )
        {
        }

        template<typename T, size_t N>
            requires (sizeof(T) == 1)
        explicit Binary( const T( &array )[ N ] )
            : data_( Initialize( reinterpret_cast<const Byte*>(array), N ) )
        {
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, Byte>
        explicit Binary( const SpanT& span )
            : data_( Initialize( span.data( ), span.size( ) ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, const Byte* buffer2, size_type size2 )
            : data_( Initialize( buffer1, size1, buffer2, size2 ) )
        {
        }

        Binary( Byte value, size_type count, const Byte* buffer2, size_type size2 )
            : data_( Initialize( value, count, buffer2, size2 ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, Byte value, size_type count )
            : data_( Initialize( buffer1, size1, value, count ) )
        {
        }

        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, Byte>
        Binary( Byte value, size_type count, const SpanT& span )
            : data_( Initialize( value, count, span.data( ), span.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, Byte>
        Binary( Byte value, const SpanT& span )
            : data_( Initialize( value, 1, span.data( ), span.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, Byte>
        Binary( const SpanT& span, Byte value, size_type count )
            : data_( Initialize( span.data( ), span.size( ), value, count ) )
        {
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, Byte>
        Binary( const SpanT& span, Byte value )
            : data_( Initialize( span.data( ), span.size( ), value, 1 ) )
        {
        }



        Binary( const Byte* buffer1, size_type size1, const Byte* buffer2, size_type size2, const Byte* buffer3, size_type size3 )
            : data_( Initialize( buffer1, size1, buffer2, size2, buffer3, size3 ) )
        {
        }

        Binary( Byte value, size_type count, const Byte* buffer2, size_type size2, const Byte* buffer3, size_type size3 )
            : data_( Initialize( value, count, buffer2, size2, buffer3, size3 ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, Byte value, size_type count, const Byte* buffer3, size_type size3 )
            : data_( Initialize( buffer1, size1, value, count, buffer3, size3 ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, const Byte* buffer2, size_type size2, Byte value, size_type count )
            : data_( Initialize( buffer1, size1, buffer2, size2, value, count ) )
        {
        }

        Binary( Byte value, const Byte* buffer2, size_type size2, const Byte* buffer3, size_type size3 )
            : data_( Initialize( value, 1, buffer2, size2, buffer3, size3 ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, Byte value, const Byte* buffer3, size_type size3 )
            : data_( Initialize( buffer1, size1, value, 1, buffer3, size3 ) )
        {
        }

        Binary( const Byte* buffer1, size_type size1, const Byte* buffer2, size_type size2, Byte value )
            : data_( Initialize( buffer1, size1, buffer2, size2, value, 1 ) )
        {
        }


        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( Byte value, size_type count, const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( value, count, span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( const SpanT1& span1, Byte value, size_type count, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), value, count, span2.data( ), span2.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( const SpanT1& span1, const SpanT2& span2, Byte value, size_type count )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), value, count ) )
        {
        }


        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( Byte value, const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( value, 1, span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( const SpanT1& span1, Byte value, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), value, 1, span2.data( ), span2.size( ) ) )
        {
        }

        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte> )
        Binary( const SpanT1& span1, const SpanT2& span2, Byte value )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), value, 1 ) )
        {
        }




        template<SimpleSpanLike SpanT1, SimpleSpanLike SpanT2, SimpleSpanLike SpanT3>
            requires ( std::is_same_v<typename SpanT1::value_type, Byte>&& std::is_same_v<typename SpanT2::value_type, Byte>&& std::is_same_v<typename SpanT3::value_type, Byte> )
        Binary( const SpanT1& span1, const SpanT2& span2, const SpanT3& span3 )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), span3.data( ), span3.size( ) ) )
        {
        }


        Binary( const_iterator first, const_iterator last )
            : Binary( first.ptr_, last.ptr_ )
        {
        }

        Binary( const_pointer first, const_pointer last )
            : data_( Initialize( first, RangeLength( first, last ) ) )
        {
        }

        template<std::input_iterator InputIt>
            requires ( !std::is_convertible_v<InputIt, const_pointer> )
        Binary( InputIt first, InputIt last )
            : data_( Initialize( first, last ) )
        {
        }


        Binary( size_type count, Byte value )
            : data_( Initialize( count, value ) )
        {
        }

        Binary( const Binary& other )
            : data_( CopyData( other.data_ ) )
        {
        }

        Binary( Binary&& other ) noexcept
            : data_( other.data_ )
        {
            other.data_ = nullptr;
        }

        ~Binary( )
        {
            ReleaseData( data_ );
        }

        Binary& operator = ( nullptr_t )
        {
            if ( data_ )
            {
                ReleaseData( data_ );
                data_ = nullptr;
            }
            return *this;
        }

        Binary& operator = ( const Binary& other )
        {
            if ( other.data_ != data_ )
            {
                auto* replacement = CopyData( other.data_ );
                ReleaseData( data_ );
                data_ = replacement;
            }
            return *this;
        }

        Binary& operator = ( Binary&& other ) noexcept
        {
            std::swap( other.data_, data_ );
            return *this;
        }

        [[nodiscard]] bool IsUnique( ) const noexcept
        {
            return data_ ? data_->ReferenceCount( ) == 1 : false;
        }

        [[nodiscard]] Binary Clone( ) const
        {
            if ( data_ )
            {
                return Binary( data_->buffer_, data_->size_ );
            }
            return {};
        }

        /// <summary>Returns a writable view, detaching shared storage if necessary.</summary>
        /// <returns>A view of all bytes in this buffer.</returns>
        [[nodiscard]] std::span<value_type> ToSpan( )
        {
            auto* buffer = data( );
            return data_ ? std::span<value_type>( buffer, data_->size_ ) : std::span<value_type>( );
        }

        /// <summary>Returns a read-only view of the bytes.</summary>
        /// <returns>A view of all bytes in this buffer.</returns>
        [[nodiscard]] std::span<const value_type> ToSpan( ) const noexcept
        {
            return data_ ? std::span<const value_type>( data_->buffer_, data_->size_ ) : std::span<const value_type>( );
        }

        void EnsureUnique( )
        {
            if ( data_ && data_->ReferenceCount( ) > 1 )
            {
                auto* replacement = Allocate( data_->size_, data_->capacity_ );
                CopyBytes( replacement->buffer_, data_->buffer_, data_->size_ );
                ReleaseData( data_ );
                data_ = replacement;
            }
        }

        void Assign( const Byte* buffer, size_type size )
        {
            if ( data_ )
            {
                auto tmp = Initialize( buffer, size );
                ReleaseData( data_ );
                data_ = tmp;
            }
            else
            {
                data_ = Initialize( buffer, size );
            }
        }
        void assign( const Byte* buffer, size_type size )
        {
            Assign( buffer, size );
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, Byte>
        void Assign( const SpanT& buffer )
        {
            Assign( buffer.data( ), buffer.size( ) );
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, Byte>
        void assign( const SpanT& buffer )
        {
            Assign( buffer.data( ), buffer.size( ) );
        }


        template<SimpleSpanLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, Byte>
        Binary& operator = ( const SpanT& buffer )
        {
            Assign( buffer.data( ), buffer.size( ) );
            return *this;
        }

        [[nodiscard]] constexpr const Byte* data( ) const noexcept
        {
            return data_ ? data_->buffer_ : nullptr;
        }

        [[nodiscard]] Byte* data( )
        {
            EnsureUnique( );
            if ( data_ )
            {
                data_->writableViewExposed_ = true;
                return data_->buffer_;
            }
            return nullptr;
        }

        [[nodiscard]] size_t Hash( ) const noexcept
        {
            if ( data_ && data_->size_ )
            {
                return XXH3_64bits( data_->buffer_, data_->size_ );
            }
            else
            {
                return 0;
            }
        }


        [[nodiscard]] iterator begin( )
        {
            return iterator( data( ) );
        }

        [[nodiscard]] iterator end( )
        {
            auto* buffer = data( );
            return iterator( buffer ? buffer + data_->size_ : nullptr );
        }

        [[nodiscard]] constexpr const_iterator begin( ) const noexcept
        {
            return const_iterator(data_ ? data_->buffer_ : nullptr);
        }

        [[nodiscard]] constexpr const_iterator end( ) const noexcept
        {
            return const_iterator(data_ ? &data_->buffer_[ data_->size_ ] : nullptr);
        }

        [[nodiscard]] constexpr const_iterator cbegin( ) const noexcept
        {
            return begin( );
        }

        [[nodiscard]] constexpr const_iterator cend( ) const noexcept
        {
            return end( );
        }

        [[nodiscard]] reverse_iterator rbegin( )
        {
            return reverse_iterator( end( ) );
        }

        [[nodiscard]] reverse_iterator rend( )
        {
            return reverse_iterator( begin( ) );
        }

        [[nodiscard]] constexpr const_reverse_iterator rbegin( ) const noexcept
        {
            return const_reverse_iterator( end( ) );
        }

        [[nodiscard]] constexpr const_reverse_iterator rend( ) const noexcept
        {
            return const_reverse_iterator( begin( ) );
        }

        [[nodiscard]] constexpr const_reverse_iterator crbegin( ) const noexcept
        {
            return rbegin( );
        }

        [[nodiscard]] constexpr const_reverse_iterator crend( ) const noexcept
        {
            return rend( );
        }



        [[nodiscard]] constexpr const Byte front( ) const
        {
            return *begin( );
        }
        [[nodiscard]] Byte front( )
        {
            return static_cast<const Binary&>( *this ).front( );
        }
        [[nodiscard]] constexpr Byte back( ) const
        {
            return *( end( ) - 1 );
        }
        [[nodiscard]] Byte back( )
        {
            return static_cast<const Binary&>( *this ).back( );
        }


        [[nodiscard]] constexpr size_type max_size( ) const noexcept
        {
            return MaximumLength;
        }


        [[nodiscard]] constexpr size_type size( ) const noexcept
        {
            return data_ ? data_->size_ : 0;
        }

        /// <summary>Returns the number of bytes that fit in the current allocation.</summary>
        /// <returns>The current byte capacity.</returns>
        [[nodiscard]] constexpr size_type capacity( ) const noexcept
        {
            return data_ ? data_->capacity_ : 0;
        }

        /// <summary>Ensures that the buffer can hold at least the requested number of bytes.</summary>
        /// <param name="requestedCapacity">The minimum byte capacity.</param>
        void reserve( size_type requestedCapacity )
        {
            CheckedLengthSum( requestedCapacity, 0 );
            if ( requestedCapacity > capacity( ) )
            {
                auto* replacement = Allocate( size( ), requestedCapacity );
                if ( data_ )
                {
                    CopyBytes( replacement->buffer_, data_->buffer_, data_->size_ );
                    ReleaseData( data_ );
                }
                data_ = replacement;
            }
        }


        [[nodiscard]] constexpr size_type length( ) const noexcept
        {
            return size( );
        }
        [[nodiscard]] constexpr size_type Length( ) const noexcept
        {
            return size( );
        }

        void SetLength( size_type newLength )
        {
            CheckedLengthSum( newLength, 0 );
            if ( newLength == size( ) )
            {
                return;
            }
            if ( data_ && data_->ReferenceCount( ) == 1 && newLength <= data_->capacity_ )
            {
                data_->size_ = newLength;
                return;
            }
            auto* replacement = Allocate( newLength, ( std::max )( newLength, capacity( ) ) );
            if ( data_ )
            {
                CopyBytes( replacement->buffer_, data_->buffer_, ( std::min )( newLength, data_->size_ ) );
                ReleaseData( data_ );
            }
            data_ = replacement;
        }

        void resize( size_type newLength )
        {
            SetLength( newLength );
        }


        [[nodiscard]] constexpr bool empty( ) const noexcept
        {
            return data_ ? data_->size_ == 0 : true;
        }

        [[nodiscard]] constexpr bool IsEmpty( ) const noexcept
        {
            return empty( );
        }


        [[nodiscard]] constexpr explicit operator bool( ) const noexcept
        {
            return empty( ) == false;
        }


        [[nodiscard]] reference operator[]( size_type offset )
        {
            return data( )[ offset ];
        }
        [[nodiscard]] const_reference operator[]( size_type offset ) const noexcept
        {
            return data_->buffer_[ offset ];
        }

        [[nodiscard]] friend Binary operator +( const Binary& first, const Binary& second )
        {
            auto firstSize = first.size( );
            auto* firstData = first.data( );

            auto secondSize = second.size( );
            auto* secondData = second.data( );

            return Binary( firstData, firstSize, secondData, secondSize );
        }

        [[nodiscard]] friend Binary operator +( Byte first, const Binary& second )
        {
            auto secondSize = second.size( );
            auto* secondData = second.data( );

            return Binary( &first, 1, secondData, secondSize );
        }

        [[nodiscard]] friend Binary operator +( const Binary& first, const Byte second )
        {
            auto firstSize = first.size( );
            auto* firstData = first.data( );

            return Binary( firstData, firstSize, &second, 1 );
        }

        void Append( const Byte* other, size_t otherLength )
        {
            if ( !otherLength )
            {
                return;
            }
            if ( !other )
            {
                throw std::invalid_argument( "Binary source cannot be null" );
            }
            CheckedLengthSum( size( ), otherLength );
            if ( data_ && data_->Contains( other ) )
            {
                std::vector<Byte> copy( other, other + otherLength );
                auto* dest = Extend( otherLength );
                memcpy( dest, copy.data( ), otherLength );
            }
            else
            {
                auto* dest = Extend( otherLength );
                memcpy( dest, other, otherLength );
            }
        }

        void append( const Byte* other, size_t otherLength )
        {
            Append( other, otherLength );
        }

        void Append( const Byte* first, const Byte* last )
        {
            Append( first, RangeLength( first, last ) );
        }
        void append( const Byte* first, const Byte* last )
        {
            Append( first, last );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        void Append( const T& other )
        {
            Append( other.data( ), other.size( ) );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        void append( const T& other )
        {
            Append( other );
        }


        void Append( Byte b )
        {
            auto* dest = Extend( 1 );
            *dest = b;
        }

        void append( Byte b )
        {
            Append( b );
        }

        void push_back( Byte b )
        {
            Append( b );
        }
        void emplace_back( Byte b )
        {
            Append( b );
        }

        void pop_back( )
        {
            auto sz = size( );
            if ( sz )
            {
                SetLength( sz - 1 );
            }
        }

        Binary& operator += ( Byte b ) { Append( b ); return *this; }
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        Binary& operator += ( const T& other ) { Append( other.data( ), other.size( ) ); return *this; }

        iterator Insert( size_type index, const Byte* buffer, size_type bufferLength, Byte padByte = 0 )
        {
            const auto currentSize = size( );
            CheckedLengthSum( ( std::max )( currentSize, index ), bufferLength );
            ValidateSource( buffer, bufferLength );
            if ( !bufferLength && index <= currentSize )
            {
                EnsureUnique( );
                return WritableIterator( data_ ? data_->buffer_ + index : nullptr );
            }
            std::vector<Byte> copy;
            if ( bufferLength && data_ && data_->Contains( buffer ) )
            {
                copy.assign( buffer, buffer + bufferLength );
                buffer = copy.data( );
            }
            const auto padding = index > currentSize ? index - currentSize : 0;
            auto* oldEnd = Extend( padding + bufferLength );
            auto* position = data_->buffer_ + index;
            if ( index < currentSize )
            {
                memmove( position + bufferLength, position, currentSize - index );
            }
            if ( padding )
            {
                memset( oldEnd, padByte, padding );
            }
            CopyBytes( position, buffer, bufferLength );
            return WritableIterator( position );
        }

        iterator insert( size_type index, const Byte* buffer, size_type bufferLength, Byte padByte = 0 )
        {
            return Insert( index, buffer, bufferLength, padByte );
        }

        template<SimpleSpanLike BufferT>
            requires std::is_same_v<Byte, typename BufferT::value_type>
        iterator Insert( size_type index, const BufferT& buffer, Byte padByte = 0 )
        {
            return Insert( index, buffer.data( ), buffer.size( ), padByte );
        }

        template<SimpleSpanLike BufferT>
            requires std::is_same_v<Byte, typename BufferT::value_type>
        iterator insert( size_type index, const BufferT& buffer, Byte padByte = 0 )
        {
            return Insert( index, buffer.data( ), buffer.size( ), padByte );
        }

        iterator Insert( size_type index, size_type count, Byte value, Byte padByte = 0 )
        {
            const auto currentSize = size( );
            CheckedLengthSum( ( std::max )( currentSize, index ), count );
            if ( !count && index <= currentSize )
            {
                EnsureUnique( );
                return WritableIterator( data_ ? data_->buffer_ + index : nullptr );
            }
            const auto padding = index > currentSize ? index - currentSize : 0;
            auto* oldEnd = Extend( padding + count );
            auto* position = data_->buffer_ + index;
            if ( index < currentSize )
            {
                memmove( position + count, position, currentSize - index );
            }
            if ( padding )
            {
                memset( oldEnd, padByte, padding );
            }
            if ( count )
            {
                memset( position, value, count );
            }
            return WritableIterator( position );
        }

        iterator insert( size_type index, size_type count, Byte value, Byte padByte = 0 )
        {
            return Insert( index, count, value, padByte );
        }

        iterator Insert( size_type index, Byte value, Byte padByte = 0 )
        {
            return Insert( index, 1, value, padByte );
        }

        iterator insert( size_type index, Byte value, Byte padByte = 0 )
        {
            return Insert( index, 1, value, padByte );
        }


    private:
        size_type ToIndex( const_iterator position ) const
        {
            if ( !data_ )
            {
                if ( !position.ptr_ )
                {
                    return 0;
                }
                throw std::out_of_range( "iterator does not belong to Binary" );
            }
            const auto* first = data_->buffer_;
            const auto* last = first + data_->size_;
            std::less<const Byte*> less;
            if ( less( position.ptr_, first ) || less( last, position.ptr_ ) )
            {
                throw std::out_of_range( "iterator does not belong to Binary" );
            }
            return static_cast< size_type >( position.ptr_ - first );
        }
    public:
        iterator Insert( const_iterator position, const Byte* buffer, size_type bufferLength, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, buffer, bufferLength, padByte );
        }
        iterator insert( const_iterator position, const Byte* buffer, size_type bufferLength, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, buffer, bufferLength, padByte );
        }
        template<SimpleSpanLike BufferT>
            requires std::is_same_v<Byte, typename BufferT::value_type>
        iterator Insert( const_iterator position, const BufferT& buffer, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, buffer.data( ), buffer.size( ), padByte );
        }

        template<SimpleSpanLike BufferT>
            requires std::is_same_v<Byte, typename BufferT::value_type>
        iterator insert( const_iterator position, const BufferT& buffer, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, buffer.data( ), buffer.size( ), padByte );
        }

        iterator Insert( const_iterator position, size_type count, Byte ch, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, count, ch, padByte );
        }
        iterator insert( const_iterator position, size_type count, Byte ch, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, count, ch, padByte );
        }

        iterator Insert( const_iterator position, Byte ch, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, 1, ch, padByte );
        }

        iterator insert( const_iterator position, Byte ch, Byte padByte = 0 )
        {
            auto index = ToIndex( position );
            return Insert( index, 1, ch, padByte );
        }

    private:
        [[nodiscard]] static bool AreEqual( const Data* first, const Byte* second, size_type secondSize ) noexcept
        {
            const auto firstSize = first ? first->size_ : 0;
            return firstSize == secondSize && ( firstSize == 0 || ( second && memcmp( first->buffer_, second, firstSize ) == 0 ) );
        }

        [[nodiscard]] static bool AreEqual( const Byte* first, size_type firstSize, const Data* second ) noexcept
        {
            return AreEqual( second, first, firstSize );
        }
    public:
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator == ( const T& other ) const noexcept
        {
            return AreEqual( data_, other.data( ), other.size( ) );
        }
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator != ( const T& other ) const noexcept
        {
            return AreEqual( data_, other.data( ), other.size( ) ) == false;
        }


        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && (std::is_same_v<T,Binary> == false)
        [[nodiscard]] friend bool operator==( const T& first, const Binary& second ) noexcept
        {
            return AreEqual( first.data( ), first.size( ), second.data_ );
        }
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && ( std::is_same_v<T, Binary> == false )
        [[nodiscard]] friend bool operator!=( const T& first, const Binary& second ) noexcept
        {
            return AreEqual( first.data( ), first.size( ), second.data_ ) == false;
        }

    private:
        [[nodiscard]] static int Compare( const Data* first, const Byte* second, size_type secondSize ) noexcept
        {
            const auto firstSize = first ? first->size_ : 0;
            const auto compareSize = ( std::min )( firstSize, secondSize );
            if ( compareSize && second )
            {
                const auto result = memcmp( first->buffer_, second, compareSize );
                if ( result )
                {
                    return result;
                }
            }
            return firstSize < secondSize ? -1 : ( firstSize > secondSize ? 1 : 0 );
        }

        [[nodiscard]] static int Compare( const Byte* first, size_type firstSize, const Data* second ) noexcept
        {
            const auto result = Compare( second, first, firstSize );
            return result < 0 ? 1 : ( result > 0 ? -1 : 0 );
        }
    public:
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator < ( const T& other ) const noexcept
        {
            return Compare( data_, other.data( ), other.size( ) ) < 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && ( std::is_same_v<T, Binary> == false )
        [[nodiscard]] friend bool operator < ( const T& first, const Binary& second ) noexcept
        {
            return Compare( first.data( ), first.size( ), second.data_ ) < 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator <= ( const T& other ) const noexcept
        {
            return Compare( data_, other.data( ), other.size( ) ) <= 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && ( std::is_same_v<T, Binary> == false )
        [[nodiscard]] friend bool operator <= ( const T& first, const Binary& second ) noexcept
        {
            return Compare( first.data( ), first.size( ), second.data_ ) <= 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator > ( const T& other ) const noexcept
        {
            return Compare( data_, other.data( ), other.size( ) ) > 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && ( std::is_same_v<T, Binary> == false )
        [[nodiscard]] friend bool operator > ( const T& first, const Binary& second ) noexcept
        {
            return Compare( first.data( ), first.size( ), second.data_ ) > 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool operator >= ( const T& other ) const noexcept
        {
            return Compare( data_, other.data( ), other.size( ) ) >= 0;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> && ( std::is_same_v<T, Binary> == false )
        [[nodiscard]] friend bool operator >= ( const T& first, const Binary& second ) noexcept
        {
            return Compare( first.data( ), first.size( ), second.data_ ) >= 0;
        }

        [[nodiscard]] size_type IndexOf( Byte b ) const
        {
            if ( data_ )
            {
                auto* foundAt = reinterpret_cast<const Byte*>(memchr( data_->buffer_, b, data_->size_ ));
                return foundAt ? foundAt - data_->buffer_ : npos;
            }
            else
            {
                return npos;
            }
        }

        [[nodiscard]] size_type find_first_of( Byte b ) const
        {
            return IndexOf( b );
        }

        [[nodiscard]] size_type find( Byte b ) const
        {
            return IndexOf( b );
        }

        [[nodiscard]] size_type IndexOfAnyOf( const Byte* searchValues, size_type numberOfSearchValues, size_type start ) const
        {
            if ( data_ && start < data_->size_ && searchValues && numberOfSearchValues )
            {
                auto ptr = data_->buffer_ + start;
                auto endPtr = data_->buffer_ + data_->size_;
                if ( numberOfSearchValues == 1 && ptr < endPtr )
                {
                    auto p = reinterpret_cast< const Byte* >( memchr( ptr, *searchValues, data_->size_ - start ) );
                    if ( p )
                    {
                        return static_cast< size_type >( p - data_->buffer_ );
                    }
                }
                else
                {
                    auto searchEndPtr = searchValues + numberOfSearchValues;

                    while ( ptr < endPtr )
                    {
                        auto searchPtr = searchValues;
                        while ( searchPtr < searchEndPtr )
                        {
                            if ( *ptr == *searchPtr )
                            {
                                return static_cast< size_type >( ptr - data_->buffer_ );
                            }
                            searchPtr++;
                        }
                        ptr++;
                    }
                }
            }
            return npos;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte> 
        [[nodiscard]] size_type IndexOfAnyOf( const T& searchValues, size_type start = 0 ) const
        {
            return IndexOfAnyOf( searchValues.data( ), searchValues.size( ), start );
        }

    private:
        static bool Contains( const Byte* buffer, size_type bufferLength, Byte value )
        {
            return memchr( buffer, value, bufferLength ) != nullptr;
        }
    public:
        [[nodiscard]] size_type IndexOfAnyBut( const Byte* searchValues, size_type numberOfSearchValues, size_type start ) const
        {
            if ( data_ && start < data_->size_ )
            {
                if ( searchValues && numberOfSearchValues )
                {
                    auto ptr = data_->buffer_ + start;
                    auto endPtr = data_->buffer_ + data_->size_;
                    while ( ptr < endPtr )
                    {
                        if ( Contains( searchValues, numberOfSearchValues, *ptr ) == false )
                        {
                            return static_cast< size_type >( ptr - data_->buffer_ );
                        }
                        ptr++;
                    }
                }
                else
                {
                    return start;
                }
            }
            return npos;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type IndexOfAnyBut( const T& searchValues, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchValues.data( ), searchValues.size( ), start );
        }

        [[nodiscard]] size_type find_first_not_of( const Byte* searchValues, size_type numberOfSearchValues, size_type start ) const
        {
            return IndexOfAnyBut( searchValues, numberOfSearchValues, start );
        }

        [[nodiscard]] size_type IndexOfAnyBut( Byte searchValue, size_type start = 0 ) const
        {
            return IndexOfAnyBut( &searchValue, 1, start );
        }

        [[nodiscard]] size_type find_first_not_of( Byte searchValue, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchValue, start );
        }

        [[nodiscard]] size_type LastIndexOfAnyOf( const Byte* searchValues, size_type numberOfSearchValues, size_type start ) const
        {
            if ( data_ && data_->size_ && searchValues && numberOfSearchValues )
            {
                if ( start >= data_->size_ )
                {
                    start = data_->size_ - 1;
                }
                do
                {
                    const auto* p = reinterpret_cast<const Byte*>( memchr( searchValues, data_->buffer_[ start ], static_cast< size_t >( numberOfSearchValues ) ) );
                    if ( p )
                    {
                        return start;
                    }
                } while ( start-- );
            }
            return npos;
        }
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type LastIndexOfAnyOf( const T& searchValues, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( searchValues.data( ), searchValues.size( ), start );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type find_last_of( const T& searchValues, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( searchValues, start );
        }

        [[nodiscard]] size_type LastIndexOfAnyOf( Byte searchValue, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( &searchValue, 1, start );
        }

        [[nodiscard]] size_type find_last_of( Byte searchValue, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( &searchValue, 1, start );
        }


        [[nodiscard]] size_type LastIndexOfAnyBut( const Byte* searchValues, size_type numberOfSearchValues, size_type start ) const
        {
            if ( data_ && data_->size_ )
            {
                if ( start >= data_->size_ )
                {
                    start = data_->size_ - 1;
                }
                if ( numberOfSearchValues == 0 )
                {
                    return start;
                }
                if ( !searchValues )
                {
                    return npos;
                }
                do
                {
                    const auto* p = reinterpret_cast< const Byte* >( memchr( searchValues, data_->buffer_[ start ], static_cast< size_t >( numberOfSearchValues ) ) );
                    if ( !p )
                    {
                        return start;
                    }
                } while ( start-- );
            }
            return npos;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type LastIndexOfAnyBut( const T& searchValues, size_type start = npos ) const
        {
            return LastIndexOfAnyBut( searchValues.data( ), searchValues.size( ), start );
        }

        [[nodiscard]] size_type IndexOf( const Byte* searchSequence, size_type searchSequenceLength, size_type start ) const
        {
            return Internal::BufferAlgorithms<Byte>::Find( data_ ? data_->buffer_ : nullptr, size( ),
                searchSequence, searchSequenceLength, start, npos );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type IndexOf( const T& searchSequence, size_type start = 0 ) const
        {
            return IndexOf( searchSequence.data( ), searchSequence.size( ), start );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type find( const T& searchSequence, size_type start = 0 ) const
        {
            return IndexOf( searchSequence.data( ), searchSequence.size( ), start );
        }

        [[nodiscard]] size_type IndexOf( Byte searchValue, size_type start ) const
        {
            return IndexOf( &searchValue, 1, start );
        }
        [[nodiscard]] size_type find( Byte searchValue, size_type start ) const
        {
            return IndexOf( &searchValue, 1, start );
        }

        [[nodiscard]] size_type LastIndexOf( const Byte* searchSequence, size_type searchSequenceLength, size_type start ) const
        {
            if ( searchSequenceLength == 0 )
            {
                return ( std::min )( start, size( ) );
            }
            if ( data_ && searchSequence && ( searchSequenceLength <= data_->size_ ) )
            {
                if ( start > ( data_->size_ - searchSequenceLength ) )
                {
                    start = data_->size_ - searchSequenceLength;
                }

                if ( searchSequenceLength == 1 )
                {
                    do
                    {
                        if ( data_->buffer_[ start ] == *searchSequence )
                        {
                            return start;
                        }
                    } while ( start-- );
                }
                else if ( searchSequenceLength )
                {
                    do
                    {
                        if ( memcmp( &data_->buffer_[ start ], searchSequence, searchSequenceLength ) == 0 )
                        {
                            return start;
                        }
                    } while ( start-- );
                }
            }
            return npos;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type LastIndexOf( const T& searchSequence, size_type start = npos ) const
        {
            return LastIndexOf( searchSequence.data( ), searchSequence.size( ), start );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] size_type find_last( const T& searchSequence, size_type start = npos ) const
        {
            return LastIndexOf( searchSequence.data( ), searchSequence.size( ), start );
        }

        [[nodiscard]] size_type LastIndexOf( Byte searchValue, size_type start = npos ) const
        {
            return LastIndexOf( &searchValue, 1, start );
        }

        [[nodiscard]] size_type find_last( Byte searchValue, size_type start = npos ) const
        {
            return LastIndexOf( &searchValue, 1, start );
        }

        [[nodiscard]] bool StartsWith( const Byte b ) const
        {
            if ( data_ )
            {
                auto size = data_->size_;
                if ( size )
                {
                    return data_->buffer_[ 0 ] == b;
                }
            }
            return false;
        }
        [[nodiscard]] bool starts_with( Byte b ) const
        {
            return StartsWith( b );
        }

        [[nodiscard]] bool StartsWith( const Byte* buffer, size_t bufferSize ) const
        {
            if ( bufferSize == 0 )
            {
                return true;
            }
            if ( buffer && data_ && data_->size_ >= bufferSize )
            {
                const auto* p = data_->buffer_;
                const auto* endOfBuffer = buffer + bufferSize;
                while ( buffer < endOfBuffer )
                {
                    if ( *p != *buffer )
                    {
                        break;
                    }
                    p++;
                    buffer++;
                }
                return buffer == endOfBuffer;
            }
            return false;
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool StartsWith( const T& buffer ) const
        {
            return StartsWith( buffer.data( ), buffer.size( ) );
        }

        [[nodiscard]] bool EndsWith( const Byte b ) const
        {
            if ( data_ )
            {
                auto size = data_->size_;
                if ( size )
                {
                    return data_->buffer_[ size - 1 ] == b;
                }
            }
            return false;
        }

        [[nodiscard]] bool ends_with( const Byte b ) const
        {
            return EndsWith( b );
        }

        [[nodiscard]] bool EndsWith( const Byte* buffer, size_t bufferSize ) const
        {
            if ( bufferSize == 0 )
            {
                return true;
            }
            if ( buffer && data_ && data_->size_ >= bufferSize )
            {
                return memcmp( &data_->buffer_[ data_->size_ - bufferSize ], buffer, bufferSize ) == 0;
            }
            return false;
        }
        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool EndsWith( const T& buffer ) const
        {
            return EndsWith( buffer.data( ), buffer.size( ) );
        }

        template<SimpleSpanLike T>
            requires std::is_same_v<std::remove_cvref_t<typename T::value_type>, Byte>
        [[nodiscard]] bool ends_with( const T& buffer ) const
        {
            return EndsWith( buffer.data( ), buffer.size( ) );
        }

        [[nodiscard]] Binary SubString( size_type start, size_type length = npos ) const
        {
            if ( data_ && ( start < data_->size_ ) )
            {
                if ( length > ( data_->size_ - start ) )
                {
                    length = data_->size_ - start;
                }
                if ( ( start == 0 ) && ( length == data_->size_ ) )
                {
                    return Binary( *this );
                }
                else
                {
                    return Binary( data_->buffer_ + start, length );
                }
            }
            else
            {
                return Binary( );
            }
        }

        void erase( )
        {
            ReleaseData( data_ );
            data_ = nullptr;
        }

        void erase( size_type index, size_type count = npos )
        {
            Erase( index, count );
        }

        iterator erase( const_iterator position )
        {
            RangeCheck( position );
            return WritableIterator( Erase( ToIndex( position ), 1 ) );
        }


        void Clear( )
        {
            ReleaseData( data_ );
            data_ = nullptr;
        }

        void clear( )
        {
            Clear( );
        }

        void Remove( size_type start, size_type length = npos )
        {
            if ( data_ && start < data_->size_ )
            {
                Erase( start, length );
            }
        }

        void RemoveRange( size_type start, size_type end )
        {
            if ( data_ && start < data_->size_ && start < end )
            {
                Erase( start, end - start );
            }
        }

        void Replace( size_type replaceAtPosition, size_type replaceLength, const Byte* with, size_type withLength, Byte padValue = '\x0' )
        {
            if ( withLength && !with )
            {
                throw std::invalid_argument( "Binary source cannot be null" );
            }
            const auto currentLength = size( );
            const auto prefixLength = ( std::min )( replaceAtPosition, currentLength );
            const auto removed = ( std::min )( replaceLength, currentLength - prefixLength );
            if ( replaceAtPosition >= currentLength && !withLength )
            {
                return;
            }
            const auto newLength = CheckedLengthSum( ( std::max )( currentLength, replaceAtPosition ) - removed, withLength );
            if ( newLength == 0 )
            {
                SetLength( 0 );
                return;
            }
            const auto tailStart = prefixLength + removed;
            const auto tailLength = currentLength - tailStart;
            std::vector<Byte> copy;
            if ( withLength && data_ && data_->Contains( with ) )
            {
                copy.assign( with, with + withLength );
                with = copy.data( );
            }
            if ( data_ && data_->ReferenceCount( ) == 1 && newLength <= data_->capacity_ )
            {
                if ( tailLength )
                {
                    memmove( data_->buffer_ + replaceAtPosition + withLength, data_->buffer_ + tailStart, tailLength );
                }
                if ( replaceAtPosition > currentLength )
                {
                    memset( data_->buffer_ + currentLength, padValue, replaceAtPosition - currentLength );
                }
                if ( withLength )
                {
                    memcpy( data_->buffer_ + replaceAtPosition, with, withLength );
                }
                data_->size_ = newLength;
                return;
            }
            auto* replacement = Allocate( newLength, ( std::max )( newLength, capacity( ) ) );
            if ( prefixLength )
            {
                memcpy( replacement->buffer_, data_->buffer_, prefixLength );
            }
            if ( replaceAtPosition > currentLength )
            {
                memset( replacement->buffer_ + currentLength, padValue, replaceAtPosition - currentLength );
            }
            if ( withLength )
            {
                memcpy( replacement->buffer_ + replaceAtPosition, with, withLength );
            }
            if ( tailLength )
            {
                memcpy( replacement->buffer_ + replaceAtPosition + withLength, data_->buffer_ + tailStart, tailLength );
            }
            ReleaseData( data_ );
            data_ = replacement;
        }

        void replace( size_type replaceAtPosition, size_type replaceLength, const Byte* with, size_type withLength, Byte padValue = '\x0' )
        {
            Replace( replaceAtPosition, replaceLength, with, withLength, padValue );
        }

        void Replace( const_iterator replaceFirst, const_iterator replaceLast, const Byte* with, size_type withLength, Byte padValue = '\x0' )
        {
            const auto first = ToIndex( replaceFirst );
            const auto last = ToIndex( replaceLast );
            if ( last < first )
            {
                throw std::out_of_range( "invalid Binary iterator range" );
            }
            Replace( first, last - first, with, withLength, padValue );
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, Byte>
        void Replace( size_type replaceAtPosition, size_type replaceLength, const SpanT& with, Byte padValue = '\x0' )
        {
            Replace( replaceAtPosition, replaceLength, with.data( ), with.size( ), padValue );
        }

        template<SimpleSpanLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, Byte>
        void replace( size_type replaceAtPosition, size_type replaceLength, const SpanT& with, Byte padValue = '\x0' )
        {
            Replace( replaceAtPosition, replaceLength, with.data( ), with.size( ), padValue );
        }

    };

    namespace Internal
    {
        HCC_EXPORT void ThrowFixedBinaryArgumentToLong( size_t size, size_t maxSize );
        template<size_t maxSize>
        inline size_t CheckFixedBinarySize( size_t size )
        {
            if ( size > maxSize )
            {
                ThrowFixedBinaryArgumentToLong( size, maxSize );
            }
            return size;
        }
    }


    template<size_t maxSize>
    class FixedBinary
    {
    public:
        using value_type = Byte;

        static constexpr size_t MaxSize = maxSize;
        using ArrayType = std::array<Byte, MaxSize>;

        using size_type = typename ArrayType::size_type;
        using difference_type = typename ArrayType::difference_type;
        using pointer = typename ArrayType::pointer;
        using const_pointer = typename ArrayType::const_pointer;
        using reference = typename ArrayType::reference;
        using const_reference = typename ArrayType::const_reference;
        using iterator = typename ArrayType::iterator;
        using const_iterator = typename ArrayType::const_iterator;
        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    protected:
        size_t size_ = 0;
    private:
        ArrayType data_ = {};
    protected:
        static size_t CheckSize( size_t size )
        {
            return Internal::CheckFixedBinarySize<MaxSize>( size );
        }
    public:
        FixedBinary( ) noexcept = default;

        explicit FixedBinary( const Byte* buffer, size_t size )
            : size_( CheckSize( size ) )
        {
            if ( size )
            {
                if ( !buffer )
                {
                    throw std::invalid_argument( "Binary source cannot be null" );
                }
                memcpy( data_.data( ), buffer, size );
            }
        }

        template<typename T>
            requires std::is_same_v<typename T::value_type, Byte>&&
            requires( const T& v )
        {
            { v.data( ) }->std::convertible_to<const Byte*>;
            { v.size( ) }->std::convertible_to<size_t>;
        }
        explicit FixedBinary( const T& buffer )
            : FixedBinary( buffer.data( ), buffer.size( ) )
        {
        }

        template<typename T>
            requires std::is_same_v<typename T::value_type, Byte>&&
            requires( const T& v )
        {
            { v.data( ) }->std::convertible_to<const Byte*>;
            { v.size( ) }->std::convertible_to<size_t>;
        }
        FixedBinary& operator = ( const T& buffer )
        {
            auto length = CheckSize( buffer.size( ) );
            if ( length )
            {
                if ( !buffer.data( ) )
                {
                    throw std::invalid_argument( "Binary source cannot be null" );
                }
                memmove( data_.data( ), buffer.data( ), length );
            }
            size_ = length;
            return *this;
        }


        [[nodiscard]] constexpr size_type size( ) const noexcept
        {
            return size_ <= MaxSize ? size_ : 0;
        }
        [[nodiscard]] constexpr size_type length( ) const noexcept
        {
            return size_ <= MaxSize ? size_ : 0;
        }
        [[nodiscard]] constexpr size_type Length( ) const noexcept
        {
            return size_ <= MaxSize ? size_ : 0;
        }

        [[nodiscard]] constexpr bool empty( ) const noexcept
        {
            return size( ) == 0;
        }

        [[nodiscard]] iterator begin( ) noexcept
        {
            return data_.begin( );
        }
        [[nodiscard]] const_iterator begin( ) const noexcept
        {
            return data_.begin( );
        }

        [[nodiscard]] iterator end( ) noexcept
        {
            return data_.begin( ) + size( );
        }
        [[nodiscard]] const_iterator end( ) const noexcept
        {
            return data_.begin( ) + size( );
        }

        [[nodiscard]] reverse_iterator rbegin( ) noexcept
        {
            return reverse_iterator( end( ) );
        }

        [[nodiscard]] const_reverse_iterator rbegin( ) const noexcept
        {
            return const_reverse_iterator( end( ) );
        }

        [[nodiscard]] reverse_iterator rend( ) noexcept
        {
            return reverse_iterator( begin( ) );
        }

        [[nodiscard]] const_reverse_iterator rend( ) const noexcept
        {
            return const_reverse_iterator( begin( ) );
        }

        [[nodiscard]] const_iterator cbegin( ) const noexcept
        {
            return begin( );
        }

        [[nodiscard]] const_iterator cend( ) const noexcept
        {
            return end( );
        }

        [[nodiscard]] const_reverse_iterator crbegin( ) const noexcept
        {
            return rbegin( );
        }

        [[nodiscard]] const_reverse_iterator crend( ) const noexcept
        {
            return rend( );
        }

        [[nodiscard]] constexpr const Byte* data( ) const noexcept
        {
            return data_.data( );
        }
        [[nodiscard]] constexpr Byte* data( ) noexcept
        {
            return data_.data( );
        }

        [[nodiscard]] constexpr reference at( size_type index )
        {
            if ( index >= size( ) )
            {
                throw std::out_of_range( "Binary index exceeds length" );
            }
            return data_[ index ];
        }
        [[nodiscard]] constexpr const_reference at( size_type index ) const
        {
            if ( index >= size( ) )
            {
                throw std::out_of_range( "Binary index exceeds length" );
            }
            return data_[ index ];
        }

        [[nodiscard]] constexpr reference operator[]( size_type index ) noexcept
        {
            return data_[ index ];
        }
        [[nodiscard]] constexpr const_reference operator[]( size_type index ) const noexcept
        {
            return data_[ index ];
        }

        [[nodiscard]] constexpr reference front( ) noexcept
        {
            return data_[ 0 ];
        }

        [[nodiscard]] constexpr const_reference front( ) const noexcept
        {
            return data_[ 0 ];
        }

        [[nodiscard]] constexpr reference back( ) noexcept
        {
            return data_[ size( ) - 1 ];
        }

        [[nodiscard]] constexpr const_reference back( ) const noexcept
        {
            return data_[ size( ) - 1 ];
        }

    private:
        [[nodiscard]] static bool AreEqual( const Byte* first, size_type firstSize, const Byte* second, size_type secondSize )
        {
            if ( first && firstSize )
            {
                if ( second )
                {
                    if ( firstSize == secondSize )
                    {
                        return memcmp( first, second, secondSize ) == 0;
                    }
                }
                return false;
            }
            return second && secondSize ? false : true;
        }

    public:
        template<size_t M>
        bool operator == ( const FixedBinary<M>& other ) const
        {
            return AreEqual( data( ), size( ), other.data( ), other.size( ) );
        }
        template<size_t M>
        bool operator != ( const FixedBinary<M>& other ) const
        {
            return AreEqual( data( ), size( ), other.data( ), other.size( ) ) == false;
        }

    };

    static_assert( BinaryLike<Binary> );
    static_assert( BinaryLike<std::vector<Byte>> );

}


#endif
