#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>

#include <filesystem>
#include <string>

namespace KLS::core
{
    class KLS_ShaderCompiler_DXC final
    {
    public:
        static std::filesystem::path discoverCompiler();
        static bool compileVulkan(const KLS_ShaderCPUInfo& source, KLS_ShaderGPUInfo& output, std::string& diagnostics);
    };
}
