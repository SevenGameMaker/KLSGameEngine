#pragma once

#include <KLS_Core/_Include/KLS_UUID.h>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

namespace KLS::core
{
    // Stable authored identity. Unlike KLS_UUID, this value is serialized beside source assets
    // and survives manager/process lifetimes. Zero is reserved for "not persisted/unknown".
    struct KLS_AssetId final
    {
        std::uint64_t m_High = 0;
        std::uint64_t m_Low = 0;

        KLS_AssetId() = default;
        KLS_AssetId(std::uint64_t high, std::uint64_t low) noexcept : m_High(high), m_Low(low) {}

        static KLS_AssetId generate()
        {
            KLS_AssetId id{ KLS_UUID().m_UUID, KLS_UUID().m_UUID };
            if (!id.isValid()) { id.m_Low = 1; }
            return id;
        }

        bool isValid() const noexcept { return m_High != 0 || m_Low != 0; }
        explicit operator bool() const noexcept { return isValid(); }
        friend bool operator==(const KLS_AssetId&, const KLS_AssetId&) = default;

        std::string toString() const
        {
            constexpr char digits[] = "0123456789abcdef";
            std::string result(32, '0');
            const std::uint64_t words[] = { m_High, m_Low };
            for (std::size_t word = 0; word < 2; ++word)
            {
                std::uint64_t value = words[word];
                for (int nibble = 15; nibble >= 0; --nibble)
                {
                    result[word * 16 + static_cast<std::size_t>(nibble)] = digits[value & 0xFu];
                    value >>= 4;
                }
            }
            return result;
        }

        static bool parse(std::string_view text, KLS_AssetId& result) noexcept
        {
            if (text.size() != 32) { return false; }
            std::uint64_t high = 0;
            std::uint64_t low = 0;
            const auto highResult = std::from_chars(text.data(), text.data() + 16, high, 16);
            const auto lowResult = std::from_chars(text.data() + 16, text.data() + 32, low, 16);
            if (highResult.ec != std::errc{} || highResult.ptr != text.data() + 16 ||
                lowResult.ec != std::errc{} || lowResult.ptr != text.data() + 32) { return false; }
            result = KLS_AssetId{ high, low };
            return result.isValid();
        }
    };
}

namespace std
{
    template<> struct hash<KLS::core::KLS_AssetId>
    {
        size_t operator()(const KLS::core::KLS_AssetId& id) const noexcept
        {
            const size_t high = hash<std::uint64_t>{}(id.m_High);
            const size_t low = hash<std::uint64_t>{}(id.m_Low);
            return high ^ (low + static_cast<size_t>(0x9e3779b9) + (high << 6) + (high >> 2));
        }
    };
}