#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <boost/json/object.hpp>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::relay
{

/**
 * @brief Claims carried by the short-lived relay JWT issued by the control plane.
 */
struct Claims
{
    std::string issuer;      ///< Token issuer (`wgnet`).
    std::string subject;     ///< Node identifier as text.
    std::string kind;        ///< Token kind (must be `relay`).
    std::string tenantIdText; ///< Tenant identifier as text.
    std::string relayIdText;  ///< Relay identifier as text.
    std::int64_t expiresAt = 0; ///< Expiry as Unix epoch seconds.

    /// @brief Extracts claims from a decoded JWT payload object.
    /// @param document Decoded JSON payload.
    /// @return The parsed claims, or `std::nullopt` when fields have unexpected types.
    static std::optional<Claims> fromJson (const boost::json::object& document);

    /// @brief Parses the subject as the node UUID.
    /// @return The node identifier, or `std::nullopt` when malformed.
    std::optional<Uuid> nodeId() const noexcept;

    /// @brief Parses `tenant_id` as a UUID.
    /// @return The tenant identifier, or `std::nullopt` when malformed.
    std::optional<Uuid> tenantId() const noexcept;

    /// @brief Parses `relay_id` as a UUID.
    /// @return The relay identifier, or `std::nullopt` when malformed.
    std::optional<Uuid> relayId() const noexcept;
};

} // namespace wgnet::relay
