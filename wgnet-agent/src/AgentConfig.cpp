#include "wgnet/agent/AgentConfig.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>

#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/split.hpp>
#include <boost/algorithm/string/trim.hpp>

namespace wgnet::agent
{

namespace
{
    /// @brief Trims spaces and carriage returns from both ends of a string view.
    /// @param text Text to trim.
    /// @return A trimmed copy.
    std::string trimCopy (std::string_view text)
    {
        std::string result (text);
        boost::algorithm::trim (result);
        return result;
    }

    /// @brief Removes one layer of matching single or double quotes.
    /// @param text Quoted or unquoted text.
    /// @return The unquoted value.
    std::string unquote (std::string text)
    {
        if (text.size() >= 2
            && ((text.front() == '"' && text.back() == '"') || (text.front() == '\'' && text.back() == '\'')))
        {
            return text.substr (1, text.size() - 2);
        }

        return text;
    }

    /// @brief Parses a YAML inline list such as `[test, prod]`.
    /// @param text Raw list value.
    /// @return The contained items.
    std::vector<std::string> parseInlineList (std::string text)
    {
        std::vector<std::string> items;
        boost::algorithm::trim (text);

        if (text.size() >= 2 && text.front() == '[' && text.back() == ']')
            text = text.substr (1, text.size() - 2);

        std::vector<std::string> parts;
        boost::algorithm::split (parts, text, boost::algorithm::is_any_of (","));

        for (auto& part : parts)
        {
            const auto item = unquote (trimCopy (part));

            if (! item.empty())
                items.push_back (item);
        }

        return items;
    }

    /// @brief Parses an unsigned decimal integer with a fallback.
    /// @param text Numeric text.
    /// @param fallback Value used when parsing fails.
    /// @return The parsed value or @p fallback.
    std::uint32_t parseUnsigned (const std::string& text, std::uint32_t fallback) noexcept
    {
        try
        {
            return static_cast<std::uint32_t> (std::stoul (text));
        }
        catch (...)
        {
            return fallback;
        }
    }
} // namespace

AgentConfig AgentConfig::load (const std::filesystem::path& path)
{
    std::ifstream input (path);

    if (! input.is_open())
        throw std::runtime_error ("cannot read agent config " + path.string());

    AgentConfig config;
    std::string line;

    while (std::getline (input, line))
    {
        const auto trimmed = trimCopy (line);

        if (trimmed.empty() || trimmed.front() == '#')
            continue;

        const auto separator = trimmed.find (':');

        if (separator == std::string::npos)
            continue;

        const auto key = trimCopy (std::string_view (trimmed).substr (0, separator));
        const auto value = trimCopy (std::string_view (trimmed).substr (separator + 1));

        if (key == "server") config.server = unquote (value);
        else if (key == "enrollment_key") config.enrollmentKey = unquote (value);
        else if (key == "region") config.region = unquote (value);
        else if (key == "name") config.name = unquote (value);
        else if (key == "tags") config.tags = parseInlineList (value);
        else if (key == "interface") config.interfaceName = unquote (value);
        else if (key == "state_dir") config.stateDir = unquote (value);
        else if (key == "public_port") config.publicPort = static_cast<std::uint16_t> (parseUnsigned (value, 51820));
        else if (key == "relay_port") config.relayPort = static_cast<std::uint16_t> (parseUnsigned (value, 51822));
        else if (key == "wg_port") config.wgPort = static_cast<std::uint16_t> (parseUnsigned (value, 51821));
        else if (key == "mtu") config.mtu = parseUnsigned (value, 1390);
        else if (key == "local_api") config.localApi = unquote (value);
        else if (key == "insecure") config.insecure = value == "true" || value == "yes" || value == "1";
        else if (key == "relay_mode") config.relayMode = unquote (value);
    }

    return config;
}

std::filesystem::path AgentConfig::defaultPath()
{
    if (const auto* configured = std::getenv ("WGNET_AGENT_CONFIG"); configured != nullptr && *configured != '\0')
        return configured;

    return "/etc/wgnet/agent.yaml";
}

} // namespace wgnet::agent
