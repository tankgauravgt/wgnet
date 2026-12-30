#pragma once

#include <string_view>

namespace wgnet
{

/**
 * @brief Severity levels written by the JSON-lines logger.
 */
enum class LogLevel
{
    debug, ///< Verbose diagnostic events.
    info,  ///< Normal operational events.
    warn,  ///< Recoverable problems.
    error  ///< Failures that affect functionality.
};

/**
 * @brief Minimal thread-safe JSON-lines logger.
 *
 * Every record is a JSON object containing `timestamp`, `level`, `fields.message`
 * and `target`, matching the format expected by the local tooling and the relay.
 */
class Logger
{
public:
    /// @brief Logs a debug record.
    /// @param target Logical component emitting the record.
    /// @param message Human-readable message.
    static void debug (std::string_view target, std::string_view message);

    /// @brief Logs an informational record.
    /// @param target Logical component emitting the record.
    /// @param message Human-readable message.
    static void info (std::string_view target, std::string_view message);

    /// @brief Logs a warning record.
    /// @param target Logical component emitting the record.
    /// @param message Human-readable message.
    static void warn (std::string_view target, std::string_view message);

    /// @brief Logs an error record.
    /// @param target Logical component emitting the record.
    /// @param message Human-readable message.
    static void error (std::string_view target, std::string_view message);

private:
    /// @brief Serialises and writes one record under the global log mutex.
    /// @param level Severity of the record.
    /// @param target Logical component emitting the record.
    /// @param message Human-readable message.
    static void write (LogLevel level, std::string_view target, std::string_view message);
};

} // namespace wgnet
