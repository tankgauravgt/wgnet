#include "wgnet/agent/KernelWireGuard.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include <sys/stat.h>

namespace wgnet::agent
{

KernelWireGuard::KernelWireGuard (std::string interfaceNameToUse,
                                  std::string stateDirectoryToUse,
                                  std::uint16_t listenPortToUse,
                                  std::uint32_t maximumMtu)
    : interfaceName (std::move (interfaceNameToUse)),
      stateDirectory (std::move (stateDirectoryToUse)),
      listenPort (listenPortToUse),
      mtu (std::min<std::uint32_t> (maximumMtu, 1390))
{
}

std::string KernelWireGuard::runChecked (const std::vector<std::string>& arguments, std::string_view context) const
{
    const auto result = runner.run (arguments);

    if (! result.succeeded())
        throw std::runtime_error (std::string (context) + ": " + result.failureText());

    return result.output;
}

std::string KernelWireGuard::renderConfiguration (std::string_view privateKey, const std::vector<WgPeer>& peers) const
{
    std::ostringstream configuration;
    configuration << "[Interface]\nPrivateKey = " << privateKey << "\nListenPort = " << listenPort << "\n";

    for (const auto& peer : peers)
    {
        configuration << "\n[Peer]\nPublicKey = " << peer.publicKey
                      << "\nEndpoint = " << peer.endpoint
                      << "\nAllowedIPs = " << peer.allowedIp
                      << "\nPersistentKeepalive = " << peer.keepalive << "\n";
    }

    return configuration.str();
}

void KernelWireGuard::apply (std::string_view overlayIp, std::string_view privateKey, const std::vector<WgPeer>& peers)
{
#if !defined(__linux__)
    throw std::runtime_error ("kernel WireGuard backend is only available on Linux");
#else
    if (! runner.run ({ "ip", "link", "show", interfaceName }).succeeded())
        (void) runChecked ({ "ip", "link", "add", "dev", interfaceName, "type", "wireguard" }, "ip link add");

    (void) runner.run ({ "ip", "-4", "addr", "flush", "dev", interfaceName });
    (void) runChecked ({ "ip", "addr", "replace", std::string (overlayIp) + "/32", "dev", interfaceName }, "ip addr replace");
    (void) runChecked ({ "ip", "link", "set", "dev", interfaceName, "mtu", std::to_string (mtu), "up" }, "ip link set");
    (void) runChecked ({ "ip", "route", "replace", "100.64.0.0/10", "dev", interfaceName }, "ip route replace");

    std::error_code directoryError;
    std::filesystem::create_directories (stateDirectory, directoryError);
    const auto configurationPath = std::filesystem::path (stateDirectory) / "wg.conf";
    {
        std::ofstream output (configurationPath, std::ios::trunc);

        if (! output.is_open())
            throw std::runtime_error ("cannot write " + configurationPath.string());

        output << renderConfiguration (privateKey, peers);
    }

    ::chmod (configurationPath.c_str(), S_IRUSR | S_IWUSR);
    (void) runChecked ({ "wg", "setconf", interfaceName, configurationPath.string() }, "wg setconf");
#endif
}

boost::container::flat_map<std::string, WgStat> KernelWireGuard::stats() const
{
#if !defined(__linux__)
    return { };
#else
    boost::container::flat_map<std::string, WgStat> statistics;
    const auto result = runner.run ({ "wg", "show", interfaceName, "dump" });

    if (! result.succeeded())
        return statistics;

    std::istringstream lines (result.output);
    std::string line;
    bool firstLine = true;

    while (std::getline (lines, line))
    {
        if (firstLine)
        {
            firstLine = false;
            continue;
        }

        std::vector<std::string> fields;
        std::istringstream fieldsStream (line);
        std::string field;

        while (std::getline (fieldsStream, field, '\t'))
            fields.push_back (field);

        if (fields.size() < 8)
            continue;

        try
        {
            WgStat stat;
            stat.handshake = std::stoll (fields[4]);
            stat.rx = std::stoull (fields[5]);
            stat.tx = std::stoull (fields[6]);
            statistics[fields.front()] = stat;
        }
        catch (...)
        {
            continue;
        }
    }

    return statistics;
#endif
}

} // namespace wgnet::agent
