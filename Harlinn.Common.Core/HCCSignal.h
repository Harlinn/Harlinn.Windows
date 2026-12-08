#pragma once
#ifndef HCCSIGNAL_H_
#define HCCSIGNAL_H_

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

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

/*
    Common usage examples:

    using Harlinn::Common::Core::Signal;
    using Harlinn::Common::Core::ScopedSignalConnection;

    1. Connect handlers and raise an event:

        Signal<void( int& )> changed;
        changed.connect( []( int& value ) { ++value; } );
        changed.connect( []( int& value ) { value *= 2; } );
        int value = 2;
        changed( value );                       // value is 6

       Handlers run in connection order. Discarding a connection handle does not
       disconnect its handler.

    2. Disconnect a handler explicitly:

        auto connection = changed.connect( []( int& value ) { value = 0; } );
        changed( value );
        connection.disconnect( );
        bool connected = connection.connected( ); // false

    3. Disconnect automatically when leaving a scope:

        {
            ScopedSignalConnection connection(
                changed.connect( []( int& value ) { value += 10; } ) );
            changed( value );
        }                                       // handler is disconnected

    4. Use a signal as an event on an object:

        struct Button
        {
            Signal<void( Button* )> OnClick;
            void Click( ) { OnClick( this ); }
        };
        int clickCount = 0;
        Button button;
        button.OnClick.connect( [&]( Button* sender ) { ++clickCount; } );
        button.Click( );                        // clickCount is 1

    References passed to handlers refer to the original object; value arguments
    are copied for each handler. Objects captured by reference must outlive the
    subscription and any callback already in progress. Disconnecting does not
    wait for callbacks already acquired for invocation.
*/

namespace Harlinn::Common::Core
{
    namespace Internal
    {
        class SignalSlotBase
        {
        public:
            virtual ~SignalSlotBase( ) = default;
            virtual void Disconnect( ) noexcept = 0;
            virtual bool IsConnected( ) const noexcept = 0;
        };
    } 

    /// <summary>
    /// A non-owning handle to a signal subscription.
    /// </summary>
    /// <remarks>
    /// Destroying or overwriting this handle does not disconnect the subscription.
    /// Distinct copies may be used concurrently. A disconnect does not wait for a callback
    /// that has already started or been acquired for invocation.
    /// </remarks>
    class SignalConnection
    {
        std::weak_ptr<Internal::SignalSlotBase> slot_;

        template <typename>
        friend class Signal;
        explicit SignalConnection( const std::shared_ptr<Internal::SignalSlotBase>& slot ) noexcept 
            : slot_( slot )
        {
        }

    public:
        /// <summary>
        /// Creates an empty connection.
        /// </summary>
        SignalConnection( ) noexcept = default;

        /// <summary>
        /// Disconnects this subscription, if it is still connected.
        /// </summary>
        void Disconnect( ) const noexcept
        {
            if ( auto slot = slot_.lock( ) )
            {
                slot->Disconnect( );
            }
        }

        /// <summary>
        /// Reports whether the subscription is still connected.
        /// </summary>
        /// <returns>
        /// True if the signal still owns an active subscription.
        /// </returns>
        [[nodiscard]] bool IsConnected( ) const noexcept
        {
            if ( auto slot = slot_.lock( ) )
            {
                return slot->IsConnected( );
            }
            return false;
        }

        /// <summary>
        /// Disconnects this subscription, using Boost-compatible spelling.
        /// </summary>
        void disconnect( ) const noexcept
        {
            Disconnect( );
        }

        /// <summary>
        /// Reports connection status, using Boost-compatible spelling.
        /// </summary>
        /// <returns>
        /// True if the subscription is connected.
        /// </returns>
        [[nodiscard]] bool connected( ) const noexcept
        {
            return IsConnected( );
        }
    };

    /// <summary>
    /// A move-only connection that disconnects its subscription on destruction.
    /// </summary>
    class ScopedSignalConnection
    {
        SignalConnection connection_;

    public:
        /// <summary>
        /// Creates an empty scoped connection.
        /// </summary>
        ScopedSignalConnection( ) noexcept = default;

        /// <summary>
        /// Assumes responsibility for a subscription.
        /// </summary>
        /// <param name="connection">
        /// The connection to manage.
        /// </param>
        explicit ScopedSignalConnection( SignalConnection connection ) noexcept 
            : connection_( std::move( connection ) )
        {
        }

        ScopedSignalConnection( const ScopedSignalConnection& ) = delete;
        ScopedSignalConnection& operator=( const ScopedSignalConnection& ) = delete;

        /// <summary>
        /// Transfers responsibility from another scoped connection.
        /// </summary>
        /// <param name="other">
        /// The connection to move from.
        /// </param>
        ScopedSignalConnection( ScopedSignalConnection&& other ) noexcept 
            : connection_( std::move( other.connection_ ) )
        {
        }

        /// <summary>
        /// Disconnects the managed subscription.
        /// </summary>
        ~ScopedSignalConnection( )
        {
            connection_.Disconnect( );
        }

        /// <summary>
        /// Disconnects the current subscription and assumes another.
        /// </summary>
        /// <param name="other">
        /// The connection to move from.
        /// </param>
        /// <returns>
        /// This connection.
        /// </returns>
        ScopedSignalConnection& operator=( ScopedSignalConnection&& other ) noexcept
        {
            if ( this != &other )
            {
                connection_.Disconnect( );
                connection_ = std::move( other.connection_ );
            }
            return *this;
        }

        /// <summary>
        /// Disconnects the managed subscription.
        /// </summary>
        void Disconnect( ) const noexcept
        {
            connection_.Disconnect( );
        }

        /// <summary>
        /// Reports whether the subscription is connected.
        /// </summary>
        /// <returns>
        /// True if the subscription is connected.
        /// </returns>
        [[nodiscard]] bool IsConnected( ) const noexcept
        {
            return connection_.IsConnected( );
        }

        /// <summary>
        /// Disconnects the subscription, using Boost-compatible spelling.
        /// </summary>
        void disconnect( ) const noexcept
        {
            Disconnect( );
        }

        /// <summary>
        /// Reports connection status, using Boost-compatible spelling.
        /// </summary>
        /// <returns>True if the subscription is connected.</returns>
        [[nodiscard]] bool connected( ) const noexcept
        {
            return IsConnected( );
        }
    };

    /// <summary>
    /// A multicast event specialized for a void function signature.
    /// </summary>
    /// <typeparam name="Signature">
    /// A function type returning void.
    /// </typeparam>
    template <typename Signature>
    class Signal;

    /// <summary>
    /// A multicast event with ordered, independently disconnectable subscribers.
    /// </summary>
    /// <typeparam name="Args">
    /// The event argument types.
    /// </typeparam>
    /// <remarks>
    /// Connections and emissions may be used concurrently; handlers themselves 
    /// must synchronize their shared state. Emissions take a snapshot, invoke 
    /// without holding a signal lock, and propagate the first exception. New 
    /// connections appear in subsequent snapshots. A callback disconnected before 
    /// it is acquired for invocation is skipped; disconnect does not wait for 
    /// callbacks already acquired. Recursive emissions take a fresh snapshot. 
    /// Value arguments are copied for each subscriber; use references for shared 
    /// or noncopyable event data. Destroying or moving the signal concurrently 
    /// with operations on the signal object requires external synchronization. 
    /// </remarks>
    template <typename... Args>
    class Signal<void( Args... )>
    {
        static_assert( ( !std::is_rvalue_reference_v<Args> && ... ), "Signal arguments cannot be rvalue references" );
        static_assert( ( ( std::is_lvalue_reference_v<Args> || std::is_copy_constructible_v<Args> ) && ... ), "Signal value arguments must be copy constructible" );

        using Function = std::function<void( Args... )>;

        class Slot final : public Internal::SignalSlotBase
        {
            std::atomic<bool> connected_{ true };
            std::atomic<std::shared_ptr<Function>> function_;

        public:
            explicit Slot( Function function ) 
                : function_( std::make_shared<Function>( std::move( function ) ) )
            {
            }

            void Disconnect( ) noexcept override
            {
                connected_.store( false, std::memory_order_release );
                function_.store( nullptr, std::memory_order_release );
            }

            bool IsConnected( ) const noexcept override
            {
                return connected_.load( std::memory_order_acquire );
            }

            void Invoke( std::add_lvalue_reference_t<Args>... args ) const
            {
                if ( IsConnected( ) )
                {
                    auto function = function_.load( std::memory_order_acquire );
                    if ( function )
                    {
                        ( *function )( args... );
                    }
                }
            }
        };

        using Slots = std::vector<std::shared_ptr<Slot>>;
        struct State
        {
            std::mutex mutex;
            std::atomic<std::shared_ptr<const Slots>> slots;
        };

        std::atomic<std::shared_ptr<State>> state_;

        std::shared_ptr<State> GetOrCreateState( )
        {
            auto state = state_.load( std::memory_order_acquire );
            if ( !state )
            {
                auto newState = std::make_shared<State>( );
                if ( state_.compare_exchange_strong( state, newState, std::memory_order_acq_rel ) )
                {
                    state = std::move( newState );
                }
            }
            return state;
        }

    public:
        /// <summary>
        /// Creates an event without subscribers or heap allocations.
        /// </summary>
        Signal( ) noexcept = default;
        Signal( const Signal& ) = delete;
        Signal& operator=( const Signal& ) = delete;

        /// <summary>
        /// Moves an event and its connections.
        /// </summary>
        /// <param name="other">
        /// The event to move from.
        /// </param>
        Signal( Signal&& other ) noexcept 
            : state_( other.state_.exchange( nullptr, std::memory_order_acq_rel ) )
        {
        }

        /// <summary>
        /// Disconnects all subscribers and destroys the event.
        /// </summary>
        ~Signal( )
        {
            DisconnectAll( );
        }

        /// <summary>
        /// Disconnects existing subscribers and moves another event.
        /// </summary>
        /// <param name="other">
        /// The event to move from.
        /// </param>
        /// <returns>
        /// This event.
        /// </returns>
        Signal& operator=( Signal&& other ) noexcept
        {
            if ( this != &other )
            {
                DisconnectAll( );
                state_.store( other.state_.exchange( nullptr, std::memory_order_acq_rel ), std::memory_order_release );
            }
            return *this;
        }

        /// <summary>
        /// Adds a callback to the end of the invocation list.
        /// </summary>
        /// <param name="function">
        /// The callback to invoke. It must not be empty.
        /// </param>
        /// <returns>
        /// A non-owning connection that can disconnect this subscription.
        /// </returns>
        /// <exception cref="std::invalid_argument">
        /// The callback is empty.
        /// </exception>
        SignalConnection Connect( Function function )
        {
            if ( !function )
            {
                throw std::invalid_argument( "Cannot connect an empty signal callback" );
            }
            auto slot = std::make_shared<Slot>( std::move( function ) );
            auto state = GetOrCreateState( );
            std::shared_ptr<const Slots> oldSlots;
            {
                std::lock_guard lock( state->mutex );
                oldSlots = state->slots.load( std::memory_order_acquire );
                auto newSlots = std::make_shared<Slots>( );
                if ( oldSlots )
                {
                    newSlots->reserve( oldSlots->size( ) + 1 );
                    for ( const auto& existing : *oldSlots )
                    {
                        if ( existing->IsConnected( ) )
                        {
                            newSlots->push_back( existing );
                        }
                    }
                }
                newSlots->push_back( slot );
                state->slots.store( std::move( newSlots ), std::memory_order_release );
            }
            return SignalConnection( slot );
        }

        /// <summary>
        /// Adds a callback, using Boost-compatible spelling.
        /// </summary>
        /// <param name="function">
        /// The callback to invoke.
        /// </param>
        /// <returns>
        /// A connection to the subscription.
        /// </returns>
        SignalConnection connect( Function function )
        {
            return Connect( std::move( function ) );
        }

        /// <summary>
        /// Disconnects all callbacks present when this operation takes its snapshot.
        /// </summary>
        void DisconnectAll( ) noexcept
        {
            auto state = state_.load( std::memory_order_acquire );
            if ( state )
            {
                std::shared_ptr<const Slots> oldSlots;
                {
                    std::lock_guard lock( state->mutex );
                    oldSlots = state->slots.exchange( nullptr, std::memory_order_acq_rel );
                }
                if ( oldSlots )
                {
                    for ( const auto& slot : *oldSlots )
                    {
                        slot->Disconnect( );
                    }
                }
            }
        }

        /// <summary>
        /// Disconnects all callbacks, using Boost-compatible spelling.
        /// </summary>
        void disconnect_all_slots( ) noexcept
        {
            DisconnectAll( );
        }

        /// <summary>
        /// Counts currently connected callbacks.
        /// </summary>
        /// <returns>
        /// The number of connected callbacks observed.
        /// </returns>
        [[nodiscard]] std::size_t SlotCount( ) const noexcept
        {
            std::size_t result = 0;
            auto state = state_.load( std::memory_order_acquire );
            auto slots = state ? state->slots.load( std::memory_order_acquire ) : nullptr;
            if ( slots )
            {
                for ( const auto& slot : *slots )
                {
                    result += slot->IsConnected( ) ? 1 : 0;
                }
            }
            return result;
        }

        /// <summary>
        /// Counts callbacks, using Boost-compatible spelling.
        /// </summary>
        /// <returns>
        /// The number of connected callbacks observed.
        /// </returns>
        [[nodiscard]] std::size_t num_slots( ) const noexcept
        {
            return SlotCount( );
        }

        /// <summary>
        /// Reports whether there are no connected callbacks.
        /// </summary>
        /// <returns>True if no connected callback was observed.</returns>
        [[nodiscard]] bool empty( ) const noexcept
        {
            return SlotCount( ) == 0;
        }

        /// <summary>
        /// Invokes subscribers in connection order.
        /// </summary>
        /// <param name="args">
        /// Arguments passed to each subscriber.
        /// </param>
        void operator( )( Args... args ) const
        {
            auto state = state_.load( std::memory_order_acquire );
            auto slots = state ? state->slots.load( std::memory_order_acquire ) : nullptr;
            if ( slots )
            {
                for ( const auto& slot : *slots )
                {
                    slot->Invoke( args... );
                }
            }
        }
    };
} 

#endif
