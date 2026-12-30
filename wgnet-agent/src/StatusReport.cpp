#include "wgnet/agent/StatusReport.hpp"

#include <boost/json/array.hpp>
#include <boost/json/serialize.hpp>
#include <boost/json/value.hpp>

namespace wgnet::agent
{

boost::json::object StatusReport::toJson() const
{
    boost::json::object status;
    status["version"] = std::string_view (version);
    boost::json::array endpointArray;

    for (const auto& endpoint : endpoints)
        endpointArray.push_back (boost::json::value (std::string_view (endpoint)));

    status["endpoints"] = std::move (endpointArray);
    boost::json::array directArray;
    boost::json::array relayArray;

    for (const auto& peer : directPeers)
    {
        const auto text = peer.toString();
        directArray.push_back (boost::json::value (std::string_view (text)));
    }

    for (const auto& peer : relayPeers)
    {
        const auto text = peer.toString();
        relayArray.push_back (boost::json::value (std::string_view (text)));
    }

    status["direct_peers"] = std::move (directArray);
    status["relay_peers"] = std::move (relayArray);
    boost::json::object rttObject;

    for (const auto& [peerId, rttMs] : rtt)
        rttObject[peerId] = rttMs;

    status["rtt"] = std::move (rttObject);
    status["relay_active"] = relayActive;

    if (lastHandshake.has_value())
        status["last_handshake"] = std::string_view (*lastHandshake);

    return status;
}

std::string StatusReport::toJsonString() const
{
    return boost::json::serialize (toJson());
}

} // namespace wgnet::agent
