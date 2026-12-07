#include "pch.h"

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


// pbrt is Copyright(c) 1998-2020 Matt Pharr, Wenzel Jakob, and Greg Humphreys.
// The pbrt source code is licensed under the Apache License, Version 2.0.
// SPDX: Apache-2.0

#include <pbrto/util/NewPStd.h>

#include <pbrto/util/NewCheck.h>
#include <pbrto/util/NewMemory.h>

namespace pstdo
{

    namespace pmr
    {

        memory_resource::~memory_resource( ) {}

        class NewDeleteResource : public memory_resource
        {
            void* do_allocate( size_t size, size_t alignment )
            {
#if defined(PBRT_HAVE__ALIGNED_MALLOC)
                return _aligned_malloc( size, alignment );
#elif defined(PBRT_HAVE_POSIX_MEMALIGN)
                void* ptr;
                if ( alignment < sizeof( void* ) )
                    return malloc( size );
                if ( posix_memalign( &ptr, alignment, size ) != 0 )
                    ptr = nullptr;
                return ptr;
#else
                return memalign( alignment, size );
#endif
            }

            void do_deallocate( void* ptr, size_t bytes, size_t alignment )
            {
                if ( !ptr )
                    return;
#if defined(PBRT_HAVE__ALIGNED_MALLOC)
                _aligned_free( ptr );
#else
                free( ptr );
#endif
            }

            bool do_is_equal( const memory_resource& other ) const noexcept
            {
                return this == &other;
            }
        };

        static NewDeleteResource* ndr;

        PBRTO_EXPORT
            memory_resource* new_delete_resource( ) noexcept
        {
            if ( !ndr )
                ndr = new NewDeleteResource;
            return ndr;
        }

        static memory_resource* defaultMemoryResource = new_delete_resource( );

        PBRTO_EXPORT
            memory_resource* set_default_resource( memory_resource* r ) noexcept
        {
            memory_resource* orig = defaultMemoryResource;
            defaultMemoryResource = r;
            return orig;
        }

        PBRTO_EXPORT
            memory_resource* get_default_resource( ) noexcept
        {
            return defaultMemoryResource;
        }

        void* monotonic_buffer_resource::do_allocate( size_t bytes, size_t align )
        {
#ifndef NDEBUG
            // Ensures that the monotonic_buffer_resource is used in the same
            // thread that originally created it. This is an attempt to catch race
            // conditions, since the class is, by design, not thread safe. Note
            // that this CHECK effectively assumes that these are being allocated
            // via something like ThreadLocal; there are perfectly reasonably ways
            // of allocating these in one thread and using them in another thread,
            // so this is tied to pbrt's current usage of them...
            //
            // (... and commented out since InternCache uses a single
            // monotonic_buffer_resource across multiple threads but protects its
            // use with a mutex.)
            //
            //CHECK(constructTID == std::this_thread::get_id());
#endif

            if ( bytes > block_size )
                // We've got a big allocation; let the current block be so that
                // smaller allocations have a chance at using up more of it.
                return upstream->allocate( bytes, align );

            // The block header does not necessarily leave the payload aligned.
            void* ptr = current ? static_cast<char*>( current->ptr ) + current_pos : nullptr;
            size_t space = current ? current->size - current_pos : 0;
            if ( !current || !std::align( align, bytes, ptr, space ) )
            {
                constexpr size_t maxSize = std::numeric_limits<size_t>::max( );
                if ( block_size > maxSize - sizeof( block ) ||
                     align - 1 > maxSize - sizeof( block ) - block_size )
                    throw std::bad_alloc( );
                current = allocate_block( block_size + align - 1 );
                current_pos = 0;
                ptr = current->ptr;
                space = current->size;
                ptr = std::align( align, bytes, ptr, space );
                NCHECK( ptr != nullptr );
            }

            current_pos = static_cast<char*>( ptr ) - static_cast<char*>( current->ptr ) + bytes;
            return ptr;
        }

    }  // namespace pmr

}