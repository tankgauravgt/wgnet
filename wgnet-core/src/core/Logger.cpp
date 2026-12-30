#include "wgnet/core/Logger.hpp"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <mutex>
#include <string>

#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

namespace wgnet
{

namespace
{
    /// @brief Returns the stream mutex protecting interleaved log writes.
    /// @return Reference to the process-wide log mutex.
    std::mutex& logMutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    /// @brief Formats the current UTC time as an ISO-8601 timestamp with milliseconds.
    /// @return The formatted timestamp ending in `Z`.
    std::string currentTimestamp()
    {
        const auto now = std::chrono::system_clock::now();
        const auto seconds = std::chrono::time_point_cast<std::chrono::seconds> (now);
        const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds> (now - seconds).count();
        const auto time = std::chrono::system_clock::to_time_t (now);
        std::tm utc { };
        ::gmtime_r (&time, &utc);
        char buffer[64] { };
        std::snprintf (buffer, sizeof (buffer), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                       utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec,
                       static_cast<int> (milliseconds));
        return buffer;
    }

    /// @brief Maps a severity to its textual JSON name.
    /// @param level The severity level.
    /// @return Upper-case level name.
    std::string_view levelName (LogLevel level)
    {
        switch (level)
        {
            case LogLevel::debug: return "DEBUG";
            case LogLevel::info: return "INFO";
            case LogLevel::warn: return "WARN";
            case LogLevel::error: return "ERROR";
        }

        return "INFO";
    }
} // namespace

void Logger::debug (std::string_view target, std::string_view message)
{
    write (LogLevel::debug, target, message);
}

void Logger::info (std::string_view target, std::string_view message)
{
    write (LogLevel::info, target, message);
}

void Logger::warn (std::string_view target, std::string_view message)
{
    write (LogLevel::warn, target, message);
}

void Logger::error (std::string_view target, std::string_view message)
{
    write (LogLevel::error, target, message);
}

void Logger::write (LogLevel level, std::string_view target, std::string_view message)
{
    boost::json::object record;
    record["timestamp"] = currentTimestamp();
    record["level"] = levelName (level);
    record["fields"] = boost::json::object { { "message", std::string (message) } };
    record["target"] = std::string (target);
    const auto line = boost::json::serialize (record);
    const std::lock_guard<std::mutex> lock (logMutex());
    std::cout << line << std::endl;
}

} // namespace wgnet
