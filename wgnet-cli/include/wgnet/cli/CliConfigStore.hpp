#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace wgnet::cli
{

/**
 * @brief Persisted CLI session: server URL, bearer token and selected network.
 */
struct CliConfig
{
    std::optional<std::string> server;    ///< Control-plane base URL.
    std::optional<std::string> token;     ///< User bearer token.
    std::optional<std::string> networkId; ///< Currently selected tenant identifier.
};

/**
 * @brief Persists `CliConfig` as `~/.wgnet/config.yaml` (flat key/value, 0600).
 */
class CliConfigStore
{
public:
    /// @brief Returns the default config path (`$HOME/.wgnet/config.yaml`).
    /// @return The config file path.
    static std::filesystem::path defaultPath();

    /// @brief Creates a store for an explicit path.
    /// @param path Config file path.
    explicit CliConfigStore (std::filesystem::path path);

    /// @brief Loads the session; returns an empty config when the file is missing.
    /// @return The loaded CLI session.
    CliConfig load() const;

    /// @brief Writes the session to disk with 0600 permissions.
    /// @param config Session to persist.
    /// @throws std::runtime_error When the file cannot be written.
    void save (const CliConfig& config) const;

private:
    std::filesystem::path filePath; ///< Config file path.
};

} // namespace wgnet::cli
