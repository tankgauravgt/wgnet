#include "wgnet/core/Endpoints.hpp"

#include <algorithm>
#include <ifaddrs.h>
#include <netinet/in.h>

#include <boost/asio/ip/address.hpp>

namespace wgnet
{

std::optional<Endpoints::UdpEndpoint> Endpoints::parse (std::string_view text) noexcept
{
    const auto separator = text.rfind (':');

    if (separator == std::string_view::npos || separator == 0 || separator + 1 >= text.size())
        return std::nullopt;

    std::uint32_t port = 0;

    for (const auto character : text.substr (separator + 1))
    {
        if (character < '0' || character > '9')
            return std::nullopt;

        port = port * 10 + static_cast<std::uint32_t> (character - '0');

        if (port > 65535)
            return std::nullopt;
    }

    boost::system::error_code error;
    const auto address = boost::asio::ip::make_address (std::string (text.substr (0, separator)), error);

    if (error || ! address.is_v4())
        return std::nullopt;

    return UdpEndpoint (address, static_cast<std::uint16_t> (port));
}

std::string Endpoints::format (const UdpEndpoint& endpoint)
{
    return endpoint.address().to_string() + ":" + std::to_string (endpoint.port());
}

bool Endpoints::isPrivate (const boost::asio::ip::address& address) noexcept
{
    if (! address.is_v4())
        return false;

    const auto value = address.to_v4().to_uint();
    const auto first = (value >> 24) & 0xff;
    const auto second = (value >> 16) & 0xff;
    return first == 10 || (first == 172 && second >= 16 && second <= 31) || (first == 192 && second == 168);
}

std::vector<std::string> Endpoints::localPrivate (std::uint16_t port)
{
    std::vector<std::string> endpoints;
    ifaddrs* interfaces = nullptr;

    if (::getifaddrs (&interfaces) != 0)
        return endpoints;

    for (auto* entry = interfaces; entry != nullptr; entry = entry->ifa_next)
    {
        if (entry->ifa_addr == nullptr || entry->ifa_addr->sa_family != AF_INET)
            continue;

        const auto* address = reinterpret_cast<const sockaddr_in*> (entry->ifa_addr);
        const auto ipv4 = boost::asio::ip::address_v4 (ntohl (address->sin_addr.s_addr));

        if (ipv4.is_loopback() || (ipv4.to_uint() >> 16) == 0xA9FEu)
            continue;

        if (isPrivate (boost::asio::ip::address (ipv4)))
            endpoints.push_back (format (UdpEndpoint (ipv4, port)));
    }

    ::freeifaddrs (interfaces);
    std::sort (endpoints.begin(), endpoints.end());
    endpoints.erase (std::unique (endpoints.begin(), endpoints.end()), endpoints.end());
    return endpoints;
}

Endpoints::UdpEndpoint Endpoints::anyEndpoint (std::uint16_t port) noexcept
{
    return UdpEndpoint (boost::asio::ip::address_v4::any(), port);
}

} // namespace wgnet
