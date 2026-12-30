#pragma once

#include "wgnet/cli/Command.hpp"

namespace wgnet::cli
{

/**
 * @brief `wgnet-cli login --email E --password P`: authenticates and stores the user token.
 */
class LoginCommand final : public Command
{
public:
    /// @brief Returns the verb `login`.
    /// @return `"login"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Authenticates against `/v1/auth/login` and persists server and token.
    /// @param arguments `--email`, `--password`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli logout`: removes the stored bearer token.
 */
class LogoutCommand final : public Command
{
public:
    /// @brief Returns the verb `logout`.
    /// @return `"logout"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Clears the stored token and persists the session.
    /// @param arguments Unused.
    /// @param context Shared CLI state.
    /// @return Exit code 0.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli network list | create NAME`: lists or creates tenants/networks.
 */
class NetworkCommand final : public Command
{
public:
    /// @brief Returns the verb `network`.
    /// @return `"network"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Lists tenants or creates one and selects it in the CLI session.
    /// @param arguments `list` or `create NAME`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli key create [--expires-hours N]`: creates a one-time enrollment key.
 */
class KeyCommand final : public Command
{
public:
    /// @brief Returns the verb `key`.
    /// @return `"key"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Creates an enrollment key in the selected network and prints it.
    /// @param arguments `create [--expires-hours N]`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli node list | revoke ID | delete ID`: manages nodes of the selected network.
 */
class NodeCommand final : public Command
{
public:
    /// @brief Returns the verb `node`.
    /// @return `"node"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Lists, revokes or deletes nodes.
    /// @param arguments `list`, `revoke ID` or `delete ID`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli policy get | apply FILE`: shows or replaces the tenant ingress policy.
 */
class PolicyCommand final : public Command
{
public:
    /// @brief Returns the verb `policy`.
    /// @return `"policy"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Fetches the policy or uploads a YAML policy file.
    /// @param arguments `get` or `apply FILE`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli relay list`: lists the relay directory.
 */
class RelayCommand final : public Command
{
public:
    /// @brief Returns the verb `relay`.
    /// @return `"relay"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Prints the relay directory as JSON.
    /// @param arguments Unused.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli join`: writes an `agent.yaml` for an enrollment key.
 */
class JoinCommand final : public Command
{
public:
    /// @brief Returns the verb `join`.
    /// @return `"join"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Writes the agent configuration file with 0600 permissions.
    /// @param arguments `--key K --region R --name N --tags a,b [--insecure] [--agent-config PATH]`.
    /// @param context Shared CLI state.
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli status`: prints the local agent status API response.
 */
class StatusCommand final : public Command
{
public:
    /// @brief Returns the verb `status`.
    /// @return `"status"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Queries `GET /status` on the loopback API.
    /// @param arguments Unused.
    /// @param context Shared CLI state (unused).
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

/**
 * @brief `wgnet-cli peers`: prints the local agent peer list.
 */
class PeersCommand final : public Command
{
public:
    /// @brief Returns the verb `peers`.
    /// @return `"peers"`.
    std::string_view name() const noexcept override;

    /// @brief Describes the command for the usage text.
    /// @return Summary text.
    std::string_view summary() const noexcept override;

    /// @brief Queries `GET /peers` on the loopback API.
    /// @param arguments Unused.
    /// @param context Shared CLI state (unused).
    /// @return Exit code 0 on success.
    int execute (const std::vector<std::string>& arguments, CliContext& context) const override;
};

} // namespace wgnet::cli
