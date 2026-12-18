#include <KLS_Core/KLS_AssetManager/_Include/KLS_ShaderCompiler_DXC.h>
#include <_External/SPIRV-Reflect/spirv_reflect.h>

#include <KLS_Core/_Include/KLS_Logger.h>

#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace KLS::core
{
    namespace
    {
        std::uint32_t shaderStageMask(KLS_SHADER_STAGE stage) { return KLS_ShaderStageMask(stage); }
        KLS_VERTEX_ELEMENT_FORMAT reflectVertexFormat(SpvReflectFormat f)
        {
            switch (f)
            {
            case SPV_REFLECT_FORMAT_R32_SFLOAT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT1;
            case SPV_REFLECT_FORMAT_R32G32_SFLOAT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT2;
            case SPV_REFLECT_FORMAT_R32G32B32_SFLOAT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3;
            case SPV_REFLECT_FORMAT_R32G32B32A32_SFLOAT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4;
            case SPV_REFLECT_FORMAT_R32_SINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT1;
            case SPV_REFLECT_FORMAT_R32G32_SINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT2;
            case SPV_REFLECT_FORMAT_R32G32B32_SINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT3;
            case SPV_REFLECT_FORMAT_R32G32B32A32_SINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_SINT4;
            case SPV_REFLECT_FORMAT_R32_UINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT1;
            case SPV_REFLECT_FORMAT_R32G32_UINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT2;
            case SPV_REFLECT_FORMAT_R32G32B32_UINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT3;
            case SPV_REFLECT_FORMAT_R32G32B32A32_UINT: return KLS_VERTEX_ELEMENT_FORMAT::KLS_UINT4;
            default: return static_cast<KLS_VERTEX_ELEMENT_FORMAT>(0xff);
            }
        }
        bool reflectDescriptorType(SpvReflectDescriptorType source, KLS_RESOURCE_BINDING_TYPE& target)
        {
            switch (source)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
            case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC: target = KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_BUFFER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER:
            case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC: target = KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_BUFFER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE: target = KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE: target = KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_IMAGE; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER: target = KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER: target = KLS_RESOURCE_BINDING_TYPE::KLS_COMBINED_IMAGE_SAMPLER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER: target = KLS_RESOURCE_BINDING_TYPE::KLS_UNIFORM_TEXEL_BUFFER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER: target = KLS_RESOURCE_BINDING_TYPE::KLS_STORAGE_TEXEL_BUFFER; return true;
            case SPV_REFLECT_DESCRIPTOR_TYPE_INPUT_ATTACHMENT: target = KLS_RESOURCE_BINDING_TYPE::KLS_INPUT_ATTACHMENT; return true;
            default: return false;
            }
        }
        bool reflectSpirvStage(KLS_ShaderGPUStage& stage, std::string& error)
        {
            SpvReflectShaderModule module{};
            if (spvReflectCreateShaderModule(stage.m_Bytecode.size() * sizeof(std::uint32_t), stage.m_Bytecode.data(), &module) != SPV_REFLECT_RESULT_SUCCESS)
            { error = "SPIRV-Reflect could not parse compiled stage"; return false; }
            struct Guard { SpvReflectShaderModule& m; ~Guard() { spvReflectDestroyShaderModule(&m); } } guard{ module };
            auto& interface = stage.m_Interface;
            interface.m_Stage = stage.m_Stage;
            interface.m_EntryPoint = stage.m_EntryPoint;
            const std::uint32_t visibility = shaderStageMask(stage.m_Stage);
            if (visibility == 0) { error = "Unsupported reflected shader stage"; return false; }
            if (stage.m_Stage == KLS_SHADER_STAGE::KLS_VERTEX)
            {
                std::uint32_t count = 0;
                if (spvReflectEnumerateInputVariables(&module, &count, nullptr) != SPV_REFLECT_RESULT_SUCCESS) { error = "Failed to enumerate vertex inputs"; return false; }
                std::vector<SpvReflectInterfaceVariable*> inputs(count);
                if (count && spvReflectEnumerateInputVariables(&module, &count, inputs.data()) != SPV_REFLECT_RESULT_SUCCESS) { error = "Failed to read vertex inputs"; return false; }
                for (const auto* input : inputs)
                {
                    if (!input || input->built_in >= 0) continue;
                    const auto format = reflectVertexFormat(input->format);
                    if (format == static_cast<KLS_VERTEX_ELEMENT_FORMAT>(0xff)) { error = "Vertex input format is unsupported by KLS"; return false; }
                    interface.m_VertexInputs.push_back({ input->location, format, input->name ? input->name : "" });
                }
            }
            std::uint32_t count = 0;
            if (spvReflectEnumerateDescriptorBindings(&module, &count, nullptr) != SPV_REFLECT_RESULT_SUCCESS) { error = "Failed to enumerate descriptor bindings"; return false; }
            std::vector<SpvReflectDescriptorBinding*> bindings(count);
            if (count && spvReflectEnumerateDescriptorBindings(&module, &count, bindings.data()) != SPV_REFLECT_RESULT_SUCCESS) { error = "Failed to read descriptor bindings"; return false; }
            for (const auto* binding : bindings)
            {
                KLS_RESOURCE_BINDING_TYPE type{};
                if (!binding || !reflectDescriptorType(binding->descriptor_type, type)) { error = "Shader descriptor type is unsupported by KLS"; return false; }
                interface.m_Resources.push_back({ binding->set, binding->binding, type, binding->count, visibility });
            }
            SpvReflectResult result = SPV_REFLECT_RESULT_SUCCESS;
            const auto* push = spvReflectGetPushConstantBlock(&module, 0, &result);
            if (result != SPV_REFLECT_RESULT_SUCCESS && result != SPV_REFLECT_RESULT_ERROR_ELEMENT_NOT_FOUND)
            { error = "Failed to reflect push-constant block"; return false; }
            if (push) { interface.m_PushConstantSize = push->padded_size; interface.m_PushConstantStageMask = visibility; }
            return true;
        }

        std::wstring quote(const std::wstring& value)
        {
            std::wstring result = L"\"";
            unsigned slashes = 0;
            for (wchar_t ch : value)
            {
                if (ch == L'\\') { ++slashes; continue; }
                if (ch == L'\"') { result.append(slashes * 2 + 1, L'\\'); result.push_back(ch); slashes = 0; continue; }
                result.append(slashes, L'\\'); slashes = 0; result.push_back(ch);
            }
            result.append(slashes * 2, L'\\');
            result.push_back(L'\"');
            return result;
        }

        std::atomic<std::uint64_t> g_TempDirectorySequence{ 1 };

        const wchar_t* profile(KLS_SHADER_STAGE stage)
        {
            switch (stage)
            {
            case KLS_SHADER_STAGE::KLS_VERTEX: return L"vs_6_0";
            case KLS_SHADER_STAGE::KLS_HULL: return L"hs_6_0";
            case KLS_SHADER_STAGE::KLS_DOMAIN: return L"ds_6_0";
            case KLS_SHADER_STAGE::KLS_GEOMETRY: return L"gs_6_0";
            case KLS_SHADER_STAGE::KLS_FRAGMENT: return L"ps_6_0";
            case KLS_SHADER_STAGE::KLS_COMPUTE: return L"cs_6_0";
            default: return nullptr;
            }
        }
    }

    std::filesystem::path KLS_ShaderCompiler_DXC::discoverCompiler()
    {
        const auto getEnvironmentVariable = [](const wchar_t* name) -> std::wstring
        {
            const DWORD required = GetEnvironmentVariableW(name, nullptr, 0);
            if (required == 0) { return {}; }
            std::vector<wchar_t> buffer(required);
            const DWORD written = GetEnvironmentVariableW(name, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (written == 0 || written >= static_cast<DWORD>(buffer.size())) { return {}; }
            return std::wstring(buffer.data(), written);
        };

        const std::wstring sdk = getEnvironmentVariable(L"VULKAN_SDK");
        if (!sdk.empty())
        {
            auto candidate = std::filesystem::path(sdk) / L"Bin" / L"dxc.exe";
            if (std::filesystem::is_regular_file(candidate)) { return candidate; }
        }
        const std::wstring path = getEnvironmentVariable(L"PATH");
        std::size_t begin = 0;
        while (begin <= path.size())
        {
            const auto end = path.find(L';', begin);
            const auto directory = path.substr(begin, end == std::wstring::npos ? end : end - begin);
            if (!directory.empty())
            {
                auto candidate = std::filesystem::path(directory) / L"dxc.exe";
                if (std::filesystem::is_regular_file(candidate)) { return candidate; }
            }
            if (end == std::wstring::npos) { break; }
            begin = end + 1;
        }
        return {};
    }

    bool KLS_ShaderCompiler_DXC::compileVulkan(const KLS_ShaderCPUInfo& source, KLS_ShaderGPUInfo& output, std::string& diagnostics)
    {
        const auto compiler = discoverCompiler();
        if (compiler.empty()) { diagnostics = "DXC was not found in VULKAN_SDK\\Bin or PATH"; return false; }
        KLS_INFO("Using DXC compiler '{}'", compiler.string());
        if (source.m_Stages.empty()) { diagnostics = "Shader program has no stages"; return false; }
        std::filesystem::path root;
        bool createdUniqueTempDirectory = false;
        for (std::uint32_t attempt = 0; attempt < 32; ++attempt)
        {
            root = std::filesystem::temp_directory_path() /
                (L"KLS_DXC_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
                    std::to_wstring(g_TempDirectorySequence.fetch_add(1, std::memory_order_relaxed)));
            if (CreateDirectoryW(root.c_str(), nullptr))
            {
                createdUniqueTempDirectory = true;
                break;
            }
            const DWORD error = GetLastError();
            if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS)
            {
                diagnostics = "Unable to create temporary DXC directory (Win32 error " + std::to_string(error) + ")";
                return false;
            }
        }
        if (!createdUniqueTempDirectory)
        {
            diagnostics = "Unable to allocate a unique temporary DXC directory after 32 attempts";
            return false;
        }
        struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); } } cleanup{ root };
        KLS_ShaderGPUInfo compiled;
        compiled.m_SourceRevision = source.m_Revision;
        compiled.m_Format = KLS_SHADER_BINARY_FORMAT::KLS_SPIRV;
        // Variant 0 is the direct program; variant 1 defines KLS_INSTANCED and exists only when the source opts in.
        const auto mentionsInstanced = [](const std::string& text) { return text.find("KLS_INSTANCED") != std::string::npos; };
        bool hasInstancedPermutation = false;
        for (const auto& stage : source.m_Stages) { hasInstancedPermutation |= mentionsInstanced(stage.m_Text); }
        for (const auto& include : source.m_Includes) { hasInstancedPermutation |= mentionsInstanced(include.m_Text); }
        const std::size_t variantCount = hasInstancedPermutation ? 2 : 1;
        for (std::size_t variant = 0; variant < variantCount; ++variant)
        for (std::size_t index = 0; index < source.m_Stages.size(); ++index)
        {
            const auto& stage = source.m_Stages[index];
            const std::size_t fileIndex = variant * source.m_Stages.size() + index;
            const wchar_t* target = profile(stage.m_Stage);
            if (!target) { diagnostics = "Unsupported shader stage"; return false; }
            const auto input = root / (L"stage_" + std::to_wstring(fileIndex) + L".hlsl");
            const auto outputPath = root / (L"stage_" + std::to_wstring(fileIndex) + L".spv");
            const auto logPath = root / (L"stage_" + std::to_wstring(fileIndex) + L".log");
            { std::ofstream file(input, std::ios::binary); file.write(stage.m_Text.data(), static_cast<std::streamsize>(stage.m_Text.size())); if (!file) { diagnostics = "Unable to write shader snapshot"; return false; } }
            std::wstring command = quote(compiler.wstring()) + L" -spirv -fspv-target-env=vulkan1.0 -T " + target + L" -E " + quote(std::wstring(stage.m_EntryPoint.begin(), stage.m_EntryPoint.end())) + L" -Fo " + quote(outputPath.wstring());
            for (const auto& directory : source.m_IncludeDirectories) { command += L" -I " + quote(directory.wstring()); }
            for (const auto& define : source.m_Defines) { command += L" -D" + std::wstring(define.begin(), define.end()); }
            if (variant == 1) { command += L" -DKLS_INSTANCED=1"; }
            command += L" " + quote(input.wstring());
            constexpr DWORD maxDxcAttempts = 4;
            DWORD exitCode = 1;
            std::string stageDiagnostics;
            for (DWORD attempt = 0; attempt < maxDxcAttempts; ++attempt)
            {
                SECURITY_ATTRIBUTES security{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
                HANDLE log = CreateFileW(logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &security, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
                if (log == INVALID_HANDLE_VALUE) { diagnostics = "Unable to create DXC diagnostics file"; return false; }
                STARTUPINFOW startup{}; startup.cb = sizeof(startup); startup.dwFlags = STARTF_USESTDHANDLES; startup.hStdOutput = log; startup.hStdError = log; startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
                PROCESS_INFORMATION process{};
                const BOOL created = CreateProcessW(compiler.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, root.c_str(), &startup, &process);
                CloseHandle(log);
                if (!created) { diagnostics = "Unable to launch DXC process"; return false; }
                WaitForSingleObject(process.hProcess, INFINITE);
                exitCode = 1; GetExitCodeProcess(process.hProcess, &exitCode); CloseHandle(process.hThread); CloseHandle(process.hProcess);
                stageDiagnostics.clear();
                { std::ifstream file(logPath, std::ios::binary); std::ostringstream text; text << file.rdbuf(); stageDiagnostics = text.str(); }
                if (exitCode == 0) { break; }

                const bool sharingViolation = stageDiagnostics.find("being used by another process") != std::string::npos ||
                    stageDiagnostics.find("sharing violation") != std::string::npos ||
                    stageDiagnostics.find("cannot access the file") != std::string::npos;
                if (!sharingViolation || attempt + 1 == maxDxcAttempts)
                {
                    diagnostics += stageDiagnostics;
                    return false;
                }
                KLS_WARN("DXC hit a transient file-sharing violation compiling stage {}; retrying attempt {} of {}",
                    fileIndex, attempt + 1, maxDxcAttempts);
                Sleep(25u << attempt);
            }
            diagnostics += stageDiagnostics;
            if (exitCode != 0) { return false; }
            std::ifstream bytecode(outputPath, std::ios::binary | std::ios::ate);
            if (!bytecode) { diagnostics += "DXC did not create SPIR-V output"; return false; }
            const std::streamoff byteCount = bytecode.tellg();
            if (byteCount < 4 || (byteCount % 4) != 0) { diagnostics += "DXC produced invalid SPIR-V output"; return false; }
            const auto bytes = static_cast<std::size_t>(byteCount); bytecode.seekg(0);
            KLS_ShaderGPUStage result; result.m_Stage = stage.m_Stage; result.m_EntryPoint = stage.m_EntryPoint; result.m_Bytecode.resize(bytes / sizeof(std::uint32_t));
            bytecode.read(reinterpret_cast<char*>(result.m_Bytecode.data()), static_cast<std::streamsize>(bytes));
            if (!bytecode || result.m_Bytecode.front() != 0x07230203u) { diagnostics += "DXC output does not contain a SPIR-V module"; return false; }
            if (!reflectSpirvStage(result, diagnostics)) { return false; }
            (variant == 0 ? compiled.m_Stages : compiled.m_InstancedStages).emplace_back(std::move(result));
        }
        output = std::move(compiled);
        return true;
    }
}
