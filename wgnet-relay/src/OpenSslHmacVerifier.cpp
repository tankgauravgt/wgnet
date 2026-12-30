#include "wgnet/relay/OpenSslHmacVerifier.hpp"

#include <utility>

#include "wgnet/core/Base64.hpp"
#include "wgnet/core/Crypto.hpp"

namespace wgnet::relay
{

OpenSslHmacVerifier::OpenSslHmacVerifier (std::string sharedSecret)
    : secret (std::move (sharedSecret))
{
}

bool OpenSslHmacVerifier::verify (std::string_view signedText, std::string_view signature) const
{
    const auto keyBytes = std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (secret.data()), secret.size());
    const auto messageBytes = std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (signedText.data()), signedText.size());
    const auto mac = HmacSha256::sign (keyBytes, messageBytes);
    const auto expected = Base64::encodeUrl (mac, false);

    if (expected.size() != signature.size())
        return false;

    unsigned char difference = 0;

    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        difference = static_cast<unsigned char> (difference
                                                 | (static_cast<unsigned char> (expected[index])
                                                    ^ static_cast<unsigned char> (signature[index])));
    }

    return difference == 0;
}

} // namespace wgnet::relay
