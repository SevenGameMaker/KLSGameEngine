#pragma once

#include <cstdint>

namespace KLS::core
{
    enum class KLS_SHADER_STAGE : std::uint8_t { KLS_VERTEX, KLS_HULL, KLS_DOMAIN, KLS_GEOMETRY, KLS_FRAGMENT, KLS_COMPUTE };
    enum class KLS_SHADER_BINARY_FORMAT : std::uint8_t { KLS_SPIRV, KLS_DXIL };

    constexpr std::uint32_t KLS_ShaderStageMask(KLS_SHADER_STAGE stage) noexcept
    {
        return 1u << static_cast<std::uint32_t>(stage);
    }
}
