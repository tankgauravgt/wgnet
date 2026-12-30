#include "wgnet/cli/CliConfigStore.hpp"

#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

#include <sys/stat.h>

#include <boost/algorithm/string/trim.hpp>

namespace wgnet::cli
{

CliConfigStore::CliConfigStore (std::filesystem::path path)
    : filePath (std::move (path))
{
}

std::filesystem::path CliConfigStore::defaultPath()
{
    const auto* home = std::getenv ("HOME");
    const auto base = home != nullptr ? std::filesystem::path (home) : std::filesystem::path (".");
    return base / ".wgnet" / "config.yaml";
}

CliConfig CliConfigStore::load() const
{
    CliConfig config;
    std::ifstream input (filePath);

    if (! input.is_open())
        return config;

    std::string line;

    while (std::getline (input, line))
    {
        boost::algorithm::trim (line);
        const auto separator = line.find (':');

        if (separator == std::string::npos)
            continue;

        auto key = line.substr (0, separator);
        auto value = line.substr (separator + 1);
        boost::algorithm::trim (key);
        boost::algorithm::trim (value);

        if (value.empty())
            continue;

        if (key == "server") config.server = value;
        else if (key == "token") config.token = value;
        else if (key == "network_id") config.networkId = value;
    }

    return config;
}

void CliConfigStore::save (const CliConfig& config) const
{
    std::error_code error;
    std::filesystem::create_directories (filePath.parent_path(), error);

    if (error)
        throw std::runtime_error ("cannot create config directory: " + error.message());

    std::ofstream output (filePath, std::ios::trunc);

    if (! output.is_open())
        throw std::runtime_error ("cannot write " + filePath.string());

    if (config.server.has_value()) output << "server: " << *config.server << "\n";
    if (config.token.has_value()) output << "token: " << *config.token << "\n";
    if (config.networkId.has_value()) output << "network_id: " << *config.networkId << "\n";

    output.close();
    ::chmod (filePath.c_str(), S_IRUSR | S_IWUSR);
}

} // namespace wgnet::cli
