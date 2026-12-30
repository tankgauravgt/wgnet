#include "wgnet/core/ProcessRunner.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>

#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>

namespace wgnet
{

namespace
{
    /// @brief Switches a file descriptor to non-blocking mode.
    /// @param descriptor Descriptor to modify.
    void setNonBlocking (int descriptor) noexcept
    {
        const auto flags = ::fcntl (descriptor, F_GETFL, 0);

        if (flags >= 0)
            ::fcntl (descriptor, F_SETFL, flags | O_NONBLOCK);
    }

    /// @brief Creates a pipe with close-on-exec set on both ends.
    /// @param descriptors Receives the read and write descriptors.
    /// @return `true` on success.
    bool createPipe (std::array<int, 2>& descriptors) noexcept
    {
#if defined(__linux__)
        return ::pipe2 (descriptors.data(), O_CLOEXEC) == 0;
#else
        if (::pipe (descriptors.data()) != 0)
            return false;

        for (const int descriptor : descriptors)
        {
            const auto flags = ::fcntl (descriptor, F_GETFD, 0);

            if (flags < 0 || ::fcntl (descriptor, F_SETFD, flags | FD_CLOEXEC) != 0)
            {
                ::close (descriptors[0]);
                ::close (descriptors[1]);
                return false;
            }
        }

        return true;
#endif
    }
} // namespace

bool CommandResult::succeeded() const noexcept
{
    return exitCode == 0;
}

std::string CommandResult::failureText() const
{
    return error.empty() ? output : error;
}

CommandResult ProcessRunner::run (const std::vector<std::string>& arguments, std::string_view standardInput) const
{
    CommandResult result;

    if (arguments.empty())
        return result;

    std::vector<char*> argv;
    argv.reserve (arguments.size() + 1);

    for (const auto& argument : arguments)
        argv.push_back (const_cast<char*> (argument.c_str()));

    argv.push_back (nullptr);

    std::array<int, 2> stdinPipe { -1, -1 };
    std::array<int, 2> stdoutPipe { -1, -1 };
    std::array<int, 2> stderrPipe { -1, -1 };

    if (! createPipe (stdinPipe))
        return result;

    if (! createPipe (stdoutPipe))
    {
        ::close (stdinPipe[0]);
        ::close (stdinPipe[1]);
        return result;
    }

    if (! createPipe (stderrPipe))
    {
        ::close (stdinPipe[0]);
        ::close (stdinPipe[1]);
        ::close (stdoutPipe[0]);
        ::close (stdoutPipe[1]);
        return result;
    }

    const auto child = ::fork();

    if (child == 0)
    {
        ::dup2 (stdinPipe[0], STDIN_FILENO);
        ::dup2 (stdoutPipe[1], STDOUT_FILENO);
        ::dup2 (stderrPipe[1], STDERR_FILENO);

        for (const auto descriptor : { stdinPipe[0], stdinPipe[1], stdoutPipe[0], stdoutPipe[1], stderrPipe[0], stderrPipe[1] })
        {
            if (descriptor >= 0)
                ::close (descriptor);
        }

        ::execvp (argv[0], argv.data());
        ::_exit (127);
    }

    ::close (stdinPipe[0]);
    ::close (stdoutPipe[1]);
    ::close (stderrPipe[1]);

    if (child < 0)
    {
        ::close (stdinPipe[1]);
        ::close (stdoutPipe[0]);
        ::close (stderrPipe[0]);
        return result;
    }

    setNonBlocking (stdinPipe[1]);
    setNonBlocking (stdoutPipe[0]);
    setNonBlocking (stderrPipe[0]);

    std::size_t inputOffset = 0;
    bool inputOpen = ! standardInput.empty();
    bool outputOpen = true;
    bool errorOpen = true;

    if (! inputOpen)
        ::close (stdinPipe[1]);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds (15);
    std::array<std::uint8_t, 4096> buffer { };

    const auto drain = [&buffer] (int descriptor, std::string& target, bool& open) {
        for (;;)
        {
            const auto received = ::read (descriptor, buffer.data(), buffer.size());

            if (received > 0)
            {
                target.append (reinterpret_cast<const char*> (buffer.data()), static_cast<std::size_t> (received));
                continue;
            }

            if (received == 0)
            {
                ::close (descriptor);
                open = false;
            }
            else if (errno == EINTR)
            {
                continue;
            }
            else if (errno != EAGAIN && errno != EWOULDBLOCK)
            {
                ::close (descriptor);
                open = false;
            }

            break;
        }
    };

    while ((inputOpen || outputOpen || errorOpen) && std::chrono::steady_clock::now() <= deadline)
    {
        std::array<pollfd, 3> descriptors { };
        int count = 0;
        int inputIndex = -1;
        int outputIndex = -1;
        int errorIndex = -1;

        if (inputOpen)
        {
            inputIndex = count;
            descriptors[static_cast<std::size_t> (count++)] = pollfd { stdinPipe[1], POLLOUT, 0 };
        }

        if (outputOpen)
        {
            outputIndex = count;
            descriptors[static_cast<std::size_t> (count++)] = pollfd { stdoutPipe[0], POLLIN, 0 };
        }

        if (errorOpen)
        {
            errorIndex = count;
            descriptors[static_cast<std::size_t> (count++)] = pollfd { stderrPipe[0], POLLIN, 0 };
        }

        const auto ready = ::poll (descriptors.data(), static_cast<nfds_t> (count), 200);

        if (ready < 0)
        {
            if (errno == EINTR)
                continue;

            break;
        }

        if (inputIndex >= 0 && (descriptors[static_cast<std::size_t> (inputIndex)].revents & (POLLOUT | POLLERR | POLLHUP)) != 0)
        {
            const auto written = ::write (stdinPipe[1], standardInput.data() + inputOffset, standardInput.size() - inputOffset);

            if (written > 0)
            {
                inputOffset += static_cast<std::size_t> (written);

                if (inputOffset >= standardInput.size())
                {
                    ::close (stdinPipe[1]);
                    inputOpen = false;
                }
            }
            else if (written < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
            {
                ::close (stdinPipe[1]);
                inputOpen = false;
            }
        }

        if (outputIndex >= 0 && (descriptors[static_cast<std::size_t> (outputIndex)].revents & (POLLIN | POLLHUP | POLLERR)) != 0)
            drain (stdoutPipe[0], result.output, outputOpen);

        if (errorIndex >= 0 && (descriptors[static_cast<std::size_t> (errorIndex)].revents & (POLLIN | POLLHUP | POLLERR)) != 0)
            drain (stderrPipe[0], result.error, errorOpen);
    }

    if (inputOpen)
        ::close (stdinPipe[1]);

    if (outputOpen)
        ::close (stdoutPipe[0]);

    if (errorOpen)
        ::close (stderrPipe[0]);

    int status = 0;

    if (::waitpid (child, &status, 0) > 0)
    {
        if (WIFEXITED (status))
            result.exitCode = WEXITSTATUS (status);
        else if (WIFSIGNALED (status))
            result.exitCode = 128 + WTERMSIG (status);
    }

    return result;
}

} // namespace wgnet
