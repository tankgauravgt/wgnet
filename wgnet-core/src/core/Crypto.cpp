#include "wgnet/core/Crypto.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>

#include <openssl/evp.h>
#include <openssl/rand.h>

#include "wgnet/core/Base64.hpp"

namespace wgnet
{

namespace
{
    /// @brief Owning pointer type for OpenSSL digest contexts.
    using DigestContext = std::unique_ptr<EVP_MD_CTX, decltype (&EVP_MD_CTX_free)>;
    /// @brief Owning pointer type for OpenSSL keys.
    using EvpKey = std::unique_ptr<EVP_PKEY, decltype (&EVP_PKEY_free)>;
} // namespace

std::array<std::uint8_t, 32> Sha256::digest (std::span<const std::uint8_t> data)
{
    std::array<std::uint8_t, 32> output { };
    unsigned int length = 0;
    ::EVP_Digest (data.data(), data.size(), output.data(), &length, ::EVP_sha256(), nullptr);
    return output;
}

std::array<std::uint8_t, 32> HmacSha256::sign (std::span<const std::uint8_t> key, std::span<const std::uint8_t> message)
{
    std::array<std::uint8_t, 64> normalizedKey { };

    if (key.size() > normalizedKey.size())
    {
        const auto hashed = Sha256::digest (key);
        std::copy (hashed.begin(), hashed.end(), normalizedKey.begin());
    }
    else
    {
        std::copy (key.begin(), key.end(), normalizedKey.begin());
    }

    std::array<std::uint8_t, 64> innerPad { };
    std::array<std::uint8_t, 64> outerPad { };

    for (std::size_t index = 0; index < normalizedKey.size(); ++index)
    {
        innerPad[index] = static_cast<std::uint8_t> (normalizedKey[index] ^ 0x36);
        outerPad[index] = static_cast<std::uint8_t> (normalizedKey[index] ^ 0x5c);
    }

    DigestContext context (::EVP_MD_CTX_new(), &::EVP_MD_CTX_free);
    unsigned int length = 0;
    std::array<std::uint8_t, 32> inner { };
    std::array<std::uint8_t, 32> output { };

    ::EVP_DigestInit_ex (context.get(), ::EVP_sha256(), nullptr);
    ::EVP_DigestUpdate (context.get(), innerPad.data(), innerPad.size());
    ::EVP_DigestUpdate (context.get(), message.data(), message.size());
    ::EVP_DigestFinal_ex (context.get(), inner.data(), &length);
    ::EVP_DigestInit_ex (context.get(), ::EVP_sha256(), nullptr);
    ::EVP_DigestUpdate (context.get(), outerPad.data(), outerPad.size());
    ::EVP_DigestUpdate (context.get(), inner.data(), inner.size());
    ::EVP_DigestFinal_ex (context.get(), output.data(), &length);
    return output;
}

std::pair<std::string, std::string> X25519KeyPair::generate()
{
    std::array<std::uint8_t, 32> privateBytes { };

    if (::RAND_bytes (privateBytes.data(), static_cast<int> (privateBytes.size())) != 1)
        throw std::runtime_error ("X25519 key generation failed: OpenSSL RAND_bytes error");

    EvpKey key (::EVP_PKEY_new_raw_private_key (EVP_PKEY_X25519, nullptr, privateBytes.data(), privateBytes.size()),
                &::EVP_PKEY_free);

    if (key == nullptr)
        throw std::runtime_error ("X25519 key generation failed: EVP_PKEY_new_raw_private_key error");

    std::array<std::uint8_t, 32> publicBytes { };
    std::size_t publicLength = publicBytes.size();

    if (::EVP_PKEY_get_raw_public_key (key.get(), publicBytes.data(), &publicLength) != 1)
        throw std::runtime_error ("X25519 key generation failed: EVP_PKEY_get_raw_public_key error");

    return { Base64::encode (privateBytes), Base64::encode (publicBytes) };
}

} // namespace wgnet
