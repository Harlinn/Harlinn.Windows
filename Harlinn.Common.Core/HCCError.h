#pragma once
#ifndef HARLINN_COMMON_CORE_HCCERROR_H_
#define HARLINN_COMMON_CORE_HCCERROR_H_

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

#include "HCCDef.h"
#include "HCCExport.h"

namespace Harlinn::Common::Core
{
    /// <summary>
    /// Returns the process-wide error category used for HRESULT values.
    /// </summary>
    /// <returns>The HRESULT error category.</returns>
    HCC_EXPORT const std::error_category& HResultErrorCategory( ) noexcept;

    /// <summary>
    /// Returns the process-wide error category used for Winsock values.
    /// </summary>
    /// <returns>The Winsock error category.</returns>
    HCC_EXPORT const std::error_category& WinsockErrorCategory( ) noexcept;

    /// <summary>
    /// Creates an error code that preserves an HRESULT without changing its facility bits.
    /// </summary>
    /// <param name="hresult">The HRESULT value.</param>
    /// <returns>An error code in the HRESULT category.</returns>
    HCC_EXPORT std::error_code MakeHResultErrorCode( HRESULT hresult ) noexcept;

    /// <summary>
    /// Creates an error code for a Win32 error value.
    /// </summary>
    /// <param name="errorId">The Win32 error value.</param>
    /// <returns>An error code using the standard system category.</returns>
    HCC_EXPORT std::error_code MakeWin32ErrorCode( DWORD errorId ) noexcept;

    /// <summary>
    /// Creates an error code for a Winsock error value.
    /// </summary>
    /// <param name="errorId">The Winsock error value.</param>
    /// <returns>An error code in the Winsock category.</returns>
    HCC_EXPORT std::error_code MakeWinsockErrorCode( int errorId ) noexcept;

    /// <summary>
    /// Checks an HRESULT value and throws std::system_error when it indicates failure.
    /// </summary>
    /// <param name="hresult">The HRESULT to check.</param>
    /// <param name="interfacePointer">Optional COM interface that may provide richer error information.</param>
    /// <param name="location">The source location of the check.</param>
    HCC_EXPORT void CheckHRESULT( HRESULT hresult, IUnknown* interfacePointer = nullptr,
        std::source_location location = std::source_location::current( ) );

    /// <summary>
    /// Formats an HRESULT into a readable wide string message.
    /// </summary>
    /// <param name="hresult">The HRESULT value to format.</param>
    /// <returns>
    /// A human-readable message describing the HRESULT. If <paramref name="hresult"/> is 0, returns "No error".
    /// If the system cannot resolve a message for the HRESULT, returns a hex representation.
    /// </returns>
    /// <remarks>
    /// Uses a thread-local buffer to hold the formatted message during construction.
    /// The returned string includes both the textual message (if available) and the hex value of the HRESULT.
    /// </remarks>
    HCC_EXPORT WideString FormatHRESULT( HRESULT hresult );
    /// <summary>
    /// Throws a runtime COM exception for the provided HRESULT.
    /// </summary>
    /// <param name="hresult">The HRESULT value describing the error.</param>
    /// <remarks>
    /// This function preserves the HRESULT value and facility in a <c>std::system_error</c>.
    /// The associated error category formats a human-readable message when Windows provides one.
    /// This function is marked [[noreturn]] and will always throw an exception.
    /// </remarks>
    [[noreturn]] HCC_EXPORT void ThrowHRESULT( HRESULT hresult );


    /// <summary>
    /// Formats a Windows system error code (DWORD) into a wide string using system message tables.
    /// </summary>
    /// <param name="errorId">The system error code to format (GetLastError() style).</param>
    /// <returns>A wide string containing the formatted error message. If no message is found, the returned string may be empty.</returns>
    HCC_EXPORT WideString FormatError( DWORD errorId );
    /// <summary>
    /// Formats a Windows system error code (DWORD) into an ANSI string using system message tables.
    /// </summary>
    /// <param name="errorId">The system error code to format.</param>
    /// <returns>An ANSI string containing the formatted error message.</returns>
    HCC_EXPORT AnsiString FormatErrorA( DWORD errorId );
    /// <summary>
    /// Formats the calling thread's current Win32 error code as a wide string.
    /// </summary>
    /// <returns>The formatted message, or an empty string when no message is available or the error code is zero.</returns>
    HCC_EXPORT WideString FormatLastOSError( );
    /// <summary>
    /// Formats the calling thread's current Win32 error code as an ANSI string.
    /// </summary>
    /// <returns>The formatted message, or an empty string when no message is available or the error code is zero.</returns>
    HCC_EXPORT AnsiString FormatLastOSErrorA( );
    /// <summary>
    /// Throws a typed exception corresponding to the calling thread's last Win32 error.
    /// </summary>
    /// <remarks>
    /// This convenience wrapper retrieves the last error code for the calling thread by calling
    /// <c>GetLastError()</c> and forwards it to <see cref="ThrowOSError"/> which formats the
    /// system message and throws a <see cref="std::system_error"/> when
    /// the error code is non-zero. Use this function immediately after a failing Win32 API
    /// call to convert the thread-local error code into a descriptive exception.
    /// </remarks>
    /// <exception cref="std::system_error">
    /// Thrown when the last Win32 error code is non-zero. The message will contain the system
    /// description for the error code when available, otherwise "Unknown error".
    /// </exception>
    /// <seealso cref="ThrowOSError"/>
    /// <example>
    /// try
    /// {
    ///     // Win32 call that fails:
    ///     // ::SomeWin32Api(...);
    ///     ThrowLastOSError(); // throws if ::GetLastError() != 0
    /// }
    /// catch ( const std::system_error& ex )
    /// {
    ///     // handle error
    /// }
    /// </example>
    HCC_EXPORT void ThrowLastOSError( );
    /// <summary>
    /// Throws a std::system_error corresponding to a Win32 error code.
    /// </summary>
    /// <param name="errorId">
    /// The Win32 error code to translate and throw as an exception.
    /// Typically obtained from ::GetLastError() or other Win32 APIs.
    /// If <c>errorId</c> is zero this function does nothing.
    /// </param>
    /// <exception cref="std::system_error">
    /// Thrown when <paramref name="errorId"/> is non-zero. If a system
    /// message can be obtained using <c>FormatMessageW</c> it will be used as the
    /// exception message; otherwise the literal "Unknown error" is used.
    /// </exception>
    HCC_EXPORT void ThrowOSError( DWORD errorId );
    /// <summary>
    /// Throws a std::system_error indicating that a queried interface is not available.
    /// </summary>
    /// <remarks>Convenience helper that throws a COM-specific exception with a short message.</remarks>
    [[noreturn]] HCC_EXPORT void ThrowNoInterface( );
    /// <summary>
    /// Throws a generic exception indicating a null pointer was encountered.
    /// </summary>
    /// <remarks>Convenience helper used to signal null pointer errors in native code.</remarks>
    [[noreturn]] HCC_EXPORT void ThrowPointerIsNULL( );
    /// <summary>
    /// Throws a std::system_error indicating an invalid handle was encountered.
    /// </summary>
    /// <remarks>Convenience helper used where an invalid or closed handle is detected.</remarks>
    [[noreturn]] HCC_EXPORT void ThrowInvalidHandle( );
    /// <summary>
    /// Throws a std::invalid_argument with no message.
    /// </summary>
    [[noreturn]] HCC_EXPORT void ThrowNullReferenceException( );
    /// <summary>
    /// Throws a std::invalid_argument with a narrow-string message.
    /// </summary>
    /// <param name="message">A null-terminated narrow (UTF-8/ANSI) message describing the error.</param>
    [[noreturn]] HCC_EXPORT void ThrowNullReferenceException( const char* message );
    /// <summary>
    /// Throws a std::invalid_argument with a wide-string message.
    /// </summary>
    /// <param name="message">A null-terminated wide (UTF-16) message describing the error.</param>
    [[noreturn]] HCC_EXPORT void ThrowNullReferenceException( const wchar_t* message );

    /// <summary>
    /// Maps an std::exception to an HRESULT when possible.
    /// </summary>
    /// <param name="exception">The source exception reference.</param>
    /// <returns>
    /// If the exception is derived from the project's Exception type, the stored HRESULT is returned.
    /// Otherwise E_FAIL is returned as a generic failure code.
    /// </returns>
    HCC_EXPORT HRESULT HRESULTFromException( const std::exception& exception );

    /// <summary>
    /// Checks that the supplied pointer is not null and throws a native pointer exception if it is.
    /// </summary>
    /// <typeparam name="T">The type of the object pointed to by <paramref name="ptr"/>.</typeparam>
    /// <param name="ptr">Pointer to validate. If null, <see cref="ThrowPointerIsNULL"/> is called which raises a project-defined exception.</param>
    /// <remarks>
    /// This inline helper simplifies repetitive null-pointer checks in native code paths.
    /// It does not take ownership of the pointer. Use this when you need a concise guard
    /// that enforces non-null pointers and reports errors consistently via the project's
    /// exception mechanism.
    /// </remarks>
    template <typename T>
    inline void CheckPointerNotNull( T* ptr )
    {
        if ( !ptr )
        {
            ThrowPointerIsNULL( );
        }
    }

    /// <summary>
    /// Converts a narrow diagnostic value to the UTF-8 message used by standard exceptions.
    /// </summary>
    /// <param name="message">The diagnostic value.</param>
    /// <returns>The UTF-8 diagnostic text.</returns>
    HCC_EXPORT std::string ExceptionMessage( const char* message );

    /// <summary>
    /// Converts a wide diagnostic value to the UTF-8 message used by standard exceptions.
    /// </summary>
    /// <param name="message">The diagnostic value.</param>
    /// <returns>The UTF-8 diagnostic text.</returns>
    HCC_EXPORT std::string ExceptionMessage( const wchar_t* message );

    /// <summary>
    /// Converts a narrow string to the UTF-8 message used by standard exceptions.
    /// </summary>
    /// <param name="message">The diagnostic value.</param>
    /// <returns>The UTF-8 diagnostic text.</returns>
    HCC_EXPORT std::string ExceptionMessage( const AnsiString& message );

    /// <summary>
    /// Converts a wide string to the UTF-8 message used by standard exceptions.
    /// </summary>
    /// <param name="message">The diagnostic value.</param>
    /// <returns>The UTF-8 diagnostic text.</returns>
    HCC_EXPORT std::string ExceptionMessage( const WideString& message );

    inline std::string ExceptionMessage( const std::string& message )
    {
        return message;
    }

    template<typename FirstT, typename... RestT>
    std::string FirstExceptionMessage( FirstT&& first, RestT&&... )
    {
        return ExceptionMessage( std::forward<FirstT>( first ) );
    }

    inline std::string FirstExceptionMessage( )
    {
        return {};
    }

    template<typename LastT>
    std::string LastExceptionMessage( LastT&& last )
    {
        return ExceptionMessage( std::forward<LastT>( last ) );
    }

    template<typename FirstT, typename... RestT>
    std::string LastExceptionMessage( FirstT&&, RestT&&... rest )
    {
        return LastExceptionMessage( std::forward<RestT>( rest )... );
    }

    inline std::string LastExceptionMessage( )
    {
        return {};
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowInvalidArgument( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::invalid_argument( message.empty( ) ? "invalid argument" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowArgumentNull( ArgsT&&... args )
    {
        auto message = LastExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::invalid_argument( message.empty( ) ? "argument is null" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowOutOfRange( ArgsT&&... args )
    {
        auto message = LastExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::out_of_range( message.empty( ) ? "value is out of range" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowLogicError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::logic_error( message.empty( ) ? "invalid operation" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowRuntimeError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::runtime_error( message.empty( ) ? "runtime failure" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowDomainError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::domain_error( message.empty( ) ? "numeric domain error" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowOverflowError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::overflow_error( message.empty( ) ? "numeric overflow" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowIOError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::ios_base::failure( message.empty( ) ? "I/O failure" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowFileNotFound( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::system_error( MakeWin32ErrorCode( ERROR_FILE_NOT_FOUND ), message.empty( ) ? "file not found" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowSocketError( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::system_error( MakeWinsockErrorCode( WSAGetLastError( ) ), message.empty( ) ? "socket failure" : message );
    }

    template<typename MessageT>
    [[noreturn]] void ThrowSocketError( long long errorId, MessageT&& messageValue )
    {
        auto message = ExceptionMessage( std::forward<MessageT>( messageValue ) );
        throw std::system_error( MakeWinsockErrorCode( static_cast<int>( errorId ) ), message.empty( ) ? "socket failure" : message );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowTimeout( ArgsT&&... args )
    {
        auto message = FirstExceptionMessage( std::forward<ArgsT>( args )... );
        throw std::system_error( std::make_error_code( std::errc::timed_out ), message.empty( ) ? "operation timed out" : message );
    }

    [[noreturn]] inline void ThrowOutOfMemory( )
    {
        throw std::bad_alloc( );
    }

    template<typename... ArgsT>
    [[noreturn]] void ThrowOutOfMemory( ArgsT&&... )
    {
        throw std::bad_alloc( );
    }

    namespace Environment
    {
        /// <summary>
        /// Determines whether the local computer is joined to an Active Directory domain.
        /// </summary>
        /// <remarks>
        /// This function attempts an implicit bind to a domain controller using <c>DsBindW(nullptr, nullptr, &handle)</c>.
        /// A successful bind indicates the machine is domain-joined. The outcome is cached in a function-local
        /// static <c>std::optional&lt;bool&gt;</c> to avoid repeated network operations on subsequent calls.
        /// <para/>
        /// The method intentionally preserves the original behavior: a failed bind results in <c>false</c> and
        /// no exception is thrown. No explicit credentials are supplied; the bind uses the current machine/process context.
        /// </remarks>
        /// <returns>
        /// <c>true</c> if the computer is domain-joined; otherwise <c>false</c>.
        /// </returns>
        HCC_EXPORT bool IsComputerDomainJoined( );
    }

    template<typename T>
    inline constexpr bool False_v = false;

    template<typename T>
    inline constexpr bool True_v = true;

    /// <summary>
    /// Reports a standard exception at a native boundary.
    /// </summary>
    /// <param name="exception">The exception to report.</param>
    /// <param name="function">The boundary function name.</param>
    /// <param name="filename">The boundary source file.</param>
    /// <param name="lineNumber">The boundary source line.</param>
    HCC_EXPORT void ReportException( const std::exception& exception, const wchar_t* function, const wchar_t* filename, int lineNumber ) noexcept;

    /// <summary>
    /// Reports an unknown exception at a native boundary.
    /// </summary>
    /// <param name="function">The boundary function name.</param>
    /// <param name="filename">The boundary source file.</param>
    /// <param name="lineNumber">The boundary source line.</param>
    HCC_EXPORT void ReportUnknownException( const wchar_t* function, const wchar_t* filename, int lineNumber ) noexcept;

    /// <summary>
    /// Reports the currently handled exception without allowing it to cross the boundary.
    /// </summary>
    HCC_EXPORT void ReportCurrentException( ) noexcept;

    /// <summary>
    /// Converts the currently handled exception to an HRESULT without allowing it to cross the boundary.
    /// </summary>
    /// <returns>The HRESULT that best represents the current exception.</returns>
    HCC_EXPORT HRESULT CurrentExceptionToHRESULT( ) noexcept;

    /// <summary>
    /// Carries the exit code used by Thread::Exit while stack unwinding.
    /// </summary>
    /// <remarks>This control-flow exception is intentionally distinct from runtime failures.</remarks>
    class ThreadExitException final : public std::exception
    {
        DWORD exitCode_;
    public:
        /// <summary>
        /// Initializes a thread-exit exception.
        /// </summary>
        /// <param name="exitCode">The requested native thread exit code.</param>
        explicit ThreadExitException( DWORD exitCode ) noexcept
            : exitCode_( exitCode )
        {
        }

        /// <summary>
        /// Returns a stable diagnostic message.
        /// </summary>
        /// <returns>A narrow diagnostic message.</returns>
        const char* what( ) const noexcept override
        {
            return "thread exit requested";
        }

        /// <summary>
        /// Returns the requested native thread exit code.
        /// </summary>
        /// <returns>The native thread exit code.</returns>
        DWORD ExitCode( ) const noexcept
        {
            return exitCode_;
        }
    };


/// <summary>
/// Catches any exceptions thrown by the preceding try block and reports them using the project's
/// centralized exception reporting functions.
/// </summary>
/// <remarks>
/// Behavior:
/// - Rethrows <c>Harlinn::Common::Core::ThreadExitException</c> to preserve thread-exit control flow.
/// - Reports standard exceptions through <c>ReportCurrentException</c> together
///   with the current function, file and line information (via <c>CURRENT_FUNCTION</c>, <c>CURRENT_FILE</c> and <c>__LINE__</c>).
/// - Catches <c>std::exception</c> and forwards it to <c>ReportException</c> with the same location info.
/// - Catches all other exception types and forwards them to <c>ReportUnknownException</c> with location info.
/// Use:
/// - Place this macro immediately after a try block to ensure all exceptions are consistently logged and reported.
/// </remarks>
/// <example>
/// try
/// {
///     // Do work that may throw
/// }
/// HCC_CATCH_ALL_AND_REPORT_EXCEPTION;
/// </example>
/// <seealso cref="HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT">HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT</seealso>
/// <seealso cref="HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN">HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN</seealso>

#define HCC_CATCH_ALL_AND_REPORT_EXCEPTION \
    catch ( const Harlinn::Common::Core::ThreadExitException& ) \
    { \
        throw; \
    } \
    catch ( ... ) \
    { \
        Harlinn::Common::Core::ReportCurrentException( ); \
    }

/// <summary>
/// Catches exceptions from a preceding try block, reports them and returns an HRESULT.
/// </summary>
/// <remarks>
/// - Intended for COM-style functions that return an HRESULT. Place this macro immediately
///   after a try block so all exceptions are converted to an HRESULT and reported.
/// - Behavior:
///   - Catches <c>Harlinn::Common::Core::Exception</c>, reports it with <c>ReportException</c>
///     and returns the HRESULT carried by that exception (<c>exception.GetHRESULT()</c>).
///   - Catches <c>std::exception</c>, reports it and returns <c>E_FAIL</c>.
///   - Catches all other exceptions, reports them via <c>ReportUnknownException</c> and returns <c>E_FAIL</c>.
/// - The macro appends a final <c>return S_OK</c> after the catch handlers so it can be used
///   at the end of functions that return <c>HRESULT</c>.
/// - Location information passed to the reporting functions uses <c>CURRENT_FUNCTION</c>, <c>CURRENT_FILE</c> and <c>__LINE__</c>.
/// </remarks>
/// <example>
/// try
/// {
///     // COM operation that may throw
/// }
/// HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( );
/// </example>
#define HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT( ) \
    catch ( ... ) \
    { \
        return Harlinn::Common::Core::CurrentExceptionToHRESULT( ); \
    } \
    return S_OK


// <summary>
/// Catches exceptions from a preceding try block, reports them using the project's centralized
/// exception reporting functions and then returns from the current function.
/// </summary>
/// <remarks>
/// Intended for use at the end of functions that return no value (for example, <c>void</c> functions)
/// or in places where a plain <c>return</c> is the desired control-flow to exit the function after
/// reporting. Place this macro immediately after a corresponding <c>try</c> block so all exceptions
/// are consistently logged and reported.
/// <para/>
/// Behavior:
/// - Catches <c>Harlinn::Common::Core::Exception</c> and forwards it to <c>ReportException</c>
///   together with location information provided by <c>CURRENT_FUNCTION</c>, <c>CURRENT_FILE</c> and <c>__LINE__</c>.
/// - Catches <c>std::exception</c> and forwards it to <c>ReportException</c> with the same location info.
/// - Catches all other exception types and forwards them to <c>ReportUnknownException</c> with location info.
/// After handling, the macro executes a bare <c>return</c> to exit the enclosing function.
/// </remarks>
/// <example>
/// try
/// {
///     // Do work that may throw
/// }
/// HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN();
/// </example>
/// <seealso cref="HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN_HRESULT">
/// Use the _RETURN_HRESULT variant for COM methods that return an HRESULT.
/// </seealso>
#define HCC_COM_CATCH_ALL_REPORT_EXCEPTION_AND_RETURN( ) \
    catch ( ... ) \
    { \
        Harlinn::Common::Core::ReportCurrentException( ); \
    } \
    return

}

#endif
