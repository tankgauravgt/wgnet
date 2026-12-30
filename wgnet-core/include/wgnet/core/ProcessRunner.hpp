#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace wgnet
{

/**
 * @brief Result of running an external command, including captured output streams.
 */
struct CommandResult
{
    int exitCode = -1;      ///< Process exit status (128 + signal when terminated by a signal).
    std::string output;     ///< Captured standard output.
    std::string error;      ///< Captured standard error.

    /// @brief Tests whether the command exited with status 0.
    /// @return `true` when the exit code is zero.
    bool succeeded() const noexcept;

    /// @brief Returns a diagnostic text preferring stderr over stdout.
    /// @return The error text, or stdout when stderr is empty.
    std::string failureText() const;
};

/**
 * @brief Runs external programs (ip, wg, nft) with optional stdin data and captured output.
 */
class ProcessRunner
{
public:
    /// @brief Executes a program and waits for completion.
    /// @param arguments Command and arguments (`arguments.front()` is the executable).
    /// @param standardInput Optional bytes written to the child's stdin.
    /// @return The captured result; exit code -1 signals spawn or timeout failures.
    CommandResult run (const std::vector<std::string>& arguments, std::string_view standardInput = { }) const;
};

} // namespace wgnet
