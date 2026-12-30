#include "wgnet/core/Uuid.hpp"

#include <chrono>
#include <cstring>
#include <stdexcept>

#include <boost/uuid/string_generator.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <openssl/rand.h>

namespace wgnet
{

Uuid::Uuid (const boost::uuids::uuid& nativeValue) noexcept
    : value (nativeValue)
{
}

Uuid Uuid::generateV7()
{
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds> (
                                  std::chrono::system_clock::now().time_since_epoch())
                                  .count();
    std::array<std::uint8_t, byteCount> bytes { };

    if (::RAND_bytes (bytes.data(), static_cast<int> (bytes.size())) != 1)
        throw std::runtime_error ("UUIDv7 generation failed: OpenSSL RAND_bytes error");

    for (std::size_t index = 0; index < 6; ++index)
        bytes[index] = static_cast<std::uint8_t> ((static_cast<std::uint64_t> (milliseconds) >> (8 * (5 - index))) & 0xff);

    bytes[6] = static_cast<std::uint8_t> ((bytes[6] & 0x0f) | 0x70);
    bytes[8] = static_cast<std::uint8_t> ((bytes[8] & 0x3f) | 0x80);
    return fromBytes (bytes);
}

std::optional<Uuid> Uuid::parse (std::string_view text) noexcept
{
    if (text.size() != 32 && text.size() != 36)
        return std::nullopt;

    try
    {
        const boost::uuids::string_generator generator;
        return Uuid (generator (text.begin(), text.end()));
    }
    catch (...)
    {
        return std::nullopt;
    }
}

Uuid Uuid::fromBytes (std::span<const std::uint8_t, byteCount> bytes) noexcept
{
    boost::uuids::uuid native { };
    std::memcpy (native.data, bytes.data(), byteCount);
    return Uuid (native);
}

std::array<std::uint8_t, Uuid::byteCount> Uuid::toBytes() const noexcept
{
    std::array<std::uint8_t, byteCount> bytes { };
    std::memcpy (bytes.data(), value.data, byteCount);
    return bytes;
}

std::string Uuid::toString() const
{
    return boost::uuids::to_string (value);
}

bool Uuid::isNil() const noexcept
{
    return value.is_nil();
}

const boost::uuids::uuid& Uuid::native() const noexcept
{
    return value;
}

bool Uuid::operator== (const Uuid& other) const noexcept
{
    return value == other.value;
}

bool Uuid::operator!= (const Uuid& other) const noexcept
{
    return value != other.value;
}

bool Uuid::operator< (const Uuid& other) const noexcept
{
    return value < other.value;
}

} // namespace wgnet
