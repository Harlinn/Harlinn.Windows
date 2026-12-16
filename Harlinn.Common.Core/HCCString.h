#pragma once
#ifndef __HCCSTRING_H__
#define __HCCSTRING_H__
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
#include <HCCTraits.h>
#include <Harlinn/Common/Concepts.h>
#include <HCCException.h>
#include <HCCIterator.h>
#include <HCCBufferAlgorithms.h>


namespace Harlinn::Common::Core
{
    class DateTime;
    class TimeSpan;

    namespace Internal
    {

        

        
        /// <summary>
		/// Memory pool for BasicString internal buffers.
        /// </summary>
        class BasicStringMemoryPool
        {
        public:
            // must match BasicString allocation granularity
            static constexpr size_t PoolAllocationGranularity = 64;
        private:
            // number of size-classes
            static constexpr size_t PoolMaxClasses = 256;
            // maximum pooled byte count (16 KiB)
            static constexpr size_t PoolMaxSize = PoolAllocationGranularity * PoolMaxClasses; 

            struct PoolFreeNode
            {
                PoolFreeNode* next;
            };

            std::array<std::atomic<PoolFreeNode*>, PoolMaxClasses> freeLists_;
        public:
            HCC_EXPORT static BasicStringMemoryPool& Instance( ) noexcept;

            // Allocate 'count' bytes. Throws by calling ThrowOSError(E_OUTOFMEMORY) on failure.
            char* AllocateBytes( size_t count )
            {
                if ( count == 0 )
                {
                    return nullptr;
                }

                // Use pool only for sizes up to PoolMaxSize
                if ( count <= PoolMaxSize )
                {
                    const size_t index = IndexForSize( count );
                    // pop from freelist
                    PoolFreeNode* head = freeLists_[ index ].load( std::memory_order_acquire );
                    while ( head )
                    {
                        PoolFreeNode* next = head->next;
                        if ( freeLists_[ index ].compare_exchange_weak( head, next, std::memory_order_acq_rel, std::memory_order_acquire ) )
                        {
                            return reinterpret_cast<char*>( head );
                        }
                    }

                    // no free block available
                    size_t allocSize = SizeForIndex( index );
                    auto result = reinterpret_cast<char*>( malloc( allocSize ) );
                    if ( !result )
                    {
                        ThrowOSError( E_OUTOFMEMORY );
                    }
                    return result;
                }
                else
                {
                    // Large allocation
                    auto result = reinterpret_cast<char*>( malloc( count ) );
                    if ( !result )
                    {
                        ThrowOSError( E_OUTOFMEMORY );
                    }
                    return result;
                }
            }

            // Free buffers allocated by AllocateBytes; 'size' is the allocation byte count.
            void FreeBytes( char* bytes, size_t size ) noexcept
            {
                if ( !bytes )
                {
                    return;
                }

                if ( size == 0 )
                {
                    // unknown size, free to be safe
                    free( bytes );
                    return;
                }

                if ( size <= PoolMaxSize )
                {
                    const size_t index = IndexForSize( size );
                    auto node = reinterpret_cast<PoolFreeNode*>( bytes );
                    
                    // push to freelist
                    PoolFreeNode* head = freeLists_[ index ].load( std::memory_order_acquire );
                    do
                    {
                        node->next = head;
                    } while ( !freeLists_[ index ].compare_exchange_weak( head, node, std::memory_order_release, std::memory_order_acquire ) );
                }
                else
                {
                    free( bytes );
                }
            }

        private:
            BasicStringMemoryPool( ) noexcept
            {
                for ( auto& f : freeLists_ )
                {
                    f.store( nullptr, std::memory_order_relaxed );
                }
            }

            ~BasicStringMemoryPool( ) noexcept
            {
                // Release cached blocks
                for ( size_t i = 0; i < freeLists_.size( ); ++i )
                {
                    PoolFreeNode* head = freeLists_[ i ].exchange( nullptr, std::memory_order_acq_rel );
                    while ( head )
                    {
                        PoolFreeNode* next = head->next;
                        free( head );
                        head = next;
                    }
                }
            }

            // No copy/move
            BasicStringMemoryPool( const BasicStringMemoryPool& ) = delete;
            BasicStringMemoryPool& operator=( const BasicStringMemoryPool& ) = delete;
            BasicStringMemoryPool( BasicStringMemoryPool&& ) = delete;
            BasicStringMemoryPool& operator=( BasicStringMemoryPool&& ) = delete;

            static constexpr size_t IndexForSize( size_t size ) noexcept
            {
                size_t idx = ( size + PoolAllocationGranularity - 1 ) / PoolAllocationGranularity;
                if ( idx == 0 )
                {
                    idx = 1;
                }
                // clamp to last index
                if ( idx > PoolMaxClasses )
                {
                    idx = PoolMaxClasses;
                }
                return idx - 1;
            }

            static constexpr size_t SizeForIndex( size_t index ) noexcept
            {
                return ( index + 1 ) * PoolAllocationGranularity;
            }

            
        };

        
        inline char* AllocateBytes( size_t count )
        {
            return BasicStringMemoryPool::Instance( ).AllocateBytes( count );
        }
        inline void FreeBytes( char* bytes, size_t size )
        {
            BasicStringMemoryPool::Instance( ).FreeBytes( bytes, size );
        }

        /*
        inline char* AllocateBytes( size_t count )
        {
            auto result = ( char* )malloc( count );
            if ( !result )
            {
                ThrowOSError( E_OUTOFMEMORY );
            }
            return result;
        }
        inline void FreeBytes( char* bytes, size_t size )
        {
            if ( bytes )
            {
                free( bytes );
            }
        }
        */
        
        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline bool AreEqual( const CharT* first, int firstLength, const CharT* second, int secondLength )
        {
            if ( firstLength == secondLength )
            {
                if ( first != second )
                {
                    return MemCmp( first, second, firstLength ) == 0;
                }
                else
                {
                    return true;
                }
            }
            return false;
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int Compare( DWORD compareFlags, const CharT* first, int firstLength, const CharT* second, int secondLength )
        {
            if ( first == nullptr && second == nullptr )
            {
                return 0;
            }

            // If one side is null, treat null as an empty sequence.
            if ( first == nullptr )
            {
                size_t slen = ( secondLength == -1 ) ? Common::LengthOf( second ) : static_cast<size_t>( std::max( 0, secondLength ) );
                return slen == 0 ? 0 : -1;
            }
            if ( second == nullptr )
            {
                size_t flen = ( firstLength == -1 ) ? Common::LengthOf( first ) : static_cast<size_t>( std::max( 0, firstLength ) );
                return flen == 0 ? 0 : 1;
            }

            // Both not null ...

            // Fast path: binary comparison when no locale flags are requested.
            if ( compareFlags == 0 )
            {
                // Faster than the Win32 locale functions.
                size_t flen = ( firstLength == -1 ) ? Common::LengthOf( first ) : static_cast<size_t>( std::max( 0, firstLength ) );
                size_t slen = ( secondLength == -1 ) ? Common::LengthOf( second ) : static_cast<size_t>( std::max( 0, secondLength ) );

                if ( flen == 0 && slen == 0 )
                {
                    // Nothing to compare
                    return 0;
                }

                size_t common = std::min( flen, slen );
                if ( common )
                {
                    int r = MemCmp( first, second, common );
                    if ( r != 0 )
                    {
                        return r < 0 ? -1 : 1;
                    }
                }

                // If prefix equal, shorter string is less.
                if ( flen == slen )
                {
                    return 0;
                }
                return flen < slen ? -1 : 1;
            }

            int result = 0;
            if constexpr ( std::is_same_v<CharT, char> )
            {
                result = CompareStringA( LOCALE_USER_DEFAULT, compareFlags, first, firstLength, second, secondLength );
            }
            else
            {
                result = CompareStringW( LOCALE_USER_DEFAULT, compareFlags, first, firstLength, second, secondLength );
			}
            if ( !result )
            {
                ThrowLastOSError( );
            }
            // CompareStringA/W returns 0 on error, 1 (LESS), 2 (EQUAL), 3 (GREATER).
            // Convert to -1/0/1 by subtracting 2.
            return result - 2;
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int Compare( const CharT* first, size_t firstLength, const CharT* second, size_t secondLength )
        {
            return Compare( 0, first, static_cast<int>( firstLength ), second, static_cast<int>( secondLength ) );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int Compare( const CharT* first, size_t firstLength, const CharT* second )
        {
            return Compare( 0, first, static_cast<int>( firstLength ), second, -1 );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int Compare( const CharT* first, const CharT* second, size_t secondLength )
        {
            return Compare( 0, first, -1, second, static_cast<int>( secondLength ) );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int Compare( const CharT* first, const CharT* second )
        {
            return Compare( 0, first, -1, second, -1 );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int ICompare( const CharT* first, size_t firstLength, const CharT* second, size_t secondLength )
        {
            return Compare( NORM_IGNORECASE, first, static_cast<int>( firstLength ), second, static_cast<int>( secondLength ) );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int ICompare( const CharT* first, size_t firstLength, const CharT* second )
        {
            return Compare( NORM_IGNORECASE, first, static_cast<int>( firstLength ), second, -1 );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int ICompare( const CharT* first, const CharT* second, size_t secondLength )
        {
            return Compare( NORM_IGNORECASE, first, -1, second, static_cast<int>( secondLength ) );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline int ICompare( const CharT* first, const CharT* second )
        {
            return Compare( NORM_IGNORECASE, first, -1, second, -1 );
        }

        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline size_t Find( const CharT* what, size_t whatLength, const CharT* buffer, size_t bufferLength )
        {
            constexpr size_t npos = static_cast<size_t>( -1 );

            if ( whatLength == 0 )
            {
                return 0;
            }
            if ( !what || !buffer || bufferLength < whatLength )
            {
                return npos;
            }

            if ( whatLength == 1 )
            {
                const CharT* found = MemChr( buffer, what[ 0 ], bufferLength );
                if constexpr ( std::is_same_v<CharT, char> )
                {
                    found = static_cast<const CharT*>( memchr( buffer, what[ 0 ], bufferLength ) );
				}
                else
                {
                    found = static_cast<const CharT*>( wmemchr( buffer, what[ 0 ], bufferLength ) );
				}
                return found ? static_cast<size_t>( found - buffer ) : npos;
            }

            const CharT first = what[ 0 ];
            const CharT* lastStart = buffer + ( bufferLength - whatLength );
            const CharT* scanPtr = buffer;

            while ( scanPtr <= lastStart )
            {
                // Search for next candidate (limits search range so we never start beyond lastStart)
                size_t remainingForSearch = static_cast<size_t>( lastStart - scanPtr ) + 1;
                const CharT* candidate;
                if constexpr ( std::is_same_v<CharT, char> )
                {
                    candidate = static_cast<const CharT*>( memchr( scanPtr, first, remainingForSearch ) );
                }
                else
                {
					candidate = static_cast<const CharT*>( wmemchr( scanPtr, first, remainingForSearch ) );
                }
                if ( !candidate )
                {
                    break;
                }

                // verify full pattern
                int cmp;
                if constexpr ( std::is_same_v<CharT, char> )
                { 
                    cmp = memcmp( candidate, what, whatLength );
                }
                else
                {
                    cmp = wmemcmp( candidate, what, whatLength );
				}
                if ( cmp == 0 )
                {
                    return static_cast<size_t>( candidate - buffer );
                }

                // Continue searching after this candidate
                scanPtr = candidate + 1;
            }

            return npos;
        }


        template<typename CharT>
            requires std::is_same_v<CharT, char> || std::is_same_v<CharT, wchar_t>
        inline size_t Find( const CharT* what, const CharT* buffer, size_t bufferLength )
        {
            constexpr size_t npos = static_cast<size_t>( -1 );

            if ( !what || what[ 0 ] == static_cast<CharT>( 0 ) )
            {
                return 0;
            }

            if ( !buffer || bufferLength == 0 )
            {
                return npos;
            }

            const CharT first = what[ 0 ];
            const CharT* scanPtr = buffer;
            const CharT* endPtr = buffer + bufferLength;

            while ( scanPtr < endPtr )
            {
                const CharT* candidate = nullptr;
                const size_t remaining = static_cast<size_t>( endPtr - scanPtr );

                if constexpr ( std::is_same_v<CharT, char> )
                {
                    candidate = static_cast<const CharT*>( memchr( scanPtr, first, remaining ) );
                }
                else
                {
                    candidate = static_cast<const CharT*>( wmemchr( scanPtr, first, remaining ) );
                }

                if ( !candidate )
                {
                    return npos;
                }

                // Compare pattern (terminated by '\0') against buffer starting at candidate.
                const CharT* p = what;
                const CharT* b = candidate;

                // Walk both until pattern terminator, buffer end or mismatch.
                while ( *p != static_cast<CharT>( 0 ) && b != endPtr && *p == *b )
                {
                    ++p;
                    ++b;
                }

                // If we reached pattern terminator, full match found.
                if ( *p == static_cast<CharT>( 0 ) )
                {
                    return static_cast<size_t>( candidate - buffer );
                }

                // If we ran out of buffer before fully matching, no possible match beyond this point.
                if ( b == endPtr )
                {
                    return npos;
                }

                // Continue searching after this candidate.
                scanPtr = candidate + 1;
            }

            return npos;
        }

        inline bool IsSpace( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isspace( c );
#pragma warning(pop)
        }
        inline bool IsSpace( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswspace( c );
#pragma warning(pop)
        }


        inline bool IsControl( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iscntrl( c );
#pragma warning(pop)
        }
        inline bool IsControl( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswcntrl( c );
#pragma warning(pop)
        }

        inline bool IsDigit( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isdigit( c );
#pragma warning(pop)
        }
        inline bool IsDigit( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswdigit( c );
#pragma warning(pop)
        }

        inline bool IsLetter( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isalpha( c );
#pragma warning(pop)
        }
        inline bool IsLetter( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswalpha( c );
#pragma warning(pop)
        }

        inline bool IsLetterOrDigit( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isalnum( c );
#pragma warning(pop)
        }
        inline bool IsLetterOrDigit( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswalnum( c );
#pragma warning(pop)
        }


        inline bool IsLower( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return islower( c );
#pragma warning(pop)
        }
        inline bool IsLower( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswlower( c );
#pragma warning(pop)
        }


        inline bool IsUpper( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isupper( c );
#pragma warning(pop)
        }
        inline bool IsUpper( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswupper( c );
#pragma warning(pop)
        }

        inline bool IsPunctuation( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return ispunct( c );
#pragma warning(pop)
        }
        inline bool IsPunctuation( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswpunct( c );
#pragma warning(pop)
        }

        inline bool IsWhiteSpace( char c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return isspace( c );
#pragma warning(pop)
        }
        inline bool IsWhiteSpace( wchar_t c ) noexcept
        {
#pragma warning(push)
#pragma warning(disable:6330)
            return iswspace( c );
#pragma warning(pop)
        }



        template< typename T >
            requires std::is_same_v<T, char> || std::is_same_v<T, wchar_t>
        struct Data
        {
            using CharType = T;
            size_t referenceCount_ = 1;
            size_t size_ = 0;
#ifdef _DEBUG
            CharType buffer_[ 1024 ];
#else
            CharType buffer_[1];
#endif
            size_t AddRef( ) noexcept
            {
                return InterlockedIncrementSizeT( &referenceCount_ );
            }

            size_t DecRef( ) noexcept
            {
                return InterlockedDecrementSizeT( &referenceCount_ );
            }

            constexpr bool Contains( const CharType* ptr ) noexcept
            {
                return Contains( ptr, 0 );
            }
            constexpr bool Contains( const CharType* ptr, size_t startPosition ) noexcept
            {
                return BufferAlgorithms<CharType>::Contains( buffer_, size_, ptr, startPosition );
            }

        };


        HCC_EXPORT WideString From( const char* text, size_t textLength, unsigned codePage = CP_ACP, unsigned flags = 0 );
        HCC_EXPORT AnsiString From( const wchar_t* text, size_t textLength, unsigned codePage = CP_ACP, unsigned flags = 0 );

        template<typename CharType> 
        const CharType* SkipWhiteSpace( const CharType* start, const CharType* end )
        {
            while ( start < end )
            {
                CharType c = *start;
                if ( IsWhiteSpace( c ) == false )
                {
                    break;
                }
                ++start;
            }
            return start;
        }
        template<typename CharType, typename size_type, typename SubStringT, typename VectorT>
            requires std::is_constructible_v<SubStringT, const CharType*, size_type>
        [[nodiscard]] inline VectorT Split( const CharType* buffer, const size_type length, CharType separator, bool removeEmptyEntries = false, size_type count = SubStringT::npos )
        {
            VectorT result;

            // count == 0 is a no-op 
            if ( count == 0 )
            {
                // return empty result.
                return result;
            }

            // If string is empty: follow common semantics and produce one empty 
            // token unless removeEmptyEntries is true.
            if ( buffer == nullptr || length == 0 )
            {
                if ( !removeEmptyEntries )
                {
                    result.emplace_back( );
                }
                return result;
            }

            size_type last = 0;

            for ( size_type i = 0; i < length; ++i )
            {
                if ( buffer[ i ] == separator )
                {
                    // if count is limited and we've already produced count-1 entries, add the rest and return
                    if ( count != SubStringT::npos && result.size( ) == ( count - 1 ) )
                    {
                        size_type restLen = ( length > last ) ? ( length - last ) : 0;
                        if ( !( removeEmptyEntries && restLen == 0 ) )
                        {
                            result.emplace_back( buffer + last, restLen );
                        }
                        return result;
                    }

                    size_type tokenLen = i - last;
                    if ( !( removeEmptyEntries && tokenLen == 0 ) )
                    {
                        result.emplace_back( buffer + last, tokenLen );
                    }
                    last = i + 1;
                }
            }

            // tail
            size_type tailLen = ( length > last ) ? ( length - last ) : 0;
            if ( !( removeEmptyEntries && tailLen == 0 ) )
            {
                result.emplace_back( buffer + last, tailLen );
            }

            return result;
        }

        template<typename CharType, typename size_type, typename SubStringT, typename VectorT, typename ContainerT>
            requires std::is_convertible_v<typename ContainerT::value_type, CharType> &&
                std::is_constructible_v<SubStringT, const CharType*, size_type>
        [[nodiscard]] inline VectorT Split( const CharType* buffer, const size_type length, const ContainerT& separators, bool removeEmptyEntries = false, size_type count = SubStringT::npos )
        {
            VectorT result;

            // count == 0 is a no-op 
            if ( count == 0 )
            {
                // return empty result.
                return result;
            }

            // If string is empty: follow common semantics and produce one empty 
            // token unless removeEmptyEntries is true.
            if ( buffer == nullptr || length == 0 )
            {
                if ( !removeEmptyEntries )
                {
                    result.emplace_back( );
                }
                return result;
            }

            size_type last = 0;

            auto isSeparator = [ &separators ]( CharType c )
            {
                return std::find( std::begin( separators ), std::end( separators ), c ) != std::end( separators );
            };

            for ( size_type i = 0; i < length; ++i )
            {
                if ( isSeparator( buffer[ i ] ) )
                {
                    if ( count != SubStringT::npos && result.size( ) == ( count - 1 ) )
                    {
                        size_type restLen = ( i >= last ) ? ( length - last ) : 0;
                        if ( !( removeEmptyEntries && restLen == 0 ) )
                        {
                            result.emplace_back( buffer + last, restLen );
                        }
                        return result;
                    }

                    size_type tokenLen = i - last;
                    if ( !( removeEmptyEntries && tokenLen == 0 ) )
                    {
                        result.emplace_back( buffer + last, tokenLen );
                    }
                    last = i + 1;
                }
            }

            size_type tailLen = length - last;
            if ( !( removeEmptyEntries && tailLen == 0 ) )
            {
                result.emplace_back( buffer + last, tailLen );
            }

            return result;
        }

        template<typename CharType, typename size_type, typename SubStringT, typename VectorT>
            requires std::is_constructible_v<SubStringT, const CharType*, size_type>
        [[nodiscard]] inline VectorT Split( const CharType* buffer, const size_type length, const std::basic_string_view<CharType>& separator, bool removeEmptyEntries = false, size_type count = SubStringT::npos )
        {
            VectorT result;
            
            // count == 0 is a no-op 
            if ( count == 0 )
            {
                // return empty result.
                return result;
            }

            // If string is empty: follow common semantics and produce one empty 
            // token unless removeEmptyEntries is true.
            if ( buffer == nullptr || length == 0 )
            {
                if ( !removeEmptyEntries )
                {
                    result.emplace_back( );
                }
                return result;
            }

            const CharType* sepBuf = separator.data( );
            const size_type sepLen = separator.size( );

            if ( sepLen == 0 )
            {
                // For simplicity, mimic common expectation: empty separator -> single element (the whole string)
                result.emplace_back( buffer, length );
                return result;
            }

            size_type last = 0;
            for ( size_type i = 0; i + sepLen <= length; )
            {
                if ( MemCmp( &buffer[ i ], sepBuf, sepLen ) == 0 )
                {
                    if ( count != SubStringT::npos && result.size( ) == ( count - 1 ) )
                    {
                        size_type restLen = ( i >= last ) ? ( length - last ) : 0;
                        if ( !( removeEmptyEntries && restLen == 0 ) )
                        {
                            result.emplace_back( buffer + last, restLen );
                        }
                        return result;
                    }

                    size_type tokenLen = i - last;
                    if ( !( removeEmptyEntries && tokenLen == 0 ) )
                    {
                        if ( tokenLen == 0 )
                        {
                            result.emplace_back( );
                        }
                        else
                        {
                            result.emplace_back( buffer + last, tokenLen );
                        }
                    }
                    i += sepLen;
                    last = i;
                }
                else
                {
                    ++i;
                }
            }

            // tail
            size_type tailLen = length - last;
            if ( !( removeEmptyEntries && tailLen == 0 ) )
            {
                result.emplace_back( buffer + last, tailLen );
            }

            return result;
        }

    }

    /// <summary>
    /// This is a reference counted string class.
    /// </summary>
    /// <remarks>
    /// <para>
    ///   This class is designed to be lightweight and efficient, with a focus on minimizing memory allocations
    ///   and copies. It achieves this by using a reference counting mechanism to share the underlying buffer
    ///   between multiple instances.
    /// </para>
    /// <para>
	///   It's important to note that this class is not thread-safe. If multiple threads mutates the same
    ///   shared buffer concurrently, it may lead to data races and undefined behavior.
    /// </para>
    /// <para>
    ///   It's the user's responsibility to ensure that no other threads are accessing the string while it 
    ///   is being modified.
    /// </para>
    /// <para>
    ///   Multiple BasicString instances may share the same internal buffer until a modifying operation requires
    ///   uniqueness. Call <see cref="EnsureUnique"/> before obtaining raw pointers/iterators if you intend
    ///   to mutate the contents while shared references may exist.
    /// </para>
    /// <para>
    ///   There are potential pitfalls when this class is used in 
    ///   a multi-threaded program, but they can easily be avoided:
    /// </para>
    /// <list type="number">
    ///   <item>
    ///     <description>
    ///     There should be no problems as long as the strings 
    ///     are just passed around between threads. This is
    ///     the normal/most common use case.
    ///     </description>
    ///   </item>
    ///   <item>
    ///     <description>
    ///     Call EnsureUnique or Clone before changes are made using
    ///     character references, iterators and pointers to
    ///     the contents of a string. This will invalidate
    ///     existing references, iterators and pointers to
    ///     the contents of that string object, but not references,
    ///     iterators and pointers to other string objects that
    ///     originally shared the internal reference counted string
    ///     representation. Ideally the editing functions should
    ///     be used to change the contents of a string.
    ///     </description>
    ///   </item>
    ///   <item>
    ///     <description>
    ///     <b>Never</b> call an editing function using a <b>reference</b>
    ///     to a string object that is shared between threads.
    ///     Two string objects, each local to a separate thread,
    ///     may share the same internal data object, and this is
    ///     fine, but sharing a reference/pointer to a string object 
    ///     between threads is not OK when editing functions will 
    ///     be called. 
    ///     </description>
    ///   </item>
    /// </list>
    /// <para>
	///   There are a few patterns that can be used to avoid problems in multi-threaded scenarios:
	///   <list type="number">
    ///     <item>
    ///       <description>
    ///         <para>
    ///           Don't modify it after sharing the instance with other threads in the process.
    ///         </para>
    ///         <para>
	///           This is the simplest approach. Once a BasicString instance is shared with another thread,
	///           it should not be modified until all threads are done with it. It also covers most typical use cases.
    ///         </para>
    ///       </description>
    ///     </item>
    ///     <item>
    ///       <description>
    ///         <para>
	///           When modifying <b>shared</b> BasicString instances, use <see cref="Clone"/> to create a 
    ///           private copy of the string. Apply your modifications to the clone, and then share the 
    ///           modified clone with other threads when you're done with it.
    ///         </para>
    ///       </description>
    ///     </item>
    ///     <item>
    ///       <description>
    ///         <para>
	///           <b>Never</b> share references, pointers or iterators to a BasicString instance between threads if
	///           you plan to modify the string. This can lead to data races and undefined behavior.
    ///         </para>
    ///         <para>
	///           Always share BasicString instances by value between threads.
    ///         </para>
    ///       </description>
    ///     </item>
    ///   </list>
    ///   </para>
    ///   <para>
	///     Compared to standard library string classes, this class offers a few advantages:
	///     <list type="bullet">
	///     <item>
	///       <description>
    ///         <para>
	///           It allocates from a custom thread safe memory pool, which in most cases improve the performance significantly.
    ///         </para>
	///       </description>
	///     </item>
    ///     <item>
	///       <description>
    ///         <para>
	///           Passing instances as function arguments and return values is usually more efficient. 
    ///           Run BasicStringBenchmarks to assess the performance impact.
    ///         </para>
	///       </description>
	///     </item>
	///   </list>
    /// </para>
    /// <para>
	///   However, there are also some disadvantages compared to standard library string classes:
	///   <list type="bullet">
	///     <item>
	/// 	  <description>
	/// 	   <para>
	///          The standard library string classes are faster for most string manipulation operations.
    ///        </para>
	///       </description>
	///     </item>
    ///     <item>
	/// 	  <description>
	/// 	   <para>
	///          The standard library string classes use small string optimization (SSO) for short strings, 
    ///          which will reduce memory allocations for small string operations.
    ///        </para>
	///       </description>
	///     </item>
    ///     <item>
	/// 	  <description>
	/// 	   <para>
	///          The standard library string classes may in some cases work much better with the algorithms provided by the standard library.
	///          BasicString provides iterators that are compatible with standard library algorithms, but some algorithms may expect
    ///          specific iterator traits or behaviors that BasicString does not provide. The algorithms implemented by the Microsoft 
    ///          C++ development team are in some cases optimized for the iterators used with C++ string classes and other standard C++
    ///          containers, and able to take advantage of private implementation details.
    ///        </para>
	///       </description>
	///     </item>
	///   </list>
    /// </para>
    /// </remarks>
    /// <typeparam name="T">The character type of the string</typeparam>
    template<typename T>
    class BasicString
    {
    public:
        using CharType = T;
        using value_type = T;

        using pointer = CharType*;
        using const_pointer = const CharType*;
        using reference = CharType&;
        using const_reference = const CharType&;
        using size_type = size_t;
        using difference_type = ptrdiff_t;

        using iterator = Internal::PointerIterator<BasicString<T>>;
        using const_iterator = Internal::ConstPointerIterator<BasicString<T>>;
        using reverse_iterator = std::reverse_iterator<iterator>;
        using const_reverse_iterator = std::reverse_iterator<const_iterator>;


        static constexpr size_type npos = static_cast<size_type>( -1 );
        static constexpr size_type AllocationGranularity = Internal::BasicStringMemoryPool::PoolAllocationGranularity;
        static constexpr CharType DefaultPadCharacter = static_cast< CharType >( ' ' );
        using Data = Internal::Data<CharType>;
        static constexpr size_t BufferHeaderSize = offsetof( Data, buffer_ );
        static constexpr size_type NonTextBufferByteCount = BufferHeaderSize + sizeof( CharType );
    private:
        Data* data_;

        static constexpr size_type MaximumLength =
            Internal::BufferAlgorithms<CharType>::MaximumLength( NonTextBufferByteCount, AllocationGranularity );

        static size_type CheckedLengthSum( size_type first, size_type second )
        {
            if ( !Internal::BufferAlgorithms<CharType>::CanAdd( first, second, MaximumLength ) )
            {
                throw ArgumentOutOfRangeException( L"String length exceeds the maximum supported size" );
            }
            return first + second;
        }

        /// <summary>
        /// Computes the required allocation size in bytes for a buffer that can hold
        /// the specified number of characters plus the non-text buffer header.
        /// The returned byte count is rounded up to the nearest multiple of
        /// <see cref="AllocationGranularity"/>.
        /// </summary>
        /// <param name="length">The number of characters to allocate space for.</param>
        /// <returns>
        /// The number of bytes required for the allocation (including header and
        /// character storage), rounded up to the nearest allocation granularity.
        /// Returns 0 when <paramref name="length"/> is 0.
        /// </returns>
        /// <remarks>
        /// The calculation performed is:
        /// (NonTextBufferByteCount + length * sizeof(CharType)) rounded up to
        /// the next multiple of AllocationGranularity. Rounding is implemented by
        /// adding (AllocationGranularity - 1) and masking the low bits.
        /// Callers should ensure that the requested length does not exceed the
        /// limits exposed by <see cref="max_size"/> to avoid integer overflow.
        /// </remarks>
        static constexpr size_type AllocationByteCount( size_type length ) noexcept
        {
            return length ? Internal::BufferAlgorithms<CharType>::AllocationSize( length, NonTextBufferByteCount, AllocationGranularity ) : 0;
        }


        /// <summary>
        /// Computes the number of bytes required to allocate an internal buffer that can hold
        /// a non-zero number of characters plus the non-text buffer header.
        /// </summary>
        /// <param name="length">The number of characters (must be non-zero) to allocate space for.</param>
        /// <returns>
        /// The total number of bytes required for the allocation (including the header and
        /// character storage), rounded up to the nearest multiple of <see cref="AllocationGranularity"/>.
        /// </returns>
        /// <remarks>
        /// The calculation performed is:
        /// (NonTextBufferByteCount + length * sizeof(CharType)) rounded up to the next multiple
        /// of AllocationGranularity. Rounding is implemented by adding (AllocationGranularity - 1)
        /// and clearing the lower bits via bitwise AND with the complement of (AllocationGranularity - 1).
        /// This function assumes <paramref name="length"/> is non-zero; for zero-length buffers callers
        /// should use AllocationByteCount which returns 0 for length == 0.
        /// </remarks>
        static constexpr size_type AllocationByteCountForLengthNotZero( size_type length ) noexcept
        {
            return Internal::BufferAlgorithms<CharType>::AllocationSize( length, NonTextBufferByteCount, AllocationGranularity );
        }

        /// <summary>
        /// Allocates an internal <c>Data</c> object capable of holding <paramref name="size"/> characters
        /// plus the non-text buffer header. The allocation size in bytes is computed by
        /// <see cref="AllocationByteCount(size_t)"/> which rounds up to the internal
        /// allocation granularity.
        /// </summary>
        /// <param name="size">
        /// Number of characters to allocate for the string content. Must be greater than zero.
        /// </param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance. The returned object's <c>referenceCount_</c>
        /// is initialized to 1, <c>size_</c> is set to <paramref name="size"/>, and a terminating null
        /// character is written at <c>buffer_[size]</c>.
        /// </returns>
        /// <remarks>
        /// The allocation is performed via <see cref="Internal::AllocateBytes"/>, which wraps a raw memory
        /// allocation (malloc). Callers must release the returned <c>Data*</c> using the corresponding
        /// release routine (for example <see cref="ReleaseData"/>). In debug builds a zero size is considered
        /// a programming error and will trigger an <c>ArgumentOutOfRangeException</c> to surface the problem early.
        /// </remarks>
        /// <exception cref="ArgumentOutOfRangeException">Thrown in debug builds when <paramref name="size"/> is zero.</exception>
        /// <exception cref="...">
        /// If the underlying allocation fails, <c>Internal::AllocateBytes</c> will call <c>ThrowOSError</c> which 
        /// throws a platform-specific error exception.
        /// </exception>
        static Data* Allocate( size_t size )
        {
            CheckedLengthSum( size, 0 );
#ifdef _DEBUG
            if ( size == 0 )
            {
                throw ArgumentOutOfRangeException( L"size must be greater than zero" );
			}
#endif
            size_t allocationByteCount = AllocationByteCount( size );
            Data* data = (Data*)Internal::AllocateBytes( allocationByteCount );
            data->referenceCount_ = 1;
            data->size_ = size;
            data->buffer_[size] = 0;
            return data;
        }

        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> object using a precomputed
        /// allocation byte count.
        /// </summary>
        /// <param name="allocationByteCount">
        /// The exact number of bytes to allocate for the new <c>Data</c> instance. This value
        /// must include the non-text header size and the rounded character storage size
        /// (see <see cref="AllocationByteCountForLengthNotZero"/> and <see cref="AllocationByteCount"/>).
        /// The caller is responsible for computing this value.
        /// </param>
        /// <param name="size">
        /// The number of characters to store in the returned <c>Data</c>::buffer_. This value
        /// represents the logical character count (not bytes). In debug builds a zero value
        /// triggers an <c>ArgumentOutOfRangeException</c>.
        /// </param>
        /// <returns>
        /// Pointer to an initialized <c>Data</c> instance. The returned object's
        /// <c>referenceCount_</c> is set to 1, <c>size_</c> is set to <paramref name="size"/>,
        /// and a terminating null character is written at <c>buffer_[size]</c>.
        /// </returns>
        /// <remarks>
        /// - The function performs a raw memory allocation via <c>Internal::AllocateBytes</c>.
        /// - The caller must free the returned <c>Data*</c> by calling <see cref="ReleaseData"/>.
        /// - The <paramref name="allocationByteCount"/> must be consistent with
        ///   <paramref name="size"/>; mismatches may lead to buffer corruption.
        /// - This overload is used when the precise allocation size (in bytes) has already been
        ///   computed by the caller to avoid recalculation and to allow allocation granularity control.
        /// </remarks>
        /// <exception cref="ArgumentOutOfRangeException">
        /// Thrown in debug builds when <paramref name="size"/> is zero.
        /// </exception>
        /// <exception cref="...">
        /// If underlying allocation fails, <c>Internal::AllocateBytes</c> will call
        /// <c>ThrowOSError</c>, which throws a platform-specific error exception.
        /// </exception>
        static Data* Allocate( size_type allocationByteCount, size_t size )
        {
#ifdef _DEBUG
            if ( size == 0 )
            {
                throw ArgumentOutOfRangeException( L"size must be greater than zero" );
            }
#endif
            Data* data = ( Data* )Internal::AllocateBytes( allocationByteCount );
            data->referenceCount_ = 1;
            data->size_ = size;
            data->buffer_[ size ] = 0;
            return data;
        }

        /// <summary>
        /// Releases a reference-counted internal <c>Data</c> object and frees its memory when the
        /// last reference is released.
        /// </summary>
        /// <param name="data">
        /// Pointer to the <c>Data</c> instance to release. May be <c>nullptr</c>. If <c>nullptr</c>,
        /// the function returns immediately and no action is taken.
        /// </param>
        /// <remarks>
        /// <para>
        /// This routine decrements the reference count on the provided <c>Data</c> instance by calling
        /// <c>Data::DecRef()</c>. If the resulting reference count is zero the function computes the
        /// exact number of bytes that were originally allocated for this instance using
        /// <c>AllocationByteCountForLengthNotZero(data->size_)</c> and forwards the raw pointer and
        /// allocation size to <c>Internal::FreeBytes</c> to release the memory.
        /// </para>
        /// <para>
        /// The function is intended to be the single point that releases internally allocated
        /// string buffers and performs the corresponding raw memory free. It is safe to call from
        /// any thread, because <c>DecRef</c> uses interlocked operations. However, callers must
        /// ensure they do not access the memory pointed to by <paramref name="data"/> after the
        /// last reference has been released (i.e. when this function frees the memory).
        /// </para>
        /// </remarks>
        /// <exception cref="...">
        /// The routine itself does not throw. If underlying platform-specific routines used by
        /// <c>Internal::FreeBytes</c> were to signal errors, those are handled by the implementation
        /// of <c>Internal::FreeBytes</c>. Memory allocation failures are handled at allocation time
        /// (see <c>Internal::AllocateBytes</c>), not here.
        /// </exception>
        /// <seealso cref="AllocationByteCountForLengthNotZero(size_t)"/>
        /// <seealso cref="Internal::FreeBytes(char*, size_t)"/>
        static void ReleaseData( Data* data )
        {
            if ( data && data->DecRef( ) == 0 )
            {
                size_t allocationByteCount = AllocationByteCountForLengthNotZero( data->size_ );
                Internal::FreeBytes( (char*)data, allocationByteCount );
            }
        }


        /// <summary>
        /// Allocate a fresh internal buffer and create an insertion gap at the specified position.
        /// </summary>
        /// <param name="offset">
        /// Zero-based character index into the current buffer where the expansion (gap)
        /// should be created. All characters at and after <paramref name="offset"/> are
        /// moved so that the returned pointer points to the start of the new gap.
        /// </param>
        /// <param name="expandSize">
        /// Number of characters to insert (the size of the expansion gap). May be zero.
        /// </param>
        /// <returns>
        /// Pointer to the character position within the newly allocated buffer that
        /// corresponds to the insertion point (i.e. the start of the expansion gap).
        /// The returned pointer refers to memory owned by this BasicString instance and
        /// must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This routine always allocates a new <c>Data</c> instance that is large enough
        /// to hold the existing characters plus <paramref name="expandSize"/> additional
        /// characters. The contents before <paramref name="offset"/> are copied unchanged,
        /// and the trailing content starting at <paramref name="offset"/> is copied to
        /// begin at <c>offset + expandSize</c> in the new buffer, leaving a gap at
        /// <c>offset</c> for insertion.
        /// </para>
        /// <para>
        /// After successful allocation and copy the string takes ownership of the new
        /// buffer and releases the previous <c>Data</c> object (decrementing its
        /// reference count). The operation therefore produces a unique buffer for this
        /// BasicString instance.
        /// </para>
        /// <para>
        /// Thread-safety: the method is not synchronized; callers must ensure appropriate
        /// synchronization when multiple threads may access or modify the same
        /// BasicString instance concurrently. Producing a new buffer from a shared
        /// buffer is safe because it does not mutate other BasicString instances that
        /// reference the old data object.
        /// </para>
        /// </remarks>
        /// <exception cref="InvalidOperationException">
        /// In debug builds the method validates preconditions and may throw:
        /// <list type="bullet">
        ///   <item><description>When <c>data_ == nullptr</c>.</description></item>
        ///   <item><description>When the buffer is unique and the allocation already fits the expanded size
        ///   (caller should call <c>ExpandCurrentBuffer</c> instead).</description></item>
        /// </list>
        /// </exception>
        /// <exception cref="...">
        /// Allocation or low-level copy/move helpers may fail. Underlying helpers such as
        /// <c>Internal::AllocateBytes</c> will raise platform-specific exceptions (for
        /// example via <c>ThrowOSError</c>) when allocation fails.
        /// </exception>
        CharType* ExpandIntoNewBuffer( size_t offset, size_t expandSize )
        {
#ifdef _DEBUG
            if ( data_ == nullptr )
            {
                throw InvalidOperationException( L"data cannot be null" );
            }
            if ( data_->referenceCount_ == 1 )
            {
                auto allocatedByteCount = AllocationByteCountForLengthNotZero( data_->size_ );
                auto requiredByteCount = AllocationByteCountForLengthNotZero( data_->size_ + expandSize );
                if ( allocatedByteCount == requiredByteCount )
                {
                    throw InvalidOperationException( L"Call ExpandCurrentBuffer, not ExpandIntoNewBuffer" );
                }
            }
            
#endif
            auto currentSize = data_->size_;
            auto newSize = currentSize + expandSize;
            auto newData = Allocate( newSize );
            MemCopy( newData->buffer_, data_->buffer_, offset );
            auto remaining = currentSize - offset;
            MemCopy( &newData->buffer_[offset + expandSize], &data_->buffer_[offset], remaining );
            auto* tmp = data_;
            data_ = newData;
            ReleaseData( tmp );
            return &newData->buffer_[offset];
        }


        
        /// <summary>
        /// Expands the current internal buffer in-place to create an insertion gap at a given position.
        /// </summary>
        /// <param name="offset">
        /// Zero-based character index into the current buffer where the expansion (gap) should be created.
        /// Characters at and after <paramref name="offset"/> are moved so that the returned pointer points
        /// to the start of the new gap. If <paramref name="offset"/> equals the current length the gap
        /// will be created at the end of the string.
        /// </param>
        /// <param name="expandSize">
        /// Number of characters to insert (the size of the expansion gap). May be zero.
        /// </param>
        /// <returns>
        /// Pointer to the character position within the internal buffer that corresponds to the insertion point.
        /// The returned pointer refers to memory owned by this BasicString instance and must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This routine modifies the existing buffer in-place and therefore requires that:
        /// </para>
        /// <list type="bullet">
        ///   <item><description>
        ///    The string currently owns a buffer (<c>data_ != nullptr</c>).
        ///   </description></item>
        ///   <item><description>
        ///     The buffer is unique (<c>data_->referenceCount_ == 1</c>) so no other BasicString 
        ///     instances share the same backing storage.
        ///   </description></item>
        ///   <item><description>
        ///     The existing allocation is large enough to accommodate the enlarged size; this 
        ///     function will not allocate memory. In debug builds this requirement is asserted 
        ///     and will throw if violated.
        ///   </description></item>
        /// </list>
        /// <para>
        /// The implementation shifts the trailing content starting at <paramref name="offset"/>
        /// right by <paramref name="expandSize"/> characters using <c>MemMove</c>, updates
        /// <c>data_->size_</c>, writes a terminating null character and returns a pointer
        /// to the insertion point.
        /// </para>
        /// <para>
        /// Thread-safety: the method is not synchronized. Callers must ensure appropriate
        /// synchronization when multiple threads may access or modify the same BasicString
        /// instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="InvalidOperationException">
        /// Thrown in debug builds when <c>data_ == nullptr</c>, when the buffer is not unique
        /// (<c>data_->referenceCount_ != 1</c>), or when the current allocation is insufficient
        /// to hold the expanded size (the function does not perform allocation).
        /// </exception>
        CharType* ExpandCurrentBuffer( size_t offset, size_t expandSize )
        {
#ifdef _DEBUG
            if ( data_ == nullptr )
            {
				throw InvalidOperationException( L"data_ cannot be null" );
            }
            if ( data_->referenceCount_ != 1 )
            {
                throw InvalidOperationException( L"Cannot expand current buffer when reference count is greater than 1" );
            }
			auto allocatedByteCount = AllocationByteCountForLengthNotZero( data_->size_ );
            auto requiredByteCount = AllocationByteCountForLengthNotZero( data_->size_ + expandSize );
            if ( allocatedByteCount < requiredByteCount )
            {
                throw InvalidOperationException( L"Cannot expand current buffer when allocation is insufficient" );
			}
#endif
            auto currentSize = data_->size_;
            auto remaining = currentSize - offset;
            MemMove( &data_->buffer_[offset + expandSize], &data_->buffer_[offset], remaining );
            data_->size_ += expandSize;
            data_->buffer_[data_->size_] = 0;
            return &data_->buffer_[offset];
        }

        
        /// <summary>
        /// Ensures space for an insertion of <paramref name="expandSize"/> characters at the specified <paramref name="offset"/>.
        /// </summary>
        /// <param name="offset">Zero-based index in the current string where the expansion (gap) should be created. If greater than the current length the behaviour is to allocate space and pad as required by callers.</param>
        /// <param name="expandSize">Number of characters to insert (the size of the expansion gap).</param>
        /// <returns>
        /// Pointer to the character position within the owned buffer that corresponds to the insertion point.
        /// The returned pointer points into memory owned by this BasicString instance and must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The method guarantees that after it returns the string owns a buffer large enough to accommodate the
        /// requested expansion. The implementation chooses one of three strategies:
        /// </para>
        /// <list type="bullet">
        ///   <item><description>If the string has no internal data (<c>data_ == nullptr</c>) a new buffer is allocated sized to <paramref name="expandSize"/> and the pointer to the start of the buffer is returned.</description></item>
        ///   <item><description>If the buffer is shared (<c>data_->referenceCount_ &gt; 1</c>) a fresh buffer large enough for the new size is allocated and the existing content is copied; the string then owns the new unique buffer.</description></item>
        ///   <item><description>When the buffer is unique and the internal allocation already covers the enlarged size the function expands the buffer in-place; otherwise it allocates a new buffer and copies the data.</description></item>
        /// </list>
        /// <para>
        /// Callers that hold raw pointers/iterators into the string must call <c>EnsureUnique()</c> or avoid reusing those references
        /// since this operation may replace the internal buffer and invalidate pointers into the old buffer.
        /// </para>
        /// <para>
        /// Thread-safety: the function is not synchronized; callers must ensure appropriate synchronization when multiple threads
        /// may modify the same BasicString instance concurrently. Producing a unique buffer from a shared buffer is safe because
        /// it does not mutate other BasicString instances that reference the old data object.
        /// </para>
        /// </remarks>
        /// <exception cref="...">
        /// Underlying allocation may fail; allocation helpers (for example <c>Internal::AllocateBytes</c>) will call platform-specific
        /// error routines such as <c>ThrowOSError</c> which will throw. Copy operations use <c>MemCopy</c>/<c>MemMove</c> and will
        /// propagate platform-specific errors if they occur.
        /// </exception>
        CharType* Expand( size_t offset, size_t expandSize )
        {
            auto currentLength = data_ ? data_->size_ : 0;
            if ( offset > currentLength )
            {
                throw ArgumentOutOfRangeException( L"offset" );
            }
            CheckedLengthSum( currentLength, expandSize );
            if ( data_ )
            {
                if ( data_->referenceCount_ > 1 )
                {
                    return ExpandIntoNewBuffer( offset, expandSize );
                }
                else
                {
                    auto currentSize = data_->size_;
                    auto newSize = currentSize + expandSize;
                    auto currentBufferSize = AllocationByteCountForLengthNotZero( currentSize );
                    auto newBufferSize = AllocationByteCountForLengthNotZero( newSize );
                    if ( currentBufferSize == newBufferSize )
                    {
                        return ExpandCurrentBuffer( offset, expandSize );
                    }
                    else
                    {
                        return ExpandIntoNewBuffer( offset, expandSize );
                    }

                }
            }
            else
            {
                data_ = Allocate( expandSize );
                return data_->buffer_;
            }
        }

        /// <summary>
        /// Allocate a new internal buffer and extend the current content by <paramref name="extendSize"/> characters.
        /// </summary>
        /// <param name="extendSize">Number of characters to append space for. May be zero.</param>
        /// <returns>
        /// Pointer to the first newly available character position (i.e. the old end of the string)
        /// inside the newly allocated buffer. The returned pointer refers to memory owned by this
        /// BasicString instance and must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This routine always allocates a new <c>Data</c> instance capable of holding the existing
        /// characters plus <paramref name="extendSize"/> additional characters. The existing content
        /// is copied to the start of the new buffer. After the copy the string takes ownership of the
        /// new buffer and releases the previous <c>Data</c> object (decrementing its reference count).
        /// </para>
        /// <para>
        /// Thread-safety: the method is not synchronized. Callers must ensure appropriate synchronization
        /// when multiple threads may access or modify the same BasicString instance concurrently.
        /// Producing a new buffer from a shared buffer is safe because it does not mutate other
        /// BasicString instances that reference the old data object.
        /// </para>
        /// </remarks>
        /// <exception cref="InvalidOperationException">
        /// In debug builds the method validates preconditions and may throw when <c>data_ == nullptr</c>.
        /// </exception>
        CharType* ExtendIntoNewBuffer( size_t extendSize )
        {
#ifdef _DEBUG
            if ( data_ == nullptr )
            {
                throw InvalidOperationException( L"data cannot be null" );
            }
            if ( data_->referenceCount_ == 1 )
            {
                auto allocatedByteCount = AllocationByteCountForLengthNotZero( data_->size_ );
                auto requiredByteCount = AllocationByteCountForLengthNotZero( data_->size_ + extendSize );
                if ( allocatedByteCount == requiredByteCount )
                {
                    throw InvalidOperationException( L"Call ExtendCurrentBuffer, not ExtendIntoNewBuffer" );
                }
            }

#endif

            auto currentSize = data_->size_;
            auto newSize = currentSize + extendSize;
            auto* newData = Allocate( newSize );
            MemCopy( newData->buffer_, data_->buffer_, currentSize );
            auto* tmp = data_;
            data_ = newData;
            ReleaseData( tmp );
            return &newData->buffer_[currentSize];
        }

        /// <summary>
        /// Extends the current internal buffer in-place by the specified number of characters and
        /// returns a pointer to the first newly available character position.
        /// </summary>
        /// <param name="extendSize">
        /// The number of characters to append to the existing buffer. May be zero.
        /// </param>
        /// <returns>
        /// A pointer to the first character of the appended region (i.e. the previous end of the string).
        /// The returned pointer refers to memory owned by this BasicString instance and must not be freed.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This operation does not allocate a new buffer. It updates the existing buffer in-place and thus
        /// requires unique ownership and sufficient capacity. If the current allocation cannot accommodate
        /// the extended size, callers should use editing operations that trigger reallocation
        /// (e.g. <see cref="ExtendIntoNewBuffer(size_t)"/> or <see cref="Extend(size_t)"/>).
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       Ensures the buffer is uniquely owned (<c>data_->referenceCount_ == 1</c>).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Validates that the rounded allocation size computed via
        ///       <see cref="AllocationByteCountForLengthNotZero(size_t)"/> for <c>size_ + extendSize</c>
        ///       does not exceed the current allocation.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// After extending, the method updates <c>size_</c> and writes a trailing null terminator at
        /// <c>buffer_[size_]</c>. As this may invalidate previously obtained end-iterators, callers
        /// should reacquire iterators or raw pointers after the call.
        /// </para>
        /// <para>
        /// Thread-safety: not synchronized. If multiple threads can modify the same instance,
        /// external synchronization is required.
        /// </para>
        /// </remarks>
        /// <exception cref="InvalidOperationException">
        /// Thrown in debug builds when:
        /// <list type="bullet">
        ///   <item><description><c>data_ == nullptr</c></description></item>
        ///   <item><description><c>data_->referenceCount_ != 1</c> (buffer is shared)</description></item>
        ///   <item><description>Current allocation is insufficient for the requested extension</description></item>
        /// </list>
        /// </exception>
        CharType* ExtendCurrentBuffer( size_t extendSize )
        {
#ifdef _DEBUG
            if ( data_ == nullptr )
            {
                throw InvalidOperationException( L"data_ cannot be null" );
            }
            if ( data_->referenceCount_ != 1 )
            {
                throw InvalidOperationException( L"Cannot extend current buffer when reference count is greater than 1" );
            }
            auto allocatedByteCount = AllocationByteCountForLengthNotZero( data_->size_ );
            auto requiredByteCount = AllocationByteCountForLengthNotZero( data_->size_ + extendSize );
            if ( allocatedByteCount < requiredByteCount )
            {
                throw InvalidOperationException( L"Cannot extend current buffer when allocation is insufficient" );
            }
#endif

            auto currentSize = data_->size_;
            data_->size_ += extendSize;
            data_->buffer_[data_->size_] = 0;
            return &data_->buffer_[currentSize];
        }

        /// <summary>
        /// Extend the current internal buffer in-place by <paramref name="extendSize"/> characters
        /// and return a pointer to the first newly available character position.
        /// </summary>
        /// <param name="extendSize">Number of characters to append (may be zero).</param>
        /// <returns>
        /// Pointer to the first character of the appended region (i.e. the previous end of string).
        /// The returned pointer refers to memory owned by this BasicString instance and must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This routine updates the existing buffer in-place and therefore does not allocate memory.
        /// Callers must ensure the following preconditions are met before calling this method:
        /// </para>
        /// <list type="bullet">
        ///   <item><description>
        ///     <c>data_ != nullptr</c> (there is an existing buffer)
        ///   </description></item>
        ///   <item><description>
        ///     The buffer is uniquely owned (<c>data_->referenceCount_ == 1</c>).
        ///   </description></item>
        ///   <item><description>
        ///     The existing allocation already covers the enlarged size (no allocation required).
        ///   </description></item>
        /// </list>
        /// <para>
        /// The implementation increments <c>data_->size_</c>, writes a terminating null character and
        /// returns a pointer to the first appended character.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. Callers must ensure appropriate synchronization
        /// if multiple threads may access or modify the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="InvalidOperationException">
        /// In debug builds thrown when any of the preconditions are violated:
        /// <list type="bullet">
        ///   <item><description><c>data_ == nullptr</c></description></item>
        ///   <item><description><c>data_->referenceCount_ != 1</c> (buffer is shared)</description></item>
        ///   <item><description>Current allocation is insufficient for the requested extension</description></item>
        /// </list>
        /// </exception>
        CharType* Extend( size_t extendSize )
        {
            CheckedLengthSum( data_ ? data_->size_ : 0, extendSize );
            if ( data_ )
            {
                if ( data_->referenceCount_ > 1 )
                {
                    return ExtendIntoNewBuffer( extendSize );
                }
                else
                {
                    auto currentSize = data_->size_;
                    auto newSize = currentSize + extendSize;
                    auto currentBufferSize = AllocationByteCountForLengthNotZero( currentSize );
                    auto newBufferSize = AllocationByteCountForLengthNotZero( newSize );
                    if ( currentBufferSize == newBufferSize )
                    {
                        return ExtendCurrentBuffer( extendSize );
                    }
                    else
                    {
                        return ExtendIntoNewBuffer( extendSize );
                    }

                }
            }
            else
            {
                data_ = Allocate( extendSize );
                return data_->buffer_;
            }
        }


        /// <summary>
        /// Validates that the provided iterator refers to a position inside this string's valid range.
        /// </summary>
        /// <param name="position">
        /// A <c>const_iterator</c> pointing into this string. The function verifies that
        /// <c>position</c> is not before <c>begin()</c> and is strictly less than <c>end()</c>.
        /// For an empty string the iterator is expected to be <c>nullptr</c>.
        /// </param>
        /// <remarks>
        /// <para>
        /// The function performs pointer comparisons against the internal buffer and does not
        /// dereference <c>position.ptr_</c>. It is intended as a debug-time range validator
        /// for public APIs that accept iterators; callers should ensure the iterator originates
        /// from this string instance.
        /// </para>
        /// <para>
        /// Thread-safety: this routine is not synchronized. Callers must provide external
        /// synchronization if multiple threads may access or modify the same BasicString instance.
        /// </para>
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// Thrown when the string is empty and <c>position.ptr_ != nullptr</c>, when
        /// <c>position.ptr_ &lt; begin()</c>, or when <c>position.ptr_ &gt;= end()</c>.
        /// </exception>
        void RangeCheck( const_iterator position )
        {
            if ( data_ )
            {
                // nullptr is not a valid position for a non-empty string
                if ( position.ptr_ == nullptr )
                {
                    throw std::out_of_range( "position is null" );
                }

                const size_t currentSize = data_->size_;

                // Convert pointers to integer addresses for well-defined comparisons
                auto posAddr = reinterpret_cast<std::uintptr_t>( position.ptr_ );
                auto beginAddr = reinterpret_cast<std::uintptr_t>( data_->buffer_ );
                auto endAddr = reinterpret_cast<std::uintptr_t>( &data_->buffer_[ currentSize ] );

                if ( posAddr < beginAddr )
                {
                    throw std::out_of_range( "position < begin()" );
                }
                if ( posAddr >= endAddr )
                {
                    throw std::out_of_range( "position >= end()" );
                }
            }
            else
            {
                // For an empty string the class expects iterator.ptr_ == nullptr
                if ( position.ptr_ != nullptr )
                {
                    throw std::out_of_range( "string is empty" );
                }
            }
        }


        /// <summary>
        /// Erases a region of characters from the string starting at <paramref name="offset"/>.
        /// </summary>
        /// <param name="offset">
        /// Zero-based index of the first character to erase. If <paramref name="offset"/> is
        /// greater than or equal to the current string length the call is a no-op and returns
        /// a pointer to the end of the string.
        /// </param>
        /// <param name="numberOfCharactersToErase">
        /// Number of characters to remove beginning at <paramref name="offset"/>. If the sum
        /// of <paramref name="offset"/> and this value exceeds the current length the erase
        /// length is clamped to the available characters.
        /// </param>
        /// <returns>
        /// If characters remain after the erase, returns a pointer to the character in the
        /// (possibly updated) internal buffer that now occupies the original <paramref name="offset"/>.
        /// If the erase removes the entire contents the function releases internal storage and
        /// returns <c>nullptr</c>. If <paramref name="offset"/> is past the end a pointer to the
        /// current end of string is returned. If there is no data to operate on the function
        /// returns <c>nullptr</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function chooses between two strategies:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       In-place removal: when the buffer is uniquely owned (<c>data_->referenceCount_ == 1</c>)
        ///       and the allocation size computed by <see cref="AllocationByteCountForLengthNotZero"/>
        ///       does not change for the new logical length, the trailing content is shifted left
        ///       using <c>MemMove</c> and <c>data_->size_</c> is updated.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Reallocation: when the buffer is shared or the rounded allocation changes, a new
        ///       <c>Data</c> buffer is allocated, the preserved prefix and suffix copied into it,
        ///       the previous data object is released and the new buffer becomes owned by this string.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// When the erase results in an empty string the internal buffer is released and the
        /// stored pointer is set to <c>nullptr</c>.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. Callers must ensure exclusive access
        /// when modifying the same BasicString instance from multiple threads.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a SystemException exception.
        /// </exception>
        CharType* Erase( size_t offset, size_t numberOfCharactersToErase )
        {
            if ( !data_ )
            {
                return nullptr;
            }

            const size_t currentSize = data_->size_;

            if ( offset >= currentSize )
            {
                return &data_->buffer_[ currentSize ];
            }

            const size_t available = currentSize - offset;

            if ( numberOfCharactersToErase == 0 )
            {
                return &data_->buffer_[ offset ];
            }

            if ( numberOfCharactersToErase > available )
            {
                numberOfCharactersToErase = available;
            }

            const size_t newSize = currentSize - numberOfCharactersToErase;

            if ( newSize == 0 )
            {
                ReleaseData( data_ );
                data_ = nullptr;
                return nullptr;
            }

            const size_t currentBufferSize = AllocationByteCountForLengthNotZero( currentSize );
            const size_t newBufferSize = AllocationByteCountForLengthNotZero( newSize );

            if ( ( data_->referenceCount_ == 1 ) && ( currentBufferSize == newBufferSize ) )
            {
                const size_t remainingSize = currentSize - ( offset + numberOfCharactersToErase );
                if ( remainingSize )
                {
                    auto* dest = &data_->buffer_[ offset ];
                    MemMove( dest, dest + numberOfCharactersToErase, remainingSize );
                }
                data_->size_ = newSize;
                data_->buffer_[ newSize ] = 0;
                return &data_->buffer_[ offset ];
            }
            else
            {
                Data* newData = Allocate( newSize );
                if ( offset )
                {
                    MemCopy( newData->buffer_, data_->buffer_, offset );
                }
                const size_t remainingSize = currentSize - ( offset + numberOfCharactersToErase );
                if ( remainingSize )
                {
                    MemCopy( &newData->buffer_[ offset ], &data_->buffer_[ offset + numberOfCharactersToErase ], remainingSize );
                }
                ReleaseData( data_ );
                data_ = newData;
                return &data_->buffer_[ offset ];
            }
        }


        
        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> buffer by copying exactly
        /// <paramref name="size"/> characters from <paramref name="string"/>.
        /// </summary>
        /// <param name="string">
        /// Pointer to the source character sequence to copy. The source is not required to be null-terminated;
        /// exactly <paramref name="size"/> characters are copied.
        /// </param>
        /// <param name="size">
        /// The number of characters to copy from <paramref name="string"/>. When zero, the function returns <c>nullptr</c>.
        /// </param>
        /// <returns>
        /// A pointer to a newly allocated <c>Data</c> instance with <c>referenceCount_ == 1</c>, <c>size_ == size</c>,
        /// and a trailing null character written at <c>buffer_[size]</c>. Returns <c>nullptr</c> when <paramref name="size"/> is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// - Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size to the internal
        ///   granularity and ensures a terminating null at <c>buffer_[size]</c>.
        /// </para>
        /// <para>
        /// - Use this initializer when the exact character count is known and the input may not be null-terminated.
        ///   For null-terminated input, consider the overload that infers the length automatically.
        /// </para>
        /// <para>
        /// - This function is frequently used by constructors and assignment helpers in <c>BasicString</c> to
        ///   produce uniquely owned buffers that adhere to the class invariants. Prefer these higher-level APIs
        ///   over raw buffer manipulation.
        /// </para>
        /// <para>
        /// Thread-safety: not synchronized. Callers must ensure appropriate synchronization when multiple threads may
        /// access or modify the same <c>BasicString</c> instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a SystemException exception.
        /// </exception>
        static Data* Initialize( const CharType* string, size_type size )
        {
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string, size );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> buffer by concatenating two character sequences.
        /// </summary>
        /// <param name="string1">Pointer to the first source character sequence.</param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>.</param>
        /// <param name="string2">Pointer to the second source character sequence.</param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance containing the concatenation of the two sequences.
        /// Returns <c>nullptr</c> if the total size is zero.
        /// </returns>
        /// <remarks>
        /// Allocation is performed via <see cref="Allocate(size_t)"/> and writes a trailing null at <c>buffer_[size]</c>.
        /// </remarks>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a SystemException exception.
        /// </exception>
        static Data* Initialize( const CharType* string1, size_type size1, const CharType* string2, size_type size2 )
        {
            auto size = CheckedLengthSum( size1, size2 );
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string1, size1 );
                MemCopyOrZero( data->buffer_ + size1, string2, size2 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> buffer by filling a leading region with a repeated character value
        /// followed by copying exactly <paramref name="size2"/> characters from <paramref name="string2"/>.
        /// </summary>
        /// <param name="value">
        /// The character value to repeat for the leading region.
        /// </param>
        /// <param name="count">
        /// The number of times <paramref name="value"/> is written at the start of the buffer. May be zero.
        /// </param>
        /// <param name="string2">
        /// Pointer to the trailing source character sequence to copy. The source is not required to be null-terminated;
        /// exactly <paramref name="size2"/> characters are copied.
        /// </param>
        /// <param name="size2">
        /// The number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <returns>
        /// A pointer to a newly allocated <c>Data</c> instance with <c>referenceCount_ == 1</c>, <c>size_ == count + size2</c>,
        /// and a trailing null character written at <c>buffer_[count + size2]</c>. Returns <c>nullptr</c> when the total size is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size to the internal granularity and ensures a terminating null.
        /// </para>
        /// <para>
        /// The contents are written in order: first <paramref name="count"/> repetitions of <paramref name="value"/>,
        /// then <paramref name="size2"/> characters copied from <paramref name="string2"/>.
        /// </para>
        /// <para>
        /// This initializer is commonly used by constructors and editing helpers in <c>BasicString</c> when building a string
        /// from a repeated character followed by a provided sequence.
        /// </para>
        /// <para>
        /// Thread-safety: not synchronized. Callers must ensure appropriate synchronization if multiple threads may access or modify the same instance.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a SystemException exception.
        /// </exception>
        static Data* Initialize( CharType value, size_type count, const CharType* string2, size_type size2 )
        {
            auto size = CheckedLengthSum( count, size2 );
            if ( size )
            {
                Data* data = Allocate( size );
                MemSet( data->buffer_, value, count );
                MemCopyOrZero( data->buffer_ + count, string2, size2 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Create and initialize a new internal <c>Data</c> buffer by copying a prefix and filling a suffix with a repeated character.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// </param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>.</param>
        /// <param name="value">Character value that will be repeated to fill the suffix.</param>
        /// <param name="count">Number of times <paramref name="value"/> is written after the copied prefix.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance whose <c>referenceCount_</c> is initialized to 1
        /// and whose <c>buffer_</c> contains the concatenation of the copied prefix followed by <paramref name="count"/> repetitions
        /// of <paramref name="value"/>. Returns <c>nullptr</c> when the total length (<paramref name="size1"/> + <paramref name="count"/>) is zero.
        /// </returns>
        /// <remarks>
        /// - Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size to the internal granularity
        ///   and writes a terminating null at <c>buffer_[size]</c>.
        /// - The caller is responsible for releasing the returned <c>Data*</c> using <see cref="ReleaseData"/>.
        /// - The function copies exactly <paramref name="size1"/> characters from <paramref name="string1"/> and writes exactly
        ///   <paramref name="count"/> repetitions of <paramref name="value"/>; neither source is required to be null-terminated.
        /// </remarks>
        /// <exception cref="...">Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may throw on failure.</exception>
        static Data* Initialize( const CharType* string1, size_type size1, CharType value, size_type count )
        {
            auto size = CheckedLengthSum( size1, count );
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string1, size1 );
                MemSet( data->buffer_ + size1, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }



        /// <summary>
        /// Create and initialize a new internal <c>Data</c> buffer by concatenating three character sequences.
        /// </summary>
        /// <param name="string1">Pointer to the first source character sequence. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.</param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>.</param>
        /// <param name="string2">Pointer to the second source character sequence. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.</param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>.</param>
        /// <param name="string3">Pointer to the third source character sequence. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.</param>
        /// <param name="size3">Number of characters to copy from <paramref name="string3"/>.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance whose <c>referenceCount_</c> is initialized to 1
        /// and whose <c>buffer_</c> contains the concatenation of the provided sequences.
        /// Returns <c>nullptr</c> when the total length (<paramref name="size1"/> + <paramref name="size2"/> + <paramref name="size3"/>) is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// - Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size
        ///   to the internal granularity and writes a terminating null at <c>buffer_[size]</c>.
        /// - The contents are copied in order: first <paramref name="string1"/> (length <paramref name="size1"/>),
        ///   then <paramref name="string2"/> (length <paramref name="size2"/>), then <paramref name="string3"/> (length <paramref name="size3"/>).
        /// - The function copies exactly the specified lengths; none of the sources are required to be null-terminated.
        /// - The caller is responsible for releasing the returned <c>Data*</c> using <see cref="ReleaseData"/>.
        /// </para>
        /// <para>
        /// Thread-safety: the routine itself is not synchronized; callers must ensure appropriate synchronization
        /// if multiple threads may access or modify the same BasicString instance.
        /// </para>
        /// </remarks>
        /// <exception cref="...">Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may throw on failure.</exception>
        static Data* Initialize( const CharType* string1, size_type size1, const CharType* string2, size_type size2, const CharType* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, size2 ), size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string1, size1 );
                MemCopyOrZero( data->buffer_ + size1, string2, size2 );
                MemCopyOrZero( data->buffer_ + size1 + size2, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Create and initialize a new internal <c>Data</c> buffer by filling a leading region
        /// with a repeated character and then appending two provided character sequences.
        /// </summary>
        /// <param name="value">Character to repeat for the leading region.</param>
        /// <param name="count">Number of times <paramref name="value"/> is written at the start of the buffer.</param>
        /// <param name="string2">Pointer to the second source character sequence. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.</param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>.</param>
        /// <param name="string3">Pointer to the third source character sequence. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.</param>
        /// <param name="size3">Number of characters to copy from <paramref name="string3"/>.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance whose <c>referenceCount_</c> is initialized to 1
        /// and whose <c>buffer_</c> contains <paramref name="count"/> repetitions of <paramref name="value"/>
        /// followed by the characters copied from <paramref name="string2"/> and <paramref name="string3"/>.
        /// Returns <c>nullptr</c> when the total length (<paramref name="count"/> + <paramref name="size2"/> + <paramref name="size3"/>) is zero.
        /// </returns>
        /// <remarks>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       Allocation is performed via <see cref="Allocate(size_t)"/>, which rounds the allocation size
        ///       to the internal granularity and writes a terminating null at <c>buffer_[size]</c>.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       The contents are written in order:
        ///       first the repeated <paramref name="value"/> (count times),
        ///       then <paramref name="string2"/> (<paramref name="size2"/> characters),
        ///       then <paramref name="string3"/> (<paramref name="size3"/> characters).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       The function copies exactly the specified lengths; none of the sources are required to be null-terminated.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       The caller is responsible for releasing the returned <c>Data*</c> using <see cref="ReleaseData"/>.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// Thread-safety: the routine itself is not synchronized; callers must ensure appropriate synchronization
        /// if multiple threads may access or modify the same BasicString instance.
        /// </para>
        /// </remarks>
        /// <exception cref="...">Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may throw on failure.</exception>
        static Data* Initialize( CharType value, size_type count, const CharType* string2, size_type size2, const CharType* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( count, size2 ), size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                MemSet( data->buffer_, value, count );
                MemCopyOrZero( data->buffer_ + count, string2, size2 );
                MemCopyOrZero( data->buffer_ + count + size2, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }


        /// <summary>
        /// Create and initialize a new internal <c>Data</c> buffer by copying a prefix,
        /// filling a middle region with a repeated character value, and then copying a suffix.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The function copies exactly <paramref name="size1"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">
        /// Number of characters to copy from <paramref name="string1"/>.
        /// </param>
        /// <param name="value">
        /// Character value that will be repeated in the middle region.
        /// </param>
        /// <param name="count">
        /// Number of times <paramref name="value"/> is written after the prefix.
        /// </param>
        /// <param name="string3">
        /// Pointer to the suffix characters to copy. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.
        /// The function copies exactly <paramref name="size3"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size3">
        /// Number of characters to copy from <paramref name="string3"/>.
        /// </param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance whose <c>referenceCount_</c> is initialized to 1
        /// and whose <c>buffer_</c> contains the concatenation: prefix (size1) + repeated value (count) + suffix (size3).
        /// Returns <c>nullptr</c> when the total length (<paramref name="size1"/> + <paramref name="count"/> + <paramref name="size3"/>) is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// - Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size
        ///   to the internal granularity and writes a terminating null at <c>buffer_[size]</c>.
        /// - The contents are written in order: first the copied prefix, then exactly <paramref name="count"/>
        ///   repetitions of <paramref name="value"/>, then the copied suffix. Exact lengths are used; no null-termination
        ///   is assumed for the input pointers.
        /// - The caller is responsible for releasing the returned <c>Data*</c> using <see cref="ReleaseData"/>.
        /// </para>
        /// <para>
        /// Thread-safety: the routine itself is not synchronized; callers must ensure appropriate synchronization
        /// if multiple threads may access or modify the same BasicString instance.
        /// </para>
        /// </remarks>
        /// <exception cref="...">
        /// Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may throw platform-specific
        /// exceptions (for example via <c>ThrowOSError</c>) on allocation failure.
        /// </exception>
        static Data* Initialize( const CharType* string1, size_type size1, CharType value, size_type count, const CharType* string3, size_type size3 )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, count ), size3 );
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string1, size1 );
                MemSet( data->buffer_ + size1, value, count );
                MemCopyOrZero( data->buffer_ + size1 + count, string3, size3 );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Create and initialize a new internal <c>Data</c> buffer by copying a prefix,
        /// copying a middle sequence and then filling a trailing region with a repeated character.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The function copies exactly <paramref name="size1"/> characters; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>.</param>
        /// <param name="string2">
        /// Pointer to the middle characters to copy. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.
        /// The function copies exactly <paramref name="size2"/> characters; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>.</param>
        /// <param name="value">Character value that will be repeated to fill the suffix (trailing region).</param>
        /// <param name="count">Number of times <paramref name="value"/> is written after the copied prefix and middle sequence.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance with <c>referenceCount_</c> == 1 and
        /// <c>buffer_</c> containing: prefix (size1) + middle (size2) + repeated value (count).
        /// Returns <c>nullptr</c> when total length (<paramref name="size1"/> + <paramref name="size2"/> + <paramref name="count"/>) is zero.
        /// </returns>
        /// <remarks>
        /// <para>Allocation is performed via <see cref="Allocate(size_t)"/>, which rounds the allocation size to the internal granularity
        /// and writes a terminating null at <c>buffer_[size]</c>.</para>
        /// <para>The contents are written in order and exact lengths are used; no null-termination is assumed for the input pointers.</para>
        /// <para>The caller is responsible for releasing the returned <c>Data*</c> using <see cref="ReleaseData"/>.</para>
        /// </remarks>
        /// <exception cref="...">Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may throw on allocation failure.</exception>
        static Data* Initialize( const CharType* string1, size_type size1, const CharType* string2, size_type size2, CharType value, size_type count )
        {
            auto size = CheckedLengthSum( CheckedLengthSum( size1, size2 ), count );
            if ( size )
            {
                Data* data = Allocate( size );
                MemCopyOrZero( data->buffer_, string1, size1 );
                MemCopyOrZero( data->buffer_ + size1, string2, size2 );
                MemSet( data->buffer_ + size1 + size2, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }


        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> buffer by copying characters from the input range [<paramref name="first"/>, <paramref name="last"/>).
        /// </summary>
        /// <typeparam name="InputIt">
        /// An input iterator type denoting the source range. The iterator's value_type must be convertible to <c>CharType</c>.
        /// </typeparam>
        /// <param name="first">Iterator to the first element in the source range to copy.</param>
        /// <param name="last">Iterator one past the last element in the source range to copy.</param>
        /// <returns>
        /// A pointer to a newly allocated <c>Data</c> instance with <c>referenceCount_ == 1</c>, <c>size_ == std::distance(first, last)</c>,
        /// and a trailing null character written at <c>buffer_[size]</c>. Returns <c>nullptr</c> when the range is empty.
        /// </returns>
        /// <remarks>
        /// <para>
        /// - The function computes the number of elements using <c>std::distance</c>, allocates storage via <see cref="Allocate(size_t)"/>,
        ///   and copies the range into the destination using <c>std::copy</c>.
        /// </para>
        /// <para>
        /// - Use this initializer when constructing a <c>BasicString</c> from iterator ranges, e.g. containers, pointer ranges, or custom iterators.
        /// </para>
        /// <para>
        /// - Allocation size is rounded internally based on the string's allocation granularity.
        /// </para>
        /// <para>
        /// - Prefer Harlinn.Common.Core string facilities over raw C-style APIs to maintain consistent memory management and safety guarantees.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a platform-specific error.
        /// </exception>
        template<typename InputIt>
			requires std::is_same_v<typename std::iterator_traits<InputIt>::value_type, CharType> && 
                std::bidirectional_iterator<InputIt>
        static Data* Initialize( InputIt first, InputIt last )
        {
            /*
            if ( first != last )
            {
				backIt = last - 1;
                if ( *backIt == static_cast<CharType>( 0 ) )
                {
                    last = backIt;
				}
            }
            */
            auto size = std::distance( first, last );
            if ( size )
            {
                Data* data = Allocate( size );
                std::copy( first, last, data->buffer_ );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Initializes a new internal <c>Data</c> buffer by copying characters from a single-pass input iterator range.
        /// </summary>
        /// <typeparam name="InputIt">An input iterator type whose <c>value_type</c> is convertible to <c>CharType</c>.</typeparam>
        /// <param name="first">Iterator to the first element in the source range.</param>
        /// <param name="last">Iterator one past the last element in the source range.</param>
        /// <returns>
        /// Pointer to a newly allocated <c>Data</c> instance containing the copied characters.
        /// Returns <c>nullptr</c> when the range is empty.
        /// </returns>
        /// <remarks>
        /// This overload handles single-pass input iterators (non-forward). It accumulates elements into a temporary
        /// contiguous buffer and then allocates the final internal <c>Data</c> object sized to the exact element count.
        /// </remarks>
        template<typename InputIt>
            requires ( std::is_same_v<typename std::iterator_traits<InputIt>::value_type, CharType> &&
                !std::bidirectional_iterator<InputIt> && std::input_iterator<InputIt> )
        static Data* Initialize( InputIt first, InputIt last )
        {
			boost::container::small_vector<CharType, 256> temp;
            for ( ; first != last; ++first )
            {
                temp.push_back( static_cast<CharType>( *first ) );
            }

            /*
            if ( temp.size( ) && temp.back() == static_cast<CharType>( 0 ) )
            {
                temp.pop_back( );
            }
            */

            if ( temp.empty( ) )
            {
                return nullptr;
            }

            size_type size = static_cast<size_type>( temp.size( ) );
            Data* data = Allocate( size );
            MemCopy( data->buffer_, temp.data( ), size );
            return data;
        }

        /// <summary>
        /// Initializes a new internal Data buffer from a null-terminated character sequence.
        /// </summary>
        /// <param name="string">
        /// Pointer to a null-terminated character sequence of type <see cref="CharType"/>.
        /// The pointer may be <c>nullptr</c>; in that case the computed length is zero and the
        /// function returns <c>nullptr</c>.
        /// </param>
        /// <returns>
        /// A pointer to a newly allocated <c>Data</c> instance whose <c>buffer_</c> contains
        /// a copy of the input characters (excluding the terminating null), <c>size_</c> equals
        /// the number of characters copied, and a trailing null is written at <c>buffer_[size_]</c>.
        /// Returns <c>nullptr</c> if the input string length is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The length of the input is computed using <c>Common::Internal::LengthOf</c>, which
        /// measures characters (not bytes) for the current <see cref="CharType"/>.
        /// The allocation is performed via <see cref="Allocate(size_type)"/> ensuring the buffer
        /// adheres to the internal allocation granularity and terminator invariants.
        /// </para>
        /// <para>
        /// Prefer higher-level constructors of <see cref="BasicString{T}"/> when building string
        /// instances from null-terminated inputs, which internally call this helper to maintain
        /// consistent memory management using the Harlinn.Common.Core facilities rather than
        /// raw C-style APIs.
        /// </para>
        /// <exception cref="SystemException">
        /// If memory allocation fails, underlying helpers will call <c>ThrowOSError</c> which
        /// throws a platform-specific error exception.
        /// </exception>
        /// <seealso cref="Initialize(const CharType*, size_type)"/>
        /// <seealso cref="BasicString{T}::BasicString(const CharType*)"/>
        static Data* Initialize( const CharType* string )
        {

            auto size = Common::Internal::LengthOf( string );
            return Initialize( string, size );
        }


        /// <summary>
        /// Allocates and initializes a new internal <c>Data</c> buffer filled with a repeated character value.
        /// </summary>
        /// <param name="count">
        /// The number of characters to write into the buffer. When zero, the function returns <c>nullptr</c>.
        /// </param>
        /// <param name="value">
        /// The character value to repeat across the newly allocated buffer.
        /// </param>
        /// <returns>
        /// A pointer to a newly allocated <c>Data</c> instance with <c>referenceCount_ == 1</c>,
        /// <c>size_ == count</c>, and a trailing null terminator written at <c>buffer_[count]</c>.
        /// Returns <c>nullptr</c> when <paramref name="count"/> is zero.
        /// </returns>
        /// <remarks>
        /// <para>
        /// - Allocation is performed via <see cref="Allocate(size_t)"/> which rounds the allocation size to the internal
        ///   granularity and ensures a trailing terminator at <c>buffer_[count]</c>.
        /// </para>
        /// <para>
        /// - The buffer content is written using <c>MemSet</c> and is not dependent on any locale. For wide strings,
        ///   this repeats the specified <paramref name="value"/> as <c>wchar_t</c> elements.
        /// </para>
        /// <para>
        /// - Prefer higher-level `BasicString` constructors and editing methods when building strings from repeated
        ///   characters to maintain consistent ownership and safety guarantees provided by Harlinn.Common.Core.
        /// </para>
        /// <example>
        /// <code>
        /// // Create an internal Data buffer for 10 asterisks
        /// auto* data = Initialize(10, static_cast<CharType>('*'));
        /// </code>
        /// </example>
        /// <exception cref="SystemException">
        /// If the underlying memory allocation fails, <c>Internal::AllocateBytes</c> (used by <see cref="Allocate(size_t)"/>) calls <c>ThrowOSError</c>,
        /// which throws a platform-specific error.
        /// </exception>
        static Data* Initialize( size_type count, CharType value )
        {
            if ( count )
            {
                Data* data = Allocate( count );
                MemSet( data->buffer_, value, count );
                return data;
            }
            else
            {
                return nullptr;
            }
        }

        /// <summary>
        /// Constructs a <see cref="BasicString{T}"/> that references an existing internal <c>Data</c> buffer.
        /// </summary>
        /// <param name="data">
        /// Pointer to an existing <c>Data</c> instance that holds the string content. May be <c>nullptr</c>.
        /// When non-null, the pointer is stored and may be shared among multiple <c>BasicString</c> instances.
        /// </param>
        /// <param name="addRef">
        /// When <c>true</c> and <paramref name="data"/> is non-null, increments the internal reference count
        /// via <c>Data::AddRef()</c>. When <c>false</c>, the constructor assumes ownership was already accounted for
        /// by the caller and does not modify the reference count.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor enables efficient creation of string objects that share the same backing storage.
        /// Reference counting is used to manage the lifetime of the internal buffer. Use <see cref="EnsureUnique"/>
        /// before mutating through raw pointers, references, or iterators if other shared references may exist.
        /// </para>
        /// <para>
        /// Prefer using higher-level APIs in Harlinn.Common.Core (e.g., constructors from character ranges,
        /// <see cref="Initialize(const CharType*, size_type)"/>, and editing functions) over raw C-style manipulation
        /// to maintain consistent ownership and safety guarantees. For Windows-related text processing, use facilities
        /// from Harlinn.Windows; for numeric/string conversions or formatting consider Harlinn.Common.Core helpers
        /// and Harlinn.Math where applicable.
        /// </para>
        /// </remarks>
        BasicString( Data* data, bool addRef = true ) noexcept
            : data_( data )
        {
            if ( addRef && data )
            {
                data->AddRef( );
            }
        }
    public:
        
        /// <summary>
        /// Initializes a new empty instance of <see cref="BasicString{T}"/>.
        /// </summary>
        /// <remarks>
        /// <para>
        /// The constructed string has no internal data; <c>data_</c> is set to <c>nullptr</c>, and
        /// methods that depend on existing content will behave as operating on an empty string.
        /// </para>
        /// <para>
        /// To populate the string, use constructors that accept character pointers, spans, or other
        /// string objects, or call editing methods like <see cref="Append"/> and <see cref="Insert"/>.
        /// </para>
        /// <para>
        /// When building applications, prefer the high-level facilities provided by the Harlinn.Common.Core
        /// library (e.g., string conversions and formatting) rather than raw C-style APIs to ensure consistent
        /// memory management, performance, and safety in Windows environments.
        /// </para>
        /// </remarks>
        constexpr BasicString( ) noexcept
            : data_( nullptr )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> from a null-terminated character sequence.
        /// </summary>
        /// <param name="string">
        /// Pointer to a null-terminated character buffer of type <see cref="CharType"/>.
        /// May be <c>nullptr</c>. When the computed length is zero the constructed string is empty.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to <see cref="Initialize(const CharType*)"/> which computes the input length,
        /// allocates the internal buffer using the class allocation granularity, copies the characters excluding
        /// the terminating null, and ensures a trailing null terminator in the internal storage.
        /// </para>
        /// <para>
        /// Multiple <see cref="BasicString{T}"/> instances may share the same internal buffer via reference counting
        /// when constructed through other APIs. This constructor produces a uniquely owned buffer.
        /// Use <see cref="EnsureUnique"/> before mutating through raw pointers/iterators if other shared references may exist.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities over raw C-style APIs for Windows applications.
        /// For conversions between ANSI and Wide strings use <see cref="Internal::From(const wchar_t*, size_t, unsigned, unsigned)"/>
        /// and <see cref="Internal::From(const char*, size_t, unsigned, unsigned)"/> or the respective <c>From</c> helpers on this type.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// If memory allocation fails, underlying helpers may call <c>ThrowOSError</c> which throws a SystemException.
        /// </exception>
        BasicString( const CharType* string )
            : data_( Initialize( string ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> from a character buffer and an explicit length.
        /// </summary>
        /// <param name="string">
        /// Pointer to the source character buffer. The buffer is not required to be null-terminated; exactly
        /// <paramref name="size"/> characters are copied.
        /// </param>
        /// <param name="size">
        /// The number of characters to copy from <paramref name="string"/> into the newly allocated internal buffer.
        /// When zero, the constructed string will be empty.
        /// </param>
        /// <returns>
        /// A <see cref="BasicString{T}"/> that uniquely owns its internal buffer. The internal buffer is terminated
        /// with a null character at index <c>size</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This constructor delegates to <see cref="Initialize(const CharType*, size_type)"/> which allocates a buffer
        /// sized according to the string's internal allocation granularity, copies exactly <paramref name="size"/> characters,
        /// and writes a trailing null terminator. The resulting instance has a reference count of one on the internal data.
        /// </para>
        /// <para>
        /// Prefer using high-level facilities in Harlinn.Common.Core for subsequent editing and manipulation instead of
        /// raw C-style APIs. For Windows-specific text handling and conversions consider Harlinn.Windows utilities; for
        /// formatting and numeric conversions see helpers in Harlinn.Common.Core and Harlinn.Math.
        /// </para>
        /// <exception cref="SystemException">
        /// Allocation failures propagate via <c>ThrowOSError</c> invoked by the underlying allocator.
        /// </exception>
        BasicString( const CharType* string, size_type size )
            : data_( Initialize( string, size ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <c>BasicString&lt;T&gt;</c> by concatenating two character sequences.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the first character sequence. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The source is not required to be null-terminated; exactly <paramref name="size1"/> characters are copied.
        /// </param>
        /// <param name="size1">
        /// Number of characters to copy from <paramref name="string1"/>. May be zero.
        /// </param>
        /// <param name="string2">
        /// Pointer to the second character sequence. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.
        /// The source is not required to be null-terminated; exactly <paramref name="size2"/> characters are copied.
        /// </param>
        /// <param name="size2">
        /// Number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold
        /// <paramref name="size1"/> + <paramref name="size2"/> characters, copies the contents of the two
        /// sequences in order, and writes a trailing null terminator at the end of the internal buffer.
        /// </para>
        /// <para>
        /// The allocation and initialization are delegated to <see cref="Initialize(const CharType*, size_type, const CharType*, size_type)"/>,
        /// which adheres to the allocation granularity policy of <c>BasicString&lt;T&gt;</c>.
        /// </para>
        /// <para>
        /// Prefer higher-level editing APIs (e.g., <c>Append</c>, <c>Insert</c>, <c>Replace</c>) from Harlinn.Common.Core
        /// when composing strings incrementally, and consider conversion helpers in this header to interoperate with
        /// Windows text encodings instead of raw Win32 APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers invoke platform-specific error routines.
        /// </exception>
        /// <example>
        /// <code>
        /// using namespace Harlinn::Common::Core;
        /// AnsiString a("foo", 3, "bar", 3);          // Produces "foobar"
        /// WideString w(L"hello", 5, L" world", 6);   // Produces "hello world"
        /// </code>
        /// </example>
        BasicString( const CharType* string1, size_type size1, const CharType* string2, size_type size2 )
            : data_( Initialize( string1, size1, string2, size2 ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> by creating an internal buffer that
        /// contains <paramref name="count"/> repetitions of <paramref name="value"/> followed by the characters
        /// copied from <paramref name="string2"/> (exactly <paramref name="size2"/> characters).
        /// </summary>
        /// <param name="value">The character to repeat at the start of the new string.</param>
        /// <param name="count">The number of times <paramref name="value"/> is written at the beginning of the buffer. May be zero.</param>
        /// <param name="string2">
        /// Pointer to the trailing character sequence to append. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.
        /// The function copies exactly <paramref name="size2"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>. May be zero.</param>
        /// <remarks>
        /// <para>
        /// This constructor delegates to the internal <see cref="Initialize(CharType, size_type, const CharType*, size_type)"/> helper
        /// which performs allocation according to the string class allocation granularity and writes a trailing null terminator.
        /// </para>
        /// <para>
        /// When the total length (<paramref name="count"/> + <paramref name="size2"/>) is zero the constructed string is empty.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers will propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// // Create a string that begins with five asterisks followed by "hello"
        /// BasicString<char> s( '*', 5, "hello", 5 ); // produces "*****hello"
        /// </code>
        /// </example>
        BasicString( CharType value, size_type count, const CharType* string2, size_type size2 )
            : data_( Initialize( value, count, string2, size2 ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> by copying a prefix and then appending a repeated character value.
        /// </summary>
        /// <param name="string1">Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.</param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>. May be zero.</param>
        /// <param name="value">The character value to repeat after the copied prefix.</param>
        /// <param name="count">Number of times <paramref name="value"/> is written after the copied prefix. May be zero.</param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <see cref="Initialize(const CharType*, size_type, CharType, size_type)"/> helper which
        /// allocates a uniquely owned internal buffer sized according to the string's allocation granularity, copies the prefix and fills the suffix
        /// with <paramref name="count"/> repetitions of <paramref name="value"/>, and ensures a trailing null terminator.
        /// </para>
        /// <para>
        /// If the total length (<paramref name="size1"/> + <paramref name="count"/>) is zero the constructed string is empty and no internal buffer is allocated.
        /// </para>
        /// <para>
        /// Callers should prefer the higher-level Harlinn.Common.Core facilities for conversions and editing where applicable.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if underlying memory allocation fails; allocation helpers will propagate platform-specific errors (for example via <c>ThrowOSError</c>).
        /// </exception>
        BasicString( const CharType* string1, size_type size1, CharType value, size_type count )
            : data_( Initialize( string1, size1, value, count ) )
        {
        }

        /// <summary>
        /// Constructs a <see cref="BasicString{T}"/> by copying the contents of two contiguous containers.
        /// </summary>
        /// <param name="span1">
        /// The first contiguous container whose <c>value_type</c> must be identical to the string's <c>CharType</c>.
        /// The elements from <paramref name="span1"/> are copied into the newly allocated internal buffer as the leading segment.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose <c>value_type</c> must be identical to the string's <c>CharType</c>.
        /// The elements from <paramref name="span2"/> are copied and appended after the contents of <paramref name="span1"/>.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor is constrained at compile time to accept only contiguous container-like types whose element
        /// type matches <c>CharType</c> (enforced by the template <c>requires</c> clause).
        /// The contents are copied using the internal <see cref="Initialize(const CharType*, size_type, const CharType*, size_type)"/>
        /// helper which allocates a uniquely owned internal <c>Data</c> buffer. After construction the resulting
        /// <see cref="BasicString{T}"/> owns its buffer and has a reference count of one.
        /// </para>
        /// <para>
        /// Allocation follows the string class allocation granularity. Callers that hold raw pointers or iterators into
        /// other string instances should call <see cref="EnsureUnique"/> before performing mutations to avoid invalidating
        /// references that may originate from shared buffers.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when the underlying memory allocation fails during initialization (propagated from the internal allocator).
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "Hello";
        /// std::string_view b = " World";
        /// BasicString<char> s( a, b ); // produces "Hello World"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, const CharType*, size_type)"/>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires (std::is_same_v<typename SpanT1::value_type, CharType> && std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{CharType}"/> by copying the contents of a contiguous container
        /// followed by a specified number of characters from a raw character pointer.
        /// </summary>
        /// <param name="span1">
        /// A contiguous container whose <c>value_type</c> is identical to this string's <c>CharType</c>.
        /// The elements in <paramref name="span1"/> are copied into the newly allocated internal buffer as the leading segment.
        /// </param>
        /// <param name="string2">
        /// Pointer to the second character sequence to append after <paramref name="span1"/>. May be <c>nullptr</c> only when
        /// <paramref name="size2"/> is zero. The source is not required to be null-terminated; exactly <paramref name="size2"/>
        /// characters are copied.
        /// </param>
        /// <param name="size2">
        /// The number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <c>Initialize(const CharType*, size_type, const CharType*, size_type)</c>
        /// helper which performs allocation according to the string's allocation granularity, copies the two sequences in order,
        /// and ensures a trailing null terminator. When the total length (<c>span1.size() + size2</c>) is zero the constructed
        /// string is empty and no internal buffer is allocated.
        /// </para>
        /// <para>
        /// The template is constrained to contiguous container-like types (see <c>ContiguousContainerLike</c>) and requires
        /// <c>std::is_same_v<typename SpanT::value_type, CharType></c>.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "Hello";
        /// BasicString<char> s( a, " world", 6 ); // produces "Hello world"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( const SpanT& span1, const CharType* string2, size_type size2 )
            : data_( Initialize( span1.data( ), span1.size( ), string2, size2 ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by copying exactly <paramref name="size1"/> characters from
        /// the raw character pointer <paramref name="string1"/> and then appending the contents of
        /// <paramref name="span2"/>. The resulting instance owns a uniquely allocated internal buffer sized to
        /// hold the concatenation (rounded according to the class allocation granularity).
        /// </summary>
        /// <param name="string1">
        /// Pointer to the first input character sequence. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The pointer is not required to be null-terminated; exactly <paramref name="size1"/> characters are copied.
        /// </param>
        /// <param name="size1">
        /// The number of characters to copy from <paramref name="string1"/>. When zero, no characters are copied from the pointer.
        /// </param>
        /// <param name="span2">
        /// A contiguous container-like object whose <c>value_type</c> is identical to this string's character type.
        /// The elements in <paramref name="span2"/> are appended after the characters copied from <paramref name="string1"/>.
        /// </param>
        /// <remarks>
        /// The constructor delegates initialization to the internal <see cref="Initialize(const CharType*, size_type, const CharType*, size_type)"/>
        /// helper which performs allocation using the string's allocation granularity and writes a terminating null character.
        /// If the total length ( <paramref name="size1"/> + <c>span2.size()</c> ) is zero the constructed string will be empty
        /// and no internal buffer is allocated. Callers should prefer higher-level editing APIs when composing strings incrementally.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers will propagate platform-specific errors (for example via ThrowOSError).
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view suffix = " world";
        /// BasicString<char> s( "Hello", 5, suffix ); // produces "Hello world"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, const CharType*, size_type)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( const CharType* string1, size_type size1, const SpanT& span2 )
            : data_( Initialize( string1, size1, span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{CharType}"/> by creating an internal buffer that
        /// contains <paramref name="count"/> repetitions of <paramref name="value"/> followed by the
        /// elements from <paramref name="span"/>.
        /// </summary>
        /// <param name="value">The character to repeat at the start of the new string.</param>
        /// <param name="count">
        /// The number of times <paramref name="value"/> is written at the beginning of the buffer.
        /// May be zero; when the total resulting length is zero the constructed string will be empty.
        /// </param>
        /// <param name="span">
        /// A contiguous container-like object whose <c>value_type</c> is identical to this string's
        /// character type. The elements in <paramref name="span"/> are appended after the repeated values.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <c>Initialize(CharType, size_type, const CharType*, size_type)</c>
        /// helper which performs allocation according to the string's internal allocation granularity,
        /// writes the repeated characters, copies the contents of <paramref name="span"/>, and ensures a
        /// trailing null terminator in the internal buffer.
        /// </para>
        /// <para>
        /// Thread-safety: this constructor is not synchronized. If multiple threads access the same source
        /// container concurrently, external synchronization is required. After construction the resulting
        /// BasicString owns its buffer and has a reference count of one.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers will propagate platform-specific errors
        /// (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view suffix = "hello";
        /// BasicString<char> s( '*', 5, suffix ); // produces "*****hello"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(CharType,size_type,const CharType*,size_type)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( CharType value, size_type count, const SpanT& span )
            : data_( Initialize( value, count, span.data( ), span.size( ) ) )
        {
        }

        /// <summary>
        /// Initializes a new <see cref="BasicString{CharType}"/> by prepending a single character value
        /// and then copying the contents of a contiguous container-like span.
        /// </summary>
        /// <param name="value">The character to write as the first character of the new string.</param>
        /// <param name="span">A contiguous container-like object whose element type must match <c>CharType</c>.
        /// The elements of <paramref name="span"/> are copied and appended after <paramref name="value"/>.</param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <c>Initialize(CharType, size_type, const CharType*, size_type)</c>
        /// helper which allocates a uniquely owned internal buffer sized according to the class allocation granularity,
        /// writes the leading character, copies the span content and ensures a trailing null terminator.
        /// </para>
        /// <para>
        /// Allocation follows the string class allocation granularity. If memory allocation fails the underlying
        /// allocation helper will signal a platform-specific error (for example by calling <c>ThrowOSError</c>).
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails during initialization.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view suffix = "world";
        /// BasicString<char> s( '*', suffix ); // produces "*world"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(CharType,size_type,const CharType*,size_type)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( CharType value, const SpanT& span )
            : data_( Initialize( value, 1, span.data( ), span.size( ) ) )
        {
        }

        /// <summary>
        /// Constructs a new instance of <see cref="BasicString"/> by copying the contents of a contiguous container
        /// and then appending a repeated character value.
        /// </summary>
        /// <param name="span">
        /// A contiguous container-like object whose <c>value_type</c> is identical to this string's character type.
        /// The elements in <paramref name="span"/> are copied into the newly allocated internal buffer as the leading segment.
        /// </param>
        /// <param name="value">
        /// The character value to append after the contents of <paramref name="span"/>.
        /// </param>
        /// <param name="count">
        /// Number of times <paramref name="value"/> is written after the copied <paramref name="span"/>.
        /// May be zero; when the total resulting length is zero the constructed string will be empty.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <see cref="Initialize(CharType,size_type,CharType,size_type)"/> helper
        /// which performs allocation according to the string's allocation granularity, copies the span content and fills the suffix
        /// with <paramref name="count"/> repetitions of <paramref name="value"/>, and ensures a trailing null terminator.
        /// </para>
        /// <para>
        /// The template constraint enforces at compile time that the element type of <paramref name="span"/> matches the
        /// string's character type (<c>CharType</c>).
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails during initialization. Allocation helpers will propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view suffix = "hello";
        /// BasicString<char> s( suffix, '*', 5 ); // produces "hello*****"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( const SpanT& span, CharType value, size_type count )
            : data_( Initialize( span.data( ), span.size( ), value, count ) )
        {
        }

        /// <summary>
        /// Constructs a new instance of <see cref="BasicString{CharType}"/> by prepending a single character
        /// and then copying the contents of a contiguous container-like span.
        /// </summary>
        /// <param name="span">
        /// A contiguous container-like object whose element type must match <c>CharType</c>.
        /// The elements of <paramref name="span"/> are copied and appended after <paramref name="value"/>.
        /// </param>
        /// <param name="value">
        /// The character to write as the first character of the new string.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <c>Initialize(CharType, size_type, const CharType*, size_type)</c>
        /// helper which allocates a uniquely owned internal buffer sized according to the class allocation granularity,
        /// writes the leading character, copies the span content and ensures a trailing null terminator.
        /// </para>
        /// <para>
        /// If the total resulting length is zero the constructed string will be empty and no internal buffer is allocated.
        /// Use Harlinn.Common.Core conversion and editing helpers where possible to preserve ownership semantics.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// std::string_view suffix = "world";
        /// BasicString<char> s( '*', suffix ); // produces "*world"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(CharType, size_type, const CharType*, size_type)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString( const SpanT& span, CharType value )
            : data_( Initialize( span.data( ), span.size( ), value, 1 ) )
        {
        }


        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by concatenating three character sequences.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the first character sequence to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The function copies exactly <paramref name="size1"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">
        /// The number of characters to copy from <paramref name="string1"/>. May be zero.
        /// </param>
        /// <param name="string2">
        /// Pointer to the second character sequence to copy. May be <c>nullptr</c> only when <paramref name="size2"/> is zero.
        /// The function copies exactly <paramref name="size2"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size2">
        /// The number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <param name="string3">
        /// Pointer to the third character sequence to copy. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.
        /// The function copies exactly <paramref name="size3"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size3">
        /// The number of characters to copy from <paramref name="string3"/>. May be zero.
        /// </param>
        /// <remarks>
        /// This constructor delegates to the internal <see cref="Initialize(const CharType*, size_type, const CharType*, size_type, const CharType*, size_type)"/>
        /// helper which performs allocation according to the string class allocation granularity, copies the provided sequences in order,
        /// and ensures a trailing null terminator. When the total resulting length ( <paramref name="size1"/> + <paramref name="size2"/> + <paramref name="size3"/> )
        /// is zero the constructed string will be empty and no internal buffer is allocated.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers will propagate platform-specific errors (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <example>
        /// <code>
        /// // Construct a BasicString<char> containing "hello:world!"
        /// BasicString<char> s( "hello", 5, ":", 1, "world!", 6 );
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, const CharType*, size_type, const CharType*, size_type)"/>
        BasicString( const CharType* string1, size_type size1, const CharType* string2, size_type size2, const CharType* string3, size_type size3 )
            : data_( Initialize( string1, size1, string2, size2, string3, size3 ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by creating an internal buffer that
        /// contains <paramref name="count"/> repetitions of <paramref name="value"/> followed by the
        /// characters copied from <paramref name="string2"/> (exactly <paramref name="size2"/> characters)
        /// and then the characters copied from <paramref name="string3"/> (exactly <paramref name="size3"/> characters).
        /// </summary>
        /// <param name="value">The character to repeat for the leading region of the new string.</param>
        /// <param name="count">Number of times <paramref name="value"/> is written at the beginning of the buffer. May be zero.</param>
        /// <param name="string2">
        /// Pointer to the second source character sequence to append after the repeated values.
        /// May be <c>nullptr</c> only when <paramref name="size2"/> is zero.
        /// </param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>. May be zero.</param>
        /// <param name="string3">
        /// Pointer to the third source character sequence to append after <paramref name="string2"/>.
        /// May be <c>nullptr</c> only when <paramref name="size3"/> is zero.
        /// </param>
        /// <param name="size3">Number of characters to copy from <paramref name="string3"/>. May be zero.</param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <see cref="Initialize(CharType,size_type,const CharType*,size_type,const CharType*,size_type)"/>
        /// helper which performs allocation according to the string class allocation granularity
        /// and writes a trailing null terminator. The resulting instance uniquely owns its internal
        /// buffer and has a reference count of one when allocation succeeds.
        /// </para>
        /// <para>
        /// Thread-safety: this constructor is not synchronized. Callers should provide external
        /// synchronization if multiple threads access the same source buffers concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Underlying allocation helpers will
        /// call platform-specific error routines (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <exception cref="ArgumentOutOfRangeException">
        /// In debug builds thrown if an internal size check fails (for example when a zero-size
        /// allocation is considered invalid by the allocator helpers).
        /// </exception>
        /// <example>
        /// <code>
        /// // Create a string that begins with five asterisks followed by "hello" and then " world"
        /// BasicString<char> s( '*', 5, "hello", 5, " world", 6 ); // produces "*****hello world"
        /// </code>
        /// </example>
        BasicString( CharType value, size_type count, const CharType* string2, size_type size2, const CharType* string3, size_type size3 )
            : data_( Initialize( value, count, string2, size2, string3, size3 ) )
        {
        }

        /// <summary>
        /// Constructs a new instance of <c>BasicString&lt;CharType&gt;</c> by copying a leading prefix,
        /// inserting a repeated character sequence, and appending a trailing suffix.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The function copies exactly <paramref name="size1"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">
        /// The number of characters to copy from <paramref name="string1"/>. May be zero.
        /// </param>
        /// <param name="value">
        /// The character value that will be repeated in the middle region.
        /// </param>
        /// <param name="count">
        /// Number of times <paramref name="value"/> is written after the copied prefix. May be zero.
        /// </param>
        /// <param name="string3">
        /// Pointer to the suffix characters to copy. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.
        /// The function copies exactly <paramref name="size3"/> characters from this pointer; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size3">
        /// Number of characters to copy from <paramref name="string3"/>. May be zero.
        /// </param>
        /// <remarks>
        /// This constructor delegates allocation and initialization to the internal
        /// <see cref="Initialize(const CharType*, size_type, CharType, size_type, const CharType*, size_type)"/> helper.
        /// The helper performs allocation according to the string class allocation granularity,
        /// writes the prefix, fills the repeated character region and copies the suffix, and ensures
        /// a trailing null terminator. The resulting instance uniquely owns its internal buffer
        /// and has reference count one when allocation succeeds.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers will propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <para>Example usage:</para>
        /// <code>
        /// // Produces "pre*****post"
        /// BasicString<char> s( "pre", 3, '*', 5, "post", 4 );
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, CharType, size_type, const CharType*, size_type)"/>
        BasicString( const CharType* string1, size_type size1, CharType value, size_type count, const CharType* string3, size_type size3 )
            : data_( Initialize( string1, size1, value, count, string3, size3 ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{CharType}"/> by copying a leading character sequence,
        /// appending a repeated character value, and then copying a trailing character sequence.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the first (prefix) character sequence to copy. May be <c>nullptr</c> only when
        /// <paramref name="size1"/> is zero. Exactly <paramref name="size1"/> characters are copied; the
        /// source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">
        /// Number of characters to copy from <paramref name="string1"/>. May be zero.
        /// </param>
        /// <param name="string2">
        /// Pointer to the trailing character sequence to copy. May be <c>nullptr</c> only when
        /// <paramref name="size2"/> is zero. Exactly <paramref name="size2"/> characters are copied; the
        /// source is not required to be null-terminated.
        /// </param>
        /// <param name="size2">
        /// Number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <param name="value">
        /// The character value that will be repeated between the two copied sequences.
        /// </param>
        /// <param name="count">
        /// Number of times <paramref name="value"/> is written after the prefix and before the suffix.
        /// May be zero. The resulting string length is <c>size1 + count + size2</c>.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the internal <see cref="Initialize(const CharType*, size_type, const CharType*, size_type, CharType, size_type)"/>
        /// helper which performs allocation according to the class allocation granularity and writes a terminating null
        /// character at the end of the internal buffer. The resulting BasicString owns its buffer and has a reference
        /// count of one when allocation succeeds.
        /// </para>
        /// <para>
        /// If the total length (<c>size1 + count + size2</c>) is zero the constructed string will be empty
        /// and no internal buffer is allocated.
        /// </para>
        /// <para>
        /// This operation may throw platform-specific exceptions if underlying allocation fails; allocation helpers
        /// propagate errors via <c>ThrowOSError</c> (for example resulting in a <c>SystemException</c>).
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// // Produces "1st2nd*****"
        /// BasicString<char> s( "pre", 3, "2nd", 3, '*', 5 );
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, const CharType*, size_type, CharType, size_type)"/>
        BasicString( const CharType* string1, size_type size1, const CharType* string2, size_type size2, CharType value, size_type count )
            : data_( Initialize( string1, size1, string2, size2, value, count ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{CharType}"/> by prepending a single character value
        /// and then concatenating two character sequences into a newly allocated internal buffer.
        /// </summary>
        /// <param name="value">
        /// The character value that will be written as the very first character of the new string.
        /// </param>
        /// <param name="string2">
        /// Pointer to the first character sequence to append after <paramref name="value"/>.
        /// May be <c>nullptr</c> only when <paramref name="size2"/> is zero. The pointer is not required to be null-terminated;
        /// exactly <paramref name="size2"/> characters are copied.
        /// </param>
        /// <param name="size2">
        /// Number of characters to copy from <paramref name="string2"/>. May be zero.
        /// </param>
        /// <param name="string3">
        /// Pointer to the second character sequence to append after <paramref name="string2"/>.
        /// May be <c>nullptr</c> only when <paramref name="size3"/> is zero. The pointer is not required to be null-terminated;
        /// exactly <paramref name="size3"/> characters are copied.
        /// </param>
        /// <param name="size3">
        /// Number of characters to copy from <paramref name="string3"/>. May be zero.
        /// </param>
        /// <remarks>
        /// <para>
        /// The constructor allocates a uniquely owned internal <c>Data</c> buffer using the internal
        /// <c>Initialize</c> helper. The resulting string contains <c>1 + size2 + size3</c> characters:
        /// the single <paramref name="value"/> followed by the characters copied from <paramref name="string2"/> and <paramref name="string3"/>.
        /// </para>
        /// <para>
        /// Allocation follows the class allocation granularity. If memory allocation fails the underlying allocator
        /// will call platform-specific error reporting (for example <c>ThrowOSError</c>) which will propagate an exception.
        /// </para>
        /// <para>
        /// Use <see cref="EnsureUnique"/> before mutating the returned string via raw pointers/iterators if other shared references
        /// to the same underlying buffer may exist.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// // Construct a BasicString<char> containing "*hello world"
        /// BasicString<char> s( '*', "hello", 5, " world", 6 );
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(CharType, size_type, const CharType*, size_type, const CharType*, size_type)"/>
        BasicString( CharType value, const CharType* string2, size_type size2, const CharType* string3, size_type size3 )
            : data_( Initialize( value, 1, string2, size2, string3, size3 ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> by copying a leading prefix,
        /// inserting a single character in the middle, and then copying a trailing suffix.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the prefix characters to copy. May be <c>nullptr</c> only when <paramref name="size1"/> is zero.
        /// The function copies exactly <paramref name="size1"/> characters; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">
        /// Number of characters to copy from <paramref name="string1"/>. May be zero.
        /// </param>
        /// <param name="value">
        /// The single character that will be inserted between the copied prefix and suffix.
        /// </param>
        /// <param name="string3">
        /// Pointer to the suffix characters to copy. May be <c>nullptr</c> only when <paramref name="size3"/> is zero.
        /// The function copies exactly <paramref name="size3"/> characters; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size3">
        /// Number of characters to copy from <paramref name="string3"/>. May be zero.
        /// </param>
        /// <remarks>
        /// <para>
        /// This is a convenience overload that is semantically equivalent to the constructor taking a
        /// repeated character count, with the count fixed to 1. It delegates to
        /// <see cref="Initialize(const CharType*, size_type, CharType, size_type, const CharType*, size_type)"/>.
        /// </para>
        /// <para>
        /// Allocation follows the string class allocation granularity and a trailing null terminator is written.
        /// Prefer using Harlinn.Common.Core editing facilities (for example <c>Insert</c>, <c>Append</c>, and <c>Replace</c>)
        /// when composing strings incrementally; these APIs preserve ownership and performance characteristics better than
        /// raw C-style routines.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers may call platform-specific error routines
        /// (for example <c>ThrowOSError</c>), which propagate an exception.
        /// </exception>
        /// <example>
        /// <code>
        /// using namespace Harlinn::Common::Core;
        /// BasicString<char> s("pre", 3, '-', "post", 4); // Produces "pre-post"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, CharType, size_type, const CharType*, size_type)"/>
        BasicString( const CharType* string1, size_type size1, CharType value, const CharType* string3, size_type size3 )
            : data_( Initialize( string1, size1, value, 1, string3, size3 ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> by copying two character sequences
        /// and then appending a single trailing character.
        /// </summary>
        /// <param name="string1">
        /// Pointer to the first (prefix) character sequence to copy. May be <c>nullptr</c> only when
        /// <paramref name="size1"/> is zero. Exactly <paramref name="size1"/> characters are copied; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size1">Number of characters to copy from <paramref name="string1"/>. May be zero.</param>
        /// <param name="string2">
        /// Pointer to the second character sequence to copy after <paramref name="string1"/>. May be <c>nullptr</c> only when
        /// <paramref name="size2"/> is zero. Exactly <paramref name="size2"/> characters are copied; the source is not required to be null-terminated.
        /// </param>
        /// <param name="size2">Number of characters to copy from <paramref name="string2"/>. May be zero.</param>
        /// <param name="value">The single character to append after the copied sequences.</param>
        /// <remarks>
        /// <para>
        /// This is a convenience overload equivalent to
        /// <see cref="BasicString(const CharType*, size_type, const CharType*, size_type, CharType, size_type)"/>
        /// with the repeat <c>count</c> fixed to 1.
        /// </para>
        /// <para>
        /// Allocation and initialization are delegated to the internal <c>Initialize</c> helper which adheres to the class
        /// allocation granularity and writes a trailing null terminator. The resulting instance uniquely owns its internal buffer.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core editing APIs (<c>Append</c>, <c>Insert</c>, <c>Replace</c>) when composing strings incrementally,
        /// and use the provided conversion helpers in this header instead of raw C/Win32 routines.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails; allocation helpers propagate platform-specific errors (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <example>
        /// <code>
        /// using namespace Harlinn::Common::Core;
        /// BasicString&lt;char&gt; s("left", 4, "right", 5, '!');
        /// // Result: "leftright!"
        /// </code>
        /// </example>
        /// <seealso cref="BasicString(const CharType*, size_type, const CharType*, size_type, CharType, size_type)"/>
        BasicString( const CharType* string1, size_type size1, const CharType* string2, size_type size2, CharType value )
            : data_( Initialize( string1, size1, string2, size2, value, 1 ) )
        {
        }


        /// <summary>
        /// Constructs a new instance of <see cref="BasicString{T}"/> by prepending a repeated character value,
        /// then copying the contents of two contiguous container-like spans.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="value">
        /// The character value to repeat at the start of the new string.
        /// </param>
        /// <param name="count">
        /// The number of times <paramref name="value"/> is written at the beginning of the buffer.
        /// </param>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied after the repeated value.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after <paramref name="span1"/>.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold
        /// <paramref name="count"/> repetitions of <paramref name="value"/>, followed by the contents of
        /// <paramref name="span1"/> and <paramref name="span2"/>. The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from a repeated prefix and two containers,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString<char> s('*', 3, a, b); // produces "***foobar"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( CharType value, size_type count, const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( value, count, span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Constructs a new instance of <see cref="BasicString{T}"/> by concatenating the contents of a contiguous container,
        /// a repeated character value, and another contiguous container.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied as the leading segment of the new string.
        /// </param>
        /// <param name="value">
        /// The character value to repeat after the contents of <paramref name="span1"/>.
        /// </param>
        /// <param name="count">
        /// The number of times <paramref name="value"/> is written after <paramref name="span1"/>.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after the repeated value segment.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold the concatenation of
        /// <paramref name="span1"/>, <paramref name="count"/> repetitions of <paramref name="value"/>, and <paramref name="span2"/>.
        /// The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from a container, a repeated character, and another container,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString&lt;char&gt; s(a, '*', 3, b); // produces "foo***bar"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( const SpanT1& span1, CharType value, size_type count, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), value, count, span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by concatenating the contents of two contiguous containers
        /// and then appending a repeated character value.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied as the leading segment of the new string.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after <paramref name="span1"/>.
        /// </param>
        /// <param name="value">
        /// The character value to repeat after the contents of <paramref name="span2"/>.
        /// </param>
        /// <param name="count">
        /// The number of times <paramref name="value"/> is written after the copied segments.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold the concatenation of
        /// <paramref name="span1"/>, <paramref name="span2"/>, and <paramref name="count"/> repetitions of <paramref name="value"/>.
        /// The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from two containers and a repeated character,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString&lt;char&gt; s(a, b, '*', 3); // produces "foobar***"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( const SpanT1& span1, const SpanT2& span2, CharType value, size_type count )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), value, count ) )
        {
        }


        /// <summary>
        /// Constructs a new instance of <see cref="BasicString{T}"/> by prepending a single character value
        /// and then copying the contents of two contiguous container-like spans.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="value">
        /// The character value to write as the very first character of the new string.
        /// </param>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied after the leading character.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after <paramref name="span1"/>.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold
        /// the single <paramref name="value"/>, followed by the contents of <paramref name="span1"/>
        /// and <paramref name="span2"/>. The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from a prepended character and two containers,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString&lt;char&gt; s('*', a, b); // produces "*foobar"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( CharType value, const SpanT1& span1, const SpanT2& span2 )
            : data_( Initialize( value, 1, span1.data( ), span1.size( ), span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by concatenating the contents of a contiguous container,
        /// a single character value, and another contiguous container.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied as the leading segment of the new string.
        /// </param>
        /// <param name="value">
        /// The character value to insert between the two containers. Only a single instance of <paramref name="value"/> is inserted.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after the inserted character.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold the concatenation of
        /// <paramref name="span1"/>, the single <paramref name="value"/>, and <paramref name="span2"/>.
        /// The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from a container, a character, and another container,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString&lt;char&gt; s(a, '*', b); // produces "foo*bar"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( const SpanT1& span1, CharType value, const SpanT2& span2 )
            : data_( Initialize( span1.data( ), span1.size( ), value, 1, span2.data( ), span2.size( ) ) )
        {
        }

        /// <summary>
        /// Initializes a new instance of <see cref="BasicString{T}"/> by concatenating the contents of two contiguous containers
        /// and then appending a single character value.
        /// </summary>
        /// <typeparam name="SpanT1">
        /// The type of the first contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <typeparam name="SpanT2">
        /// The type of the second contiguous container whose <c>value_type</c> must match <c>CharType</c>.
        /// </typeparam>
        /// <param name="span1">
        /// The first contiguous container whose elements are copied as the leading segment of the new string.
        /// </param>
        /// <param name="span2">
        /// The second contiguous container whose elements are copied after <paramref name="span1"/>.
        /// </param>
        /// <param name="value">
        /// The character value to append after the contents of <paramref name="span2"/>.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor allocates a uniquely owned internal buffer large enough to hold the concatenation of
        /// <paramref name="span1"/>, <paramref name="span2"/>, and a single instance of <paramref name="value"/>.
        /// The buffer is null-terminated.
        /// </para>
        /// <para>
        /// Use this overload to efficiently construct a string from two containers and a trailing character,
        /// such as when building formatted or composite strings in high-performance scenarios.
        /// </para>
        /// <para>
        /// Prefer Harlinn.Common.Core string facilities for memory safety and performance over raw C APIs.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if the underlying memory allocation fails. Allocation helpers propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// BasicString&lt;char&gt; s(a, b, '*'); // produces "foobar*"
        /// </code>
        /// </example>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType>&& std::is_same_v<typename SpanT2::value_type, CharType> )
        BasicString( const SpanT1& span1, const SpanT2& span2, CharType value )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), value, 1 ) )
        {
        }




        /// <summary>
        /// Constructs a new <see cref="BasicString"/> by concatenating three contiguous containers.
        /// </summary>
        /// <typeparam name="SpanT1">Type of the first contiguous container. Its <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <typeparam name="SpanT2">Type of the second contiguous container. Its <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <typeparam name="SpanT3">Type of the third contiguous container. Its <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <param name="span1">The first span whose contents will be copied as the leading segment.</param>
        /// <param name="span2">The second span whose contents will be copied after <paramref name="span1"/>.</param>
        /// <param name="span3">The third span whose contents will be copied after <paramref name="span2"/>.</param>
        /// <remarks>
        /// <para>
        /// The constructor allocates a uniquely owned internal <c>Data</c> buffer sized to hold the
        /// concatenation of the three spans (rounded according to the class allocation granularity).
        /// The contents are copied in order: <paramref name="span1"/>, then <paramref name="span2"/>, then <paramref name="span3"/>.
        /// </para>
        /// <para>
        /// After construction the resulting <see cref="BasicString"/> owns its internal buffer and has
        /// a reference count of one. Call <see cref="EnsureUnique"/> before performing in-place mutations
        /// if the buffer may be shared.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers will propagate platform-specific errors
        /// (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view a = "foo";
        /// std::string_view b = "bar";
        /// std::string_view c = "baz";
        /// BasicString<char> s( a, b, c ); // produces "foobarbaz"
        /// </code>
        /// </example>
        /// <seealso cref="Initialize(const CharType*, size_type, const CharType*, size_type, const CharType*, size_type)"/>
        template<ContiguousContainerLike SpanT1, ContiguousContainerLike SpanT2, ContiguousContainerLike SpanT3>
            requires ( std::is_same_v<typename SpanT1::value_type, CharType> && std::is_same_v<typename SpanT2::value_type, CharType> && std::is_same_v<typename SpanT3::value_type, CharType> )
        BasicString( const SpanT1& span1, const SpanT2& span2, const SpanT3& span3 )
            : data_( Initialize( span1.data( ), span1.size( ), span2.data( ), span2.size( ), span3.data( ), span3.size( ) ) )
        {
        }


        /// <summary>
        /// Constructs a <c>BasicString</c> by copying the character range identified by the iterator pair <paramref name="first"/> and <paramref name="last"/>.
        /// </summary>
        /// <param name="first">A const iterator pointing to the first character in the input range (inclusive).</param>
        /// <param name="last">A const iterator pointing one past the last character in the input range (exclusive).</param>
        /// <returns>
        /// Constructs and stores an internal <c>Data</c> buffer containing the characters in the range [<paramref name="first"/>, <paramref name="last"/>).
        /// When the range is empty the resulting string is empty (no internal buffer is allocated).
        /// </returns>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the static helper <see cref="Initialize(const CharType*, size_type)"/> which computes the character count
        /// using the iterator difference and allocates a uniquely owned internal buffer sized according to the class allocation granularity.
        /// </para>
        /// <para>
        /// If <paramref name="first"/> is greater than <paramref name="last"/>, zero characters are copied and an empty string is constructed.
        /// </para>
        /// <para>
        /// Exceptions:
        /// <list type="bullet">
        ///   <item><description><c>SystemException</c> (or platform allocation error) may be thrown by the underlying allocator if memory allocation fails.</description></item>
        /// </list>
        /// </para>
        /// </remarks>
        BasicString( const_iterator first, const_iterator last)
            : data_( Initialize( first.ptr_, first <= last ? static_cast<size_type>( last - first ) : 0 ) )
        {
        }

        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> by copying the character range [<paramref name="first"/>, <paramref name="last"/>).
        /// </summary>
        /// <param name="first">Pointer to the first character in the input range (inclusive). May be <c>nullptr</c> when the range is empty.</param>
        /// <param name="last">Pointer one past the last character in the input range (exclusive). If <c>last &lt; first</c> the range is considered empty.</param>
        /// <remarks>
        /// <para>
        /// The constructor computes the number of characters to copy as <c>first <= last ? static_cast<size_type>(last - first) : 0</c>
        /// and delegates to <see cref="Initialize(const CharType*, size_type)"/> which allocates a uniquely owned internal buffer
        /// sized according to the class allocation granularity and copies the characters (excluding any terminating null).
        /// </para>
        /// <para>
        /// When the range is empty no internal buffer is allocated and the constructed string is empty.
        /// </para>
        /// <para>
        /// Allocation failures propagate via the underlying allocator and result in platform-specific exceptions (for example the allocator
        /// calls <c>ThrowOSError</c> which will throw an exception).
        /// </para>
        /// </remarks>
        BasicString( const_pointer first, const_pointer last )
            : data_( Initialize( first, first <= last ? static_cast< size_type >( last - first ) : 0 ) )
        {
        }

        /// <summary>
        /// Constructs a <see cref="BasicString{T}"/> by copying characters from the iterator range [first, last).
        /// </summary>
        /// <typeparam name="InputIt">
        /// The input iterator type. The iterator's <c>value_type</c> must be convertible to <c>CharType</c>
        /// and the iterator must satisfy the requirements of <c>std::input_iterator</c>.
        /// </typeparam>
        /// <param name="first">Iterator to the first element in the source range (inclusive).</param>
        /// <param name="last">Iterator one past the last element in the source range (exclusive).</param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the static helper <c>Initialize(first, last)</c>, which:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>Computes the number of characters when possible (for forward iterators).</description>
        ///   </item>
        ///   <item>
        ///     <description>For single-pass input iterators accumulates elements into a temporary buffer before allocation.</description>
        ///   </item>
        ///   <item>
        ///     <description>Allocates an internal reference-counted Data buffer and copies the characters into it.</description>
        ///   </item>
        /// </list>
        /// <para>
        /// The resulting BasicString owns a uniquely allocated internal buffer with a reference count of one.
        /// Prefer passing contiguous container-like types (spans, string_views, etc.) when available for better performance.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if underlying memory allocation fails (propagated from the internal allocator called by <c>Initialize</c>).
        /// </exception>
        /// <example>
        /// <code>
        /// std::vector<CharType> v = ...;
        /// BasicString<CharType> s( v.begin(), v.end() );
        /// </code>
        /// </example>
        template<std::input_iterator InputIt>
            requires std::is_same_v<typename std::iterator_traits<InputIt>::value_type, CharType>
        BasicString( InputIt first, InputIt last )
            : data_( Initialize( first, last ) )
        {
        }

        /// <summary>
        /// Constructs a <see cref="BasicString"/> by copying characters from the specified input range.
        /// </summary>
        /// <typeparam name="R">
        /// A type satisfying <c>std::ranges::input_range</c>. The range's <c>value_type</c> must be convertible to
        /// the string character type (<c>CharType</c>).
        /// </typeparam>
        /// <param name="range">Input range whose elements will be copied into the newly allocated internal buffer.</param>
        /// <remarks>
        /// <para>
        /// The constructor delegates to the static helper <c>Initialize(first, last)</c> which copies the elements
        /// from <c>std::ranges::begin(range)</c> to <c>std::ranges::end(range)</c> into a newly allocated internal
        /// <c>Data</c> buffer. For forward ranges the element count can be determined and a single allocation is performed.
        /// For single-pass input iterators the helper accumulates elements into a temporary buffer before allocating the
        /// final internal storage sized to the exact element count.
        /// </para>
        /// <para>
        /// Allocation follows the class allocation granularity and the resulting buffer is null-terminated. Callers
        /// should be aware that existing raw pointers or iterators into other strings remain valid only if those buffers
        /// are not modified; use <c>EnsureUnique()</c> before performing in-place mutations when sharing may occur.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>)
        /// will report platform-specific errors which are forwarded as exceptions.
        /// </exception>
        template <std::ranges::input_range R>
			requires std::is_same_v<std::ranges::range_value_t<R>, CharType>
        BasicString( const R& range )
            : data_( Initialize( std::ranges::begin( range ), std::ranges::end( range ) ) )
        {
		}


        //BasicString( const BasicStringView<T>& v );

        /// <summary>
        /// Constructs a <see cref="BasicString{T}"/> containing <paramref name="count"/> repetitions 
        /// of the specified <paramref name="value"/>.
        /// </summary>
        /// <param name="count">
        /// The number of characters to write into the new string. When zero the constructed string is 
        /// empty and no internal buffer is allocated.
        /// </param>
        /// <param name="value">
        /// The character value that will be repeated <paramref name="count"/> times to initialize the string content.
        /// </param>
        /// <remarks>
        /// <para>
        /// This constructor delegates to the internal helper <c>Initialize(size_type, CharType)</c> which allocates an internal
        /// reference-counted <c>Data</c> buffer sized according to the class allocation granularity and writes a terminating null
        /// character at the end of the buffer. The resulting object owns the allocated buffer and its internal reference count is
        /// initialized to one.
        /// </para>
        /// <para>
        /// Call <see cref="EnsureUnique"/> before performing in-place mutations if other <see cref="BasicString{T}"/> instances might
        /// share the same internal data. Prefer high-level editing APIs (for example <c>Append</c>, <c>Insert</c>, <c>Replace</c>)
        /// for incremental composition to preserve ownership semantics and performance characteristics.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when the underlying memory allocation fails. Allocation helpers (for example <c>Internal::AllocateBytes</c>)
        /// will call <c>ThrowOSError</c> which results in a platform-specific <c>SystemException</c>.
        /// </exception>
        BasicString( size_type count, CharType value )
            : data_( Initialize( count, value ) )
        {
        }


        /// <summary>
        /// Constructs a new <see cref="BasicString{T}"/> as a shallow copy of <paramref name="other"/>.
        /// </summary>
        /// <param name="other">
        /// The source <see cref="BasicString{T}"/> to copy. When <paramref name="other"/> contains internal
        /// data the new instance will share the same internal <c>Data</c> buffer.
        /// </param>
        /// <remarks>
        /// This constructor performs a shallow copy: it stores the same internal <c>Data*</c> pointer as
        /// <paramref name="other"/> and increments the internal reference count via <c>Data::AddRef()</c>.
        /// No memory allocation is performed by this operation and it is safe to call in noexcept contexts.
        /// If you intend to mutate the contents after copying, call <see cref="EnsureUnique"/> first to
        /// obtain a unique buffer and avoid modifying shared storage.
        /// <para>
        /// Thread-safety: the reference count increment is performed using interlocked operations. However,
        /// callers must ensure external synchronization if multiple threads may modify the same
        /// BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="std::bad_alloc">
        /// This constructor does not allocate and therefore does not throw due to allocation. The operation is
        /// declared <c>noexcept</c>.
        /// </exception>
        /// <seealso cref="EnsureUnique"/>
        BasicString( const BasicString& other ) noexcept
            : data_( other.data_ )
        {
            if ( data_ )
            {
                data_->AddRef( );
            }
        }

        /// <summary>
        /// Move constructor.
        /// </summary>
        /// <param name="other">
        /// The source <see cref="BasicString{T}"/> to move from. Ownership of the internal buffer is transferred
        /// to the newly constructed object.
        /// </param>
        /// <remarks>
        /// This constructor performs a shallow transfer of the internal <c>Data*</c> pointer 
        /// from <paramref name="other"/> to the newly created instance. The source object's 
        /// <c>data_</c> pointer is set to <c>nullptr</c>, leaving it in a valid but empty state. 
        /// The operation is marked <c>noexcept</c> to allow efficient relocation of <see cref="BasicString{T}"/> 
        /// instances in standard containers and algorithms that depend on noexcept move
        /// constructors for strong exception-safety guarantees.
        /// <para>
        /// Note: If caller code requires the source object to retain its buffer contents after the move, call
        /// <see cref="EnsureUnique"/> prior to moving or use copy semantics instead.
        /// </para>
        /// </remarks>
        /// <seealso cref="EnsureUnique"/>
        BasicString( BasicString&& other ) noexcept
            : data_( other.data_ )
        {
            other.data_ = nullptr;
        }

        /// <summary>
        /// Finalizes this <see cref="BasicString{T}"/> instance and releases its internal storage.
        /// </summary>
        /// <remarks>
        /// <para>
        /// Decrements the reference count of the internal <c>Data</c> object and, when the last
        /// reference is released, frees the underlying memory. This destructor is safe to call
        /// in noexcept contexts and does not allocate memory. Any allocation failures would have
        /// occurred earlier during construction or editing operations; this routine only releases
        /// previously allocated resources.
        /// </para>
        /// <para>
        /// Thread-safety: the reference count decrement is performed using interlocked operations.
        /// Callers must ensure they do not access the object's memory after destruction. Creating
        /// a unique buffer for mutation is performed by higher-level helpers (for example
        /// <see cref="EnsureUnique"/>) and is unrelated to this destructor's behavior.
        /// </para>
        /// </remarks>
        /// <seealso cref="ReleaseData"/>
        ~BasicString( )
        {
            if ( data_ )
            {
                ReleaseData( data_ );
            }
        }

        /// <summary>
        /// Determines whether this string instance uniquely owns its internal data buffer.
        /// </summary>
        /// <returns>
        /// <c>true</c> when the instance has an internal <c>Data</c> object and its reference count equals 1;
        /// otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This check is performed in constant time and does not perform any synchronization. It is intended
        /// as a lightweight query to decide whether in-place mutation is safe for this instance.
        /// </para>
        /// <para>
        /// In multi-threaded scenarios other threads may change the reference count concurrently, so callers
        /// that will mutate the contents should call <see cref="EnsureUnique()"/> to obtain exclusive ownership
        /// of the internal buffer prior to performing modifications.
        /// </para>
        /// </remarks>
        [[nodiscard]] bool IsUnique( ) const noexcept
        {
            return data_ ? data_->referenceCount_ == 1 : false;
        }

        /// <summary>
        /// Creates a deep copy of this string and returns a newly allocated <see cref="BasicString"/> instance
        /// that owns an independent buffer containing the same characters.
        /// </summary>
        /// <returns>
        /// A <see cref="BasicString"/> that contains the same character sequence as this instance.
        /// If this instance is empty the returned <see cref="BasicString"/> will be empty.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned string is a unique (non-shared) copy: it is allocated via the internal
        /// allocation helpers and initialized with the exact character count of this instance.
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If this instance holds internal data the method allocates a new internal buffer and copies
        ///       the characters; the returned object owns that buffer and has reference count == 1.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       If this instance is empty the method returns an empty <see cref="BasicString"/>.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// Thread-safety: this routine does not synchronize access to this object. Callers should ensure
        /// appropriate external synchronization if other threads may mutate or release this instance
        /// concurrently.
        /// </para>
        /// <seealso cref="EnsureUnique"/>
        /// <example>
        /// <code>
        /// // Create a deep copy that can be modified without affecting the original
        /// auto copy = original.Clone();
        /// copy.Append( '!' );
        /// </code>
        /// </example>
        /// </remarks>
        [[nodiscard]] BasicString Clone( ) const
        {
            if ( data_ )
            {
                return BasicString( data_->buffer_, data_->size_ );
            }
            return {};
        }


        /// <summary>
        /// Ensures this string instance uniquely owns its internal <c>Data</c> buffer.
        /// </summary>
        /// <remarks>
        /// <para>
        /// When multiple <c>BasicString</c> instances share the same internal buffer (the internal
        /// reference count is greater than one) this method allocates a new internal buffer, copies
        /// the current contents into it and replaces the shared buffer so that this instance becomes
        /// the sole owner. If the buffer is already unique or the string is empty, the method returns
        /// without performing any allocation or copy.
        /// </para>
        /// <para>
        /// Callers that hold raw pointers, iterators or references into this string's buffer must be
        /// prepared for those references to be invalidated after this call because the internal buffer
        /// may be replaced.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. External synchronization is required if
        /// multiple threads may modify the same <c>BasicString</c> instance concurrently. Converting
        /// a shared buffer into a unique one is safe because other string instances that referenced the
        /// old buffer are not mutated.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation of the new internal buffer fails. Underlying allocation helpers
        /// (for example <c>Internal::AllocateBytes</c> used by <c>Initialize</c>) will raise a
        /// platform-specific error which is propagated as an exception.
        /// </exception>
        /// <seealso cref="Initialize(const CharType*, size_type)"/>
        /// <seealso cref="ReleaseData(Data*)"/>
        void EnsureUnique( )
        {
            if ( data_ && data_->referenceCount_ > 1 )
            {
                auto tmp = Initialize( data_->buffer_, data_->size_ );
                ReleaseData( data_ );
                data_ = tmp;
            }
        }

        /// <summary>
        /// Creates a new <see cref="BasicString"/> by copying the contents of a contiguous container.
        /// </summary>
        /// <typeparam name="ContainerT">
        /// A contiguous container type whose <c>value_type</c> is identical to this string's character type.
        /// Examples include <c>std::basic_string</c>, <c>std::basic_string_view</c>, <c>std::vector</c> (contiguous elements),
        /// and other contiguous container-like types that expose <c>data()</c> and <c>size()</c>.
        /// </typeparam>
        /// <param name="s">
        /// The source container whose elements will be copied into the new string. The container must provide
        /// contiguous storage via <c>data()</c> and the number of elements via <c>size()</c>.
        /// </param>
        /// <returns>
        /// A <see cref="BasicString"/> instance that owns a newly allocated internal buffer containing a copy
        /// of the characters from <paramref name="s"/>. If <paramref name="s"/> is empty an empty
        /// <see cref="BasicString"/> is returned.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function performs a single allocation sized to hold the exact number of elements returned by
        /// <c>s.size()</c> and copies the elements from <c>s.data()</c>. Use this overload when the container's
        /// element type already matches the string character type for optimal performance.
        /// </para>
        /// <para>
        /// For containers with a different element type (for example converting between ANSI and wide strings),
        /// prefer the conversion helpers in <c>Internal::From</c> or the conversion free functions in this header
        /// (for example <c>ToWideString</c> / <c>ToAnsiString</c>), which handle encoding and code page details.
        /// </para>
        /// </remarks>
        template<ContiguousContainerLike ContainerT>
            requires std::is_same_v<typename ContainerT::value_type, CharType>
        [[nodiscard]] static BasicString From( const ContainerT& s )
        {
            return BasicString( s.data( ), s.size( ) );
        }

        /// <summary>
        /// Creates a new <c>BasicString</c> by converting the characters stored in a contiguous container
        /// whose element type is different from the string's character type (<c>CharType</c>).
        /// This overload delegates the conversion work to <see cref="Internal::From(const CharT*, size_t, unsigned, unsigned)"/>,
        /// which performs any necessary encoding or character-type conversion and allocates a new internal buffer.
        /// </summary>
        /// <typeparam name="ContainerT">
        /// The contiguous container type holding the source characters. The container's <c>value_type</c>
        /// must not be the same as this string's <c>CharType</c> and the container must provide
        /// contiguous access via <c>data()</c> and <c>size()</c>.
        /// </typeparam>
        /// <param name="s">
        /// The source container instance to convert. When empty an empty <c>BasicString</c> is returned.
        /// </param>
        /// <returns>
        /// A <c>BasicString</c> instance that owns a newly allocated internal buffer containing the converted characters.
        /// </returns>
        /// <remarks>
        /// - The conversion may allocate memory; allocation failures are reported via platform-specific exceptions
        ///   (for example the underlying allocator calls <c>ThrowOSError</c> which will propagate a <c>SystemException</c>).
        /// - The caller must ensure <c>ContainerT</c> exposes contiguous storage and that its elements are convertible
        ///   to the expected source character type for <c>Internal::From</c>.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation or underlying conversion fails.</exception>
        /// <seealso cref="Internal::From(const char*, size_t, unsigned, unsigned)"/>
        template<ContiguousContainerLike ContainerT>
            requires (std::is_same_v<typename ContainerT::value_type, CharType> == false)
        [[nodiscard]] static BasicString From( const ContainerT& s )
        {
            return Internal::From( s.data( ), s.size( ) );
		}

        /// <summary>
        /// Creates a new <c>BasicString</c> by copying the characters from a null-terminated character sequence.
        /// </summary>
        /// <param name="s">
        /// Pointer to a null-terminated character sequence of the same character type as this string
        /// (<c>CharType</c>). The pointer may be <c>nullptr</c>; in that case the computed length is zero
        /// and an empty <c>BasicString</c> is returned. The character count is determined using <c>LengthOf</c>.
        /// </param>
        /// <returns>
        /// A <c>BasicString</c> instance that owns a newly allocated internal buffer containing a copy of the
        /// characters from <paramref name="s"/> (excluding the terminating null). If <paramref name="s"/> is
        /// <c>nullptr</c> or empty an empty <c>BasicString</c> is returned.
        /// </returns>
        /// <remarks>
        /// - This is a convenience factory that delegates to the <c>BasicString(const CharType*, size_type)</c>
        ///   constructor which in turn calls the internal initializers and allocation helpers.
        /// - Memory allocation may fail; underlying allocation helpers will report platform-specific errors
        ///   (for example by calling <c>ThrowOSError</c>), which will propagate an exception to the caller.
        /// </remarks>
        /// <seealso cref="LengthOf">LengthOf (computes the length of a null-terminated string)</seealso>
        /// <seealso cref="BasicString::Initialize">BasicString::Initialize (internal allocation helpers)</seealso>
        template<typename CharT>
            requires std::is_same_v<CharType, CharT>
        [[nodiscard]] static BasicString From( const CharT* s )
        {
            return BasicString( s, LengthOf( s ) );
        }

        /// <summary>
        /// Creates a new <see cref="BasicString"/> by converting a null-terminated character sequence
        /// whose element type differs from this string's <c>CharType</c>.
        /// </summary>
        /// <typeparam name="CharT">Source character type. Must not be identical to this string's <c>CharType</c>.</typeparam>
        /// <param name="s">
        /// Pointer to a null-terminated character sequence of type <c>CharT</c>.
        /// May be <c>nullptr</c>; when <c>nullptr</c> or the sequence is empty an empty <see cref="BasicString"/> is returned.
        /// </param>
        /// <returns>
        /// A <see cref="BasicString"/> containing the converted characters. The returned string owns a newly allocated
        /// internal buffer (reference count == 1) when the input is non-empty.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The conversion and allocation are delegated to <see cref="Internal::From(const CharT*, size_t)"/>.
        /// For ANSI/Wide conversions the internal implementation uses the platform facilities (for example
        /// MultiByteToWideChar / WideCharToMultiByte) and respects code page and flag parameters when applicable.
        /// </para>
        /// <para>
        /// Callers that require explicit control over encoding (code page or flags) should call the corresponding
        /// Internal::From overload directly.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// // Convert narrow C-string to a WideString
        /// WideString w = BasicString<wchar_t>::From( "hello" );
        /// </code>
        /// </example>
        /// <seealso cref="Internal::From(const char*, size_t, unsigned, unsigned)"/>
        template<typename CharT>
            requires (std::is_same_v<CharType, CharT> == false)
        [[nodiscard]] static BasicString From( const CharT* s )
        {
            return Internal::From( s, LengthOf( s ) );
        }

        /// <summary>
        /// Releases any internal storage held by this string and resets the instance to an empty state.
        /// </summary>
        /// <remarks>
        /// If the string currently owns an internal <c>Data</c> object, this operation decrements its
        /// reference count via <c>ReleaseData</c>. When the last reference is released the backing memory
        /// is freed. After this call the string contains no data (<c>data_ == nullptr</c>).
        /// <para>
        /// This operation is safe to call when the string is already empty. The underlying reference-count
        /// decrement is performed using interlocked operations; callers must ensure external synchronization
        /// if multiple threads may concurrently mutate the same <c>BasicString</c> instance.
        /// </para>
        /// </remarks>
        /// <returns>A reference to this <c>BasicString</c> instance, now empty.</returns>
        BasicString& operator = ( nullptr_t )
        {
            if ( data_ )
            {
                ReleaseData( data_ );
                data_ = nullptr;
            }
            return *this;
        }

        /// <summary>
        /// Copy assignment operator.
        /// </summary>
        /// <param name="other">
        /// The source <see cref="BasicString"/> to copy from. When <paramref name="other"/> contains internal data
        /// the assignment performs a shallow copy: this instance will reference the same internal <c>Data</c> buffer
        /// and the buffer's reference count is incremented.
        /// </param>
        /// <returns>
        /// A reference to this <see cref="BasicString"/> instance after assignment.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The operator first checks for self-assignment and only performs work when the source and destination
        /// differ. If this object currently owns an internal buffer it releases that buffer (decrementing the
        /// reference count and freeing memory when the last reference is released). Then the internal pointer
        /// is updated to point to the source buffer and the reference count is incremented when non-null.
        /// </para>
        /// <para>
        /// This operation implements copy semantics with shared, reference-counted storage. Call <see cref="EnsureUnique"/>
        /// before performing in-place mutations if other <see cref="BasicString"/> instances may share the same buffer.
        /// </para>
        /// <para>
        /// Thread-safety: the reference count operations use interlocked primitives, but external synchronization
        /// is required if multiple threads may concurrently modify the same <see cref="BasicString"/> object.
        /// </para>
        /// </remarks>
        BasicString& operator = ( const BasicString& other )
        {
            if ( other.data_ != data_ )
            {
                if ( data_ )
                {
                    ReleaseData( data_ );
                }
                data_ = other.data_;
                if ( data_ )
                {
                    data_->AddRef( );
                }
            }
            return *this;
        }

        /// <summary>
        /// Move assignment operator that exchanges the internal buffer pointer with <paramref name="other"/>.
        /// </summary>
        /// <param name="other">Source <see cref="BasicString"/> to move from. After the call the source remains valid.
        /// The internal <c>Data*</c> pointers are exchanged; the source is left in a valid but unspecified state
        /// unless the destination was empty prior to the call.</param>
        /// <returns>Reference to this instance after move-assignment.</returns>
        /// <remarks>
        /// This operation is <c>noexcept</c>, non-allocating, and does not modify reference counts on existing
        /// <c>Data</c> objects; it swaps the <c>data_</c> pointers. Call <see cref="EnsureUnique"/> if you require
        /// a unique buffer for subsequent in-place mutation.
        /// </remarks>
        /// <seealso cref="EnsureUnique"/>
        BasicString& operator = ( BasicString&& other ) noexcept
        {
            std::swap( other.data_, data_ );
            return *this;
        }

        /// <summary>
        /// Assigns the contents of a null-terminated character sequence to this string.
        /// </summary>
        /// <param name="string">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>. When <c>nullptr</c> or the sequence is empty the resulting
        /// string becomes empty.
        /// </param>
        /// <remarks>
        /// <para>
        /// This method delegates the actual allocation and initialization to
        /// <c>Initialize(const CharType*)</c>. If this instance already owns internal
        /// data, the method creates a new internal buffer initialized from <paramref name="string"/>,
        /// releases the currently held buffer via <c>ReleaseData</c> and replaces it with the new buffer.
        /// When the instance does not own a buffer (<c>data_ == nullptr</c>), the method simply
        /// initializes and takes ownership of the newly allocated buffer.
        /// </para>
        /// <para>
        /// The operation preserves the copy-on-write/reference-counting semantics of
        /// <c>BasicString</c>. Callers that need to mutate existing raw pointers/iterators should
        /// call <c>EnsureUnique()</c> before performing in-place modifications.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers (for example
        /// <c>Internal::AllocateBytes</c>) will propagate platform-specific errors (via
        /// <c>ThrowOSError</c> or similar) which surface as exceptions.
        /// </exception>
        /// <example>
        /// <code>
        /// BasicString<char> s;
        /// s.Assign("hello"); // s now contains "hello"
        /// s.Assign(nullptr); // s becomes empty
        /// </code>
        /// </example>
        void Assign( const CharType* string )
        {
            if ( data_ )
            {
                auto tmp = Initialize( string );
                ReleaseData( data_ );
                data_ = tmp;
            }
            else
            {
                data_ = Initialize( string );
            }
        }

        /// <summary>
        /// Assigns the characters from a null-terminated character sequence to this string.
        /// </summary>
        /// <param name="string">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>; when <c>nullptr</c> or the sequence is empty the resulting string
        /// becomes empty.
        /// </param>
        /// <remarks>
        /// <para>
        /// This lowercase overload is a convenience wrapper that forwards to <see cref="Assign(const CharType*)"/>.
        /// It preserves the reference-counted copy-on-write semantics of <c>BasicString</c>. If the
        /// underlying call requires allocation (for example when creating a new unique buffer) the
        /// allocation is performed by the internal helpers invoked by <c>Assign</c>.
        /// </para>
        /// <para>
        /// Call <see cref="EnsureUnique()"/> before performing in-place mutations through raw pointers,
        /// iterators or references if other <c>BasicString</c> instances may share the internal buffer.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers (for example
        /// <c>Internal::AllocateBytes</c>) will propagate platform-specific errors (for example via
        /// <c>ThrowOSError</c>) which surface as exceptions.
        /// </exception>
        /// <seealso cref="Assign(const CharType*)"/>
        void assign( const CharType* string )
        {
            Assign( string );
        }

        /// <summary>
        /// Assigns the characters from a null-terminated character sequence to this string.
        /// </summary>
        /// <param name="string">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>. When <c>nullptr</c> or the sequence is empty the resulting string becomes empty.
        /// </param>
        /// <returns>
        /// A reference to this <see cref="BasicString"/> instance after assignment.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This operator forwards to <see cref="Assign(const CharType*)"/> which performs the actual allocation
        /// and initialization. The operation preserves the reference-counted copy-on-write semantics of
        /// <see cref="BasicString"/>: when necessary a new internal buffer will be allocated and the previous
        /// buffer released. Call <see cref="EnsureUnique"/> before performing in-place mutations through raw
        /// pointers, iterators or references if other <see cref="BasicString"/> instances may share the internal buffer.
        /// </para>
        /// <para>
        /// For Windows-specific or encoding conversions prefer the Harlinn.Common.Core conversion helpers
        /// provided elsewhere in this header (for example <c>Internal::From</c>) when applicable.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails during the assignment performed by the helper.
        /// Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) will raise a platform-specific error
        /// which is propagated as an exception.
        /// </exception>
        BasicString& operator = ( const CharType* string )
        {
            Assign( string );
            return *this;
        }

        /// <summary>
        /// Assigns exactly <paramref name="size"/> characters from the provided character buffer to this string,
        /// replacing any previously stored contents.
        /// </summary>
        /// <param name="string">
        /// Pointer to the source character sequence. The pointer is not required to be null-terminated.
        /// When <paramref name="size"/> is zero this parameter may be <c>nullptr</c>.
        /// </param>
        /// <param name="size">
        /// The number of characters to copy from <paramref name="string"/> into this instance.
        /// When zero the resulting string becomes empty and any existing internal storage is released.
        /// </param>
        /// <remarks>
        /// <para>
        /// This routine delegates allocation and initialization to the static helper <see cref="Initialize(const CharType*, size_type)"/>,
        /// which allocates a new internal <c>Data</c> buffer sized according to the string's allocation granularity
        /// and copies exactly <paramref name="size"/> characters (no trailing terminator is copied from the source).
        /// </para>
        /// <para>
        /// Behavior summary:
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If this object currently holds internal data (i.e. <c>data_ != nullptr</c>), the method allocates a new buffer
        ///       initialized from the provided input, releases the currently held buffer via <see cref="ReleaseData"/>,
        ///       and replaces it with the newly allocated buffer. This ensures the instance obtains ownership of the new storage.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       If this object is empty (i.e. <c>data_ == nullptr</c>), the method initializes and takes ownership
        ///       of a new buffer created by <see cref="Initialize(const CharType*, size_type)"/> when <paramref name="size"/> &gt; 0.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       When <paramref name="size"/> is zero the instance becomes empty; any previously held storage is released
        ///       and <c>data_ == nullptr</c> after the call.
        ///     </description>
        ///   </item>
        /// </list>
        /// </para>
        /// <para>
        /// Threading and mutability:
        /// - The method preserves the reference-counted copy-on-write semantics of <c>BasicString</c>.
        /// - If other <c>BasicString</c> instances share the same internal buffer, those objects are not modified by this call.
        /// - Callers that hold raw pointers, iterators or references into this string's buffer should be prepared for those
        ///   references to be invalidated because the internal buffer may be replaced.
        /// - If the caller intends to perform in-place mutations while the buffer may be shared, call <see cref="EnsureUnique()"/>
        ///   before mutating to guarantee unique ownership.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation for the new internal buffer fails. Underlying allocation helpers
        /// (for example <c>Internal::AllocateBytes</c> used by <see cref="Initialize"/>) will signal platform-specific
        /// errors (for example via <c>ThrowOSError</c>), which are propagated to the caller.
        /// </exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello");
        /// s.Assign("world", 5); // s now contains "world"
        /// s.Assign(nullptr, 0); // s becomes empty
        /// </code>
        /// </example>
        void Assign( const CharType* string, size_type size )
        {
            if ( data_ )
            {
                auto tmp = Initialize( string, size );
                ReleaseData( data_ );
                data_ = tmp;
            }
            else
            {
                data_ = Initialize( string, size );
            }
        }

        /// <summary>
        /// Assigns exactly <paramref name="size"/> characters from the specified character buffer to this string,
        /// replacing any previously stored contents.
        /// </summary>
        /// <param name="string">
        /// Pointer to the source character sequence. The pointer is not required to be null-terminated.
        /// May be <c>nullptr</c> when <paramref name="size"/> is zero.
        /// </param>
        /// <param name="size">
        /// The number of characters to copy from <paramref name="string"/>. When zero the resulting string
        /// becomes empty and any existing internal storage is released.
        /// </param>
        /// <remarks>
        /// <para>
        /// This overload forwards to the public <see cref="Assign(const CharType*, size_type)"/> implementation
        /// which performs allocation and initialization using the internal helpers (for example
        /// <c>Initialize</c> and <c>Allocate</c>). If this object currently holds internal data the method
        /// will allocate a new buffer initialized from the provided input, release the previously held buffer
        /// via <c>ReleaseData</c>, and replace it with the newly allocated buffer. When this object is empty
        /// (i.e. <c>data_ == nullptr</c>), the method initializes and takes ownership of a new buffer when
        /// <paramref name="size"/> &gt; 0.
        /// </para>
        /// <para>
        /// Thread-safety: the method is not synchronized. External synchronization is required if multiple
        /// threads may concurrently mutate or access the same <c>BasicString</c> instance.
        /// </para>
        /// <para>
        /// Exceptions: underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) may
        /// signal platform-specific errors (for example via <c>ThrowOSError</c>) which are propagated as
        /// exceptions. Callers should be prepared to handle allocation failures accordingly.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// BasicString<char> s;
        /// s.assign( "hello", 5 ); // s now contains "hello"
        /// s.assign( nullptr, 0 ); // s becomes empty
        /// </code>
        /// </example>
        /// <seealso cref="Assign(const CharType*, size_type)"/>
        void assign( const CharType* string, size_type size )
        {
            Assign( string, size );
        }

        /// <summary>
        /// Assigns the characters from a contiguous container-like object to this string.
        /// </summary>
        /// <typeparam name="SpanT">
        /// The contiguous container type. The container's <c>value_type</c> must be identical to this string's
        /// character type (<c>CharType</c>). Typical examples are <c>std::basic_string_view&lt;CharType&gt;</c>,
        /// <c>std::basic_string&lt;CharType&gt;</c> and other contiguous span-like types exposing <c>data()</c> and <c>size()</c>.
        /// </typeparam>
        /// <param name="string">
        /// The source contiguous container whose elements will be copied. The contents of <c>string.data()</c> up to
        /// <c>string.size()</c> characters are copied into this BasicString. If <c>string.size()</c> is zero the resulting
        /// string becomes empty.
        /// </param>
        /// <remarks>
        /// <para>
        /// This overload delegates to <see cref="Assign(const CharType*, size_type)"/> which performs the allocation and copy.
        /// The operation has linear complexity O(n) where n is <c>string.size()</c>. If this instance currently holds
        /// internal data the previous storage is released and replaced with newly allocated storage when required.
        /// </para>
        /// <para>
        /// Memory allocation follows the class allocation granularity and may fail. Allocation failures are reported
        /// via the underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) which propagate platform-specific
        /// exceptions (for example <c>SystemException</c> or an OS error exception).
        /// </para>
        /// <para>
        /// The method preserves the class's copy-on-write/reference-counting semantics: if the string is shared with other
        /// instances the call results in a uniquely owned buffer containing the copied contents for this instance.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation for the new internal buffer fails.
        /// </exception>
        /// <example>
        /// <code>
        /// std::string_view sv = "hello";
        /// BasicString<char> s;
        /// s.Assign( sv ); // s now contains "hello"
        /// </code>
        /// </example>
        /// <seealso cref="Assign(const CharType*, size_type)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        void Assign( const SpanT& string )
        {
            Assign( string.data( ), string.size( ) );
        }

        /// <summary>
        /// Assigns the characters from a contiguous container-like object to this string.
        /// </summary>
        /// <typeparam name="SpanT">
        /// The contiguous container type. The container's <c>value_type</c> must be identical to this string's
        /// character type (<c>CharType</c>). The container must provide contiguous storage via <c>data()</c> and
        /// the number of elements via <c>size()</c>.
        /// </typeparam>
        /// <param name="string">The source contiguous container whose elements will be copied. When empty the resulting string becomes empty.</param>
        /// <remarks>
        /// <para>
        /// This overload delegates to <see cref="Assign(const CharType*, size_type)"/>, which performs allocation and copy
        /// using the internal allocation granularity of <c>BasicString</c>. The operation results in a newly allocated
        /// internal buffer that owns the copied characters for this instance.
        /// </para>
        /// <para>
        /// For conversions between different character types prefer the conversion helpers such as
        /// <c>Internal::From</c> or the <c>BasicString::From</c> overloads which handle encoding and code-page details.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails. Allocation helpers (for example <c>Internal::AllocateBytes</c>)
        /// will report platform-specific errors which are propagated as exceptions.
        /// </exception>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        void assign( const SpanT& string )
        {
            Assign( string.data( ), string.size( ) );
        }


        /// <summary>
        /// Assign content from a contiguous container-like object to this BasicString.
        /// </summary>
        /// <typeparam name="SpanT">
        /// The contiguous container type. The container's <c>value_type</c> must be identical to this string's
        /// <c>CharType</c> (enforced by the <c>requires</c> clause).
        /// </typeparam>
        /// <param name="string">
        /// Source container whose elements will be copied into this BasicString. The container must provide
        /// contiguous storage via <c>data()</c> and the number of elements via <c>size()</c>.
        /// When <c>string.size() == 0</c> the resulting BasicString becomes empty.
        /// </param>
        /// <returns>
        /// A reference to this BasicString instance after assignment.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The operation delegates to <see cref="Assign(const CharType*, size_type)"/> which performs the
        /// allocation and copy according to the string class allocation granularity. Existing internal storage
        /// (if any) is released and replaced with newly allocated storage when required.
        /// </para>
        /// <para>
        /// This function preserves the reference-counted copy-on-write semantics of <c>BasicString</c>. If the
        /// caller requires in-place mutation afterward and the buffer may be shared, call <c>EnsureUnique()</c>
        /// before mutating to guarantee unique ownership.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation for the new internal buffer fails. Underlying allocation helpers
        /// will propagate platform-specific errors.
        /// </exception>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<typename SpanT::value_type, CharType>
        BasicString& operator = ( const SpanT& string )
        {
            Assign( string.data(), string.size() );
            return *this;
        }


        /// <summary>
        /// Returns a pointer to a null-terminated character array with data equivalent to those stored in the string.
        /// </summary>
        /// <returns>
        /// A pointer to a null-terminated character buffer containing the characters of the string.
        /// If the string contains data this pointer references the internal buffer owned by the string instance.
        /// If the string is empty the returned pointer is a pointer to a static empty literal:
        /// - For <c>char</c> specializations this is "" (an empty narrow literal).
        /// - For <c>wchar_t</c> specializations this is L"" (an empty wide literal).
        /// The pointer remains valid as long as the BasicString instance is not modified or destroyed.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This function provides a convenient, read-only view of the string contents suitable for APIs that
        /// expect a null-terminated character sequence. It is marked <c>constexpr</c> and <c>noexcept</c>.
        /// </para>
        /// <para>
        /// Lifetime and thread-safety:
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       The returned pointer is valid only while the BasicString instance remains alive and its internal
        ///       buffer is not replaced or otherwise modified. Any non-const operation (for example Append, Replace,
        ///       EnsureUnique when the buffer is shared, etc.) may invalidate the pointer.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       The class employs reference-counted copy-on-write semantics. If the buffer is shared among multiple
        ///       BasicString instances call <see cref="EnsureUnique"/> on the mutating instance before obtaining a
        ///       writable pointer to avoid modifying shared storage.
        ///     </description>
        ///   </item>
        /// </list>
        /// </para>
        /// <para>
        /// Use higher-level conversion helpers in Harlinn.Common.Core (for example <c>ToWideString</c> / <c>ToAnsiString</c>)
        /// when interoperating with different encodings or Windows API routines that require explicit code-page handling.
        /// </para>
        /// </remarks>
        /// <seealso cref="data()"/>
        /// <seealso cref="EnsureUnique()"/>
        /// <example>
        /// <code>
        /// // Read-only access for printing
        /// const CharType* s = str.c_str();
        /// puts( s ); // or _putws(s) for wide strings
        /// </code>
        /// </example>
        [[nodiscard]] constexpr const CharType* c_str( ) const noexcept
        {
            if constexpr ( std::is_same_v<CharType, char> )
            {
                return data_ ? data_->buffer_ : "";
            }
            else
            {
                return data_ ? data_->buffer_ : L"";
            }
        }

        /// <summary>
        /// Returns a pointer to the internal character buffer for read-only access.
        /// </summary>
        /// <returns>
        /// A pointer to the internal null-terminated character buffer if this instance owns data;
        /// otherwise <c>nullptr</c> when the string is empty.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned pointer references the internal storage owned by this <c>BasicString</c> instance.
        /// The pointer is valid while the instance is alive and while no non-const operation that may
        /// replace or mutate the internal buffer is performed on this instance (for example: <see cref="EnsureUnique"/>,
        /// editing operations such as <c>Append</c>, <c>Insert</c>, <c>Replace</c>, or destruction).
        /// </para>
        /// <para>
        /// Note the difference between <see cref="data()"/> and <see cref="c_str()"/>:
        /// <c>c_str()</c> returns a pointer to an empty literal ("" or L"") for empty strings,
        /// whereas <c>data()</c> returns <c>nullptr</c> when the string is empty. Callers that require
        /// a non-null, always-terminated buffer for empty strings should use <see cref="c_str()"/>.
        /// </para>
        /// <para>
        /// The method is <c>constexpr</c>, <c>noexcept</c> and marked <c>[[nodiscard]]</c> to encourage
        /// callers to check the returned pointer. It does not perform allocation or synchronization;
        /// external synchronization is required when the same <c>BasicString</c> instance may be
        /// concurrently modified by multiple threads.
        /// </para>
        /// </remarks>
        /// <seealso cref="c_str()"/>
        [[nodiscard]] constexpr const CharType* data( ) const noexcept
        {
            return data_ ? data_->buffer_ : nullptr;
        }

        /// <summary>
        /// Gets a pointer to the internal character buffer or <c>nullptr</c> when the string is empty.
        /// </summary>
        /// <returns>
        /// A pointer to the internal null-terminated buffer owned by this <c>BasicString</c> instance,
        /// or <c>nullptr</c> if the string contains no data.
        /// </returns>
        /// <remarks>
        ///   <para>
        ///     The returned pointer references the internal storage used by this string object and is valid
        ///     only while the owning <c>BasicString</c> instance remains alive and its internal buffer is not
        ///     replaced or otherwise modified by non-const operations (for example: <c>EnsureUnique()</c>,
        ///     editing operations such as <c>Append</c>, <c>Insert</c>, <c>Replace</c>, or destruction).
        ///   </para>
        ///   <para>
        ///     This accessor does not force unique ownership. If the caller requires a mutable pointer into the
        ///     buffer to perform modifications it must call <c>EnsureUnique()</c> (or use the non-const
        ///     <c>data()</c> overload) before mutating; failing to do so may modify a buffer that is shared
        ///     with other <c>BasicString</c> instances.
        ///   </para>
        ///   <para>
        ///     Behavioural difference vs. <see cref="c_str()"/>:
        ///     <list type="bullet">
        ///       <item>
        ///         <description>
        ///           <c>c_str()</c> returns a pointer to an empty literal ("" or L"") for empty strings.
        ///         </description>
        ///       </item>
        ///       <item>
        ///         <description>
        ///           <c>cdata()</c> returns <c>nullptr</c> when the string is empty.
        ///         </description>
        ///       </item>
        ///     </list>
        ///   </para>
        ///   <para>
        ///     Thread-safety: this const accessor is safe to call concurrently with other const operations.
        ///     If other threads mutate the same instance, callers must synchronize externally.
        ///   </para>
        /// </remarks>
        /// <seealso cref="data()"/>
        /// <seealso cref="c_str()"/>
        [[nodiscard]] constexpr const CharType* cdata( ) const noexcept
        {
            return data_ ? data_->buffer_ : nullptr;
        }

        /// <summary>
        /// Returns a pointer to the internal character buffer for mutable access.
        /// </summary>
        /// <returns>
        /// A pointer to the internal null-terminated character buffer if this instance owns data;
        /// otherwise <c>nullptr</c> when the string is empty.
        /// The pointer refers to memory owned by this BasicString instance and must not be freed by the caller.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This non-const accessor ensures unique ownership by calling <see cref="EnsureUnique()"/> when the
        /// internal buffer is shared. As a result the call may allocate and replace the internal buffer,
        /// which invalidates any existing pointers, references or iterators referring to the previous buffer.
        /// </para>
        /// <para>
        /// Callers that hold raw pointers/iterators into the string should be prepared for those references
        /// to become invalid after this call. Use this accessor only when mutation of the buffer is required.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Allocation performed by `EnsureUnique()` or underlying allocation helpers may fail and propagate
        /// platform-specific exceptions (for example via <c>ThrowOSError</c>).
        /// </exception>
        /// <seealso cref="EnsureUnique"/>
        /// <seealso cref="c_str()"/>
        [[nodiscard]] constexpr CharType* data( )
        {
            if ( data_ )
            {
                EnsureUnique( );
				return data_->buffer_;
			}
            return nullptr;
        }

        /// <summary>
        /// Converts this string instance to an object of type <typeparamref name="T"/>.
        /// </summary>
        /// <typeparam name="T">
        /// The destination container type. Must satisfy the following compile-time requirements:
        /// <list type="bullet">
        ///   <item><description>
        ///     <c>T::value_type</c> must be identical to this string's <c>value_type</c>.
        ///   </description></item>
        ///   <item><description>
        ///     <c>T</c> must be constructible from a pointer/length pair: <c>T(const value_type*, size_t)</c>.
        ///   </description></item>
        ///   <item><description>
        ///     <c>T</c> must be default-constructible.
        ///   </description></item>
        /// </list>
        /// </typeparam>
        /// <returns>
        /// An instance of <c>T</c> containing a copy of the characters stored in this string.
        /// If this string is empty, a default-constructed <c>T</c> is returned.
        /// </returns>
        /// <remarks>
        /// The conversion constructs <c>T</c> with the internal buffer pointer and the current size.
        /// No encoding or character set conversion is performed by this helper; it performs a direct copy
        /// of the stored characters into the target type using the constructor <c>T(const value_type*, size_t)</c>.
        /// </remarks>
        /// <exception cref="std::bad_alloc">
        /// May be thrown by the constructor of <c>T</c> if memory allocation fails during construction.
        /// </exception>
        /// <example>
        /// <para>Usage example:</para>
        /// <code>
        /// BasicString<char> s( "hello" );
        /// std::string out = s.To<std::string>();
        /// </code>
        /// </example>
        /// <seealso cref="data()"/>
        /// <seealso cref="size()"/>
        template<typename T>
            requires std::is_same_v<typename T::value_type, value_type> && std::is_constructible_v<T,const value_type*,size_t> && std::is_constructible_v<T>
        T To( ) const
        {
            if ( data_ && data_->size_ )
            {
                return T( data_->buffer_, data_->size_ );
            }
            else
            {
                return T();
            }
        }

        /// <summary>
        /// Computes a 64-bit hash of the string contents using the XXH3 algorithm.
        /// </summary>
        /// <returns>
        /// A 64-bit hash value derived from the raw underlying character buffer.
        /// When the string is empty (no internal data), this method returns <c>0</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This function uses the high-performance non-cryptographic hashing function
        /// <c>XXH3_64bits</c> to produce a 64-bit fingerprint of the string contents.
        /// The hash covers the active character data only: it hashes <c>data_->buffer_</c>
        /// for <c>data_->size_ * sizeof(CharType)</c> bytes.
        /// </para>
        /// <para>
        /// The method is declared <c>noexcept</c> and is safe to call in noexcept contexts.
        /// It does not allocate memory. For empty strings (when <c>data_ == nullptr</c>),
        /// a canonical value of <c>0</c> is returned which is useful for container defaults.
        /// </para>
        /// <para>
        /// Note: <c>XXH3_64bits</c> is a non-cryptographic hash optimized for speed and low collision
        /// rates for general-purpose hashing (for example, hash tables). It should not be used
        /// for security-sensitive applications; use a cryptographic hash where appropriate.
        /// </para>
        /// <para>
        /// Thread-safety: calling this method is thread-safe with respect to other const operations
        /// on the same BasicString instance. If other threads mutate the string concurrently, callers
        /// must provide synchronization.
        /// </para>
        /// </remarks>
        /// <seealso cref="XXH3_64bits">XXH3 hashing function used to compute the hash</seealso>
        [[nodiscard]] size_t Hash( ) const noexcept
        {
            if ( data_ )
            {
                return XXH3_64bits( data_->buffer_, data_->size_ * sizeof( CharType ) );
            }
            else
            {
                return 0;
            }
        }

        /// <summary>
        /// Returns an iterator referring to the first character of the string.
        /// </summary>
        /// <returns>
        /// An iterator that points to the first character in the string's internal buffer.
        /// If the string is empty the returned iterator will contain a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned iterator references the internal storage owned by this <c>BasicString</c> instance.
        /// The pointer and iterator remain valid as long as this instance is not modified or destroyed.
        /// Any non-const operation (for example <c>Append</c>, <c>Insert</c>, <c>Replace</c>, <c>EnsureUnique</c>)
        /// may reallocate or replace the internal buffer and thus invalidate existing iterators and raw pointers.
        /// </para>
        /// <para>
        /// When the internal buffer is shared (reference count &gt; 1) and the caller intends to mutate characters
        /// through the returned iterator, call <c>EnsureUnique()</c> before performing mutations to obtain unique ownership.
        /// Failing to do so may modify a buffer shared by other <c>BasicString</c> instances.
        /// </para>
        /// </remarks>
        /// <seealso cref="data()"/>
        /// <seealso cref="c_str()"/>
        /// <seealso cref="EnsureUnique()"/>
        /// <seealso cref="end()"/>
        [[nodiscard]] constexpr iterator begin( ) noexcept
        {
            return iterator(data_ ? data_->buffer_ : nullptr);
        }

        /// <summary>
        /// Returns an iterator to one-past-the-last character in the string.
        /// </summary>
        /// <returns>
        /// An <c>iterator</c> that points to the position immediately following the last character of the string.
        /// If the string contains data the iterator points into the internal buffer at index <c>data_->size_</c>.
        /// If the string is empty the returned iterator contains a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned iterator references the internal storage owned by this <c>BasicString</c> instance.
        /// It remains valid only while the instance is alive and no non-const operation that may replace or
        /// mutate the internal buffer (for example <see cref="EnsureUnique"/>, editing operations such as
        /// <c>Append</c>, <c>Insert</c>, <c>Replace</c>, or destruction) is performed on this instance.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. External synchronization is required if multiple
        /// threads may concurrently access or modify the same <c>BasicString</c> instance. When the internal
        /// buffer is shared (reference count &gt; 1) and the caller intends to mutate characters through the
        /// returned iterator, call <c>EnsureUnique()</c> first to obtain unique ownership and avoid modifying
        /// shared storage.
        /// </para>
        /// </remarks>
        /// <seealso cref="begin"/>
        [[nodiscard]] constexpr iterator end( ) noexcept
        {
            return iterator(data_ ? &data_->buffer_[data_->size_] : nullptr);
        }

        /// <summary>
        /// Returns a const iterator referring to the first character of the string.
        /// </summary>
        /// <returns>
        /// A const iterator that points to the first character in the string's internal buffer.
        /// If the string is empty the returned const iterator will contain a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned const iterator provides read-only access to the string contents and does not
        /// cause the string to obtain unique ownership of its internal buffer. It is safe to hold and
        /// use concurrently with other const operations. However, if another thread or caller performs
        /// a modifying operation that replaces the internal buffer, the iterator will be invalidated.
        /// </para>
        /// <para>
        /// For callers that need to obtain a mutable pointer/iterator for modification, use the non-const
        /// <c>data()</c> accessor (which will call <c>EnsureUnique()</c> when necessary) or explicitly call
        /// <c>EnsureUnique()</c> prior to obtaining a mutable iterator.
        /// </para>
        /// </remarks>
        /// <seealso cref="cbegin()"/>
        /// <seealso cref="data()"/>
        /// <seealso cref="c_str()"/>
        /// <seealso cref="EnsureUnique()"/>
        [[nodiscard]] constexpr const_iterator begin( ) const noexcept
        {
            return const_iterator(data_ ? data_->buffer_ : nullptr);
        }

        /// <summary>
        /// Returns a const iterator referring to one-past-the-last character of the string.
        /// </summary>
        /// <returns>
        /// A <see cref="const_iterator"/> that points to the position immediately following the last character
        /// of the string. If the string contains data the iterator points into the internal buffer at
        /// <c>data_->size_</c>. If the string is empty the returned iterator contains a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned iterator provides a read-only view into the internal storage owned by this
        /// <see cref="BasicString{T}"/> instance. The pointer and iterator remain valid only while the
        /// instance is alive and no non-const operation that may replace or mutate the internal buffer
        /// (for example <see cref="EnsureUnique"/>, editing operations such as <c>Append</c>, <c>Insert</c>,
        /// <c>Replace</c>, or destruction) is performed on this instance.
        /// </para>
        /// <para>
        /// This method is declared <c>constexpr</c> and <c>noexcept</c>, performs no heap allocation and is
        /// a constant-time operation. It is safe to call from const contexts. In multi-threaded programs,
        /// external synchronization is required if other threads may mutate the same <see cref="BasicString{T}"/>
        /// concurrently; mutations may invalidate the returned iterator.
        /// </para>
        /// </remarks>
        [[nodiscard]] constexpr const_iterator end( ) const noexcept
        {
            return const_iterator(data_ ? &data_->buffer_[data_->size_] : nullptr);
        }

        /// <summary>
        /// Returns a const iterator referring to the first character of the string.
        /// </summary>
        /// <returns>
        /// A <see cref="const_iterator"/> that points to the first character in the string's
        /// internal buffer. If the string is empty the returned const iterator will contain
        /// a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned iterator provides read-only access to the string contents and does not
        /// cause the string to obtain unique ownership of its internal buffer. It is safe to
        /// hold and use concurrently with other const operations. However, if another thread
        /// or caller performs a modifying operation that replaces the internal buffer, the
        /// iterator will be invalidated.
        /// </para>
        /// </remarks>
        [[nodiscard]] constexpr const_iterator cbegin( ) const noexcept
        {
            return begin();
        }

        /// <summary>
        /// Returns a const iterator referring to one-past-the-last character of the string.
        /// </summary>
        /// <returns>
        /// A <see cref="const_iterator"/> that points to the position immediately following
        /// the last character of the string. If the string is empty the returned const iterator
        /// will contain a <c>nullptr</c> pointer.
        /// </returns>
        /// <remarks>
        /// See <see cref="cbegin"/> for lifetime and invalidation considerations. The returned
        /// iterator is suitable for use in range-based algorithms and comparisons against
        /// <see cref="cbegin()"/>.
        /// </remarks>
        [[nodiscard]] constexpr const_iterator cend( ) const noexcept
        {
            return end( );
        }

        /// <summary>
        /// Returns a reverse iterator referring to the last character of the string.
        /// </summary>
        /// <returns>
        /// A <see cref="reverse_iterator"/> that points to the last character in the string's
        /// internal buffer. If the string is empty the returned reverse iterator will be
        /// equivalent to <c>rend()</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned reverse iterator references the internal storage owned by this instance.
        /// Any non-const operation (for example <c>Append</c>, <c>Insert</c>, <c>Replace</c>,
        /// <c>EnsureUnique</c>, or destruction) may reallocate or replace the internal buffer and
        /// thus invalidate the iterator.
        /// </para>
        /// <para>
        /// When the internal buffer is shared (reference count &gt; 1) and the caller intends to
        /// mutate characters through the returned iterator, call <see cref="EnsureUnique()"/>
        /// before performing mutations to obtain unique ownership.
        /// </para>
        /// </remarks>
        [[nodiscard]] constexpr reverse_iterator rbegin( ) noexcept
        {
            return reverse_iterator( end( ) );
        }

        /// <summary>
        /// Returns a reverse iterator referring to one-past-the-first character in reverse order.
        /// </summary>
        /// <returns>
        /// A <see cref="reverse_iterator"/> that points to the element preceding the first
        /// character of the string in reverse iteration. For an empty string the returned
        /// iterator equals <c>rbegin()</c> and is equivalent to <c>reverse_iterator(nullptr)</c>.
        /// </returns>
        /// <remarks>
        /// See <see cref="rbegin"/> for lifetime and invalidation details. Use this iterator to
        /// iterate from the beginning of the string towards the end in reverse order.
        /// </remarks>
        [[nodiscard]] constexpr reverse_iterator rend( ) noexcept
        {
            return reverse_iterator( begin( ) );
        }

        /// <summary>
        /// Returns a const reverse iterator referring to the last character of the string.
        /// </summary>
        /// <returns>
        /// A <see cref="const_reverse_iterator"/> that points to the last character in the string's
        /// internal buffer. If the string is empty the returned reverse iterator will be
        /// equivalent to <c>crend()</c>.
        /// </returns>
        /// <remarks>
        /// The const reverse iterator provides read-only reverse traversal and does not force
        /// unique ownership. It remains valid only while the instance is not modified or destroyed.
        /// </remarks>
        [[nodiscard]] constexpr const_reverse_iterator rbegin( ) const noexcept
        {
            return const_reverse_iterator( end( ) );
        }

        /// <summary>
        /// Returns a const reverse iterator referring to one-past-the-first character in reverse order.
        /// </summary>
        /// <returns>
        /// A <see cref="const_reverse_iterator"/> that points to the position one-past-the-last
        /// in reverse traversal (i.e. before the first character). If the string is empty the returned
        /// iterator will be equivalent to <c>rbegin()</c>.
        /// </returns>
        /// <remarks>
        /// Use this iterator to terminate reverse-iteration loops. The same lifetime and invalidation
        /// rules as for other const iterators apply.
        /// </remarks>
        [[nodiscard]] constexpr const_reverse_iterator rend( ) const noexcept
        {
            return const_reverse_iterator( begin( ) );
        }

        /// <summary>
        /// Returns a const reverse iterator to the first element of the reversed sequence.
        /// </summary>
        /// <remarks>
        /// <para>
        /// This method returns a <see cref="const_reverse_iterator"/> that refers to the last element
        /// of the string (i.e. the element that will be visited first when iterating in reverse).
        /// For an empty string the returned iterator will compare equal to <see cref="crend()"/>.
        /// </para>
        /// <para>
        /// The returned iterator is a read-only view into the internal buffer and does not force
        /// unique ownership. Any non-const operation on the string that replaces or mutates the
        /// underlying buffer (for example <c>EnsureUnique()</c>, editing operations, or destruction)
        /// may invalidate the iterator.
        /// </para>
        /// </remarks>
        /// <returns>
        /// A <see cref="const_reverse_iterator"/> pointing to the beginning of the reversed sequence.
        /// </returns>
        /// <seealso cref="rbegin()"/>
        [[nodiscard]] constexpr const_reverse_iterator crbegin( ) const noexcept
        {
            return rbegin( );
        }

        /// <summary>
        /// Returns a const reverse iterator to one-past-the-last element of the reversed sequence.
        /// </summary>
        /// <remarks>
        /// <para>
        /// This method returns a <see cref="const_reverse_iterator"/> that denotes the end of reverse
        /// iteration. When used together with <see cref="crbegin()"/> it enables read-only reverse traversal
        /// of the string contents.
        /// </para>
        /// <para>
        /// As with other const iterators, the returned iterator is valid only while the string object
        /// remains unchanged. Non-const operations that reallocate or replace the internal buffer will
        /// invalidate the iterator.
        /// </para>
        /// </remarks>
        /// <returns>
        /// A <see cref="const_reverse_iterator"/> pointing one-past-the-last element in reverse order.
        /// </returns>
        /// <seealso cref="rend()"/>
        [[nodiscard]] constexpr const_reverse_iterator crend( ) const noexcept
        {
            return rend( );
        }


        /// <summary>
        /// Returns the first character of the string by value.
        /// </summary>
        /// <returns>
        /// The first character stored in the string.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Precondition: the string must be non-empty. Calling this function on an empty string
        /// results in undefined behavior (the implementation dereferences the begin iterator).
        /// The returned value is a copy of the stored character and therefore remains valid
        /// independent of subsequent mutations to this string.
        /// </para>
        /// <para>
        /// This accessor is a const operation and does not force unique ownership of the internal buffer.
        /// Use the non-const overload to obtain a mutable reference.
        /// </para>
        /// </remarks>
        [[nodiscard]] const CharType front( ) const noexcept
        {
            return *begin( );
        }
        
        /// <summary>
        /// Returns a reference to the first character of the string for modification.
        /// </summary>
        /// <returns>
        /// A mutable reference to the first character in the internal buffer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Precondition: the string must be non-empty. Calling this function on an empty string
        /// results in undefined behavior because it dereferences the begin iterator.
        /// </para>
        /// <para>
        /// This non-const accessor enforces copy-on-write semantics: it calls <c>EnsureUnique()</c>
        /// before returning a reference. If the internal buffer is currently shared with other
        /// BasicString instances a new unique buffer will be allocated and the contents copied.
        /// As a result, existing raw pointers, iterators or references into the previous buffer
        /// may be invalidated after this call.
        /// </para>
        /// <exception cref="SystemException">
        /// Thrown when allocation of a new internal buffer fails during the call to <c>EnsureUnique()</c>.
        /// Underlying allocation helpers invoke platform-specific error reporting which is forwarded
        /// as an exception.
        /// </exception>
        /// </remarks>
        [[nodiscard]] CharType& front( )
        {
			EnsureUnique( );
            return *begin( );
        }

        /// <summary>
        /// Returns the last character of the string by value.
        /// </summary>
        /// <returns>
        /// The last character stored in the string.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Precondition: the string must be non-empty. Calling this function on an empty string
        /// results in undefined behavior (the implementation dereferences <c>end() - 1</c>).
        /// The returned value is a copy and remains valid regardless of subsequent modifications.
        /// </para>
        /// <para>
        /// This accessor is const and does not force unique ownership of the internal buffer.
        /// Use the non-const overload to obtain a mutable reference to the last character.
        /// </para>
        /// </remarks>
        [[nodiscard]] CharType back( ) const noexcept
        {
            return *( end( ) - 1 );
        }

        /// <summary>
        /// Returns a reference to the last character of the string for modification.
        /// </summary>
        /// <returns>
        /// A mutable reference to the last character in the internal buffer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Precondition: the string must be non-empty. Calling this function on an empty string
        /// results in undefined behavior because it dereferences <c>end() - 1</c>.
        /// </para>
        /// <para>
        /// This non-const accessor enforces copy-on-write semantics by calling <c>EnsureUnique()</c>
        /// prior to returning a reference. If the buffer is shared a new buffer is allocated and
        /// the contents are copied, which can invalidate existing pointers, iterators or references
        /// into the previous buffer.
        /// </para>
        /// <exception cref="SystemException">
        /// Thrown when allocation of a new internal buffer fails during the call to <c>EnsureUnique()</c>.
        /// Underlying allocation helpers will report platform-specific errors which are forwarded as exceptions.
        /// </exception>
        /// </remarks>
        [[nodiscard]] CharType& back( )
        {   
            EnsureUnique( );
            return *( end( ) - 1 );
        }


        /// <summary>
        /// Gets the theoretical maximum number of characters that this string type can address.
        /// </summary>
        /// <returns>
        /// The maximum number of characters that can be stored after accounting for
        /// the buffer header, terminator and allocation rounding.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The returned value is a compile-time calculable upper bound expressed in characters.
        /// The formula used is:
        /// <code>
        /// ( MaxInt64 - (AllocationGranularity - 1) - NonTextBufferByteCount ) / sizeof(CharType)
        /// </code>
        /// where <c>NonTextBufferByteCount</c> includes the internal header and terminator.
        /// </para>
        /// <para>
        /// This value represents a theoretical limit. Practical limits will be lower due to
        /// available memory, allocation granularity and other runtime constraints. Callers
        /// should validate requested sizes against available resources and the string's
        /// allocation policies before performing large allocations.
        /// </para>
        /// <para>
        /// The method is declared <c>constexpr</c> and <c>noexcept</c>, and performs no runtime allocation.
        /// </para>
        /// </remarks>
        [[nodiscard]] constexpr size_type max_size( ) const noexcept
        {
            return MaximumLength;
        }


        /// <summary>
        /// Gets the number of characters stored in the string.
        /// </summary>
        /// <returns>
        /// The number of characters contained in the string. If the string has no internal data the result is zero.
        /// </returns>
        [[nodiscard]] size_type size( ) const noexcept
        {
            return data_ ? data_->size_ : 0;
        }

        /// <summary>
        /// Gets the current capacity of the internal storage expressed in bytes according to the internal allocation policy.
        /// </summary>
        /// <returns>
        /// The number of bytes allocated for the internal buffer (including header/metadata) when the string owns data;
        /// otherwise zero for an empty string. This value reflects the rounded allocation size used by the string's allocator
        /// and is not the number of characters that can necessarily be stored without reallocation (see remarks).
        /// </returns>
        /// <remarks>
        /// The returned value is computed by the internal helper <c>AllocationByteCount</c> using the active logical character count.
        /// Use <see cref="max_size"/> to determine theoretical limits and use editing helpers to ensure sufficient capacity
        /// before performing large in-place modifications.
        /// </remarks>
        [[nodiscard]] size_type capacity( ) const noexcept
        {
            return data_ ? AllocationByteCount( data_->size_ ) : 0;
        }

        /// <summary>
        /// Placeholder for reserving capacity.
        /// </summary>
        /// <param name="">Ignored parameter</param>
        /// <remarks>
        /// This method is intentionally implemented as a no-op in this class. Capacity management is handled
        /// internally by the reference-counted buffer logic and allocation granularity. Callers should use
        /// editing APIs that allocate as required (for example Append/Insert/Replace) or call editing helpers that
        /// expressly allocate a buffer of a desired size. This stub preserves API compatibility with
        /// contiguous container-like interfaces.
        /// </remarks>
        constexpr void reserve( size_type ) const noexcept
        { }


        /// <summary>
        /// Gets the number of characters stored in the string.
        /// </summary>
        /// <returns>
        /// Equivalent to <see cref="size"/>; the number of characters contained in the string.
        /// </returns>
        [[nodiscard]] size_type length( ) const noexcept
        {
            return size( );
        }
        /// <summary>
        /// Gets the number of characters stored in the string.
        /// </summary>
        /// <returns>
        /// Equivalent to <see cref="size"/>; provided as a Pascal-cased alternative for API compatibility.
        /// </returns>
        [[nodiscard]] size_type Length( ) const noexcept
        {
            return size( );
        }

        /// <summary>
		/// Sets the logical length of the string. Use this function to ensure that the non-const version of <see cref="data()"/>
		/// returns a buffer of a specific logical length that can be mutated.
        /// </summary>
        /// <param name="newLength">The new number of characters the string should contain. When zero the string becomes empty and any internal storage is released.</param>
        /// <remarks>
        /// <para>
        /// This method adjusts the internal storage and logical size of the string while preserving
        /// existing content where possible. The operation follows these rules:
        /// </para>
        /// <list type="number">
        ///   <item>
        ///     <description>
        ///     If the string currently has no internal data and <paramref name="newLength"/> &gt; 0 a new
        ///     internal buffer is allocated sized to hold <paramref name="newLength"/> characters.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///     If the internal buffer is shared (reference count &gt; 1) a new uniquely owned buffer
        ///     is allocated and the first min(newLength, oldSize) characters are copied into it. The
        ///     previous shared buffer has its reference count decremented.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///     When the buffer is uniquely owned the method will attempt an in-place resize when the
        ///     rounded allocation (computed via <see cref="AllocationByteCountForLengthNotZero"/>) does not change.
        ///     Otherwise a new buffer is allocated and content copied as above.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///     If <paramref name="newLength"/> is zero any existing internal storage is released and the string
        ///     becomes empty (<c>data_ == nullptr</c>).
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// The copy preserves at most the first min(newLength, oldSize) characters from the previous content.
        /// The internal storage allocation is always rounded according to the class allocation granularity:
        /// callers should consider <see cref="AllocationByteCountForLengthNotZero"/> and <see cref="AllocationByteCount"/> semantics
        /// when reasoning about memory usage.
        /// </para>
        /// <para>
        /// Threading: reference counting uses interlocked primitives so releasing a shared buffer is thread-safe.
        /// However, the method itself is not synchronized for concurrent modification of the same BasicString instance;
        /// external synchronization is required for concurrent writers.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation fails. Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>)
        /// will call platform-specific error routines (for example <c>ThrowOSError</c>) which will propagate as a SystemException.
        /// </exception>
        /// <example>
        /// <para>Resize a string to 10 characters (truncates or extends with uninitialized characters):</para>
        /// <code>
        /// BasicString&lt;char&gt; s("hello");
        /// s.SetLength(10); // s now has length 10; characters after original content are unspecified
        /// s.SetLength(3);  // s now contains "hel"
        /// </code>
        /// </example>
        void SetLength( size_type newLength )
        {
            CheckedLengthSum( newLength, 0 );
            if ( data_ )
            {
                if ( newLength )
                {
                    if ( data_->referenceCount_ > 1 )
                    {
                        auto tmp = data_;
                        data_ = Allocate( newLength );
                        auto copyLength = std::min( newLength, tmp->size_ );
                        MemCopy( data_->buffer_, tmp->buffer_, copyLength );
                        ReleaseData( tmp );
                    }
                    else
                    {
                        auto currentSize = data_->size_;
                        auto currentByteCount = AllocationByteCountForLengthNotZero( currentSize );
                        auto newByteCount = AllocationByteCountForLengthNotZero( newLength );
                        if ( currentByteCount == newByteCount )
                        {
                            data_->size_ = newLength;
                            data_->buffer_[newLength] = 0;
                        }
                        else
                        {
                            auto tmp = data_;
                            data_ = Allocate( newLength );
                            auto copyLength = std::min( newLength, tmp->size_ );
                            MemCopy( data_->buffer_, tmp->buffer_, copyLength );
                            ReleaseData( tmp );
                        }
                    }
                }
                else
                {
                    ReleaseData( data_ );
                    data_ = nullptr;
                }
            }
            else if ( newLength )
            {
                data_ = Allocate( newLength );
            }
        }

        /// <summary>
        /// Sets the logical length of the string.
        /// </summary>
        /// <param name="newLength">The new number of characters the string should contain. When zero the string becomes empty and any internal storage is released.</param>
        /// <remarks>
        /// This method is a convenience wrapper that forwards to <see cref="SetLength"/> and preserves the
        /// string's copy-on-write and allocation-granularity semantics. If the current buffer is shared this
        /// call may allocate a new internal buffer and copy existing content. When increasing the length the
        /// newly added characters are unspecified (uninitialized) and callers should initialize them as needed.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails while resizing. Allocation helpers (for example
        /// <c>Internal::AllocateBytes</c>) may call <c>ThrowOSError</c> which will propagate a platform-specific exception.
        /// </exception>
        /// <seealso cref="SetLength(size_type)"/>
        void resize( size_type newLength )
        {
            SetLength( newLength );
        }


        /// <summary>
        /// Determines whether the string contains zero characters.
        /// </summary>
        /// <returns>
        /// <c>true</c> when the string has no internal data or its internal size equals zero; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This function is a constexpr, noexcept check that returns <c>true</c> when the internal
        /// data pointer is null (no buffer allocated) or when the stored character count equals zero.
        /// Use <see cref="IsEmpty"/> or <see cref="Length"/>/ <see cref="size"/> for related queries.
        /// </remarks>
        [[nodiscard]] constexpr bool empty( ) const noexcept
        {
            return data_ ? data_->size_ == 0 : true;
        }

        /// <summary>
        /// Gets a descriptive alias for <see cref="empty()"/>.
        /// </summary>
        /// <returns>
        /// <c>true</c> when the string is empty; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This method exists for API compatibility and readability. It forwards to <see cref="empty"/>.
        /// </remarks>
        [[nodiscard]] constexpr bool IsEmpty( ) const noexcept
        {
            return empty( );
        }


        /// <summary>
        /// Explicit boolean conversion operator.
        /// </summary>
        /// <returns>
        /// <c>true</c> when the string is not empty; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This explicit operator provides safe use in boolean contexts (for example conditionals)
        /// without enabling unintended implicit conversions. It returns the logical negation of
        /// <see cref="empty()"/>.
        /// </remarks>
        [[nodiscard]] constexpr explicit operator bool( ) const noexcept
        {
            return empty( ) == false;
        }

        /// <summary>
        /// Returns a mutable reference to the character at the specified index.
        /// </summary>
        /// <param name="offset">Zero-based character index into the string. The caller must ensure <c>offset &lt; size()</c>.</param>
        /// <returns>
        /// A reference to the character stored at <paramref name="offset"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This non-const accessor enforces copy-on-write semantics. If the internal buffer is shared by multiple
        /// <c>BasicString</c> instances (<c>data_-&gt;referenceCount_ &gt; 1</c>), a new unique buffer is allocated and
        /// the contents are copied before returning the reference. As a result this call may allocate memory and
        /// invalidate any existing raw pointers, iterators or references to the string contents.
        /// </para>
        /// <para>
        /// The behavior is undefined when <c>offset</c> is out of range. Callers should validate the index prior
        /// to calling this method (for example compare with <c>size()</c>).
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation of a new internal buffer fails during the call to <see cref="EnsureUnique()"/>.
        /// Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) will propagate platform-specific
        /// errors which will surface as exceptions.
        /// </exception>
        [[nodiscard]] reference operator[]( size_type offset )
        {
			EnsureUnique( );
            return data_->buffer_[offset];
        }
        
        /// <summary>
        /// Returns the character at the specified index for read-only access.
        /// </summary>
        /// <param name="offset">Zero-based character index into the string. The caller must ensure <c>offset &lt; size()</c>.</param>
        /// <returns>
        /// The character value stored at <paramref name="offset"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This const accessor does not require unique ownership and does not allocate. For empty strings the returned
        /// pointer used by <c>c_str()</c> may reference a static empty literal. The behavior is undefined when
        /// <c>offset</c> is out of range.
        /// </para>
        /// </remarks>
        [[nodiscard]] const_reference operator[]( size_type offset ) const noexcept
        {
            return c_str()[offset];
        }


        /// <summary>
        /// Concatenates two <c>BasicString</c> instances and returns a new string containing the result.
        /// </summary>
        /// <param name="first">The left-hand operand. Its characters are copied to the beginning of the returned string.</param>
        /// <param name="second">The right-hand operand. Its characters are appended after <paramref name="first"/> in the returned string.</param>
        /// <returns>
        /// A newly constructed <c>BasicString</c> containing the concatenation of <paramref name="first"/> followed by <paramref name="second"/>.
        /// When both inputs are empty the returned string is empty.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The implementation delegates to the two-argument constructor
        /// <c>BasicString(const CharType*, size_type, const CharType*, size_type)</c> which performs a single allocation
        /// for the combined content sized according to the class allocation granularity.
        /// </para>
        /// <para>
        /// Prefer using <c>Append</c> or <c>operator+=</c> when mutating an existing string to minimize allocations.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code>
        /// BasicString<char> a("Hello");
        /// BasicString<char> b(" World");
        /// auto c = a + b; // c == "Hello World"
        /// </code>
        /// </example>
        /// <seealso cref="BasicString::Append(const CharType*)"/>
        [[nodiscard]] friend BasicString<CharType> operator +( const BasicString<CharType>& first, const BasicString<CharType>& second )
        {
            auto firstSize = first.size( );
            auto* firstData = first.data( );

            auto secondSize = second.size( );
            auto* secondData = second.data( );

            return BasicString( firstData, firstSize, secondData, secondSize );

        }

        /// <summary>
        /// Concatenates a null-terminated character sequence and a <see cref="BasicString{CharType}"/>.
        /// </summary>
        /// <param name="first">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>, in which case the result will be equivalent to a copy of <paramref name="second"/>.
        /// The function computes the length with <c>LengthOf</c> and does not require the pointer to remain valid
        /// after the call.
        /// </param>
        /// <param name="second">The right-hand operand that will be appended after <paramref name="first"/>.</param>
        /// <returns>
        /// A new <see cref="BasicString{CharType}"/> containing the characters from <paramref name="first"/>
        /// followed by the characters from <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// The implementation calls the two-argument constructor <c>BasicString(const CharType*, size_type, const CharType*, size_type)</c>
        /// to perform a single allocation for the combined content where possible. Allocation failures are surfaced
        /// via the underlying allocation helpers (for example <c>Internal::AllocateBytes</c>) which will propagate
        /// platform-specific exceptions. This operation performs a shallow read-only access to <paramref name="second"/>.
        /// </remarks>
        [[nodiscard]] friend BasicString<CharType> operator +( const CharType* first, const BasicString<CharType>& second )
        {
            auto firstSize = LengthOf( first );

            auto secondSize = second.size( );
            auto* secondData = second.data( );

            return BasicString( first, firstSize, secondData, secondSize );
        }

        /// <summary>
        /// Concatenates a <see cref="BasicString{CharType}"/> and a null-terminated character sequence.
        /// </summary>
        /// <param name="first">The left-hand operand whose characters will appear first in the result.</param>
        /// <param name="second">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>, in which case the result will be equivalent to a copy of <paramref name="first"/>.
        /// </param>
        /// <returns>
        /// A new <see cref="BasicString{CharType}"/> containing the characters from <paramref name="first"/>
        /// followed by the characters from <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// Delegates to the constructor that performs a single combined allocation when possible to minimize copies.
        /// Allocation failures are propagated via the library's allocation helpers. No modification is performed on
        /// either operand.
        /// </remarks>
        [[nodiscard]] friend BasicString<CharType> operator +( const BasicString<CharType>& first, const CharType* second )
        {
            auto firstSize = first.size( );
            auto* firstData = first.data( );

            auto secondSize = LengthOf( second );

            return BasicString( firstData, firstSize, second, secondSize );
        }

        /// <summary>
        /// Concatenates a single character and a <see cref="BasicString{CharType}"/>.
        /// </summary>
        /// <param name="first">The single character to place at the beginning of the resulting string.</param>
        /// <param name="second">The string to append after the single character.</param>
        /// <returns>
        /// A new <see cref="BasicString{CharType}"/> containing <paramref name="first"/> followed by the contents of <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// This overload is a convenience that forwards to the two-sequence constructor using a pointer to <paramref name="first"/>
        /// with a length of 1. Allocation semantics and possible exceptions are the same as other concatenation overloads.
        /// </remarks>
        [[nodiscard]] friend BasicString<CharType> operator +( const CharType first, const BasicString<CharType>& second )
        {
            auto secondSize = second.size( );
            auto* secondData = second.data( );

            return BasicString( &first, 1, secondData, secondSize );
        }

        /// <summary>
        /// Concatenates a <see cref="BasicString{CharType}"/> and a single character.
        /// </summary>
        /// <param name="first">The string whose contents will appear first in the result.</param>
        /// <param name="second">The single character to append to the end of <paramref name="first"/>.</param>
        /// <returns>
        /// A new <see cref="BasicString{CharType}"/> containing the characters from <paramref name="first"/>
        /// followed by <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// This overload constructs the result by forwarding to the concatenation constructor with a trailing
        /// single-character sequence. Allocation failures are propagated through the library's allocation helpers.
        /// </remarks>
        [[nodiscard]] friend BasicString<CharType> operator +( const BasicString<CharType>& first, const CharType second )
        {
            auto firstSize = first.size( );
            auto* firstData = first.data( );

            return BasicString( firstData, firstSize, &second, 1 );
        }






        /// <summary>
        /// Appends a null-terminated character sequence to this string.
        /// </summary>
        /// <param name="other">Pointer to a null-terminated character sequence to append. May be <c>nullptr</c> or point to an empty string.</param>
        /// <remarks>
        /// <para>
        /// The function computes the length of the input using <c>LengthOf</c>, ensures space for the appended characters
        /// by calling <c>Extend</c> and then copies <c>otherLength</c> characters into the newly allocated region.
        /// </para>
        /// <para>
        /// This operation preserves the copy-on-write semantics of <c>BasicString</c>. If the internal buffer is shared,
        /// <c>Extend</c> will allocate a new unique buffer and copy existing contents before the append.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation for the expanded buffer fails (propagated from <c>Extend</c> / underlying allocation helpers).
        /// </exception>
		void Append( const CharType* other )
		{
			auto otherLength = LengthOf( other );
			if ( otherLength )
			{
				Append( other, otherLength );
			}
		}
        /// <summary>
        /// Alias for <see cref="Append(const CharType*)"/>.
        /// </summary>
        /// <param name="other">Pointer to a null-terminated character sequence to append.</param>
        void append( const CharType* other )
        {
            Append( other );
        }


        /// <summary>
        /// Appends exactly <paramref name="otherLength"/> characters from the provided buffer to this string.
        /// </summary>
        /// <param name="other">Pointer to the source character buffer. May be <c>nullptr</c> only when <paramref name="otherLength"/> is zero.</param>
        /// <param name="otherLength">Number of characters to append from <paramref name="other"/>.</param>
        /// <remarks>
        /// The function calls <c>Extend</c> to ensure space for <paramref name="otherLength"/> characters and then copies
        /// the specified number of characters into the destination region.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation for the expanded buffer fails (propagated from <c>Extend</c> / underlying allocation helpers).
        /// </exception>
		void Append( const CharType* other, size_t otherLength )
		{
			if ( !otherLength )
			{
				return;
			}
			CheckedLengthSum( Length( ), otherLength );
			if ( data_ && data_->Contains( other ) )
			{
				boost::container::small_vector<CharType, 32> temp;
				temp.assign( other, other + otherLength );
				auto* dest = Extend( otherLength );
				MemCopy( dest, temp.data( ), otherLength );
			}
			else
			{
				auto* dest = Extend( otherLength );
				MemCopy( dest, other, otherLength );
			}
		}

        /// <summary>
        /// Alias for <see cref="Append(const CharType*,size_t)"/>.
        /// </summary>
        /// <param name="other">Pointer to the source character buffer.</param>
        /// <param name="otherLength">Number of characters to append.</param>
        void append( const CharType* other, size_t otherLength )
        {
            Append( other, otherLength );
        }

        /// <summary>
        /// Appends the character range [<paramref name="first"/>, <paramref name="last"/>) to this string.
        /// </summary>
        /// <param name="first">Pointer to the first character to append (inclusive).</param>
        /// <|param name="last">Pointer to one-past-the-last character to append (exclusive).</param>
        /// <remarks>
        /// If <paramref name="first"/> is less than <paramref name="last"/> the function computes the range length
        /// and forwards to <see cref="Append(const CharType*,size_t)"/> to perform the append. When <paramref name="first"/>
        /// equals or exceeds <paramref name="last"/>, no action is taken.
        /// </remarks>
        void Append( const CharType* first, const CharType* last )
        {
            if ( first < last )
            {
                Append( first, static_cast< size_type >( last - first ) );
            }
        }
        /// <summary>
        /// Alias for <see cref="Append(const CharType*,const CharType*)"/>.
        /// </summary>
        /// <param name="first">Pointer to the first character to append.</param>
        /// <param name="last">Pointer to one-past-the-last character to append.</param>
        void append( const CharType* first, const CharType* last )
        {
            Append( first, last );
        }

        /// <summary>
        /// Appends the contents of a contiguous container-like span to this string.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> is <c>CharType</c>.</typeparam>
        /// <param name="other">The span whose elements will be appended.</param>
        /// <remarks>
        /// The overload is constrained to contiguous container-like types (for example <c>std::basic_string_view</c>,
        /// <c>std::basic_string</c> or other span-like types). It calls <c>Extend</c> to reserve space and then copies
        /// <c>other.size()</c> characters from <c>other.data()</c>.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation for the expanded buffer fails (propagated from <c>Extend</c> / underlying allocation helpers).
        /// </exception>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<CharType, typename SpanT::value_type>
        void Append( const SpanT& other )
        {
			Append( other.data( ), other.size( ) );
        }

        /// <summary>
        /// Alias for <see cref="Append(const SpanT&)"/>.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose value_type equals <c>CharType</c>.</typeparam>
        /// <param name="other">The span whose elements will be appended.</param>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<CharType, typename SpanT::value_type>
        void append( const SpanT& other )
        {
            Append( other );
        }


        /// <summary>
        /// Appends <paramref name="count"/> repetitions of character <paramref name="c"/> to this string.
        /// </summary>
        /// <param name="count">Number of times to append <paramref name="c"/>.</param>
        /// <param name="c">The character value to append repeatedly.</param>
        /// <remarks>
        /// The function calls <c>Extend</c> to ensure space and then fills the appended region with the provided character
        /// using <c>MemSet</c>.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation for the expanded buffer fails (propagated from <c>Extend</c> / underlying allocation helpers).
        /// </exception>
        void Append( size_type count, CharType c )
        {
            if ( count )
            {
                auto* dest = Extend( count );
                MemSet( dest, c, count );
            }
        }

        /// <summary>
        /// Alias for <see cref="Append(size_type,CharType)"/>.
        /// </summary>
        /// <param name="count">Number of times to append the character.</param>
        /// <param name="c">Character to append.</param>
        void append( size_type count, CharType c )
        {
            Append( count, c );
        }

        /// <summary>
        /// Appends a single character to this string.
        /// </summary>
        /// <param name="c">The character to append.</param>
        /// <remarks>
        /// This is a convenience overload that appends a single character by extending the buffer by one and storing the character.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when allocation for the expanded buffer fails (propagated from <c>Extend</c> / underlying allocation helpers).
        /// </exception>
        void Append( CharType c )
        {
            auto* dest = Extend( 1 );
            *dest = c;
        }

        /// <summary>
        /// Alias for <see cref="Append(CharType)"/>.
        /// </summary>
        /// <param name="c">The character to append.</param>
        void append( CharType c )
        {
            Append( c );
        }

        /// <summary>
        /// Appends a single character to the end of the string.
        /// </summary>
        /// <param name="c">The character to append.</param>
        /// <remarks>
        /// <para>
        /// This method is a convenience wrapper that forwards to <see cref="Append(CharType)"/>.
        /// The operation preserves the class's copy-on-write semantics: when the internal buffer
        /// is shared among multiple <c>BasicString</c> instances a new unique buffer may be
        /// allocated and the contents copied before the character is appended.
        /// </para>
        /// <para>
        /// The call may therefore allocate memory and throw platform-specific exceptions if
        /// allocation fails (for example the underlying allocator will call <c>ThrowOSError</c>).
        /// After a successful call the appended character is the new last character of the string.
        /// </para>
        /// <para>
        /// Non-const operations that expand or reallocate the internal buffer invalidate raw
        /// pointers, iterators and references that refer to the previous buffer. Callers that
        /// hold such references should reacquire them after this call.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation for the expanded buffer fails.
        /// </exception>
        /// <seealso cref="Append(const CharType*)"/>
        /// <seealso cref="EnsureUnique()"/>
        void push_back( CharType c )
        {
            Append( c );
        }

        /// <summary>
        /// Removes the last character from the string.
        /// </summary>
        /// <remarks>
        /// <para>
        /// This method removes the character at the end of the string by erasing the element
        /// at <c>end() - 1</c>. The caller must ensure the string is not empty prior to calling
        /// this method; calling <c>pop_back</c> on an empty string is undefined and, in this
        /// implementation, may trigger a range check that throws <c>std::out_of_range</c>.
        /// </para>
        /// <para>
        /// The removal follows the class's copy-on-write semantics. If the internal buffer is
        /// shared a unique buffer may be allocated during the erase operation. The operation may
        /// therefore allocate and propagate platform-specific exceptions on allocation failure.
        /// </para>
        /// <para>
        /// As with other non-const editing functions, this call can invalidate raw pointers,
        /// iterators and references into the string's previous buffer.
        /// </para>
        /// </remarks>
        /// <exception cref="std::out_of_range">
        /// Thrown when attempting to remove a character from an empty string (range check failure).
        /// </exception>
        /// <exception cref="SystemException">
        /// Thrown when underlying allocation (if any) fails while making the buffer unique or resizing.
        /// </exception>
        /// <example>
        /// <code>
        /// BasicString<char> s( "abc" );
        /// s.pop_back(); // s == "ab"
        /// </code>
        /// </example>
        /// <seealso cref="erase(const_iterator)"/>
        /// <seealso cref="EnsureUnique()"/>
        void pop_back( )
        {
            erase( end( ) - 1 );
        }

        /// <summary>
        /// Appends a null-terminated character sequence to this string.
        /// </summary>
        /// <param name="other">
        /// Pointer to a null-terminated character sequence of type <c>CharType</c>.
        /// May be <c>nullptr</c>; when <c>nullptr</c> the call is a no-op.
        /// </param>
        /// <returns>
        /// A reference to this <c>BasicString</c> instance after appending.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This operator forwards to <see cref="Append(const CharType*)"/> which computes the length
        /// of the input and ensures space for the appended characters. The operation preserves the
        /// class's copy-on-write semantics: when the internal buffer is shared a unique buffer will
        /// be allocated and existing contents copied prior to appending.
        /// </para>
        /// <para>
        /// The call may allocate memory and therefore may throw platform-specific exceptions (for example
        /// via underlying allocation helpers such as <c>Internal::AllocateBytes</c> which call
        /// <c>ThrowOSError</c>). Non-const operations that expand or reallocate the internal buffer will
        /// invalidate raw pointers, iterators and references into the previous buffer.
        /// </para>
        /// </remarks>
        BasicString<CharType>& operator += ( const CharType* other )
        { 
            Append( other ); 
            return *this; 
        }
        
        /// <summary>
        /// Appends the contents of a contiguous container-like span to this string.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> is <c>CharType</c>.</typeparam>
        /// <param name="other">The source container whose elements will be appended.</param>
        /// <returns>
        /// A reference to this <c>BasicString</c> instance after appending.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This template overload is constrained to contiguous container-like types (for example
        /// <c>std::basic_string_view</c>, <c>std::basic_string</c> or other span-like types).
        /// It forwards to <see cref="Append(const SpanT&)"/> which calls <c>Extend</c> to reserve space
        /// and then copies <c>other.size()</c> characters from <c>other.data()</c>.
        /// </para>
        /// <para>
        /// The operation may allocate memory and therefore may throw platform-specific exceptions on failure.
        /// When the internal buffer is shared the call will produce a unique buffer for this instance
        /// before performing the append. Existing iterators and pointers into the string may be invalidated.
        /// </para>
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<CharType, typename SpanT::value_type>
        BasicString<CharType>& operator += ( const SpanT& other ) 
        { 
            Append( other ); 
            return *this; 
        }
        
        /// <summary>
        /// Appends a single character to the end of the string.
        /// </summary>
        /// <param name="c">The character to append.</param>
        /// <returns>
        /// A reference to this <c>BasicString</c> instance after appending the character.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This is a convenience overload that extends the string by one character and stores <c>c</c>.
        /// It preserves copy-on-write semantics: if the buffer is shared a unique buffer will be allocated
        /// prior to the modification. The call may allocate memory and can therefore throw on allocation failure.
        /// </para>
        /// </remarks>
        BasicString<CharType>& operator += ( CharType c )
        { 
            Append( c ); 
            return *this; 
        }

        /// <summary>
        /// Inserts a character sequence into this string at the specified character index.
        /// </summary>
        /// <param name="index">
        /// Zero-based character index where the insertion should occur.
        /// Behavior:
        /// <list type="bullet">
        ///   <item><description>
        ///     If <paramref name="index"/> &lt; current length: the characters are inserted before the character at <paramref name="index"/>.
        ///   </description></item>
        ///   <item><description>
        ///     If <paramref name="index"/> == current length: the characters are appended.
        ///   </description></item>
        ///   <item><description>
        ///     If <paramref name="index"/> &gt; current length: the string is padded with <paramref name="padCharacter"/> up to <paramref name="index"/>,
        ///     then the provided characters are inserted at that position.
        ///   </description></item>
        /// </list>
        /// </param>
        /// <param name="str">
        /// Pointer to a source character buffer to insert. May point into this string's buffer (overlap is handled).
        /// May be null when <paramref name="strLength"/> is zero.
        /// </param>
        /// <param name="strLength">Number of characters to insert from <paramref name="str"/>. May be zero.</param>
        /// <param name="padCharacter">
        /// Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to the class
        /// <see cref="DefaultPadCharacter"/>.
        /// </param>
        /// <returns>
        /// An iterator pointing to the first inserted character within this string's internal buffer.
        /// If no insertion occurs and the string is empty the returned iterator may contain a <c>nullptr</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function preserves copy-on-write semantics of <see cref="BasicString{T}"/>:
        /// <list type="bullet">
        ///   <item><description>
        ///     If the buffer is shared, a new unique buffer is allocated and the contents copied prior to modification.
        ///   </description></item>
        ///   <item><description>
        ///     When the existing allocation can accommodate the expanded size the buffer is expanded in-place;
        ///     otherwise a new buffer is allocated and existing content is copied.
        ///   </description></item>
        ///   <item><description>
        ///     Raw pointers, iterators and references into this string may be invalidated by this call because allocation or buffer movement may occur.
        ///   </description></item>
        /// </list>
        /// </para>
        /// <para>
        /// Overlap handling: if the source pointer <paramref name="str"/> points into this string's previous buffer, the function
        /// copies the source into a small temporary buffer before performing the insertion to avoid corruption.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation fails during buffer expansion or uniqueness creation. Underlying allocation helpers
        /// (for example <c>Internal::AllocateBytes</c>) will signal platform-specific errors which are propagated as exceptions.
        /// </exception>
        /// <exception cref="std::out_of_range">
        /// May be thrown by other callers that perform range checks on iterators derived from the returned iterator; this method
        /// itself does not throw for out-of-range <paramref name="index"/> because it pads as necessary.
        /// </exception>
        /// <threadsafety>
        /// This method is not synchronized. External synchronization is required if multiple threads may access or modify the same instance concurrently.
        /// Creating a new unique buffer from a shared buffer is safe because other string instances that referenced the old buffer are not mutated.
        /// </threadsafety>
        /// <example>
        /// <code>
        /// // Insert "foo" at position 2, padding with spaces if needed
        /// str.Insert( 2, "foo", 3 );
        /// // Append "bar"
        /// str.Insert( str.Length(), "bar", 3 );
        /// </code>
        /// </example>
        iterator Insert( size_type index, const CharType* str, size_type strLength, CharType padCharacter = DefaultPadCharacter )
        {
            auto size = Length( );
            CheckedLengthSum( ( std::max )( size, index ), strLength );
            if ( size && index <= size && strLength == 0 )
            {
                EnsureUnique( );
                return iterator( data_->buffer_ + index );
            }
            boost::container::small_vector<CharType, 256> sourceCopy;
            if ( strLength && data_ && str && data_->Contains( str ) )
            {
                sourceCopy.assign( str, str + strLength );
                str = sourceCopy.data( );
            }
            if ( size == 0 && index == 0 && strLength == 0 )
            {
                return iterator( data_ ? data_->buffer_ : nullptr );
            }

            // If we're inserting nothing into an existing string, possibly just return iterator or fill pad
            if ( size )
            {
                if ( index < size )
                {
                    if ( strLength )
                    {
                        // Allocate space for inserted characters
                        auto endPtr = Extend( strLength );
                        auto startPtr = data_->buffer_;
                        auto positionPtr = startPtr + index;

                        // Move trailing characters to make room:
                        // number of characters to move = endPtr - positionPtr
                        MemMove( positionPtr + strLength,
                                 positionPtr,
                                 endPtr - positionPtr );

                        // Copy the new characters into place
                        MemCopyOrZero( positionPtr,
                                str,
                                strLength );

                        return iterator( positionPtr );
                    }
                    else
                    {
                        // Nothing to insert, return iterator to position
                        return iterator( data_->buffer_ + index );
                    }
                }
                else if ( index == size )
                {
                    if ( strLength )
                    {
                        auto endPtr = Extend( strLength );
                        MemCopyOrZero( endPtr, str, strLength );
                        return iterator( endPtr );
                    }
                    else
                    {
                        return iterator( data_->buffer_ + index );
                    }
                }
                else 
                {
                    // index > size

                    auto padding = index - size;
                    // Must allocate space for padding even if str is nullptr or strLength == 0
                    auto endPtr = Extend( padding + strLength );

                    // Fill padding with padCharacter
                    MemSet( endPtr, padCharacter, padding );

                    auto positionPtr = endPtr + padding;
                    MemCopyOrZero( positionPtr, str, strLength );
                    return iterator( positionPtr );
                }
            }
            else 
            {
                // size == 0

                // Must allocate index (padding) even when str is nullptr or strLength==0
                auto endPtr = Extend( index + strLength );

                if ( index )
                {
                    // fill initial padding
                    MemSet( endPtr, padCharacter, index );
                }

                auto positionPtr = endPtr + index;

                MemCopyOrZero( positionPtr, str, strLength );

                return iterator( positionPtr );
            }
        }

        /// <summary>
        /// Inserts a character sequence into the string at the specified character index.
        /// </summary>
        /// <param name="index">
        /// Zero-based index where insertion begins.
        /// Behavior:
        /// <list type="bullet">
        ///   <item><description>If <paramref name="index"/> &lt; current length the characters are inserted before the character at <paramref name="index"/>.</description></item>
        ///   <item><description>If <paramref name="index"/> == current length the characters are appended.</description></item>
        ///   <item><description>If <paramref name="index"/> &gt; current length the string is padded with <paramref name="padCharacter"/> up to <paramref name="index"/>, then the provided characters are inserted.</description></item>
        /// </list>
        /// </param>
        /// <param name="str">Pointer to the source characters to insert. May be null when <paramref name="strLength"/> is zero.</param>
        /// <param name="strLength">Number of characters to copy from <paramref name="str"/>. May be zero.</param>
        /// <param name="padCharacter">Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to DefaultPadCharacter.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within the string's internal buffer.
        /// If no insertion occurs and the string is empty the returned iterator may contain a null pointer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This function preserves copy-on-write semantics. If the internal buffer is shared a new unique buffer
        /// will be allocated before modification. The operation may therefore allocate memory and throw if allocation fails.
        /// </para>
        /// <para>
        /// The returned iterator refers to memory owned by this object and will be invalidated by subsequent non-const operations.
        /// </para>
        /// </remarks>
        iterator insert( size_type index, const CharType* str, size_type strLength, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, str, strLength, padCharacter );
        }

        /// <summary>
        /// Inserts the contents of a contiguous container-like value into the string at the specified index.
        /// </summary>
        /// <typeparam name="StringT">A contiguous container-like type whose <c>value_type</c> must match the string character type.</typeparam>
        /// <param name="index">Zero-based insertion index.</param>
        /// <param name="str">The contiguous container whose contents will be inserted.</param>
        /// <param name="padCharacter">Character used to pad when <paramref name="index"/> &gt; current length.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within the string's internal buffer.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This template is constrained to contiguous container-like types whose element type equals the BasicString character type.
        /// It forwards to the pointer/length overload to perform the actual insert. See the pointer/length overload for detailed
        /// behavior, exception and invalidation semantics.
        /// </para>
        /// </remarks>
        template<ContiguousContainerLike StringT>
            requires std::is_same_v<CharType, typename StringT::value_type>
        iterator Insert( size_type index, const StringT& str, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, str.data( ), str.size( ), padCharacter );
        }

        /// <summary>
        /// Alias for the templated Insert overload that accepts a contiguous container-like value.
        /// </summary>
        /// <typeparam name="StringT">A contiguous container-like type whose <c>value_type</c> must match the string character type.</typeparam>
        /// <param name="index">Zero-based insertion index.</param>
        /// <param name="str">The contiguous container whose contents will be inserted.</param>
        /// <param name="padCharacter">Character used to pad when <paramref name="index"/> &gt; current length.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within the string's internal buffer.
        /// </returns>
        template<ContiguousContainerLike StringT>
            requires std::is_same_v<CharType, typename StringT::value_type>
        iterator insert( size_type index, const StringT& str, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, str.data( ), str.size( ), padCharacter );
        }

        /// <summary>
        /// Inserts a null-terminated character sequence into the string at the specified index.
        /// </summary>
        /// <param name="index">Zero-based insertion index.</param>
        /// <param name="str">Pointer to a null-terminated character sequence to insert. May be <c>nullptr</c>.</param>
        /// <param name="padCharacter">Character used to pad when <paramref name="index"/> &gt; current length.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within the string's internal buffer.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="str"/> using LengthOf and forwards to the
        /// length-aware Insert overload. See Insert(index, str, strLength, padCharacter) for behavior details,
        /// allocation and invalidation semantics.
        /// </remarks>
        iterator Insert( size_type index, const CharType* str, CharType padCharacter = DefaultPadCharacter )
        {
            auto strLength = LengthOf( str );
            return Insert( index, str, strLength, padCharacter );
        }
        /// <summary>
        /// Alias for the null-terminated character sequence Insert overload.
        /// </summary>
        /// <param name="index">Zero-based insertion index.</param>
        /// <param name="str">Pointer to a null-terminated character sequence to insert. May be <c>nullptr</c>.</param>
        /// <param name="padCharacter">Character used to pad when <paramref name="index"/> &gt; current length.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within the string's internal buffer.
        /// </returns>
        iterator insert( size_type index, const CharType* str, CharType padCharacter = DefaultPadCharacter )
        {
            auto strLength = LengthOf( str );
            return Insert( index, str, strLength, padCharacter );
        }

        /// <summary>
        /// Inserts <paramref name="count"/> copies of the character <paramref name="ch"/> into this string at the specified <paramref name="index"/>.
        /// </summary>
        /// <param name="index">
        /// Zero-based character index where the insertion begins. If <paramref name="index"/> &lt; current length the characters are
        /// inserted before the character at <paramref name="index"/>. If <paramref name="index"/> == current length the characters are appended.
        /// If <paramref name="index"/> &gt; current length the string is extended with <paramref name="padCharacter"/> up to <paramref name="index"/>
        /// and the characters are written starting at that position.
        /// </param>
        /// <param name="count">
        /// Number of times <paramref name="ch"/> will be inserted. When zero the call is a no-op except for the special-case
        /// where both the string is empty and <c>index + count == 0</c> (no allocation is performed and an iterator equivalent to nullptr
        /// is returned).
        /// </param>
        /// <param name="ch">The character to insert.</param>
        /// <param name="padCharacter">
        /// Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to <c>DefaultPadCharacter</c>.
        /// </param>
        /// <returns>
        /// An iterator pointing to the first inserted character within this string's internal buffer. If no insertion occurs and the string
        /// is empty the returned iterator may contain a null pointer. If the call appends characters the returned iterator points to the
        /// first newly appended character (the previous end). In the special (empty, index+count==0) no-op case an iterator(nullptr) is returned.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The implementation preserves copy-on-write semantics of <c>BasicString</c>. It calls internal helpers such as <c>Extend</c>
        /// which ensure unique ownership of the internal buffer when necessary and allocate according to the class allocation granularity.
        /// When the internal buffer is shared a new unique buffer will be allocated and the existing contents copied before insertion.
        /// </para>
        /// <para>
        /// When possible the method performs in-place expansion (moving trailing characters with <c>MemMove</c>) to avoid an additional allocation.
        /// Otherwise a new buffer is allocated and content is copied into the new storage. The function uses <c>MemSet</c> to write repeated
        /// characters and <c>MemCopy/MemMove</c> to relocate existing content. 
        /// </para>
        /// <para>
        /// This operation may invalidate existing raw pointers, iterators and references into the string because the internal buffer can be
        /// replaced or modified. Callers that keep such references should reacquire them after this call. The method is not synchronized and
        /// external synchronization is required if multiple threads may modify the same instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when memory allocation for the expanded buffer fails. Underlying allocation helpers (for example <c>Internal::AllocateBytes</c>)
        /// will signal platform-specific errors which are propagated as exceptions.
        /// </exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("abc");
        /// // Insert three 'x' at position 1: result "axxxbc"
        /// s.Insert(1, 3, 'x');
        /// </code>
        /// </example>
        /// <seealso cref="Extend(size_t)"/>
        iterator Insert( size_type index, size_type count, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            auto currentSize = Length( );
            CheckedLengthSum( ( std::max )( currentSize, index ), count );
            if ( currentSize && index <= currentSize && count == 0 )
            {
                EnsureUnique( );
                return iterator( data_->buffer_ + index );
            }

            // No-op: inserting zero characters at position zero in an empty string should not allocate.
            if ( currentSize == 0 && ( index + count ) == 0 )
            {
                return iterator( nullptr );
            }

            if ( currentSize )
            {
                if ( index < currentSize )
                {
                    if ( count )
                    {
                        auto endPtr = Extend( count ); // returns pointer to old end
                        auto startPtr = data_->buffer_;
                        auto positionPtr = startPtr + index;
                        // move trailing content right to create gap
                        MemMove( positionPtr + count, positionPtr, static_cast<size_t>( endPtr - positionPtr ) );
                        MemSet( positionPtr, ch, count );
                        return iterator( positionPtr );
                    }
                    else
                    {
                        return iterator( &data_->buffer_[ index ] );
                    }
                }
                else if ( index == currentSize )
                {
                    if ( count )
                    {
                        auto endPtr = Extend( count );
                        // write new characters at old end
                        MemSet( endPtr, ch, count );
                        return iterator( endPtr );
                    }
                    else
                    {
                        return iterator( &data_->buffer_[ index ] );
                    }
                }
                else
                {
                    // index > currentSize: need to pad with padCharacter up to index, then insert 'count' chars
                    size_type padding = index - currentSize;
                    // ensure we allocate at least padding (padding > 0 here) plus count
                    auto endPtr = Extend( padding + count );
                    if ( padding )
                    {
                        MemSet( endPtr, padCharacter, padding );
                    }
                    auto positionPtr = endPtr + padding;
                    if ( count )
                    {
                        MemSet( positionPtr, ch, count );
                    }
                    return iterator( positionPtr );
                }
            }
            else
            {
                // currentSize == 0 and (index + count) > 0 (we already handled the (0,0) no-op case above)
                auto endPtr = Extend( index + count ); // index+count > 0 here
                if ( index )
                {
                    // fill gap with padCharacter
                    MemSet( endPtr, padCharacter, index );
                    auto positionPtr = endPtr + index;
                    if ( count )
                    {
                        MemSet( positionPtr, ch, count );
                    }
                    return iterator( positionPtr );
                }
                else
                {
                    // insert at beginning
                    if ( count )
                    {
                        MemSet( endPtr, ch, count );
                        return iterator( endPtr );
                    }
                    else
                    {
                        return iterator( nullptr );
                    }
                }
            }
        }

        /// <summary>
        /// Inserts <paramref name="count"/> copies of <paramref name="ch"/> into this string at the specified <paramref name="index"/>.
        /// </summary>
        /// <param name="index">Zero-based character index where the insertion begins. If <paramref name="index"/> &lt; current length the characters are inserted before the character at <paramref name="index"/>. If <paramref name="index"/> == current length the characters are appended. If <paramref name="index"/> &gt; current length the string is padded with <paramref name="padCharacter"/> up to <paramref name="index"/>, then the characters are written starting at that position.</param>
        /// <param name="count">Number of times <paramref name="ch"/> will be inserted. When zero the call is a no-op except for the special-case where both the string is empty and <c>index + count == 0</c> (no allocation is performed and an iterator equivalent to nullptr is returned).</param>
        /// <param name="ch">The character to insert.</param>
        /// <param name="padCharacter">Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within this string's internal buffer.
        /// If no insertion occurs and the string is empty the returned iterator may contain a null pointer.
        /// If the call appends characters the returned iterator points to the first newly appended character (the previous end).
        /// In the special (empty, index+count==0) no-op case an iterator(nullptr) is returned.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This method preserves the copy-on-write semantics of <c>BasicString</c>. If the internal buffer is shared a new unique buffer
        /// will be allocated before modification. When possible the method performs in-place expansion (moving trailing characters with
        /// <c>MemMove</c>) to avoid an additional allocation; otherwise a new buffer is allocated and content copied into the new storage.
        /// </para>
        /// <para>
        /// The operation may invalidate existing pointers, references and iterators into the string because the internal buffer can be
        /// replaced or modified. External synchronization is required if multiple threads may access or modify the same instance concurrently.
        /// </para>
        /// <exception cref="SystemException">Thrown when memory allocation for the expanded buffer fails. Underlying allocation helpers
        /// (for example <c>Internal::AllocateBytes</c>) will signal platform-specific errors which are propagated as exceptions.</exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("abc");
        /// // Insert three 'x' at position 1: result "axxxbc"
        /// s.Insert(1, 3, 'x');
        /// </code>
        /// </example>
        iterator insert( size_type index, size_type count, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, count, ch, padCharacter );
        }


        /// <summary>
        /// Inserts a single character into the string at the specified character index.
        /// </summary>
        /// <param name="index">
        /// Zero-based character index where the character will be inserted.
        /// If <paramref name="index"/> &lt; current length the character is inserted before the character at <paramref name="index"/>.
        /// If <paramref name="index"/> == current length the character is appended.
        /// If <paramref name="index"/> &gt; current length the string is padded with <paramref name="padCharacter"/> up to <paramref name="index"/>,
        /// then the character is written at that position.
        /// </param>
        /// <param name="ch">The character to insert.</param>
        /// <param name="padCharacter">Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to DefaultPadCharacter.</param>
        /// <returns>
        /// An iterator pointing to the inserted character within the string's internal buffer.
        /// If no insertion occurs and the string is empty the returned iterator may contain a null pointer.
        /// </returns>
        /// <remarks>
        /// This overload is a convenience wrapper that forwards to the multi-character insertion implementation
        /// with a repeat count of 1. The operation preserves copy-on-write semantics: when the internal buffer is
        /// shared a unique buffer may be allocated and the existing contents copied before the insertion.
        /// As a result, the call may allocate memory and will invalidate any existing pointers, iterators or references
        /// into the previous buffer. Use <see cref="EnsureUnique"/> prior to taking raw pointers if you must avoid allocation.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation for an expanded or unique buffer fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Insert character 'x' at index 2
        /// BasicString<char> s("abef");
        /// s.Insert(2, 'x'); // s becomes "abxef"
        /// </code>
        /// </example>
        iterator Insert( size_type index, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, 1, ch, padCharacter );
        }

        /// <summary>
        /// Alias for <see cref="Insert(size_type,CharType,CharType)"/>; inserts a single character at the specified index.
        /// </summary>
        /// <param name="index">Zero-based index where the character will be inserted. See <see cref="Insert(size_type,CharType,CharType)"/> for detailed behavior.</param>
        /// <param name="ch">The character to insert.</param>
        /// <param name="padCharacter">Character used to fill any gap when <paramref name="index"/> &gt; current length. Defaults to DefaultPadCharacter.</param>
        /// <returns>An iterator pointing to the inserted character within the string's internal buffer.</returns>
        /// <remarks>
        /// This lowercase overload forwards to the canonical <c>Insert</c> method and preserves the same semantics,
        /// copy-on-write behavior and potential allocation side-effects described there.
        /// </remarks>
        iterator insert( size_type index, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            return Insert( index, 1, ch, padCharacter );
        }

        
    private:
        size_type ToIndex( const_iterator position ) const
        {
            return static_cast< size_type >( position.ptr_ - data( ) );
        }
    public:
        /// <summary>
        /// Inserts a character sequence of the specified length at the given iterator position.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">Pointer to the source characters to insert. May be <c>nullptr</c> when <paramref name="strLength"/> is zero.</param>
        /// <param name="strLength">Number of characters to copy from <paramref name="str"/> into this string.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>
        /// An iterator pointing to the first inserted character within this string's internal buffer.
        /// </returns>
        /// <remarks>
        /// The operation preserves copy-on-write semantics: if the internal buffer is shared a unique buffer
        /// may be allocated. Overlap between <paramref name="str"/> and the current internal buffer is handled
        /// by copying the source into a temporary buffer when necessary. This function may allocate memory and
        /// invalidate existing pointers/iterators into this string.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for expanded or unique buffer fails.</exception>
        iterator Insert( const_iterator position, const CharType* str, size_type strLength, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, str, strLength, padCharacter );
        }
        
        /// <summary>
        /// Alias for <see cref="Insert(const_iterator,const CharType*,size_type,CharType)"/> with identical semantics.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">Pointer to the source characters to insert. May be <c>nullptr</c> when <paramref name="strLength"/> is zero.</param>
        /// <param name="strLength">Number of characters to copy from <paramref name="str"/> into this string.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        iterator insert( const_iterator position, const CharType* str, size_type strLength, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, str, strLength, padCharacter );
        }
        
        
        /// <summary>
        /// Inserts the contents of a contiguous container into this string at the specified iterator position.
        /// </summary>
        /// <typeparam name="StringT">A contiguous container type whose <c>value_type</c> matches this string's <c>CharType</c>.</typeparam>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">The contiguous container whose contents will be inserted.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        /// <remarks>
        /// The template is constrained to contiguous container-like types with element type equal to <c>CharType</c>.
        /// Behavior, allocation and overlap handling follow the pointer/length overload.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for expanded or unique buffer fails.</exception>
        template<ContiguousContainerLike StringT>
            requires std::is_same_v<CharType, typename StringT::value_type>
        iterator Insert( const_iterator position, const StringT& str, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, str.data( ), str.size( ), padCharacter );
        }

        /// <summary>
        /// Alias for the templated Insert overload that accepts a contiguous container-like value.
        /// </summary>
        /// <typeparam name="StringT">A contiguous container type whose <c>value_type</c> matches this string's <c>CharType</c>.</typeparam>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">The contiguous container whose contents will be inserted.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        template<ContiguousContainerLike StringT>
            requires std::is_same_v<CharType, typename StringT::value_type>
        iterator insert( const_iterator position, const StringT& str, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, str.data( ), str.size( ), padCharacter );
        }

        /// <summary>
        /// Inserts a null-terminated character sequence at the specified iterator position.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">Pointer to a null-terminated character sequence to insert. May be <c>nullptr</c>.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        /// <remarks>
        /// The length of <paramref name="str"/> is computed using <c>LengthOf</c> and the call forwards to the length-aware Insert overload.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for expanded or unique buffer fails.</exception>
        iterator Insert( const_iterator position, const CharType* str, CharType padCharacter = DefaultPadCharacter )
        {
            auto strLength = LengthOf( str );
            auto index = ToIndex( position );
            return Insert( index, str, strLength, padCharacter );
        }
        /// <summary>
        /// Alias for <see cref="Insert(const_iterator,const CharType*,CharType)"/>.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="str">Pointer to a null-terminated character sequence to insert. May be <c>nullptr</c>.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        iterator insert( const_iterator position, const CharType* str, CharType padCharacter = DefaultPadCharacter )
        {
            auto strLength = LengthOf( str );
            auto index = ToIndex( position );
            return Insert( index, str, strLength, padCharacter );
        }

        /// <summary>
        /// Inserts <paramref name="count"/> copies of <paramref name="ch"/> at the given iterator position.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="count">Number of times to insert <paramref name="ch"/>.</param>
        /// <param name="ch">Character value to insert repeatedly.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        /// <remarks>
        /// The operation preserves copy-on-write semantics and may allocate. When inserting beyond the current length
        /// the gap is filled with <paramref name="padCharacter"/> before the inserted characters are written.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for expanded or unique buffer fails.</exception>
        iterator Insert( const_iterator position, size_type count, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, count, ch, padCharacter );
        }
        /// <summary>
        /// Alias for <see cref="Insert(const_iterator,size_type,CharType,CharType)"/>.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="count">Number of times to insert <paramref name="ch"/>.</param>
        /// <param name="ch">Character value to insert repeatedly.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the first inserted character within this string's internal buffer.</returns>
        iterator insert( const_iterator position, size_type count, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, count, ch, padCharacter );
        }

        /// <summary>
        /// Inserts a single character at the specified iterator position.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="ch">Character to insert.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the inserted character within this string's internal buffer.</returns>
        /// <remarks>
        /// This overload forwards to the multi-character insertion with count set to 1.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for expanded or unique buffer fails.</exception>
        iterator Insert( const_iterator position, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, 1, ch, padCharacter );
        }

        /// <summary>
        /// Alias for <see cref="Insert(const_iterator,CharType,CharType)"/> to insert a single character.
        /// </summary>
        /// <param name="position">Iterator specifying the insertion location within this string.</param>
        /// <param name="ch">Character to insert.</param>
        /// <param name="padCharacter">Character used to pad if the insertion index is greater than the current length. Defaults to <see cref="DefaultPadCharacter"/>.</param>
        /// <returns>An iterator pointing to the inserted character within this string's internal buffer.</returns>
        iterator insert( const_iterator position, CharType ch, CharType padCharacter = DefaultPadCharacter )
        {
            auto index = ToIndex( position );
            return Insert( index, 1, ch, padCharacter );
        }


    private:
        [[nodiscard]] static bool AreEqual( const Data* first, const Data* second )
        {
            if ( first != second )
            {
                if ( first )
                {
                    if ( second )
                    {
                        if ( first->size_ == second->size_ )
                        {
                            return Internal::Compare( first->buffer_, first->size_, second->buffer_, second->size_ ) == 0;
                        }
                    }
                }
                return false;
            }
            else
            {
                return true;
            }
        }
        [[nodiscard]] static bool AreEqual( const Data* first, const CharType* second )
        {
                if ( first )
                {
                    if ( second )
                    {
                        size_type secondSize = LengthOf( second );
                        if ( first->size_ == secondSize )
                        {
                            return MemCmp( first->buffer_, second, secondSize ) == 0;
                        }
                    }
                    return false;
                }
                return second && second[0] ? false : true;
        }

        [[nodiscard]] static bool AreEqual( const CharType* first, const Data* second )
        {
            if ( second )
            {
                if ( first )
                {
                    size_type firstSize = LengthOf( first );
                    if ( second->size_ == firstSize )
                    {
                        return MemCmp( second->buffer_, first, firstSize ) == 0;
                    }
                }
                return false;
            }
            return first && first[0] ? false : true;
        }


        [[nodiscard]] static bool AreEqual( const Data* first, const CharType* second, size_type secondSize )
        {
            if ( first )
            {
                if ( second )
                {
                    if ( first->size_ == secondSize )
                    {
                        return Internal::Compare( first->buffer_, first->size_, second, secondSize ) == 0;
                    }
                }
                return false;
            }
            return second && secondSize ? false : true;
        }

        [[nodiscard]] static bool AreEqual( const CharType* first, size_type firstSize, const Data* second )
        {
            if ( second )
            {
                if ( first )
                {
                    if ( second->size_ == firstSize )
                    {
                        return Internal::Compare( first, firstSize, second->buffer_, second->size_ ) == 0;
                    }
                }
                return false;
            }
            return first && firstSize ? false : true;
        }



        [[nodiscard]] static int Compare( const Data* first, const Data* second )
        {
            if ( first != second )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::Compare( first->buffer_, first->size_, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        


        [[nodiscard]] static int ICompare( const Data* first, const Data* second )
        {
            if ( first != second )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::ICompare( first->buffer_, first->size_, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        [[nodiscard]] static bool IsNotSame( const CharType* first, const Data* second )
        {
            if ( second )
            {
                return first != second->buffer_;
            }
            else
            {
                return first && first[0] ? true : false;
            }
        }
        [[nodiscard]] static bool IsNotSame( const Data* first, const CharType* second )
        {
            if ( first )
            {
                return first->buffer_ != second;
            }
            else
            {
                return second && second[0] ? true : false;
            }
        }

        [[nodiscard]] static bool IsNotSame( const CharType* first, size_type firstLength, const Data* second )
        {
            if ( second )
            {
                return first != second->buffer_ || firstLength != second->size_;
            }
            else
            {
                return first && firstLength ? true : false;
            }
        }
        [[nodiscard]] static bool IsNotSame( const Data* first, const CharType* second, size_type secondLength )
        {
            if ( first )
            {
                return first->buffer_ != second || first->size_ != secondLength;
            }
            else
            {
                return second && secondLength ? true : false;
            }
        }



        [[nodiscard]] static int Compare( const CharType* first, const Data* second )
        {
            if ( IsNotSame( first, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::Compare( first, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        [[nodiscard]] static int Compare( const CharType* first, size_t firstLength, const Data* second )
        {
            if ( IsNotSame( first, firstLength, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::Compare( first, firstLength, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }

            
        }


        [[nodiscard]] static int ICompare( const CharType* first, const Data* second )
        {
            if ( IsNotSame( first, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::ICompare( first, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        [[nodiscard]] static int ICompare( const CharType* first, size_t firstLength, const Data* second )
        {
            if ( IsNotSame( first, firstLength, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::ICompare( first, firstLength, second->buffer_, second->size_ );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }

            
        }

        [[nodiscard]] static int Compare( const Data* first, const CharType* second )
        {
            if ( IsNotSame( first, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::Compare( first->buffer_, first->size_, second );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        [[nodiscard]] static int Compare( const Data* first, const CharType* second, size_t secondLength )
        {
            if ( IsNotSame( first, second, secondLength ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::Compare( first->buffer_, first->size_, second, secondLength );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }

            
        }


        [[nodiscard]] static int ICompare( const Data* first, const CharType* second )
        {
            if ( IsNotSame( first, second ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::ICompare( first->buffer_, first->size_, second );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
        }

        [[nodiscard]] static int ICompare( const Data* first, const CharType* second, size_t secondLength )
        {
            if ( IsNotSame( first, second, secondLength ) )
            {
                if ( first )
                {
                    if ( second )
                    {
                        return Internal::ICompare( first->buffer_, first->size_, second, secondLength );
                    }
                    else
                    {
                        return 1;
                    }
                }
                else
                {
                    return -1;
                }
            }
            else
            {
                return 0;
            }
            
        }

    public:
        /// <summary>
        /// Compares two <see cref="BasicString"/> instances.
        /// </summary>
        /// <param name="first">The left-hand operand to compare. May be empty (no internal data).</param>
        /// <param name="second">The right-hand operand to compare. May be empty (no internal data).</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if <paramref name="first"/> is found,
        /// respectively, to be less than, to match, or be greater than <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This static helper forwards to the internal buffer compare implementation and performs
        /// an efficient comparison when both objects share the same internal buffer pointer.
        /// </para>
        /// <para>
        /// The comparison uses <see cref="Internal::Compare(const CharType*, size_t, const CharType*, size_t)"/>
        /// and may rely on platform locale/flags for wide/narrow specializations where applicable.
        /// </para>
        /// <list type="bullet">
        ///   <item><description>Return &lt; 0: first &lt; second.</description></item>
        ///   <item><description>Return == 0: first == second.</description></item>
        ///   <item><description>Return &gt; 0: first &gt; second.</description></item>
        /// </list>
        /// </remarks>
        /// <exception cref="SystemException">
        /// May be thrown when underlying locale-aware comparison helper fails (for example when calling
        /// platform APIs such as CompareStringW/CompareStringA that propagate errors).
        /// </exception>
        /// <seealso cref="ICompare(const Data*,const Data*)"/>
        [[nodiscard]] static int Compare( const BasicString& first, const BasicString& second )
        {
            return Compare( first.data_, second.data_ );
        }
        /// <summary>
        /// Compares a null-terminated or pointer-length character sequence with a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to the left-hand character sequence. May be <c>nullptr</c>.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if the character sequence is found,
        /// respectively, to be less than, to match, or be greater than <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This overload detects identity cases to avoid unnecessary comparisons when the provided pointer
        /// references the same internal buffer used by <paramref name="second"/>. When the pointer differs,
        /// it forwards to the internal comparison routines.
        /// </para>
        /// <para>
        /// The function handles <c>nullptr</c> safely: a non-null pointer compares greater than a null/empty string.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="Compare(const BasicString&,const BasicString&)"/>
        [[nodiscard]] static int Compare( const CharType* first, const BasicString& second )
        {
            return Compare( first, second.data_ );
        }
        /// <summary>
        /// Compares a <see cref="BasicString"/> instance with a null-terminated or pointer-length character sequence.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">Pointer to the right-hand character sequence. May be <c>nullptr</c>.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if <paramref name="first"/> is found,
        /// respectively, to be less than, to match, or be greater than the character sequence.
        /// </returns>
        /// <remarks>
        /// This overload mirrors <see cref="Compare(const CharType*, const BasicString&)"/> and performs
        /// identity checks to decide whether to call the internal compare implementation.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="Compare(const BasicString&,const BasicString&)"/>
        [[nodiscard]] static int Compare( const BasicString& first, const CharType* second )
        {
            return Compare( first.data_, second );
        }

        /// <summary>
        /// Compares a contiguous container-like span against a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">
        /// A contiguous container-like type (for example <c>std::basic_string_view</c>,
        /// <c>std::basic_string</c> or other span-like types).
        /// </typeparam>
        /// <param name="first">The contiguous container-like value to compare. Its <c>value_type</c> must match <c>CharType</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare to.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if <paramref name="first"/> is found,
        /// respectively, to be less than, to match, or be greater than <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The template requires that <c>SpanT::value_type</c> is identical to this string's character type.
        /// The function forwards to the internal compare helper that accepts a pointer and explicit length.
        /// </para>
        /// <para>
        /// This overload performs a single-length-aware comparison and avoids creating temporary strings.
        /// </para>
        /// </remarks>
        /// <seealso cref="Compare(const BasicString&, const SpanT&)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] static int Compare( const SpanT& first, const BasicString& second )
        {
            return Compare( first.data(), first.size(), second.data_ );
        }

        /// <summary>
        /// Compares a <see cref="BasicString"/> against a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">
        /// A contiguous container-like type whose <c>value_type</c> must be identical to <c>CharType</c>.
        /// </typeparam>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare to.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if <paramref name="first"/> is found,
        /// respectively, to be less than, to match, or be greater than <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// The function delegates to the internal compare helper and validates via the template constraints
        /// that the container element type matches the string character type.
        /// </remarks>
        /// <seealso cref="Compare(const SpanT&, const BasicString&)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] static int Compare( const BasicString& first, const SpanT& second )
        {
            return Compare( first.data_, second.data(), second.size() );
        }


        /// <summary>
        /// Compares this instance with another <see cref="BasicString"/>.
        /// </summary>
        /// <param name="second">The string to compare with.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if this instance is found,
        /// respectively, to be less than, to match, or be greater than <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// This instance method simply forwards to the static <see cref="Compare(const BasicString&,const BasicString&)"/>
        /// helper and therefore inherits its behavior and performance characteristics.
        /// </remarks>
        [[nodiscard]] int Compare( const BasicString& second ) const
        {
            return Compare( data_, second.data_ );
        }

        /// <summary>
        /// Compares this instance with a raw character pointer or null-terminated character sequence.
        /// </summary>
        /// <param name="second">Pointer to the character sequence to compare. May be <c>nullptr</c>.</param>
        /// <returns>
        /// A signed integer less than, equal to, or greater than zero if this instance is found,
        /// respectively, to be less than, to match, or be greater than the pointed-to sequence.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the static compare helpers and benefits from identity checks
        /// that avoid unnecessary work when pointers reference the same internal buffer.
        /// </remarks>
        [[nodiscard]] int Compare( const CharType* second ) const
        {
            return Compare( data_, second );
        }


        /// <summary>
        /// Compares two <see cref="BasicString"/> instances using the class compare implementation.
        /// </summary>
        /// <param name="first">Left-hand operand to compare. May be empty.</param>
        /// <param name="second">Right-hand operand to compare. May be empty.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if <paramref name="first"/> &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This static helper forwards to the internal <see cref="Compare(const Data*, const Data*)"/> overload
        /// which performs efficient identity checks and delegates to locale-aware comparisons when necessary.
        /// </para>
        /// <para>
        /// The comparison may surface platform-level errors (for example when calling CompareStringW/A).
        /// Such errors propagate as exceptions from the underlying helpers (see <see cref="Internal::Compare"/>).
        /// </para>
        /// </remarks>
        /// <seealso cref="ICompare(const BasicString&, const BasicString&)"/>
        [[nodiscard]] static int compare( const BasicString& first, const BasicString& second )
        {
            return Compare( first, second );
        }
        /// <summary>
        /// Compares a raw character sequence to a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence. May be <c>nullptr</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// A negative value if the sequence &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if the sequence &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// Identity cases are detected to avoid unnecessary comparisons when the provided pointer references
        /// the same internal buffer used by <paramref name="second"/>. When the pointer differs the function
        /// delegates to the internal comparison helpers which may use locale-aware APIs.
        /// </remarks>
        /// <exception cref="SystemException">
        /// May be thrown if an underlying platform comparison routine reports an error.
        /// </exception>
        [[nodiscard]] static int compare( const CharType* first, const BasicString& second )
        {
            return Compare( first, second );
        }
        /// <summary>
        /// Compares a <see cref="BasicString"/> instance to a raw character sequence.
        /// </summary>
        /// <param name="first">The <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence. May be <c>nullptr</c>.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; the sequence,
        /// zero if equal, or a positive value if <paramref name="first"/> &gt; the sequence.
        /// </returns>
        /// <remarks>
        /// Mirrors <see cref="compare(const CharType*, const BasicString&)"/> and preserves the same identity
        /// optimizations and error propagation behavior.
        /// </remarks>
        /// <exception cref="SystemException">
        /// May be thrown if an underlying platform comparison routine reports an error.
        /// </exception>
        [[nodiscard]] static int compare( const BasicString& first, const CharType* second )
        {
            return Compare( first, second );
        }

        /// <summary>
        /// Compares this <see cref="BasicString"/> instance with another <see cref="BasicString"/>.
        /// </summary>
        /// <param name="second">The string to compare with.</param>
        /// <returns>
        /// A negative value if this instance &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if this instance &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// Instance wrapper that forwards to the static <see cref="Compare(const BasicString&, const BasicString&)"/>.
        /// Behaves consistently with other static and instance compare helpers in this class.
        /// </remarks>
        /// <exception cref="SystemException">
        /// May be thrown when underlying locale-aware comparison helpers fail.
        /// </exception>
        [[nodiscard]] int compare( const BasicString& second ) const
        {
            return Compare( second );
        }
        /// <summary>
        /// Compares this <see cref="BasicString"/> instance with a raw character sequence.
        /// </summary>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence. May be <c>nullptr</c>.</param>
        /// <returns>
        /// A negative value if this instance &lt; the sequence,
        /// zero if equal, or a positive value if this instance &gt; the sequence.
        /// </returns>
        /// <remarks>
        /// For pointer inputs that reference the internal buffer of this instance the function may
        /// detect identity and avoid additional work. Otherwise it delegates to internal comparison helpers.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown if an underlying platform comparison routine reports an error.
        /// </exception>
        [[nodiscard]] int compare( const CharType* second ) const
        {
            return Compare( second );
        }


        /// <summary>
        /// Performs a case-insensitive comparison between two <see cref="BasicString"/> instances.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> operand to compare.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> operand to compare.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; <paramref name="second"/>,
        /// zero if they are equal, or a positive value if <paramref name="first"/> &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This helper forwards the comparison to the overload that accepts internal Data pointers
        /// and performs a locale-aware, case-insensitive comparison using the library's internal
        /// comparison helpers. Identity checks are performed in the called implementation to avoid
        /// unnecessary work when both strings share the same internal buffer.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying platform comparison routine fails (for example when calling
        /// Win32 CompareStringW/CompareStringA or other platform-specific APIs).
        /// </exception>
        /// <seealso cref="Compare(const BasicString&, const BasicString&)"/>
        [[nodiscard]] static int ICompare( const BasicString& first, const BasicString& second )
        {
            return ICompare( first.data_, second.data_ );
        }
        
        /// <summary>
        /// Performs a case-insensitive comparison between a raw character pointer and a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence of the string's CharType. May be <c>nullptr</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// A negative value if the character sequence &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if the character sequence &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This overload performs identity-aware checks via the implementation that accepts a Data pointer.
        /// If the provided pointer references the same internal buffer used by <paramref name="second"/>,
        /// the comparison may be optimized to a direct equality test.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="ICompare(const BasicString&, const BasicString&)"/>
        [[nodiscard]] static int ICompare( const CharType* first, const BasicString& second )
        {
            return ICompare( first, second.data_ );
        }
        
        /// <summary>
        /// Performs a case-insensitive comparison between a <see cref="BasicString"/> and a raw character pointer.
        /// </summary>
        /// <param name="first">The <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence of the string's CharType. May be <c>nullptr</c>.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; the character sequence,
        /// zero if equal, or a positive value if <paramref name="first"/> &gt; the character sequence.
        /// </returns>
        /// <remarks>
        /// Mirrors the behavior of the other overloads and delegates to the Data-pointer accepting implementation.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="ICompare(const BasicString&, const BasicString&)"/>
        [[nodiscard]] static int ICompare( const BasicString& first, const CharType* second )
        {
            return ICompare( first.data_, second );
        }

        /// <summary>
        /// Performs a case-insensitive comparison between a contiguous container-like span and a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> must match the string's character type.</typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example a span, string_view or string).</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare to.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if <paramref name="first"/> &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This template overload is constrained to contiguous container-like types whose element type matches the BasicString character type.
        /// It forwards the call to the pointer/length based ICompare implementation to avoid creating temporaries.
        /// </para>
        /// <para>
        /// The comparison is case-insensitive and may be locale-aware depending on the underlying implementation.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="ICompare(const BasicString&, const BasicString&)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] static int ICompare( const SpanT& first, const BasicString& second )
        {
            return ICompare( first.data( ), first.size( ), second.data_ );
        }

        /// <summary>
        /// Performs a case-insensitive comparison between a <see cref="BasicString"/> and a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> must match the string's character type.</typeparam>
        /// <param name="first">The <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare to.</param>
        /// <returns>
        /// A negative value if <paramref name="first"/> &lt; <paramref name="second"/>,
        /// zero if equal, or a positive value if <paramref name="first"/> &gt; <paramref name="second"/>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This template overload is constrained to contiguous container-like types whose element type matches the BasicString character type.
        /// It forwards to the pointer/length based ICompare helper to perform the comparison without allocating intermediates.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying platform comparison routine reports an error.
        /// </exception>
        /// <seealso cref="ICompare(const BasicString&, const BasicString&)"/>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] static int ICompare( const BasicString& first, const SpanT& second )
        {
            return ICompare( first.data_, second.data( ), second.size( ) );
        }

        /// <summary>
        /// Determines whether two <see cref="BasicString"/> instances contain equal character sequences.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> operand. May be empty.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> operand. May be empty.</param>
        /// <returns>
        /// <c>true</c> if the contents of <paramref name="first"/> and <paramref name="second"/> are equal;
        /// otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// The comparison performs an identity check to avoid unnecessary work when both strings share the same
        /// internal buffer pointer, and delegates to the internal comparison helpers for content comparison.
        /// Underlying locale-aware comparison helpers may raise platform-specific exceptions which will propagate.
        /// </remarks>
        [[nodiscard]] friend bool operator == ( const BasicString& first, const BasicString& second )
        {
            return AreEqual( first.data_, second.data_ );
        }
        
        /// <summary>
        /// Determines whether a null-terminated or pointer-length character sequence is equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to the left-hand character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> operand to compare against. May be empty.</param>
        /// <returns>
        /// <c>true</c> if the character sequence pointed to by <paramref name="first"/> equals the contents of <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// If <paramref name="first"/> references the internal buffer of <paramref name="second"/>, the comparison is optimized.
        /// A non-null pointer compares greater than a null/empty string only according to the underlying comparison logic.
        /// Underlying comparison helpers may throw platform-specific exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator == ( const CharType* first, const BasicString& second )
        {
            return AreEqual( first, second.data_ );
        }
        
        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is equal to a null-terminated or pointer-length character sequence.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> operand. May be empty.</param>
        /// <param name="second">Pointer to the right-hand character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <c>true</c> if the contents of <paramref name="first"/> equal the character sequence pointed to by <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Identity checks are performed to avoid extra work when the pointer references the internal buffer of <paramref name="first"/>.
        /// Underlying comparison helpers may report errors which propagate as exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator == ( const BasicString& first, const CharType* second )
        {
            return AreEqual( first.data_, second );
        }

        /// <summary>
        /// Determines whether a contiguous container-like span is equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">The contiguous container-like type whose <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>).</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// <c>true</c> if the sequence represented by <paramref name="first"/> is equal to the contents of <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This overload is constrained to contiguous container-like types whose element type equals the string character type.
        /// It performs a length-aware comparison and forwards to the internal helpers to avoid creating temporaries.
        /// Underlying comparison helpers may throw platform-specific exceptions.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator == ( const SpanT& first, const BasicString& second )
        {
            return AreEqual( first.data(), first.size(), second.data_ );
        }
        
        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is equal to a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">The contiguous container-like type whose <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <param name="first">The <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>).</param>
        /// <returns>
        /// <c>true</c> if the contents of <paramref name="first"/> equal the sequence represented by <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the internal comparison helper that accepts a pointer and explicit length for an efficient length-aware comparison.
        /// The template constraint enforces element-type compatibility at compile time.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator == ( const BasicString& first, const SpanT& second )
        {
            return AreEqual( first.data_, second.data( ), second.size() );
        }


        /// <summary>
        /// Determines whether the left-hand <see cref="BasicString"/> is less than or equal to the right-hand <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Left-hand operand to compare. May be empty.</param>
        /// <param name="second">Right-hand operand to compare. May be empty.</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is less than or equal to <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This friend operator forwards to the class <see cref="Compare(const BasicString&, const BasicString&)"/> helper,
        /// which performs identity-aware and length-aware comparison. Platform-specific comparison helpers may be used
        /// for locale-aware behavior when applicable.
        /// </remarks>
        [[nodiscard]] friend bool operator <= ( const BasicString& first, const BasicString& second )
        {
            return Compare( first, second ) <= 0;
        }
        /// <summary>
        /// Determines whether the left-hand raw character pointer sequence is less than or equal to the given <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// <c>true</c> if the sequence pointed to by <paramref name="first"/> is less than or equal to <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This overload performs identity checks and delegates to the internal comparison helpers to avoid unnecessary work
        /// when the provided pointer references the same internal buffer as <paramref name="second"/>.
        /// </remarks>
        [[nodiscard]] friend bool operator <= ( const CharType* first, const BasicString& second )
        {
            return Compare( first, second ) <= 0;
        }
        
        /// <summary>
        /// Determines whether the <see cref="BasicString"/> is less than or equal to the given raw character pointer sequence.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is less than or equal to the sequence pointed to by <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Mirrors the behavior of the pointer/BasicString overload and delegates to the class comparison helpers.
        /// Identity cases are detected to optimize comparisons when possible.
        /// </remarks>
        [[nodiscard]] friend bool operator <= ( const BasicString& first, const CharType* second )
        {
            return Compare( first, second ) <= 0;
        }

        /// <summary>
        /// Determines whether a contiguous container-like span is less than or equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">
        /// A contiguous container-like type whose <c>value_type</c> is the same as this string's <c>CharType</c>.
        /// The template constraint is enforced by the <c>requires</c> clause on the declaration.
        /// </typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>).</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// <c>true</c> if the sequence represented by <paramref name="first"/> is less than or equal to <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This template overload performs a length-aware comparison by forwarding the pointer and explicit length
        /// to the internal compare helper to avoid creating temporaries. The function requires element-type compatibility.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator <= ( const SpanT& first, const BasicString& second )
        {
            return Compare( first.data( ), first.size( ), second.data_ ) <= 0;
        }
        
        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is less than or equal to a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">
        /// A contiguous container-like type whose <c>value_type</c> is the same as this string's <c>CharType</c>.
        /// </typeparam>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>).</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is less than or equal to the sequence represented by <paramref name="second"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This overload delegates to the internal compare helper that accepts a Data pointer and explicit length,
        /// enforcing element-type compatibility via the template constraints.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator <= ( const BasicString& first, const SpanT& second )
        {
            return Compare( first.data_, second.data( ), second.size( ) ) <= 0;
        }


        /// <summary>
        /// Determines whether the left-hand <see cref="BasicString"/> is greater than or equal to the right-hand <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">The left-hand operand to compare. May be empty.</param>
        /// <param name="second">The right-hand operand to compare. May be empty.</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is greater than or equal to <paramref name="second"/> according to the
        /// class lexicographic comparison semantics; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This friend operator forwards to <see cref="Compare(const BasicString&, const BasicString&)"/> which performs
        /// identity-aware and length-aware comparison. Underlying locale-aware comparison helpers may propagate exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator >= ( const BasicString& first, const BasicString& second )
        {
            return Compare( first, second ) >= 0;
        }
        
        /// <summary>
        /// Determines whether a raw character sequence is greater than or equal to the given <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> operand to compare against.</param>
        /// <returns>
        /// <c>true</c> if the character sequence pointed to by <paramref name="first"/> is greater than or equal to
        /// <paramref name="second"/> according to the class comparison semantics; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Identity checks are performed by the underlying comparison implementations to avoid unnecessary work
        /// when the pointer references the same internal buffer as <paramref name="second"/>. Exceptions from
        /// underlying compare helpers may propagate.
        /// </remarks>
        [[nodiscard]] friend bool operator >= ( const CharType* first, const BasicString& second )
        {
            return Compare( first, second ) >= 0;
        }
        /// <summary>
        /// Determines whether the left-hand <see cref="BasicString"/> is greater than or equal to a raw character sequence.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> operand to compare. May be empty.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is greater than or equal to the character sequence pointed to by
        /// <paramref name="second"/> according to the class comparison semantics; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Mirrors the behavior of the pointer/BasicString overload and performs identity-aware checks when possible.
        /// Underlying locale-aware comparison helpers may propagate exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator >= ( const BasicString& first, const CharType* second )
        {
            return Compare( first, second ) >= 0;
        }

        /// <summary>
        /// Determines whether a contiguous container-like span is greater than or equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// <c>true</c> if the sequence represented by <paramref name="first"/> is greater than or equal to <paramref name="second"/>;
        /// otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// The template constraint enforces element-type compatibility at compile time. The comparison forwards to the
        /// length-aware compare helper that accepts a pointer and explicit length to avoid creating temporaries.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator >= ( const SpanT& first, const BasicString& second )
        {
            return Compare( first.data( ), first.size( ), second.data_ ) >= 0;
        }
        
        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is greater than or equal to a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> must match <c>CharType</c>.</typeparam>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <returns>
        /// <c>true</c> if <paramref name="first"/> is greater than or equal to the sequence represented by <paramref name="second"/>;
        /// otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// The overload forwards to the internal compare helper that accepts a Data pointer and explicit length and
        /// enforces element-type compatibility via the template constraints.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator >= ( const BasicString& first, const SpanT& second )
        {
            return Compare( first.data_, second.data( ), second.size( ) ) >= 0;
        }


        /// <summary>
        /// Performs a lexicographic comparison between two <see cref="BasicString"/> instances.
        /// </summary>
        /// <param name="first">Left-hand operand to compare. May be empty.</param>
        /// <param name="second">Right-hand operand to compare. May be empty.</param>
        /// <returns>
        /// <see langword="true"/> when the contents of <paramref name="first"/> are lexicographically
        /// less than the contents of <paramref name="second"/>; otherwise <see langword="false"/>.
        /// </returns>
        /// <remarks>
        /// This function forwards to <see cref="Compare(const BasicString&, const BasicString&)"/> which
        /// performs efficient identity-aware comparison. Underlying locale-aware comparison helpers may
        /// propagate exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator < ( const BasicString& first, const BasicString& second )
        {
            return Compare( first, second ) < 0;
        }
        /// <summary>
        /// Performs a lexicographic comparison between a raw character sequence and a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against. May be empty.</param>
        /// <returns>
        /// <see langword="true"/> when the character sequence pointed to by <paramref name="first"/> is
        /// lexicographically less than the contents of <paramref name="second"/>; otherwise <see langword="false"/>.
        /// </returns>
        /// <remarks>
        /// The implementation performs identity checks to avoid unnecessary comparisons when
        /// <paramref name="first"/> references the internal buffer of <paramref name="second"/>.
        /// </remarks>
        [[nodiscard]] friend bool operator < ( const CharType* first, const BasicString& second )
        {
            return Compare( first, second ) < 0;
        }
        /// <summary>
        /// Performs a lexicographic comparison between a <see cref="BasicString"/> and a raw character sequence.
        /// </summary>
        /// <param name="first">The <see cref="BasicString"/> instance to compare. May be empty.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <see langword="true"/> when the contents of <paramref name="first"/> are lexicographically
        /// less than the character sequence pointed to by <paramref name="second"/>; otherwise <see langword="false"/>.
        /// </returns>
        /// <remarks>
        /// Mirrors the pointer/BasicString overload and performs identity-aware checks for optimization.
        /// </remarks>
        [[nodiscard]] friend bool operator < ( const BasicString& first, const CharType* second )
        {
            return Compare( first, second ) < 0;
        }

        /// <summary>
        /// Performs a lexicographic comparison between a contiguous container-like span and a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> matches <c>CharType</c>.</typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns>
        /// <see langword="true"/> when the sequence represented by <paramref name="first"/> is lexicographically
        /// less than the contents of <paramref name="second"/>; otherwise <see langword="false"/>.
        /// </returns>
        /// <remarks>
        /// The template is constrained to contiguous container-like types with an element type identical to <c>CharType</c>.
        /// The comparison forwards to the pointer/length compare helper to avoid temporaries.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator < ( const SpanT & first, const BasicString & second )
        {
            return Compare( first.data( ), first.size( ), second.data_ ) < 0;
        }
        
        /// <summary>
        /// Performs a lexicographic comparison between a <see cref="BasicString"/> and a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> matches <c>CharType</c>.</typeparam>
        /// <param name="first">The <see cref="BasicString"/> instance to compare. May be empty.</param>
        /// <param name="second">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <returns>
        /// <see langword="true"/> when the contents of <paramref name="first"/> are lexicographically less than the sequence
        /// represented by <paramref name="second"/>; otherwise <see langword="false"/>.
        /// </returns>
        /// <remarks>
        /// For efficiency this overload forwards to the Data-pointer + length compare helper and enforces
        /// element-type compatibility via the template constraint.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator < ( const BasicString & first, const SpanT & second )
        {
            return Compare( first.data_, second.data( ), second.size( ) ) < 0;
        }

        /// <summary>
        /// Performs a lexicographic greater-than comparison between two <see cref="BasicString"/> instances.
        /// </summary>
        /// <param name="first">Left-hand operand to compare. May be empty.</param>
        /// <param name="second">Right-hand operand to compare. May be empty.</param>
        /// <returns><see langword="true"/> when <paramref name="first"/> is lexicographically greater than <paramref name="second"/>; otherwise <see langword="false"/>.</returns>
        /// <remarks>
        /// This friend operator forwards to <see cref="Compare(const BasicString&, const BasicString&)"/> which performs
        /// identity-aware and length-aware comparison. Underlying locale-aware comparison helpers may propagate exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator > ( const BasicString& first, const BasicString& second )
        {
            return Compare( first, second ) > 0;
        }
        /// <summary>
        /// Performs a lexicographic greater-than comparison between a raw character pointer and a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <param name="second">The right-hand <see cref="BasicString"/> instance to compare against. May be empty.</param>
        /// <returns><see langword="true"/> when the character sequence pointed to by <paramref name="first"/> is lexicographically greater than <paramref name="second"/>; otherwise <see langword="false"/>.</returns>
        /// <remarks>
        /// Identity checks are performed by the underlying compare implementations to avoid unnecessary work
        /// when the pointer references the same internal buffer as <paramref name="second"/>. Exceptions from
        /// underlying compare helpers may propagate.
        /// </remarks>
        [[nodiscard]] friend bool operator > ( const CharType* first, const BasicString& second )
        {
            return Compare( first, second ) > 0;
        }
        
        /// <summary>
        /// Performs a lexicographic greater-than comparison between a <see cref="BasicString"/> and a raw character pointer.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare. May be empty.</param>
        /// <param name="second">Pointer to a null-terminated or length-aware character sequence of type <c>CharType</c>. May be <c>nullptr</c>.</param>
        /// <returns><see langword="true"/> when <paramref name="first"/> is lexicographically greater than the character sequence pointed to by <paramref name="second"/>; otherwise <see langword="false"/>.</returns>
        /// <remarks>
        /// Mirrors the pointer/BasicString overload and performs identity-aware checks for optimization.
        /// Underlying locale-aware comparison helpers may propagate exceptions.
        /// </remarks>
        [[nodiscard]] friend bool operator > ( const BasicString& first, const CharType* second )
        {
            return Compare( first, second ) > 0;
        }

        /// <summary>
        /// Performs a lexicographic greater-than comparison between a contiguous container-like span and a <see cref="BasicString"/>.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> matches <c>CharType</c>.</typeparam>
        /// <param name="first">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns><see langword="true"/> when the sequence represented by <paramref name="first"/> is lexicographically greater than <paramref name="second"/>; otherwise <see langword="false"/>.</returns>
        /// <remarks>
        /// This template overload is constrained to contiguous container-like types with an element type identical to <c>CharType</c>.
        /// The comparison forwards to the pointer/length compare helper to avoid creating temporaries.
        /// Underlying comparison helpers may throw platform-specific exceptions.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator > ( const SpanT& first, const BasicString& second )
        {
            return Compare( first.data( ), first.size( ), second.data_ ) > 0;
        }
        /// <summary>
        /// Performs a lexicographic greater-than comparison between a <see cref="BasicString"/> and a contiguous container-like span.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> matches <c>CharType</c>.</typeparam>
        /// <param name="first">The <see cref="BasicString"/> instance to compare. May be empty.</param>
        /// <param name="second">The contiguous container-like value to compare (for example a span or string_view).</param>
        /// <returns><see langword="true"/> when <paramref name="first"/> is lexicographically greater than the sequence represented by <paramref name="second"/>; otherwise <see langword="false"/>.</returns>
        /// <remarks>
        /// For efficiency this overload forwards to the Data-pointer + length compare helper and enforces
        /// element-type compatibility via the template constraint. Underlying comparison helpers may propagate exceptions.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator > ( const BasicString& first, const SpanT& second )
        {
            return Compare( first.data_, second.data( ), second.size( ) ) > 0;
        }

        /// <summary>
        /// Determines whether two <see cref="BasicString"/> instances contain different character sequences.
        /// </summary>
        /// <param name="first">Left-hand operand. May be empty.</param>
        /// <param name="second">Right-hand operand. May be empty.</param>
        /// <returns><c>true</c> when the contents differ; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Performs an identity-aware check and delegates to the internal comparison helper when required.
        /// </remarks>
        [[nodiscard]] friend bool operator != ( const BasicString& first, const BasicString& second )
        {
            return AreEqual( first.data_, second.data_ ) == false;
        }
        /// <summary>
        /// Determines whether a raw character sequence is not equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">Pointer to the left-hand character sequence. May be <c>nullptr</c>.</param>
        /// <param name="second">Right-hand <see cref="BasicString"/> operand to compare against.</param>
        /// <returns><c>true</c> when the character sequence differs from <paramref name="second"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The implementation performs an identity-aware optimization when the provided pointer references
        /// the same internal buffer used by <paramref name="second"/>.
        /// </remarks>
        [[nodiscard]] friend bool operator != ( const CharType* first, const BasicString& second )
        {
            return AreEqual( first, second.data_ ) == false;
        }
        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is not equal to a raw character sequence.
        /// </summary>
        /// <param name="first">Left-hand <see cref="BasicString"/> operand to compare. May be empty.</param>
        /// <param name="second">Pointer to the right-hand character sequence. May be <c>nullptr</c>.</param>
        /// <returns><c>true</c> when the contents of <paramref name="first"/> differ from <paramref name="second"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The implementation performs an identity-aware optimization when the provided pointer references
        /// the same internal buffer used by <paramref name="first"/>.
        /// </remarks>
        [[nodiscard]] friend bool operator != ( const BasicString& first, const CharType* second )
        {
            return AreEqual( first.data_, second ) == false;
        }


        /// <summary>
        /// Determines whether a contiguous container-like span is not equal to a <see cref="BasicString"/>.
        /// </summary>
        /// <param name="first">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>). Its element type must match <c>CharType</c>.</param>
        /// <param name="second">The <see cref="BasicString"/> instance to compare against.</param>
        /// <returns><c>true</c> when the contents of <paramref name="first"/> differ from <paramref name="second"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This overload performs a length-aware comparison by forwarding pointer and size to the internal helpers.
        /// The template is constrained to contiguous containers whose <c>value_type</c> equals <c>CharType</c>.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator != ( const SpanT& first, const BasicString& second )
        {
            return AreEqual( first.data( ), first.size( ), second.data_ ) == false;
        }

        /// <summary>
        /// Determines whether a <see cref="BasicString"/> is not equal to a contiguous container-like span.
        /// </summary>
        /// <param name="first">The left-hand <see cref="BasicString"/> instance to compare.</param>
        /// <param name="second">The contiguous container-like value to compare (for example <c>std::basic_string_view</c>). Its element type must match <c>CharType</c>.</param>
        /// <returns><c>true</c> when the contents of <paramref name="first"/> differ from <paramref name="second"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This overload forwards to the internal length-aware comparison helper to avoid allocating temporaries.
        /// The template constraint enforces element-type compatibility at compile time.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type >, CharType >
        [[nodiscard]] friend bool operator != ( const BasicString& first, const SpanT& second )
        {
            return AreEqual( first.data_, second.data( ), second.size( ) ) == false;
        }

        /// <summary>
        /// Finds the first occurrence of the specified character in the string.
        /// </summary>
        /// <param name="c">The character to locate. The search is performed from the beginning of the string.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <c>BasicString::npos</c>.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) in the length of the string where n is the number of characters stored.
        /// - If the string is empty the function returns <c>npos</c>.
        /// - The search uses the repository helper <c>MemChr</c> for efficient memory scanning.
        /// - This method does not allocate memory and does not throw exceptions.
        /// - Thread-safety: safe to call concurrently with other const operations. If other threads modify the string concurrently,
        ///   external synchronization is required.
        /// </remarks>
        [[nodiscard]] size_type IndexOf( CharType c ) const
        {
            if ( data_ )
            {
                auto first = data_->buffer_;
                auto last = data_->buffer_ + data_->size_;
                auto result = std::ranges::find( first, last, c );
                if ( result != last )
                {
                    return static_cast<size_type>( result - first );
                }
            }
            return npos;
            
            /*
            if ( data_ )
            {
                auto* foundAt = MemChr( data_->buffer_, c, data_->size_ );
                return foundAt ? foundAt - data_->buffer_ : npos;
            }
            else
            {
                return npos;
            }
            */
        }

        /// <summary>
        /// Finds the first occurrence of the specified character using a case-insensitive search.
        /// </summary>
        /// <param name="c">The character to locate in the string. The search is performed from the beginning of the string.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <c>BasicString::npos</c>.
        /// </returns>
        /// <remarks>
        /// This method performs a case-insensitive search using the repository helper <c>MemIChr</c> which
        /// scans the underlying character buffer. The operation does not allocate heap memory and runs in
        /// O(n) time where n is the string length. It is safe to call concurrently with other const operations;
        /// if other threads mutate the same string instance external synchronization is required.
        /// When the string is empty the function returns <c>npos</c>.
        /// </remarks>
        [[nodiscard]] size_type IIndexOf( CharType c ) const
        {
            if ( data_ )
            {
                auto* foundAt = MemIChr( data_->buffer_, c, data_->size_ );
                return foundAt ? foundAt - data_->buffer_ : npos;
            }
            else
            {
                return npos;
            }
        }



        /// <summary>
        /// Finds the first occurrence of the specified character in the string.
        /// </summary>
        /// <param name="c">The character to locate. The search is performed from the beginning of the string.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// This member is a thin wrapper around <see cref="IndexOf(CharType)"/> and preserves its complexity and
        /// semantics (linear scan, O(n) time). The method is const and does not modify the string. The result is
        /// valid while the string is not modified or destroyed. Use <see cref="IIndexOf(CharType)"/> for a
        /// case-insensitive search.
        /// </remarks>
        [[nodiscard]] size_type find_first_of( CharType c ) const
        {
            return IndexOf( c );
        }

        /// <summary>
        /// Finds the first occurrence of the specified character in the string.
        /// </summary>
        /// <param name="c">The character to locate. The search is performed from the beginning of the string.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// Alias for <see cref="find_first_of(CharType)"/> / <see cref="IndexOf(CharType)"/> provided for API compatibility
        /// with standard container naming. Complexity is O(n). This overload is const and does not allocate or throw.
        /// </remarks>
        [[nodiscard]] size_type find( CharType c ) const
        {
            return IndexOf( c );
        }

        
        /// <summary>
        /// Finds the first occurrence of any character from a provided character set within the string,
        /// starting the search at the specified index.
        /// </summary>
        /// <param name="searchChars">Pointer to an array of characters to search for. May be nullptr if numberOfSearchChars is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the array pointed to by <paramref name="searchChars"/>.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. If greater than or equal to the string length the function returns <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <c>BasicString::npos</c> when no matching character is found or when input conditions (empty buffer / invalid start) prevent searching.
        /// </returns>
        /// <remarks>
        /// - The search is performed over the active character buffer owned by this BasicString instance starting at <paramref name="start"/>.
        /// - When <paramref name="numberOfSearchChars"/> equals 1 an optimized memory search (<c>MemChr</c>) is used for performance.
        /// - Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>. The single-character optimization is O(N).
        /// - The function does not throw; it returns <c>npos</c> to indicate not-found or invalid start conditions. It performs no allocations and does not modify the string.
        /// - Thread-safety: safe to call concurrently with other const operations. If other threads mutate the same instance concurrently external synchronization is required.
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyOf( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( data_ && searchChars && numberOfSearchChars )
            {
                // Validate start to avoid undefined behavior from pointer arithmetic beyond the buffer.
                if ( start >= data_->size_ )
                {
                    return npos;
                }
                auto ptr = data_->buffer_ + start;
                auto endPtr = data_->buffer_ + data_->size_;
                if ( numberOfSearchChars == 1 && ptr < endPtr )
                {
                    auto p = MemChr( ptr, *searchChars, static_cast<size_type>( endPtr - ptr ) );
                    if ( p )
                    {
                        return static_cast<size_type>( p - data_->buffer_ );
                    }
                }
                else
                {
                    auto searchEndPtr = searchChars + numberOfSearchChars;

                    while ( ptr < endPtr )
                    {
                        auto searchPtr = searchChars;
                        while ( searchPtr < searchEndPtr )
                        {
                            if ( *ptr == *searchPtr )
                            {
                                return static_cast<size_type>( ptr - data_->buffer_ );
                            }
                            searchPtr++;
                        }
                        ptr++;
                    }
                }
            }
            return npos;
        }

        /// <summary>
        /// Finds the first occurrence of any character from the provided character set starting at the specified index.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters to search for. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. If greater than or equal to the string length the function returns <c>npos</c>.</param>
        /// <param name="numberOfSearchChars">Number of characters in the array pointed to by <paramref name="searchChars"/>. When equal to 1 an optimized memory scan is used.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// - Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// - When <paramref name="numberOfSearchChars"/> == 1 the implementation uses an optimized memory search (<c>MemChr</c>) for performance.
        /// - The function performs no heap allocation and does not throw exceptions.
        /// - Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads mutate the same instance.
        /// </remarks>
        [[nodiscard]] size_type find_first_of( const CharType* searchChars, size_type start, size_type numberOfSearchChars ) const
        {
            return IndexOfAnyOf( searchChars, numberOfSearchChars, start );
        }


        /// <summary>
        /// Finds the first occurrence of any character from a provided character set using a case-insensitive search.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters to search for. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the array pointed to by <paramref name="searchChars"/>.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. If greater than or equal to the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any element of <paramref name="searchChars"/>,
        /// comparing characters case-insensitively. Returns <see cref="BasicString::npos"/> when no matching character is found
        /// or when input conditions prevent searching (for example: empty string, null search set, or invalid start).
        /// </returns>
        /// <remarks>
        /// <para>
        /// This method performs a case-insensitive scan of the underlying character buffer beginning at <paramref name="start"/>.
        /// It implements a single-character optimization that uses <c>MemIChr</c> for O(n) performance when
        /// <paramref name="numberOfSearchChars"/> == 1. For larger search sets the routine precomputes an uppercase copy
        /// of the search characters (using <c>Core::ToUpper</c>) into a small temporary buffer (<c>boost::container::small_vector</c>)
        /// to avoid repeated per-character conversions and reduce allocations for small sets.
        /// </para>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// the single - character case is O( N ).
        /// </para>
        /// <para>
        /// Thread-safety: this member is const and safe to call concurrently with other const operations on the same
        /// BasicString instance. If other threads mutate the same instance concurrently, external synchronization is required.
        /// </para>
        /// <para>
        /// This method does not throw on normal use. It uses only stack/automatic storage or small_vector for small search sets;
        /// no heap allocation is performed for the single-character optimized path. Behavior relies on the repository memory
        /// helpers such as <c>MemIChr</c> and character conversion helpers in <c>Core</c>.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyOf( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( !data_ || !searchChars || numberOfSearchChars == 0 )
            {
                return npos;
            }

            const size_type dataSize = data_->size_;
            if ( dataSize == 0 || start >= dataSize )
            {
                return npos;
            }

            const CharType* ptr = data_->buffer_ + start;
            const CharType* endPtr = data_->buffer_ + dataSize;
            const size_type remaining = dataSize - start;

            // Single-character optimization (case-insensitive scan)
            if ( numberOfSearchChars == 1 )
            {
                auto p = MemIChr( ptr, *searchChars, remaining );
                if ( p )
                {
                    return static_cast<size_type>( p - data_->buffer_ );
                }
                return npos;
            }

            // Precompute uppercase form of search set to avoid repeated conversions.
            // Use small_vector as in the codebase to avoid heap for small sets.
            boost::container::small_vector<CharType, 32> searchUpper;
            searchUpper.reserve( numberOfSearchChars );
            for ( size_type i = 0; i < numberOfSearchChars; ++i )
            {
                // If CharType == char, ensure safe cast if Core::ToUpper uses ctype functions internally.
                searchUpper.push_back( Core::ToUpper( searchChars[ i ] ) );
            }

            while ( ptr < endPtr )
            {
                // convert current char once
                CharType c = Core::ToUpper( *ptr );
                for ( auto const& sc : searchUpper )
                {
                    if ( c == sc )
                    {
                        return static_cast<size_type>( ptr - data_->buffer_ );
                    }
                }
                ++ptr;
            }

            return npos;
        }


        /// <summary>
        /// Finds the first occurrence of any character from the specified set represented by another BasicString.
        /// </summary>
        /// <param name="searchChars">A BasicString whose characters form the set to search for. May be empty.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any character from <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based implementation for efficiency when the search set has direct access
        /// to its internal buffer. Complexity is O(N * M) in the worst case where N is the number of characters examined in this string
        /// and M is the size of the search set; a single-character search in the underlying implementation is optimized to O(N).
        /// The method does not allocate and is safe to call concurrently with other const operations. If this instance is empty the method returns <see cref="BasicString::npos"/>.
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyOf( const BasicString<CharType>& searchChars, size_type start = 0 ) const
        {
            const auto* searchData = searchChars.data_;
            if ( searchData )
            {
                return IndexOfAnyOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the first occurrence of any character from the provided contiguous container-like search set.
        /// </summary>
        /// <param name="searchChars">A contiguous container-like object (for example a span or string_view) whose element type equals CharType. The container's elements form the search set.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// This templated overload performs a length-aware search by forwarding the container's data pointer and size
        /// to the pointer/length based implementation to avoid creating temporaries. Complexity is O(N * M) in the worst case.
        /// The function is constrained to contiguous container-like types whose element type matches this string's character type.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>,CharType>
        [[nodiscard]] size_type IndexOfAnyOf( const SpanT& searchChars, size_type start = 0 ) const
        {
            return IndexOfAnyOf( searchChars.data(), searchChars.size(), start );
        }

        /// <summary>
        /// Finds the first occurrence (case-insensitive) of any character contained in <paramref name="searchChars"/> starting at <paramref name="start"/>.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString{CharType}"/> whose characters form the search set. May be empty.</param>
        /// <param name="start">Zero-based index at which to start the search. If greater than or equal to the string length the function returns <see cref="BasicString::npos"/>.</param>
        /// <returns>The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.</returns>
        /// <remarks>
        /// This overload forwards directly to the pointer/length based implementation for efficiency when the search set exposes an internal buffer.
        /// The operation is case-insensitive and does not allocate memory. It is safe to call concurrently with other const operations on the same string;
        /// external synchronization is required if other threads may mutate the same instance concurrently.
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyOf( const BasicString<CharType>& searchChars, size_type start = 0 ) const
        {
            const auto* searchData = searchChars.data_;
            if ( searchData )
            {
                return IIndexOfAnyOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the first occurrence (case-insensitive) of any character contained in the provided contiguous container starting at <paramref name="start"/>.
        /// </summary>
        /// <param name="searchChars">A contiguous container-like object (for example <c>std::basic_string_view</c>) whose element type matches this string's character type. The container's elements form the search set.</param>
        /// <param name="start">Zero-based index at which to start the search. If greater than or equal to the string length the function returns <see cref="BasicString::npos"/>.</param>
        /// <returns>The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.</returns>
        /// <remarks>
        /// This templated overload is constrained to contiguous container-like types whose element type equals the string character type.
        /// It forwards to the pointer/length based case-insensitive search to avoid allocating temporaries. Complexity is O(N * M) in the worst case,
        /// where N is the number of characters examined and M is the size of the search set. For single-character search sets an optimized O(N) path is used.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type IIndexOfAnyOf( const SpanT& searchChars, size_type start = 0 ) const
        {
            return IIndexOfAnyOf( searchChars.data( ), searchChars.size( ), start );
        }


        /// <summary>
        /// Finds the first occurrence of any character from the provided character array starting at the specified index.
        /// </summary>
        /// <param name="searchChars">Pointer to an array of characters to search for. May be <c>nullptr</c> or point to an empty sequence; when empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. Defaults to <c>0</c>. If <paramref name="start"/> is greater than or equal to the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is the number of search characters.
        /// An optimized O(N) path is used when <paramref name="searchChars"/> contains exactly one character.
        /// The method performs no heap allocations and is safe to call concurrently with other const operations. If other threads
        /// mutate the same string instance concurrently, external synchronization is required.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Find first of 'a','b' starting at index 0
        /// auto idx = s.IndexOfAnyOf( charsArray, 2, 0 );
        /// </code>
        /// </example>
        [[nodiscard]] size_type IndexOfAnyOf( const CharType* searchChars, size_type start = 0 ) const
        {
            size_type length = LengthOf( searchChars );
            if ( length )
            {
                return IndexOfAnyOf( searchChars, length, start );
            }
            return npos;
        }


        /// <summary>
        /// Finds the first occurrence of any character from the provided null-terminated character sequence starting at the specified index.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated character sequence to search for. May be <c>nullptr</c> or point to an empty string; when empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. Defaults to <c>0</c>.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that equals any character in <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no match is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// This function is a thin wrapper around <see cref="IndexOfAnyOf(const CharType*, size_type, size_type)"/> and preserves its
        /// performance/behavior characteristics (including the single-character optimization and non-allocating behavior).
        /// </remarks>
        [[nodiscard]] size_type find_first_of( const CharType* searchChars, size_type start = 0 ) const
        {
            return IndexOfAnyOf( searchChars, start );
        }

        /// <summary>
        /// Finds the first occurrence (case-insensitive) of any character from a null-terminated search set
        /// starting at the specified index in this string.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters to search for. May be <c>nullptr</c>.</param>
        /// <param name="start">
        /// Zero-based index in this string at which to start the search. If <paramref name="start"/>
        /// is greater than or equal to the string length the function returns <see cref="npos"/>.
        /// </param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of the provided <paramref name="searchChars"/> using <c>LengthOf</c>
        /// and delegates to the length-aware case-insensitive search (<c>IIndexOfAnyOf(..., size)</c>).
        /// The search is performed case-insensitively and does not allocate memory in the single-character
        /// fast-path; for larger search sets a small temporary buffer may be used by the length-aware overload.
        /// Complexity is O(N * M) in the worst case where N is the number of characters examined and M is the
        /// number of search characters; single-character searches are O(N).
        /// This method is safe to call from multiple threads concurrently for read-only access. It does not
        /// throw under normal operation (no heap allocation is required for the fast-path and length computation).
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyOf( const CharType* searchChars, size_type start = 0 ) const
        {
            size_type length = LengthOf( searchChars );
            if ( length )
            {
                return IIndexOfAnyOf( searchChars, length, start );
            }
            return npos;
        }
    private:
        static bool Contains( const CharType* buffer, size_type bufferLength, CharType value )
        {
            return MemChr( buffer, value, bufferLength ) != nullptr;
        }
        static bool IContains( const CharType* buffer, size_type bufferLength, CharType value )
        {
            return MemIChr( buffer, value, bufferLength ) != nullptr;
        }
    public:

        /// <summary>
        /// Determines whether the string contains the specified character.
        /// </summary>
        /// <param name="value">
        /// The character to search for.
        /// </param>
        /// <returns>
        /// True when the character occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool Contains( CharType value ) const
        {
            return IndexOf( value ) != npos;
        }

        /// <summary>
        /// Determines whether the string contains the specified character buffer.
        /// </summary>
        /// <param name="buffer">
        /// The character buffer to search for. May be nullptr only when bufferLength is zero.
        /// </param>
        /// <param name="bufferLength">
        /// The number of characters in the buffer.
        /// </param>
        /// <returns>
        /// True when the buffer occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool Contains( const CharType* buffer, size_type bufferLength ) const
        {
            if ( !buffer )
            {
                return bufferLength == 0;
            }
            return IndexOf( buffer, bufferLength, 0 ) != npos;
        }

        /// <summary>
        /// Determines whether the string contains the specified null-terminated character sequence.
        /// </summary>
        /// <param name="buffer">
        /// The null-terminated sequence to search for. A nullptr is treated as an empty sequence.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool Contains( const CharType* buffer ) const
        {
            return IndexOf( buffer ) != npos;
        }

        /// <summary>
        /// Determines whether the string contains the specified BasicString sequence.
        /// </summary>
        /// <param name="value">
        /// The BasicString sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool Contains( const BasicString& value ) const
        {
            return Contains( value.c_str( ), value.size( ) );
        }

        /// <summary>
        /// Determines whether the string contains the specified standard string sequence.
        /// </summary>
        /// <typeparam name="Traits">
        /// The character traits used by the standard string.
        /// </typeparam>
        /// <typeparam name="Allocator">
        /// The allocator used by the standard string.
        /// </typeparam>
        /// <param name="value">
        /// The standard string sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        template<typename Traits, typename Allocator>
        [[nodiscard]] bool Contains( const std::basic_string<CharType, Traits, Allocator>& value ) const
        {
            return Contains( value.data( ), value.size( ) );
        }

        /// <summary>
        /// Determines whether the string contains the specified standard string-view sequence.
        /// </summary>
        /// <typeparam name="Traits">
        /// The character traits used by the string view.
        /// </typeparam>
        /// <param name="value">
        /// The string-view sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        template<typename Traits>
        [[nodiscard]] bool Contains( std::basic_string_view<CharType, Traits> value ) const
        {
            return Contains( value.data( ), value.size( ) );
        }

        /// <summary>
        /// Determines whether the string contains the specified character.
        /// </summary>
        /// <param name="value">
        /// The character to search for.
        /// </param>
        /// <returns>
        /// True when the character occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool contains( CharType value ) const
        {
            return Contains( value );
        }

        /// <summary>
        /// Determines whether the string contains the specified character buffer.
        /// </summary>
        /// <param name="buffer">
        /// The character buffer to search for. May be nullptr only when bufferLength is zero.
        /// </param>
        /// <param name="bufferLength">
        /// The number of characters in the buffer.
        /// </param>
        /// <returns>
        /// True when the buffer occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool contains( const CharType* buffer, size_type bufferLength ) const
        {
            return Contains( buffer, bufferLength );
        }

        /// <summary>
        /// Determines whether the string contains the specified null-terminated character sequence.
        /// </summary>
        /// <param name="buffer">
        /// The null-terminated sequence to search for. A nullptr is treated as an empty sequence.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool contains( const CharType* buffer ) const
        {
            return Contains( buffer );
        }

        /// <summary>
        /// Determines whether the string contains the specified BasicString sequence.
        /// </summary>
        /// <param name="value">
        /// The BasicString sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        [[nodiscard]] bool contains( const BasicString& value ) const
        {
            return Contains( value );
        }

        /// <summary>
        /// Determines whether the string contains the specified standard string sequence.
        /// </summary>
        /// <typeparam name="Traits">
        /// The character traits used by the standard string.
        /// </typeparam>
        /// <typeparam name="Allocator">
        /// The allocator used by the standard string.
        /// </typeparam>
        /// <param name="value">
        /// The standard string sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        template<typename Traits, typename Allocator>
        [[nodiscard]] bool contains( const std::basic_string<CharType, Traits, Allocator>& value ) const
        {
            return Contains( value );
        }

        /// <summary>
        /// Determines whether the string contains the specified standard string-view sequence.
        /// </summary>
        /// <typeparam name="Traits">
        /// The character traits used by the string view.
        /// </typeparam>
        /// <param name="value">
        /// The string-view sequence to search for.
        /// </param>
        /// <returns>
        /// True when the sequence occurs in the string; otherwise, false.
        /// </returns>
        template<typename Traits>
        [[nodiscard]] bool contains( std::basic_string_view<CharType, Traits> value ) const
        {
            return Contains( value );
        }

        /// <summary>
        /// Finds the first character in the string, starting at <paramref name="start"/>, that is NOT contained in the provided search set.
        /// </summary>
        /// <param name="searchChars">Pointer to an array of characters that form the search set. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in <paramref name="searchChars"/>. When zero the function treats the set as empty and returns <paramref name="start"/> (if <paramref name="start"/> is valid).</param>
        /// <param name="start">Zero-based index within this string to begin the search. If <paramref name="start"/> is greater than or equal to the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>. Returns <see cref="BasicString::npos"/> when no such character is found,
        /// when the string is empty, or when <paramref name="start"/> is invalid.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Behavior and complexity:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If <paramref name="numberOfSearchChars"/> is zero or <paramref name="searchChars"/> is <c>nullptr</c>, the function returns <paramref name="start"/> (subject to validation).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       When <c>CharType</c> is <c>char</c> an optimized 256-entry lookup table (allocated on the stack) is used; this gives an O(N) scan with minimal per-character cost and does not allocate heap memory.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       For other character types (for example <c>wchar_t</c>) the algorithm uses a nested scan producing worst-case O(N*M) behavior where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// This function performs no heap allocations and does not throw. It is safe to call concurrently with other const operations on this instance;
        /// external synchronization is required if other threads may mutate the string concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyBut( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            // Validate data and start
            if ( !data_ || start >= data_->size_ || data_->size_ == 0 )
            {
                return npos;
            }

            // Empty search set: every character is "not in" the empty set -> first candidate is 'start'
            if ( numberOfSearchChars == 0 || searchChars == nullptr )
            {
                return start;
            }

            const CharType* ptr = data_->buffer_ + start;
            const CharType* endPtr = data_->buffer_ + data_->size_;

            // Single-character fast path
            if ( numberOfSearchChars == 1 )
            {
                for ( const CharType* p = ptr; p < endPtr; ++p )
                {
                    if ( *p != *searchChars )
                    {
                        return static_cast<size_type>( p - data_->buffer_ );
                    }
                }
                return npos;
            }

            // Optimized path for narrow characters: build 256-entry lookup table (no heap, constant time per char)
            if constexpr ( std::is_same_v<CharType, char> )
            {
                bool table[ 256 ] = {};
                for ( size_type i = 0; i < numberOfSearchChars; ++i )
                {
                    table[ static_cast<unsigned char>( searchChars[ i ] ) ] = true;
                }
                for ( const CharType* it = ptr; it < endPtr; ++it )
                {
                    if ( !table[ static_cast<unsigned char>( *it ) ] )
                    {
                        return static_cast<size_type>( it - data_->buffer_ );
                    }
                }
                return npos;
            }
            else
            {
                // Generic fallback (e.g. wchar_t): keep the simple O(N*M) scan but with clearer loops
                for ( const CharType* it = ptr; it < endPtr; ++it )
                {
                    bool found = false;
                    for ( size_type j = 0; j < numberOfSearchChars; ++j )
                    {
                        if ( *it == searchChars[ j ] )
                        {
                            found = true;
                            break;
                        }
                    }
                    if ( !found )
                    {
                        return static_cast<size_type>( it - data_->buffer_ );
                    }
                }
                return npos;
            }
        }

        /// <summary>
        /// Finds the index of the first character at or after <paramref name="start"/> that is NOT contained
        /// in the provided case-insensitive search set.
        /// </summary>
        /// <param name="searchChars">Pointer to an array of characters that form the search set. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the array pointed to by <paramref name="searchChars"/>.</param>
        /// <param name="start">Zero-based index in this string at which to start the search. If greater than or equal to the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character in this string that does NOT equal any element of <paramref name="searchChars"/>,
        /// comparing characters case-insensitively. Returns <see cref="BasicString::npos"/> when no such character is found
        /// or when input conditions (empty buffer / invalid start) prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// An optimized O(N) path is used when <paramref name="numberOfSearchChars"/> == 1 (single-character fast-path).
        /// </para>
        /// <para>
        /// To minimize heap allocations this routine uses <c>boost::container::small_vector</c> to store the uppercase form of the search set
        /// for small sizes. Case-insensitive comparisons are implemented using <c>Core::ToUpper</c> so the function handles both narrow and wide
        /// character specializations uniformly. The function does not allocate in the single-character fast-path and returns <c>npos</c>
        /// when no qualifying character is found.
        /// </para>
        /// <para>
        /// Thread-safety: this method is const and safe to call concurrently with other const operations. External synchronization is required
        /// if other threads may mutate the same <see cref="BasicString"/> instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyBut( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            // Validate data and start
            if ( !data_ || start >= data_->size_ || data_->size_ == 0 )
            {
                return npos;
            }

            // Empty search set: every character is "not in" the empty set -> first candidate is 'start'
            if ( numberOfSearchChars == 0 || searchChars == nullptr )
            {
                return start;
            }

            const size_type dataSize = data_->size_;
            const CharType* ptr = data_->buffer_ + start;
            const CharType* endPtr = data_->buffer_ + dataSize;

            // Single-character fast path: find first character that is NOT equal (case-insensitive)
            if ( numberOfSearchChars == 1 )
            {
                CharType target = Core::ToUpper( searchChars[ 0 ] );
                for ( const CharType* p = ptr; p < endPtr; ++p )
                {
                    if ( Core::ToUpper( *p ) != target )
                    {
                        return static_cast<size_type>( p - data_->buffer_ );
                    }
                }
                return npos;
            }

            // Precompute uppercase form of search set
            boost::container::small_vector<CharType, 32> searchUpper;
            searchUpper.reserve( numberOfSearchChars );
            for ( size_type i = 0; i < numberOfSearchChars; ++i )
            {
                searchUpper.push_back( Core::ToUpper( searchChars[ i ] ) );
            }

            // Find first character that is NOT in the (uppercased) search set
            while ( ptr < endPtr )
            {
                CharType c = Core::ToUpper( *ptr );
                bool inSet = false;
                for ( auto const& sc : searchUpper )
                {
                    if ( c == sc )
                    {
                        inSet = true;
                        break;
                    }
                }
                if ( !inSet )
                {
                    return static_cast<size_type>( ptr - data_->buffer_ );
                }
                ++ptr;
            }

            return npos;
        }


        /// <summary>
        /// Finds the first character in this string, at or after the specified <paramref name="start"/> index,
        /// that is NOT contained in the provided character set.
        /// </summary>
        /// <param name="searchChars">Pointer to an array of characters that form the search set. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the array pointed to by <paramref name="searchChars"/>. When zero the search set is empty and the function will return <c>start</c> (if valid).</param>
        /// <param name="start">Zero-based index within this string to begin the search. If <paramref name="start"/> is greater than or equal to the string length the function returns <c>BasicString::npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first character that is NOT present in <paramref name="searchChars"/>.
        /// Returns <c>BasicString::npos</c> when no such character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// - Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// - Optimization: when <paramref name="numberOfSearchChars"/> == 1 a fast single-character scan is used (O(N)).
        /// - The function performs no heap allocations and does not throw exceptions in normal operation.
        /// - Thread-safety: safe to call concurrently with other const operations on the same instance. External synchronization is required if other threads mutate the instance concurrently.
        /// </remarks>
        [[nodiscard]] size_type find_first_not_of( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            return IndexOfAnyBut( searchChars, numberOfSearchChars, start );
        }

        /// <summary>
        /// Finds the first character that is not equal to the specified character.
        /// </summary>
        /// <param name="searchChar">The character to exclude when searching. The search locates the first character that is not equal to this value.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character that is not equal to <paramref name="searchChar"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found.
        /// </returns>
        /// <remarks>
        /// This is a convenience overload that forwards to <see cref="IndexOfAnyBut(const CharType*, size_type, size_type)"/>.
        /// The implementation constructs a single-character set and delegates to the pointer/length variant.
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyBut( const CharType searchChar, size_type start = 0 ) const
        {
            return IndexOfAnyBut( &searchChar, 1, start );
        }

        /// <summary>
        /// Finds the first character that is not equal to the specified character.
        /// </summary>
        /// <param name="searchChar">The character to exclude when searching. The search locates the first character that is not equal to this value.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character that is not equal to <paramref name="searchChar"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found.
        /// </returns>
        /// <remarks>
        /// Lowercase alias that forwards to <see cref="IndexOfAnyBut(CharType,size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type find_first_not_of( const CharType searchChar, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchChar, start );
        }



        /// <summary>
        /// Finds the first character that is not contained in the provided <see cref="BasicString"/> search set.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString"/> whose characters form the search set.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>.
        /// If <paramref name="searchChars"/> is empty and <paramref name="start"/> is within the string, returns <paramref name="start"/>.
        /// Returns <see cref="BasicString::npos"/> when the search fails (for example when this string is empty or no qualifying character is found).
        /// </returns>
        /// <remarks>
        /// This overload obtains a pointer/length pair from <paramref name="searchChars"/> and forwards to the pointer/length based implementation:
        /// <see cref="IndexOfAnyBut(const CharType*, size_type, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyBut( const BasicString& searchChars, size_type start = 0 ) const
        {
            auto* searchData = searchChars.data_;
            return IndexOfAnyBut( searchData ? searchData->buffer_ : nullptr, searchData ? searchData->size_ : 0, start );
        }

        /// <summary>
        /// Finds the first character that is not contained in the provided <see cref="BasicString"/> search set.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString"/> whose characters form the search set.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>.
        /// If <paramref name="searchChars"/> is empty and <paramref name="start"/> is within the string, returns <paramref name="start"/>.
        /// Returns <see cref="BasicString::npos"/> when the search fails.
        /// </returns>
        /// <remarks>
        /// Lowercase alias that forwards to <see cref="IndexOfAnyBut(const BasicString&, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type find_first_not_of( const BasicString& searchChars, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchChars, start );
        }

        /// <summary>
        /// Performs a case-insensitive search for the first character that is not contained in the provided <see cref="BasicString"/> search set.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString"/> whose characters form the case-insensitive search set.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present (case-insensitively) in <paramref name="searchChars"/>.
        /// If <paramref name="searchChars"/> is empty and <paramref name="start"/> is within the string, returns <paramref name="start"/>.
        /// Returns <see cref="BasicString::npos"/> when the search fails.
        /// </returns>
        /// <remarks>
        /// This overload forwards to <see cref="IIndexOfAnyBut(const CharType*, size_type, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyBut( const BasicString& searchChars, size_type start = 0 ) const
        {
            auto* searchData = searchChars.data_;
            return IIndexOfAnyBut( searchData ? searchData->buffer_ : nullptr, searchData ? searchData->size_ : 0, start );
        }

        /// <summary>
        /// Finds the first character that is not contained in the provided null-terminated character sequence.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters that form the search set. May be <c>nullptr</c>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="searchChars"/> using <c>LengthOf</c> and forwards to the length-aware implementation:
        /// <see cref="IndexOfAnyBut(const CharType*, size_type, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type IndexOfAnyBut( const CharType* searchChars, size_type start = 0 ) const
        {
            size_type length = LengthOf( searchChars );
            return IndexOfAnyBut( searchChars, length, start );
        }

        /// <summary>
        /// Finds the first character that is not contained in the provided null-terminated character sequence.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters that form the search set. May be <c>nullptr</c>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// Lowercase alias that forwards to <see cref="IndexOfAnyBut(const CharType*, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type find_first_not_of( const CharType* searchChars, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchChars, start );
        }

        /// <summary>
        /// Performs a case-insensitive search for the first character that is not contained in the provided null-terminated character sequence.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters that form the case-insensitive search set. May be <c>nullptr</c>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first character not present (case-insensitively) in <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// The length of <paramref name="searchChars"/> is computed using <c>LengthOf</c>; the call delegates to
        /// <see cref="IIndexOfAnyBut(const CharType*, size_type, size_type)"/>.
        /// </remarks>
        [[nodiscard]] size_type IIndexOfAnyBut( const CharType* searchChars, size_type start = 0 ) const
        {
            size_type length = LengthOf( searchChars );
            return IIndexOfAnyBut( searchChars, length, start );
        }

        /// <summary>
        /// Finds the first character in this string, at or after <paramref name="start"/>, that is NOT contained in the provided search set.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose element type must match this string's character type (<c>CharType</c>).</typeparam>
        /// <param name="searchChars">The contiguous container providing the set of characters to exclude. The container's <c>value_type</c> must be <c>CharType</c>.</param>
        /// <param name="start">Zero-based index at which to begin the search. If <paramref name="start"/> is greater than or equal to this string's length the function returns <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>. Returns <see cref="BasicString::npos"/> when no such character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This templated overload is constrained to contiguous container-like types and forwards the call to the pointer/length based overload:
        /// <c>IndexOfAnyBut(searchChars.data(), searchChars.size(), start)</c>. Complexity is worst-case O(N*M) where N is the number of
        /// characters examined in this string and M is <paramref name="searchChars"/>. When <paramref name="searchChars"/> contains a single character
        /// a specialized, optimized scan path is used by the underlying implementation. The function performs no heap allocations in the fast-path.
        /// </para>
        /// <para>
        /// Thread-safety: this member is const and safe to call concurrently with other const operations. External synchronization is required
        /// if other threads may mutate the same <see cref="BasicString"/> instance concurrently.
        /// </para>
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>,CharType>
        [[nodiscard]] size_type IndexOfAnyBut( const SpanT& searchChars, size_type start = 0 ) const
        {
            return IndexOfAnyBut( searchChars.data(), searchChars.size(), start );
        }

        /// <summary>
        /// Finds the first character in this string, at or after <paramref name="start"/>, that is NOT contained in the provided search set (case-insensitive).
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose element type must match this string's character type (<c>CharType</c>).</typeparam>
        /// <param name="searchChars">The contiguous container providing the set of characters to exclude. Comparison is performed case-insensitively. The container's <c>value_type</c> must be <c>CharType</c>.</param>
        /// <param name="start">Zero-based index at which to begin the search. If <paramref name="start"/> is greater than or equal to this string's length the function returns <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first character not present in <paramref name="searchChars"/>, comparing characters case-insensitively.
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// This templated overload forwards to the pointer/length based case-insensitive implementation:
        /// <c>IIndexOfAnyBut(searchChars.data(), searchChars.size(), start)</c>. Complexity is worst-case O(N*M) where N is the number of characters
        /// examined and M is the size of the search set. For single-character search sets an optimized O(N) path is used. To minimize temporary work
        /// the implementation may uppercase the search set into a small temporary buffer for small sizes.
        /// </para>
        /// <para>
        /// Thread-safety: this method is const and safe to call concurrently with other const operations. External synchronization is required
        /// if other threads may mutate the same <see cref="BasicString"/> instance concurrently.
        /// </para>
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type IIndexOfAnyBut( const SpanT& searchChars, size_type start = 0 ) const
        {
            return IIndexOfAnyBut( searchChars.data( ), searchChars.size( ), start );
        }


        /// <summary>
        /// Finds the last index (searching backwards) of any character present in the provided character array.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters to search for. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the <paramref name="searchChars"/> array.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If <paramref name="start"/> is greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching
        /// (for example: empty string, <c>nullptr</c> search set, or zero-length search set).
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined in this string and
        /// M is <paramref name="numberOfSearchChars"/>. No heap allocation is performed by this method.
        /// </para>
        /// <para>
        /// The algorithm starts from <paramref name="start"/> (clamped to the last valid index) and
        /// scans backwards. For each examined character it performs an in-array search using the repository
        /// helper <c>MemChr</c> over the provided search set.
        /// </para>
        /// <para>
        /// Thread-safety: this const method is safe to call concurrently with other const operations. External
        /// synchronization is required if other threads may mutate the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type LastIndexOfAnyOf( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( !data_ || !searchChars || numberOfSearchChars == 0 || data_->size_ == 0 )
            {
                return npos;
            }

            const size_type dataSize = data_->size_;

            // Clamp start to last valid index
            if ( start >= dataSize )
            {
                start = dataSize - 1;
            }

            // Single-character fast-path
            if ( numberOfSearchChars == 1 )
            {
                const CharType target = searchChars[ 0 ];
                // iterate backwards from start to 0 without arithmetic overflow/underflow
                for ( size_type i = start; ; )
                {
                    if ( data_->buffer_[ i ] == target )
                    {
                        return i;
                    }
                    if ( i == 0 )
                    {
                        break;
                    }
                    --i;
                }
                return npos;
            }

            // General case: iterate backwards and test membership in the search set
            for ( size_type i = start; ; )
            {
                // MemChr(buffer, ch, len) searches buffer[0..len-1] for ch.
                const auto* p = MemChr( searchChars, data_->buffer_[ i ], static_cast<size_t>( numberOfSearchChars ) );
                if ( p )
                {
                    return i;
                }
                if ( i == 0 )
                {
                    break;
                }
                --i;
            }

            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of any character from the specified character array.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters to search for. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <param name="numberOfSearchChars">Number of characters in the <paramref name="searchChars"/> array.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// An optimized single-character fast-path is used when <paramref name="numberOfSearchChars"/> == 1.
        /// </para>
        /// <para>
        /// The function performs no heap allocation in the single-character fast-path. For larger search sets the implementation
        /// performs a backward scan using <c>MemChr</c> on the search array for membership testing.
        /// </para>
        /// <para>
        /// Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization
        /// is required if other threads may mutate the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type find_last_of( const CharType* searchChars, size_type start, size_type numberOfSearchChars ) const
        {
            return LastIndexOfAnyOf( searchChars, numberOfSearchChars, start);
        }


        /// <summary>
        /// Finds the last occurrence (case-insensitive) of any character from the specified character array.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters to search for. May be <c>nullptr</c> when <paramref name="numberOfSearchChars"/> is zero.</param>
        /// <param name="numberOfSearchChars">Number of characters in the <paramref name="searchChars"/> array.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any element of <paramref name="searchChars"/>,
        /// comparing characters case-insensitively. Returns <see cref="BasicString::npos"/> when no matching character is found
        /// or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The implementation performs a case-insensitive comparison by uppercasing characters using <c>Core::ToUpper</c>.
        /// A single-character fast-path (case-insensitive) is used when <paramref name="numberOfSearchChars"/> == 1.
        /// </para>
        /// <para>
        /// For larger search sets the function precomputes the uppercase form of the search set into a small temporary buffer
        /// (<c>boost::container::small_vector</c>) to minimize repeated conversions. For sufficiently large search sets this
        /// may allocate on the heap.
        /// </para>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is <paramref name="numberOfSearchChars"/>.
        /// </para>
        /// <para>
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads
        /// mutate the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if memory allocation occurs while preparing uppercase search set.</exception>
        [[nodiscard]] size_type ILastIndexOfAnyOf( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( !data_ || !searchChars || numberOfSearchChars == 0 || data_->size_ == 0 )
            {
                return npos;
            }

            const size_type dataSize = data_->size_;

            // Clamp start to the last valid index (avoids under/overflow surprises).
            const size_type clampedStart = ( start >= dataSize ) ? ( dataSize - 1 ) : start;

            // Single-character fast-path (case-insensitive).
            if ( numberOfSearchChars == 1 )
            {
                const CharType target = Core::ToUpper( searchChars[ 0 ] );
                for ( size_type i = clampedStart + 1; i-- > 0; )
                {
                    if ( Core::ToUpper( data_->buffer_[ i ] ) == target )
                    {
                        return i;
                    }
                }
                return npos;
            }

            // General case: precompute uppercase form of the search set and scan backwards.
            // Using a small_vector avoids heap allocations for small search sets.
            boost::container::small_vector<CharType, 32> searchUpper;
            searchUpper.reserve( static_cast<size_t>( numberOfSearchChars ) );
            for ( size_type k = 0; k < numberOfSearchChars; ++k )
            {
                searchUpper.push_back( Core::ToUpper( searchChars[ k ] ) );
            }

            for ( size_type i = clampedStart + 1; i-- > 0; )
            {
                const CharType c = Core::ToUpper( data_->buffer_[ i ] );
                for ( const auto& sc : searchUpper )
                {
                    if ( c == sc )
                    {
                        return i;
                    }
                }
            }

            return npos;
        }


        /// <summary>
        /// Finds the last occurrence of any character from the provided <see cref="BasicString"/> search set.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString"/> whose characters form the set to search for. May be empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/> which indicates the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any character from <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based implementation for efficiency when the search set exposes an internal buffer.
        /// Complexity and thread-safety are the same as described for the pointer/length overload.
        /// </remarks>
        [[nodiscard]] size_type LastIndexOfAnyOf( const BasicString& searchChars, size_type start = npos ) const
        {
            auto* searchData = searchChars.data_;
            if ( searchData )
            {
                return LastIndexOfAnyOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Alias for <see cref="LastIndexOfAnyOf(const BasicString&, size_type)"/>.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString"/> whose characters form the search set. May be empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the last matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        [[nodiscard]] size_type find_last_of( const BasicString& searchChars, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( searchChars, start );
        }


        /// <summary>
        /// Finds the last occurrence of any character from the provided contiguous container-like search set.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose <c>value_type</c> matches <c>CharType</c>.</typeparam>
        /// <param name="searchChars">The contiguous container providing the set of characters to search for.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the last character that equals any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no matching character is found.
        /// </returns>
        /// <remarks>
        /// This templated overload is constrained to contiguous container-like types and simply forwards the container's
        /// data pointer and size to the pointer/length-based overload to avoid creating temporaries.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type LastIndexOfAnyOf( const SpanT& searchChars, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( searchChars.data(), searchChars.size(), start );
        }

        /// <summary>
        /// Finds the last index (searching backwards) of any character contained in the specified
        /// <see cref="BasicString{CharType}"/> using a case-insensitive comparison.
        /// </summary>
        /// <param name="searchChars">A <see cref="BasicString{CharType}"/> whose characters form the set to search for. May be empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/> which indicates the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any character from <paramref name="searchChars"/>
        /// when compared case-insensitively. Returns <see cref="BasicString::npos"/> if no match is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is the size of <paramref name="searchChars"/>.
        /// This overload forwards to the pointer/length based implementation and therefore avoids extra copies when the search set
        /// exposes an internal buffer. The method is const and performs no allocations in the fast-path; external synchronization is
        /// required if other threads may mutate this string concurrently.
        [[nodiscard]] size_type ILastIndexOfAnyOf( const BasicString& searchChars, size_type start = npos ) const
        {
            auto* searchData = searchChars.data_;
            if ( searchData )
            {
                return ILastIndexOfAnyOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the last index (searching backwards) of any character contained in the provided contiguous container-like search set,
        /// using a case-insensitive comparison.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose element type must match <c>CharType</c>.</typeparam>
        /// <param name="searchChars">The contiguous container providing the characters to search for.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/> which indicates the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any element of <paramref name="searchChars"/>
        /// (case-insensitive). Returns <see cref="BasicString::npos"/> if no match is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// This template overload forwards to the pointer/length based implementation to avoid creating temporaries.
        /// Complexity and thread-safety are the same as for the <see cref="ILastIndexOfAnyOf(const BasicString&, size_type)"/> overload.
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type ILastIndexOfAnyOf( const SpanT& searchChars, size_type start = npos ) const
        {
            return ILastIndexOfAnyOf( searchChars.data( ), searchChars.size( ), start );
        }

        /// <summary>
        /// Finds the last occurrence (searching backwards) of any character from the provided null-terminated character array.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters to search for. May be <c>nullptr</c> or empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any character in <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no match is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// Complexity: worst-case O(N * M) where N is the number of characters examined and M is the number of search characters.
        /// An optimized single-character fast-path is used when <paramref name="searchChars"/> has length one. No heap allocation occurs in the fast-path.
        [[nodiscard]] size_type LastIndexOfAnyOf( const CharType* searchChars, size_type start = npos ) const
        {
            size_type length = LengthOf( searchChars );
            if ( length )
            {
                return LastIndexOfAnyOf( searchChars, length, start );
            }
            return npos;
        }

        /// <summary>
        /// Alias for <see cref="LastIndexOfAnyOf(const CharType*, size_type)"/>. Finds the last occurrence of any character from the provided character set.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters to search for. May be <c>nullptr</c> or empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the last matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        [[nodiscard]] size_type find_last_of( const CharType* searchChars, size_type start = npos ) const
        {
            return LastIndexOfAnyOf( searchChars, start );
        }


        /// <summary>
        /// Finds the last occurrence (case-insensitive) of any character from the provided null-terminated character array.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters to search for. May be <c>nullptr</c> or empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that equals any character in <paramref name="searchChars"/>, comparing case-insensitively.
        /// Returns <see cref="BasicString::npos"/> when no match is found or when input prevents searching.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="searchChars"/> and delegates to the length-aware case-insensitive implementation.
        /// Complexity: worst-case O(N * M); single-character searches are optimized to O(N).
        [[nodiscard]] size_type ILastIndexOfAnyOf( const CharType* searchChars, size_type start = npos ) const
        {
            size_type length = LengthOf( searchChars );
            if ( length )
            {
                return ILastIndexOfAnyOf( searchChars, length, start );
            }
            return npos;
        }


        /// <summary>
        /// Finds the last index (searching backwards) of any character in this string that is NOT present in the provided character array.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters that form the exclusion set. May be <c>nullptr</c>.</param>
        /// <param name="numberOfSearchChars">Number of characters in the <paramref name="searchChars"/> array.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that is NOT equal to any element of <paramref name="searchChars"/>.
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when input conditions prevent searching (for example: empty string).
        /// </returns>
        /// <remarks>
        /// <para>
        /// Behavior and optimizations:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If this string is empty or <paramref name="searchChars"/> is <c>nullptr</c> or <paramref name="numberOfSearchChars"/> is zero,
        ///       the function treats every character as "not in" the empty set and returns the clamped <paramref name="start"/> (or <c>npos</c> when string empty).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Single-character fast-path: when <paramref name="numberOfSearchChars"/> == 1 the method performs a tight backward scan comparing the single target character.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Narrow-character optimization: when <c>CharType</c> is <c>char</c> the routine builds a 256-entry lookup table on the stack and performs O(1) membership tests per character (no heap allocation).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       General (wider) character types:
        ///       - For small search sets (<= SmallSetThreshold) a nested linear scan (O(M) per character) is used to avoid extra allocations.
        ///       - For larger sets the characters are copied into a <c>boost::container::small_vector</c>, sorted and uniqued, then membership is tested via binary search (reduces per-character cost to O(log M)).
        ///       The copy/sort step may allocate heap memory for large search sets.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Complexity: worst-case O(N * M) where N is the number of characters scanned and M is the size of the search set; narrow-character and large-set optimizations reduce this cost in common scenarios.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Thread-safety: this method is const and safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same BasicString instance concurrently.
        ///     </description>
        ///   </item>
        /// </list>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when preparing an uppercase/sorted search set if heap allocation occurs (for example when copying into the small_vector grows beyond its inline capacity).</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find last character that is not 'a' or 'b', starting from end:
        /// BasicString<char> s("aaxbaa");
        /// size_t idx = s.LastIndexOfAnyBut( "ab", 2 );
        /// // idx == 2 (character 'x')
        /// </code>
        /// </example>
        [[nodiscard]] size_type LastIndexOfAnyBut( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return npos;
            }

            // Clamp start to last valid index
            const size_type lastIndex = data_->size_ - 1;
            const size_type idx = ( start >= data_->size_ ) ? lastIndex : start;

            // Empty search set or null pointer -> every character is "not in" the set, return clamped start
            if ( !searchChars || numberOfSearchChars == 0 )
            {
                return idx;
            }

            // Single-character fast-path: find last char != target
            if ( numberOfSearchChars == 1 )
            {
                const CharType target = searchChars[ 0 ];
                for ( size_type i = idx; ; )
                {
                    if ( data_->buffer_[ i ] != target )
                    {
                        return i;
                    }
                    if ( i == 0 )
                    {
                        break;
                    }
                    --i;
                }
                return npos;
            }

            // Narrow-character optimization: 256-entry lookup table (no heap)
            if constexpr ( std::is_same_v< CharType, char > )
            {
                // use unsigned char indexing; zero-init on stack is cheap
                uint8_t table[ 256 ] = {};
                for ( size_type j = 0; j < numberOfSearchChars; ++j )
                {
                    table[ static_cast<unsigned char>( searchChars[ j ] ) ] = 1;
                }

                for ( size_type i = idx; ; )
                {
                    if ( !table[ static_cast<unsigned char>( data_->buffer_[ i ] ) ] )
                    {
                        return i;
                    }
                    if ( i == 0 )
                    {
                        break;
                    }
                    --i;
                }
                return npos;
            }
            else
            {
                // Generic fallback for wider character types.
                // Optimize membership testing:
                // - For small search sets the nested loop is faster (avoid sorting/copy).
                // - For larger search sets, copy and sort into a small_vector and use binary_search
                //   to reduce per-character membership test cost from O(M) to O(log M).
                constexpr size_type SmallSetThreshold = 8;
                if ( numberOfSearchChars <= SmallSetThreshold )
                {
                    for ( size_type i = idx; ; )
                    {
                        bool inSet = false;
                        for ( size_type j = 0; j < numberOfSearchChars; ++j )
                        {
                            if ( data_->buffer_[ i ] == searchChars[ j ] )
                            {
                                inSet = true;
                                break;
                            }
                        }
                        if ( !inSet )
                        {
                            return i;
                        }
                        if ( i == 0 )
                        {
                            break;
                        }
                        --i;
                    }
                    return npos;
                }
                else
                {
                    // use small_vector to avoid heap for modest sets; falls back to heap when needed
                    boost::container::small_vector<CharType, 32> sortedSet;
                    sortedSet.reserve( static_cast<size_t>( numberOfSearchChars ) );
                    for ( size_type j = 0; j < numberOfSearchChars; ++j )
                    {
                        sortedSet.push_back( searchChars[ j ] );
                    }
                    std::sort( sortedSet.begin( ), sortedSet.end( ) );
                    // optionally unique to reduce binary_search cost
                    sortedSet.erase( std::unique( sortedSet.begin( ), sortedSet.end( ) ), sortedSet.end( ) );

                    for ( size_type i = idx; ; )
                    {
                        if ( !std::binary_search( sortedSet.begin( ), sortedSet.end( ), data_->buffer_[ i ] ) )
                        {
                            return i;
                        }
                        if ( i == 0 )
                        {
                            break;
                        }
                        --i;
                    }
                    return npos;
                }
            }
        }

        /// <summary>
        /// Finds the last index (searching backwards) of any character contained in the provided character array,
        /// comparing characters case-insensitively, and returns the index of the first character (from the end)
        /// that is NOT present in the provided set when compared case-insensitively.
        /// </summary>
        /// <param name="searchChars">Pointer to the array of characters that form the case-insensitive exclusion set. May be <c>nullptr</c>.</param>
        /// <param name="numberOfSearchChars">Number of characters in the <paramref name="searchChars"/> array. When zero the set is treated as empty.</param>
        /// <param name="start">Zero-based index at which to start the backward search. If greater than or equal to the string length the search begins at the last character.</param>
        /// <returns>
        /// The zero-based index of the last character in this string that is NOT equal (case-insensitively) to any element of <paramref name="searchChars"/>.
        /// Returns <see cref="npos"/> when no such character is found or when input conditions (for example: empty string) prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Behavior and optimizations:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If this string is empty the function returns <c>npos</c>.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       If <paramref name="numberOfSearchChars"/> == 0 or <paramref name="searchChars"/> is <c>nullptr</c>, every character is considered "not in" the empty set;
        ///       the function returns the clamped <paramref name="start"/> (or the last index when <paramref name="start"/> is out of range).
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       Single-character fast-path: when <paramref name="numberOfSearchChars"/> == 1 the routine scans backwards and compares using <c>Core::ToUpper</c>,
        ///       avoiding allocations and extra buffers.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       For multiple characters the function precomputes the uppercase form of the search set into a <c>boost::container::small_vector</c>
        ///       to avoid repeated conversions. For large sets a sort+unique step is optionally used and membership tests are performed via binary search
        ///       to improve per-character test cost.
        ///     </description>
        ///   </item>
        /// </list>
        /// <para>
        /// Thread-safety: this method is const and safe to call concurrently with other const operations. External synchronization is required
        /// if other threads may mutate the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when preparing uppercase/sorted search set if heap allocation occurs (for example when small_vector grows beyond inline capacity).</exception>
        [[nodiscard]] size_type ILastIndexOfAnyBut( const CharType* searchChars, size_type numberOfSearchChars, size_type start ) const
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return npos;
            }

            const size_type dataSize = data_->size_;
            // clamp start to last valid index
            const size_type idx = ( start >= dataSize ) ? ( dataSize - 1 ) : start;

            // empty search set -> every character is "not in" the set -> return clamped start
            if ( numberOfSearchChars == 0 || searchChars == nullptr )
            {
                return idx;
            }

            // single-character case-insensitive fast-path
            if ( numberOfSearchChars == 1 )
            {
                const CharType target = Core::ToUpper( searchChars[ 0 ] );
                // iterate backwards safely (includes index 0)
                for ( size_type i = idx + 1; i-- > 0; )
                {
                    if ( Core::ToUpper( data_->buffer_[ i ] ) != target )
                    {
                        return i;
                    }
                }
                return npos;
            }

            // Precompute uppercase form of the search set to avoid repeated conversions.
            // Use small_vector to avoid heap for modest sets.
            boost::container::small_vector<CharType, 32> searchUpper;
            searchUpper.reserve( static_cast<size_t>( numberOfSearchChars ) );
            for ( size_type k = 0; k < numberOfSearchChars; ++k )
            {
                searchUpper.push_back( Core::ToUpper( searchChars[ k ] ) );
            }

            // For large search sets use sort+unique + binary_search to improve membership test cost.
            constexpr size_type BinarySearchThreshold = 32;
            bool useBinarySearch = searchUpper.size( ) > BinarySearchThreshold;
            if ( useBinarySearch )
            {
                std::sort( searchUpper.begin( ), searchUpper.end( ) );
                searchUpper.erase( std::unique( searchUpper.begin( ), searchUpper.end( ) ), searchUpper.end( ) );
            }

            // scan backwards (inclusive)
            for ( size_type i = idx + 1; i-- > 0; )
            {
                const CharType c = Core::ToUpper( data_->buffer_[ i ] );
                bool inSet = false;

                if ( useBinarySearch )
                {
                    inSet = std::binary_search( searchUpper.begin( ), searchUpper.end( ), c );
                }
                else
                {
                    for ( const auto& sc : searchUpper )
                    {
                        if ( c == sc )
                        {
                            inSet = true;
                            break;
                        }
                    }
                }

                if ( !inSet )
                {
                    return i;
                }
            }

            return npos;
        }




        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided search set.
        /// </summary>
        /// <param name="searchChars">A BasicString whose characters form the exclusion set. When empty the function returns the clamped <paramref name="start"/> value.</param>
        /// <param name="start">Zero-based index at which to start the backward search. When greater than the string length the search starts at the last character. Defaults to <c>npos</c> to indicate the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present in <paramref name="searchChars"/>. Returns <c>BasicString::npos</c>
        /// when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// Complexity: worst-case O(N * M) where N is the number of characters scanned and M is the size of <paramref name="searchChars"/>.
        /// If <paramref name="searchChars"/> is empty the method treats every character as "not in" the set and returns the clamped <paramref name="start"/>.
        /// The method forwards to the pointer/length implementation for efficiency when the search set exposes an internal buffer.
        /// </remarks>
        [[nodiscard]] size_type LastIndexOfAnyBut( const BasicString& searchChars, size_type start = npos ) const
        {
            auto* searchData = searchChars.data_;
            return LastIndexOfAnyBut( searchData ? searchData->buffer_ : nullptr, searchData ? searchData->size_ : 0, start );
        }

        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided contiguous search set.
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose element type must match <c>CharType</c>.</typeparam>
        /// <param name="searchChars">A contiguous container whose elements form the exclusion set.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <c>npos</c> to indicate the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present in <paramref name="searchChars"/>. Returns <c>BasicString::npos</c>
        /// when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// The template is constrained to contiguous container-like types whose <c>value_type</c> equals this string's <c>CharType</c>.
        /// This overload forwards to the pointer/length implementation to avoid temporary allocations.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type LastIndexOfAnyBut( const SpanT& searchChars, size_type start = npos ) const
        {
            return LastIndexOfAnyBut( searchChars.data( ), searchChars.size( ), start );
        }


        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided search set (case-insensitive).
        /// </summary>
        /// <param name="searchChars">A BasicString whose characters form the case-insensitive exclusion set. When empty the function returns the clamped <paramref name="start"/> value.</param>
        /// <param name="start">Zero-based index at which to start the backward search. When greater than the string length the search starts at the last character. Defaults to <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present (case-insensitively) in <paramref name="searchChars"/>.
        /// Returns <c>BasicString::npos</c> when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// Complexity: worst-case O(N * M). The method forwards to the pointer/length implementation that performs case-insensitive comparisons.
        /// </remarks>
        [[nodiscard]] size_type ILastIndexOfAnyBut( const BasicString& searchChars, size_type start = npos ) const
        {
            auto* searchData = searchChars.data_;
            return ILastIndexOfAnyBut( searchData ? searchData->buffer_ : nullptr, searchData ? searchData->size_ : 0, start );
        }

        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided contiguous search set (case-insensitive).
        /// </summary>
        /// <typeparam name="SpanT">A contiguous container-like type whose element type must match <c>CharType</c>.</typeparam>
        /// <param name="searchChars">A contiguous container whose elements form the case-insensitive exclusion set.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present (case-insensitively) in <paramref name="searchChars"/>.
        /// Returns <c>BasicString::npos</c> when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// This templated overload forwards to the pointer/length based case-insensitive implementation to avoid allocations.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type ILastIndexOfAnyBut( const SpanT& searchChars, size_type start = npos ) const
        {
            return ILastIndexOfAnyBut( searchChars.data( ), searchChars.size( ), start );
        }


        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided null-terminated character sequence.
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters that form the exclusion set. May be <c>nullptr</c>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <c>npos</c> to indicate the end of the string.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present in <paramref name="searchChars"/>. Returns <c>BasicString::npos</c>
        /// when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="searchChars"/> using <c>LengthOf</c> and forwards to the length-aware implementation.
        /// </remarks>
        [[nodiscard]] size_type LastIndexOfAnyBut( const CharType* searchChars, size_type start = npos ) const
        {
            size_type length = LengthOf( searchChars );
            return LastIndexOfAnyBut( searchChars, length, start );
        }

        /// <summary>
        /// Finds the last character (searching backward) in this string that is NOT contained in the provided null-terminated character sequence (case-insensitive).
        /// </summary>
        /// <param name="searchChars">Pointer to a null-terminated array of characters that form the case-insensitive exclusion set. May be <c>nullptr</c>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the last character that is not present (case-insensitively) in <paramref name="searchChars"/>.
        /// Returns <c>BasicString::npos</c> when no such character is found or when this string is empty.
        /// </returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="searchChars"/> and delegates to the length-aware case-insensitive implementation.
        /// </remarks>
        [[nodiscard]] size_type ILastIndexOfAnyBut( const CharType* searchChars, size_type start = npos ) const
        {
            size_type length = LengthOf( searchChars );
            return ILastIndexOfAnyBut( searchChars, length, start );
        }


        /// <summary>
        /// Finds the first occurrence of the specified character sequence within this string,
        /// starting the search at the given index.
        /// </summary>
        /// <param name="searchString">
        /// Pointer to the sequence to search for. May be <c>nullptr</c> when <paramref name="searchStringLength"/> is zero.
        /// </param>
        /// <param name="searchStringLength">
        /// Number of characters in <paramref name="searchString"/>. When zero the function 
        /// returns <paramref name="start"/> if <paramref name="start"/> is within the valid range.
        /// </param>
        /// <param name="start">
        /// Zero-based index in this string at which to start the search. If greater than 
        /// the string length the function returns <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first match, or <c>BasicString::npos</c> when no match 
        /// is found or input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// - Complexity: linear in the portion of the string scanned; worst-case behavior depends on the underlying search algorithm (commonly O(N*M) for naive algorithms).
        /// - The function does not allocate heap memory and performs only read access to the internal buffer.
        /// - If <paramref name="searchStringLength"/> == 0 the call returns <paramref name="start"/> when <paramref name="start"/> <= data size, otherwise <c>npos</c>.
        /// - If the string is empty, or <paramref name="start"/> is out of range, or the pattern is longer than the remaining characters, the function returns <c>npos</c>.
        /// - Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same instance concurrently.
        /// </remarks>
        [[nodiscard]] size_type IndexOf( const CharType* searchString, size_type searchStringLength, size_type start ) const
        {
            const size_type dataSize = data_ ? data_->size_ : 0;
            if ( searchStringLength == 0 || searchString == nullptr )
            {
                return ( start <= dataSize ) ? start : npos;
            }

			return Internal::BufferAlgorithms<CharType>::Find( data_ ? data_->buffer_ : nullptr, dataSize,
				searchString, searchStringLength, start, npos );
        }

        /// <summary>
        /// Finds the first occurrence of the specified character sequence in this string and
        /// forwards to <see cref="IndexOf(const CharType*, size_type, size_type)"/>.
        /// </summary>
        /// <param name="searchString">Pointer to the pattern to search for.</param>
        /// <param name="start">Zero-based index to start the search.</param>
        /// <param name="searchStringLength">Number of characters in the pattern.</param>
        /// <returns>
        /// The zero-based index of the first match or <c>BasicString::npos</c> if not found.
        /// </returns>
        /// <remarks>
        /// This overload exists for API convenience and simply forwards to the length-aware <c>IndexOf</c> implementation.
        /// See <see cref="IndexOf(const CharType*, size_type, size_type)"/> for complexity and thread-safety details.
        /// </remarks>
        [[nodiscard]] size_type find( const CharType* searchString, size_type start, size_type searchStringLength ) const
        {
            return IndexOf( searchString, searchStringLength, start );
        }


        /// <summary>
        /// Performs a case-insensitive search for the first occurrence of a substring within this string,
        /// beginning the search at the specified zero-based <paramref name="start"/> position.
        /// </summary>
        /// <param name="searchString">
        /// Pointer to the character sequence to search for. May be <c>nullptr</c> only when
        /// <paramref name="searchStringLength"/> is zero. The pointer is not required to be null-terminated
        /// when <paramref name="searchStringLength"/> is provided explicitly.
        /// </param>
        /// <param name="searchStringLength">
        /// Number of characters in <paramref name="searchString"/> to search for. When zero the method
        /// follows <c>std::string</c> semantics and returns <paramref name="start"/> if it is valid
        /// (<= current length), otherwise <see cref="npos"/>.
        /// </param>
        /// <param name="start">
        /// Zero-based index within this string at which to begin the search. If greater than the current
        /// string length the call returns <see cref="npos"/>. If <paramref name="start"/> equals the string
        /// length and <paramref name="searchStringLength"/> is non-zero the pattern cannot fit and the
        /// function returns <see cref="npos"/>.
        /// </param>
        /// <returns>
        /// The zero-based index of the first matching occurrence of the case-insensitive pattern,
        /// or <see cref="npos"/> when the pattern is not found or input preconditions are not met.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Implementation notes and behavior:
        /// </para>
        /// <list type="bullet">
        ///   <item>
        ///     <description>Empty-pattern behavior follows <c>std::string</c>: when <paramref name="searchStringLength"/> == 0
        ///     the function returns <paramref name="start"/> if <paramref name="start"/> is valid (<= current length); otherwise <see cref="npos"/>.</description>
        ///   </item>
        ///   <item>
        ///     <description>Fast-path: when the pattern length is 1 the function uses the repository helper <c>MemIChr</c>
        ///     to perform a case-insensitive scan in O(n) time without heap allocation.</description>
        ///   </item>
        ///   <item>
        ///     <description>For very large patterns (length > INT_MAX) the implementation avoids helpers that cast lengths to <c>int</c>
        ///     and performs a manual case-insensitive comparison using <c>Core::ToUpper</c>.</description>
        ///   </item>
        ///   <item>
        ///     <description>General case: the routine locates candidate positions of the first pattern character using
        ///     <c>MemIChr</c> and verifies the remainder using <c>Internal::ICompare</c> for correctness and performance.</description>
        ///   </item>
        ///   <item>
        ///     <description>Complexity: best/average O(n) with a possible additional cost for repeated candidate verification; worst-case
        ///     behavior depends on distribution of the first character occurrences.</description>
        ///   </item>
        ///   <item>
        ///     <description>Thread-safety: this method is const and safe to call concurrently with other const operations.
        ///     External synchronization is required if other threads may mutate the same BasicString instance concurrently.</description>
        ///   </item>
        /// </list>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when underlying memory or OS helpers used by the repository (for example inside <c>MemIChr</c> or <c>Internal::ICompare</c>) report errors.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Case-insensitive search for "hello" starting at position 0
        /// size_t idx = s.IIndexOf( "hello", 5, 0 );
        /// if ( idx != BasicString<char>::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
        [[nodiscard]] size_type IIndexOf( const CharType* searchString, size_type searchStringLength, size_type start ) const
        {
            const size_type dataSize = data_ ? data_->size_ : 0;
            if ( searchStringLength == 0 || searchString == nullptr )
            {
                return ( start <= dataSize ) ? start : npos;
            }

            if ( !data_ || searchString == nullptr || start > dataSize || searchStringLength > ( dataSize - start ) )
            {
                return npos;
            }

            const CharType* buffer = data_->buffer_;
            const size_type lastStartIndex = dataSize - searchStringLength;
            const CharType firstChar = searchString[ 0 ];

            // Fast-path: single-character pattern (case-insensitive).
            if ( searchStringLength == 1 )
            {
                const size_type remaining = dataSize - start;
                const CharType* found = MemIChr( buffer + start, firstChar, remaining );
                return found ? static_cast<size_type>( found - buffer ) : npos;
            }

            // If pattern length exceeds INT_MAX we avoid calling helpers that cast lengths to int.
            // Fall back to a safe manual case-insensitive search.
            constexpr size_type IntMaxSize = static_cast<size_type>( std::numeric_limits<int>::max( ) );
            if ( searchStringLength > IntMaxSize )
            {
                const CharType upperFirst = Core::ToUpper( firstChar );
                const size_type lastIdx = lastStartIndex;
                for ( size_type i = start; i <= lastIdx; ++i )
                {
                    if ( Core::ToUpper( buffer[ i ] ) != upperFirst )
                    {
                        continue;
                    }

                    bool match = true;
                    // compare remaining characters case-insensitively
                    for ( size_type j = 1; j < searchStringLength; ++j )
                    {
                        if ( Core::ToUpper( buffer[ i + j ] ) != Core::ToUpper( searchString[ j ] ) )
                        {
                            match = false;
                            break;
                        }
                    }
                    if ( match )
                    {
                        return i;
                    }
                }
                return npos;
            }

            // General case:
            // - Find candidate positions of the first character using a case-insensitive memory scan (MemIChr).
            // - For each candidate compare the remainder of the pattern using the internal case-insensitive compare helper.
            const CharType* ptr = buffer + start;
            const CharType* lastPtr = buffer + lastStartIndex;
            const size_type compareLength = searchStringLength - 1; 
            while ( ptr <= lastPtr )
            {
                const size_type remaining = static_cast<size_type>( dataSize - ( ptr - buffer ) );
                const CharType* p = MemIChr( ptr, firstChar, remaining );
                if ( !p || p > lastPtr )
                {
                    break;
                }

                // Compare the rest case-insensitively. 
                if ( Internal::ICompare( p + 1, compareLength, searchString + 1, compareLength ) == 0 )
                {
                    return static_cast<size_type>( p - buffer );
                }

                // continue searching after the candidate
                ptr = p + 1;
            }

            return npos;
        }


        /// <summary>
        /// Finds the first occurrence of the specified <see cref="BasicString"/> in this string.
        /// </summary>
        /// <param name="searchString">The string to search for. May be empty; when empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first occurrence of <paramref name="searchString"/> within this string
        /// starting at <paramref name="start"/>, or <see cref="npos"/> if not found.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based <see cref="IndexOf(const CharType*, size_type, size_type)"/> helper
        /// for efficiency when the search string exposes an internal buffer. The method is const and does not allocate
        /// in the common case. Calling code must ensure external synchronization if other threads may mutate this instance.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying memory or OS helpers invoked by the repository functions report an error.</exception>
        [[nodiscard]] size_type IndexOf( const BasicString& searchString, size_type start = 0 ) const
        {
            auto* searchData = searchString.data_;
            if ( searchData )
            {
                return IndexOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Alias for <see cref="IndexOf(const BasicString&, size_type)"/>. Finds the first occurrence of the specified <see cref="BasicString"/>.
        /// </summary>
        /// <param name="searchString">The string to search for. May be empty.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The index of the first match or <see cref="npos"/> if not found.
        /// </returns>
        [[nodiscard]] size_type find( const BasicString& searchString, size_type start = 0 ) const
        {
            return IndexOf( searchString, start );
        }

        /// <summary>
        /// Finds the first occurrence of the specified contiguous container-like search sequence in this string.
        /// </summary>
        /// <typeparam name="SpanT">Contiguous container-like type whose element type matches this string's character type.</typeparam>
        /// <param name="searchString">The container holding the search sequence. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first occurrence of the sequence, or <see cref="npos"/> if not found.
        /// </returns>
        /// <remarks>
        /// This template overload is constrained to contiguous container-like types and forwards to the pointer/length
        /// based <see cref="IndexOf(const CharType*, size_type, size_type)"/> implementation to avoid temporaries.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type>,CharType>
        [[nodiscard]] size_type IndexOf( const SpanT& searchString, size_type start = 0 ) const
        {
            if ( searchString.size() )
            {
                return IndexOf( searchString.data(), searchString.size( ), start );
            }
            return npos;
        }

        /// <summary>
        /// Alias for <see cref="IndexOf(const SpanT&, size_type)"/>. Finds the first occurrence of the specified contiguous container-like sequence.
        /// </summary>
        /// <typeparam name="SpanT">Contiguous container-like type whose element type matches this string's character type.</typeparam>
        /// <param name="searchString">The container holding the search sequence. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The zero-based index of the first occurrence of the sequence, or <see cref="npos"/> if not found.
        /// </returns>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type find( const SpanT& searchString, size_type start = 0 ) const
        {
            return IndexOf( searchString, start );
        }

        /// <summary>
        /// Performs a case-insensitive search for the first occurrence of the specified <see cref="BasicString"/> in this string.
        /// </summary>
        /// <param name="searchString">The string to search for, compared case-insensitively. May be empty.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The index of the first case-insensitive match or <see cref="npos"/> if not found.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based case-insensitive helper to avoid allocations when the search string
        /// exposes an internal buffer. Behavior follows the repository's case-insensitive comparison semantics.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying comparison helpers report an error.</exception>
        [[nodiscard]] size_type IIndexOf( const BasicString& searchString, size_type start = 0 ) const
        {
            auto* searchData = searchString.data_;
            if ( searchData )
            {
                return IIndexOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Performs a case-insensitive search for the first occurrence of the specified contiguous container-like sequence.
        /// </summary>
        /// <typeparam name="SpanT">Contiguous container-like type whose element type matches this string's character type.</typeparam>
        /// <param name="searchString">The container holding the search sequence. Comparison is case-insensitive.</param>
        /// <param name="start">Zero-based index at which to begin the search. Defaults to 0.</param>
        /// <returns>
        /// The index of the first case-insensitive match or <see cref="npos"/> if not found.
        /// </returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based case-insensitive helper and avoids creating temporaries.
        /// </remarks>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type IIndexOf( const SpanT& searchString, size_type start = 0 ) const
        {
            if ( searchString.size( ) )
            {
                return IIndexOf( searchString.data( ), searchString.size( ), start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the first occurrence of the specified character sequence in this string starting at the specified index.
        /// </summary>
        /// <param name="searchString">Pointer to the pattern to search for. May be <c>nullptr</c>; treated as an empty pattern.</param>
        /// <param name="start">Zero-based index in this string where the search begins. When <paramref name="start"/> is greater than the string length the function returns <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first matching occurrence of <paramref name="searchString"/> or <c>BasicString::npos</c>
        /// when no match is found or input preconditions are not met.
        /// </returns>
        /// <remarks>
        /// - Empty-pattern behavior follows <c>std::string</c> semantics: when the pattern length is zero the function returns <paramref name="start"/>
        ///   if <paramref name="start"/> is valid (<= size()), otherwise <c>npos</c>.
        /// - The implementation uses an optimized single-character fast-path (uses <c>MemChr</c>) and a general path that locates
        ///   occurrences of the first character and verifies the full pattern using <c>MemCmp</c>.
        /// - The function is binary-safe and operates on the internal buffer; it does not allocate in the common paths.
        /// - Complexity: best/average O(n) where n is the number of characters examined; worst-case depends on distribution of candidates.
        /// - Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization is required
        ///   if other threads may mutate the same BasicString instance concurrently.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when underlying memory or OS helpers report an error.</exception>
        [[nodiscard]] size_type IndexOf( const CharType* searchString, size_type start = 0 ) const
        {
            const size_type dataSize = data_ ? data_->size_ : 0;

            // Treat nullptr as empty per length-aware overload behavior.
            size_type searchLen = 0;
            if ( searchString )
            {
                searchLen = Common::Internal::LengthOf( searchString );
            }

            // Empty-pattern semantics: return start when valid.
            if ( searchLen == 0 )
            {
                return ( start <= dataSize ) ? start : npos;
            }

            // If no data, start out of range, or pattern won't fit in remaining data -> not found.
            if ( !data_ || start > dataSize || searchLen > ( dataSize - start ) )
            {
                return npos;
            }

            const CharType* buffer = data_->buffer_;
            const size_type lastStartIndex = dataSize - searchLen;
            const CharType* ptr = buffer + start;
            const CharType* lastPtr = buffer + lastStartIndex;

            // Fast path for single-character pattern
            if ( searchLen == 1 )
            {
                auto remaining = dataSize - start;
                const CharType* found = MemChr( ptr, searchString[ 0 ], remaining );
                return found ? static_cast<size_type>( found - buffer ) : npos;
            }

            // General case: find occurrences of first character and verify with length-aware compare.
            const CharType firstChar = searchString[ 0 ];
            while ( ptr <= lastPtr )
            {
                auto remaining = static_cast<size_type>( dataSize - ( ptr - buffer ) );
                const CharType* p = MemChr( ptr, firstChar, remaining );
                if ( !p || p > lastPtr )
                {
                    break;
                }

                if ( MemCmp( p, searchString, searchLen ) == 0 )
                {
                    return static_cast<size_type>( p - buffer );
                }

                // Continue search after the candidate
                ptr = p + 1;
            }

            return npos;
        }

        /// <summary>
        /// Finds the first occurrence of the specified character sequence in this string starting at the specified zero-based index.
        /// </summary>
        /// <param name="searchString">Pointer to the null-terminated character sequence to search for. May be <c>nullptr</c>; treated as an empty pattern (see remarks).</param>
        /// <param name="start">Zero-based index in this string at which to begin the search. If <paramref name="start"/> is greater than the string length the function returns <see cref="BasicString::npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first matching occurrence of <paramref name="searchString"/>,
        /// or <see cref="BasicString::npos"/> if the sequence is not found or input preconditions are not met.
        /// </returns>
        /// <remarks>
        /// <list type="bullet">
        ///   <item><description>Empty-pattern semantics follow <c>std::string</c>: when <paramref name="searchString"/> is <c>nullptr</c> or empty the function returns <paramref name="start"/> when <paramref name="start"/> is valid (<= current length); otherwise <see cref="BasicString::npos"/>.</description></item>
        ///   <item><description>Complexity: best/average-case O(n) where n is the number of characters examined. A single-character fast-path is used for improved performance.</description></item>
        ///   <item><description>The implementation is binary-safe and uses repository memory helpers (for example <c>MemChr</c>/<c>MemCmp</c>); it does not allocate in the common paths.</description></item>
        ///   <item><description>Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same instance concurrently.</description></item>
        /// </list>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when underlying memory or OS helpers report an error.</exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello world");
        /// auto idx = s.find("world"); // idx == 6
        /// </code>
        /// </example>
        [[nodiscard]] size_type find( const CharType* searchString, size_type start = 0 ) const
        {
            return IndexOf( searchString, start );
        }


        /// <summary>
        /// Performs a case-insensitive search for the first occurrence of the specified null-terminated character sequence.
        /// </summary>
        /// <param name="searchString">Pointer to the character sequence to search for. May be <c>nullptr</c>; <c>nullptr</c> is treated as an empty pattern.</param>
        /// <param name="start">Zero-based index within this string at which to begin the search. If <paramref name="start"/> is greater than the string length the function returns <c>npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first matching occurrence of <paramref name="searchString"/> when compared case-insensitively,
        /// or <c>BasicString::npos</c> when the pattern is not found or input preconditions are not met.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Behavior:
        /// - Empty-pattern semantics follow <c>std::string</c>: when <paramref name="searchString"/> is <c>nullptr</c> or empty the function
        ///   returns <paramref name="start"/> if <paramref name="start"/> is valid (<= current length); otherwise <c>npos</c>.
        /// - Fast-path: when the pattern length is 1 the function uses a memory-based case-insensitive scan for O(n) performance without heap allocations.
        /// - For very large patterns (exceeding <c>INT_MAX</c>) the implementation avoids helpers that cast lengths to <c>int</c> and performs a safe manual
        ///   case-insensitive comparison using <c>Core::ToUpper</c>.
        /// - General case: the routine locates candidate positions of the first pattern character using a case-insensitive memory scan and verifies
        ///   the remainder using the internal case-insensitive compare helper (<c>Internal::ICompare</c>).
        /// </para>
        /// <para>
        /// Complexity: best/average O(n) where n is the number of characters examined. Worst-case depends on distribution of candidate positions.
        /// Thread-safety: this method is const and safe to call concurrently with other const operations on the same <c>BasicString</c> instance.
        /// External synchronization is required if other threads may mutate the same instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">If underlying memory or OS helpers used by repository functions (for example <c>MemIChr</c> or <c>Internal::ICompare</c>) report an error.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Case-insensitive search for "hello" starting at position 0
        /// size_t idx = str.IIndexOf( "hello", 0 );
        /// if ( idx != BasicString<char>::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
        [[nodiscard]] size_type IIndexOf( const CharType* searchString, size_type start = 0 ) const
        {
            const size_type dataSize = data_ ? data_->size_ : 0;

            // Treat nullptr as empty per length-aware overload behavior.
            size_type searchLen = 0;
            if ( searchString )
            {
                searchLen = Common::Internal::LengthOf( searchString );
            }

            // Empty-pattern semantics: return start when valid.
            if ( searchLen == 0 )
            {
                return ( start <= dataSize ) ? start : npos;
            }

            // If no data, start out of range, or pattern won't fit in remaining data -> not found.
            if ( !data_ || start > dataSize || searchLen > ( dataSize - start ) )
            {
                return npos;
            }

            const CharType* buffer = data_->buffer_;
            const size_type lastStartIndex = dataSize - searchLen;
            const CharType* ptr = buffer + start;
            const CharType* lastPtr = buffer + lastStartIndex;

            // Precompute first character (used by fast-path and general case)
            const CharType firstChar = searchString[ 0 ];

            // Fast-path for single-character pattern (case-insensitive)
            if ( searchLen == 1 )
            {
                const size_type remaining = dataSize - start;
                const CharType* found = MemIChr( ptr, firstChar, remaining );
                return found ? static_cast<size_type>( found - buffer ) : npos;
            }

            // General case (case-insensitive search)
            // If pattern length exceeds INT_MAX we avoid calling helpers that cast lengths to int.
            constexpr size_type IntMaxSize = static_cast<size_type>( std::numeric_limits<int>::max( ) );
            if ( searchLen > IntMaxSize )
            {
                const CharType upperFirst = Core::ToUpper( firstChar );
                const size_type lastIdx = lastStartIndex;
                for ( size_type i = start; i <= lastIdx; ++i )
                {
                    if ( Core::ToUpper( buffer[ i ] ) != upperFirst )
                    {
                        continue;
                    }

                    bool match = true;
                    for ( size_type j = 1; j < searchLen; ++j )
                    {
                        if ( Core::ToUpper( buffer[ i + j ] ) != Core::ToUpper( searchString[ j ] ) )
                        {
                            match = false;
                            break;
                        }
                    }
                    if ( match )
                    {
                        return i;
                    }
                }
                return npos;
            }

            // General case:
            // - Find candidate positions of the first character using a case-insensitive memory scan (MemIChr).
            // - For each candidate compare the remainder of the pattern using the internal case-insensitive compare helper.
            {
                const size_type compareLength = searchLen - 1;
                const CharType* scanPtr = ptr;
                while ( scanPtr <= lastPtr )
                {
                    const size_type remaining = static_cast<size_type>( dataSize - ( scanPtr - buffer ) );
                    const CharType* p = MemIChr( scanPtr, firstChar, remaining );
                    if ( !p || p > lastPtr )
                    {
                        break;
                    }

                    // Compare the rest case-insensitively.
                    if ( Internal::ICompare( p + 1, compareLength, searchString + 1, compareLength ) == 0 )
                    {
                        return static_cast<size_type>( p - buffer );
                    }

                    // continue searching after the candidate
                    scanPtr = p + 1;
                }
            }

            return npos;
        }


        /// <summary>
        /// Find the first occurrence of the specified character inside the string starting at a given index.
        /// </summary>
        /// <param name="c">The character to search for. Search is performed using binary-safe memory scanning.</param>
        /// <param name="start">Zero-based index at which to start the search. If <paramref name="start"/> is greater than or equal to the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first matching character relative to the start of this string if found;
        /// otherwise <see cref="BasicString::npos"/> when the character is not found or when input conditions prevent searching.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: O(n) in the number of characters examined (where n = size() - start). The implementation uses the repository
        /// memory helper <c>MemChr</c> for an efficient binary-safe scan and does not allocate memory or throw exceptions.
        /// </para>
        /// <para>
        /// Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization is required
        /// if other threads may mutate the same <see cref="BasicString"/> instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type IndexOf( CharType c, size_type start ) const
        {
            if ( data_ && start < data_->size_ )
            {
                auto remaining = static_cast<size_type>( data_->size_ - start );
                auto* foundAt = MemChr( data_->buffer_ + start, c, remaining );
                return foundAt ? static_cast<size_type>( foundAt - data_->buffer_ ) : npos;
            }
            else
            {
                return npos;
            }
        }

        /// <summary>
        /// Finds the first occurrence of the specified character in the string, starting the search at the specified index.
        /// </summary>
        /// <param name="c">The character to locate. The search is performed from the index specified by <paramref name="start"/>.</param>
        /// <param name="start">Zero-based index at which to begin the search. If <paramref name="start"/> is greater than the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) in the number of characters examined starting at <paramref name="start"/>.
        /// - This method is a thin wrapper that forwards to <see cref="IndexOf(const CharType*, size_type, size_type)"/> for pointer-length searches.
        /// - The operation does not allocate or modify the string and is safe to call from concurrent readers.
        /// </remarks>
        [[nodiscard]] size_type find( CharType c, size_type start ) const
        {
            return IndexOf( c, start );
        }


        /// <summary>
        /// Performs a case-insensitive search for the first occurrence of the specified character starting at the given index.
        /// </summary>
        /// <param name="c">The character to locate (case-insensitive).</param>
        /// <param name="start">Zero-based index at which to begin the search. If <paramref name="start"/> is out of range the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first matching character (case-insensitive) if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) where n is the number of characters scanned.
        /// - Uses the repository helper <c>MemIChr</c> to perform a case-insensitive memory scan of the underlying buffer.
        /// - The function returns <see cref="npos"/> when the string is empty or <paramref name="start"/> is not less than the current length.
        /// - The method performs no heap allocations and does not modify the string; it is safe for concurrent read-only access.
        /// </remarks>
        [[nodiscard]] size_type IIndexOf( CharType c, size_type start ) const
        {
            if ( data_ && start < data_->size_ )
            {
                auto remaining = static_cast<size_type>( data_->size_ - start );
                auto* foundAt = MemIChr( data_->buffer_ + start, c, remaining );
                return foundAt ? static_cast<size_type>( foundAt - data_->buffer_ ) : npos;
            }
            else
            {
                return npos;
            }
        }


        /// <summary>
        /// Finds the first occurrence of the specified character in the string, starting the search at the specified index.
        /// </summary>
        /// <param name="c">The character to locate. The search is performed from the index specified by <paramref name="start"/>.</param>
        /// <param name="start">Zero-based index at which to begin the search. If <paramref name="start"/> is greater than the string length the function returns <see cref="npos"/>.</param>
        /// <returns>
        /// The zero-based index of the first matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// - Alias for <see cref="IndexOf(CharType, size_type)"/> provided for API compatibility with standard container naming.
        /// - Complexity and semantics mirror <see cref="IndexOf(CharType, size_type)"/>: O(n) scan, non-allocating, safe for concurrent readers.
        /// </remarks>
        [[nodiscard]] size_type find_first_of( CharType c, size_type start ) const
        {
            return IndexOf( c, start );
        }

        /// <summary>
        /// Finds the first character position in the string for which the supplied predicate returns true.
        /// </summary>
        /// <param name="test">
        /// A unary predicate invoked for each character. The predicate must be callable with a single 
        /// argument of type <c>CharType</c> and must return a <c>bool</c>. The predicate may accept 
        /// the character by value or by const reference. The predicate must be well-formed for all 
        /// characters in the string and must not rely on mutating this string's storage.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to begin the search. If <paramref name="start"/> is greater than 
        /// or equal to the string length the function returns <see cref="BasicString::npos"/>.
        /// </param>
        /// <returns>
        /// The zero-based index of the first character for which <paramref name="test"/> returns true. 
        /// Returns <see cref="BasicString::npos"/> when no such character is found or when the 
        /// input start index is out of range.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n - start) where n is the string length. The predicate is invoked once per examined character.
        /// - This method does not allocate heap memory and is safe to call concurrently with other const operations.
        /// - The predicate is executed in the caller's context; if the predicate throws, the exception propagates to the caller.
        /// - The function performs no synchronization; callers must provide external synchronization if other threads may mutate the same BasicString instance.
        /// </remarks>
        /// <exception cref="std::exception">Any exception thrown by the predicate is propagated to the caller.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find first digit in an AnsiString s
        /// auto idx = s.IndexOf( [](char c){ return Internal::IsDigit(c); } );
        /// if ( idx != AnsiString::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
        template<typename Predicate>
			requires std::is_invocable_r_v<bool, Predicate, CharType>
        [[nodiscard]] size_type IndexOf( Predicate test, size_type start = 0 ) const
        {
            const size_type len = size( );
            if ( !data_ || start >= len )
            {
                return npos;
            }

            const CharType* buf = data_->buffer_;
            for ( size_type i = start; i < len; ++i )
            {
                // works for predicates taking value or const-ref
                if ( test( buf[ i ] ) )
                {
                    return i;
                }
            }
            return npos;
        }

        /// <summary>
        /// Finds the first character position in the string for which the provided predicate returns <c>true</c>.
        /// </summary>
        /// <param name="test">A predicate that is invoked for each candidate position. It must be invocable as <c>bool(const CharType*, size_type)</c>.
        /// The predicate receives a pointer to the current character position and the number of characters remaining from that position to the end.
        /// The predicate should return <c>true</c> when the sequence starting at the provided pointer matches the desired condition.</param>
        /// <param name="start">Zero-based index at which to begin the search. When <c>start</c> is greater than or equal to the string length the function returns <c>BasicString::npos</c>.</param>
        /// <returns>
        /// The zero-based index of the first position where <paramref name="test"/> returns <c>true</c>. If no position satisfies the predicate the method returns <c>BasicString::npos</c>.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n * cost(test)) where n is the number of characters examined and <c>cost(test)</c> is the cost of evaluating the predicate.
        /// - The method performs no heap allocations and is safe for read-only access patterns. It does not force unique ownership of the internal buffer.
        /// - The predicate is invoked with a pointer into the string's internal buffer; the pointer is valid only for the duration of the call.
        /// - Thread-safety: this const method is safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same instance concurrently.
        /// - The caller is responsible for ensuring the predicate behaves correctly when supplied with the pointer and remaining length; e.g. it must not dereference beyond the supplied length.
        /// </remarks>
        /// <exception cref="std::exception">If the provided predicate throws, the exception propagates to the caller.</exception>
        template<typename Predicate>
            requires std::is_invocable_r_v<bool, Predicate, const CharType*, size_type>
        [[nodiscard]] size_type IndexOf( Predicate test, size_type start = 0 ) const
        {
            if ( data_ && start < data_->size_ )
            {
                const CharType* pStart = &data_->buffer_[ start ];
                size_type remainingLength = data_->size_ - start;
                while ( remainingLength )
                {
                    if ( test( pStart, remainingLength ) )
                    {
                        return start;
                    }
                    --remainingLength;
                    ++pStart;
                    ++start;
                }
            }
            return npos;
        }

        /// <summary>
        /// Searches the string for the first position where the supplied predicate returns <c>true</c>.
        /// </summary>
        /// <param name="test">
        /// A callable invoked for each candidate position. It must be invocable as 
        /// <c>bool(const CharType* pos, const CharType* end)</c> where <c>pos</c> points to the candidate 
        /// start within the string buffer and <c>end</c> points one past the last character.
        /// The predicate must not read or dereference memory beyond <c>end</c>. The predicate returns 
        /// <c>true</c> when the pattern matches at <c>pos</c>.
        /// </param>
        /// <param name="start">
        /// Zero-based index within the string to begin the search. Valid range is <c>0..Length()</c>. A value equal to <c>Length()</c>
        /// is allowed to permit predicates that match an empty sequence at the end of the string.
        /// </param>
        /// <returns>
        /// The zero-based index of the first position where <paramref name="test"/> returns <c>true</c>.
        /// If no matching position is found the function returns <see cref="npos"/>.
        /// </returns>
        /// <remarks>
        /// This overload performs a linear scan starting at <paramref name="start"/> and invokes <paramref name="test"/> for each candidate position.
        /// The method itself performs no allocations and is const-qualified; it is safe to call concurrently with other const operations on the same
        /// BasicString instance. If other threads mutate the same instance concurrently, external synchronization is required.
        /// The predicate is responsible for validating its read accesses and must not dereference past the supplied <c>end</c> pointer.
        /// Exceptions thrown by the predicate propagate to the caller.
        /// Complexity: O(n) invocations of <paramref name="test"/> in the worst case where n is the number of candidate positions examined.
        /// </remarks>
        template<typename Predicate>
            requires std::is_invocable_r_v<bool, Predicate, const CharType*, const CharType*>
        [[nodiscard]] size_type IndexOf( Predicate test, size_type start = 0 ) const
        {
            // Allow checking at position == length to support predicates that match an empty
            // sequence at the end. Predicate must not dereference beyond endPtr.

			const size_type length = size( );
            if ( data_ == nullptr || start > length )
            {
                return npos;
            }

            const CharType* beginPtr = data_->buffer_;
            const CharType* endPtr = beginPtr + length;
            
            for ( size_type i = start; i <= length; ++i )
            {
                const CharType* pos = beginPtr + i;
                if ( test( pos, endPtr ) )
                {
                    return i;
                }
            }

            return npos;
        }




        /// <summary>
        /// Finds the last (rightmost) occurrence of a specified character sequence in this string by searching backwards.
        /// </summary>
        /// <param name="searchString">Pointer to the character sequence to search for. The pointer may be <c>nullptr</c>, but when <c>nullptr</c> or when <paramref name="searchStringLength"/> is zero the function returns <see cref="npos"/>.</param>
        /// <param name="searchStringLength">Number of characters in <paramref name="searchString"/>. The search is performed for exactly this many characters. If this value is zero the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index in this string to start the backwards search from. If greater than the highest possible match position the value is clamped to the highest valid start index so the pattern can still fit.</param>
        /// <returns>
        /// The zero-based index of the first character of the last occurrence of the specified sequence when scanning backwards from <paramref name="start"/>.
        /// Returns <see cref="npos"/> if no match is found or when inputs prevent searching (for example: empty pattern, null pointer pattern, or this string is empty).
        /// </returns>
        /// <remarks>
        /// <para>
        /// Behavior:
        /// - If <paramref name="searchStringLength"/> == 0, or <paramref name="searchString"/> == <c>nullptr</c>, or this string has no data,
        ///   the function returns <see cref="npos"/> (no match).
        /// - When <paramref name="start"/> is larger than the highest valid index where the pattern can begin,
        ///   it is clamped to the highest possible starting position so the pattern can still fit in the remaining characters.
        /// - For a single-character pattern an optimized backward scan is used which compares characters directly.
        /// - For multi-character patterns the implementation compares the candidate substring using the internal, length-aware compare helper.
        /// </para>
        /// <para>
        /// Complexity:
        /// - Worst-case O(N * M) where N is the number of characters examined and M is the pattern length.
        /// - The single-character fast-path is O(N).
        /// </para>
        /// <para>
        /// Thread-safety:
        /// - This is a const operation and safe to call concurrently with other const operations on the same instance.
        /// - External synchronization is required if other threads may mutate the same instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown when underlying comparison helpers (for example locale-aware routines used by the internal compare) report an OS error.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find last occurrence of "abc" starting from the end
        /// size_t idx = str.LastIndexOf( "abc", 3, str.Length() );
        /// if ( idx != BasicString<char>::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
        [[nodiscard]] size_type LastIndexOf( const CharType* searchString, size_type searchStringLength, size_type start ) const
        {
            if ( searchStringLength == 0 || searchString == nullptr || !data_ || searchStringLength > data_->size_ )
            {
                return npos;
            }

            // Clamp start to the highest possible match position
            size_type maxStart = data_->size_ - searchStringLength;
            if ( start > maxStart )
            {
                start = maxStart;
            }

            // Backwards scan from start down to 0 (inclusive)
            if ( searchStringLength == 1 )
            {
                CharType target = *searchString;
                for ( size_type i = start + 1; i-- > 0; )
                {
                    if ( data_->buffer_[ i ] == target )
                    {
                        return i;
                    }
                }
            }
            else
            {
                for ( size_type i = start + 1; i-- > 0; )
                {
                    // safe: i <= maxStart so i + searchStringLength <= data_->size_
                    if ( Internal::Compare( &data_->buffer_[ i ], searchStringLength, searchString, searchStringLength ) == 0 )
                    {
                        return i;
                    }
                }
            }

            return npos;
        }


        /// <summary>
        /// Performs a backward, case-insensitive search for the last occurrence of the specified substring.
        /// </summary>
        /// <param name="searchString">
        /// Pointer to the substring to search for. May be <c>nullptr</c> only when <paramref name="searchStringLength"/> == 0.
        /// </param>
        /// <param name="searchStringLength">
        /// Number of characters in <paramref name="searchString"/>. Must be greater than zero for a meaningful search.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to start the backward search. If greater than the highest possible start position the search is clamped.
        /// </param>
        /// <returns>
        /// The zero-based index of the last occurrence of the case-insensitive substring within this string,
        /// or <see cref="BasicString::npos"/> when no match is found or input preconditions are not met.
        /// </returns>
        /// <remarks>
        /// The function first validates inputs and clamps <paramref name="start"/> to the highest index where the pattern can fit.
        /// For a single-character pattern a tight backward scan is performed using <c>Core::ToUpper</c> and direct character comparison.
        /// For multi-character patterns the routine iterates backwards and calls <c>Internal::ICompare</c> at each candidate position
        /// to perform a case-insensitive comparison of the full pattern. The search is binary-safe and uses repository helpers
        /// for comparisons. Complexity is O(N * M) in the worst-case (N = characters scanned, M = pattern length), with the single-character
        /// path being O(N). This method is const and safe for concurrent read-only access; external synchronization is required
        /// if other threads may mutate the same string concurrently.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying memory or OS helper functions invoked by the comparison helpers report an error.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find last case-insensitive occurrence of "ab" starting from end
        /// auto idx = str.ILastIndexOf( L"ab", 2, BasicString<wchar_t>::npos );
        /// if ( idx != BasicString<wchar_t>::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
        [[nodiscard]] size_type ILastIndexOf( const CharType* searchString, size_type searchStringLength, size_type start ) const
        {
            if ( searchStringLength == 0 || searchString == nullptr || !data_ || searchStringLength > data_->size_ )
            {
                return npos;
            }

            // Clamp start to the highest possible match position
            size_type maxStart = data_->size_ - searchStringLength;
            if ( start > maxStart )
            {
                start = maxStart;
            }

            // Backwards scan from start down to 0 (inclusive)
            if ( searchStringLength == 1 )
            {
                CharType target = Core::ToUpper( *searchString );
                for ( size_type i = start + 1; i-- > 0; )
                {
                    if ( Core::ToUpper( data_->buffer_[ i ] ) == target )
                    {
                        return i;
                    }
                }
            }
            else
            {
                for ( size_type i = start + 1; i-- > 0; )
                {
                    // safe: i <= maxStart so i + searchStringLength <= data_->size_
                    if ( Internal::ICompare( &data_->buffer_[ i ], searchStringLength, searchString, searchStringLength ) == 0 )
                    {
                        return i;
                    }
                }
            }

            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified <see cref="BasicString"/> in this string.
        /// </summary>
        /// <param name="searchString">The string to search for. May be empty; when empty the call will return <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last occurrence of <paramref name="searchString"/> or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based overload when the search string exposes an internal buffer.
        /// The search scans backward from <paramref name="start"/> (clamped to the last valid index). The method is const and
        /// safe to call concurrently with other const operations; external synchronization is required when the object may be mutated concurrently.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        [[nodiscard]] size_type LastIndexOf( const BasicString& searchString, size_type start = npos ) const
        {
            auto* searchData = searchString.data_;
            if ( searchData )
            {
                return LastIndexOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified contiguous container-like sequence in this string.
        /// </summary>
        /// <param name="searchString">A contiguous container-like object (for example a span or string_view) whose element type equals the string character type. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last occurrence of the sequence or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// This templated overload forwards to the pointer/length based implementation to avoid temporaries.
        /// The container element type must match the string's character type. Thread-safety and allocation notes mirror the pointer/length overload.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type> ,CharType>
        [[nodiscard]] size_type LastIndexOf( const SpanT& searchString, size_type start = npos ) const
        {
            return LastIndexOf( searchString.data(), searchString.size(), start );
        }

        /// <summary>
        /// Finds the last occurrence of the specified <see cref="BasicString"/> in this string using a case-insensitive comparison.
        /// </summary>
        /// <param name="searchString">The string to search for (case-insensitive). May be empty; when empty the call will return <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last case-insensitive match or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// This overload forwards to the pointer/length based case-insensitive implementation when the search string exposes an internal buffer.
        /// Comparisons are performed case-insensitively according to the library's case conversion helpers. The method is const and
        /// safe for concurrent read-only access; external synchronization is required for concurrent writers.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        [[nodiscard]] size_type ILastIndexOf( const BasicString& searchString, size_type start = npos ) const
        {
            auto* searchData = searchString.data_;
            if ( searchData )
            {
                return ILastIndexOf( searchData->buffer_, searchData->size_, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified contiguous container-like sequence in this string using a case-insensitive comparison.
        /// </summary>
        /// <param name="searchString">A contiguous container-like object whose element type equals the string character type. Comparison is case-insensitive. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last case-insensitive match or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// This templated overload forwards to the pointer/length based case-insensitive helper to avoid creating temporaries.
        /// Use this overload to perform case-insensitive searches for container-like inputs (for example string_view).
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        template<ContiguousContainerLike SpanT>
            requires std::is_same_v< std::remove_cvref_t<typename SpanT::value_type>, CharType>
        [[nodiscard]] size_type ILastIndexOf( const SpanT& searchString, size_type start = npos ) const
        {
            return ILastIndexOf( searchString.data( ), searchString.size( ), start );
        }

        /// <summary>
        /// Finds the last occurrence of the specified null-terminated or pointer-length character sequence in this string.
        /// </summary>
        /// <param name="searchString">Pointer to the pattern to search for. May be <c>nullptr</c>; treated as empty. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last occurrence or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// The function computes the length of <paramref name="searchString"/> using <c>LengthOf</c> and forwards to the length-aware overload.
        /// If the computed length is zero the function returns <see cref="npos"/>. Thread-safety: const and safe for concurrent read-only access.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        [[nodiscard]] size_type LastIndexOf( const CharType* searchString, size_type start = npos ) const
        {
            size_type length = LengthOf( searchString );
            if ( length )
            {

                return LastIndexOf( searchString, length, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified null-terminated or pointer-length character sequence in this string using a case-insensitive comparison.
        /// </summary>
        /// <param name="searchString">Pointer to the pattern to search for (case-insensitive). May be <c>nullptr</c>; treated as empty. When empty the function returns <see cref="npos"/>.</param>
        /// <param name="start">Zero-based index at which to start the backward search. Defaults to <see cref="npos"/> to indicate the end of the string.</param>
        /// <returns>The zero-based index of the last case-insensitive match or <see cref="npos"/> when not found.</returns>
        /// <remarks>
        /// The function computes the length of <paramref name="searchString"/> using <c>LengthOf</c> and forwards to the length-aware case-insensitive overload.
        /// Use this overload for null-terminated C-style inputs when a case-insensitive search is required.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying memory or OS helpers report an error.</exception>
        [[nodiscard]] size_type ILastIndexOf( const CharType* searchString, size_type start = npos ) const
        {
            size_type length = LengthOf( searchString );
            if ( length )
            {

                return ILastIndexOf( searchString, length, start );
            }
            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified character in the string, searching 
        /// backwards from the given start index.
        /// </summary>
        /// <param name="c">
        /// The character to locate in the string.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to start the backward search. When greater than the 
        /// last index the search begins at the last character. Default is <c>npos</c> (search from end).
        /// </param>
        /// <returns>
        /// Zero-based index of the last matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(n) in the worst case where n is the number of characters scanned from <paramref name="start"/> backwards.
        /// The function performs no heap allocations and does not throw. The returned index is valid while the string is not modified.
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same string instance concurrently.
        /// </remarks>
        [[nodiscard]] size_type LastIndexOf( CharType c, size_type start = npos ) const noexcept
        {
            if ( data_ == nullptr || data_->size_ == 0 )
            {
                return npos;
            }

            const size_type backIndex = data_->size_ - 1;
            const size_type actualStart = std::min( start, backIndex );

            for ( size_type i = actualStart; ; --i )
            {
                if ( data_->buffer_[ i ] == c )
                {
                    return i;
                }
                if ( i == 0 )
                {
                    break;
                }
            }
            return npos;
        }

        /// <summary>
        /// Finds the last occurrence of the specified character in the string using a case-insensitive comparison,
        /// searching backwards from the given start index.
        /// </summary>
        /// <param name="c">
        /// The character to locate in the string. Comparison is performed case-insensitively using <c>Core::ToUpper</c>.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to start the backward search. When greater than the 
        /// last index the search begins at the last character. Default is <c>npos</c> (search from end).
        /// </param>
        /// <returns>
        /// Zero-based index of the last matching character if found; otherwise <see cref="BasicString::npos"/>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(n) in the worst case where n is the number of characters scanned from <paramref name="start"/> backwards.
        /// This method converts characters via <c>Core::ToUpper</c> for comparison. The function performs no heap allocations and does not throw.
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads may mutate the same string instance concurrently.
        /// </remarks>
        [[nodiscard]] size_type ILastIndexOf( CharType c, size_type start = npos ) const
        {
            c = Core::ToUpper( c );
            if ( data_ == nullptr || data_->size_ == 0 )
            {
                return npos;
            }

            const size_type backIndex = data_->size_ - 1;
            const size_type actualStart = std::min( start, backIndex );

            for ( size_type i = actualStart; ; --i )
            {
                if ( Core::ToUpper( data_->buffer_[ i ] ) == c )
                {
                    return i;
                }
                if ( i == 0 )
                {
                    break;
                }
            }
            return npos;
        }

        /// <summary>
        /// Finds the last index (searching backward) of the first character in the string for which the supplied predicate returns <c>true</c>.
        /// </summary>
        /// <param name="test">
        /// A callable that accepts a <c>CharType</c> and returns <c>bool</c>. The predicate is 
        /// invoked for each character examined, starting at <paramref name="start"/> and moving 
        /// backwards.
        /// </param>
        /// <param name="start">
        /// Zero-based index where the backward search begins. If <paramref name="start"/> is 
        /// greater than or equal to the string length the search starts at the last character. 
        /// Defaults to <c>npos</c> to indicate the end of the string.
        /// </param>
        /// <returns>
        /// The zero-based index of the last character that satisfies <paramref name="test"/>; 
        /// returns <c>BasicString::npos</c> if no matching character is found or the string is empty.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) in the number of characters scanned (scans from <paramref name="start"/> towards the beginning).
        /// - Thread-safety: This is a const operation and is safe to call concurrently with other const methods. External synchronization is required if other threads may modify the same instance concurrently.
        /// - The predicate should not mutate the string or rely on side-effects; prefer noexcept predicates for best performance.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Find the last digit character in the string:
        /// auto idx = s.LastIndexOf([](CharType c){ return Internal::IsDigit(c); });
        /// if ( idx != BasicString<CharType>::npos ) { /* found at idx */ }
        /// </code>
        /// </example>
		template<typename Predicate>
			requires std::is_invocable_r_v<bool, Predicate, CharType>
        [[nodiscard]] size_type LastIndexOf( Predicate test, size_type start = npos ) const
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return npos;
            }

            if ( start >= data_->size_ )
            {
                start = data_->size_ - 1;
            }

            for ( size_type i = start + 1; i-- > 0; )
            {
                if ( test( data_->buffer_[ i ] ) )
                {
                    return i;
                }
            }
            return npos;
        }

        /// <summary>
        /// Finds the last index in the string (searching backwards) for which the provided 
        /// predicate returns <c>true</c>.
        /// </summary>
        /// <param name="test">
        /// A predicate invoked for each candidate position. The predicate is called with two arguments:
        /// the pointer to the character at the candidate position and the number of characters remaining 
        /// from that position to the end of the string, <c>bool(const CharType*, size_type)</c>). 
        /// The predicate must not modify the string and must be safe to call in a const context.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to start the backward search. When <c>start == npos</c> or
        /// <c>start >= Length()</c> the search starts from the last character (<c>Length() - 1</c>).
        /// </param>
        /// <returns>
        /// The zero-based index of the last position where <paramref name="test"/> returned <c>true</c>.
        /// Returns <see cref="BasicString::npos"/> when no matching position is found or when the string is empty.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(N) in the number of characters examined.
        /// - The method performs a read-only scan of the internal buffer and does not allocate heap memory.
        /// - The pointer passed to <paramref name="test"/> points into this string's internal buffer and is valid
        ///   only for the duration of the predicate call. Callers must ensure the predicate does not retain or store
        ///   the pointer for later use.
        /// - Thread-safety: this const method is safe to call concurrently with other const operations. External
        ///   synchronization is required if other threads may mutate the same BasicString instance concurrently.
        /// - The predicate must accept the arguments <c>(const CharType*, size_type)</c> and return a <c>bool</c>.
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if the predicate invokes helpers that allocate or call OS APIs and those helpers fail.</exception>
        template<typename Predicate>
            requires std::is_invocable_r_v<bool, Predicate, const CharType*, size_type>
        [[nodiscard]] size_type LastIndexOf( Predicate test, size_type start = npos ) const
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return npos;
            }

            if ( start == npos || start >= data_->size_ )
            {
                start = data_->size_ - 1;
            }

            for ( size_type i = start; ; --i )
            {
                const CharType* ptr = &data_->buffer_[ i ];
                size_type remainingLength = data_->size_ - i;
                if ( test( ptr, remainingLength ) )
                {
                    return i;
                }
                if ( i == 0 )
                {
                    break;
                }
            }

            return npos;
        }

        /// <summary>
        /// Finds the last index in the string (searching backward) for which the provided predicate returns <c>true</c>.
        /// </summary>
        /// <param name="test">
        /// A callable object invoked for each candidate position during the backward scan. The callable
        /// is invoked as <c>test(position, end)</c> where <c>position</c> is a pointer into this string's 
        /// internal buffer at the current position and <c>end</c> is a pointer one past the last character. 
        /// The callable must return <c>true</c> to indicate a match for the given position. The predicate 
        /// should be inexpensive and must not dereference pointers past <c>end</c>. It may capture state 
        /// by value or reference; any exceptions thrown by the predicate propagate to the caller.
        /// </param>
        /// <param name="start">
        /// Zero-based index at which to begin the backward search. If <c>start</c> is greater than or 
        /// equal to the string's length the search starts at the last valid character (clamped). The 
        /// default value <c>npos</c> indicates the end of the string.
        /// </param>
        /// <returns>
        /// Zero-based index of the last character position for which <paramref name="test"/> returned <c>true</c>,
        /// or <c>BasicString::npos</c> when no matching position is found.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: O(n) in the worst case, where n is the number of characters examined when scanning backward.
        /// </para>
        /// <para>
        /// Buffer ownership and lifetime: the predicate is called with raw pointers into this string's internal buffer.
        /// Callers must not retain or use those pointers after the predicate returns unless they ensure the string's buffer
        /// remains valid (for example by calling <c>EnsureUnique()</c> and avoiding concurrent mutation).</para>
        /// <para>
        /// Thread-safety: this method is a const operation and is safe to call concurrently with other const operations
        /// on the same instance. If other threads may mutate the same string concurrently, external synchronization is required.
        /// </para>
        /// <para>
        /// Side effects: the function does not perform heap allocations. It does not modify the string.
        /// </para>
        /// </remarks>
        /// <exception cref="std::exception">Propagates any exception thrown by the supplied predicate.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find last vowel in an AnsiString s:
        /// auto idx = s.LastIndexOf( []( const char* pos, const char* end ) -> bool {
        ///     (void)end; // not used in this simple example
        ///     char c = *pos;
        ///     return c=='a'||c=='e'||c=='i'||c=='o'||c=='u';
        /// } );
        /// </code>
        /// </example>
        template<typename Predicate>
            requires std::is_invocable_r_v<bool, Predicate, const CharType*, const CharType*>
        [[nodiscard]] size_type LastIndexOf( Predicate test, size_type start = npos ) const
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return npos;
            }

            // Clamp start to last valid index
            if ( start >= data_->size_ )
            {
                start = data_->size_ - 1;
            }

            const CharType* beginPtr = data_->buffer_;
            const CharType* endPtr = beginPtr + data_->size_;
            const CharType* p = beginPtr + start;

            for ( ;; )
            {
                if ( test( p, endPtr ) )
                {
                    return static_cast<size_type>( p - beginPtr );
                }
                if ( p == beginPtr )
                {
                    break;
                }
                --p;
            }

            return npos;
        }

        /// <summary>
        /// Determines whether the character at the specified zero-based position is a space character.
        /// </summary>
        /// <param name="position">
        /// Zero-based index into the string. The caller must ensure <c>position &lt; Length()</c> for meaningful results.
        /// </param>
        /// <returns><c>
        /// true</c> when the character at <paramref name="position"/> is a space character; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This query is non-allocating and const-qualified. If the string is empty or <paramref name="position"/> is out of range the method returns <c>false</c>.
        /// The check delegates to the repository helper <c>Internal::IsSpace</c> which wraps the underlying C locale functions safely.
        /// </remarks>
        [[nodiscard]] bool IsSpace( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsSpace( data_->buffer_[position] ) != 0;
            }
            return false;
        }

        /// <summary>
        /// Determines whether the character at the specified zero-based position is a control character.
        /// </summary>
        /// <param name="position">Zero-based index into the string. The caller should ensure <c>position &lt; Length()</c> to query a valid character.</param>
        /// <returns><c>true</c> if the character at <paramref name="position"/> is a control character; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This method is const and does not allocate. When the string is empty or <paramref name="position"/> is invalid the result is <c>false</c>.
        /// The implementation delegates to <c>Internal::IsControl</c>.
        /// </remarks>
        [[nodiscard]] bool IsControl( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsControl( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a digit (0-9).
        /// </summary>
        /// <param name="position">Zero-based index into the string. Ensure <c>position &lt; Length()</c> to test a valid character.</param>
        /// <returns><c>true</c> when the character at <paramref name="position"/> is a digit; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The check is performed via <c>Internal::IsDigit</c>. The function is const, non-allocating and returns <c>false</c> for invalid positions.
        /// </remarks>
        [[nodiscard]] bool IsDigit( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsDigit( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a letter (alphabetic).
        /// </summary>
        /// <param name="position">Zero-based index into the string. The caller must ensure <c>position &lt; Length()</c> when querying.</param>
        /// <returns><c>true</c> if the character at <paramref name="position"/> is a letter; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This method is const and delegates to <c>Internal::IsLetter</c>. For empty strings or out-of-range positions the method returns <c>false</c>.
        /// </remarks>
        [[nodiscard]] bool IsLetter( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsLetter( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a letter or a digit.
        /// </summary>
        /// <param name="position">Zero-based index into the string. Ensure <c>position &lt; Length()</c> for a valid test.</param>
        /// <returns><c>true</c> when the character at <paramref name="position"/> is a letter or digit; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to <c>Internal::IsLetterOrDigit</c>. This routine is const and non-allocating; invalid positions produce <c>false</c>.
        /// </remarks>
        [[nodiscard]] bool IsLetterOrDigit( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsLetterOrDigit( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a lowercase character.
        /// </summary>
        /// <param name="position">Zero-based index into the string. The caller must ensure <c>position &lt; Length()</c> to obtain meaningful results.</param>
        /// <returns><c>true</c> if the character at <paramref name="position"/> is lowercase; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Uses <c>Internal::IsLower</c> for the classification. The method is const and returns <c>false</c> for out-of-range positions.
        /// </remarks>
        [[nodiscard]] bool IsLower( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsLower( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is an uppercase character.
        /// </summary>
        /// <param name="position">Zero-based index into the string. Ensure <c>position &lt; Length()</c> for a valid query.</param>
        /// <returns><c>true</c> when the character at <paramref name="position"/> is uppercase; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The classification is delegated to <c>Internal::IsUpper</c>. This method is const and non-allocating.
        /// </remarks>
        [[nodiscard]] bool IsUpper( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsUpper( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a punctuation character.
        /// </summary>
        /// <param name="position">Zero-based index into the string. The caller should ensure <c>position &lt; Length()</c>.</param>
        /// <returns><c>true</c> if the character at <paramref name="position"/> is punctuation; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to <c>Internal::IsPunctuation</c>. The method is const and returns <c>false</c> when the position is invalid or the string is empty.
        /// </remarks>
        [[nodiscard]] bool IsPunctuation( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsPunctuation( data_->buffer_[position] ) != 0;
            }
            return false;
        }
        /// <summary>
        /// Determines whether the character at the specified zero-based position is a white-space character.
        /// </summary>
        /// <param name="position">Zero-based index into the string. Ensure <c>position &lt; Length()</c> when calling.</param>
        /// <returns><c>true</c> when the character at <paramref name="position"/> is white-space; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This is a convenience wrapper that uses <c>Internal::IsWhiteSpace</c>. It is const, non-allocating and returns <c>false</c>
        /// if the string is empty or the index is out of range.
        /// </remarks>
        [[nodiscard]] bool IsWhiteSpace( size_type position ) const noexcept
        {
            if ( ( data_ ) && ( position < data_->size_ ) )
            {
                return Internal::IsWhiteSpace( data_->buffer_[position] ) != 0;
            }
            return false;
        }

        /// <summary>
        /// Determines whether the string is empty or consists only of white-space characters.
        /// </summary>
        /// <returns>
        /// <c>true</c> when the string contains no characters or every character in the string
        /// is considered white-space by the repository helper <c>Internal::IsWhiteSpace</c>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Complexity: O(n) where n is the number of characters in the string.
        /// </para>
        /// <para>
        /// The function is declared <c>noexcept</c> and does not allocate memory. It inspects the internal
        /// buffer if present. For empty strings this returns <c>true</c>.
        /// </para>
        /// <para>
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization
        /// is required when other threads may mutate this instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] bool IsEmptyOrWhiteSpace( ) const noexcept
        {
            if ( !data_ || data_->size_ == 0 )
            {
                return true;
            }
            for ( size_t i = 0; i < data_->size_; ++i )
            {
                if ( !Internal::IsWhiteSpace( data_->buffer_[ i ] ) )
                {
                    return false;
                }
            }
            return true;
        }



        /// <summary>
        /// Determines whether the string begins with the specified character.
        /// </summary>
        /// <param name="ch">
        /// The character to compare with the first character of the string.
        /// </param>
        /// <returns>
        /// <c>true</c> when this string is non-empty and its first character equals <paramref name="ch"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The operation is a constant-time check that accesses the internal buffer when present.
        /// It is declared <c>noexcept</c>. For an empty string this returns <c>false</c>.
        /// </para>
        /// <para>
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization
        /// is required when other threads may mutate this instance concurrently.
        /// </para>
        /// </remarks>
        [[nodiscard]] bool StartsWith( const CharType ch ) const noexcept
        {
            if ( data_ )
            {
                auto size = data_->size_;
                if ( size )
                {
                    return data_->buffer_[ 0 ] == ch;
                }
            }
            return false;
        }
        /// <summary>
        /// Alias for <see cref="StartsWith(CharType)"/>; checks whether the string begins with the specified character.
        /// </summary>
        /// <param name="ch">The character to compare with the first character of the string.</param>
        /// <returns>
        /// <c>true</c> when this string is non-empty and its first character equals <paramref name="ch"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This lowercase overload simply forwards to <see cref="StartsWith(CharType)"/> to preserve API compatibility.
        /// It is provided for naming consistency with common container interfaces.
        /// </remarks>
        [[nodiscard]] bool starts_with( const CharType ch ) const noexcept
        {
            return StartsWith( ch );
        }


        /// <summary>
        /// Determines whether this string instance begins with the specified character sequence.
        /// </summary>
        /// <param name="str">
        /// Pointer to a null-terminated character sequence to test as a prefix. 
        /// May be <c>nullptr</c>. An empty string ("") is considered a valid prefix 
        /// and matches any string.
        /// </param>
        /// <returns>
        /// <c>true</c> when the characters at the start of this string match the characters in <paramref name="str"/>;
        /// otherwise <c>false</c>. If <paramref name="str"/> is <c>nullptr</c> the function returns <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The comparison is performed as a binary, character-by-character match and stops when either the prefix is
        /// exhausted (match) or a mismatching character is encountered (no match). If the prefix is empty (first character
        /// is the terminating null) the function returns <c>true</c>. If this string has no internal data or its length is zero
        /// the function returns <c>false</c> unless the prefix is empty.
        /// </para>
        /// <para>
        /// This method is <c>noexcept</c> and does not allocate memory. It is a const operation and is safe to call
        /// concurrently with other const methods. External synchronization is required if other threads may mutate the same
        /// BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello");
        /// bool r1 = s.StartsWith("he");    // true
        /// bool r2 = s.StartsWith("hello"); // true
        /// bool r3 = s.StartsWith("hello!");// false
        /// bool r4 = s.StartsWith("");      // true (empty prefix matches)
        /// bool r5 = s.StartsWith(nullptr); // false
        /// </code>
        /// </example>
        [[nodiscard]] bool StartsWith( const CharType* str ) const noexcept
        {
            // no match
            if ( str == nullptr )
            {
                return false;
            }

            // Empty prefix is a match. 
            if ( str[ 0 ] == CharType{ 0 } )
            {
                return true;
            }

            if ( !data_ || data_->size_ == 0 )
            {
                return false;
            }

            const CharType* p = data_->buffer_;
            const CharType* s = str;

            while ( *p != CharType{ 0 } && *s != CharType{ 0 } )
            {
                if ( *p != *s )
                {
                    return false;
                }
                ++p;
                ++s;
            }

            // s must be exhausted
            return *s == CharType{ 0 };
        }
        
        /// <summary>
        /// Determines whether this string instance begins with the specified 
        /// character sequence (alias for <see cref="StartsWith"/>).
        /// </summary>
        /// <param name="str">
        /// Pointer to a null-terminated character sequence to test as a prefix. May be <c>nullptr</c>. 
        /// An empty string ("") is considered a valid prefix and matches any string.
        /// </param>
        /// <returns>
        /// <c>true</c> when the characters at the start of this string match the 
        /// characters in <paramref name="str"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This lowercase alias simply forwards to <see cref="StartsWith(const CharType*)"/> and preserves its semantics,
        /// complexity and exception-safety guarantees.
        /// </remarks>
        [[nodiscard]] bool starts_with( const CharType* str ) const
        {
            return StartsWith( str );
        }


        /// <summary>
        /// Determines whether this string begins with the specified character sequence.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare against the start of this string. May be <c>nullptr</c> when <paramref name="strLength"/> == 0.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero this function returns <c>true</c>.</param>
        /// <returns>
        /// <c>true</c> if this string starts with the specified sequence; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(<paramref name="strLength"/>). If this string is empty and <paramref name="strLength"/> &gt; 0 the function returns <c>false</c>.
        /// The comparison is binary and performed using the repository helper <c>MemCmp</c>.
        /// This method is <c>noexcept</c> and does not allocate memory.
        /// Thread-safety: safe to call concurrently with other const operations. If other threads mutate this instance external synchronization is required.
        /// </remarks>
        [[nodiscard]] bool StartsWith( const CharType* str, size_type strLength ) const noexcept
        {
            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || !str || data_->size_ < strLength )
            {
                return false;
            }

            return MemCmp( data_->buffer_, str, strLength ) == 0;
        }

        /// <summary>
        /// Determines whether this string begins with the specified character sequence using a case-insensitive comparison.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare against the start of this string. May be <c>nullptr</c> when <paramref name="strLength"/> == 0.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero this function returns <c>true</c>.</param>
        /// <returns>
        /// <c>true</c> if this string starts with the specified sequence when compared case-insensitively; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(<paramref name="strLength"/>). Comparison is case-insensitive and performed using the repository helper <c>MemICmp</c>.
        /// This method is <c>noexcept</c> and does not allocate memory.
        /// Thread-safety: safe to call concurrently with other const operations. If other threads mutate this instance external synchronization is required.
        /// </remarks>
        [[nodiscard]] bool IStartsWith( const CharType* str, size_type strLength ) const noexcept
        {
            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || !str || data_->size_ < strLength )
            {
                return false;
            }
            return MemICmp( data_->buffer_, str, strLength ) == 0;
        }

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> begins with the specified sequence.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare. May be <c>nullptr</c> when <paramref name="strLength"/> == 0.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero this function returns <c>true</c>.</param>
        /// <param name="start">Zero-based index in this string at which to begin the comparison. If <paramref name="start"/> is greater than or equal to this string's length the function returns <c>false</c>.</param>
        /// <returns>
        /// <c>true</c> if the substring starting at <paramref name="start"/> begins with the specified sequence; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(<paramref name="strLength"/>). The function validates <paramref name="start"/> and ensures the pattern fits into the remaining characters.
        /// Comparison is binary and performed using <c>MemCmp</c>. This method is <c>noexcept</c> and does not allocate memory.
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads mutate this instance.
        /// </remarks>
        [[nodiscard]] bool StartsWith( const CharType* str, size_type strLength, size_t start ) const noexcept
        {
            if ( start >= data_->size_ )
            {
                return false;
            }

            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || !str || data_->size_ < strLength + start )
            {
                return false;
            }

            return MemCmp( &data_->buffer_[start], str, strLength ) == 0;
        }

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> begins with the specified sequence using a case-insensitive comparison.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare. May be <c>nullptr</c> when <paramref name="strLength"/> == 0.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero this function returns <c>true</c>.</param>
        /// <param name="start">Zero-based index in this string at which to begin the comparison. If <paramref name="start"/> is greater than or equal to this string's length the function returns <c>false</c>.</param>
        /// <returns>
        /// <c>true</c> if the substring starting at <paramref name="start"/> begins with the specified sequence when compared case-insensitively; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Complexity: O(<paramref name="strLength"/>). Uses <c>MemICmp</c> for case-insensitive binary comparison. The method is <c>noexcept</c> and does not allocate.
        /// Thread-safety: safe to call concurrently with other const operations. External synchronization is required if other threads mutate this instance.
        /// </remarks>
        [[nodiscard]] bool IStartsWith( const CharType* str, size_type strLength, size_t start ) const noexcept
        {
            if ( start >= data_->size_ )
            {
                return false;
            }

            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || !str || data_->size_ < strLength + start )
            {
                return false;
            }

            return MemICmp( &data_->buffer_[ start ], str, strLength ) == 0;
        }


        /// <summary>
        /// Determines whether this string starts with the provided string.
        /// </summary>
        /// <param name="str">The string to test as a prefix. May be empty or contain no internal data.</param>
        /// <returns><c>true</c> when this string begins with the characters in <paramref name="str"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to the pointer/length overload <see cref="StartsWith(const CharType*, size_type)"/> when <paramref name="str"/> has internal data.
        /// Returns <c>false</c> when <paramref name="str"/> contains no internal data. Complexity is O(n) where n is the length of <paramref name="str"/>.
        /// Thread-safety: safe to call from multiple threads for const access. No allocation is performed.
        /// </remarks>
        [[nodiscard]] bool StartsWith( const BasicString& str ) const
        {
            if ( str.data_ )
            {
                return StartsWith( str.data_->buffer_, str.data_->size_ );
            }
            else
            {
                return false;
            }
        }

        /// <summary>
        /// Determines whether this string starts with the provided string using a case-insensitive comparison.
        /// </summary>
        /// <param name="str">The string to test as a prefix. May be empty or contain no internal data.</param>
        /// <returns><c>true</c> when this string begins with the characters in <paramref name="str"/>, ignoring case; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to the pointer/length overload <see cref="IStartsWith(const CharType*, size_type)"/> when <paramref name="str"/> has internal data.
        /// Returns <c>false</c> when <paramref name="str"/> contains no internal data. Complexity is O(n) where n is the length of <paramref name="str"/>.
        /// Case-insensitive comparison uses the library's character conversion helpers. Thread-safety: const.
        /// </remarks>
        [[nodiscard]] bool IStartsWith( const BasicString& str ) const
        {
            if ( str.data_ )
            {
                return IStartsWith( str.data_->buffer_, str.data_->size_ );
            }
            else
            {
                return false;
            }
        }

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> starts with the provided string.
        /// </summary>
        /// <param name="str">The string to test as a prefix. May be empty or contain no internal data.</param>
        /// <param name="start">Zero-based character index in this string at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> begins with <paramref name="str"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to the pointer/length overload <see cref="StartsWith(const CharType*, size_type, size_type)"/> when <paramref name="str"/> has internal data.
        /// If <paramref name="str"/> has no internal data the function returns <c>false</c>. Complexity is O(n) where n is the length of <paramref name="str"/>.
        /// The function pads or validates <paramref name="start"/> according to underlying overload semantics.
        /// </remarks>
        [[nodiscard]] bool StartsWith( const BasicString& str, size_type start ) const
        {
            if ( str.data_ )
            {
                return StartsWith( str.data_->buffer_, str.data_->size_, start );
            }
            else
            {
                return false;
            }
        }

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> starts with the provided string, ignoring case.
        /// </summary>
        /// <param name="str">The string to test as a prefix. May be empty or contain no internal data.</param>
        /// <param name="start">Zero-based character index in this string at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> begins with <paramref name="str"/>, ignoring case; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Delegates to the pointer/length overload <see cref="IStartsWith(const CharType*, size_type, size_type)"/> when <paramref name="str"/> has internal data.
        /// Returns <c>false</c> when <paramref name="str"/> contains no internal data. Complexity is O(n) where n is the length of <paramref name="str"/>.
        /// Case-insensitive comparison uses the library's character conversion helpers. Thread-safety: const.
        /// </remarks>
        [[nodiscard]] bool IStartsWith( const BasicString& str, size_type start ) const
        {
            if ( str.data_ )
            {
                return IStartsWith( str.data_->buffer_, str.data_->size_, start );
            }
            else
            {
                return false;
            }
        }

        /// <summary>
        /// Determines whether this string starts with the content of a contiguous container.
        /// </summary>
        /// <typeparam name="T">Type of the contiguous container. Its element type must match the string character type.</typeparam>
        /// <param name="container">The container providing the prefix characters. Must expose contiguous storage via data() and size().</param>
        /// <returns><c>true</c> when this string begins with the characters in <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This overload is constrained to contiguous container-like types whose element type equals the string character type.
        /// It forwards to <see cref="StartsWith(const CharType*, size_type)"/> and performs no allocation. Complexity O(n).
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool StartsWith( const T& container ) const noexcept
        {
            return StartsWith( container.data(), container.size() );
		}

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> starts with the content of a contiguous container.
        /// </summary>
        /// <typeparam name="T">Type of the contiguous container. Its element type must match the string character type.</typeparam>
        /// <param name="container">The container providing the prefix characters. Must expose contiguous storage via data() and size().</param>
        /// <param name="start">Zero-based character index in this string at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> begins with the characters in <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Forwards to <see cref="StartsWith(const CharType*, size_type, size_type)"/>. No allocation performed. Complexity O(n).
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool StartsWith( const T& container, size_type start ) const noexcept
        {
            return StartsWith( container.data( ), container.size( ), start );
        }

        /// <summary>
        /// Determines whether this string starts with the content of a contiguous container using a case-insensitive comparison.
        /// </summary>
        /// <typeparam name="T">Type of the contiguous container. Its element type must match the string character type.</typeparam>
        /// <param name="container">The container providing the prefix characters. Must expose contiguous storage via data() and size().</param>
        /// <returns><c>true</c> when this string begins with the characters in <paramref name="container"/>, ignoring case; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Forwards to <see cref="IStartsWith(const CharType*, size_type)"/>. Case-insensitive comparison uses library helpers. Complexity O(n).
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool IStartsWith( const T& container ) const noexcept
        {
            return IStartsWith( container.data( ), container.size( ) );
        }

        /// <summary>
        /// Determines whether the substring of this string starting at <paramref name="start"/> starts with the content of a contiguous container using a case-insensitive comparison.
        /// </summary>
        /// <typeparam name="T">Type of the contiguous container. Its element type must match the string character type.</typeparam>
        /// <param name="container">The container providing the prefix characters. Must expose contiguous storage via data() and size().</param>
        /// <param name="start">Zero-based character index in this string at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> begins with the characters in <paramref name="container"/>, ignoring case; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Forwards to <see cref="IStartsWith(const CharType*, size_type, size_type)"/>. No allocation performed in common paths. Complexity O(n).
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool IStartsWith( const T& container, size_type start ) const noexcept
        {
            return IStartsWith( container.data( ), container.size( ), start );
        }

        /// <summary>
        /// Alias for <see cref="StartsWith(const BasicString&)"/>.
        /// </summary>
        /// <param name="str">The string to test as a prefix.</param>
        /// <returns><c>true</c> when this string starts with <paramref name="str"/>; otherwise <c>false</c>.</returns>
        [[nodiscard]] bool starts_with( const BasicString& str ) const noexcept
        {
            return StartsWith( str );
        }

        /// <summary>
        /// Alias for <see cref="StartsWith(const BasicString&, size_type)"/>.
        /// </summary>
        /// <param name="str">The string to test as a prefix.</param>
        /// <param name="start">Zero-based index at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> starts with <paramref name="str"/>; otherwise <c>false</c>.</returns>
        [[nodiscard]] bool starts_with( const BasicString& str, size_type start ) const noexcept
        {
            return StartsWith( str, start );
        }

        /// <summary>
        /// Alias template for <see cref="StartsWith(const T&)"/> for contiguous container-like types.
        /// </summary>
        /// <typeparam name="T">Contiguous container-like type whose element type equals the string character type.</typeparam>
        /// <param name="str">The container providing the prefix characters.</param>
        /// <returns><c>true</c> when this string starts with the characters in <paramref name="str"/>; otherwise <c>false</c>.</returns>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool starts_with( const T& str ) const noexcept
        {
            return StartsWith( str );
        }

        /// <summary>
        /// Alias template for <see cref="StartsWith(const T&, size_type)"/> for contiguous container-like types.
        /// </summary>
        /// <typeparam name="T">Contiguous container-like type whose element type equals the string character type.</typeparam>
        /// <param name="str">The container providing the prefix characters.</param>
        /// <param name="start">Zero-based index at which to begin the test.</param>
        /// <returns><c>true</c> when the substring beginning at <paramref name="start"/> starts with the characters in <paramref name="str"/>; otherwise <c>false</c>.</returns>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool starts_with( const T& str, size_type start ) const noexcept
        {
            return StartsWith( str, start );
        }


        /// <summary>
        /// Determines whether this string instance begins with the specified prefix using a case-insensitive comparison.
        /// </summary>
        /// <param name="str">Pointer to a null-terminated character sequence representing the prefix to test. May be <c>nullptr</c>. The function treats the pointer as a sequence of characters of the same <c>CharType</c> as the string.</param>
        /// <returns>
        /// <c>true</c> when the prefix is non-null and this string starts with the characters in <paramref name="str"/>,
        /// comparing characters case-insensitively; otherwise <c>false</c>. A null <paramref name="str"/> always returns <c>false</c>.
        /// An empty prefix (zero-length string) returns <c>true</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The comparison is performed character-by-character using <c>Core::ToUpper</c> to achieve case-insensitive matching.
        /// The method returns early on the first mismatching character. If this string has no internal data or its length is zero
        /// the method returns <c>false</c> except when the prefix is empty (which is considered a match).
        /// </para>
        /// <para>
        /// Complexity: O(P) where P is the length of the provided prefix. The method does not allocate heap memory.
        /// </para>
        /// <para>
        /// Thread-safety: the method is a const operation and is safe to call concurrently with other const methods.
        /// External synchronization is required if other threads may concurrently mutate the same instance.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown by underlying repository helpers (for example if locale or OS helpers used internally fail).</exception>
        /// <example>
        /// <code language="cpp">
        /// // Case-insensitive prefix test
        /// BasicString<char> s("HelloWorld");
        /// bool starts = s.IStartsWith("hello"); // true
        /// </code>
        /// </example>
        [[nodiscard]] bool IStartsWith( const CharType* str ) const noexcept
        {
            // no match
            if ( str == nullptr )
            {
                return false;
            }

            // Empty prefix is a match. 
            if ( str[ 0 ] == CharType{ 0 } )
            {
                return true;
            }

            if ( !data_ || data_->size_ == 0 )
            {
                return false;
            }

            const CharType* p = data_->buffer_;
            const CharType* s = str;

            while ( *p != CharType{ 0 } && *s != CharType{ 0 } )
            {
                if ( Core::ToUpper( *p ) != Core::ToUpper( *s ) )
                {
                    return false;
                }
                ++p;
                ++s;
            }

            // s must be exhausted
            return *s == CharType{ 0 };
        }

        /// <summary>
        /// Determines whether this string ends with the specified character.
        /// </summary>
        /// <param name="ch">The character to compare against the last character of the string. Comparison is performed using an ordinal (exact) match.</param>
        /// <returns>
        /// <c>true</c> if the string is not empty and its last character equals <paramref name="ch"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This method performs a constant-time check and does not allocate memory.
        /// It safely handles empty strings and returns <c>false</c> when the string has no characters.
        /// The call is safe for concurrent readers (const usage); external synchronization is required if other threads may mutate the instance.
        /// </remarks>
        [[nodiscard]] bool EndsWith( const CharType ch ) const noexcept
        {
            if ( data_  )
            {
                auto size = data_->size_;
                if ( size )
                {
                    return data_->buffer_[ size - 1 ] == ch;
                }
            }
            return false;
        }

        /// <summary>
        /// Determines whether this string ends with the specified character using a case-insensitive comparison.
        /// </summary>
        /// <param name="ch">The character to compare against the last character of the string. Comparison is performed case-insensitively.</param>
        /// <returns>
        /// <c>true</c> if the string is not empty and its last character equals <paramref name="ch"/> when compared case-insensitively; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Comparison is performed by converting both the stored character and <paramref name="ch"/> to their uppercase forms via <c>Core::ToUpper</c>.
        /// This method does not allocate memory and is noexcept. It is safe for concurrent readers; external synchronization is required for concurrent writers.
        /// </remarks>
        [[nodiscard]] bool IEndsWith( const CharType ch ) const noexcept
        {
            if ( data_ )
            {
                auto size = data_->size_;
                if ( size )
                {
                    return Core::ToUpper( data_->buffer_[ size - 1 ] ) == Core::ToUpper( ch );
                }
            }
            return false;
        }


        /// <summary>
        /// Determines whether this string ends with the specified character.
        /// </summary>
        /// <param name="ch">The character to test for at the end of the string. Precondition: none (function handles empty strings).</param>
        /// <returns>
        /// <c>true</c> when the last character of this string equals <paramref name="ch"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// This is a noexcept, non-allocating convenience wrapper that forwards to the internal
        /// <c>EndsWith</c> implementation which performs the actual check. Callers may use this
        /// method in performance-sensitive code paths; it does not modify the string or its ownership.
        /// </remarks>
        [[nodiscard]] bool ends_with( const CharType ch ) const noexcept
        {
            return EndsWith( ch );
        }

        /// <summary>
        /// Determines whether this string ends with the specified character sequence.
        /// </summary>
        /// <param name="str">
        /// Pointer to the character sequence to test for as a suffix. May be <c>nullptr</c>, 
        /// in which case the method returns <c>false</c>.
        /// </param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. 
        /// When zero the method returns <c>true</c> (empty sequence is a suffix of any string).</param>
        /// <returns>
        /// <c>true</c> when this string ends with the sequence specified by <paramref name="str"/> and 
        /// <paramref name="strLength"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The comparison is binary and length-aware: exactly <paramref name="strLength"/> characters are compared
        /// from the end of this string against <paramref name="str"/> using the repository helper <c>MemCmp</c>.
        /// The method does not perform locale-aware or case-insensitive comparison; use the appropriate comparison helpers
        /// for those semantics.
        /// </para>
        /// <para>
        /// Behaviour:
        /// - If <paramref name="str"/> is <c>nullptr</c> the function returns <c>false</c>.
        /// - If <paramref name="strLength"/> is zero the function returns <c>true</c>.
        /// - If this string is shorter than <paramref name="strLength"/> the function returns <c>false</c>.
        /// </para>
        /// <para>
        /// Complexity: O(n) where n is <paramref name="strLength"/>. The routine performs no heap allocations and is marked <c>noexcept</c>.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello");
        /// bool ends = s.EndsWith("lo", 2); // true
        /// </code>
        /// </example>
        [[nodiscard]] bool EndsWith( const CharType* str, size_type strLength ) const noexcept
        {
            if ( str == nullptr )
            {
                return false;
            }

            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || strLength > data_->size_ )
            {
                return false;
            }

            return MemCmp( &data_->buffer_[ data_->size_ - strLength ], str, strLength ) == 0;
        }

        /// <summary>
        /// Determines whether the string ends with the specified character sequence terminating 
        /// at the given end index.
        /// </summary>
        /// <param name="str">
        /// Pointer to the character sequence to compare against the end of the string. May be <c>nullptr</c> 
        /// only when <paramref name="strLength"/> == 0.
        /// </param>
        /// <param name="strLength">
        /// The number of characters in <paramref name="str"/> to compare. When zero, the function 
        /// follows <c>std::string</c>-like semantics and returns whether <paramref name="end"/> is 
        /// a valid index (<= length).
        /// </param>
        /// <param name="end">
        /// The zero-based index in this string that denotes the exclusive end position to consider 
        /// for the comparison. Values greater than the current length are clamped to the current 
        /// length.
        /// </param>
        /// <returns>
        /// <c>true</c> if the substring ending at <paramref name="end"/> (exclusive) has the same 
        /// sequence of characters as the provided <paramref name="str"/> of length 
        /// <paramref name="strLength"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - This method does not allocate memory and is marked <c>noexcept</c>. It performs a 
        /// binary-safe comparison of <paramref name="strLength"/> characters using the <c>MemCmp</c> 
        /// function.
        /// - Behavior details:
        ///   <list type="bullet">
        ///     <item>
        ///       <description>
        ///         When <paramref name="strLength"/> is zero the method returns <c>end &lt;= dataSize</c> 
        ///         (i.e. an empty pattern matches any valid end position).
        ///     </description></item>
        ///     <item>
        ///       <description>
        ///         If <paramref name="str"/> is <c>nullptr</c> while <paramref name="strLength"/> &gt; 0 
        ///         the function returns <c>false</c>.
        ///       </description>
        ///     </item>
        ///     <item>
        ///       <description>
        ///         If <paramref name="end"/> &gt; current length it is treated as 
        ///         the current length (clamped).
        ///       </description>
        ///     </item>
        ///     <item>
        ///       <description>
        ///         If <paramref name="strLength"/> &gt; <paramref name="end"/> the comparison 
        ///         cannot succeed and the function returns <c>false</c>.
        ///       </description>
        ///     </item>
        ///   </list>
        /// - Thread-safety: safe to call concurrently with other const operations. The returned 
        ///   pointer references internal storage only for read operations; no mutation occurs.
        /// </remarks>
        [[nodiscard]] bool EndsWith( const CharType* str, size_type strLength, size_type end ) const noexcept
        {
            const size_type dataSize = data_ ? data_->size_ : 0;

            if ( strLength == 0 )
            {
                return end <= dataSize;
            }

            if ( !data_ || !str )
            {
                return false;
            }

            if ( end > dataSize )
            {
                end = dataSize;
            }

            if ( strLength > end )
            {
                return false;
            }

            const size_type startIndex = end - strLength;
            const CharType* lhs = &data_->buffer_[ startIndex ];

            return MemCmp( lhs, str, strLength ) == 0;
        }


        /// <summary>
        /// Determines whether this string instance ends with the specified null-terminated character sequence.
        /// </summary>
        /// <param name="str">
        /// Pointer to a null-terminated character sequence to test as a suffix. May be <c>nullptr</c> 
        /// or point to an empty string; when <c>nullptr</c> the function behaves as if provided 
        /// an empty sequence.
        /// </param>
        /// <returns><c>true</c> if this string ends with the characters in <paramref name="str"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// This overload computes the length of <paramref name="str"/> using <c>LengthOf</c> and forwards
        /// to the length-aware overload <c>EndsWith(const CharType*, size_type)</c>. The operation is
        /// read-only, does not allocate heap memory and is safe to call from const contexts. The result
        /// is valid only as long as this instance is not modified. For case-insensitive suffix checks,
        /// use the corresponding case-insensitive comparison helpers if available.
        /// </remarks>
        [[nodiscard]] bool EndsWith( const CharType* str ) const noexcept
        {
            auto strLength = LengthOf( str );
			return EndsWith( str, strLength );
        }

        /// <summary>
        /// Determines whether the string ends with the specified character sequence using a case-insensitive comparison.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare as a suffix. Must not be <c>nullptr</c>.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero the function returns <c>true</c>.</param>
        /// <returns>
        /// <c>true</c> when this string ends with the provided sequence (case-insensitive); otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The comparison is performed case-insensitively by calling the repository helper <c>MemICmp</c> on the trailing
        /// <paramref name="strLength"/> characters of the internal buffer. If <paramref name="strLength"/> is greater than
        /// this string's length the function returns <c>false</c>. If <paramref name="str"/> is <c>nullptr</c> the function
        /// returns <c>false</c>. A <paramref name="strLength"/> of zero returns <c>true</c> (empty sequence is considered a suffix).
        /// </para>
        /// <para>
        /// Complexity: O(m) where m == <paramref name="strLength"/>. The function is const and noexcept and does not allocate.
        /// Callers must ensure the memory pointed to by <paramref name="str"/> is valid for <paramref name="strLength"/> characters.
        /// </para>
        /// </remarks>
        [[nodiscard]] bool IEndsWith( const CharType* str, size_type strLength ) const noexcept
        {
            if ( str == nullptr )
            {
                return false;
            }

            if ( strLength == 0 )
            {
                return true;
            }

            if ( !data_ || strLength > data_->size_ )
            {
                return false;
            }

            return MemICmp( &data_->buffer_[ data_->size_ - strLength ], str, strLength ) == 0;
        }

        /// <summary>
        /// Performs a case-insensitive check whether this string ends with the specified character sequence
        /// when considering the logical end position specified by <paramref name="end"/>.
        /// </summary>
        /// <param name="str">Pointer to the character sequence to compare. May be <c>nullptr</c> only when <paramref name="strLength"/> == 0.</param>
        /// <param name="strLength">Number of characters in <paramref name="str"/> to compare. When zero the function returns whether <paramref name="end"/> is a valid end position (<= current length).</param>
        /// <param name="end">Exclusive end index in this string to consider as the end position. If greater than the current length it is clamped to the current length.</param>
        /// <returns>
        /// <c>true</c> when the substring of this string that ends at <paramref name="end"/> and has length <paramref name="strLength"/>
        /// is equal to the provided sequence <paramref name="str"/>, using a case-insensitive comparison; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) where n == <paramref name="strLength"/>.
        /// - This routine does not allocate or throw and is declared <c>noexcept</c>.
        /// - If <paramref name="strLength"/> is zero the function follows std::string-like semantics and returns whether
        ///   <paramref name="end"/> is a valid end index (<= current size()).
        /// - If <paramref name="end"/> is greater than the current string length it will be clamped to the current length before the comparison.
        /// - Comparison is performed using the repository helper <c>MemICmp</c> which implements a binary case-insensitive memory comparison
        ///   consistent with the rest of the Harlinn.Common.Core string utilities.
        /// - Thread-safety: safe to call concurrently with other const operations. Callers must ensure external synchronization for concurrent writers.
        /// </remarks>
        [[nodiscard]] bool IEndsWith( const CharType* str, size_type strLength, size_type end ) const noexcept
        {
            const size_type dataSize = data_ ? data_->size_ : 0;

            if ( strLength == 0 )
            {
                return end <= dataSize;
            }

            if ( !data_ || !str )
            {
                return false;
            }

            if ( end > dataSize )
            {
                end = dataSize;
            }

            if ( strLength > end )
            {
                return false;
            }

            const size_type startIndex = end - strLength;
            const CharType* lhs = &data_->buffer_[ startIndex ];

            return MemICmp( lhs, str, strLength ) == 0;
        }

        /// <summary>
        /// Performs a case-insensitive suffix check for a null-terminated or pointer/length character sequence.
        /// </summary>
        /// <param name="str">Pointer to a null-terminated character sequence to test as suffix. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <c>true</c> when this string ends with the characters in <paramref name="str"/> (case-insensitive); otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - The function computes the length of <paramref name="str"/> and forwards to the length-aware overload.
        /// - Returns <c>false</c> when this string is empty or when <paramref name="str"/> is not a suffix.
        /// - No allocation is performed and the method is noexcept.
        [[nodiscard]] bool IEndsWith( const CharType* str ) const noexcept
        {
            auto strLength = LengthOf( str );
            return IEndsWith( str, strLength );
        }

        /// <summary>
        /// Tests whether this string ends with the specified null-terminated character sequence.
        /// </summary>
        /// <param name="str">Pointer to a null-terminated character sequence to test as suffix. May be <c>nullptr</c>.</param>
        /// <returns>
        /// <c>true</c> when this string ends with the characters in <paramref name="str"/> (case-sensitive); otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - Delegates to the canonical <see cref="EndsWith(const CharType*, size_t)"/> implementation using computed length.
        /// - Returns <c>false</c> when this string is empty or when <paramref name="str"/> is not a suffix.
        [[nodiscard]] bool ends_with( const CharType* str ) const
        {
            return EndsWith( str );
        }

        /// <summary>
        /// Determines whether this string ends with the contents of another <see cref="BasicString{T}"/>.
        /// </summary>
        /// <param name="str">The string whose contents will be tested as a suffix of this string.</param>
        /// <returns>
        /// <c>true</c> if this string ends with the characters contained in <paramref name="str"/> (case-sensitive); otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - If <paramref name="str"/> is empty the result is <c>false</c> (no implicit empty-suffix match is performed here).
        /// - The implementation performs an identity-aware check and forwards to the pointer/length overload for efficiency when possible.
        [[nodiscard]] bool EndsWith( const BasicString& str ) const
        {
            auto* other = str.data_;
            if ( other )
            {
                return EndsWith( other->buffer_, other->size_ );
            }
            return false;
        }

        /// <summary>
        /// Determines whether this string ends with the contents of another <see cref="BasicString{T}"/>.
        /// </summary>
        /// <param name="str">The string whose contents will be tested as a suffix of this string.</param>
        /// <returns>
        /// <c>true</c> if this string ends with the characters contained in <paramref name="str"/> (case-sensitive); otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// Lowercase alias that forwards to <see cref="EndsWith(const BasicString&)"/> to provide STL-like naming compatibility.
        [[nodiscard]] bool ends_with( const BasicString& str ) const
        {
            return EndsWith( str );
        }

        /// <summary>
        /// Performs a case-insensitive suffix check against another <see cref="BasicString{T}"/>.
        /// </summary>
        /// <param name="str">The string whose contents will be tested as a suffix of this string (case-insensitive).</param>
        /// <returns>
        /// <c>true</c> when this string ends with the characters in <paramref name="str"/> comparing case-insensitively; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// - The method attempts to use the other string's internal buffer for efficiency and forwards to a pointer/length case-insensitive overload.
        /// - Returns <c>false</c> when this string is empty or when <paramref name="str"/> is empty or not a suffix.
        [[nodiscard]] bool IEndsWith( const BasicString& str ) const
        {
            auto* other = str.data_;
            if ( other )
            {
                return EndsWith( other->buffer_, other->size_ );
            }
            return false;
        }

        /// <summary>
        /// Determines whether this string ends with the sequence contained in <paramref name="container"/>.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> is identical to the string's character type. The container's contents are compared to the trailing characters of this string.</param>
        /// <returns><c>true</c> if this string ends with the characters in <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The comparison is length-aware and performed by calling the pointer/length overload that accepts the container's <c>data()</c> and <c>size()</c>.
        /// No heap allocation is performed. This method is safe to call concurrently with other const operations on the same string instance.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool EndsWith( const T& container ) const noexcept
        {
            return EndsWith( container.data( ), container.size( ) );
		}
        /// <summary>
        /// Determines whether this string ends with the sequence contained in <paramref name="container"/>, using a case-insensitive comparison.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> is identical to the string's character type. The container's contents are compared to the trailing characters of this string in a case-insensitive manner.</param>
        /// <returns><c>true</c> if this string ends with the characters in <paramref name="container"/> when compared case-insensitively; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Case-insensitive comparison semantics follow the library's internal case-insensitive compare helpers.
        /// The routine forwards to the pointer/length case-insensitive overload. No heap allocation is performed in common paths.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool IEndsWith( const T& container ) const noexcept
        {
            return IEndsWith( container.data( ), container.size( ) );
        }
        
        /// <summary>
        /// Alias for <see cref="EndsWith(const T&)"/>; determines whether this string ends with the sequence contained in <paramref name="container"/>.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> matches the string's character type.</param>
        /// <returns><c>true</c> if this string ends with the contents of <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Lowercase alternative to preserve compatibility with common naming conventions. For case-insensitive checks use <see cref="IEndsWith(const T&)"/>.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool ends_with( const T& container ) const noexcept
        {
            return EndsWith( container.data( ), container.size( ) );
        }

        /// <summary>
        /// Determines whether the substring of this string that ends at index <paramref name="end"/> ends with the sequence contained in <paramref name="container"/>.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> is identical to the string's character type. The container's contents are compared to the trailing characters of the substring defined by <paramref name="end"/>.</param>
        /// <param name="end">One-past-the-last character index within this string to consider when testing the suffix. If <paramref name="end"/> is greater than the string length it is clamped to <c>size()</c>.</param>
        /// <returns><c>true</c> if the substring [0, end) of this string ends with the characters in <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// The method forwards to the pointer/length overload that accepts explicit length and an end index.
        /// This allows checking suffixes of a prefix of the string without creating temporaries. No heap allocation is performed in common paths.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool EndsWith( const T& container, size_type end ) const noexcept
        {
            return EndsWith( container.data( ), container.size( ), end );
        }

        /// <summary>
        /// Determines whether the substring of this string that ends at index <paramref name="end"/> ends with the sequence contained in <paramref name="container"/>, using a case-insensitive comparison.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> is identical to the string's character type. The container's contents are compared case-insensitively to the trailing characters of the substring defined by <paramref name="end"/>.</param>
        /// <param name="end">One-past-the-last character index within this string to consider when testing the suffix. If <paramref name="end"/> is greater than the string length it is clamped to <c>size()</c>.</param>
        /// <returns><c>true</c> if the substring [0, end) of this string ends with the characters in <paramref name="container"/> when compared case-insensitively; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Case-insensitive semantics follow the repository's internal compare helpers. The method forwards to the pointer/length case-insensitive overload.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool IEndsWith( const T& container, size_type end ) const noexcept
        {
            return IEndsWith( container.data( ), container.size( ), end );
        }

        /// <summary>
        /// Alias for <see cref="EndsWith(const T&, size_type)"/>; determines whether the substring of this string that ends at <paramref name="end"/> ends with <paramref name="container"/>.
        /// </summary>
        /// <param name="container">A contiguous container-like object whose <c>value_type</c> matches the string's character type.</param>
        /// <param name="end">One-past-the-last character index within this string to consider when testing the suffix. Values greater than the string length are clamped to <c>size()</c>.</param>
        /// <returns><c>true</c> if the substring [0, end) ends with the contents of <paramref name="container"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// Provides a lowercase API equivalent to <see cref="EndsWith(const T&, size_type)"/> for naming compatibility.
        /// </remarks>
        template<ContiguousContainerLike T>
            requires std::is_same_v<CharType, std::remove_cvref_t<typename T::value_type>>
        [[nodiscard]] bool ends_with( const T& container, size_type end ) const noexcept
        {
            return EndsWith( container.data( ), container.size( ), end );
        }

        /// <summary>
        /// Counts the number of occurrences of the specified character in the string,
        /// starting the search at the given zero-based index.
        /// </summary>
        /// <param name="what">The character to count. Comparison is performed using the string's character equality.</param>
        /// <param name="start">Zero-based index within the string to begin counting. If <paramref name="start"/> is greater than or equal to the string length the function returns zero.</param>
        /// <returns>
        /// The number of occurrences of <paramref name="what"/> found at or after <paramref name="start"/>.
        /// Returns <see cref="BasicString::npos"/> only for functions that signal not-found; this function returns a count (0..n).
        /// </returns>
        /// <remarks>
        /// - Complexity: O(n) where n is the number of characters examined (from <paramref name="start"/> to end).
        /// - The implementation uses the repository memory helper <c>MemChr</c> for efficient scanning.
        /// - This method is a const operation and does not modify the string. It does not allocate heap memory or throw exceptions in normal operation.
        /// - Thread-safety: safe to call concurrently with other const operations on the same BasicString instance; external synchronization is required if other threads may mutate the instance concurrently.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s( "hello world" );
        /// auto count = s.Count( 'l' ); // count == 3
        /// auto countFrom5 = s.Count( 'l', 5 ); // countFrom5 == 2 (search starts at index 5)
        /// </code>
        /// </example>
        [[nodiscard]] size_type Count( CharType what, size_type start = 0 ) const noexcept
        {
            if ( !data_ || start >= data_->size_ )
            {
                return 0;
            }
            size_type result = 0;
            const CharType* ptr = data_->buffer_ + start;
            const size_type remaining = data_->size_ - start;
            const CharType* endPtr = data_->buffer_ + data_->size_;
            const CharType* p = MemChr( ptr, what, remaining );
            while ( p )
            {
                ++result;
                ++p; 
                if ( p >= endPtr )
                {
                    break;
                }
                p = MemChr( p, what, static_cast<size_type>( endPtr - p ) );
            }
            return result;
        }

        /// <summary>
        /// Counts the number of occurrences of a character in this string using a case-insensitive search.
        /// </summary>
        /// <param name="what">The character to count. Comparison is performed case-insensitively.</param>
        /// <param name="start">Zero-based index at which to start the search. If <paramref name="start"/> is greater than or equal to the string length the function returns zero.</param>
        /// <returns>The number of occurrences of <paramref name="what"/> in the substring starting at <paramref name="start"/>. Returns zero for empty strings or when <paramref name="start"/> is out of range.</returns>
        /// <remarks>
        /// This method performs a linear scan from <paramref name="start"/> to the end of the string and uses
        /// the repository helper <c>MemIChr</c> to locate occurrences in a case-insensitive manner.
        /// Complexity is O(n) where n is the number of characters examined. The method does not allocate heap memory
        /// and is safe to call concurrently with other const operations on the same BasicString instance.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Count occurrences of 'a' or 'A' in the entire string
        /// BasicString<char> s("Abracadabra");
        /// auto count = s.ICount( 'a' ); // count == 5
        /// </code>
        /// </example>
        [[nodiscard]] size_type ICount( CharType what, size_type start = 0 ) const noexcept
        {
            if ( !data_ || start >= data_->size_ )
            {
                return 0;
            }
            size_type result = 0;
            const CharType* ptr = data_->buffer_ + start;
            const size_type remaining = data_->size_ - start;
            const CharType* endPtr = data_->buffer_ + data_->size_;
            const CharType* p = MemIChr( ptr, what, remaining );
            while ( p )
            {
                ++result;
                ++p;
                if ( p >= endPtr )
                {
                    break;
                }
                p = MemIChr( p, what, static_cast<size_type>( endPtr - p ) );
            }
            return result;
        }

        /// <summary>
        /// Counts the number of non-overlapping occurrences of a substring in this string.
        /// </summary>
        /// <param name="what">
        /// Pointer to the substring to search for. May be <c>nullptr</c> only 
        /// when <paramref name="whatLength"/> is zero.
        /// </param>
        /// <param name="whatLength">
        /// Number of characters in the substring pointed to by <paramref name="what"/>. 
        /// When zero the function returns 0.
        /// </param>
        /// <param name="start">
        /// Zero-based index in this string at which to start the search. Defaults to 0. 
        /// If greater than or equal to the string length the function returns 0.
        /// </param>
        /// <returns>
        /// The number of non-overlapping occurrences of the specified substring found in 
        /// this string beginning at <paramref name="start"/>. Returns 0 when no occurrences 
        /// are found or when inputs cause no search to be performed (for example: 
        /// empty string, <c>nullptr</c> substring with zero length, or <paramref name="start"/> out of range).
        /// </returns>
        /// <remarks>
        /// - This method counts non-overlapping matches: after a match is found the search 
        ///   continues at the character position immediately after the matched substring 
        ///   (i.e. index = foundIndex + <paramref name="whatLength"/>).
        /// - Complexity: worst-case O(N * M) where N is the length of this string 
        ///   (from <paramref name="start"/>) and M is <paramref name="whatLength"/>. 
        ///   The implementation reuses the class's efficient IndexOf helper which 
        ///   may provide faster behavior for many inputs.
        /// - The function does not allocate memory and is marked <c>noexcept</c>. It performs 
        ///   only read-only operations on the internal buffer.
        /// - Thread-safety: safe to call concurrently with other const operations. 
        ///   External synchronization is required if other threads may mutate the 
        ///   same instance concurrently.
        /// - If <paramref name="what"/> is <c>nullptr</c> and <paramref name="whatLength"/> is 
        ///   non-zero the call behaves as not found and returns 0; if both are zero the call 
        ///   returns 0.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("ababab");
        /// // Count non-overlapping occurrences of "ab"
        /// auto count = s.Count( "ab", 2 ); // count == 3
        /// // For overlapping pattern "aba" in "ababa" result is non-overlapping:
        /// BasicString<char> t("ababa");
        /// auto c2 = t.Count( "aba", 3 ); // c2 == 1 (matches at index 0 only)
        /// </code>
        /// </example>
        [[nodiscard]] size_type Count( const CharType* what, size_type whatLength, size_type start = 0 ) const noexcept
        {
            size_type result = 0;
            if ( data_ && what && whatLength )
            {
                const size_type dataSize = data_->size_;
                
                if ( start >= dataSize || whatLength > dataSize )
                {
                    return 0;
                }

                const size_type lastStart = dataSize - whatLength;
                while ( start <= lastStart )
                {
                    auto index = IndexOf( what, whatLength, start );
                    if ( index == npos )
                    {
                        break;
                    }

                    ++result;

                    start = index + whatLength;
                    
                    if ( start > lastStart )
                    {
                        // No room left, so stop.
                        break;
                    }
                }
            }
            return result;
        }

        /// <summary>
        /// Counts the number of non-overlapping, case-insensitive occurrences of a substring within this string starting at a specified index.
        /// </summary>
        /// <param name="what">Pointer to the substring to search for. May be <c>nullptr</c> when <paramref name="whatLength"/> is zero.</param>
        /// <param name="whatLength">Number of characters in the substring to search for. When zero the function returns zero.</param>
        /// <param name="start">Zero-based index in this string where the search begins. If greater than or equal to the string length the function returns zero.</param>
        /// <returns>The number of non-overlapping occurrences of the given substring found at or after <paramref name="start"/>.</returns>
        /// <remarks>
        /// <para>
        /// This method performs a repeated case-insensitive search using <see cref="IIndexOf(const CharType*, size_type, size_type)"/>.
        /// For each found occurrence the search position is advanced by <paramref name="whatLength"/> to avoid counting overlapping matches.
        /// </para>
        /// <para>
        /// Complexity: worst-case O(N * M) where N is the length of the examined portion of the string and M is <paramref name="whatLength"/>.
        /// </para>
        /// <para>
        /// Thread-safety: the method is a const operation and safe to call concurrently with other const methods. If other threads mutate the same
        /// instance concurrently, external synchronization is required.
        /// </para>
        /// <para>
        /// Exception behavior: the method is declared <c>noexcept</c>. If any underlying helper called by this routine throws an exception,
        /// program termination may occur due to the noexcept specification.
        /// </para>
        /// </remarks>
        [[nodiscard]] size_type ICount( const CharType* what, size_type whatLength, size_type start = 0 ) const noexcept
        {
            size_type result = 0;
            if ( data_ && what && whatLength )
            {
                const size_type dataSize = data_->size_;

                if ( start >= dataSize || whatLength > dataSize )
                {
                    return 0;
                }

                const size_type lastStart = dataSize - whatLength;
                while ( start <= lastStart )
                {
                    auto index = IIndexOf( what, whatLength, start );
                    if ( index == npos )
                    {
                        break;
                    }

                    ++result;

                    start = index + whatLength;

                    if ( start > lastStart )
                    {
                        // No room left, so stop.
                        break;
                    }
                }
            }
            return result;
        }


        /// <summary>
        /// Counts the number of occurrences of the specified substring in this string.
        /// </summary>
        /// <param name="what">The substring to search for. When empty the function returns 0.</param>
        /// <param name="start">Zero-based index at which to start the search. When greater than the string length the function returns 0.</param>
        /// <returns>
        /// The number of (non-overlapping) occurrences of <paramref name="what"/> found in this string
        /// at or after <paramref name="start"/>. Returns 0 when <paramref name="what"/> is empty or not found.
        /// </returns>
        /// <remarks>
        /// The search is performed using the internal, length-aware search helpers and does not allocate
        /// additional heap memory for common paths. Complexity is O(n*m) in the worst case where n is the
        /// number of characters scanned and m is the length of the search pattern; typical behaviour is
        /// linear for well-distributed patterns. This method is const and safe to call concurrently with
        /// other const operations. If other threads mutate this BasicString concurrently, external synchronization is required.
        /// </remarks>
        /// <exception cref="SystemException">When underlying memory or OS helpers report an error during search.</exception>
        [[nodiscard]] size_type Count( const BasicString& what, size_type start = 0 ) const
        {
			auto* data = what.data_;
            if ( data )
            {
                return Count( data->buffer_, data->size_, start );
            }
            return 0;
        }

        /// <summary>
        /// Counts the number of occurrences of the specified substring in this string using a case-insensitive comparison.
        /// </summary>
        /// <param name="what">The substring to search for (case-insensitive). When empty the function returns 0.</param>
        /// <param name="start">Zero-based index at which to start the search. When greater than the string length the function returns 0.</param>
        /// <returns>
        /// The number of (non-overlapping) occurrences of <paramref name="what"/> found in this string
        /// at or after <paramref name="start"/>, compared case-insensitively. Returns 0 when <paramref name="what"/> is empty or not found.
        /// </returns>
        /// <remarks>
        /// This method performs a case-insensitive search by delegating to the internal case-insensitive helpers.
        /// It follows the same complexity and thread-safety guarantees as <see cref="Count(const BasicString&, size_type)"/>.
        /// </remarks>
        /// <exception cref="SystemException">When underlying memory or OS helpers report an error during search.</exception>
        [[nodiscard]] size_type ICount( const BasicString& what, size_type start = 0 ) const
        {
            auto* data = what.data_;
            if ( data )
            {
                return ICount( data->buffer_, data->size_, start );
            }
            return 0;
        }

        /// <summary>
        /// Counts the number of occurrences of the specified contiguous container sequence in this string.
        /// </summary>
        /// <typeparam name="T">A contiguous container-like type whose element type is convertible to <c>size_type</c>.</typeparam>
        /// <param name="what">The contiguous container providing the sequence to search for. When empty the function returns 0.</param>
        /// <param name="start">Zero-based index at which to start the search. When greater than the string length the function returns 0.</param>
        /// <returns>
        /// The number of (non-overlapping) occurrences of the sequence represented by <paramref name="what"/>
        /// found in this string at or after <paramref name="start"/>. Returns 0 when <paramref name="what"/> is empty or not found.
        /// </returns>
        /// <remarks>
        /// This templated overload is constrained to contiguous container-like types whose element type is
        /// convertible to the string character type. The implementation forwards to the pointer/length based
        /// <see cref="Count(const CharType*, size_type, size_type)"/> helper to avoid temporaries.
        /// </remarks>
        /// <exception cref="SystemException">When underlying memory or OS helpers report an error during search.</exception>
        template<Common::ContiguousContainerLike T >
			requires std::is_convertible_v<size_type, typename T::value_type>
        [[nodiscard]] size_type Count( const T& what, size_type start = 0 ) const
        {
			return Count( what.data( ), what.size( ), start );
        }

        /// <summary>
        /// Counts the number of occurrences of the specified contiguous container sequence in this string using a case-insensitive comparison.
        /// </summary>
        /// <typeparam name="T">A contiguous container-like type whose element type is convertible to <c>size_type</c>.</typeparam>
        /// <param name="what">The contiguous container providing the sequence to search for (case-insensitive). When empty the function returns 0.</param>
        /// <param name="start">Zero-based index at which to start the search. When greater than the string length the function returns 0.</param>
        /// <returns>
        /// The number of (non-overlapping) occurrences of the sequence represented by <paramref name="what"/>
        /// found in this string at or after <paramref name="start"/>, compared case-insensitively. Returns 0 when <paramref name="what"/> is empty or not found.
        /// </returns>
        /// <remarks>
        /// This templated overload forwards to the pointer/length based case-insensitive helper
        /// <see cref="ICount(const CharType*, size_type, size_type)"/> to avoid creating temporaries.
        /// </remarks>
        /// <exception cref="SystemException">When underlying memory or OS helpers report an error during search.</exception>
        template<Common::ContiguousContainerLike T >
            requires std::is_convertible_v<size_type, typename T::value_type>
        [[nodiscard]] size_type ICount( const T& what, size_type start = 0 ) const
        {
            return ICount( what.data( ), what.size( ), start );
        }


        /// <summary>
        /// Finds all occurrences of a character in the string and stores their 
        /// indices in the provided container.
        /// </summary>
        /// <typeparam name="T">
        /// A container type that can hold index values. Must provide <c>value_type</c>, 
        /// <c>clear()</c>, <c>emplace_back(value_type)</c> and <c>size()</c>, and 
        /// its <c>value_type</c> must be constructible from <see cref="BasicString::size_type"/>.
        /// </typeparam>
        /// <param name="what">
        /// The character to locate in the string.
        /// </param>
        /// <param name="positions">
        /// An output container that will be cleared and then filled with zero-based 
        /// indices where <paramref name="what"/> occurs.
        /// </param>
        /// <param name="start">
        /// The zero-based index within the string where the search begins. Defaults to 0.
        /// </param>
        /// <returns>
        /// <c>true</c> when at least one occurrence is found and written to <paramref name="positions"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function clears <paramref name="positions"/> before use. It repeatedly calls 
        /// <see cref="IndexOf(CharType, size_type)"/> to locate successive occurrences starting 
        /// at <paramref name="start"/> and appends each found index to <paramref name="positions"/>.
        /// </para>
        /// <para>
        /// Complexity: O(n) where n is the length of the string in the common case; actual cost 
        /// depends on the distribution of matches and the complexity of <c>T::emplace_back</c>. 
        /// No heap allocations are performed by this function itself beyond those performed by 
        /// the output container.
        /// </para>
        /// <para>
        /// The template constraint requires that the output container's element type can be 
        /// constructed from <see cref="BasicString::size_type"/>.
        /// Typical usages use `std::vector<BasicString::size_type>` or similar 
        /// contiguous containers.
        /// </para>
        /// <para>
        /// Thread-safety: this is a const member and safe to call concurrently with other const 
        /// operations. External synchronization is required if other threads may mutate the 
        /// same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Find all occurrences of 'a' in an Ansi BasicString
        /// BasicString<char> s("abracadabra");
        /// std::vector<BasicString<char>::size_type> pos;
        /// if ( s.Locate( 'a', pos ) )
        /// {
        ///     // pos now contains indices of all 'a' characters
        /// }
        /// </code>
        /// </example>
        template<typename T>
            requires requires( T& c, typename BasicString::size_type v )
            {
                typename T::value_type;
                { c.clear( ) };
                { c.emplace_back( static_cast<typename T::value_type>( v ) ) };
                { c.size( ) };
            }&& std::is_constructible_v<typename T::value_type, size_type>
        [[nodiscard]] bool Locate( CharType what, T& positions, size_type start = 0 ) const
        {
            positions.clear( );

            if ( !data_ )
            {
                return false;
            }

            while ( start < data_->size_ )
            {
                auto index = IndexOf( what, start );
                if ( index == npos )
                {
                    break;
                }

                positions.emplace_back( static_cast<typename T::value_type>( index ) );

                start = index + 1;
            }

            return positions.size( ) > 0;
        }

        /// <summary>
        /// Finds all occurrences of the specified character (case-insensitive) and 
        /// records their zero-based indices.
        /// </summary>
        /// <param name="what">
        /// The character to locate. Comparison is performed case-insensitively.
        /// </param>
        /// <param name="positions">
        /// A contiguous container that will receive the indices of each occurrence. 
        /// The container is cleared on entry. The container type <c>T</c> must provide 
        /// <c>value_type</c>, <c>clear()</c>, <c>emplace_back(value_type)</c> and <c>size()</c>, and
        /// its <c>value_type</c> must be constructible from <c>BasicString::size_type</c>.
        /// </param>
        /// <param name="start">
        /// Zero-based index in this string at which to begin the search. Defaults to 0.
        /// </param>
        /// <returns><c>true</c> if one or more occurrences were found and appended 
        /// to <paramref name="positions"/>; otherwise <c>false</c>.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function clears <paramref name="positions"/> and then repeatedly calls 
        /// <c>IIndexOf(what, start)</c> to locate subsequent occurrences.
        /// For each found index <c>idx</c> the implementation performs
        /// <c>positions.emplace_back(static_cast<typename T::value_type>(idx))</c>.
        /// </para>
        /// <para>
        /// Complexity: O(n) in the number of characters scanned from <paramref name="start"/> 
        /// to the end of the string.
        /// </para>
        /// <para>
        /// Template constraints: the container <c>T</c> must expose <c>value_type</c>, 
        /// <c>clear()</c>, <c>emplace_back(value_type)</c> and <c>size()</c>,
        /// and <c>typename T::value_type</c> must be constructible from <c>BasicString::size_type</c>.
        /// </para>
        /// <para>
        /// Thread-safety: this method is const and safe to call concurrently with other const 
        /// operations. External synchronization is required if other threads may mutate the 
        /// same <c>BasicString</c> instance concurrently.
        /// </para>
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Collect positions of 'a' (case-insensitive) into a vector
        /// BasicString<char> s("AbBaA");
        /// std::vector<size_t> pos;
        /// if ( s.ILocate( 'a', pos ) )
        /// {
        ///     // pos contains indices of occurrences: {0, 3, 4}
        /// }
        /// </code>
        /// </example>
        template<typename T>
            requires requires( T& c, typename BasicString::size_type v )
            {
                typename T::value_type;
                { c.clear( ) };
                { c.emplace_back( static_cast<typename T::value_type>( v ) ) };
                { c.size( ) };
            }&& std::is_constructible_v<typename T::value_type, size_type>
        [[nodiscard]] bool ILocate( CharType what, T& positions, size_type start = 0 ) const
        {
            positions.clear( );

            if ( !data_ )
            {
                return false;
            }

            while ( start < data_->size_ )
            {
                auto index = IIndexOf( what, start );
                if ( index == npos )
                {
                    break;
                }

                positions.emplace_back( static_cast<typename T::value_type>( index ) );

                start = index + 1;
            }

            return positions.size( ) > 0;
        }


        /// <summary>
        /// Finds all non-overlapping occurrences of a substring in this string and records their starting indices.
        /// </summary>
        /// <param name="what">Pointer to the pattern to search for. May be <c>nullptr</c> only when <paramref name="whatLength"/> is zero.</param>
        /// <param name="whatLength">Number of characters in the pattern to search for. When zero the function returns <c>false</c>.</param>
        /// <param name="positions">Output container that will be cleared and filled with the zero-based start indices of each match.
        /// The container type <c>T</c> must expose <c>value_type</c>, <c>clear()</c>, <c>emplace_back(value)</c> and <c>size()</c>,
        /// and its <c>value_type</c> must be constructible from <c>BasicString::size_type</c>.</param>
        /// <param name="start">Zero-based index within this string at which to begin the search. Defaults to <c>0</c>.</param>
        /// <returns><c>true</c> when at least one occurrence was found and recorded into <paramref name="positions"/>; otherwise <c>false</c>.</returns>
        /// <remarks>
        /// <para>
        /// The method repeatedly calls <see cref="IndexOf(const CharType*, size_type, size_type)"/> to locate the next occurrence.
        /// After each match the search advances by <paramref name="whatLength"/> characters to ensure non-overlapping results.
        /// </para>
        /// <para>
        /// Thread-safety: this is a const operation and is safe to call concurrently with other const operations on the same
        /// BasicString instance. External synchronization is required if other threads may mutate the same instance concurrently.
        /// </para>
        /// <para>
        /// The container <paramref name="positions"/> is cleared on entry. If no matches are found the container is left empty and the function returns <c>false</c>.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">May be thrown if underlying comparison/search helpers invoked by <c>IndexOf</c> report an OS or allocation error.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Find occurrences of "ab" and record positions
        /// std::vector<BasicString<char>::size_type> pos;
        /// str.Locate( "ab", 2, pos );
        /// </code>
        /// </example>
        template<typename T>
            requires requires( T& c, typename BasicString::size_type v )
            {
                typename T::value_type;
                { c.clear( ) };
                { c.emplace_back( static_cast<typename T::value_type>( v ) ) };
                { c.size( ) };
            }&& std::is_constructible_v<typename T::value_type, size_type>
        [[nodiscard]] bool Locate( const CharType* what, size_type whatLength, T& positions, size_type start = 0 ) const
        {
            positions.clear( );

            if ( !data_ )
            {
                return false;
            }

            if ( what == nullptr || whatLength == 0 )
            {
                return false;
            }

            const size_type dataSize = data_->size_;
            if ( whatLength > dataSize )
            {
                return false;
            }

            const size_type maxStart = dataSize - whatLength;

            while ( start <= maxStart )
            {
                auto index = IndexOf( what, whatLength, start );
                if ( index == npos )
                {
                    break;
                }

                positions.emplace_back( static_cast<typename T::value_type>( index ) );

                start = index + whatLength;
            }

            return positions.size( ) > 0;
        }


            /// <summary>
        /// Creates a new string that is a substring of this string.
        /// </summary>
        /// <param name="start">
        /// Zero-based index of the first character to include in the substring. 
        /// If <paramref name="start"/> is greater than or equal to the current 
        /// string length an empty string is returned.
        /// </param>
        /// <param name="length">
        /// The number of characters to include in the substring. When <see cref="BasicString::npos"/> is 
        /// specified or when <paramref name="length"/> exceeds the available characters starting at 
        /// <paramref name="start"/>, the substring extends to the end of the string.
        /// </param>
        /// <returns>
        /// A <see cref="BasicString"/> containing the requested character sequence.
        /// Returns an empty <see cref="BasicString"/> when the source has no data, 
        /// when <paramref name="start"/> is out of range, or when the computed 
        /// <paramref name="length"/> is zero. When the requested substring spans the 
        /// entire string (that is, <paramref name="start"/> == 0 and <paramref name="length"/> 
        /// equals the string length) the returned <see cref="BasicString"/> shares the 
        /// same internal buffer (no copy) and increments the reference count.
        /// Otherwise the contents are copied into a newly allocated internal buffer 
        /// owned by the returned string.
        /// </returns>
        /// <remarks>
        /// <para>
        /// Ownership and copy-on-write: this function returns a shared buffer when the 
        /// requested substring equals the entire string (efficient shallow copy via 
        /// internal reference-counted Data).
        /// </para>
        /// <para>
        /// Thread-safety: the operation is not synchronized. Producing a shared reference 
        /// (when the whole-string case applies) is thread-safe because the internal reference 
        /// count is incremented using interlocked operations. Callers that will mutate 
        /// returned buffers should call <see cref="EnsureUnique"/> on the returned instance 
        /// before performing in-place modifications.
        /// </para>
        /// <para>
        /// Performance: copying occurs only when necessary. The routine uses the class's 
        /// allocation granularity and internal memory helpers to perform efficient copies 
        /// and to maintain the terminating null invariant.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation of a new internal buffer fails while creating the substring.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Extract "world" from "hello world"
        /// BasicString<char> s("hello world");
        /// auto sub = s.SubString(6, 5); // sub == "world"
        /// </code>
        /// </example>
        [[nodiscard]] BasicString SubString( size_type start, size_type length = npos ) const
        {
            if ( !data_ )
            {
                return BasicString( );
            }

            auto currentSize = data_->size_;
            if ( start >= currentSize )
            {
                return {};
            }

            size_type available = currentSize - start;
            if ( length > available )
            {
                length = available;
            }

            if ( length == 0 )
            {
                return {};
            }

            if ( start == 0 && length == currentSize )
            {
                return BasicString( data_ );
            }

            // Otherwise copy the requested slice
            return BasicString( data_->buffer_ + start, length );
        }

        /// <summary>
        /// Alias for <see cref="SubString(size_type,size_type)"/>; returns a substring from 
        /// the specified start index and length.
        /// </summary>
        /// <param name="start">
        /// Zero-based index of the first character to include in the substring.
        /// </param>
        /// <param name="length">
        /// Number of characters to include. Defaults to <see cref="BasicString::npos"/> which extends to the end.
        /// </param>
        /// <returns>
        /// A <see cref="BasicString"/> containing the requested substring. See <see cref="SubString(size_type,size_type)"/> for detailed semantics.
        /// </returns>
        /// <remarks>
        /// This lowercase alias forwards to <see cref="SubString(size_type,size_type)"/> and preserves its behavior, including sharing the internal
        /// buffer in the full-string case and allocating/copying otherwise.
        /// </remarks>
        [[nodiscard]] BasicString substr( size_type start, size_type length = npos ) const
        {
            return SubString( start, length );
        }

        /// <summary>
        /// Splits the string into substrings separated by a single character separator.
        /// </summary>
        /// <param name="separator">
        /// The character used to separate tokens.
        /// </param>
        /// <param name="removeEmptyEntries">
        /// When <c>true</c> empty tokens produced by consecutive separators or leading/trailing separators are omitted
        /// from the returned collection. When <c>false</c> empty tokens are preserved.
        /// </param>
        /// <param name="count">
        /// Maximum number of substrings to return. When <c>npos</c> (default) there is no upper limit.
        /// If <paramref name="count"/> &gt; 0 and the number of possible tokens exceeds <paramref name="count"/>,
        /// the remainder of the string (including separators) is returned as the final element.
        /// A value of <c>0</c> causes an immediate return of an empty collection.
        /// </param>
        /// <returns>
        /// A vector of substrings of type <typeparamref name="SubStringT"/> (defaulting to <c>BasicString&lt;CharType&gt;</c>).
        /// The resulting vector is empty when <paramref name="count"/> is zero or when the string is empty and
        /// <paramref name="removeEmptyEntries"/> is <c>true</c>. Otherwise semantics follow the rules described above.
        /// </returns>
        /// <remarks>
        /// - Behavior:
        ///   <list type="number">
        ///     <item><description>If the current string is empty and <paramref name="removeEmptyEntries"/> is <c>false</c>,
        ///     a single empty token is returned.</description></item>
        ///     <item><description>Tokenization is performed on character boundaries; no locale or multi-code-unit processing is done here.</description></item>
        ///     <item><description>When <paramref name="count"/> is reached the rest of the input (from the last split position)
        ///     is appended as the last token without further splitting.</description></item>
        ///   </list>
        /// - Complexity: O(n) in the number of characters scanned plus the cost of constructing tokens.
        /// - Thread-safety: const operation; safe to call concurrently with other const operations. Mutating operations require external synchronization.
        /// - Ownership: returned substrings are constructed from pointer/length pairs; recipients own their copies.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when an allocation for the result vector or substring construction fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Example: split "a,,b,c" on ',' with and without removing empty entries
        /// BasicString<char> s("a,,b,c");
        /// auto tokens1 = s.Split(',', false); // tokens1 == { "a", "", "b", "c" }
        /// auto tokens2 = s.Split(',', true);  // tokens2 == { "a", "b", "c" }
        ///
        /// // Example: count limits the number of returned tokens
        /// auto tokens3 = s.Split(',', false, 2); // tokens3 == { "a", ",b,c" }
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( CharType separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
			auto view = To<std::basic_string_view<CharType>>( );
			return Internal::Split<CharType,size_type, SubStringT, VectorT>( view.data(), view.size(), separator, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits the current string into a sequence of substrings using any character contained in <paramref name="separators"/> as delimiter(s).
        /// </summary>
        /// <param name="separators">A contiguous container whose element type is convertible to the string <c>CharType</c>. Each element is treated as a separator character.</param>
        /// <param name="removeEmptyEntries">When <c>true</c> empty tokens (zero-length) are omitted from the result; when <c>false</c> empty tokens are preserved.</param>
        /// <param name="count">Maximum number of substrings to return. When equal to <c>BasicString::npos</c> (default) all tokens are returned. When <c>count</c> is zero an empty vector is returned.</param>
        /// <returns>
        /// A container of type <c>VectorT</c> containing substrings represented as <c>SubStringT</c> constructed from pointer/length pairs referencing the characters copied into each substring.
        /// When the source string is empty the returned container is empty.
        /// </returns>
        /// <remarks>
        /// <para>Complexity: O(n) where n is the number of characters in the source string (plus cost of constructing result elements).</para>
        /// <para>Behavior details:
        /// <list type="bullet">
        ///   <item><description>Tokens are produced by splitting at any single character found in <paramref name="separators"/>.</description></item>
        ///   <item><description>If <paramref name="count"/> is specified and the number of produced tokens reaches <c>count - 1</c>, the remainder of the string (including separators) is returned as the last token.</description></item>
        ///   <item><description>When <paramref name="removeEmptyEntries"/> is <c>true</c>, zero-length tokens produced by adjacent separators or separators at the ends are omitted.</description></item>
        /// </list>
        /// </para>
        /// <para>Thread-safety: this method is <c>const</c> and safe to call concurrently with other const operations. It does not mutate the source string.</para>
        /// <para>Ownership: the returned <c>SubStringT</c> instances are constructed from the substring pointer/length and own their contents according to the <c>SubStringT</c> constructor semantics.</para>
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation fails while constructing the result vector or substring elements.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Example: split by comma or semicolon, remove empty entries
        /// std::vector<char> seps = { ',', ';' };
        /// auto parts = myString.Split( seps, true );
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>, typename ContainerT>
            requires std::is_convertible_v<typename ContainerT::value_type, CharType> &&
                     std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( const ContainerT& separators, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            auto view = To<std::basic_string_view<CharType>>( );
            return Internal::Split<CharType, size_type, SubStringT, VectorT, ContainerT>( view.data(), view.size(), separators, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits the current string into a sequence of substrings using the specified separator.
        /// </summary>
        /// <typeparam name="SubStringT">The substring type to produce. Must be constructible from <c>const CharType*</c> and <c>BasicString::size_type</c>. Defaults to <c>BasicString&lt;CharType&gt;</c>.</typeparam>
        /// <typeparam name="VectorT">The container type used to collect substrings. Must support <c>emplace_back(const SubStringT&)</c> and default construction. Defaults to <c>std::vector&lt;SubStringT&gt;</c>.</typeparam>
        /// <param name="separator">A contiguous view of characters that denotes the separator sequence. When <paramref name="separator"/> is empty the whole string is returned as a single element.</param>
        /// <param name="removeEmptyEntries">If <c>true</c> zero-length tokens (adjacent separators or leading/trailing separators) are omitted from the result; otherwise empty tokens are included.</param>
        /// <param name="count">Maximum number of tokens to produce. When equal to <c>npos</c> there is no limit. If the limit is reached the remaining characters (from the last split point to the end) are returned as the final token.</param>
        /// <returns>
        /// A <c>VectorT</c> instance containing the resulting substrings in order. When the source string is empty or <paramref name="count"/> is <c>0</c> an empty container is returned.
        /// </returns>
        /// <remarks>
        /// - Complexity: linear in the length of the source string (O(N)) plus cost of constructing substrings. For each found separator a constant amount of work is done; token construction cost depends on <c>SubStringT</c>.
        /// - Ownership: when <c>SubStringT</c> is <c>BasicString&lt;CharType&gt;</c> the substring constructor that takes a pointer/length will allocate a new internal buffer and copy the characters (unique owned buffer). If <c>SubStringT</c> is constructible from a pointer/length without copy semantics, the behaviour follows that type's contract.
        /// - Thread-safety: this method is const and safe to call concurrently with other const operations. Concurrent mutations of the same instance require external synchronization.
        /// - Error handling: allocation or OS-level failures during substring construction or internal operations propagate as platform-specific exceptions (for example <c>SystemException</c>) from the underlying allocation helpers.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Split on comma, keep empty entries
        /// auto parts = s.Split( std::basic_string_view<CharType>( ',', 1 ), false );
        /// // Limit to 3 tokens, remove empty entries
        /// auto parts2 = s.Split( std::basic_string_view<CharType>( ",", 1 ), true, 3 );
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( const std::basic_string_view<CharType>& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            auto view = To<std::basic_string_view<CharType>>( );
            return Internal::Split<CharType, size_type, SubStringT, VectorT>( view.data(), view.size(), separator, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits the string using a null-terminated separator sequence and returns a vector of substrings.
        /// </summary>
        /// <typeparam name="SubStringT">The substring type to produce. Must be constructible from a pointer/length pair: <c>SubStringT(const CharType*, size_type)</c>.</typeparam>
        /// <typeparam name="VectorT">The container type used to collect the substrings. Defaults to <c>std::vector&lt;SubStringT&gt;</c>.</typeparam>
        /// <param name="separator">Pointer to a null-terminated separator sequence. When <c>nullptr</c> or an empty separator is provided behavior is delegated to the span-based overload.</param>
        /// <param name="removeEmptyEntries">When <c>true</c> any empty tokens produced by adjacent separators or leading/trailing separators are omitted from the result. When <c>false</c> empty tokens are preserved.</param>
        /// <param name="count">Maximum number of substrings to produce. Defaults to <c>npos</c> for no limit. When a positive limit is provided the last element may contain the remainder of the input.</param>
        /// <returns>
        /// A <c>VectorT</c> containing the produced substrings in their original order. When no tokens are produced an empty container is returned.
        /// </returns>
        /// <remarks>
        /// This overload constructs a <c>std::basic_string_view&lt;CharType&gt;</c> from the provided <paramref name="separator"/> and forwards
        /// the work to the span-based <c>Split</c> implementation. The function preserves the copy-on-write/reference-counted semantics
        /// of <c>BasicString</c> for the returned substring elements (see <c>BasicString::EnsureUnique</c> and related APIs).
        /// - If <paramref name="separator"/> is <c>nullptr</c> or an empty string the behavior is the same as calling the span overload with an empty separator view.
        /// - The method does not allocate except for the returned container and elements created by the underlying Split implementation; allocation failures
        ///   are reported via repository allocation helpers and may result in a <c>SystemException</c>.
        /// - Thread-safety: the call is const and safe to call concurrently with other const operations. External synchronization is required if other threads may mutate this instance concurrently.
        /// </remarks>
        /// <example>
        /// <code language="cpp">
        /// // Split on single-character separator
        /// BasicString<char> s("a,b,,c");
        /// auto parts = s.Split(",", true); // {"a","b","c"}
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( const CharType* separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits this string using the specified <see cref="BasicString"/> separator and returns a collection of substrings.
        /// </summary>
        /// <param name="separator">The separator string to split on. The separator is converted to a string view and forwarded to the view-based overload.</param>
        /// <param name="removeEmptyEntries">If <c>true</c> any empty tokens produced by adjacent separators or separators at the ends are omitted from the result.</param>
        /// <param name="count">Maximum number of substrings to produce. Use <c>npos</c> (default) to indicate no limit.</param>
        /// <returns>
        /// A container of type <c>VectorT</c> containing the resulting substrings. Each element type is <c>SubStringT</c> and must be
        /// constructible from a pointer/length pair (<c>const CharType*, size_type</c>).
        /// </returns>
        /// <remarks>
        /// This overload simply creates a <c>std::basic_string_view&lt;CharType&gt;</c> from the provided <paramref name="separator"/>
        /// and forwards to the string-view based <c>Split</c> implementation which performs the actual tokenization.
        /// The method does not modify this string instance and preserves copy-on-write semantics of the underlying storage.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation of the result container or substring elements fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Split on BasicString separator
        /// BasicString<char> s("one,two,,three");
        /// auto tokens = s.Split( BasicString<char>(",") );
        /// // tokens -> {"one","two","","three"}
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( const BasicString& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator.c_str(), separator.size() );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits this string using the specified <see cref="std::basic_string&lt;CharType&gt;"/> 
        /// separator and returns a collection of substrings.
        /// </summary>
        /// <param name="separator">
        /// The separator string to split on. The separator is converted to a string view 
        /// and forwarded to the view-based overload.
        /// </param>
        /// <param name="removeEmptyEntries">
        /// If <c>true</c> any empty tokens produced by adjacent separators or separators 
        /// at the ends are omitted from the result.
        /// </param>
        /// <param name="count">
        /// Maximum number of substrings to produce. Use <c>npos</c> (default) to indicate no limit.
        /// </param>
        /// <returns>
        /// A container of type <c>VectorT</c> containing the resulting substrings. Each element 
        /// type is <c>SubStringT</c> and must be constructible from a pointer/length pair (<c>const CharType*, size_type</c>).
        /// </returns>
        /// <remarks>
        /// This overload constructs a <c>std::basic_string_view&lt;CharType&gt;</c> from the provided <paramref name="separator"/>
        /// and delegates to the string-view based <c>Split</c> implementation which performs tokenization. This method is a convenience
        /// overload that avoids requiring callers to create a string_view explicitly.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation of the result container or substring elements fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Split on std::string separator
        /// BasicString<wchar_t> s(L"alpha|beta|gamma");
        /// auto tokens = s.Split( std::basic_string<wchar_t>(L"|") );
        /// // tokens -> {L"alpha",L"beta",L"gamma"}
        /// </code>
        /// </example>
        template<typename SubStringT = BasicString<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicString<CharType>::size_type>
        [[nodiscard]] VectorT Split( const std::basic_string<CharType>& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator.c_str( ), separator.size( ) );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }
    private:
        // Determines if a range element can be treated as "string-like"
        template<typename E>
        static constexpr bool IsStringLikeV =
            std::is_same_v<std::remove_cvref_t<E>, BasicString> ||
            std::is_convertible_v<E, const CharType*> ||
            ( ContiguousContainerLike<E> && ValueTypeIs<E, CharType> ) ||
            ( requires ( const E& v ) { BasicString<CharType>::From( v ); } ) ||
            ( requires ( const E& v ) { std::format( L"{}", v ); } ) ||
            ( requires ( const E& v ) { std::format( "{}", v ); } );
	public:

        /// <summary>
        /// Joins a range of values into a single <see cref="BasicString"/> using the provided separator.
        /// </summary>
        /// <typeparam name="RangeT">
        /// A type satisfying <c>std::ranges::input_range</c>. The <c>range_value_t</c> of the range must be string-like
        /// (as defined by <c>IsStringLikeV</c>) so that each element can be treated as a contiguous character sequence.
        /// </typeparam>
        /// <param name="separator">
        /// Pointer to the separator character sequence inserted between consecutive values. May be <c>nullptr</c> when
        /// <paramref name="separatorLength"/> is zero.
        /// </param>
        /// <param name="separatorLength">
        /// Number of characters in the separator. When zero no separator characters are inserted between values.
        /// </param>
        /// <param name="values">
        /// The input range of values to join. Elements are traversed in range order and concatenated.
        /// Each element may be a null-terminated string, a pointer/length pair, a span-like object, or any type
        /// recognized by <c>IsStringLikeV</c>.
        /// </param>
        /// <returns>
        /// A newly constructed <see cref="BasicString"/> containing the concatenation of all elements from
        /// <paramref name="values"/>, with <paramref name="separator"/> inserted between adjacent elements.
        /// If <paramref name="values"/> is empty the function returns an empty <see cref="BasicString"/>.
        /// </returns>
        /// <remarks>
        /// - The function performs a single-pass traversal of <paramref name="values"/> and allocates storage
        ///   sized to hold the combined result according to the string allocation granularity used by
        ///   <see cref="BasicString{T}"/>.
        /// - The operation may throw platform allocation-related exceptions if memory allocation fails.
        /// - This routine is const with respect to the input range object; however, concurrent modification of
        ///   the supplied <paramref name="values"/> range by other threads is not supported and must be avoided.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying allocation helpers fail to allocate the required buffer.
        /// </exception>
        template< std::ranges::input_range RangeT >
            requires IsStringLikeV<std::ranges::range_value_t<RangeT>>
        [[nodiscard]] static BasicString Join( const CharType* separator, size_type separatorLength, const RangeT& values )
        {
            BasicString result;

            auto it = std::ranges::begin( values );
            auto endIt = std::ranges::end( values );

            // Nothing to join
            if ( it == endIt )
            {
                return result;
            }

            bool first = true;
            for ( ; it != endIt; ++it )
            {
                if ( !first )
                {
                    // append separator
                    if ( separator && separatorLength > 0 )
                    {
                        result.Append( separator, separatorLength );
                    }
                }

                // append element depending on element type
                using Elem = std::remove_cvref_t<std::ranges::range_value_t<RangeT>>;

                if constexpr ( std::is_same_v<Elem, BasicString> )
                {
                    const BasicString& e = static_cast<const BasicString&>( *it );
                    if ( e )
                    {
                        result.Append( e );
                    }
                }
                else if constexpr ( ContiguousContainerLike<Elem> && ValueTypeIs<Elem, CharType> )
                {
                    const Elem& e = *it;
                    result.Append( e.data( ), e.size( ) );
                }
                else if constexpr ( requires ( Elem e ){ BasicString<CharType>::From( e ); } )
                {
                    BasicString tmp = BasicString::From( static_cast<const Elem>( *it ) );
                    if ( tmp )
                    {
                        result.Append( tmp );
					}
                }
                else if constexpr ( requires ( const Elem & v ) { std::format( L"{}", v ); } )
                {
                    if constexpr ( std::is_same_v<char, CharType> && ( requires ( const Elem & v ) { std::format( "{}", v ); } ) )
                    {
                        auto tmp = std::format( "{}", *it );
                        if ( !tmp.empty( ) )
                        {
                            result.Append( tmp );
                        }
					}
                    else
                    {
                        auto tmp = std::format( L"{}", *it );
                        if ( !tmp.empty( ) )
                        {
                            result.Append( tmp );
                        }
                    }
				}
                else if constexpr ( requires ( const Elem & v ) { std::format( "{}", v ); } )
                {
                    if constexpr ( std::is_same_v<wchar_t, CharType> && ( requires ( const Elem & v ) { std::format( "L{}", v ); } ) )
                    {
                        auto tmp = std::format( "L{}", *it );
                        if ( !tmp.empty( ) )
                        {
                            result.Append( tmp );
                        }
					}
                    else
                    {
                        auto tmp = std::format( "{}", *it );
                        if ( !tmp.empty( ) )
                        {
                            result.Append( tmp );
                        }
                    }
                }
                else if constexpr ( std::is_convertible_v<Elem, const CharType*> )
                {
                    if constexpr ( std::is_pointer_v<std::remove_cvref_t<std::ranges::range_value_t<RangeT>>> ||
                                   std::is_convertible_v<std::ranges::range_value_t<RangeT>, const CharType*> )
                    {
                        const CharType* ptr = static_cast<const CharType*>( *it );
                        result.Append( ptr );
                    }
                    else
                    {
                        // fallback: try to obtain pointer via To<BasicString> construction
                        BasicString tmp = BasicString::From( static_cast<const CharType*>( *it ) );
                        result.Append( tmp.data_ ? tmp.data_->buffer_ : nullptr, tmp.data_ ? tmp.data_->size_ : 0 );
                    }
                }
                else
                {
                    // Fallback: try to create BasicString from the element (requires a suitable constructor)
                    BasicString tmp( *it );
                    if ( tmp )
                    {
                        result.Append( tmp );
                    }
                }

                first = false;
            }

            return result;
        }

        template< std::ranges::input_range RangeT >
            requires IsStringLikeV<std::ranges::range_value_t<RangeT>>
        [[nodiscard]] static BasicString Join( const BasicString& separator, const RangeT& values )
        {
            return Join( separator.c_str(), separator.size(), values );
        }


        /// <summary>
        /// Convenience overload: Join where separator is provided as a null-terminated C-string (or pointer).
        /// </summary>
        template< std::ranges::input_range RangeT >
            requires IsStringLikeV<std::ranges::range_value_t<RangeT>>
        [[nodiscard]] static BasicString Join( const CharType* separator, const RangeT& values )
        {
			auto separatorLength = LengthOf( separator );
            return Join( separator, separatorLength, values );
        }

        /// <summary>
        /// Convenience overload: Join where separator is provided as a contiguous container-like value (e.g. std::basic_string_view or std::basic_string).
        /// </summary>
        template< ContiguousContainerLike SepT, std::ranges::input_range RangeT >
            requires std::is_same_v<std::remove_cvref_t<typename SepT::value_type>, CharType>&&
                IsStringLikeV<std::ranges::range_value_t<RangeT>>
            [[nodiscard]] static BasicString Join( const SepT& separator, const RangeT& values )
        {
            return Join( BasicString::From( separator ), values );
        }

        /// <summary>
        /// Convert all characters in this string to their uppercase form in-place.
        /// </summary>
        /// <returns>Reference to this <see cref="BasicString"/> instance after conversion.</returns>
        /// <remarks>
        /// The operation enforces copy-on-write semantics: if the internal buffer is shared with other
        /// <see cref="BasicString"/> instances, a unique buffer will be created by calling <see cref="EnsureUnique()"/>
        /// before applying the conversion. This invalidates any existing pointers, iterators or references
        /// into the previous buffer. The conversion is performed using <c>Core::ToUpper</c> and affects the
        /// active character data only.
        /// Thread-safety: the method is not synchronized. External synchronization is required if multiple
        /// threads may concurrently modify the same instance.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation is required to obtain a unique buffer and the allocation fails.</exception>
        BasicString& UpperCase( )
        {
            if ( data_ && data_->size_ )
            {
                EnsureUnique( );
                Core::ToUpper( data_->buffer_, data_->size_ );
            }
            return *this;
        }

        /// <summary>
        /// Convert all characters in this string to their lowercase form in-place.
        /// </summary>
        /// <returns>Reference to this <see cref="BasicString"/> instance after conversion.</returns>
        /// <remarks>
        /// The operation enforces copy-on-write semantics: if the internal buffer is shared with other
        /// <see cref="BasicString"/> instances, a unique buffer will be created by calling <see cref="EnsureUnique()"/>
        /// before applying the conversion. This invalidates any existing pointers, iterators or references
        /// into the previous buffer. The conversion is performed using <c>Core::ToLower</c> and affects the
        /// active character data only.
        /// Thread-safety: the method is not synchronized. External synchronization is required if multiple
        /// threads may concurrently modify the same instance.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when allocation is required to obtain a unique buffer and the allocation fails.</exception>
        BasicString& LowerCase( )
        {
            if ( data_ && data_->size_ )
            {
                EnsureUnique( );
                Core::ToLower( data_->buffer_, data_->size_ );
            }
            return *this;
        }

        /// <summary>
        /// Create a new <see cref="BasicString"/> that is a lowercase copy of this string.
        /// </summary>
        /// <returns>
        /// A newly allocated <see cref="BasicString"/> instance containing the lowercase conversion
        /// of the current string. The returned object owns its buffer (reference count == 1).
        /// If this string is empty, an empty <see cref="BasicString"/> is returned.
        /// </returns>
        /// <remarks>
        /// This function allocates a new internal buffer sized to the current string length, copies
        /// the characters and then converts them to lowercase using <c>Core::ToLower</c>. The operation
        /// does not mutate this instance and therefore does not affect other instances that may share
        /// the same internal buffer.
        /// Thread-safety: the method is const and safe to call concurrently with other const operations.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for the new buffer fails.</exception>
        [[nodiscard]] BasicString ToLower( ) const
        {
            if ( data_ && data_->size_ )
            {
                auto* newData = Allocate( data_->size_ );
                BasicString result( newData, false );
                MemCopy( newData->buffer_, data_->buffer_, data_->size_ );
                Core::ToLower( result.data( ), result.size( ) );
                return result;
            }
            else
            {
                return BasicString( );
            }
        }

        /// <summary>
        /// Create a new <see cref="BasicString"/> that is an uppercase copy of this string.
        /// </summary>
        /// <returns>
        /// A newly allocated <see cref="BasicString"/> instance containing the uppercase conversion
        /// of the current string. The returned object owns its buffer (reference count == 1).
        /// If this string is empty, an empty <see cref="BasicString"/> is returned.
        /// </returns>
        /// <remarks>
        /// This function allocates a new internal buffer sized to the current string length, copies
        /// the characters and then converts them to uppercase using <c>Core::ToUpper</c>. The operation
        /// does not mutate this instance and therefore does not affect other instances that may share
        /// the same internal buffer.
        /// Thread-safety: the method is const and safe to call concurrently with other const operations.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for the new buffer fails.</exception>
        [[nodiscard]] BasicString ToUpper( ) const
        {
            if ( data_ && data_->size_ )
            {
                auto* newData = Allocate( data_->size_ );
                BasicString result( newData, false );
                MemCopy( newData->buffer_, data_->buffer_, data_->size_ );
                Core::ToUpper( result.data( ), result.size( ) );
                return result;
            }
            else
            {
                return BasicString( );
            }
        }


        /// <summary>
        /// Returns a new string where the first character is converted to upper-case.
        /// </summary>
        /// <returns>
        /// A <see cref="BasicString"/> instance containing the same characters as this string,
        /// but with the first character converted to its upper-case form when a change is required.
        /// If this string is empty an empty <see cref="BasicString"/> is returned.
        /// If the first character is already upper-case the original string is returned unchanged (shared).
        /// </returns>
        /// <remarks>
        /// This method follows the copy-on-write / reference-counted semantics of <see cref="BasicString"/>.
        /// - If the string is empty the call returns an empty string and performs no allocations.
        /// - If the first character is already upper-case the method returns *this without allocating.
        /// - Otherwise the method allocates a new internal Data buffer sized to the current string length,
        ///   copies the existing contents, converts the first character to upper-case and returns a new
        ///   <see cref="BasicString"/> that owns the newly allocated buffer.
        /// Thread-safety: this routine is not synchronized. Converting a shared buffer to a unique buffer is safe
        /// because other string instances that referenced the old buffer are not mutated.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for the new buffer fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString&lt;char&gt; s("hello");
        /// auto t = s.FirstToUpper(); // t == "Hello", s unchanged
        /// </code>
        /// </example>
        [[nodiscard]] BasicString FirstToUpper( ) const
        {
            if ( data_ && data_->size_ )
            {
                if ( IsLower( 0 ) )
                {
                    auto newData = Allocate( data_->size_ );
                    BasicString result( newData, false );
                    MemCopy( newData->buffer_, data_->buffer_, data_->size_ );
                    *newData->buffer_ = Core::ToUpper( *newData->buffer_ );
                    return result;
                }
                return *this;
            }
            else
            {
                return BasicString( );
            }
        }

        /// <summary>
        /// Returns a new string where the first character is converted to lower-case.
        /// </summary>
        /// <returns>
        /// A <see cref="BasicString"/> instance containing the same characters as this string,
        /// but with the first character converted to its lower-case form when a change is required.
        /// If this string is empty an empty <see cref="BasicString"/> is returned.
        /// If the first character is already lower-case the original string is returned unchanged (shared).
        /// </returns>
        /// <remarks>
        /// This method follows the copy-on-write / reference-counted semantics of <see cref="BasicString"/>.
        /// - If the string is empty the call returns an empty string and performs no allocations.
        /// - If the first character is already lower-case the method returns *this without allocating.
        /// - Otherwise the method allocates a new internal Data buffer sized to the current string length,
        ///   copies the existing contents, converts the first character to lower-case and returns a new
        ///   <see cref="BasicString"/> that owns the newly allocated buffer.
        /// Thread-safety: this routine is not synchronized. Converting a shared buffer to a unique buffer is safe
        /// because other string instances that referenced the old buffer are not mutated.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for the new buffer fails.</exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString&lt;char&gt; s("Hello");
        /// auto t = s.FirstToLower(); // t == "hello", s unchanged
        /// </code>
        /// </example>
        [[nodiscard]] BasicString FirstToLower( ) const
        {
            if ( data_ && data_->size_ )
            {
                if ( IsUpper( 0 ) )
                {
                    auto newData = Allocate( data_->size_ );
                    BasicString result( newData, false );
                    MemCopy( newData->buffer_, data_->buffer_, data_->size_ );
                    *newData->buffer_ = Core::ToLower( *newData->buffer_ );
                    return result;
                }
                return *this;
            }
            else
            {
                return BasicString( );
            }
        }




        /// <summary>
        /// Releases any internal storage held by this string and makes the instance empty.
        /// </summary>
        /// <remarks>
        /// <para>
        /// This operation decrements the reference count of the internal <c>Data</c> object (if any)
        /// and frees the backing memory when the last reference is released. After this call the
        /// string contains no data (<c>data_ == nullptr</c>).
        /// </para>
        /// <para>
        /// Thread-safety: the reference count decrement is performed using interlocked primitives.
        /// External synchronization is required if other threads may concurrently access or modify
        /// the same BasicString instance.
        /// </para>
        /// </remarks>
        void erase( )
        {
            ReleaseData( data_ );
            data_ = nullptr;
        }

        /// <summary>
        /// Erases a region of characters from the string starting at the specified index.
        /// </summary>
        /// <param name="index">Zero-based index of the first character to erase. If >= length the call is a no-op.</param>
        /// <param name="count">
        /// Number of characters to remove beginning at <paramref name="index"/>. When equal to <c>npos</c> the erase
        /// extends to the end of the string. If the sum of <paramref name="index"/> and <paramref name="count"/>
        /// exceeds the current length the erase length is clamped to the available characters.
        /// </param>
        /// <remarks>
        /// <para>
        /// This method preserves the class's copy-on-write semantics. It chooses an in-place removal when the buffer is
        /// uniquely owned and the internal rounded allocation remains compatible; otherwise it allocates a new buffer
        /// and copies the preserved content. When the erase results in an empty string internal storage is released.
        /// </para>
        /// <para>
        /// After this call any raw pointers, iterators or references into the prior buffer may be invalidated.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying memory allocation fails while performing the erase (for example when creating a new internal buffer).</exception>
        void erase( size_type index, size_type count = npos )
        {
            Erase( index, count );
        }

        /// <summary>
        /// Erases the character at the position indicated by <paramref name="position"/>.
        /// </summary>
        /// <param name="position">Iterator referring to the character to remove. The iterator must refer to this string.</param>
        /// <returns>
        /// An iterator pointing to the character that now occupies the original <paramref name="position"/>,
        /// or an iterator equivalent to <c>nullptr</c> when the erase removes the entire contents.
        /// </returns>
        /// <remarks>
        /// <para>
        /// The function validates that <paramref name="position"/> is within range using <see cref="RangeCheck"/>.
        /// It then performs the erase operation which may allocate if the buffer is shared or the rounded allocation changes.
        /// </para>
        /// <para>
        /// The returned iterator refers to memory owned by this BasicString instance and will be invalidated by any
        /// subsequent non-const operation that modifies the string.
        /// </para>
        /// </remarks>
        /// <exception cref="std::out_of_range">Thrown when <paramref name="position"/> does not refer to a valid location in this string.</exception>
        /// <exception cref="SystemException">Thrown when underlying memory allocation fails while performing the erase.</exception>
        iterator erase( const_iterator position )
        {
            RangeCheck( position );
            return iterator(Erase( static_cast<size_type>(position - begin()) , 1 ));
        }


        /// <summary>
        /// Releases internal storage and resets the string to an empty state.
        /// </summary>
        /// <remarks>
        /// This is an alias for <see cref="erase()"/>. After calling <see cref="Clear"/> the string contains no data
        /// (<c>data_ == nullptr</c>).
        /// </remarks>
        void Clear( )
        {
            ReleaseData( data_ );
            data_ = nullptr;
        }

        /// <summary>
        /// Clears the contents of the string.
        /// </summary>
        /// <remarks>
        /// Lowercase alias for <see cref="Clear"/> to match common container APIs.
        /// </remarks>
        void clear( )
        {
            Clear( );
        }


        /// <summary>
        /// Removes a sequence of characters from this string beginning at the specified index.
        /// </summary>
        /// <param name="start">Zero-based index of the first character to remove. If <paramref name="start"/> is greater than or equal to the current string length no action is taken.</param>
        /// <param name="length">Number of characters to remove. When equal to <see cref="BasicString::npos"/> (the default) the call removes all characters from <paramref name="start"/> to the end of the string.</param>
        /// <remarks>
        /// This operation uses the internal <see cref="Erase"/> helper to perform the removal. When the removal results in an empty string
        /// the internal storage may be released. If the internal buffer is shared the class copy-on-write semantics apply and the operation
        /// will allocate a new unique buffer as needed. Any existing raw pointers, references or iterators into the string may be invalidated.
        /// Thread-safety: the method is not synchronized; external synchronization is required if multiple threads may modify the same instance concurrently.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying allocation or OS helpers used by the internal erase/allocator fail.</exception>
        void Remove( size_type start, size_type length = npos )
        {
            if ( data_ && start < data_->size_ )
            {
                Erase( start, length );
            }
        }

        /// <summary>
        /// Removes the character range specified by the half-open interval [start, end).
        /// </summary>
        /// <param name="start">Zero-based index of the first character to remove. If <paramref name="start"/> is greater than or equal to the current string length the call is a no-op.</param>
        /// <param name="end">Zero-based index one past the last character to remove (exclusive). When <paramref name="end"/> &lt;= <paramref name="start"/> no action is taken.</param>
        /// <remarks>
        /// The method delegates to <see cref="Erase"/> with the computed length (<c>end - start</c>) and follows the same behavior
        /// and copy-on-write semantics as other editing operations in <c>BasicString</c>. If <paramref name="end"/> exceeds the current
        /// string length the number of characters removed is clamped to the available characters starting at <paramref name="start"/>.
        /// Any existing raw pointers, references or iterators into the string may be invalidated by this operation.
        /// Thread-safety: not synchronized; external synchronization is required for concurrent writers.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying allocation or OS helpers used by the internal erase/allocator fail.</exception>
        void RemoveRange( size_type start, size_type end )
        {
            if ( data_ && start < data_->size_ && start < end )
            {
                Erase( start, end - start );
            }
        }

        /// Keeps the inclusive-exclusive character range [start, end) from the current string and discards all other characters.
        /// </summary>
        /// <param name="start">Zero-based index of the first character to keep. If <c>start</c> &gt;= current length the result becomes empty.</param>
        /// <param name="end">One-past-the-end index of the region to keep. If <c>end</c> is greater than the current length it will be clamped to the current size. If <c>end</c> &lt;= <c>start</c> the result becomes empty.</param>
        /// <remarks>
        /// This operation replaces the current internal buffer with a new buffer containing only the characters in the specified range.
        /// - If the requested range equals the entire current content (i.e. <c>start == 0</c> and <c>end - start == currentSize</c>) the method is a no-op.
        /// - If the resulting length is zero the method releases the internal storage and sets <c>data_</c> to <c>nullptr</c>.
        /// - When the operation requires allocation a new internal <c>Data</c> buffer is created using the class allocation policy and the preserved
        ///   subrange is copied into it. The previous buffer is released via <c>ReleaseData</c>.
        /// Complexity: O(n) in the length of the kept region due to allocation and copy when reallocation is required.
        /// Thread-safety: This method is not synchronized. External synchronization is required when multiple threads may access or modify the same instance.
        /// Ownership: After the call this object owns the retained buffer (reference count == 1) or holds no data when the result is empty.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying memory allocation for the new buffer fails.</exception>
        void Keep( size_type start, size_type end )
        {
            if ( !data_ )
            {
                return;
            }

            const size_type currentSize = data_->size_;

            // Normalize and validate range
            if ( start >= currentSize || end <= start )
            {
                // Result is empty
                ReleaseData( data_ );
                data_ = nullptr;
                return;
            }

            if ( end > currentSize )
            {
                end = currentSize;
            }

            const size_type newSize = static_cast<size_type>( end - start );

            // Nothing to do if the requested range equals the current content
            if ( start == 0 && newSize == currentSize )
            {
                return;
            }

            // Create a new buffer with the kept range and replace the current data
            Data* newData = Initialize( data_->buffer_ + start, newSize );
            ReleaseData( data_ );
            data_ = newData;
        }

        /// <summary>
        /// Removes leading and trailing white-space characters from the string.
        /// </summary>
        /// <remarks>
        /// Trims whitespace from both ends of the string in-place. The function:
        /// <list type="number">
        ///   <item>
        ///     <description>Scans from the beginning to find the first non-whitespace character.</description>
        ///   </item>
        ///   <item>
        ///     <description>Scans from the end to find the last non-whitespace character.</description>
        ///   </item>
        ///   <item>
        ///     <description>If no trimming is required the method returns immediately; otherwise it calls <c>Keep(start, end)</c> to adjust the internal buffer.</description>
        ///   </item>
        /// </list>
        /// Complexity: O(n) where n is the length of the string.
        /// <para>
        /// Side-effects and ownership:
        /// - This operation may allocate or release internal storage via the class allocation helpers when shrinking the buffer.
        /// - Callers holding raw pointers, iterators or references into the string should expect these to be invalidated when the buffer is changed.
        /// - The method preserves the copy-on-write semantics of <c>BasicString&lt;T&gt;</c>: when the internal buffer is shared the implementation may create a unique buffer prior to modification.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. External synchronization is required if multiple threads may modify the same BasicString instance concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">Thrown when underlying allocation or OS helpers used by the container fail (for example when memory cannot be allocated).</exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("  hello world  ");
        /// s.Trim(); // s == "hello world"
        /// </code>
        /// </example>
        void Trim( )
        {
            if ( !data_ )
            {
                return;
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim leading whitespace
            while ( start < end && Internal::IsWhiteSpace( data_->buffer_[ start ] ) )
            {
                ++start;
            }

            // Trim trailing whitespace
            while ( end > start && Internal::IsWhiteSpace( data_->buffer_[ end - 1 ] ) )
            {
                --end;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return;
            }

            Keep( start, end );
        }

        /// <summary>
        /// Returns a new string with leading and trailing whitespace removed.
        /// </summary>
        /// <returns>
        /// A <c>BasicString</c> instance that contains the characters from this string
        /// with leading and trailing whitespace removed. If the original string contains
        /// no leading or trailing whitespace the returned string references the same
        /// internal buffer (shared via reference counting).
        /// </returns>
        /// <remarks>
        /// <para>
        /// The operation scans the internal buffer from both ends to locate the first
        /// and last non-whitespace characters using <c>Internal::IsWhiteSpace</c>.
        /// Complexity is O(n) where n is the length of the string.
        /// </para>
        /// <para>
        /// If the string is empty the method returns an empty <c>BasicString</c>.
        /// When no trimming is required the returned value is constructed from the
        /// existing internal <c>Data*</c> pointer and therefore shares ownership via
        /// reference counting. Callers that intend to modify the returned buffer in-place
        /// should call <c>EnsureUnique()</c> on the result before mutating to obtain
        /// exclusive ownership.
        /// </para>
        /// <para>
        /// Thread-safety: this method is const and safe to call concurrently with other
        /// const operations. External synchronization is required if other threads may
        /// modify this string concurrently.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Underlying allocation helpers may throw if a new buffer must be allocated during substring creation.
        /// </exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("  hello world  ");
        /// auto t = s.Trimmed(); // t == "hello world"
        /// </code>
        /// </example>
        BasicString Trimmed( ) const
        {
            if ( !data_ )
            {
                return {};
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim leading whitespace
            while ( start < end && Internal::IsWhiteSpace( data_->buffer_[ start ] ) )
            {
                ++start;
            }

            // Trim trailing whitespace
            while ( end > start && Internal::IsWhiteSpace( data_->buffer_[ end - 1 ] ) )
            {
                --end;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return BasicString(data_);
            }

            return SubString( start, end - start );
        }

        /// <summary>
        /// Removes leading whitespace characters from this string.
        /// </summary>
        /// <remarks>
        /// Trims whitespace from the start of the string in-place. If the string is empty this call is a no-op.
        /// The function uses <c>Internal::IsWhiteSpace</c> to identify whitespace characters and advances a
        /// start index until the first non-whitespace character or the end of the string is reached. If no
        /// characters are trimmed the function returns immediately; otherwise it calls <c>Keep(start, end)</c>
        /// to adjust the stored content which may release or reallocate the internal buffer as needed.
        /// <para>
        /// Important notes:
        /// <list type="bullet">
        ///   <item><description>Callers holding raw pointers, iterators or references into the string must be
        ///   prepared for those references to become invalid after this call because the internal buffer may be replaced.</description></item>
        ///   <item><description>This method is not synchronized; external synchronization is required when multiple
        ///   threads may access or modify the same BasicString instance concurrently.</description></item>
        /// </list>
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">Thrown when an underlying allocation or OS error occurs during buffer reallocation or release.</exception>
        void TrimLeft( )
        {
            if ( !data_ )
            {
                return;
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim leading whitespace
            while ( start < end && Internal::IsWhiteSpace( data_->buffer_[ start ] ) )
            {
                ++start;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return;
            }

            Keep( start, end );
        }

        /// <summary>
        /// Returns a new string with leading whitespace removed.
        /// </summary>
        /// <returns>
        /// A <see cref="BasicString"/> instance containing the substring that starts at the first non-whitespace
        /// character and continues to the end of this string. If this string is empty an empty <see cref="BasicString"/>
        /// is returned. If there is no leading whitespace the method returns a shallow copy that shares the same
        /// internal data buffer.
        /// </returns>
        /// <remarks>
        /// The method scans the internal buffer from the beginning and advances a start index while characters
        /// satisfy <see cref="Internal::IsWhiteSpace"/>. If no trimming is necessary the function returns a
        /// shallow copy constructed from the existing internal <c>Data*</c>. When trimming is required the method
        /// returns a substring created by <see cref="SubString"/>, which may allocate a new internal buffer.
        /// Because allocation may occur this function can propagate exceptions raised by the underlying allocator
        /// (for example when <c>Internal::AllocateBytes</c> fails).
        ///
        /// Thread-safety: the function is const and safe to call concurrently with other const operations. If other
        /// threads may mutate this instance concurrently, callers must provide external synchronization.
        ///
        /// Ownership: when a shallow copy is returned the internal reference count is incremented. When a new buffer
        /// is allocated the returned instance owns its buffer exclusively.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation for the resulting substring fails.</exception>
        BasicString TrimmedLeft( ) const
        {
            if ( !data_ )
            {
                return {};
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim leading whitespace
            while ( start < end && Internal::IsWhiteSpace( data_->buffer_[ start ] ) )
            {
                ++start;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return BasicString( data_ );
            }

            return SubString( start, end - start );
        }


        /// <summary>
        /// Removes trailing whitespace characters from the end of the string.
        /// </summary>
        /// <remarks>
        /// <para>
        /// Scans the internal character buffer from the end toward the beginning and removes
        /// any characters for which <c>Internal::IsWhiteSpace</c> returns <c>true</c>.
        /// The operation is performed in-place when possible by delegating to the internal
        /// <c>Keep(start,end)</c> helper which updates the stored size and buffer contents
        /// as required.
        /// </para>
        /// <para>
        /// Complexity: O(n) where n is the number of trailing characters examined (in the worst
        /// case the entire string length). The method does not allocate memory by itself but may
        /// call internal helpers that allocate when the buffer needs to be reallocated (for example
        /// when producing a unique buffer); such allocations propagate platform-specific exceptions.
        /// </para>
        /// <para>
        /// Thread-safety: this method is not synchronized. External synchronization is required
        /// if multiple threads may concurrently modify the same <c>BasicString</c> instance.
        /// </para>
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when an underlying allocation or OS error occurs while making the buffer unique
        /// or when releasing/allocating internal storage. Underlying helpers (for example
        /// <c>Internal::AllocateBytes</c> / <c>ReleaseData</c>) will propagate platform-specific errors.
        /// </exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello   ");
        /// s.TrimRight(); // s becomes "hello"
        /// </code>
        /// </example>
        void TrimRight( )
        {
            if ( !data_ )
            {
                return;
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim trailing whitespace
            while ( end > start && Internal::IsWhiteSpace( data_->buffer_[ end - 1 ] ) )
            {
                --end;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return;
            }

            Keep( start, end );
        }

        /// <summary>
        /// Returns a new string with trailing whitespace removed.
        /// </summary>
        /// <returns>
        /// A <see cref="BasicString"/> that contains the characters from this string
        /// with any trailing whitespace characters removed. If this string is empty
        /// an empty <see cref="BasicString"/> is returned.
        /// </returns>
        /// <remarks>
        /// The method scans the current string from the end towards the start and
        /// reduces the logical end position until the last non-whitespace character
        /// is found. Whitespace is determined by <see cref="Internal::IsWhiteSpace"/>.
        /// This operation does not modify this instance; it returns either a substring
        /// that shares or allocates internal storage depending on whether trimming is
        /// required:
        /// <list type="bullet">
        ///   <item>
        ///     <description>
        ///       If no trailing whitespace exists the method returns a shallow reference
        ///       to the existing internal buffer by constructing a <see cref="BasicString"/>
        ///       from the current internal data pointer.
        ///     </description>
        ///   </item>
        ///   <item>
        ///     <description>
        ///       If trimming is required a new string is created via <see cref="SubString"/>
        ///       which may allocate memory according to the class allocation policy.
        ///     </description>
        ///   </item>
        /// </list>
        /// Complexity: O(n) where n is the length of the string.
        /// Thread-safety: safe for concurrent const access. External synchronization is
        /// required if other threads may concurrently modify this instance.
        /// </remarks>
        /// <exception cref="SystemException">
        /// Thrown when underlying memory allocation fails while creating the resulting substring.
        /// </exception>
        /// <example>
        /// <code language="cpp">
        /// BasicString<char> s("hello   ");
        /// auto trimmed = s.TrimmedRight(); // trimmed == "hello"
        /// </code>
        /// </example>
        /// <seealso>SubString</seealso>
        /// <seealso>Internal::IsWhiteSpace</seealso>
        BasicString TrimmedRight( ) const
        {
            if ( !data_ )
            {
                return {};
            }

            size_type start = 0;
            size_type end = data_->size_;

            // Trim trailing whitespace
            while ( end > start && Internal::IsWhiteSpace( data_->buffer_[ end - 1 ] ) )
            {
                --end;
            }

            if ( start == 0 && end == data_->size_ )
            {
                // Nothing to trim
                return BasicString( data_ );
            }

            return SubString( start, end - start );
        }



        void TrimRight( const CharType* charactersToRemove, size_type numberOfCharactersToRemove )
        {
            if ( data_ )
            {
                auto index = LastIndexOfAnyBut( charactersToRemove, numberOfCharactersToRemove );
                erase( index );
            }
        }

        void TrimRight( BasicString& charactersToRemove )
        {
            if ( data_ )
            {
                auto index = LastIndexOfAnyBut( charactersToRemove.c_str( ), charactersToRemove.size( ) );
                erase( index );
            }
        }

        void Replace( size_type replaceAtPosition, size_type replaceLength, const CharType* with, size_type withLength, CharType padCharacter = DefaultPadCharacter )
        {
            if ( data_ )
            {
                auto currentLength = data_->size_;
                auto currentAllocationSize = currentLength ? AllocationByteCountForLengthNotZero( currentLength ) : 0;

                // local deleter used for exception-safe temporary allocations that come from malloc
                struct RawFree
                {
                    void operator()( Data* p ) const noexcept
                    {
                        if ( p )
                        {
                            size_t allocationByteCount = AllocationByteCountForLengthNotZero( p->size_ );
                            Internal::FreeBytes( reinterpret_cast<char*>( p ), allocationByteCount );
                        }
                    }
                };

                // clamp replaceLength when replaceAtPosition is inside the string
                if ( replaceAtPosition < currentLength )
                {
                    auto maxReplaceLength = currentLength - replaceAtPosition;
                    if ( maxReplaceLength < replaceLength )
                    {
                        replaceLength = maxReplaceLength;
                    }
                }
                else
                {
                    // when replaceAtPosition >= currentLength, replaceLength must be treated as 0 (nothing to remove)
                    replaceLength = 0;
                }

                if ( replaceAtPosition < currentLength )
                {
                    CheckedLengthSum( currentLength - replaceLength, withLength );
                }
                else if ( withLength )
                {
                    CheckedLengthSum( replaceAtPosition, withLength );
                }

                // Moving the tail can overwrite an aliased source even outside the replaced range.
                bool sourceOverlaps = withLength && data_->Contains( with );

                // Ensure no integer overflow when computing new length: newLength = currentLength - replaceLength + withLength
                auto SafeComputeNewLength = [ & ]( size_type& outNewLength ) -> bool
                {
                    size_type preserved = currentLength - replaceLength; // replaceLength already clamped
                    if ( withLength > std::numeric_limits<size_type>::max( ) - preserved )
                    {
                        return false; // overflow
                    }
                    outNewLength = preserved + withLength;
                    return true;
                };

                // In-place path only allowed when buffer unique and source does not overlap replacement region
                if ( ( data_->referenceCount_ == 1 ) && ( sourceOverlaps == false ) )
                {
                    if ( replaceAtPosition < currentLength )
                    {
                        // replace inside existing content
                        size_type newLength = 0;
                        if ( !SafeComputeNewLength( newLength ) )
                        {
                            throw std::length_error( "string size overflow in Replace" );
                        }

                        // if resulting length is zero, release current buffer and return empty
                        if ( newLength == 0 )
                        {
                            ReleaseData( data_ );
                            data_ = nullptr;
                            return;
                        }

                        auto currentRemainingPosition = replaceAtPosition + replaceLength;
                        auto remainingLength = currentLength - currentRemainingPosition;
                        auto newRemainingPosition = replaceAtPosition + withLength;
                        size_type newAllocationSize = AllocationByteCountForLengthNotZero( newLength );

                        if ( newAllocationSize == currentAllocationSize )
                        {
                            // move trailing data to its new position (in-place)
                            MemMove( data_->buffer_ + newRemainingPosition, data_->buffer_ + currentRemainingPosition, remainingLength );
                            // copy the replacement data (use MemCopyOrZero to handle possible null 'with')
                            MemCopyOrZero( data_->buffer_ + replaceAtPosition, with, withLength );
                            data_->size_ = newLength;
                            data_->buffer_[ newLength ] = static_cast<CharType>( 0 );
                        }
                        else
                        {
                            // allocate temporary buffer with RAII that frees with the correct raw-free function
                            std::unique_ptr<Data, RawFree> tmp( Allocate( newAllocationSize, newLength ) );
                            MemCopy( tmp->buffer_, data_->buffer_, replaceAtPosition );
                            MemCopy( tmp->buffer_ + newRemainingPosition, data_->buffer_ + currentRemainingPosition, remainingLength );
                            MemCopyOrZero( tmp->buffer_ + replaceAtPosition, with, withLength );
                            ReleaseData( data_ );
                            // transfer ownership of the newly allocated buffer into data_ (tmp.release() avoids calling RawFree)
                            data_ = tmp.release( );
                        }
                    }
                    else
                    {
                        // replaceAtPosition >= currentLength -> pad + append
                        if ( withLength )
                        {
                            size_type newLength = 0;
                            if ( replaceAtPosition > std::numeric_limits<size_type>::max( ) - withLength )
                            {
                                throw std::length_error( "string size overflow in Replace" );
                            }
                            newLength = replaceAtPosition + withLength;

                            if ( newLength == 0 )
                            {
                                ReleaseData( data_ );
                                data_ = nullptr;
                                return;
                            }
                            size_type newAllocationSize = AllocationByteCountForLengthNotZero( newLength );
                            if ( newAllocationSize == currentAllocationSize )
                            {
                                // fill gap
                                if ( replaceAtPosition > data_->size_ )
                                {
                                    MemSet( data_->buffer_ + data_->size_, padCharacter, replaceAtPosition - data_->size_ );
                                }
                                MemCopyOrZero( data_->buffer_ + replaceAtPosition, with, withLength );
                                data_->size_ = newLength;
                                data_->buffer_[ newLength ] = static_cast<CharType>( 0 );
                            }
                            else
                            {
                                // Create new buffer initialized with old content + padding + with
                                std::unique_ptr<Data, RawFree> tmp( Initialize( data_->buffer_, data_->size_, padCharacter, replaceAtPosition - data_->size_, with, withLength ) );
                                ReleaseData( data_ );
                                data_ = tmp.release( );
                            }
                        }
                    }
                }
                else
                {
                    // Shared buffer or source overlaps: always allocate new buffer and copy
                    if ( replaceAtPosition < currentLength )
                    {
                        size_type newLength = 0;
                        if ( !SafeComputeNewLength( newLength ) )
                        {
                            throw std::length_error( "string size overflow in Replace" );
                        }

                        if ( newLength == 0 )
                        {
                            ReleaseData( data_ );
                            data_ = nullptr;
                            return;
                        }

                        auto currentRemainingPosition = replaceAtPosition + replaceLength;
                        auto remainingLength = currentLength - currentRemainingPosition;
                        auto newRemainingPosition = replaceAtPosition + withLength;
                        size_type newAllocationSize = AllocationByteCountForLengthNotZero( newLength );

                        std::unique_ptr<Data, RawFree> tmp( Allocate( newAllocationSize, newLength ) );
                        MemCopy( tmp->buffer_, data_->buffer_, replaceAtPosition );
                        MemCopy( tmp->buffer_ + newRemainingPosition, data_->buffer_ + currentRemainingPosition, remainingLength );
                        // If 'with' points inside the old buffer, reading it now is safe because we haven't released data_ yet.
                        MemCopyOrZero( tmp->buffer_ + replaceAtPosition, with, withLength );
                        ReleaseData( data_ );
                        data_ = tmp.release( );
                    }
                    else
                    {
                        if ( withLength )
                        {
                            // pad + append in new buffer
                            std::unique_ptr<Data, RawFree> tmp( Initialize( data_->buffer_, data_->size_, padCharacter, replaceAtPosition - data_->size_, with, withLength ) );
                            ReleaseData( data_ );
                            data_ = tmp.release( );
                        }
                    }
                }
            }
            else
            {
                // No data_: create new buffer with padding then 'with'
                data_ = Initialize( padCharacter, replaceAtPosition, with, withLength );
            }
        }

        void replace( size_type replaceAtPosition, size_type replaceLength, const CharType* with, size_type withLength, CharType padCharacter = DefaultPadCharacter )
        {
            Replace( replaceAtPosition, replaceLength, with, withLength, padCharacter );
        }

        void Replace( const_iterator replaceFirst, const_iterator replaceLast, const CharType* with, size_type withLength, CharType padCharacter = DefaultPadCharacter )
        {
            size_type replaceAtPosition = std::distance(begin(), replaceFirst );
            size_type replaceLength = replaceLast.ptr_ - replaceFirst.ptr_;
            Replace( replaceAtPosition, replaceLength, with, withLength, padCharacter );
        }

        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        void Replace( size_type replaceAtPosition, size_type replaceLength, const SpanT& with, CharType padCharacter = DefaultPadCharacter )
        {
            Replace( replaceAtPosition, replaceLength, with.data( ), with.size( ), padCharacter );
        }

        template<ContiguousContainerLike SpanT>
            requires std::is_same_v<std::remove_cvref_t<typename SpanT::value_type>, CharType>
        void replace( size_type replaceAtPosition, size_type replaceLength, const SpanT& with, CharType padCharacter = DefaultPadCharacter )
        {
            Replace( replaceAtPosition, replaceLength, with.data( ), with.size( ), padCharacter );
        }

        bool FindAndReplace( CharType what, CharType with, size_type start = 0 )
        {
            if ( data_ )
            {
                auto index = IndexOf( what, start );
                if ( index != npos )
                {
                    if ( data_->referenceCount_ > 1 )
                    {
                        auto currentSize = data_->size_;
                        auto* newData = Allocate( currentSize );
                        MemCopy( newData->buffer_, data_->buffer_, index );
                        auto endIt = data_->buffer_ + currentSize;
                        auto it = data_->buffer_ + index;
                        auto destIt = newData->buffer_ + index;
                        while ( it < endIt )
                        {
                            auto c = *it;
                            if ( c != what )
                            {
                                *destIt = c;
                            }
                            else
                            {
                                *destIt = with;
                            }
                            destIt++;
                            it++;
                        }
                        ReleaseData( data_ );
                        data_ = newData;
                    }
                    else
                    {
                        std::replace( begin( ) + index, end( ), what, with );
                    }
                    return true;
                }
            }
            return false;
        }

        bool FindAndReplace( const CharType* what, size_type whatLength, const CharType* with, size_type withLength, size_type start = 0 )
        {
            if ( data_ )
            {
                auto index = IndexOf( what, whatLength, start );
                if ( index != npos )
                {
                    Replace( index, whatLength, with, withLength );
                    return true;
                }
            }
            return false;
        }



    };

    template< class CharT, class Traits >
    inline std::basic_ostream<CharT, Traits>& operator<<( std::basic_ostream<CharT, Traits>& os, const BasicString<CharT>& str )
    {
        if ( str.size( ) )
        {
            os.write( str.data( ), static_cast<std::streamsize>( str.size( ) ) );
        }
        return os;
    }





    template <class CharT, class CharTraitsT>
    std::basic_istream<CharT, CharTraitsT>& operator >> ( std::basic_istream<CharT, CharTraitsT>& inputStream, BasicString<CharT>& str )
    {
        using IStreamT = std::basic_istream<CharT, CharTraitsT>;
        using CTypeT = std::ctype<CharT>;
        using SizeType = typename BasicString<CharT>::size_type;

        typename IStreamT::iostate inputStreamState = IStreamT::goodbit;
        bool changed = false;
        const typename IStreamT::sentry sentryOk( inputStream );

        if ( sentryOk )
        { 
            const CTypeT& ctypeFacet = std::use_facet<CTypeT>( inputStream.getloc( ) );
            str.erase( );

            try
            {
                SizeType inputStreamWidth = static_cast< SizeType >( inputStream.width( ) );
                SizeType inputSize;
                if ( inputStreamWidth == 0 )
                {
                    inputSize = str.max_size( );
                }
                else
                {
                    inputSize = std::min( inputStreamWidth, str.max_size( ) );
                }

                typename CharTraitsT::int_type inputCharacter = inputStream.rdbuf( )->sgetc( );

                while( inputSize )
                {
                    if ( CharTraitsT::eq_int_type( CharTraitsT::eof( ), inputCharacter ) )
                    {
                        inputStreamState |= IStreamT::eofbit;
                        break;
                    }
                    else if ( ctypeFacet.is( CTypeT::space, CharTraitsT::to_char_type( inputCharacter ) ) )
                    {
                        break;
                    }
                    else
                    {
                        str.push_back( CharTraitsT::to_char_type( inputCharacter ) );
                        changed = true;
                    }
                    inputSize--; 
                    inputCharacter = inputStream.rdbuf( )->snextc( );
                }
            }
            catch ( ... )
            {
                inputStream.setstate( IStreamT::badbit, true );
            }
        }

        inputStream.width( 0 );
        if ( !changed )
        {
            inputStreamState |= IStreamT::failbit;
        }

        inputStream.setstate( inputStreamState );
        return inputStream;
    }






    static_assert( AnsiStringLike< BasicString<char> > );
    static_assert( WideStringLike< BasicString<wchar_t> > );
    static_assert( ContiguousContainerLike< BasicString<char> > );
    static_assert( ContiguousContainerLike< BasicString<wchar_t> > );





    template<typename T>
    class BasicStringView : public std::basic_string_view<T>
    {
    public:
        using Base = std::basic_string_view<T>;
        using CharType = typename Base::value_type;
        using const_iterator = typename Base::const_iterator;
        using const_reference = typename Base::const_reference;
        using size_type = typename Base::size_type;
        using value_type = typename Base::value_type;
        using Base::begin;
        using Base::end;
        using Base::data;
        using Base::size;
        using Base::npos;
    public:
        constexpr BasicStringView( ) noexcept
        {
        }


        constexpr BasicStringView( const CharType* s, size_type count ) noexcept
            : Base( s, count )
        {
        }

        constexpr BasicStringView( const CharType* s ) noexcept
            : Base(s)
        {
        }

        constexpr BasicStringView( const BasicString<T>& s ) noexcept
            : Base( s.data( ), s.size( ) )
        {
        }

        constexpr BasicStringView( const std::basic_string<T>& s ) noexcept
            : Base( s.data( ), s.size( ) )
        {
        }

        constexpr BasicStringView( const std::basic_string_view<T>& s ) noexcept
            : Base( s.data( ), s.size( ) )
        {
        }


        constexpr BasicStringView& operator = ( const CharType* other )
        {
            Base::operator = ( other );
            return *this;
        }

        constexpr BasicStringView& operator = ( const BasicStringView& other )
        {
            Base::operator = ( other );
            return *this;
        }

        constexpr BasicStringView& operator = ( const std::basic_string_view<T>& other )
        {
            Base::operator = ( other );
            return *this;
        }


        constexpr BasicStringView& operator = ( const BasicString<T>& other )
        {
            *this = BasicStringView( other );
            return *this;
        }

        constexpr BasicStringView& operator = ( const std::basic_string<T>& other )
        {
            *this = BasicStringView( other );
            return *this;
        }


        constexpr explicit operator bool( ) const noexcept
        {
            return Base::size( ) != 0;
        }

        constexpr bool empty( ) const noexcept
        {
            return Base::size( ) == 0;
        }



        [[nodiscard]] size_t Hash( ) const noexcept
        {
            if ( Base::data() )
            {
                return XXH3_64bits( Base::data( ), Base::size( ) * sizeof( CharType ) );
            }
            else
            {
                return 0;
            }
        }

        template<typename T>
            requires std::is_same_v<typename T::value_type, value_type>&& std::is_constructible_v<T, const value_type*, size_t>&& std::is_constructible_v<T>
        T To( ) const
        {
			auto buffer = data( );
			auto length = size( );
            if ( buffer && length )
            {
                return T( buffer, length );
            }
            else
            {
                return {};
            }
        }


        /// <summary>
        /// Splits this string into a sequence of substrings using the specified separator character.
        /// </summary>
        /// <param name="separator">The character used as the delimiter for splitting the string.</param>
        /// <param name="removeEmptyEntries">When <c>true</c> any empty tokens produced by adjacent separators or separators at the ends are omitted from the result; when <c>false</c> empty tokens are preserved.</param>
        /// <param name="count">Maximum number of substrings to produce. When equal to <c>npos</c> (the default) there is no limit. When <c>count</c> is zero the function returns an empty vector.</param>
        /// <returns>A <c>VectorT</c> containing the substrings as <c>SubStringT</c> elements. The vector preserves the original left-to-right order of tokens.</returns>
        /// <remarks>
        /// - This method is a thin, const wrapper around <c>Internal::Split</c> and does not modify the source string.
        /// - Template constraint: <c>SubStringT</c> must be constructible from a pointer/length pair (<c>const CharType*, size_type</c>).
        /// - Behavior:
        ///   <list type="number">
        ///     <item><description>If the source string is empty the returned vector contains one empty token when <c>removeEmptyEntries == false</c>, otherwise it is empty.</description></item>
        ///     <item><description>When <c>count</c> is specified and the result reaches <c>count - 1</c> items, the remainder of the source is returned as the final token.</description></item>
        ///   </list>
        /// - Complexity: O(N) where N is the number of characters examined; additional cost depends on <c>VectorT</c> growth and <c>SubStringT</c> construction costs.
        /// - Thread-safety: this member function is const and safe to call concurrently with other const operations. External synchronization is required for concurrent writers.
        /// </remarks>
        /// <exception cref="std::bad_alloc">Thrown when memory allocation fails while constructing the returned vector or substring elements.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Split "a,,b,c" by ',' preserving empty entries:
        /// auto tokens = s.Split&lt;std::string_view, std::vector&lt;std::string_view&gt;&gt;( ',', false );
        /// // tokens: { "a", "", "b", "c" }
        /// </code>
        /// </example>
        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( CharType separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            return Internal::Split<CharType, size_type, SubStringT, VectorT>( Base::data( ), Base::size( ), separator, removeEmptyEntries, count );
        }

        /// <summary>
        /// Splits this string into a sequence of substrings using the specified separator string.
        /// </summary>
        /// <typeparam name="SubStringT">
        /// Type of substrings produced. Must be constructible from <c>const CharType*</c> 
        /// and <c>BasicStringView&lt;CharType&gt;::size_type</c>.
        /// </typeparam>
        /// <typeparam name="VectorT">
        /// Container type used to collect results (for example <c>std::vector&lt;SubStringT&gt;</c>). 
        /// Must be default-constructible and support <c>emplace_back(SubStringT)</c>.
        /// </typeparam>
        /// <param name="separator">
        /// The separator string used to split the current string. An empty separator produces a 
        /// single token containing the whole string (no splitting).
        /// </param>
        /// <param name="removeEmptyEntries">
        /// If <c>true</c> empty tokens are omitted from the returned collection; 
        /// if <c>false</c> empty tokens are included.
        /// </param>
        /// <param name="count">
        /// Maximum number of tokens to produce. Defaults to <c>npos</c> which means no limit. 
        /// When <c>count</c> is non-zero and the number of potential tokens exceeds <c>count</c>, 
        /// the last returned token contains the remainder of the string.
        /// </param>
        /// <returns>A <c>VectorT</c> containing the resulting substrings of type 
        /// <c>SubStringT</c>. When the source string is empty the result is either 
        /// empty or a single empty token depending on <paramref name="removeEmptyEntries"/> semantics.</returns>
        /// <remarks>
        /// This overload constructs a <c>std::basic_string_view&lt;CharType&gt;</c> over <paramref name="separator"/> 
        /// and delegates to the corresponding <c>Split(const std::basic_string_view&lt;CharType&gt;&)</c> overload 
        /// to perform the actual splitting. No additional copying of the separator contents is 
        /// performed beyond the view construction.
        /// The function is <c>const</c> and safe to call concurrently with other const operations. 
        /// The returned substrings are constructed using <c>SubStringT</c> and may allocate.
        /// </remarks>
        /// <exception cref="SystemException">Thrown when memory allocation fails during substring container or substring construction.</exception>
        /// <example>
        /// <code language="cpp">
        /// // Example: split on comma, keep empty entries
        /// BasicString<char> s("a,,b,c");
        /// auto tokens = s.Split<>( std::string(",") ); // tokens == { "a", "", "b", "c" }
        /// </code>
        /// </example>
        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>, typename ContainerT>
            requires std::is_convertible_v<typename ContainerT::value_type, CharType> &&
                std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( const ContainerT& separators, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            return Internal::Split<CharType, size_type, SubStringT, VectorT, ContainerT>( Base::data( ), Base::size( ), separators, removeEmptyEntries, count );
        }

        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( const std::basic_string_view<CharType>& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            return Internal::Split<CharType, size_type, SubStringT, VectorT>( Base::data( ), Base::size( ), separator, removeEmptyEntries, count );
        }

        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( const CharType* separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }

        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( const BasicString<CharType>& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator.c_str( ), separator.size( ) );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }

        template<typename SubStringT = BasicStringView<CharType>, typename VectorT = std::vector<SubStringT>>
            requires std::is_constructible_v<SubStringT, const CharType*, typename BasicStringView<CharType>::size_type>
        [[nodiscard]] VectorT Split( const std::basic_string<CharType>& separator, bool removeEmptyEntries = false, size_type count = npos ) const
        {
            std::basic_string_view<CharType> view( separator.c_str( ), separator.size( ) );
            return Split<SubStringT, VectorT>( view, removeEmptyEntries, count );
        }


    };

    /*
    template<typename T>
    inline BasicString<T>::BasicString( const BasicStringView<T>& v )
        : data_( Initialize( v.data( ), v.size( ) ) )
    {
    }
    */

    template<WideStringLike StringT>
    inline void ToWideString( const char* source, size_t length, unsigned codePage, unsigned flags, StringT& dest )
    {
        auto byteCount = static_cast< int >( length );
        if ( byteCount )
        {
            auto wideCharCount = MultiByteToWideChar( codePage, flags, source, byteCount, nullptr, 0 );
            if ( !wideCharCount )
            {
                ThrowLastOSError( );
            }
            dest.resize( wideCharCount );
            auto rc = MultiByteToWideChar( codePage, flags, source, byteCount, dest.data( ), wideCharCount );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
    }

    namespace Internal
    {
        HCC_EXPORT void ThrowFixedStringArgumentToLong( size_t size, size_t maxSize );
        template<size_t maxSize>
        inline size_t CheckFixedStringSize( size_t size )
        {
            if( size > maxSize )
            {
                ThrowFixedStringArgumentToLong( size, maxSize );
            }
            return size;
        }
    }



    template<typename CharT, size_t maxSize, bool internalSizeInBytes = false>
        requires std::is_same_v<CharT,char> || std::is_same_v<CharT, wchar_t>
    class FixedString
    {
    public:
        using value_type = CharT;
        
        static constexpr bool InternalSizeInBytes = internalSizeInBytes;

        using CharType = CharT;
        static constexpr size_t MaxSize = maxSize;
        using ArrayType = std::array<CharType, MaxSize + 1>;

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

        using StringType = std::conditional_t<std::is_same_v<wchar_t, CharType>, WideString, AnsiString>;
        using StringViewType = std::conditional_t<std::is_same_v<wchar_t, CharType>, std::wstring_view, std::string_view>;
    protected:
        size_t size_ = 0;
    private:
        ArrayType data_ = {};
    protected:
        static size_t CheckSize( size_t size )
        {
            return Internal::CheckFixedStringSize<MaxSize>( size );
        }
        static constexpr size_t ConvertSizeToInternalSize( size_t size )
        {
            if constexpr ( std::is_same_v<CharType, wchar_t> && InternalSizeInBytes )
            {
                return size * sizeof( CharType );
            }
            else
            {
                return size;
            }
        }
        static constexpr size_t ConvertSizeFromInternalSize( size_t size )
        {
            if constexpr ( std::is_same_v<CharType, wchar_t> && InternalSizeInBytes )
            {
                return size / sizeof( CharType );
            }
            else
            {
                return size;
            }
        }

    public:
        constexpr FixedString( ) noexcept = default;

        explicit FixedString( const CharType* str, size_t size )
            : size_( ConvertSizeToInternalSize(CheckSize( size ) ) )
        {
            MemCopy( data_.data( ), str, size );
            data_[ size ] = static_cast< CharType >( 0 );
        }

        explicit FixedString( const CharType* str )
            : size_( ConvertSizeToInternalSize( CheckSize( LengthOf( str ) ) ) )
        {
            if constexpr ( std::is_same_v<CharType, wchar_t> && InternalSizeInBytes )
            {
                auto sz = size_ / sizeof( CharType );
                MemCopy( data_.data( ), str, sz );
                data_[ sz ] = static_cast< CharType >( 0 );
            }
            else
            {
                MemCopy( data_.data( ), str, size_ );
                data_[ size_ ] = static_cast< CharType >( 0 );
            }
        }

        template<ContiguousContainerLike T>
            requires std::is_same_v<typename T::value_type, CharType>
        explicit FixedString( const T& str )
            : size_( ConvertSizeToInternalSize( CheckSize( str.size( ) ) ) )
        {
            if constexpr ( std::is_same_v<CharType, wchar_t> && InternalSizeInBytes )
            {
                auto sz = size_ / sizeof( CharType );
                MemCopy( data_.data( ), str.data( ), sz );
                data_[ sz ] = static_cast< CharType >( 0 );
            }
            else
            {
                MemCopy( data_.data( ), str.data( ), str.size( ) );
                data_[ size_ ] = static_cast< CharType >( 0 );
            }
        }

        void Assign( const CharType* str, size_type length )
        {
            size_ = ConvertSizeToInternalSize( CheckSize( length ) );
            if ( length )
            {
                MemMove( data_.data( ), str, length );
            }
            data_[ length ] = static_cast< CharType >( 0 );
        }


        template<ContiguousContainerLike T>
            requires std::is_same_v<typename T::value_type, CharType>
        FixedString& operator = ( const T& str )
        {
            Assign( str.data( ), str.size( ) );
            return *this;
        }

        FixedString& operator = ( const CharType* str )
        {
            Assign( str, LengthOf( str ) );
            return *this;
        }

        [[nodiscard]] constexpr size_type size( ) const noexcept
        {
            if constexpr ( std::is_same_v<CharType, wchar_t> && InternalSizeInBytes )
            {
                auto sz = ConvertSizeFromInternalSize( size_ );
                return sz <= MaxSize ? sz : 0;
            }
            else
            {
                return size_ <= MaxSize ? size_ : 0;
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


        [[nodiscard]] constexpr const CharType* c_str( ) const noexcept
        {
            if constexpr ( std::is_same_v<CharType, char> )
            {
                return size( ) ? data_.data( ) : "";
            }
            else
            {
                return size( ) ? data_.data( ) : L"";
            }
        }

        [[nodiscard]] constexpr const CharType* data( ) const noexcept
        {
            return data_.data( );
        }
        [[nodiscard]] constexpr CharType* data( ) noexcept
        {
            return data_.data( );
        }

        [[nodiscard]] constexpr reference at( size_type index ) noexcept
        {
            return data_.at( index );
        }
        [[nodiscard]] constexpr const_reference at( size_type index ) const noexcept
        {
            return data_.at( index );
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

        


        [[nodiscard]] StringType ToString( ) const
        {
            if ( size_ )
            {
                return StringType( data_.data( ), size( ) );
            }
            return {};
        }

        [[nodiscard]] StringViewType ToStringView( ) const
        {
            if ( size_ )
            {
                return StringViewType( data_.data( ), size( ) );
            }
            return {};
        }

    private:
        [[nodiscard]] static bool AreEqual( const CharType* first, size_type firstSize, const CharType* second, size_type secondSize )
        {
            if ( first && firstSize )
            {
                if ( second )
                {
                    if ( firstSize == secondSize )
                    {
                        return Internal::Compare( first, firstSize, second, secondSize ) == 0;
                    }
                }
                return false;
            }
            return second && secondSize ? false : true;
        }

    public:
        template<size_t M, bool ist>
        bool operator == ( const FixedString<CharType,M, ist>& other ) const
        {
            return AreEqual( data( ), size( ), other.data( ), other.size( ) );
        }
        template<size_t M, bool ist>
        bool operator != ( const FixedString<CharType, M,ist>& other ) const
        {
            return AreEqual( data( ), size( ), other.data( ), other.size( ) ) == false;
        }

    };

    template<size_t maxSize>
    using FixedWideString = FixedString<wchar_t, maxSize>;
    template<size_t maxSize>
    using FixedAnsiString = FixedString<char, maxSize>;



    template<WideStringLike StringT>
    inline void ToWideString( const char* source, size_t length, StringT& dest )
    {
        ToWideString( source, length, CP_ACP, 0, dest );
    }

    template<AnsiStringLike AnsiStringT,WideStringLike WideStringT>
    inline void ToWideString( const AnsiStringT& source, WideStringT& dest )
    {
        ToWideString( source.c_str( ), source.length( ), dest );
    }
    inline WideString ToWideString( const std::string& source )
    {
        WideString result;
        ToWideString( source, result );
        return result;
    }
    inline std::wstring to_wstring( const std::string& source )
    {
        std::wstring result;
        ToWideString( source, result );
        return result;
    }

    inline WideString ToWideString( const AnsiString& source )
    {
        WideString result;
        ToWideString( source, result );
        return result;
    }

    inline std::wstring to_wstring( const AnsiString& source )
    {
        std::wstring result;
        ToWideString( source, result );
        return result;
    }



    inline WideString ToWideString( const std::string_view& source )
    {
        WideString result;
        ToWideString( source.data( ), source.size( ), result );
        return result;
    }

    inline std::wstring to_wstring( const std::string_view& source )
    {
        std::wstring result;
        ToWideString( source.data( ), source.size( ), result );
        return result;
    }

    inline WideString ToWideString( const char* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = strlen( source );
            WideString result;
            ToWideString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    inline std::wstring to_wstring( const char* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = strlen( source );
            std::wstring result;
            ToWideString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    inline WideString ToWideString( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            WideString result( source, length );
            return result;
        }
        else
        {
            return {};
        }
    }

    inline std::wstring to_wstring( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            std::wstring result( source, length );
            return result;
        }
        else
        {
            return {};
        }
    }

    HCC_EXPORT WideString ToWideString( bool value );
    HCC_EXPORT WideString ToWideString( SByte value, int base = 10 );
    HCC_EXPORT WideString ToWideString( Byte value, int base = 10 );
    HCC_EXPORT WideString ToWideString( Int16 value, int base = 10 );
    HCC_EXPORT WideString ToWideString( UInt16 value, int base = 10 );
    HCC_EXPORT WideString ToWideString( Int32 value, int base = 10 );
    HCC_EXPORT WideString ToWideString( UInt32 value, int base = 10 );
    HCC_EXPORT WideString ToWideString( Int64 value, int base = 10 );
    HCC_EXPORT WideString ToWideString( UInt64 value, int base = 10 );
    HCC_EXPORT WideString ToWideStringInvariant( Single value, int width, int precision );
    HCC_EXPORT WideString ToWideStringInvariant( Single value );
    HCC_EXPORT WideString ToWideString( Single value );
    HCC_EXPORT WideString ToWideString( Single value, int width, int precission );
    HCC_EXPORT WideString ToWideString( Single value, const std::locale& locale );
    HCC_EXPORT WideString ToWideString( Single value, int width, int precission, const std::locale& locale );
    HCC_EXPORT WideString ToWideString( Double value );
    HCC_EXPORT WideString ToWideString( const DateTime& value );
    HCC_EXPORT WideString ToWideString( const TimeSpan& value );
    HCC_EXPORT WideString ToWideString( const Guid& value );
    HCC_EXPORT WideString ToWideString( const Currency& value );
    HCC_EXPORT WideString ToWideString( const Variant& value );

    struct FixedSizeMemoryManagerStatistics;

    [[nodiscard]] HCC_EXPORT  WideString ToWideString( const FixedSizeMemoryManagerStatistics& statistics );
    

    template<AnsiStringLike StringT>
    inline void ToAnsiString( const wchar_t* source, size_t length, unsigned codePage, unsigned flags, StringT& dest )
    {
        auto wideCharCount = static_cast< int >( length );
        if ( wideCharCount )
        {
            auto byteCount = WideCharToMultiByte( codePage, flags, source, wideCharCount, nullptr, 0, nullptr, nullptr );
            if ( !byteCount )
            {
                ThrowLastOSError( );
            }
            dest.resize( byteCount );
            auto rc = WideCharToMultiByte( codePage, flags, source, wideCharCount, dest.data( ), byteCount, nullptr, nullptr );
            if ( !rc )
            {
                ThrowLastOSError( );
            }
        }
    }

    template<AnsiStringLike StringT>
    inline void ToAnsiString( const wchar_t* source, size_t length, StringT& dest )
    {
        ToAnsiString( source, length, CP_ACP, 0, dest );
    }

    template<WideStringLike WideStringT,AnsiStringLike AnsiStringT>
    inline void ToAnsiString( const WideStringT& source, AnsiStringT& dest )
    {
        ToAnsiString( source.c_str( ), source.length( ), CP_ACP, 0, dest );
    }
    template<AnsiStringLike AnsiStringT = AnsiString, WideStringLike WideStringT>
    inline AnsiStringT ToAnsiString( const WideStringT& source )
    {
        AnsiStringT result;
        ToAnsiString( source, result );
        return result;
    }

    template<AnsiStringLike AnsiStringT = std::string, WideStringLike WideStringT>
    inline AnsiStringT to_string( const WideStringT& source )
    {
        AnsiStringT result;
        ToAnsiString( source, result );
        return result;
    }

    inline void ToAnsiString( const std::wstring_view& source, AnsiString& dest )
    {
        ToAnsiString( source.data( ), source.length( ), CP_ACP, 0, dest );
    }

    inline void to_string( const std::wstring_view& source, std::string& dest )
    {
        ToAnsiString( source.data( ), source.length( ), CP_ACP, 0, dest );
    }

    inline AnsiString ToAnsiString( const std::wstring_view& source )
    {
        AnsiString result;
        ToAnsiString( source, result );
        return result;
    }

    inline std::string to_string( const std::wstring_view& source )
    {
        std::string result;
        to_string( source, result );
        return result;
    }

    inline AnsiString ToAnsiString( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            AnsiString result;
            ToAnsiString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    inline std::string to_string( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            std::string result;
            ToAnsiString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    template<AnsiStringLike StringT = AnsiString>
    inline StringT ToAnsiString( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            StringT result;
            ToAnsiString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    template<AnsiStringLike StringT = std::string>
    inline StringT to_string( const wchar_t* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = wcslen( source );
            StringT result;
            ToAnsiString( source, length, CP_ACP, 0, result );
            return result;
        }
        else
        {
            return {};
        }
    }

    template<AnsiStringLike StringT = AnsiString>
    inline StringT ToAnsiString( const char* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = strlen( source );
            StringT result( source, length );
            return result;
        }
        else
        {
            return {};
        }
    }

    template<AnsiStringLike StringT = std::string>
    inline StringT to_string( const char* source )
    {
        if ( source && source[ 0 ] )
        {
            auto length = strlen( source );
            StringT result( source, length );
            return result;
        }
        else
        {
            return {};
        }
    }

    inline AnsiString ToAnsiString( const std::string& source )
    {
        AnsiString result( source.c_str(), source.size() );
        return result;
    }

    inline std::string to_string( const AnsiString& source )
    {
        std::string result( source.c_str( ), source.size( ) );
        return result;
    }


    HCC_EXPORT AnsiString ToAnsiString( bool value );
    HCC_EXPORT AnsiString ToAnsiString( SByte value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( Byte value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( Int16 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( UInt16 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( Int32 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( UInt32 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( Int64 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiString( UInt64 value, int base = 10 );
    HCC_EXPORT AnsiString ToAnsiStringInvariant( Single value, int width, int precision );
    HCC_EXPORT AnsiString ToAnsiStringInvariant( Single value );
    HCC_EXPORT AnsiString ToAnsiString( Single value );
    HCC_EXPORT AnsiString ToAnsiString( Single value, const std::locale& locale );
    HCC_EXPORT AnsiString ToAnsiString( Single value, int width, int precision );
    HCC_EXPORT AnsiString ToAnsiString( Single value, int width, int precision, const std::locale& locale );
    HCC_EXPORT AnsiString ToAnsiStringInvariant( Double value, int width, int precision );
    HCC_EXPORT AnsiString ToAnsiStringInvariant( Double value );
    HCC_EXPORT AnsiString ToAnsiString( Double value );
    HCC_EXPORT AnsiString ToAnsiString( Double value, const std::locale& locale );
    HCC_EXPORT AnsiString ToAnsiString( Double value, int width, int precision );
    HCC_EXPORT AnsiString ToAnsiString( Double value, int width, int precision, const std::locale& locale );
    HCC_EXPORT AnsiString ToAnsiString( const DateTime& value );
    HCC_EXPORT AnsiString ToAnsiString( const TimeSpan& value );
    HCC_EXPORT AnsiString ToAnsiString( const Guid& value );
    HCC_EXPORT AnsiString ToAnsiString( const Currency& value );
    HCC_EXPORT AnsiString ToAnsiString( const Variant& value );

    [[nodiscard]] HCC_EXPORT  AnsiString ToAnsiString( const FixedSizeMemoryManagerStatistics& statistics );

    

    HCC_EXPORT bool ParseBoolean( const wchar_t* str ) noexcept;
    HCC_EXPORT bool ParseBoolean( const char* str ) noexcept;

    template<SimpleStringLike StringT>
    inline bool ParseBoolean( const StringT& str ) noexcept
    {
        return ParseBoolean( str.c_str( ) );
    }

    HCC_EXPORT bool TryParseBoolean( const wchar_t* str, bool& value ) noexcept;
    HCC_EXPORT bool TryParseBoolean( const char* str, bool& value ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseBoolean( const StringT& str, bool& value ) noexcept
    {
        return TryParseBoolean( str.c_str( ), value );
    }

    template<typename T>
        requires std::is_same_v<char,T> || std::is_same_v<wchar_t, T>
    inline bool TryParse( const T* str, bool& value )
    {
        return TryParseBoolean( str, value );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, bool& value ) noexcept
    {
        return TryParseBoolean( str.c_str( ), value );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<bool,T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str )
    { 
        return ParseBoolean( str );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<bool, T>
    inline T Parse( const StringT& str )
    {
        return ParseBoolean( str.c_str() );
    }



    HCC_EXPORT Byte ParseByte( const wchar_t* str, int radix = 10 );
    HCC_EXPORT Byte ParseByte( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline Byte ParseByte( const StringT& str, int radix = 10 )
    {
        return ParseByte( str.c_str( ), radix );
    }
    
    HCC_EXPORT bool TryParseByte( const wchar_t* str, Byte& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseByte( const char* str, Byte& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseByte( const StringT& str, Byte& value, int radix = 10 ) noexcept
    {
        return TryParseByte( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, Byte& value, int radix = 10 )
    {
        return TryParseByte( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, Byte& value, int radix = 10 ) noexcept
    {
        return TryParseByte( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<Byte, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseByte( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<Byte, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseByte( str.c_str( ), radix );
    }



    HCC_EXPORT SByte ParseSByte( const wchar_t* str, int radix = 10 );
    HCC_EXPORT SByte ParseSByte( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline SByte ParseSByte( const StringT& str, int radix = 10 )
    {
        return ParseSByte( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseSByte( const wchar_t* str, SByte& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseSByte( const char* str, SByte& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseSByte( const StringT& str, SByte& value, int radix = 10 ) noexcept
    {
        return TryParseSByte( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, SByte& value, int radix = 10 )
    {
        return TryParseSByte( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, SByte& value, int radix = 10 ) noexcept
    {
        return TryParseSByte( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<SByte, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseSByte( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<SByte, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseSByte( str.c_str( ), radix );
    }


    HCC_EXPORT Int16 ParseInt16( const wchar_t* str, int radix = 10 );
    HCC_EXPORT Int16 ParseInt16( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline Int16 ParseInt16( const StringT& str, int radix = 10 )
    {
        return ParseInt16( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseInt16( const wchar_t* str, Int16& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseInt16( const char* str, Int16& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseInt16( const StringT& str, Int16& value, int radix = 10 ) noexcept
    {
        return TryParseInt16( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, Int16& value, int radix = 10 )
    {
        return TryParseInt16( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, Int16& value, int radix = 10 ) noexcept
    {
        return TryParseInt16( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<Int16, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseInt16( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<Int16, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseInt16( str.c_str( ), radix );
    }


    HCC_EXPORT UInt16 ParseUInt16( const wchar_t* str, int radix = 10 );
    HCC_EXPORT UInt16 ParseUInt16( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline UInt16 ParseUInt16( const StringT& str, int radix = 10 )
    {
        return ParseUInt16( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseUInt16( const wchar_t* str, UInt16& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseUInt16( const char* str, UInt16& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseUInt16( const StringT& str, UInt16& value, int radix = 10 ) noexcept
    {
        return TryParseUInt16( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, UInt16& value, int radix = 10 )
    {
        return TryParseUInt16( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, UInt16& value, int radix = 10 ) noexcept
    {
        return TryParseUInt16( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<UInt16, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseUInt16( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<UInt16, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseUInt16( str.c_str( ), radix );
    }


    HCC_EXPORT Int32 ParseInt32( const wchar_t* str, int radix = 10 );
    HCC_EXPORT Int32 ParseInt32( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline Int32 ParseInt32( const StringT& str, int radix = 10 )
    {
        return ParseInt32( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseInt32( const wchar_t* str, Int32& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseInt32( const char* str, Int32& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseInt32( const StringT& str, Int32& value, int radix = 10 ) noexcept
    {
        return TryParseInt32( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, Int32& value, int radix = 10 )
    {
        return TryParseInt32( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, Int32& value, int radix = 10 ) noexcept
    {
        return TryParseInt32( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<Int32, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseInt32( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<Int32, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseInt32( str.c_str( ), radix );
    }


    HCC_EXPORT UInt32 ParseUInt32( const wchar_t* str, int radix = 10 );
    HCC_EXPORT UInt32 ParseUInt32( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline UInt32 ParseUInt32( const StringT& str, int radix = 10 )
    {
        return ParseUInt32( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseUInt32( const wchar_t* str, UInt32& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseUInt32( const char* str, UInt32& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseUInt32( const StringT& str, UInt32& value, int radix = 10 ) noexcept
    {
        return TryParseUInt32( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, UInt32& value, int radix = 10 )
    {
        return TryParseUInt32( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, UInt32& value, int radix = 10 ) noexcept
    {
        return TryParseUInt32( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<UInt32, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseUInt32( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<UInt32, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseUInt32( str.c_str( ), radix );
    }


    HCC_EXPORT Int64 ParseInt64( const wchar_t* str, int radix = 10 );
    HCC_EXPORT Int64 ParseInt64( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline Int64 ParseInt64( const StringT& str, int radix = 10 )
    {
        return ParseInt64( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseInt64( const wchar_t* str, Int64& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseInt64( const char* str, Int64& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseInt64( const StringT& str, Int64& value, int radix = 10 ) noexcept
    {
        return TryParseInt64( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, Int64& value, int radix = 10 )
    {
        return TryParseInt64( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, Int64& value, int radix = 10 ) noexcept
    {
        return TryParseInt64( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<Int64, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseInt64( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<Int64, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseInt64( str.c_str( ), radix );
    }


    HCC_EXPORT UInt64 ParseUInt64( const wchar_t* str, int radix = 10 );
    HCC_EXPORT UInt64 ParseUInt64( const char* str, int radix = 10 );

    template<SimpleStringLike StringT>
    inline UInt64 ParseUInt64( const StringT& str, int radix = 10 )
    {
        return ParseUInt64( str.c_str( ), radix );
    }

    HCC_EXPORT bool TryParseUInt64( const wchar_t* str, UInt64& value, int radix = 10 ) noexcept;
    HCC_EXPORT bool TryParseUInt64( const char* str, UInt64& value, int radix = 10 ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseUInt64( const StringT& str, UInt64& value, int radix = 10 ) noexcept
    {
        return TryParseUInt64( str.c_str( ), value, radix );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, UInt64& value, int radix = 10 )
    {
        return TryParseUInt64( str, value, radix );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, UInt64& value, int radix = 10 ) noexcept
    {
        return TryParseUInt64( str.c_str( ), value, radix );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<UInt64, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str, int radix = 10 )
    {
        return ParseUInt64( str, radix );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<UInt64, T>
    inline T Parse( const StringT& str, int radix = 10 )
    {
        return ParseUInt64( str.c_str( ), radix );
    }

    HCC_EXPORT Single ParseSingle( const wchar_t* str );
    HCC_EXPORT Single ParseSingle( const char* str );

    template<SimpleStringLike StringT>
    inline Single ParseSingle( const StringT& str )
    {
        return ParseSingle( str.c_str( ) );
    }

    HCC_EXPORT bool TryParseSingle( const wchar_t* str, float& value ) noexcept;
    HCC_EXPORT bool TryParseSingle( const char* str, float& value ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseSingle( const StringT& str, float& value ) noexcept
    {
        return TryParseSingle( str.c_str( ), value );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, float& value )
    {
        return TryParseSingle( str, value );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, float& value ) noexcept
    {
        return TryParseSingle( str.c_str( ), value );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<float, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str )
    {
        return ParseSingle( str );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<float, T>
    inline T Parse( const StringT& str )
    {
        return ParseSingle( str.c_str( ) );
    }

    HCC_EXPORT Single ParseSingleInvariant( const wchar_t* str );
    HCC_EXPORT Single ParseSingleInvariant( const char* str );

    template<SimpleStringLike StringT>
    inline Single ParseSingleInvariant( std::locale locale, const StringT& str )
    {
        return ParseSingleInvariant( str.c_str( ) );
    }

    HCC_EXPORT bool TryParseSingleInvariant( const wchar_t* str, float& value ) noexcept;
    HCC_EXPORT bool TryParseSingleInvariant( const char* str, float& value ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseSingleInvariant( const StringT& str, float& value ) noexcept
    {
        return TryParseSingleInvariant( str.c_str( ), value );
    }


    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParseInvariant( const CharT* str, float& value )
    {
        return TryParseSingleInvariant( str, value );
    }
    template<SimpleStringLike StringT>
    inline bool TryParseInvariant( const StringT& str, float& value) noexcept
    {
        return TryParseSingleInvariant( str.c_str( ), value );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<float, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T ParseInvariant( const CharT* str )
    {
        return ParseSingleInvariant( str );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<float, T>
    inline T ParseInvariant( const StringT& str )
    {
        return ParseSingleInvariant( str.c_str( ) );
    }


    HCC_EXPORT Double ParseDouble( const wchar_t* str );
    HCC_EXPORT Double ParseDouble( const char* str );

    template<SimpleStringLike StringT>
    inline Double ParseDouble( const StringT& str )
    {
        return ParseDouble( str.c_str( ) );
    }

    HCC_EXPORT bool TryParseDouble( const wchar_t* str, double& value ) noexcept;
    HCC_EXPORT bool TryParseDouble( const char* str, double& value ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseDouble( const StringT& str, double& value ) noexcept
    {
        return TryParseDouble( str.c_str( ), value );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParse( const CharT* str, double& value )
    {
        return TryParseDouble( str, value );
    }
    template<SimpleStringLike StringT>
    inline bool TryParse( const StringT& str, double& value ) noexcept
    {
        return TryParseDouble( str.c_str( ), value );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<double, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T Parse( const CharT* str )
    {
        return ParseDouble( str );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<double, T>
    inline T Parse( const StringT& str )
    {
        return ParseDouble( str.c_str( ) );
    }


    HCC_EXPORT Double ParseDoubleInvariant( const wchar_t* str );
    HCC_EXPORT Double ParseDoubleInvariant( const char* str );

    template<SimpleStringLike StringT>
    inline Double ParseDoubleInvariant( const StringT& str )
    {
        return ParseDoubleInvariant( str.c_str( ) );
    }

    HCC_EXPORT bool TryParseDoubleInvariant( const wchar_t* str, double& value ) noexcept;
    HCC_EXPORT bool TryParseDoubleInvariant( const char* str, double& value ) noexcept;

    template<SimpleStringLike StringT>
    inline bool TryParseDoubleInvariant( const StringT& str, double& value ) noexcept
    {
        return TryParseDoubleInvariant( str.c_str( ), value );
    }

    template<typename CharT>
        requires std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT>
    inline bool TryParseInvariant( const CharT* str, double& value )
    {
        return TryParseDoubleInvariant( str, value );
    }
    template<SimpleStringLike StringT>
    inline bool TryParseInvariant( const StringT& str, double& value ) noexcept
    {
        return TryParseDoubleInvariant( str.c_str( ), value );
    }

    template<typename T, typename CharT>
        requires std::is_same_v<double, T> && ( std::is_same_v<char, CharT> || std::is_same_v<wchar_t, CharT> )
    inline T ParseInvariant( const CharT* str )
    {
        return ParseDoubleInvariant( str );
    }
    template<typename T, SimpleStringLike StringT>
        requires std::is_same_v<double, T>
    inline T ParseInvariant( const StringT& str )
    {
        return ParseDoubleInvariant( str.c_str( ) );
    }



    inline bool IsAlnum( wchar_t c )
    {
        return std::iswalnum( c );
    }
    inline bool IsAlnum( char c )
    {
        return std::isalnum( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsAlpha( wchar_t c )
    {
        return std::iswalpha( c );
    }
    inline bool IsAlpha( char c )
    {
        return std::isalpha( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsBlank( wchar_t c )
    {
        return std::iswblank( c );
    }
    inline bool IsBlank( char c )
    {
        return std::isblank( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsCntrl( wchar_t c )
    {
        return std::iswcntrl( c );
    }
    inline bool IsCntrl( char c )
    {
        return std::iscntrl( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsDigit( wchar_t c )
    {
        return std::iswdigit( c );
    }
    inline bool IsDigit( char c )
    {
        return std::isdigit( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsGraph( wchar_t c )
    {
        return std::iswgraph( c );
    }
    inline bool IsGraph( char c )
    {
        return std::isgraph( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsLower( wchar_t c )
    {
        return std::iswlower( c );
    }
    inline bool IsLower( char c )
    {
        return std::islower( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsPrint( wchar_t c )
    {
        return std::iswprint( c );
    }
    inline bool IsPrint( char c )
    {
        return std::isprint( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsPunct( wchar_t c )
    {
        return std::iswpunct( c );
    }
    inline bool IsPunct( char c )
    {
        return std::ispunct( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsSpace( wchar_t c )
    {
        return std::iswspace( c );
    }
    inline bool IsSpace( char c )
    {
        return std::isspace( static_cast<int>( std::bit_cast<Byte>( c ) ) );
    }
    inline bool IsUpper( wchar_t c )
    {
        return std::iswupper( c );
    }
    inline bool IsUpper( char c )
    {
        return std::isupper( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }
    inline bool IsXDigit( wchar_t c )
    {
        return std::iswxdigit( c );
    }
    inline bool IsXDigit( char c )
    {
        return std::isxdigit( static_cast< int >( std::bit_cast< Byte >( c ) ) );
    }

    template<typename T>
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T TrimTrailing( const T& str, bool( testFunction )( typename T::value_type c ) )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );
        while ( end > begin )
        {
            --end;
            CharType c = *end;
            if ( testFunction( c ) == false )
            {
                ++end;
                break;
            }
        }
        return StringType( begin, end );
    }

    template<typename T >
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T TrimTrailing( const T& str )
    {
        return TrimTrailing<T>( str, IsSpace );
    }

    template<typename T>
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T Trim( const T& str, bool( testFunction )( typename T::value_type c ) )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );

        while ( begin < end )
        {
            CharType c = *begin;
            if ( testFunction( c ) == false )
            {
                break;
            }
            ++begin;
        }
        if ( begin < end )
        {
            while ( end > begin )
            {
                --end;
                CharType c = *end;
                if ( testFunction( c ) == false )
                {
                    ++end;
                    break;
                }
            }
        }
        return StringType( begin, end );
    }

    template<typename T >
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T Trim( const T& str )
    {
        return Trim<T>( str, IsSpace );
    }


    template<typename T>
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T TrimLeading( const T& str, bool( testFunction )( typename T::value_type c ) )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );

        while ( begin < end )
        {
            CharType c = *begin;
            if ( testFunction( c ) == false )
            {
                break;
            }
            ++begin;
        }
        return StringType( begin, end );
    }

    template<typename T >
        requires ( IsStdBasicString<T> || IsStdBasicStringView<T> || IsBasicString<T> || IsBasicStringView<T> )
    inline T TrimLeading( const T& str )
    {
        return TrimLeading<T>( str, IsSpace );
    }

    template<typename T >
        requires ( IsStdBasicString<T> || IsBasicString<T> )
    inline T Strip( const T& str, bool( testFunction )( typename T::value_type c ) )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );
        StringType result;
        result.reserve( str.size( ) );
        while ( begin < end )
        {
            CharType c = *begin;
            if ( testFunction( c ) == false )
            {
                result += c;
            }
            ++begin;
        }
        return result;
    }

    


    template<typename T >
        requires ( IsStdBasicString<T> )
    inline T ToLower( const T& str )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );
        StringType result;

        result.reserve( str.size( ) );

        while ( begin < end )
        {
            CharType c = *begin;
            if ( IsUpper( c ) == false )
            {
                result += c;
            }
            else
            {
                result += ToLower( c );
            }
            ++begin;
        }
        return result;
    }
    template<typename T >
        requires ( IsBasicString<T> )
    inline T ToLower( const T& str )
    {
        return str.ToLower( );
    }



    template<typename T >
        requires ( IsStdBasicString<T> )
    inline T ToUpper( const T& str )
    {
        using StringType = T;
        using CharType = StringType::value_type;
        auto begin = str.begin( );
        auto end = str.end( );
        StringType result;
        result.reserve( str.size( ) );
        while ( begin < end )
        {
            CharType c = *begin;
            if ( IsLower( c ) == false )
            {
                result += c;
            }
            else
            {
                result += ToUpper( c );
            }
            ++begin;
        }
        return result;
    }

    template<typename T >
        requires ( IsBasicString<T> )
    inline T ToUpper( const T& str )
    {
        return str.ToUpper( );
    }


    template<SimpleCharSpanLike SpanT>
    inline bool StartsWith( const SpanT& span, typename SpanT::value_type value )
    {
        if ( span.size( ) )
        {
            return span[ 0 ] == value;
        }
        return false;
    }

    template<SimpleCharSpanLike SpanT>
    inline bool EndsWith( const SpanT& span, typename SpanT::value_type value )
    {
        auto size = span.size( );
        if ( size )
        {
            return span[ size - 1 ] == value;
        }
        return false;
    }


    /// <summary>
    /// Replaces all non-overlapping occurrences of a sequence in a string.
    /// </summary>
    /// <typeparam name="CharT">The string character type.</typeparam>
    /// <param name="str">The source string.</param>
    /// <param name="what">The sequence to find. An empty sequence leaves the source unchanged.</param>
    /// <param name="with">The replacement sequence.</param>
    /// <returns>A new string containing the replacements.</returns>
    template<typename CharT>
    std::basic_string<CharT> FindAndReplace( const std::basic_string<CharT>& str, const std::basic_string<CharT>& what, const std::basic_string<CharT>& with )
    {
        if ( what.empty( ) )
        {
            return str;
        }
        std::basic_string<CharT> result;
        typename std::basic_string<CharT>::size_type position = 0;
        auto match = str.find( what, position );
        while ( match != std::basic_string<CharT>::npos )
        {
            result.append( str, position, match - position );
            result.append( with );
            position = match + what.size( );
            match = str.find( what, position );
        }
        result.append( str, position, std::basic_string<CharT>::npos );
        return result;
    }





    [[nodiscard]] inline  AnsiString FormatV( const std::string_view fmt, const std::format_args args )
    {
        boost::container::small_vector<char, 128> result;
        std::vformat_to( std::back_insert_iterator{ result }, fmt, args );
        return AnsiString( result.data( ), result.size( ) );
    }

    [[nodiscard]] inline  WideString FormatV( const std::wstring_view fmt, const std::wformat_args args )
    {
        boost::container::small_vector<wchar_t, 128> result;
        std::vformat_to( std::back_insert_iterator{ result }, fmt, args );
        return WideString( result.data( ), result.size( ) );
    }

    [[nodiscard]] inline  AnsiString FormatV( const std::locale& locale, const std::string_view fmt, const std::format_args args )
    {
        boost::container::small_vector<char, 128> result;
        std::vformat_to( std::back_insert_iterator{ result }, locale, fmt, args );
        return AnsiString( result.data( ), result.size( ) );
    }

    [[nodiscard]] inline  WideString FormatV( const std::locale& locale, const std::wstring_view fmt, const std::wformat_args args )
    {
        boost::container::small_vector<wchar_t, 128> result;
        std::vformat_to( std::back_insert_iterator{ result }, locale, fmt, args );
        return WideString( result.data( ), result.size( ) );
    }


    template <class... Types>
    [[nodiscard]] inline  AnsiString Format( const std::format_string<Types...> fmt, Types&&... args )
    {
        return FormatV( fmt.get( ), std::make_format_args( args... ) );
    }

    template <class... Types>
    [[nodiscard]] inline  WideString Format( const std::wformat_string<Types...> fmt, Types&&... args )
    {
        return FormatV( fmt.get( ), std::make_wformat_args( args... ) );
    }


    template <class... Types>
    [[nodiscard]] inline  AnsiString Format( const std::locale& locale, const std::format_string<Types...> fmt, Types&&... args )
    {
        return FormatV( locale, fmt.get( ), std::make_format_args( args... ) );
    }

    template <class... Types>
    [[nodiscard]] inline  WideString Format( const std::locale& locale, const std::wformat_string<Types...> fmt, Types&&... args )
    {
        return FormatV( locale, fmt.get( ), std::make_wformat_args( args... ) );
    }

    //
    template <class... Types>
    inline void PrintLn( const std::format_string<Types...> fmt, Types&&... args )
    {
        auto str = FormatV( fmt.get( ), std::make_format_args( args... ) );
        puts( str.c_str( ) );
    }

    template <class... Types>
    inline void PrintLn( const std::wformat_string<Types...> fmt, Types&&... args )
    {
        auto str = FormatV( fmt.get( ), std::make_wformat_args( args... ) );
        _putws( str.c_str( ) );
    }


    template <class... Types>
    inline void PrintLn( const std::locale& locale, const std::format_string<Types...> fmt, Types&&... args )
    {
        auto str = FormatV( locale, fmt.get( ), std::make_format_args( args... ) );
        puts( str.c_str( ) );
    }

    template <class... Types>
    inline void PrintLn( const std::locale& locale, const std::wformat_string<Types...> fmt, Types&&... args )
    {
        auto str = FormatV( locale, fmt.get( ), std::make_wformat_args( args... ) );
        _putws( str.c_str( ) );
    }



    namespace Html
    {
        /// <summary>
        /// Converts a string to an HTML-encoded string.
        /// </summary>
        /// <param name="text"></param>
        /// A pointer to the text to encode.
        /// <param name="textLength">
        /// The length of the text to encode.
        /// </param>
        /// <returns>
        /// The HTML-encoded string.
        /// </returns>
        template<WideStringLike T>
        HCC_EXPORT T Encode( const wchar_t* text, size_t textLength );

        

        /// <summary>
        /// Converts a string that has been HTML-encoded for HTTP transmission into a decoded string.
        /// </summary>
        /// <param name="text"></param>
        /// A pointer to the text to decode.
        /// <param name="textLength">
        /// The length of the text to decode.
        /// </param>
        /// <returns>
        /// The HTML-decoded string.
        /// </returns>
        template<WideStringLike T>
        HCC_EXPORT T Decode( const wchar_t* text, size_t textLength );

        
        

        template<WideStringLike StringT, typename ArgStringT>
            requires std::is_same_v<ArgStringT, WideString> || std::is_same_v<ArgStringT, std::wstring> || std::is_same_v<ArgStringT, std::wstring_view>
        inline StringT Encode( const ArgStringT& str )
        {
            if ( str.empty( ) == false )
            {
                return Encode<StringT>( str.data( ), str.size( ) );
            }
            return {};
        }

        template<WideStringLike StringT, typename ArgStringT>
            requires std::is_same_v<ArgStringT, WideString> || std::is_same_v<ArgStringT, std::wstring> || std::is_same_v<ArgStringT, std::wstring_view>
        inline StringT Decode( const ArgStringT& str )
        {
            if ( str.empty( ) == false )
            {
                return Decode<StringT>( str.data( ), str.size( ) );
            }
            return {};
        }

        template<AnsiStringLike T>
        inline T Encode( const char* text, size_t textLength )
        {
            WideString ws;
            ToWideString( text, textLength, ws );
            auto encoded = Encode<WideString>( ws );
            T result;
            ToAnsiString( encoded.c_str( ), encoded.size( ), result );
            return result;
        }
        template<AnsiStringLike T>
        inline T Decode( const char* text, size_t textLength )
        {
            WideString ws;
            ToWideString( text, textLength, ws );
            auto decoded = Decode<WideString>( ws );
            T result;
            ToAnsiString( decoded.c_str( ), decoded.size( ), result );
            return result;
        }


        template<AnsiStringLike StringT, typename ArgStringT>
            requires std::is_same_v<ArgStringT, AnsiString> || std::is_same_v<ArgStringT, std::string> || std::is_same_v<ArgStringT, std::string_view>
        inline StringT Encode( const ArgStringT& str )
        {
            if ( str.empty( ) == false )
            {
                return Encode<StringT>( str.data( ), str.size( ) );
            }
            return {};
        }

        template<AnsiStringLike StringT, typename ArgStringT>
            requires std::is_same_v<ArgStringT, AnsiString> || std::is_same_v<ArgStringT, std::string> || std::is_same_v<ArgStringT, std::string_view>
        inline StringT Decode( const ArgStringT& str )
        {
            if ( str.empty( ) == false )
            {
                return Decode<StringT>( str.data( ), str.size( ) );
            }
            return {};
        }
    }

}


namespace std
{
    template<> struct hash<Harlinn::Common::Core::WideString>
    {
        std::size_t operator()( const Harlinn::Common::Core::WideString& s ) const noexcept
        {
            return s.Hash( );
        }
    };

    template<> struct hash<Harlinn::Common::Core::WideStringView>
    {
        std::size_t operator()( const Harlinn::Common::Core::WideStringView& s ) const noexcept
        {
            return s.Hash( );
        }
    };


    template<> struct hash<Harlinn::Common::Core::AnsiString>
    {
        std::size_t operator()( const Harlinn::Common::Core::AnsiString& s ) const noexcept
        {
            return s.Hash( );
        }
    };

    template<> struct hash<Harlinn::Common::Core::AnsiStringView>
    {
        std::size_t operator()( const Harlinn::Common::Core::AnsiStringView& s ) const noexcept
        {
            return s.Hash( );
        }
    };

    
    template<typename CharT>
    struct formatter<Harlinn::Common::Core::BasicString<CharT>, CharT>
    {
        formatter<std::basic_string_view<CharT>, CharT> viewFormatter;
        constexpr auto parse( basic_format_parse_context<CharT>& ctx )
        {
            return viewFormatter.parse( ctx );
        }

        template <typename FormatContext>
        auto format( const Harlinn::Common::Core::BasicString<CharT>& v, FormatContext& ctx ) const
        {
            basic_string_view<CharT> view( v.data( ), v.size( ) );
            return viewFormatter.format( view, ctx );
        }
    };
    
    template<typename CharT>
    struct formatter<Harlinn::Common::Core::BasicStringView<CharT>, CharT>
    {
        formatter<std::basic_string_view<CharT>, CharT> viewFormatter;
        constexpr auto parse( basic_format_parse_context<CharT>& ctx )
        {
            return viewFormatter.parse( ctx );
        }

        template <typename FormatContext>
        auto format( const Harlinn::Common::Core::BasicStringView<CharT>& view, FormatContext& ctx ) const
        {
            return viewFormatter.format( view, ctx );
        }
    };

}



#endif
