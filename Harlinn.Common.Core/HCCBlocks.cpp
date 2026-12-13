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
#include <HCCBlocks.h>
#include <HCCMemory.h>

namespace Harlinn::Common::Core::IO::Blocks
{
    namespace
    {
        FixedSizeMemoryManager<BlockSize, CacheSize> memoryManager;
    }

    Block* Block::Allocate( )
    {
        void* storage = memoryManager.Malloc( );
        if ( !storage )
        {
            throw std::bad_alloc( );
        }
        auto* result = ::new ( storage ) Block;
        result->next_ = nullptr;
        result->previous_ = nullptr;
        return result;
    }

    Block* Block::Allocate( Block* previous )
    {
        auto* result = Allocate( );
        result->previous_ = previous;
        if ( previous )
        {
            previous->next_ = result;
        }
        return result;
    }

    Block* Block::Allocate( Block* next, Block* previous )
    {
        auto* result = Allocate( );
        result->next_ = next;
        result->previous_ = previous;
        if ( next )
        {
            next->previous_ = result;
        }
        if ( previous )
        {
            previous->next_ = result;
        }
        return result;
    }


    void Block::Free( Block* block )
    {
        if ( block )
        {
            block->~Block( );
            memoryManager.Free( block );
        }
    }




}
