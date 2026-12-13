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
#include <HCCIOContext.h>

namespace Harlinn::Common::Core::IO
{
    namespace
    {
        thread_local Context* workerContext = nullptr;
        thread_local Context* stoppingContext = nullptr;

        void ReportShutdownException( const std::exception_ptr& error )
        {
            try
            {
                std::rethrow_exception( error );
            }
            catch ( const Core::Exception& exception )
            {
                ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
            catch ( const std::exception& exception )
            {
                ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
            catch ( ... )
            {
                ReportUnknownException( CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
            }
        }
    }

    Context::~Context( )
    {
        if ( workerContext == this || stoppingContext == this )
        {
            std::terminate( );
        }
        try
        {
            Stop( );
        }
        catch ( const Core::Exception& exception )
        {
            ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
        catch ( const std::exception& exception )
        {
            ReportException( exception, CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
        catch ( ... )
        {
            ReportUnknownException( CURRENT_FUNCTION, CURRENT_FILE, __LINE__ );
        }
    }

    void Context::Start( )
    {
        std::vector<std::shared_ptr<ContextHandler>> handlers;
        {
            std::lock_guard guard( criticalSection_ );
            if ( state_ != State::Created )
            {
                throw std::logic_error( "I/O context can only be started once" );
            }
            handlers.assign( handlers_.begin( ), handlers_.end( ) );
            state_ = State::Starting;
        }
        try
        {
            for ( DWORD i = 0; i < numberOfThreads_; i++ )
            {
                threads_.Add( []( Context* context )
                {
                    workerContext = context;
                    try
                    {
                        CurrentThread::SetDescription( L"IO::Context worker thread" );
                    }
                    HCC_CATCH_ALL_AND_REPORT_EXCEPTION
                    context->ProcessRequests( );
                    workerContext = nullptr;
                }, this );
                ++startedThreads_;
            }
            for ( const auto& handler : handlers )
            {
                handler->Start( );
            }
            std::lock_guard guard( criticalSection_ );
            state_ = State::Running;
        }
        catch ( ... )
        {
            {
                std::lock_guard guard( criticalSection_ );
                state_ = State::Running;
            }
            try
            {
                Stop( );
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
            throw;
        }
    }

    void Context::Stop( )
    {
        if ( workerContext == this || stoppingContext == this )
        {
            throw std::logic_error( "I/O context cannot be stopped from its worker or stop callback" );
        }
        std::vector<std::shared_ptr<ContextHandler>> handlers;
        bool waitForStop = false;
        {
            std::lock_guard guard( criticalSection_ );
            if ( state_ == State::Stopped )
            {
                return;
            }
            if ( state_ == State::Starting )
            {
                throw std::logic_error( "I/O context is starting" );
            }
            if ( state_ == State::Stopping )
            {
                waitForStop = true;
            }
            else
            {
                if ( state_ != State::Created )
                {
                    handlers.assign( handlers_.begin( ), handlers_.end( ) );
                }
                state_ = State::Stopping;
            }
        }
        if ( waitForStop )
        {
            event_.Wait( );
            return;
        }
        stoppingContext = this;
        std::exception_ptr handlerError;
        for ( const auto& handler : handlers )
        {
            try
            {
                handler->Stop( );
            }
            catch ( ... )
            {
                if ( !handlerError )
                {
                    handlerError = std::current_exception( );
                }
                else
                {
                    ReportShutdownException( std::current_exception( ) );
                }
            }
        }
        stoppingContext = nullptr;
        std::exception_ptr postError;
        try
        {
            for ( DWORD i = 0; i < startedThreads_; i++ )
            {
                Post( 0, reinterpret_cast<void*>( StopId ), nullptr );
            }
        }
        catch ( ... )
        {
            postError = std::current_exception( );
            Close( );
        }
        threads_.join( );
        {
            std::lock_guard guard( criticalSection_ );
            event_.Signal( );
            state_ = State::Stopped;
        }
        if ( postError )
        {
            if ( handlerError ) ReportShutdownException( handlerError );
            std::rethrow_exception( postError );
        }
        if ( handlerError ) std::rethrow_exception( handlerError );
    }

    void Context::HandleUnprocessedMessage( Message& message )
    {
        
    }

    void Context::ProcessRequests( )
    {
        while ( true )
        {
            try
            {
                Message message{};
                if ( Dequeue( message, INFINITE ) == false )
                {
                    break;
                }
                if ( message.Id( ) == StopId )
                {
                    break;
                }
                else if ( message.Id( ) == AsynchId && message.Overlapped() != nullptr )
                {
                    // overlapped gets deleted by the overlapped->invokeFunction_
                    AsyncOverlappedBase* overlapped = static_cast<AsyncOverlappedBase*>( message.Overlapped() );
                    overlapped->invokeFunction_( overlapped );
                }
                else
                {
                    ContextHandler* contextHandlerPtr = (ContextHandler*)message.Data( );
                    if ( contextHandlerPtr )
                    {
                        auto contextHandler = contextHandlerPtr->shared_from_this( );
                        try
                        {
                            auto rc = contextHandler->Process( message );
                            if ( !rc )
                            {
                                this->HandleUnprocessedMessage( message );
                            }
                        }
                        HCC_CATCH_ALL_AND_REPORT_EXCEPTION
                        contextHandler->ProcessDone( message );
                    }
                    else
                    {
                        this->HandleUnprocessedMessage( message );
                    }
                }
            }
            HCC_CATCH_ALL_AND_REPORT_EXCEPTION
        }
    }

}