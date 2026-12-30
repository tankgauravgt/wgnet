#pragma once

#include <optional>
#include <string>

#include "wgnet/core/Uuid.hpp"

namespace wgnet::agent
{

/**
 * @brief Memento holding the persistent identity and session of an enrolled node.
 */
struct AgentState
{
    std::optional<Uuid> nodeId; ///< Assigned node identifier.
    std::string token;          ///< Long-lived node bearer token.
    std::string privateKey;     ///< WireGuard private key (base64).
    std::string publicKey;      ///< WireGuard public key (base64).
    std::string overlayIp;      ///< Assigned overlay IPv4 address.
    std::string server;         ///< Control-plane server URL used at enrollment.
};

/**
 * @brief Caretaker that persists and restores `AgentState` as `state.json` with 0600 permissions.
 */
class StateStore
{
public:
    /// @brief Creates a store rooted at a state directory.
    /// @param directory Directory containing `state.json`.
    explicit StateStore (std::string directory);

    /// @brief Loads the state memento; returns a default state when the file is missing/corrupt.
    /// @return The restored state.
    AgentState load() const;

    /// @brief Writes the state memento to disk.
    /// @param state State to persist.
    /// @throws std::runtime_error When the directory or file cannot be written.
    void save (const AgentState& state) const;

private:
    std::string directory; ///< State directory path.
};

} // namespace wgnet::agent
