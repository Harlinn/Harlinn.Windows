#pragma once
#ifndef __HCCIOBUFFERPOOL_H__
#define __HCCIOBUFFERPOOL_H__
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
#include <HCCBinary.h>
#include <HCCSync.h>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <vector>

namespace Harlinn::Common::Core::IO
{
    /// <summary>
    /// Counters describing how a BufferPool has been used.
    /// </summary>
    struct BufferPoolStatistics
    {
        /// <summary>
        /// Number of buffers that were allocated because the pool was empty.
        /// </summary>
        UInt64 Allocated = 0;
        
        /// <summary>
        /// Number of acquisitions satisfied by a previously released buffer.
        /// </summary>
        UInt64 Reused = 0;
        
        /// <summary>
        /// Number of released buffers that were retained for reuse.
        /// </summary>
        UInt64 Retained = 0;
        
        /// <summary>
        /// Number of released buffers that were freed because they could not be retained.
        /// </summary>
        UInt64 Discarded = 0;
        
        /// <summary>
        /// Number of buffers currently held by the pool.
        /// </summary>
        size_t Available = 0;
    };

    /// <summary>
    /// A thread-safe pool of fixed-size Binary buffers for I/O.
    /// </summary>
    /// <remarks>
    /// The pool recycles the storage of Binary objects, so that a steady stream of
    /// I/O operations does not allocate and free a block for every operation.
    /// BufferPool is a cheap, copyable handle to shared state: copies refer to the same
    /// pool, and a PooledBuffer keeps that state alive, so a buffer may outlive the
    /// BufferPool object it was acquired from.
    /// <para>
    /// The contents of an acquired buffer are unspecified. A reused buffer holds whatever
    /// its previous user left in it, so do not assume it is zeroed, and do not hand
    /// bytes beyond the transferred count to another party.
    /// </para>
    /// </remarks>
    class BufferPool
    {
    public:
        /// <summary>
        /// The default size, in bytes, of each pooled buffer.
        /// </summary>
        static constexpr size_t DefaultBufferSize = 16 * 1024;
        /// <summary>
        /// The default maximum number of idle buffers kept by the pool.
        /// </summary>
        static constexpr size_t DefaultMaxRetainedBuffers = 256;
    private:
        struct State
        {
            /// <summary>
            /// A critical section to protect access to the buffers_ vector.
            /// </summary>
            mutable CriticalSection criticalSection_{ 4000 };
            std::vector<Binary> buffers_;
            const size_t bufferSize_;
            const size_t maxRetainedBuffers_;
            std::atomic<UInt64> allocated_{ 0 };
            std::atomic<UInt64> reused_{ 0 };
            std::atomic<UInt64> retained_{ 0 };
            std::atomic<UInt64> discarded_{ 0 };

            /// <summary>
            /// Initializes a new instance of the State structure.
            /// </summary>
            State( size_t bufferSize, size_t maxRetainedBuffers )
                : bufferSize_( bufferSize ), maxRetainedBuffers_( maxRetainedBuffers )
            {
                // Reserving up front means Release never allocates, and so never throws.
                buffers_.reserve( maxRetainedBuffers );
            }

            Binary Acquire( )
            {
                Binary result;
                {
                    std::lock_guard guard( criticalSection_ );
                    if ( !buffers_.empty( ) )
                    {
                        result = std::move( buffers_.back( ) );
                        buffers_.pop_back( );
                    }
                }
                if ( result.capacity( ) >= bufferSize_ )
                {
                    reused_.fetch_add( 1, std::memory_order_relaxed );
                    // In place: retained buffers are unique and large enough.
                    result.SetLength( bufferSize_ );
                    return result;
                }
                allocated_.fetch_add( 1, std::memory_order_relaxed );
                return Binary( bufferSize_ );
            }

            void Release( Binary&& buffer ) noexcept
            {
                Binary released( std::move( buffer ) );
                if ( released.IsUnique( ) && released.capacity( ) >= bufferSize_ )
                {
                    std::lock_guard guard( criticalSection_ );
                    if ( buffers_.size( ) < maxRetainedBuffers_ )
                    {
                        buffers_.emplace_back( std::move( released ) );
                        retained_.fetch_add( 1, std::memory_order_relaxed );
                        return;
                    }
                }
                discarded_.fetch_add( 1, std::memory_order_relaxed );
            }
        };

        std::shared_ptr<State> state_;
        friend class PooledBuffer;
    public:
        /// <summary>
        /// Creates a pool of buffers of the specified size.
        /// </summary>
        /// <param name="bufferSize">
        /// The size in bytes of each buffer. Must be greater than zero.
        /// </param>
        /// <param name="maxRetainedBuffers">
        /// The maximum number of idle buffers the pool keeps for reuse.
        /// </param>
        /// <exception cref="std::invalid_argument">
        /// bufferSize is zero.
        /// </exception>
        explicit BufferPool( size_t bufferSize = DefaultBufferSize, size_t maxRetainedBuffers = DefaultMaxRetainedBuffers )
        {
            if ( bufferSize == 0 )
            {
                throw std::invalid_argument( "Buffer size must be greater than zero" );
            }
            state_ = std::make_shared<State>( bufferSize, maxRetainedBuffers );
        }

        /// <summary>
        /// Gets the size of the buffers handed out by this pool.
        /// </summary>
        /// <returns>
        /// The buffer size in bytes.
        /// </returns>
        [[nodiscard]] size_t BufferSize( ) const noexcept
        {
            return state_->bufferSize_;
        }

        /// <summary>
        /// Gets the maximum number of idle buffers the pool keeps.
        /// </summary>
        /// <returns>
        /// The retention limit.
        /// </returns>
        [[nodiscard]] size_t MaxRetainedBuffers( ) const noexcept
        {
            return state_->maxRetainedBuffers_;
        }

        /// <summary>
        /// Takes a buffer from the pool, allocating one if the pool is empty.
        /// </summary>
        /// <returns>
        /// A uniquely owned Binary whose size is BufferSize(). Its contents are unspecified.
        /// </returns>
        /// <remarks>
        /// Return the buffer with Release to make its storage available for reuse.
        /// </remarks>
        [[nodiscard]] Binary AcquireBinary( ) const
        {
            return state_->Acquire( );
        }

        /// <summary>
        /// Returns a buffer to the pool.
        /// </summary>
        /// <param name="buffer">The buffer to return. It is left empty.</param>
        /// <remarks>
        /// The buffer is retained only when it is uniquely owned, is at least BufferSize() bytes,
        /// and the pool is below its retention limit. Otherwise its storage is freed.
        /// </remarks>
        void Release( Binary&& buffer ) const noexcept
        {
            state_->Release( std::move( buffer ) );
        }

        /// <summary>
        /// Takes a buffer from the pool, wrapped so that it returns itself when destroyed.
        /// </summary>
        /// <returns>
        /// A PooledBuffer whose size is BufferSize().
        /// </returns>
        [[nodiscard]] class PooledBuffer Acquire( ) const;

        /// <summary>
        /// Retrieves usage counters for the pool.
        /// </summary>
        /// <returns>
        /// A snapshot of the counters. Values read concurrently with 
        /// pool use are approximate.
        /// </returns>
        [[nodiscard]] BufferPoolStatistics Statistics( ) const
        {
            BufferPoolStatistics result;
            result.Allocated = state_->allocated_.load( std::memory_order_relaxed );
            result.Reused = state_->reused_.load( std::memory_order_relaxed );
            result.Retained = state_->retained_.load( std::memory_order_relaxed );
            result.Discarded = state_->discarded_.load( std::memory_order_relaxed );
            std::lock_guard guard( state_->criticalSection_ );
            result.Available = state_->buffers_.size( );
            return result;
        }
    };

    /// <summary>
    /// A buffer borrowed from a BufferPool that returns 
    /// itself to the pool when destroyed.
    /// </summary>
    /// <remarks>
    /// PooledBuffer is move-only. It is not synchronized: 
    /// use one from a single thread at a time, which is 
    /// the natural pattern for a buffer owned by one I/O 
    /// operation or coroutine.
    /// </remarks>
    class PooledBuffer
    {
        std::shared_ptr<BufferPool::State> pool_;
        Binary buffer_;
    public:
        /// <summary>
        /// Creates an empty buffer that is not associated with a pool.
        /// </summary>
        PooledBuffer( ) noexcept = default;

        /// <summary>
        /// Takes a buffer from the specified pool.
        /// </summary>
        /// <param name="pool">
        /// The pool to take the buffer from.
        /// </param>
        explicit PooledBuffer( const BufferPool& pool )
            : pool_( pool.state_ ), buffer_( pool.state_->Acquire( ) )
        {
        }

        PooledBuffer( const PooledBuffer& other ) = delete;
        PooledBuffer& operator = ( const PooledBuffer& other ) = delete;

        /// <summary>
        /// Takes ownership of another buffer, leaving it empty.
        /// </summary>
        /// <param name="other">The buffer to move from.</param>
        PooledBuffer( PooledBuffer&& other ) noexcept
            : pool_( std::move( other.pool_ ) ), buffer_( std::move( other.buffer_ ) )
        {
        }

        /// <summary>
        /// Returns the current buffer to its pool and takes ownership of another.
        /// </summary>
        /// <param name="other">
        /// The buffer to move from.
        /// </param>
        /// <returns>
        /// This buffer.
        /// </returns>
        PooledBuffer& operator = ( PooledBuffer&& other ) noexcept
        {
            if ( this != &other )
            {
                Reset( );
                pool_ = std::move( other.pool_ );
                buffer_ = std::move( other.buffer_ );
            }
            return *this;
        }

        /// <summary>
        /// Returns the buffer to its pool.
        /// </summary>
        ~PooledBuffer( )
        {
            Reset( );
        }

        /// <summary>
        /// Returns the buffer to its pool, leaving this object empty.
        /// </summary>
        void Reset( ) noexcept
        {
            if ( pool_ )
            {
                pool_->Release( std::move( buffer_ ) );
                pool_.reset( );
            }
            buffer_ = Binary( );
        }

        /// <summary>
        /// Removes the buffer from pool management.
        /// </summary>
        /// <returns>
        /// The underlying Binary, which will no longer 
        /// be returned to the pool.
        /// </returns>
        [[nodiscard]] Binary Detach( ) noexcept
        {
            pool_.reset( );
            return std::move( buffer_ );
        }

        /// <summary>
        /// Gets a writable pointer to the buffer.
        /// </summary>
        /// <returns>
        /// The first byte, or nullptr when the buffer is empty.
        /// </returns>
        [[nodiscard]] Byte* data( )
        {
            return buffer_.data( );
        }

        /// <summary>
        /// Gets a read-only pointer to the buffer.
        /// </summary>
        /// <returns>
        /// The first byte, or nullptr when the buffer is empty.
        /// </returns>
        [[nodiscard]] const Byte* data( ) const noexcept
        {
            return buffer_.data( );
        }

        /// <summary>
        /// Gets the number of bytes in the buffer.
        /// </summary>
        /// <returns>
        /// The buffer size in bytes.
        /// </returns>
        [[nodiscard]] size_t size( ) const noexcept
        {
            return buffer_.size( );
        }

        /// <summary>
        /// Indicates whether this object holds a buffer.
        /// </summary>
        /// <returns>
        /// True when the buffer is not empty.
        /// </returns>
        explicit operator bool( ) const noexcept
        {
            return buffer_.size( ) != 0;
        }

        /// <summary>
        /// Gets the underlying Binary.
        /// </summary>
        /// <returns>
        /// A reference to the Binary that owns the storage.
        /// </returns>
        [[nodiscard]] const Binary& ToBinary( ) const noexcept
        {
            return buffer_;
        }
    };

    inline PooledBuffer BufferPool::Acquire( ) const
    {
        return PooledBuffer( *this );
    }
}

#endif
