#include "wgnet/core/Base64.hpp"

#include <array>

namespace wgnet
{

namespace
{
    /// @brief Standard base64 alphabet.
    constexpr char standardAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    /// @brief URL-safe base64 alphabet.
    constexpr char urlAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    /// @brief Encodes bytes with a selectable alphabet and padding policy.
    /// @param data Bytes to encode.
    /// @param alphabet The 64-character alphabet.
    /// @param padded Whether to emit `=` padding.
    /// @return The encoded text.
    std::string encodeWithAlphabet (std::span<const std::uint8_t> data, const char* alphabet, bool padded)
    {
        std::string output;
        output.reserve (((data.size() + 2) / 3) * 4);
        std::size_t index = 0;

        while (index + 3 <= data.size())
        {
            const auto value = (static_cast<std::uint32_t> (data[index]) << 16)
                               | (static_cast<std::uint32_t> (data[index + 1]) << 8)
                               | static_cast<std::uint32_t> (data[index + 2]);
            output.push_back (alphabet[(value >> 18) & 0x3f]);
            output.push_back (alphabet[(value >> 12) & 0x3f]);
            output.push_back (alphabet[(value >> 6) & 0x3f]);
            output.push_back (alphabet[value & 0x3f]);
            index += 3;
        }

        const auto remaining = data.size() - index;

        if (remaining == 1)
        {
            const auto value = static_cast<std::uint32_t> (data[index]) << 16;
            output.push_back (alphabet[(value >> 18) & 0x3f]);
            output.push_back (alphabet[(value >> 12) & 0x3f]);

            if (padded)
                output += "==";
        }
        else if (remaining == 2)
        {
            const auto value = (static_cast<std::uint32_t> (data[index]) << 16)
                               | (static_cast<std::uint32_t> (data[index + 1]) << 8);
            output.push_back (alphabet[(value >> 18) & 0x3f]);
            output.push_back (alphabet[(value >> 12) & 0x3f]);
            output.push_back (alphabet[(value >> 6) & 0x3f]);

            if (padded)
                output.push_back ('=');
        }

        return output;
    }

    /// @brief Builds a reverse lookup table for one alphabet.
    /// @param alphabet The 64-character alphabet.
    /// @return 256-entry table mapping characters to 6-bit values or -1.
    std::array<std::int8_t, 256> makeDecodeTable (const char* alphabet)
    {
        std::array<std::int8_t, 256> table { };
        table.fill (-1);

        for (int index = 0; index < 64; ++index)
            table[static_cast<unsigned char> (alphabet[index])] = static_cast<std::int8_t> (index);

        return table;
    }

    /// @brief Decodes text using a reverse lookup table.
    /// @param text Encoded text with optional trailing padding.
    /// @param table Reverse lookup table.
    /// @return Decoded bytes, or `std::nullopt` for invalid characters or impossible length.
    std::optional<std::vector<std::uint8_t>> decodeWithTable (std::string_view text, const std::array<std::int8_t, 256>& table)
    {
        while (! text.empty() && text.back() == '=')
            text.remove_suffix (1);

        if (text.size() % 4 == 1)
            return std::nullopt;

        std::vector<std::uint8_t> output;
        output.reserve ((text.size() / 4) * 3 + 2);
        std::uint32_t accumulator = 0;
        int bitsCollected = 0;

        for (const auto character : text)
        {
            const auto value = table[static_cast<unsigned char> (character)];

            if (value < 0)
                return std::nullopt;

            accumulator = (accumulator << 6) | static_cast<std::uint32_t> (value);
            bitsCollected += 6;

            if (bitsCollected >= 8)
            {
                bitsCollected -= 8;
                output.push_back (static_cast<std::uint8_t> ((accumulator >> bitsCollected) & 0xff));
            }
        }

        return output;
    }
} // namespace

std::string Base64::encode (std::span<const std::uint8_t> data)
{
    return encodeWithAlphabet (data, standardAlphabet, true);
}

std::string Base64::encode (std::string_view text)
{
    return encode (std::span<const std::uint8_t> (reinterpret_cast<const std::uint8_t*> (text.data()), text.size()));
}

std::optional<std::vector<std::uint8_t>> Base64::decode (std::string_view text)
{
    static const auto table = makeDecodeTable (standardAlphabet);
    return decodeWithTable (text, table);
}

std::string Base64::encodeUrl (std::span<const std::uint8_t> data, bool padded)
{
    return encodeWithAlphabet (data, urlAlphabet, padded);
}

std::optional<std::vector<std::uint8_t>> Base64::decodeUrl (std::string_view text)
{
    static const auto table = makeDecodeTable (urlAlphabet);
    return decodeWithTable (text, table);
}

} // namespace wgnet
