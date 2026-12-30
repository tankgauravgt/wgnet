#pragma once

#include <string>
#include <string_view>

#include "wgnet/relay/RelayConfig.hpp"

namespace wgnet::relay
{

/**
 * @brief Builder that assembles and validates a `RelayConfig` step by step.
 *
 * Step 1 reads the `WGNET_RELAY_*` environment variables, step 2 applies `--key=value`
 * command-line overrides and `build()` validates the UUIDv7 identifier, the secret
 * length and all listen addresses.
 */
class RelayConfigBuilder
{
public:
    /// @brief Captures the current process environment.
    RelayConfigBuilder();

    /// @brief Applies `--name=value` command-line overrides.
    /// @param argc Argument count as received by `main`.
    /// @param argv Argument vector as received by `main`.
    /// @return `*this` to allow fluent chaining.
    RelayConfigBuilder& applyArguments (int argc, char** argv);

    /// @brief Validates the collected values and produces the configuration.
    /// @return The validated relay configuration.
    /// @throws std::runtime_error When the UUIDv7, secret or any endpoint is invalid.
    RelayConfig build() const;

private:
    /// @brief Returns an environment variable or a fallback value.
    /// @param name Variable name.
    /// @param fallback Value used when the variable is unset.
    /// @return The resolved text.
    static std::string environmentOr (const char* name, std::string_view fallback);

    std::string idText;         ///< Raw relay UUID text.
    std::string region;         ///< Region label.
    std::string udpText;        ///< Raw UDP listen address.
    std::string stunText;       ///< Raw STUN listen address.
    std::string tlsText;        ///< Raw TLS listen address.
    std::string httpText;       ///< Raw health HTTP listen address.
    std::string certificatePath; ///< PEM certificate chain file.
    std::string keyPath;        ///< PEM private key file.
    std::string secret;         ///< Shared HS256 secret.
};

} // namespace wgnet::relay
