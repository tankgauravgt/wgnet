#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace wgnet::agent
{

/**
 * @brief Target interface of the loopback status HTTP API (`/status`, `/peers`).
 */
class LocalApiResponder
{
public:
    virtual ~LocalApiResponder() = default;

    /// @brief Produces the JSON body for a request path.
    /// @param path Request target (for example `/status`).
    /// @return JSON body, or `std::nullopt` when the path is unknown (404).
    virtual std::optional<std::string> respondToRequest (std::string_view path) const = 0;
};

} // namespace wgnet::agent
