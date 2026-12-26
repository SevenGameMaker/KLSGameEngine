#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_LevelManager.h>
#include <KLS_Core/_Include/KLS_Project.h>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticGraphLayout.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_DiagnosticsGraphImGui.h>
#include <imgui.h>
#include <imgui_node_editor.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetBuilder.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetLoader_ShaderCPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Material_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Script_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_MeshVisibilitySystem.h>

#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace KLS::core
{
    struct KLSC_CoreValidationPersisted final
    {
        std::uint32_t m_Revision = 7;
        std::array<float, 2> m_Weights{ 0.125f, 0.875f };
        std::uint64_t m_RuntimeTag = 0x123456789abcdef0ull;
    };

    template<>
    struct KLS_ECSComponentReflection<KLSC_CoreValidationPersisted>
    {
        static constexpr std::string_view name() noexcept { return "CoreValidation::Persisted"; }
        static constexpr std::uint32_t version() noexcept { return 1; }
        static std::span<const KLS_ECSFieldDescriptor> fields() noexcept
        {
            static constexpr KLS_ECSFieldDescriptor descriptors[]{
                { "m_Revision", KLS_ECSFieldKind::UInt32, offsetof(KLSC_CoreValidationPersisted, m_Revision), 1 },
                { "m_Weights", KLS_ECSFieldKind::Float32, offsetof(KLSC_CoreValidationPersisted, m_Weights), 2 },
                { "m_RuntimeTag", KLS_ECSFieldKind::UInt64, offsetof(KLSC_CoreValidationPersisted, m_RuntimeTag), 1, false, false, false }
            };
            return descriptors;
        }
    };

    struct KLSC_CoreValidationUnpersisted final
    {
        std::uint32_t m_Value = 0;
    };
}

using namespace KLS::core;

namespace
{
    struct TempDirectory
    {
        std::filesystem::path m_Path;
        ~TempDirectory()
        {
            std::error_code ignored;
            std::filesystem::remove_all(m_Path, ignored);
        }
    };

    bool writeShaderFixture(const std::filesystem::path& manifestPath, const std::string& color)
    {
        const std::filesystem::path sourcePath = manifestPath.parent_path() / "fixture.hlsl";
        std::ofstream manifest(manifestPath, std::ios::binary | std::ios::trunc);
        manifest << "version=1\nlanguage=hlsl\nstage=vertex|fixture.hlsl|VSMain\nstage=fragment|fixture.hlsl|PSMain\n";
        manifest.flush();
        const bool manifestWritten = manifest.good();
        manifest.close();
        std::ofstream source(sourcePath, std::ios::binary | std::ios::trunc);
        source << "float4 VSMain(float4 p : POSITION) : SV_POSITION { return p; }\n"
            << "float4 PSMain() : SV_TARGET { return float4(" << color << ", 1.0); }\n";
        source.flush();
        return manifestWritten && source.good();
    }

    bool fail(const char* message)
    {
        std::cerr << "FAIL: " << message << '\n';
        return false;
    }

    bool readTextFile(const std::filesystem::path& path, std::string& text)
    {
        std::ifstream input(path, std::ios::binary);
        if (!input) return false;
        std::ostringstream contents;
        contents << input.rdbuf();
        if (!contents.good() && !contents.eof()) return false;
        text = contents.str();
        return true;
    }

    bool writeTextFile(const std::filesystem::path& path, const std::string& text)
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if (!output) return false;
        output.write(text.data(), static_cast<std::streamsize>(text.size()));
        output.flush();
        return output.good();
    }

    bool validateGraphLayout(const std::filesystem::path& root)
    {
        const auto path = root / "graph.json";
        KLS_DiagnosticGraphLayout layout;
        if (!layout.load(path) || !layout.save(R"({"nodes":{"node:123":{"location":{"x":1,"y":2}}}})"))
            return fail("graph layout initial save");
        if (!layout.save(R"({"nodes":{"node:456":{"location":{"x":3,"y":4}}}})"))
            return fail("graph layout merge");
        KLS_DiagnosticGraphLayout restored;
        if (!restored.load(path) || !restored.hasNode(123) || !restored.hasNode(456))
            return fail("graph layout restores absent nodes");
        if (!restored.save(R"({"nodes":{"node:123":{"location":{"x":12,"y":13}}}})"))
            return fail("graph layout update");
        KLS_DiagnosticGraphLayout updated;
        if (!updated.load(path) || !updated.hasNode(456) || updated.data().find("\"x\":12") == std::string::npos)
            return fail("graph layout preserves updated positions");
        const auto before = updated.data();
        if (updated.save("invalid") || updated.data() != before)
            return fail("graph layout rejects invalid update");
        const auto invalidPath = root / "invalid-graph.json";
        if (!writeTextFile(invalidPath, "invalid")) return fail("graph layout fixture");
        KLS_DiagnosticGraphLayout invalid;
        std::string contents;
        if (invalid.load(invalidPath) || invalid.save(R"({"nodes":{}})") ||
            !readTextFile(invalidPath, contents) || contents != "invalid")
            return fail("graph layout preserves invalid files");
        KLS_DiagnosticGraphLayout unavailable;
        if (!unavailable.load(root / "missing-directory" / "graph.json") ||
            unavailable.save(R"({"nodes":{}})") || unavailable.error().empty())
            return fail("graph layout write failure");
        return true;
    }

    bool validateGraphEditorRestore(const std::filesystem::path& root)
    {
        const auto path = root / "editor-graph.json";
        KLS_DiagnosticSnapshot snapshot;
        KLS_DiagnosticSystem first, second;
        first.m_Id = 987654;
        first.m_Name = "Restored node";
        first.m_Phase = "Update";
        first.m_State = "Ready";
        second.m_Id = 987655;
        second.m_Name = "New node";
        second.m_Phase = "Update";
        second.m_State = "Ready";
        snapshot.m_Systems = { first, second };
        const auto firstId = std::to_string(static_cast<std::uintptr_t>(KLS_DiagnosticId("node/" + std::to_string(first.m_Id))));
        const auto secondId = std::to_string(static_cast<std::uintptr_t>(KLS_DiagnosticId("node/" + std::to_string(second.m_Id))));
        const auto seed = "{\"nodes\":{\"node:" + firstId + "\":{\"location\":{\"x\":125,\"y\":240}}}}";
        if (!writeTextFile(path, seed)) return fail("graph editor fixture");
        const auto pathString = path.string();
        if (!SetDiagnosticsGraphLayoutFile(pathString.c_str())) return fail("graph editor layout path");

        // Exercise the node editor's own settings loader, then read back its live node position.
        KLS_DiagnosticGraphLayout editorLayout;
        if (!editorLayout.load(path)) return fail("graph editor layout read");
        struct EditorSettingsBridge { KLS_DiagnosticGraphLayout* layout; } bridge{ &editorLayout };
        const auto loadSettings = [](char* destination, void* user) -> std::size_t
        {
            const auto& data = static_cast<EditorSettingsBridge*>(user)->layout->data();
            if (destination && !data.empty()) std::copy(data.begin(), data.end(), destination);
            return data.size();
        };
        const auto saveSettings = [](const char* data, std::size_t size, ax::NodeEditor::SaveReasonFlags, void* user) -> bool
        {
            return static_cast<EditorSettingsBridge*>(user)->layout->save(std::string_view(data, size));
        };

        IMGUI_CHECKVERSION();
        auto* context = ImGui::CreateContext();
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(1280, 800);
        io.DeltaTime = 1.0f / 60.0f;
        unsigned char* pixels = nullptr;
        int width = 0, height = 0;
        io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
        ax::NodeEditor::Config editorConfig;
        editorConfig.SettingsFile = nullptr;
        editorConfig.LoadSettings = loadSettings;
        editorConfig.SaveSettings = saveSettings;
        editorConfig.UserPointer = &bridge;
        auto* editor = ax::NodeEditor::CreateEditor(&editorConfig);
        const auto nodeId = ax::NodeEditor::NodeId{ static_cast<std::uintptr_t>(
            KLS_DiagnosticId("node/" + std::to_string(first.m_Id))) };
        ImVec2 restoredPosition(-1, -1);
        for (int frame = 0; frame < 3; ++frame)
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowSize(ImVec2(1100, 700), ImGuiCond_Always);
            ImGui::Begin("Editor restore check");
            ax::NodeEditor::SetCurrentEditor(editor);
            ax::NodeEditor::Begin("Restore check");
            ax::NodeEditor::BeginNode(nodeId);
            ImGui::TextUnformatted("Restored node");
            ax::NodeEditor::EndNode();
            restoredPosition = ax::NodeEditor::GetNodePosition(nodeId);
            ax::NodeEditor::End();
            ax::NodeEditor::SetCurrentEditor(nullptr);
            ImGui::End();
            ImGui::Render();
        }
        ax::NodeEditor::DestroyEditor(editor);
        ImGui::NewFrame();
        ImGui::Render();
        if (restoredPosition.x != 125.0f || restoredPosition.y != 240.0f)
        {
            ImGui::DestroyContext(context);
            SetDiagnosticsGraphLayoutFile("KLS_PipelineGraph.json");
            return fail("node editor restores saved position");
        }
        const auto draw = [&]()
        {
            for (int frame = 0; frame < 4; ++frame)
            {
                ImGui::NewFrame();
                ImGui::SetNextWindowSize(ImVec2(1100, 700), ImGuiCond_Always);
                ImGui::Begin("Graph validation");
                DrawDiagnosticsGraphImGui(snapshot, nullptr);
                ImGui::End();
                ImGui::Render();
            }
            ShutdownDiagnosticsGraphImGui();
        };
        draw();
        // Recreate the editor to exercise a second load from disk.
        draw();
        ImGui::DestroyContext(context);
        SetDiagnosticsGraphLayoutFile("KLS_PipelineGraph.json");
        KLS_DiagnosticGraphLayout result;
        if (!result.load(path) || !result.hasNode(static_cast<std::uintptr_t>(KLS_DiagnosticId("node/" + std::to_string(first.m_Id)))) ||
            !result.hasNode(static_cast<std::uintptr_t>(KLS_DiagnosticId("node/" + std::to_string(second.m_Id)))))
            return fail("graph editor saves submitted nodes");
        const auto marker = result.data().find("\"node:" + firstId + "\":");
        if (marker == std::string::npos) return fail("graph editor restored node missing");
        const auto location = result.data().substr(marker, 120);
        if (location.find("\"x\":125") == std::string::npos || location.find("\"y\":240") == std::string::npos ||
            result.data().find("\"node:" + secondId + "\":") == std::string::npos)
            return fail("graph editor restores saved position");
        return true;
    }

    bool validateProjectPersistence(const std::filesystem::path& root)
    {
        const auto projectPath = root / "nested" / "test.klsproj";
        KLS_Project source;
        source.m_Name = std::string("KLS caf\xc3\xa9 \"project\"");
        source.m_AssetDirectory = std::filesystem::path(L"Assets") / L"Terrain Data";
        std::string error;
        if (!source.save(projectPath, error)) { return fail("project save creates parent directories and writes UTF-8 configuration"); }

        KLS_Project loaded;
        if (!KLS_Project::load(projectPath, loaded, error) || loaded.m_Name != source.m_Name ||
            loaded.m_AssetDirectory != source.m_AssetDirectory ||
            loaded.resolveAssetDirectory(projectPath) != (projectPath.parent_path() / source.m_AssetDirectory).lexically_normal())
            { return fail("project save/load preserves UTF-8 name, relative asset root, and resolved path"); }
        source.m_Name += " replacement";
        if (!source.save(projectPath, error) || !KLS_Project::load(projectPath, loaded, error) || loaded.m_Name != source.m_Name)
            { return fail("project save atomically replaces an existing configuration"); }

        std::string originalBytes;
        if (!readTextFile(projectPath, originalBytes)) { return fail("project fixture can be read"); }
        KLS_Project invalidSave = source;
        invalidSave.m_AssetDirectory = root;
        if (invalidSave.save(projectPath, error)) { return fail("project save rejects absolute asset roots"); }
        std::string afterFailedSave;
        if (!readTextFile(projectPath, afterFailedSave) || afterFailedSave != originalBytes)
            { return fail("rejected project save preserves the last good file"); }
        invalidSave = source;
        invalidSave.m_Name = std::string("invalid\xff", 8);
        if (invalidSave.save(projectPath, error) || !readTextFile(projectPath, afterFailedSave) || afterFailedSave != originalBytes)
            { return fail("project save rejects invalid UTF-8 without replacing the last good file"); }
        invalidSave = source;
        invalidSave.m_Name.assign(1024 * 1024, 'x');
        auto temporaryProjectPath = projectPath;
        temporaryProjectPath += ".tmp";
        if (invalidSave.save(projectPath, error) || !readTextFile(projectPath, afterFailedSave) ||
            afterFailedSave != originalBytes || std::filesystem::exists(temporaryProjectPath))
            { return fail("oversized project save preserves the previous file and removes its temporary file"); }

        KLS_Project sentinel;
        sentinel.m_Name = "Untouched project";
        sentinel.m_AssetDirectory = "UntouchedAssets";
        const auto preservedName = sentinel.m_Name;
        const auto preservedRoot = sentinel.m_AssetDirectory;
        const auto malformedPath = root / "malformed.klsproj";
        if (!writeTextFile(malformedPath, "KLS_PROJECT 99\nname \"Broken\"\nasset_directory \"Assets\"\n") ||
            KLS_Project::load(malformedPath, sentinel, error) || sentinel.m_Name != preservedName || sentinel.m_AssetDirectory != preservedRoot)
            { return fail("unsupported project version rejects load without mutating output"); }
        if (!writeTextFile(malformedPath, "KLS_PROJECT 1\nname \"Broken\"\nasset_directory \"Assets\"\ntrailing\n") ||
            KLS_Project::load(malformedPath, sentinel, error) || sentinel.m_Name != preservedName)
            { return fail("project loader rejects trailing data without mutating output"); }
        std::string invalidUtf8Project = "KLS_PROJECT 1\nname \"bad";
        invalidUtf8Project.push_back(static_cast<char>(0xff));
        invalidUtf8Project += "\"\nasset_directory \"Assets\"\n";
        if (!writeTextFile(malformedPath, invalidUtf8Project) ||
            KLS_Project::load(malformedPath, sentinel, error) || sentinel.m_Name != preservedName)
            { return fail("project loader rejects invalid UTF-8 without mutating output"); }

        const auto oversizedPath = root / "oversized.klsproj";
        if (!writeTextFile(oversizedPath, std::string(1024 * 1024 + 1, 'x')) ||
            KLS_Project::load(oversizedPath, sentinel, error) || sentinel.m_Name != preservedName)
            { return fail("project loader rejects oversized files without mutating output"); }
        return true;
    }

    bool validateLevelPersistence(const std::filesystem::path& root)
    {
        if (!KLS_ECSWorld::registerReflectedComponentSchema<KLSC_CoreValidationPersisted>() ||
            !KLS_ECSWorld::registerReflectedComponentSchema<KLSC_Terrain>())
            { return fail("register persistence fixture schema"); }

        const auto levelPath = root / "roundtrip.klslevel";
        KLS_Level source;
        source.initialize();
        if (!source.create(nullptr, 40, "Persistence Level")) { return fail("create persistence source level"); }
        auto* sourceWorld = source.getECSWorld();
        const auto alpha = sourceWorld->createEntity("Alpha");
        const auto beta = sourceWorld->createEntity("Beta");
        KLSC_Transform transform;
        transform.m_Translation = { 12.5f, -3.25f, 99.0f };
        KLSC_CoreValidationPersisted persisted;
        persisted.m_Revision = 0xfedcba98u;
        persisted.m_Weights = { 0.125f, 0.875f };
        persisted.m_RuntimeTag = 0x0badf00d12345678ull;
        if (!alpha.isValid() || !beta.isValid() || !sourceWorld->setComponent(alpha, transform) ||
            !sourceWorld->setComponent(alpha, persisted) || !sourceWorld->setComponent(beta, KLSC_Light{}))
            { return fail("create reflected persistence fixture entities"); }

        std::string error;
        if (!source.saveToFile(levelPath, error)) { return fail("save reflected level snapshot"); }
        std::string validBytes;
        if (!readTextFile(levelPath, validBytes)) { return fail("read saved level fixture"); }

        std::string invalidUtf8Name("Bad");
        invalidUtf8Name.push_back(static_cast<char>(0xff));
        KLS_Level invalidNameLevel;
        invalidNameLevel.initialize();
        if (!invalidNameLevel.create(nullptr, 42, invalidUtf8Name) || invalidNameLevel.saveToFile(levelPath, error))
            { return fail("level save rejects invalid UTF-8 names"); }
        std::string bytesAfterInvalidNameSave;
        if (!readTextFile(levelPath, bytesAfterInvalidNameSave) || bytesAfterInvalidNameSave != validBytes)
            { return fail("invalid UTF-8 level save preserves the last good snapshot"); }

        KLS_Level invalidEntityLevel;
        invalidEntityLevel.initialize();
        const auto invalidEntityName = invalidEntityLevel.create(nullptr, 42, "Valid Level")
            ? invalidEntityLevel.getECSWorld()->createEntity(invalidUtf8Name) : KLS_Entity{};
        if (!invalidEntityLevel.isInitialized() ||
            (invalidEntityName.isValid() && invalidEntityLevel.saveToFile(levelPath, error)))
            { return fail("level save rejects invalid UTF-8 entity names"); }
        if (!readTextFile(levelPath, bytesAfterInvalidNameSave) || bytesAfterInvalidNameSave != validBytes)
            { return fail("invalid UTF-8 entity save preserves the last good snapshot"); }

        std::unique_ptr<KLS_Level> loaded;
        if (!KLS_Level::loadFromFile(nullptr, 41, levelPath, loaded, error) || loaded == nullptr ||
            loaded->getName() != "Persistence Level" || loaded->getECSWorld()->getEntityCount() != 2)
            { return fail("load level snapshot into a staged world"); }
        KLS_Entity loadedAlpha;
        bool foundAlpha = false;
        for (const auto entity : loaded->getECSWorld()->getEntities())
        {
            std::string name;
            if (!loaded->getECSWorld()->getEntityName(entity, name)) { return fail("read restored entity name"); }
            if (name == "Alpha") { loadedAlpha = entity; foundAlpha = true; break; }
        }
        KLSC_Transform restoredTransform;
        KLSC_CoreValidationPersisted restoredPersisted;
        if (!foundAlpha || !loaded->getECSWorld()->getComponent(loadedAlpha, restoredTransform) ||
            !loaded->getECSWorld()->getComponent(loadedAlpha, restoredPersisted) ||
            restoredTransform.m_Translation != transform.m_Translation ||
            restoredPersisted.m_Revision != persisted.m_Revision || restoredPersisted.m_Weights != persisted.m_Weights ||
            restoredPersisted.m_RuntimeTag != KLSC_CoreValidationPersisted{}.m_RuntimeTag)
            { return fail("level round-trip preserves reflected values and reconstructs non-persisted defaults"); }

        KLSC_Terrain unverifiedTerrain;
        unverifiedTerrain.m_HeightmapAsset = KLS_AssetId{ 1, 2 };
        if (!sourceWorld->setComponent(beta, unverifiedTerrain) || source.saveToFile(levelPath, error))
            { return fail("terrain persistence rejects asset references that cannot be verified against a catalog"); }
        std::string bytesAfterTerrainReject;
        if (!readTextFile(levelPath, bytesAfterTerrainReject) || bytesAfterTerrainReject != validBytes ||
            !sourceWorld->removeComponent<KLSC_Terrain>(beta))
            { return fail("rejected terrain reference save preserves the previous level and can be removed"); }

        if (!sourceWorld->setComponent(beta, KLSC_CoreValidationUnpersisted{}))
            { return fail("attach intentionally unpersisted component"); }
        if (source.saveToFile(levelPath, error)) { return fail("save rejects an unreflected component"); }
        std::string bytesAfterRejectedSave;
        if (!readTextFile(levelPath, bytesAfterRejectedSave) || bytesAfterRejectedSave != validBytes)
            { return fail("rejected level save preserves the last good snapshot"); }

        std::unique_ptr<KLS_Level> destination;
        destination.reset(new KLS_Level());
        destination->initialize();
        if (!destination->create(nullptr, 43, "Existing Output")) { return fail("create existing load output"); }
        KLS_Level* const originalOutput = destination.get();
        const auto unknownSchemaPath = root / "unknown-schema.klslevel";
        const std::string unknownSchema =
            "KLS_LEVEL 1\nname \"Broken\"\nentities 1\nentity \"Entity\" 1\n"
            "component \"Missing::Schema\" 1 0\nend\n";
        if (!writeTextFile(unknownSchemaPath, unknownSchema) ||
            KLS_Level::loadFromFile(nullptr, 44, unknownSchemaPath, destination, error) ||
            destination.get() != originalOutput || destination->getName() != "Existing Output")
            { return fail("unknown component schema rejects load without replacing an existing level output"); }

        const auto malformedNumberPath = root / "malformed-number.klslevel";
        const std::string malformedNumber =
            "KLS_LEVEL 1\nname \"Broken\"\nentities 1\nentity \"Entity\" 1\n"
            "component \"CoreValidation::Persisted\" 1 2\n"
            "field \"m_Revision\" U32 1 \"not-a-number\"\n"
            "field \"m_Weights\" F32 2 \"0.125\" \"0.875\"\nend\n";
        if (!writeTextFile(malformedNumberPath, malformedNumber) ||
            KLS_Level::loadFromFile(nullptr, 45, malformedNumberPath, destination, error) ||
            destination.get() != originalOutput || destination->getName() != "Existing Output")
            { return fail("invalid reflected values reject load without replacing an existing level output"); }

        const auto unverifiedTerrainPath = root / "unverified-terrain.klslevel";
        const std::string unverifiedTerrainFile =
            "KLS_LEVEL 1\nname \"Broken\"\nentities 1\nentity \"Terrain\" 1\n"
            "component \"KLSC_Terrain\" 1 9\n"
            "field \"m_HeightmapAsset.High\" U64 1 \"1\"\n"
            "field \"m_HeightmapAsset.Low\" U64 1 \"2\"\n"
            "field \"m_MaterialAsset.High\" U64 1 \"0\"\n"
            "field \"m_MaterialAsset.Low\" U64 1 \"0\"\n"
            "field \"m_WorldSizeX\" F32 1 \"256\"\n"
            "field \"m_WorldSizeZ\" F32 1 \"256\"\n"
            "field \"m_HeightScale\" F32 1 \"32\"\n"
            "field \"m_PatchWorldSize\" F32 1 \"64\"\n"
            "field \"m_Enabled\" U32 1 \"1\"\nend\n";
        if (!writeTextFile(unverifiedTerrainPath, unverifiedTerrainFile) ||
            KLS_Level::loadFromFile(nullptr, 48, unverifiedTerrainPath, destination, error) ||
            destination.get() != originalOutput || destination->getName() != "Existing Output")
            { return fail("terrain load rejects unverified asset references without replacing an existing level output"); }

        const auto unsupportedVersionPath = root / "unsupported-version.klslevel";
        if (!writeTextFile(unsupportedVersionPath, "KLS_LEVEL 99\n") ||
            KLS_Level::loadFromFile(nullptr, 46, unsupportedVersionPath, destination, error) ||
            destination.get() != originalOutput)
            { return fail("unsupported level version rejects load without replacing an existing level output"); }

        const auto trailingDataPath = root / "trailing-data.klslevel";
        if (!writeTextFile(trailingDataPath, validBytes + "unexpected trailing data\n") ||
            KLS_Level::loadFromFile(nullptr, 47, trailingDataPath, destination, error) ||
            destination.get() != originalOutput)
            { return fail("level loader rejects trailing data without replacing an existing level output"); }

        std::string invalidUtf8LevelFile = "KLS_LEVEL 1\nname \"";
        invalidUtf8LevelFile.push_back(static_cast<char>(0xff));
        invalidUtf8LevelFile += "\"\nentities 0\nend\n";
        const auto invalidUtf8LevelPath = root / "invalid-utf8-level.klslevel";
        if (!writeTextFile(invalidUtf8LevelPath, invalidUtf8LevelFile) ||
            KLS_Level::loadFromFile(nullptr, 49, invalidUtf8LevelPath, destination, error) ||
            destination.get() != originalOutput || error.find("UTF-8") == std::string::npos)
            { return fail("level loader rejects invalid UTF-8 level names without replacing output"); }

        std::string invalidUtf8EntityFile =
            "KLS_LEVEL 1\nname \"Valid Level\"\nentities 1\nentity \"";
        invalidUtf8EntityFile.push_back(static_cast<char>(0xff));
        invalidUtf8EntityFile += "\" 0\nend\n";
        const auto invalidUtf8EntityPath = root / "invalid-utf8-entity.klslevel";
        if (!writeTextFile(invalidUtf8EntityPath, invalidUtf8EntityFile) ||
            KLS_Level::loadFromFile(nullptr, 50, invalidUtf8EntityPath, destination, error) ||
            destination.get() != originalOutput || error.find("UTF-8") == std::string::npos)
            { return fail("level loader rejects invalid UTF-8 entity names without replacing output"); }

        std::string invalidUtf8ComponentFile =
            "KLS_LEVEL 1\nname \"Valid Level\"\nentities 1\nentity \"Entity\" 1\ncomponent \"";
        invalidUtf8ComponentFile.push_back(static_cast<char>(0xff));
        invalidUtf8ComponentFile += "\" 1 0\nend\n";
        const auto invalidUtf8ComponentPath = root / "invalid-utf8-component.klslevel";
        if (!writeTextFile(invalidUtf8ComponentPath, invalidUtf8ComponentFile) ||
            KLS_Level::loadFromFile(nullptr, 51, invalidUtf8ComponentPath, destination, error) ||
            destination.get() != originalOutput || error.find("UTF-8") == std::string::npos)
            { return fail("level loader rejects invalid UTF-8 component names without replacing output"); }

        std::string invalidUtf8FieldFile =
            "KLS_LEVEL 1\nname \"Valid Level\"\nentities 1\nentity \"Entity\" 1\n"
            "component \"CoreValidation::Persisted\" 1 1\nfield \"";
        invalidUtf8FieldFile.push_back(static_cast<char>(0xff));
        invalidUtf8FieldFile += "\" U32 1 \"7\"\nend\n";
        const auto invalidUtf8FieldPath = root / "invalid-utf8-field.klslevel";
        if (!writeTextFile(invalidUtf8FieldPath, invalidUtf8FieldFile) ||
            KLS_Level::loadFromFile(nullptr, 52, invalidUtf8FieldPath, destination, error) ||
            destination.get() != originalOutput || error.find("UTF-8") == std::string::npos)
            { return fail("level loader rejects invalid UTF-8 reflected field names without replacing output"); }
        return true;
    }

    bool validateFrameGraphStoreOps()
    {
        using Graph = KLS_FrameGraph;
        const auto compileCase = [](Graph::StoreOp store, bool readAfterWrite, bool loadAfterWrite)
        {
            Graph graph;
            const auto backbuffer = graph.importBackbuffer(1);
            auto color = Graph::ResourceHandle{};
            auto depth = Graph::ResourceHandle{};
            std::string error;
            if (!graph.addPass("Backbuffer", [&](Graph::PassBuilder& builder, std::string&)
                {
                    return builder.write(backbuffer, Graph::LoadOp::CLEAR);
                }, [](KLS_RenderPassContext&, std::string&) { return true; }, error)) { return false; }
            if (!graph.addPass("Offscreen", [&](Graph::PassBuilder& builder, std::string&)
                {
                    color = builder.createTransientColor("Color");
                    depth = builder.createTransientDepth(color, "Depth");
                    return color.isValid() && depth.isValid() && builder.write(color, Graph::LoadOp::CLEAR, store) &&
                        builder.writeDepth(depth, Graph::LoadOp::CLEAR, store);
                }, [](KLS_RenderPassContext&, std::string&) { return true; }, error)) { return false; }
            if (readAfterWrite && !graph.addPass("Read", [&](Graph::PassBuilder& builder, std::string&)
                {
                    return builder.read(color);
                }, [](KLS_RenderPassContext&, std::string&) { return true; }, error)) { return false; }
            if (loadAfterWrite && !graph.addPass("Load", [&](Graph::PassBuilder& builder, std::string&)
                {
                    return builder.write(color, Graph::LoadOp::LOAD) && builder.writeDepth(depth, Graph::LoadOp::LOAD);
                }, [](KLS_RenderPassContext&, std::string&) { return true; }, error)) { return false; }
            return graph.addPresentPass(backbuffer) && graph.compile(error);
        };
        if (!compileCase(Graph::StoreOp::STORE, true, false)) { return fail("frame graph preserves stored contents for later reads"); }
        if (compileCase(Graph::StoreOp::DONT_CARE, true, false)) { return fail("frame graph rejects reads after discarded stores"); }
        if (compileCase(Graph::StoreOp::DONT_CARE, false, true)) { return fail("frame graph rejects LOAD after discarded stores"); }
        return true;
    }

    bool validateFrameGraphDependenciesAndAccess()
    {
        using Graph = KLS_FrameGraph;
        Graph graph;
        const auto backbuffer = graph.importBackbuffer(1);
        Graph::ResourceHandle color;
        Graph::ResourceHandle depth;
        std::string error;
        if (!graph.addPass("Write Target", [&](Graph::PassBuilder& builder, std::string&)
            {
                color = builder.createTransientColor("Dependency Color");
                depth = builder.createTransientDepth(color, "Dependency Depth");
                return color.isValid() && depth.isValid() && builder.write(color, Graph::LoadOp::CLEAR) &&
                    builder.writeDepth(depth, Graph::LoadOp::CLEAR);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !graph.addPass("Sample Target", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.read(color);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !graph.addPass("Write Backbuffer", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.write(backbuffer, Graph::LoadOp::CLEAR);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !graph.addPresentPass(backbuffer) || !graph.compile(error))
        {
            return fail("frame graph compiles declared write/read dependencies");
        }
        if (graph.getPassCount() != 4 || graph.getPass(0)->m_Name != "Write Target" ||
            graph.getPass(1)->m_Name != "Sample Target" || graph.getPass(3)->m_Type != Graph::PassType::PRESENT)
        {
            return fail("frame graph executes declared dependencies before present");
        }
        const bool targetSamplingTransition = std::any_of(graph.getTransitions().begin(), graph.getTransitions().end(),
            [color](const Graph::Transition& transition)
            {
                return transition.m_Resource == color && transition.m_Before == Graph::ResourceState::COLOR_ATTACHMENT &&
                    transition.m_After == Graph::ResourceState::SHADER_READ;
            });
        if (!targetSamplingTransition) { return fail("frame graph emits the offscreen sampling transition"); }

        Graph invalidRead;
        const auto invalidBackbuffer = invalidRead.importBackbuffer(2);
        const auto unwritten = invalidRead.createTransientColor("Unwritten");
        if (!invalidRead.addPass("Read Unwritten", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.read(unwritten);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !invalidRead.addPass("Write Backbuffer", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.write(invalidBackbuffer, Graph::LoadOp::CLEAR);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !invalidRead.addPresentPass(invalidBackbuffer))
        {
            return fail("frame graph accepts registration of invalid-read test graph");
        }
        if (invalidRead.compile(error)) { return fail("frame graph rejects reads before first write"); }
        invalidRead.reset();
        const auto rebuiltBackbuffer = invalidRead.importBackbuffer(4);
        if (!invalidRead.addPass("Rebuilt Backbuffer", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.write(rebuiltBackbuffer, Graph::LoadOp::CLEAR);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !invalidRead.addPresentPass(rebuiltBackbuffer) || !invalidRead.compile(error))
        {
            return fail("frame graph resets after compile failure and rebuilds successfully");
        }

        Graph invalidAccess;
        const auto accessBackbuffer = invalidAccess.importBackbuffer(3);
        if (!invalidAccess.addPass("Invalid Depth Access", [&](Graph::PassBuilder& builder, std::string&)
            {
                return builder.writeDepth(accessBackbuffer, Graph::LoadOp::CLEAR);
            }, [](KLS_RenderPassContext&, std::string&) { return true; }, error) ||
            !invalidAccess.addPresentPass(accessBackbuffer))
        {
            return fail("frame graph accepts registration of invalid-access test graph");
        }
        if (invalidAccess.compile(error)) { return fail("frame graph rejects undeclared resource access"); }
        return true;
    }

    class FailingSystem final : public KLS_System
    {
    public:
        FailingSystem() : KLS_System(nullptr) {}
        const char* getName() const noexcept override { return "Injected Failure"; }
        bool update(const KLS_SystemUpdateContext&, std::string& error) override
        {
            error = "injected update failure";
            return false;
        }
    };

    class CountingSystem final : public KLS_System
    {
    public:
        CountingSystem(const char* name, int& calls) : KLS_System(nullptr), m_Name(name), m_Calls(calls) {}
        const char* getName() const noexcept override { return m_Name; }
        bool update(const KLS_SystemUpdateContext&, std::string&) override { ++m_Calls; return true; }
    private:
        const char* m_Name;
        int& m_Calls;
    };

    struct ValidationRenderPacket final { int m_Value = 0; };

    class ValidationPacketProducer final : public KLS_RenderPreparationSystem
    {
    public:
        explicit ValidationPacketProducer(std::string name = "Validation Packet Producer", bool append = false)
            : KLS_RenderPreparationSystem(nullptr), m_Name(std::move(name)), m_Append(append) {}
        const char* getName() const noexcept override { return m_Name.c_str(); }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        {
            if (m_Append) contract.appends<ValidationRenderPacket>();
            else contract.produces<ValidationRenderPacket>();
        }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string&) override
        { output.emplace<ValidationRenderPacket>(ValidationRenderPacket{ 73 }); return true; }
    private:
        std::string m_Name;
        bool m_Append;
    };

    class ValidationFallback final : public KLS_RenderPreparationSystem
    {
    public:
        ValidationFallback() : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return "Validation Fallback"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override
        { contract.fallbackProduces<ValidationRenderPacket>(); }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& output, std::string&) override
        { ++m_Calls; output.emplace<ValidationRenderPacket>(ValidationRenderPacket{ 19 }); return true; }
        int m_Calls = 0;
    };

    class ValidationPacketConsumer final : public KLS_RenderPreparationSystem
    {
    public:
        ValidationPacketConsumer() : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return "Validation Packet Consumer"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override { contract.require<ValidationRenderPacket>(); }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& input, std::string&) override
        {
            const auto packets = input.get<ValidationRenderPacket>();
            m_InputCount = packets.size();
            m_Value = packets.empty() ? 0 : packets.front().m_Value;
            return true;
        }
        std::size_t m_InputCount = 0;
        int m_Value = 0;
    };

    class ValidationOptionalPacketSystem final : public KLS_RenderPreparationSystem
    {
    public:
        ValidationOptionalPacketSystem() : KLS_RenderPreparationSystem(nullptr) {}
        const char* getName() const noexcept override { return "Validation Optional Packet"; }
        void describeDataflow(KLS_RenderSystemDataContract& contract) const override { contract.optional<ValidationRenderPacket>(); }
        bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData& input, std::string&) override
        { m_InputCount = input.get<ValidationRenderPacket>().size(); return true; }
        std::size_t m_InputCount = 0;
    };

    class ValidationUpdateProducer final : public KLS_System
    {
    public:
        ValidationUpdateProducer() : KLS_System(nullptr) {}
        const char* getName() const noexcept override { return "Update Producer"; }
        void describeDataflow(KLS_RenderSystemDataContract& c) const override { c.produces<ValidationRenderPacket>(); }
        bool update(const KLS_SystemUpdateContext& frame, std::string&) override
        { frame.m_Data->emplace<ValidationRenderPacket>(ValidationRenderPacket{ 42 }); return true; }
    };

    class ValidationUpdateConsumer final : public KLS_System
    {
    public:
        ValidationUpdateConsumer() : KLS_System(nullptr) {}
        const char* getName() const noexcept override { return "Update Consumer"; }
        void describeDataflow(KLS_RenderSystemDataContract& c) const override { c.require<ValidationRenderPacket>(); }
        bool update(const KLS_SystemUpdateContext& frame, std::string&) override
        {
            const auto packets = frame.m_Data->get<ValidationRenderPacket>();
            if (packets.size() != 1 || packets.front().m_Value != 42) return false;
            ++m_Calls;
            return true;
        }
        int m_Calls = 0;
    };

    class ValidationFixedSystem final : public KLS_System
    {
    public:
        ValidationFixedSystem(const char* name, std::vector<std::string>& calls) : KLS_System(nullptr), m_Name(name), m_Calls(calls) {}
        const char* getName() const noexcept override { return m_Name; }
        bool update(const KLS_SystemUpdateContext& context, std::string& error) override
        {
            if (context.m_DeltaSeconds != 0.05) { error = "Unexpected fixed delta"; return false; }
            m_Calls.emplace_back(m_Name);
            return true;
        }
    private:
        const char* m_Name;
        std::vector<std::string>& m_Calls;
    };

    bool validateDiagnostics()
    {
        KLS_Diagnostics diagnostics;
        const auto metric = diagnostics.registerMetric("Validation", "Duration", KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
        if (!metric || metric != diagnostics.registerMetric("Validation", "Duration", KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU))
            return fail("diagnostic metric identity");
        diagnostics.record(metric, 1);
        if (diagnostics.snapshot().m_Metrics.front().m_Count != 0) return fail("basic mode skips timing");
        diagnostics.setLevel(KLS_DiagnosticLevel::TIMING);
        for (int i = 1; i <= 100; ++i) diagnostics.record(metric, i, 42);
        const auto provider = diagnostics.addProvider([](KLS_DiagnosticSnapshot& snapshot)
        { KLS_DiagnosticSystem system; system.m_Name = "Probe"; snapshot.m_Systems.push_back(system); });
        diagnostics.event(KLS_DiagnosticSeverity::Info, "Validation", "Event", 42);
        auto snapshot = diagnostics.snapshot();
        if (snapshot.m_Metrics.size() != 1 || snapshot.m_Metrics[0].m_Count != 100 ||
            snapshot.m_Metrics[0].m_P95 != 95 || snapshot.m_Metrics[0].m_Frame != 42 ||
            snapshot.m_Systems.size() != 1 || snapshot.m_Events.size() != 1) return fail("diagnostic snapshot");
        diagnostics.removeProvider(provider);
        diagnostics.resetMetrics("Validation");
        if (diagnostics.snapshot().m_Metrics[0].m_Count != 0 || !diagnostics.snapshot().m_Systems.empty())
            return fail("diagnostic reset and provider removal");
        KLS_SystemManager systems;
        systems.bindDiagnostics(&diagnostics);
        const auto systemProvider = diagnostics.addProvider([&systems](KLS_DiagnosticSnapshot& result)
        { systems.appendDiagnostics(result); });
        int calls = 0;
        std::string error;
        if (!systems.addSystem(std::make_shared<CountingSystem>("Diagnostic probe", calls), error) ||
            !systems.update({ 43, 0.01 }, error)) return false;
        snapshot = diagnostics.snapshot();
        if (calls != 1 || snapshot.m_Systems.size() != 1 || snapshot.m_Systems[0].m_Executions != 1 ||
            !snapshot.m_Systems[0].m_TimingMetric) return fail("system diagnostic integration");
        if (!systems.requestSystemEnabled("Diagnostic probe", false, error)) return false;
        systems.applyPendingChanges();
        if (!systems.update({ 44, 0.01 }, error)) return false;
        snapshot = diagnostics.snapshot();
        if (snapshot.m_Systems[0].m_State != "Off" || snapshot.m_Systems[0].m_Skips != 1)
            return fail("system diagnostic skip");
        diagnostics.removeProvider(systemProvider);
        KLS_SystemManager graphSystems;
        if (!graphSystems.addSystem(std::make_shared<ValidationUpdateConsumer>(), error) ||
            !graphSystems.addSystem(std::make_shared<ValidationUpdateProducer>(), error)) return false;
        KLS_DiagnosticSnapshot graph;
        graphSystems.appendDiagnostics(graph);
        if (graph.m_Links.size() != 1 || !graph.m_Links[0].m_Active ||
            graph.m_Systems[graph.m_Links[0].m_FromSystem].m_Name != "Update Producer" ||
            graph.m_Systems[graph.m_Links[0].m_ToSystem].m_Name != "Update Consumer")
            return fail("diagnostic graph links");
        graphSystems.bindDiagnostics(&diagnostics);
        diagnostics.setLevel(KLS_DiagnosticLevel::DETAILED);
        if (!graphSystems.update({ 45, 0.01 }, error) || !graphSystems.update({ 45, 0.01 }, error)) return false;
        KLS_DiagnosticSnapshot observed;
        graphSystems.appendDiagnostics(observed);
        if (observed.m_Links.size() != 1 || !observed.m_Links[0].m_Id ||
            observed.m_Links[0].m_Id != graph.m_Links[0].m_Id || !observed.m_Links[0].m_HasSample ||
            observed.m_Links[0].m_Frame != 45 || observed.m_Links[0].m_Count != 2)
            return fail("diagnostic packet trace");
        const auto& consumer = observed.m_Systems[observed.m_Links[0].m_ToSystem];
        if (!consumer.m_Id || consumer.m_LastExecution.m_Calls != 2 ||
            consumer.m_LastExecution.m_Inputs.size() != 1 || consumer.m_LastExecution.m_Inputs[0].m_Count != 2)
            return fail("diagnostic consumer trace");
        if (!graphSystems.requestSystemEnabled("Update Producer", false, error)) return false;
        graphSystems.applyPendingChanges();
        if (!graphSystems.update({ 46, 0.01 }, error)) return false;
        KLS_DiagnosticSnapshot skipped;
        graphSystems.appendDiagnostics(skipped);
        if (skipped.m_Systems[skipped.m_Links[0].m_ToSystem].m_LastExecution.m_Status !=
            KLS_DiagnosticExecutionStatus::MissingInput)
            return fail("diagnostic missing input trace");
        diagnostics.setLevel(KLS_DiagnosticLevel::OFF);
        diagnostics.record(metric, 5);
        if (!diagnostics.snapshot().m_Metrics.empty()) return fail("diagnostics off");
        return true;
    }

    bool validateFixedSystems()
    {
        KLS_SystemManager manager;
        std::vector<std::string> calls;
        std::string error;
        auto first = std::make_shared<ValidationFixedSystem>("First", calls);
        auto second = std::make_shared<ValidationFixedSystem>("Second", calls);
        if (!manager.setFixedStepSeconds(0.05) || manager.setFixedStepSeconds(0.0)) return fail("fixed step configuration");
        if (!manager.addSystem(second, KLS_SystemPhase::FIXED_UPDATE, error, { "First" }) ||
            !manager.addSystem(first, KLS_SystemPhase::FIXED_UPDATE, error)) return false;
        if (manager.getSystemCount(KLS_SystemPhase::FIXED_UPDATE) != 2 ||
            manager.getSystemCount(KLS_SystemPhase::UPDATE) != 0) return fail("fixed system counts");
        if (!manager.update({ 1, 0.12 }, error) ||
            calls != std::vector<std::string>{ "First", "Second", "First", "Second" }) return fail("fixed step ordering");
        if (!manager.requestSystemEnabled(KLS_SystemPhase::FIXED_UPDATE, "First", false, error)) return false;
        manager.applyPendingChanges();
        calls.clear();
        if (!manager.update({ 2, 0.031 }, error) || calls != std::vector<std::string>{ "Second" })
            return fail("fixed step remainder and toggle");
        return true;
    }

    bool validateSimulationPackets()
    {
        KLS_SystemManager manager;
        std::string error;
        auto producer = std::make_shared<ValidationUpdateProducer>();
        auto consumer = std::make_shared<ValidationUpdateConsumer>();
        if (!manager.addSystem(consumer, error) || !manager.addSystem(producer, error) ||
            !manager.update({}, error) || consumer->m_Calls != 1) return fail("simulation packets order independently of registration");
        if (!manager.requestSystemEnabled(producer->getName(), false, error)) return false;
        manager.applyPendingChanges();
        if (!manager.update({}, error) || consumer->m_Calls != 1) return fail("disabled producer suspends consumer");
        if (!manager.requestRemoveSystem(KLS_SystemPhase::UPDATE, producer->getName())) return false;
        manager.applyPendingChanges();
        if (!manager.update({}, error) || consumer->m_Calls != 1) return fail("removed producer suspends consumer");
        if (!manager.requestAddSystem(producer, KLS_SystemPhase::UPDATE)) return false;
        manager.applyPendingChanges();
        if (!manager.update({}, error) || consumer->m_Calls != 2) return fail("readded producer restores consumer");
        return true;
    }

    bool validateSystemOwnerReplacement()
    {
        KLS_SystemManager systems;
        std::string error;
        int firstCalls = 0, secondCalls = 0, dependentCalls = 0;
        auto first = std::make_shared<CountingSystem>("Owner First", firstCalls);
        auto second = std::make_shared<CountingSystem>("Owner Second", secondCalls);
        if (!systems.requestReplaceSystemOwner("Validation Level", { { first, KLS_SystemPhase::UPDATE, {} } }) || systems.getSystemCount() != 0)
            { return fail("owner replacement remains queued until a frame boundary"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || firstCalls != 1) { return fail("owner replacement activates the validated system set"); }
        if (!systems.requestReplaceSystemOwner("Validation Level", { { second, KLS_SystemPhase::UPDATE, {} } }))
            { return fail("queue replacement of an active owner set"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || firstCalls != 1 || secondCalls != 1)
            { return fail("owner replacement removes the previous set and runs the replacement"); }
        if (!systems.requestReplaceSystemOwner("Validation Level", { { nullptr, KLS_SystemPhase::UPDATE, {} } }))
            { return fail("queue invalid owner replacement"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || secondCalls != 2 || systems.getSystemCount() != 1)
            { return fail("invalid owner replacement preserves the active set"); }
        if (!systems.addSystem(std::make_shared<CountingSystem>("Owner Dependent", dependentCalls),
            KLS_SystemPhase::UPDATE, error, { "Owner Second" }))
            { return fail("register surviving system dependent on active owner"); }
        if (!systems.requestReplaceSystemOwner("Validation Level", {})) { return fail("queue owner removal"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || secondCalls != 2 || dependentCalls != 1 || systems.getSystemCount() != 1)
            { return fail("owner removal permits surviving ordering-only systems"); }
        int newCalls = 0;
        auto sameName = std::make_shared<CountingSystem>("Owner Second", newCalls);
        if (!systems.requestReplaceSystemOwner("Validation Level", { { sameName, KLS_SystemPhase::UPDATE, {} } }))
            { return fail("queue replacement with a surviving dependent"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || newCalls != 1 || dependentCalls != 2)
            { return fail("replacement is ordered before a surviving dependent"); }
        auto cycleFirst = std::make_shared<CountingSystem>("Cycle First", newCalls);
        auto cycleSecond = std::make_shared<CountingSystem>("Cycle Second", newCalls);
        if (!systems.requestReplaceSystemOwner("Validation Level", {
            { cycleFirst, KLS_SystemPhase::UPDATE, { "Cycle Second" } },
            { cycleSecond, KLS_SystemPhase::UPDATE, { "Cycle First" } } }))
            { return fail("queue cyclic simulation set"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || newCalls != 2 || dependentCalls != 3)
            { return fail("cyclic simulation replacement preserves active systems"); }
        return true;
    }

    bool validateRenderPreparationContracts()
    {
        std::string error;
        KLS_RenderPreparationGraph missing;
        if (!missing.addNode(std::make_shared<ValidationPacketConsumer>(), KLS_RenderPreparationScope::SCENE, error) || !missing.validate(error))
            { return fail("render graph accepts a dormant required consumer"); }
        KLS_RenderPreparationGraph optional;
        auto optionalSystem = std::make_shared<ValidationOptionalPacketSystem>();
        KLS_RenderData optionalData;
        if (!optional.addNode(optionalSystem, KLS_RenderPreparationScope::SCENE, error) || !optional.validate(error) ||
            !optional.prepareScene({}, optionalData, error) || optionalSystem->m_InputCount != 0)
            { return fail("render graph accepts an absent optional packet"); }

        KLS_RenderPreparationGraph graph;
        auto producer = std::make_shared<ValidationPacketProducer>();
        auto consumer = std::make_shared<ValidationPacketConsumer>();
        if (!graph.addNode(producer, KLS_RenderPreparationScope::SCENE, error) ||
            !graph.addNode(consumer, KLS_RenderPreparationScope::VIEW, error) || !graph.validate(error))
            { return fail("render graph validates scene-to-view packet flow"); }
        KLS_RenderData scene, view;
        if (!graph.prepareScene({}, scene, error) || scene.count<ValidationRenderPacket>() != 1)
            { return fail("scene producer publishes its declared packet"); }
        scene.seal();
        if (!view.setParent(&scene) || !graph.prepareView({}, view, error) || consumer->m_InputCount != 1 || consumer->m_Value != 73)
            { return fail("view consumer reads the sealed scene packet"); }
        if (!graph.requestNodeEnabled(KLS_RenderPreparationScope::SCENE, producer->getName(), false, error))
            { return fail("queue disabling scene producer"); }
        graph.applyPendingChanges();
        scene.clear(); view.clear();
        if (!graph.prepareScene({}, scene, error) || !scene.hasChannel<ValidationRenderPacket>() || scene.count<ValidationRenderPacket>() != 0)
            { return fail("disabled producer publishes an empty fresh channel"); }
        scene.seal();
        if (!view.setParent(&scene) || !graph.prepareView({}, view, error) || consumer->m_InputCount != 1 || consumer->m_Value != 73 || scene.isAvailable<ValidationRenderPacket>())
            { return fail("required consumer is skipped after producer is disabled"); }
        return true;
    }

    bool validateFallbackLifecycle()
    {
        using Scope = KLS_RenderPreparationScope;
        std::string error;
        KLS_RenderPreparationGraph graph;
        auto primary = std::make_shared<ValidationPacketProducer>();
        auto fallback = std::make_shared<ValidationFallback>();
        auto consumer = std::make_shared<ValidationPacketConsumer>();
        if (!graph.addNode(fallback, Scope::SCENE, error) ||
            !graph.addNode(consumer, Scope::VIEW, error) ||
            !graph.addNode(primary, Scope::SCENE, error) || !graph.validate(error))
            return fail("fallback graph validates independent registration order");
        KLS_RenderData scene, view;
        if (!graph.prepareScene({}, scene, error) || fallback->m_Calls != 0 ||
            !scene.isAvailable<ValidationRenderPacket>()) return fail("primary wins over fallback");
        if (!graph.requestNodeEnabled(Scope::SCENE, primary->getName(), false, error)) return false;
        graph.applyPendingChanges();
        scene.clear(); view.clear();
        if (!graph.prepareScene({}, scene, error) || fallback->m_Calls != 1) return fail("fallback runs when primary disabled");
        scene.seal();
        if (!view.setParent(&scene) || !graph.prepareView({}, view, error) || consumer->m_Value != 19)
            return fail("consumer receives fallback packet");
        if (!graph.requestNodeEnabled(Scope::SCENE, primary->getName(), true, error)) return false;
        graph.applyPendingChanges(); scene.clear();
        if (!graph.prepareScene({}, scene, error) || fallback->m_Calls != 1 ||
            scene.get<ValidationRenderPacket>().front().m_Value != 73) return fail("primary resumes without stale data");
        return true;
    }

    bool validateRenderGraphOrdering()
    {
        using Scope = KLS_RenderPreparationScope;
        std::string error;
        KLS_RenderPreparationGraph duplicate;
        if (!duplicate.addNode(std::make_shared<ValidationPacketProducer>("First"), Scope::SCENE, error) ||
            !duplicate.addNode(std::make_shared<ValidationPacketProducer>("Second"), Scope::SCENE, error) ||
            duplicate.validate(error))
            { return fail("render graph rejects duplicate single producers"); }

        KLS_RenderPreparationGraph append;
        if (!append.addNode(std::make_shared<ValidationPacketProducer>("First", true), Scope::SCENE, error) ||
            !append.addNode(std::make_shared<ValidationPacketProducer>("Second", true), Scope::SCENE, error) ||
            !append.addNode(std::make_shared<ValidationPacketConsumer>(), Scope::SCENE, error) ||
            !append.validate(error))
            { return fail("render graph accepts explicit append producers"); }
        KLS_RenderData data;
        if (!append.prepareScene({}, data, error) || data.count<ValidationRenderPacket>() != 2)
            { return fail("append producers contribute to the same channel"); }

        KLS_RenderPreparationGraph cycle;
        if (!cycle.addNode(std::make_shared<ValidationOptionalPacketSystem>(), Scope::SCENE, error, { "Cycle Peer" }) ||
            !cycle.addNode(std::make_shared<ValidationPacketProducer>("Cycle Peer"), Scope::SCENE, error, { "Validation Optional Packet" }) ||
            cycle.validate(error))
            { return fail("render graph rejects dependency cycles"); }

        KLS_RenderPreparationGraph invalidScope;
        if (!invalidScope.addNode(std::make_shared<ValidationPacketProducer>(), Scope::VIEW, error) ||
            !invalidScope.addNode(std::make_shared<ValidationPacketConsumer>(), Scope::SCENE, error) ||
            invalidScope.validate(error))
            { return fail("scene preparation cannot consume view-only packets"); }
        return true;
    }

    bool validateMeshVisibilityBounds()
    {
        KLS_RenderData scene;
        KLS_Bounds3 bounds;
        bounds.m_Min = { 99.5f, -0.5f, -0.5f };
        bounds.m_Max = { 100.5f, 0.5f, 0.5f };
        bounds.m_IsValid = true;
        KLSC_Transform nearTransform;
        nearTransform.m_Translation = { -100.0f, 0.0f, 0.0f };
        KLSC_Transform farTransform;
        scene.emplace<KLS_MeshCullCandidate>(KLS_MeshRenderItem{ {}, {}, {}, {}, nearTransform, 0, 0 }, bounds);
        scene.emplace<KLS_MeshCullCandidate>(KLS_MeshRenderItem{ {}, {}, {}, {}, farTransform, 0, 0 }, bounds);
        scene.emplace<KLS_MeshCullCandidate>(KLS_MeshRenderItem{ {}, {}, {}, {}, farTransform, 0, 0 }, KLS_Bounds3{});
        scene.seal();

        KLS_MeshVisibilitySystem visibility(nullptr, KLS_MeshVisibilityMode::DISTANCE, 10.0f);
        KLS_RenderFrameContext frame;
        frame.m_View.m_ViewId = 1;
        KLS_RenderData view;
        std::string error;
        if (!view.setParent(&scene) || !visibility.prepareRender(frame, view, error))
            { return fail("distance visibility preparation"); }
        auto visible = view.get<KLS_VisibleMeshCullCandidate>();
        const auto candidates = scene.get<KLS_MeshCullCandidate>();
        if (visible.size() != 2 || visible[0].m_Item != &candidates[0] || visible[1].m_Item != &candidates[2])
            { return fail("distance culling uses transformed bounds center and retains unknown bounds"); }

        if (!visibility.requestMode(KLS_MeshVisibilityMode::NONE, 10.0f))
            { return fail("queue no-culling mode"); }
        visibility.commitPendingConfiguration();
        view.clear();
        frame.m_View.m_ViewId = 2;
        if (!view.setParent(&scene) || !visibility.prepareRender(frame, view, error) ||
            view.count<KLS_VisibleMeshCullCandidate>() != 3)
            { return fail("second view receives all candidates with culling disabled"); }

        if (!visibility.requestMode(KLS_MeshVisibilityMode::FRUSTUM, 10.0f))
            { return fail("queue frustum mode"); }
        visibility.commitPendingConfiguration();
        view.clear();
        frame.m_View.m_ViewMatrix[12] = -100.0f;
        if (!view.setParent(&scene) || !visibility.prepareRender(frame, view, error))
            { return fail("prepare translated frustum"); }
        visible = view.get<KLS_VisibleMeshCullCandidate>();
        if (visible.size() != 2 || visible[0].m_Item != &candidates[1] || visible[1].m_Item != &candidates[2])
            { return fail("frustum culling follows the view and retains unknown bounds"); }

        view.clear();
        frame.m_View.m_ViewMatrix = {};
        if (!view.setParent(&scene) || !visibility.prepareRender(frame, view, error) ||
            view.count<KLS_VisibleMeshCullCandidate>() != 3)
            { return fail("invalid frustum conservatively retains all candidates"); }
        return true;
    }

    bool validateVisibilityRuntimeChanges()
    {
        KLS_MeshVisibilitySystem visibility(nullptr, KLS_MeshVisibilityMode::NONE, 1.0f);
        KLS_Bounds3 bounds;
        bounds.m_Min = { -0.1f, -0.1f, -0.1f };
        bounds.m_Max = { 0.1f, 0.1f, 0.1f };
        bounds.m_IsValid = true;
        std::string error;
        const KLS_MeshVisibilityMode modes[] = {
            KLS_MeshVisibilityMode::NONE, KLS_MeshVisibilityMode::DISTANCE,
            KLS_MeshVisibilityMode::FRUSTUM, KLS_MeshVisibilityMode::DISTANCE_AND_FRUSTUM
        };
        for (unsigned frameIndex = 0; frameIndex < 16; ++frameIndex)
        {
            KLS_RenderData scene;
            KLSC_Transform nearTransform;
            nearTransform.m_Translation = { 0.0f, 0.0f, 0.5f };
            KLSC_Transform farTransform;
            farTransform.m_Translation = { 5.0f, 0.0f, 0.5f };
            if (frameIndex % 2) std::swap(nearTransform, farTransform);
            scene.emplace<KLS_MeshCullCandidate>(KLS_MeshRenderItem{ {}, {}, {}, {}, nearTransform, 0, 0 }, bounds);
            if (frameIndex % 4 != 3)
                scene.emplace<KLS_MeshCullCandidate>(KLS_MeshRenderItem{ {}, {}, {}, {}, farTransform, 0, 0 }, bounds);
            scene.seal();
            if (!visibility.requestMode(modes[frameIndex % 4], 1.0f)) return fail("queue visibility mode");
            visibility.commitPendingConfiguration();
            const auto candidates = scene.get<KLS_MeshCullCandidate>();
            for (unsigned viewIndex = 0; viewIndex < 2; ++viewIndex)
            {
                KLS_RenderFrameContext frame;
                frame.m_FrameIndex = frameIndex;
                frame.m_View.m_ViewId = viewIndex + 1;
                frame.m_View.m_CameraPosition[0] = viewIndex ? 5.0f : 0.0f;
                frame.m_View.m_ViewMatrix[12] = viewIndex ? -5.0f : 0.0f;
                KLS_RenderData view;
                if (!view.setParent(&scene) || !visibility.prepareRender(frame, view, error))
                    return fail("prepare independent visibility views");
                const auto visible = view.get<KLS_VisibleMeshCullCandidate>();
                std::size_t expected = 0;
                for (const auto& candidate : candidates)
                {
                    const bool shouldRender = frameIndex % 4 == 0 ||
                        candidate.m_Source.m_Transform.m_Translation[0] == frame.m_View.m_CameraPosition[0];
                    if (shouldRender)
                    {
                        if (expected >= visible.size() || visible[expected].m_Item != &candidate)
                            return fail("visibility mode follows moved candidates and camera");
                        ++expected;
                    }
                }
                if (expected != visible.size()) return fail("visibility contains no stale candidates");
            }
        }
        return true;
    }

    class ValidationRenderer final : public KLS_RendererModule
    {
    public:
        explicit ValidationRenderer(std::string name, std::vector<std::string> dependencies = {})
            : m_Name(std::move(name)), m_Dependencies(std::move(dependencies)) {}
        const char* getName() const noexcept override { return m_Name.c_str(); }
        std::vector<std::string> getDependencies() const override { return m_Dependencies; }
        bool addPasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph&, std::string&) override { return true; }
    private:
        std::string m_Name;
        std::vector<std::string> m_Dependencies;
    };

    bool validateCrossExecutorOwnerSet()
    {
        KLS_SystemManager manager;
        KLS_RenderPreparationGraph preparation;
        KLS_RenderPipeline pipeline;
        manager.bindRenderManagers(&preparation, &pipeline);
        std::string error;
        int originalCalls = 0, replacementCalls = 0;
        auto original = std::make_shared<CountingSystem>("Original", originalCalls);
        auto replacement = std::make_shared<CountingSystem>("Replacement", replacementCalls);
        auto producer = std::make_shared<ValidationPacketProducer>();
        auto renderer = std::make_shared<ValidationRenderer>("Original Renderer");
        if (!manager.requestReplaceOwnerSet("Level", { { original, KLS_SystemPhase::UPDATE, {} } },
            { { producer, KLS_RenderPreparationScope::SCENE, {} } }, { renderer }))
            { return fail("queue coordinated owner set"); }
        manager.applyPendingChanges();
        if (!manager.update({}, error) || originalCalls != 1 || preparation.nodeCount(KLS_RenderPreparationScope::SCENE) != 1 ||
            pipeline.rendererCount() != 1)
            { return fail("coordinated owner set activates all executors"); }

        auto invalid = std::make_shared<ValidationRenderer>("Invalid", std::vector<std::string>{ "Invalid" });
        if (!manager.requestReplaceOwnerSet("Level", { { replacement, KLS_SystemPhase::UPDATE, {} } }, {}, { invalid }))
            { return fail("queue invalid coordinated replacement"); }
        manager.applyPendingChanges();
        if (!manager.update({}, error) || originalCalls != 2 || replacementCalls != 0 ||
            preparation.findSystem<ValidationPacketProducer>(KLS_RenderPreparationScope::SCENE, producer->getName()) != producer.get() ||
            pipeline.getExecutionOrder() != std::vector<std::string>{ "Original Renderer" })
            { return fail("failed coordinated replacement preserves every executor"); }

        if (!manager.requestReplaceOwnerSet("Level", { { replacement, KLS_SystemPhase::UPDATE, {} } }, {}, {}))
            { return fail("queue coordinated replacement"); }
        manager.applyPendingChanges();
        if (!manager.update({}, error) || originalCalls != 2 || replacementCalls != 1 ||
            preparation.nodeCount(KLS_RenderPreparationScope::SCENE) != 0 || pipeline.rendererCount() != 0)
            { return fail("successful coordinated replacement removes old owned resources"); }
        return true;
    }

    bool validateRendererOwnerReplacement()
    {
        KLS_SystemManager manager;
        KLS_RenderPipeline pipeline;
        manager.bindRenderManagers(nullptr, &pipeline);
        std::string error;
        auto base = std::make_shared<ValidationRenderer>("Base");
        auto dependent = std::make_shared<ValidationRenderer>("Dependent", std::vector<std::string>{ "Base" });
        // Dependencies may appear later in the candidate set.
        if (!manager.requestReplaceRendererOwner("Level", { dependent, base }) || pipeline.rendererCount() != 0)
            { return fail("renderer owner replacement waits for the boundary"); }
        manager.applyPendingChanges();
        if (!pipeline.validate(error) || pipeline.getExecutionOrder() != std::vector<std::string>{ "Base", "Dependent" })
            { return fail("renderer owner replacement validates and orders dependencies"); }
        auto cycleA = std::make_shared<ValidationRenderer>("Base", std::vector<std::string>{ "Dependent" });
        if (!manager.requestReplaceRendererOwner("Level", { cycleA, dependent })) { return fail("queue cyclic renderer set"); }
        manager.applyPendingChanges();
        if (!pipeline.validate(error) || pipeline.getExecutionOrder() != std::vector<std::string>{ "Base", "Dependent" })
            { return fail("invalid renderer replacement preserves the active pipeline"); }
        auto replacement = std::make_shared<ValidationRenderer>("Base");
        if (!manager.requestReplaceRendererOwner("Level", { replacement })) { return fail("queue valid renderer replacement"); }
        manager.applyPendingChanges();
        if (pipeline.rendererCount() != 1 || pipeline.getExecutionOrder() != std::vector<std::string>{ "Base" })
            { return fail("valid renderer replacement commits"); }
        return true;
    }

    bool validatePreparationOwnerReplacement()
    {
        KLS_SystemManager manager;
        KLS_RenderPreparationGraph graph;
        manager.bindRenderManagers(&graph, nullptr);
        std::string error;
        auto producer = std::make_shared<ValidationPacketProducer>();
        auto consumer = std::make_shared<ValidationPacketConsumer>();
        if (!manager.requestReplaceRenderPreparationOwner("Level", { { producer, KLS_RenderPreparationScope::SCENE, {} } }) ||
            graph.nodeCount(KLS_RenderPreparationScope::SCENE) != 0)
            { return fail("render owner replacement waits for the boundary"); }
        manager.applyPendingChanges();
        if (!graph.addNode(consumer, KLS_RenderPreparationScope::VIEW, error) || !graph.validate(error))
            { return fail("register dependent view consumer"); }

        if (!manager.requestReplaceRenderPreparationOwner("Level", {}))
            { return fail("queue render owner removal"); }
        manager.applyPendingChanges();
        if (graph.nodeCount(KLS_RenderPreparationScope::SCENE) != 0 || !graph.validate(error))
            { return fail("render owner removal leaves a dormant consumer"); }

        auto replacement = std::make_shared<ValidationPacketProducer>();
        if (!manager.requestReplaceRenderPreparationOwner("Level", { { replacement, KLS_RenderPreparationScope::SCENE, {} } }))
            { return fail("queue render owner replacement"); }
        manager.applyPendingChanges();
        if (graph.findSystem<ValidationPacketProducer>(KLS_RenderPreparationScope::SCENE, producer->getName()) != replacement.get())
            { return fail("valid render owner replacement commits"); }
        return true;
    }

    bool validateSystemLifecycleRequests()
    {
        KLS_SystemManager systems;
        std::string error;
        int calls = 0;
        auto system = std::make_shared<CountingSystem>("Lifecycle Probe", calls);
        if (!systems.requestAddSystem(system, KLS_SystemPhase::UPDATE) || systems.getSystemCount() != 0)
            { return fail("queued add waits for the frame boundary"); }
        systems.applyPendingChanges();
        const KLS_SystemHandle handle = systems.getSystemHandle(system->getName());
        if (!handle || !systems.update({}, error) || calls != 1) { return fail("registered system receives a stable handle"); }
        KLS_SystemManager otherManager;
        int otherCalls = 0;
        KLS_SystemHandle otherHandle;
        if (!otherManager.addSystem(std::make_shared<CountingSystem>("Other Manager Probe", otherCalls),
            KLS_SystemPhase::UPDATE, otherHandle, error) || !otherHandle || handle == otherHandle ||
            otherManager.isSystemEnabled(handle) || otherManager.requestSystemPaused(handle, true, error))
            { return fail("system handles are unique to their manager"); }
        if (!systems.requestSystemPaused(handle, true, error) || systems.isSystemPaused(handle))
            { return fail("pause request takes effect at the frame boundary"); }
        systems.applyPendingChanges();
        if (!systems.isSystemPaused(handle) || !systems.update({}, error) || calls != 1)
            { return fail("paused system remains registered and is skipped"); }
        if (!systems.requestSystemPaused(handle, false, error)) { return fail("queue system resume"); }
        systems.applyPendingChanges();
        if (systems.isSystemPaused(handle) || !systems.update({}, error) || calls != 2)
            { return fail("resumed system executes again"); }
        if (!systems.requestSystemEnabled(handle, false, error) || systems.isSystemEnabled(handle))
            { return fail("disable request exposes queued effective state"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || calls != 2 || systems.isSystemEnabled(handle))
            { return fail("disabled system remains registered and is skipped"); }
        if (!systems.requestSystemEnabled(handle, true, error)) { return fail("queue system enable"); }
        systems.applyPendingChanges();
        if (!systems.update({}, error) || calls != 3) { return fail("enabled system executes again"); }
        if (!systems.requestRemoveSystem(handle) || systems.getSystemCount() != 1)
            { return fail("queued remove waits for the frame boundary"); }
        systems.applyPendingChanges();
        if (systems.getSystemCount() != 0 || !systems.update({}, error) || calls != 3 || systems.isSystemEnabled(handle) ||
            systems.requestRemoveSystem(handle) || systems.requestSystemPaused(handle, true, error))
            { return fail("removed system handle is stale and no longer scheduled"); }
        return true;
    }
    class TickProbeApplication final : public KLS_Application
    {
    public:
        std::vector<int> m_FrameOrder;
        std::vector<double> m_ElapsedTimes;

        void preFrame(const double& elapsedSeconds) override
        {
            m_FrameOrder.push_back(1);
            m_ElapsedTimes.push_back(elapsedSeconds);
        }
        void frame(const double& elapsedSeconds) override
        {
            m_FrameOrder.push_back(2);
            m_ElapsedTimes.push_back(elapsedSeconds);
            KLS_Application::frame(elapsedSeconds);
        }
        void postFrame(const double& elapsedSeconds) override
        {
            m_FrameOrder.push_back(3);
            m_ElapsedTimes.push_back(elapsedSeconds);
        }
    };

    class SlowTestAsset final : public KLS_Asset
    {
    public:
        explicit SlowTestAsset(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_AUDIO) {}
        std::atomic<int> m_Value{ 0 };
    };

    class SlowTestLoader final : public KLS_AssetLoader
    {
    public:
        explicit SlowTestLoader(std::chrono::milliseconds delay = std::chrono::milliseconds(75))
            : m_Delay(delay)
        {}

        KLS_ASSET_TYPE getAssetType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_AUDIO; }
        bool supports(const std::filesystem::path& path) const override { return path.extension() == L".slowasset"; }
        std::unique_ptr<KLS_Asset> createAsset(const KLS_UUID& uuid) const override
        {
            return std::make_unique<SlowTestAsset>(uuid);
        }
        std::unique_ptr<KLS_Asset> createDefaultAsset() const override
        {
            auto asset = std::make_unique<SlowTestAsset>(KLS_UUID(0));
            asset->publishRevision();
            asset->setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
            return asset;
        }
        bool load(const std::filesystem::path&, KLS_Asset& asset) const override
        {
            m_LoadCount.fetch_add(1, std::memory_order_acq_rel);
            m_Completed.store(false, std::memory_order_release);
            std::this_thread::sleep_for(m_Delay);
            auto* slowAsset = dynamic_cast<SlowTestAsset*>(&asset);
            if (slowAsset == nullptr) { return false; }
            slowAsset->m_Value.store(7, std::memory_order_release);
            slowAsset->publishRevision();
            m_Completed.store(true, std::memory_order_release);
            return true;
        }
        mutable std::atomic<bool> m_Completed{ false };
        mutable std::atomic<int> m_LoadCount{ 0 };

    private:
        const std::chrono::milliseconds m_Delay;
    };

    class DerivedHandleProbe final : public KLS_Asset
    {
    public:
        DerivedHandleProbe(const KLS_UUID& uuid, std::uint64_t sourceRevision,
            std::shared_ptr<std::atomic<int>> liveCount,
            KLS_ASSET_TYPE assetType = KLS_ASSET_TYPE::KLSAT_SHADER_GPU)
            : KLS_Asset(uuid, assetType),
            m_SourceRevision(sourceRevision), m_LiveCount(std::move(liveCount))
        {
            m_LiveCount->fetch_add(1, std::memory_order_acq_rel);
            publishRevision();
            setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        }

        ~DerivedHandleProbe() override
        {
            m_LiveCount->fetch_sub(1, std::memory_order_acq_rel);
        }

        const std::uint64_t m_SourceRevision;

    private:
        std::shared_ptr<std::atomic<int>> m_LiveCount;
    };

    class ProbeSourceAsset final : public KLS_Asset
    {
    public:
        explicit ProbeSourceAsset(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_SHADER)
        {
            publishRevision();
            setStatus(KLS_ASSET_STATUS::KLSAS_LOADED);
        }
    };

    class DerivedHandleProbeBuilder final : public KLS_AssetBuilder
    {
    public:
        explicit DerivedHandleProbeBuilder(std::shared_ptr<std::atomic<int>> liveCount,
            std::shared_ptr<std::atomic<bool>> failBuild = {})
            : m_LiveCount(std::move(liveCount)), m_FailBuild(std::move(failBuild))
        {}

        KLS_ASSET_TYPE getDerivedType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_SHADER_GPU; }

        std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) override
        {
            auto asset = std::make_unique<DerivedHandleProbe>(uuid, 0, m_LiveCount);
            asset->markAsDefault();
            return asset;
        }

        bool build(const KLS_UUID& derivedUuid, std::span<const KLS_Asset* const> sources,
            std::shared_ptr<KLS_Asset>& derived) override
        {
            if (sources.size() != 1 || sources[0] == nullptr ||
                sources[0]->getType() != KLS_ASSET_TYPE::KLSAT_SHADER)
            {
                return false;
            }
            derived = std::make_shared<DerivedHandleProbe>(derivedUuid, sources[0]->getRevision(), m_LiveCount);
            // Deliberately return failure after writing a complete candidate. The manager must
            // discard this staging object without replacing or damaging the last published one.
            if (m_FailBuild != nullptr && m_FailBuild->load(std::memory_order_acquire)) return false;
            return true;
        }

    private:
        std::shared_ptr<std::atomic<int>> m_LiveCount;
        std::shared_ptr<std::atomic<bool>> m_FailBuild;
    };

    class DerivedChainProbeBuilder final : public KLS_AssetBuilder
    {
    public:
        explicit DerivedChainProbeBuilder(std::shared_ptr<std::atomic<int>> liveCount) : m_LiveCount(std::move(liveCount)) {}
        KLS_ASSET_TYPE getDerivedType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU; }
        std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) override
        {
            auto asset = std::make_unique<DerivedHandleProbe>(uuid, 0, m_LiveCount, KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU);
            asset->markAsDefault();
            return asset;
        }
        bool build(const KLS_UUID& uuid, std::span<const KLS_Asset* const> sources,
            std::shared_ptr<KLS_Asset>& derived) override
        {
            if (sources.size() != 1 || sources.front() == nullptr ||
                sources.front()->getType() != KLS_ASSET_TYPE::KLSAT_SHADER_GPU) return false;
            derived = std::make_shared<DerivedHandleProbe>(uuid, sources.front()->getRevision(), m_LiveCount,
                KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU);
            return true;
        }
    private:
        std::shared_ptr<std::atomic<int>> m_LiveCount;
    };

    struct LevelLifecycleCounts
    {
        int m_Cleanups = 0;
        int m_Destructions = 0;
    };

    class LevelLifecycleProbe final : public KLS_Level
    {
    public:
        explicit LevelLifecycleProbe(std::shared_ptr<LevelLifecycleCounts> counts) : m_Counts(std::move(counts)) {}
        ~LevelLifecycleProbe() override { ++m_Counts->m_Destructions; }
        bool cleanup() override
        {
            ++m_Counts->m_Cleanups;
            return KLS_Level::cleanup();
        }
    private:
        std::shared_ptr<LevelLifecycleCounts> m_Counts;
    };

    bool validateLevelManagerOwnership()
    {
        KLS_LevelManager levels;
        levels.initialize();
        if (!levels.create(nullptr)) { return fail("create level manager lifecycle fixture"); }
        auto counts = std::make_shared<LevelLifecycleCounts>();
        for (const auto& [id, name] : { std::pair{ 90, "Owned A" }, std::pair{ 91, "Owned B" } })
        {
            auto* level = new LevelLifecycleProbe(counts);
            level->initialize();
            if (!level->create(nullptr, id, name) || !levels.addLevel(level, false))
            {
                delete level;
                return fail("register manager-owned inactive level");
            }
        }
        if (levels.getLevelCount() != 2 || levels.getLevelById(90) == nullptr || levels.getLevelById(91) == nullptr)
            { return fail("level manager owns registered levels"); }
        if (!levels.removeLevel(90) || levels.getLevelById(90) != nullptr || levels.getLevelCount() != 1 ||
            counts->m_Cleanups != 1 || counts->m_Destructions != 1)
            { return fail("individual level removal cleans and destroys exactly once"); }
        if (!levels.removeAllLevels() || levels.getLevelCount() != 0 || levels.getLevelById(91) != nullptr ||
            counts->m_Cleanups != 2 || counts->m_Destructions != 2)
            { return fail("bulk level removal cleans and destroys remaining levels exactly once"); }
        if (levels.cleanup() != KLS_FAILURE || levels.removeAllLevels() != KLS_SUCCESS ||
            counts->m_Cleanups != 2 || counts->m_Destructions != 2)
            { return fail("level manager cleanup is idempotent after removing owned levels"); }
        return true;
    }

    bool validateRuntimeScriptAssetLifecycle(KLS_JobSystem& jobs)
    {
        KLS_AssetManager assets(jobs);
        const KLS_UUID unknownUuid(0x12345678);
        auto defaultScript = assets.getScript(unknownUuid);
        const auto defaultTexture = std::dynamic_pointer_cast<KLS_Texture_CPU>(
            assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU));
        const auto defaultMesh = std::dynamic_pointer_cast<KLS_Mesh_CPU>(
            assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_MESH_CPU));
        const auto defaultShader = std::dynamic_pointer_cast<KLS_Shader_CPU>(
            assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_SHADER));
        const auto defaultMaterial = std::dynamic_pointer_cast<KLS_Material_CPU>(
            assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_MATERIAL));
        if (defaultScript == nullptr || !defaultScript->isDefault() || !defaultScript->isReady() ||
            defaultScript->execute(nullptr, {}, 0.0f) != KLS_SCRIPT_RESULT::KLSR_SUCCESS || defaultTexture == nullptr ||
            defaultMesh == nullptr || defaultShader == nullptr || defaultMaterial == nullptr ||
            assets.getTexture(unknownUuid) != defaultTexture || assets.getMesh(unknownUuid) != defaultMesh ||
            assets.getShader(unknownUuid) != defaultShader || assets.getMaterial(unknownUuid) != defaultMaterial)
            { return fail("typed accessors return ready defaults of the requested asset type"); }

        std::atomic<int> executions{ 0 };
        auto script = std::make_shared<KLS_Script_CPU>(assets.allocateUuid());
        if (!script->createData(KLS_ScriptCPUInfo{})) { return fail("create runtime script data"); }
        script->setExecuteFunction([&executions](KLS_ECSWorld*, KLS_Entity, float)
        {
            executions.fetch_add(1, std::memory_order_acq_rel);
            return KLS_SCRIPT_RESULT::KLSR_SUCCESS;
        });
        const KLS_AssetId id = assets.registerRuntimeAsset(script);
        const auto diagnostic = assets.getAssetDiagnostic(id);
        if (!id.isValid() || !diagnostic.m_Known || !diagnostic.m_Present || diagnostic.m_Persistent ||
            diagnostic.m_Type != KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU || assets.getAssetById(id) != script->getUUID() ||
            assets.getScript(script->getUUID()) != script || assets.getScript(id) != script ||
            assets.getTexture(id) != defaultTexture || assets.findAssetById(id) != script)
            { return fail("runtime AssetId lookup preserves type, session scope, and typed fallback"); }
        if (script->execute(nullptr, {}, 0.016f) != KLS_SCRIPT_RESULT::KLSR_SUCCESS || executions.load() != 1)
            { return fail("registered runtime script executes through its shared handle"); }

        std::vector<KLS_AssetEvent> events;
        assets.drainPublishedAssets(events);
        if (events.size() != 1 || events.front().m_UUID != script->getUUID() || events.front().m_Removed)
            { return fail("runtime registration publishes its ready event"); }
        if (!assets.unregisterRuntimeAsset(id) || assets.unregisterRuntimeAsset(id) ||
            assets.findAsset(KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU, script->getUUID()) != nullptr ||
            assets.findAssetById(id) != nullptr || assets.getAssetById(id).m_UUID != 0 ||
            assets.getScript(id) != defaultScript)
            { return fail("runtime unregister removes manager lookup and returns typed fallback"); }
        events.clear();
        assets.drainPublishedAssets(events);
        if (events.size() != 1 || events.front().m_UUID != script->getUUID() || !events.front().m_Removed)
            { return fail("runtime unregister publishes source-removal event"); }

        if (!script->createData(KLS_ScriptCPUInfo{}) || !assets.registerRuntimeAsset(script) || assets.getScript(id) != script)
            { return fail("runtime asset can be re-registered with its session AssetId"); }
        events.clear();
        assets.drainPublishedAssets(events);
        if (events.size() != 1 || events.front().m_UUID != script->getUUID() || events.front().m_Removed ||
            events.front().m_Revision != script->getRevision())
            { return fail("runtime re-registration publishes its new ready revision"); }

        if (!assets.unregisterRuntimeAsset(id) || !script->createData(KLS_ScriptCPUInfo{}) ||
            !assets.registerRuntimeAsset(script) || assets.getScript(id) != script)
            { return fail("runtime source can be removed and replaced before event drain"); }
        events.clear();
        assets.drainPublishedAssets(events);
        if (events.size() != 1 || events.front().m_UUID != script->getUUID() || !events.front().m_Removed ||
            events.front().m_Revision != script->getRevision())
            { return fail("coalesced runtime publication preserves removal and reports the new revision"); }

        if (!assets.unloadAllAssets(KLS_ASSET_TYPE::KLSAT_SCRIPT_CPU) || assets.findAssetById(id) != nullptr ||
            assets.getScript(id) != defaultScript || assets.getAssetById(id).m_UUID != 0 || !script->isReady())
            { return fail("runtime type unload forgets manager ownership while preserving caller handles"); }
        events.clear();
        assets.drainPublishedAssets(events);
        if (events.size() != 1 || events.front().m_UUID != script->getUUID() || !events.front().m_Removed)
            { return fail("runtime type unload publishes a removal event"); }

        if (!assets.registerRuntimeAsset(script) || assets.getScript(id) != script)
            { return fail("unloaded runtime asset can be registered again"); }

        if (assets.cleanup() != KLS_FAILURE || assets.findAssetById(id) != nullptr || !script->isReady() ||
            script->execute(nullptr, {}, 0.016f) != KLS_SCRIPT_RESULT::KLSR_SUCCESS || executions.load() != 2)
            { return fail("asset manager cleanup releases ownership while caller-held runtime script remains usable"); }
        script.reset();
        return true;
    }
}

int main()
{
    if (!validateFrameGraphStoreOps()) { return 1; }
    if (!validateFrameGraphDependenciesAndAccess()) { return 1; }
    TempDirectory persistenceFixtures{ std::filesystem::temp_directory_path() /
        ("KLS_CoreValidation_persistence_" + std::to_string(KLS_UUID().m_UUID)) };
    std::error_code persistenceError;
    std::filesystem::create_directories(persistenceFixtures.m_Path, persistenceError);
    if (persistenceError) { return fail("persistence fixture directory creation") ? 0 : 1; }
    if (!validateGraphLayout(persistenceFixtures.m_Path) || !validateGraphEditorRestore(persistenceFixtures.m_Path) ||
        !validateProjectPersistence(persistenceFixtures.m_Path / "project") ||
        !validateLevelPersistence(persistenceFixtures.m_Path / "level")) { return 1; }
    if (!validateLevelManagerOwnership()) { return 1; }
    if (!validateSystemOwnerReplacement() || !validateDiagnostics() || !validateFixedSystems() || !validateSimulationPackets() || !validateRenderPreparationContracts() || !validateFallbackLifecycle() ||
        !validateSystemLifecycleRequests() || !validateMeshVisibilityBounds() ||
        !validatePreparationOwnerReplacement() || !validateRenderGraphOrdering() || !validateRendererOwnerReplacement() ||
        !validateCrossExecutorOwnerSet() || !validateVisibilityRuntimeChanges()) { return 1; }

    KLS_EngineCreationParameters params;
    params.m_ThreadCount = 2;
    KLS_JobSystem* jobs = KLS_createJobSystem(params);
    if (jobs == nullptr) { return fail("job system creation") ? 0 : 1; }

    std::future<int> result;
    if (!jobs->TrySubmit(result, []() { return 42; })) { return fail("job submission") ? 0 : 1; }
    if (!jobs->Wait(result) || result.get() != 42) { return fail("job completion") ? 0 : 1; }

    std::atomic<int> sum{ 0 };
    if (!jobs->ParallelFor(0, 100, [&sum](size_t index) { sum.fetch_add(static_cast<int>(index)); }) ||
        sum.load() != 4950)
    {
        return fail("parallel job completion") ? 0 : 1;
    }
    if (!validateRuntimeScriptAssetLifecycle(*jobs)) { return 1; }

    KLS_SystemManager systems;
    std::string error;
    if (!systems.addSystem(std::make_shared<FailingSystem>(), KLS_SystemPhase::UPDATE, error))
        { return fail("system registration") ? 0 : 1; }
    if (systems.update({}, error) || error.find("injected update failure") == std::string::npos)
        { return fail("system failure status propagation") ? 0 : 1; }

    const auto assetPath = std::filesystem::temp_directory_path() / "KLS_CoreValidation_missing.png";
    std::error_code fileError;
    std::filesystem::remove(assetPath, fileError);
    auto sidecar = assetPath;
    sidecar += L".klsmeta";
    std::filesystem::remove(sidecar, fileError);
    {
        KLS_AssetManager assets(*jobs);
        const KLS_UUID id = assets.getAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, assetPath);
        if (id.m_UUID == 0 || !jobs->WaitIdle()) { return fail("asset load scheduling/completion") ? 0 : 1; }
        const auto failedAsset = assets.findAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, id);
        if (failedAsset == nullptr || failedAsset->getStatus() != KLS_ASSET_STATUS::KLSAS_FAILED)
            { return fail("asset load failure status") ? 0 : 1; }
        if (assets.getAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, id) != assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU))
            { return fail("failed asset default fallback") ? 0 : 1; }
        if (assets.cleanup() != KLS_FAILURE || assets.cleanup() != KLS_FAILURE) { return fail("repeated asset cleanup") ? 0 : 1; }
    }
    std::filesystem::remove(sidecar, fileError);

    {
        KLS_AssetManager assets(*jobs);
        auto sourceA = std::make_shared<ProbeSourceAsset>(assets.allocateUuid());
        auto sourceB = std::make_shared<ProbeSourceAsset>(assets.allocateUuid());
        const KLS_AssetId sourceAId = assets.registerRuntimeAsset(sourceA);
        const KLS_AssetId sourceBId = assets.registerRuntimeAsset(sourceB);
        if (!sourceAId.isValid() || !sourceBId.isValid()) { return fail("runtime sources for dependency rebinding") ? 0 : 1; }

        auto liveDerivedAssets = std::make_shared<std::atomic<int>>(0);
        KLS_DerivedAssetManager derivedAssets(assets);
        if (!derivedAssets.registerBuilder(std::make_shared<DerivedHandleProbeBuilder>(liveDerivedAssets)))
            { return fail("dependency-rebind builder registration") ? 0 : 1; }
        const KLS_UUID derivedUuid = derivedAssets.request(KLS_ASSET_TYPE::KLSAT_SHADER_GPU,
            { { KLS_ASSET_TYPE::KLSAT_SHADER, sourceA->getUUID() } });
        derivedAssets.update();
        auto builtFromA = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid));
        if (builtFromA == nullptr || builtFromA->m_SourceRevision != sourceA->getRevision())
            { return fail("initial derived source dependency") ? 0 : 1; }

        if (!derivedAssets.updateSources(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid,
            { { KLS_ASSET_TYPE::KLSAT_SHADER, sourceB->getUUID() } }))
            { return fail("derived source dependency rebind") ? 0 : 1; }
        derivedAssets.update();
        auto builtFromB = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid));
        if (builtFromB == nullptr || builtFromB == builtFromA ||
            builtFromB->m_SourceRevision != sourceB->getRevision() || !builtFromA->isReady())
            { return fail("rebind publishes replacement and retains the prior caller handle") ? 0 : 1; }

        if (!derivedAssets.registerBuilder(std::make_shared<DerivedChainProbeBuilder>(liveDerivedAssets)))
            { return fail("derived dependency-chain builder registration") ? 0 : 1; }
        const KLS_UUID childUuid = derivedAssets.request(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU,
            { { KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid } });
        derivedAssets.update();
        auto heldChild = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, childUuid));
        if (heldChild == nullptr || heldChild->m_SourceRevision != builtFromB->getRevision())
            { return fail("transitive derived dependency builds from current parent") ? 0 : 1; }
        if (derivedAssets.release(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid))
            { return fail("derived parent release is blocked while a dependent exists") ? 0 : 1; }
        if (derivedAssets.updateSources(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid,
            { { KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, childUuid } }) ||
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != builtFromB)
            { return fail("dependency rebind rejects a transitive cycle without changing the graph") ? 0 : 1; }

        if (!assets.unregisterRuntimeAsset(sourceAId)) { return fail("unregister replaced source") ? 0 : 1; }
        derivedAssets.update();
        if (derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != builtFromB ||
            derivedAssets.getStatus(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != KLS_ASSET_STATUS::KLSAS_LOADED ||
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, childUuid) != heldChild)
            { return fail("removed old source does not dirty or invalidate rebound derived asset") ? 0 : 1; }

        if (!assets.unregisterRuntimeAsset(sourceBId)) { return fail("unregister active source") ? 0 : 1; }
        derivedAssets.update();
        if (derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != nullptr ||
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, childUuid) != nullptr ||
            !builtFromB->isReady() || !heldChild->isReady())
            { return fail("removed active source invalidates manager ownership but preserves held handle") ? 0 : 1; }
        if (derivedAssets.release(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) ||
            !derivedAssets.release(KLS_ASSET_TYPE::KLSAT_MATERIAL_GPU, childUuid) ||
            !derivedAssets.release(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid))
            { return fail("release invalidated derived record") ? 0 : 1; }
        if (derivedAssets.requestRebuild(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid))
            { return fail("explicit rebuild retry rejects a released handle") ? 0 : 1; }
        if (derivedAssets.cleanup() != KLS_FAILURE || liveDerivedAssets->load() != 3)
            { return fail("derived dependency cleanup releases default and retains caller-held generations") ? 0 : 1; }
        builtFromA.reset();
        builtFromB.reset();
        heldChild.reset();
        if (liveDerivedAssets->load() != 0) { return fail("rebound generations release after caller handles drop") ? 0 : 1; }
        if (assets.cleanup() != KLS_FAILURE) { return fail("dependency-rebind asset manager cleanup") ? 0 : 1; }
    }

    TempDirectory assetFixtures{ std::filesystem::temp_directory_path() /
        ("KLS_CoreValidation_assets_" + std::to_string(KLS_UUID().m_UUID)) };
    std::filesystem::create_directories(assetFixtures.m_Path, fileError);
    if (fileError) { return fail("asset fixture directory creation") ? 0 : 1; }
    const std::filesystem::path shaderPath = assetFixtures.m_Path / "fixture.kshader";
    if (!writeShaderFixture(shaderPath, "1.0, 0.0, 0.0")) { return fail("shader fixture creation") ? 0 : 1; }

    KLS_AssetId persistentShaderId;
    KLS_UUID persistentShaderUuid(0);
    KLS_Shader_CPU::Snapshot heldShaderSnapshot;
    {
        KLS_AssetManager assets(*jobs);
        persistentShaderId = assets.getPersistentAssetId(KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
        if (!persistentShaderId.isValid()) { return fail("persistent shader identity creation") ? 0 : 1; }

        persistentShaderUuid = assets.getAsset(KLS_ASSET_TYPE::KLSAT_SHADER, shaderPath);
        if (persistentShaderUuid.m_UUID == 0 || !jobs->WaitIdle()) { return fail("shader asset load") ? 0 : 1; }
        auto shader = std::dynamic_pointer_cast<KLS_Shader_CPU>(assets.findAsset(KLS_ASSET_TYPE::KLSAT_SHADER, persistentShaderUuid));
        if (shader == nullptr || !shader->hasPersistentAssetId() || shader->getAssetId() != persistentShaderId)
            { return fail("loaded shader persistent identity") ? 0 : 1; }
        const auto shaderDefault = assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_SHADER);
        const KLS_AssetId unknownShaderId{ 0x1234, 0x5678 };
        if (assets.getShader(persistentShaderId) != shader || assets.getShader(unknownShaderId) != shaderDefault ||
            assets.getTexture(persistentShaderId) != assets.getDefaultAsset(KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU))
            { return fail("typed AssetId access returns the ready source or the correct typed default"); }
        heldShaderSnapshot = shader->getSnapshot();
        if (heldShaderSnapshot == nullptr || heldShaderSnapshot->m_Stages.size() != 2)
            { return fail("loaded shader snapshot") ? 0 : 1; }

        if (shaderDefault == nullptr || !shaderDefault->isDefault() ||
            assets.getAsset(KLS_ASSET_TYPE::KLSAT_SHADER, KLS_UUID(0x12345678)) != shaderDefault)
            { return fail("shader default fallback") ? 0 : 1; }

        KLS_AssetLoader_ShaderCPU shaderLoader;
        KLS_Shader_CPU directShader(KLS_UUID(0x87654321));
        if (!shaderLoader.load(shaderPath, directShader)) { return fail("direct shader load for reload check") ? 0 : 1; }
        const auto directSnapshot = directShader.getSnapshot();
        {
            std::ofstream malformed(shaderPath, std::ios::binary | std::ios::trunc);
            malformed << "version=not-a-number\nlanguage=hlsl\nstage=vertex|fixture.hlsl|VSMain\n";
        }
        if (shaderLoader.load(shaderPath, directShader) || directShader.getSnapshot() != directSnapshot)
            { return fail("failed shader reload preserves published snapshot") ? 0 : 1; }

        if (!writeShaderFixture(shaderPath, "0.0, 1.0, 0.0")) { return fail("shader replacement fixture") ? 0 : 1; }
        if (!assets.unloadAllAssets(KLS_ASSET_TYPE::KLSAT_SHADER) ||
            assets.findAsset(KLS_ASSET_TYPE::KLSAT_SHADER, persistentShaderUuid) != nullptr ||
            shader->getSnapshot() != heldShaderSnapshot)
            { return fail("held shader snapshot survives unload") ? 0 : 1; }

        const KLS_UUID reloadedUuid = assets.getAssetById(persistentShaderId);
        if (reloadedUuid.m_UUID != persistentShaderUuid.m_UUID || !jobs->WaitIdle())
            { return fail("persistent shader reload by ID") ? 0 : 1; }
        auto reloadedShader = std::dynamic_pointer_cast<KLS_Shader_CPU>(assets.findAsset(KLS_ASSET_TYPE::KLSAT_SHADER, reloadedUuid));
        if (reloadedShader == nullptr || reloadedShader->getSnapshot() == nullptr ||
            reloadedShader->getSnapshot()->m_Stages[1].m_Text == heldShaderSnapshot->m_Stages[1].m_Text ||
            heldShaderSnapshot->m_Stages[1].m_Text.find("1.0, 0.0, 0.0") == std::string::npos)
            { return fail("immutable shader snapshot replacement") ? 0 : 1; }
        if (assets.cleanup() != KLS_FAILURE) { return fail("shader manager cleanup") ? 0 : 1; }
    }

    const std::filesystem::path movedShaderPath = assetFixtures.m_Path / "moved.kshader";
    auto oldSidecarPath = shaderPath;
    oldSidecarPath += L".klsmeta";
    auto movedSidecarPath = movedShaderPath;
    movedSidecarPath += L".klsmeta";
    std::filesystem::rename(shaderPath, movedShaderPath, fileError);
    if (fileError) { return fail("shader source move") ? 0 : 1; }
    std::filesystem::rename(oldSidecarPath, movedSidecarPath, fileError);
    if (fileError) { return fail("shader identity sidecar move") ? 0 : 1; }
    {
        KLS_AssetManager assets(*jobs);
        if (assets.getPersistentAssetId(KLS_ASSET_TYPE::KLSAT_SHADER, movedShaderPath) != persistentShaderId)
            { return fail("persistent identity across moved path") ? 0 : 1; }

        const std::filesystem::path corruptShaderPath = assetFixtures.m_Path / "corrupt.kshader";
        if (!writeShaderFixture(corruptShaderPath, "0.0, 0.0, 1.0")) { return fail("corrupt metadata fixture") ? 0 : 1; }
        auto corruptSidecar = corruptShaderPath;
        corruptSidecar += L".klsmeta";
        { std::ofstream invalid(corruptSidecar, std::ios::binary); invalid << "bad metadata\n"; }
        if (assets.getPersistentAssetId(KLS_ASSET_TYPE::KLSAT_SHADER, corruptShaderPath).isValid())
            { return fail("corrupt metadata falls back to session identity") ? 0 : 1; }
        const KLS_UUID corruptUuid = assets.getAsset(KLS_ASSET_TYPE::KLSAT_SHADER, corruptShaderPath);
        if (corruptUuid.m_UUID == 0 || !jobs->WaitIdle()) { return fail("corrupt metadata asset load") ? 0 : 1; }
        auto sessionShader = assets.findAsset(KLS_ASSET_TYPE::KLSAT_SHADER, corruptUuid);
        if (sessionShader == nullptr || sessionShader->hasPersistentAssetId())
            { return fail("corrupt metadata session-only asset") ? 0 : 1; }
        assets.cleanup();
    }

    const std::filesystem::path watcherDirectory = assetFixtures.m_Path / "watcher";
    std::filesystem::create_directories(watcherDirectory, fileError);
    if (fileError) { return fail("watcher fixture directory creation") ? 0 : 1; }
    const std::filesystem::path watchedShaderPath = watcherDirectory / "watched.kshader";
    if (!writeShaderFixture(watchedShaderPath, "0.2, 0.3, 0.4")) { return fail("watched shader fixture creation") ? 0 : 1; }
    {
        KLS_AssetManager assets(*jobs);
        if (!assets.watchDirectory(watcherDirectory)) { return fail("asset watcher setup") ? 0 : 1; }
        const KLS_UUID watchedUuid = assets.getAsset(KLS_ASSET_TYPE::KLSAT_SHADER, watchedShaderPath);
        if (watchedUuid.m_UUID == 0 || !jobs->WaitIdle()) { return fail("watched shader initial load") ? 0 : 1; }
        auto watchedShader = std::dynamic_pointer_cast<KLS_Shader_CPU>(assets.findAsset(KLS_ASSET_TYPE::KLSAT_SHADER, watchedUuid));
        if (watchedShader == nullptr) { return fail("watched shader handle") ? 0 : 1; }

        auto liveGpuHandles = std::make_shared<std::atomic<int>>(0);
        auto failDerivedBuild = std::make_shared<std::atomic<bool>>(false);
        KLS_DerivedAssetManager derivedAssets(assets);
        if (!derivedAssets.registerBuilder(std::make_shared<DerivedHandleProbeBuilder>(liveGpuHandles, failDerivedBuild)))
            { return fail("derived handle probe builder registration") ? 0 : 1; }
        const KLS_UUID derivedUuid = derivedAssets.request(KLS_ASSET_TYPE::KLSAT_SHADER_GPU,
            { { KLS_ASSET_TYPE::KLSAT_SHADER, watchedUuid } });
        derivedAssets.update();
        auto heldOldGpuHandle = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid));
        if (derivedUuid.m_UUID == 0 || heldOldGpuHandle == nullptr ||
            heldOldGpuHandle->m_SourceRevision != watchedShader->getRevision() || liveGpuHandles->load() != 2)
            { return fail("initial derived GPU handle build") ? 0 : 1; }

        const auto oldSnapshot = watchedShader->getSnapshot();
        const std::uint64_t oldRevision = watchedShader->getRevision();
        failDerivedBuild->store(true, std::memory_order_release);

        {
            std::ofstream source(watcherDirectory / "fixture.hlsl", std::ios::binary | std::ios::trunc);
            source << "float4 VSMain(float4 p : POSITION) : SV_POSITION { return p; }\n"
                << "float4 PSMain() : SV_TARGET { return float4(0.8, 0.1, 0.2, 1.0); }\n";
        }
        const auto reloadDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (watchedShader->getRevision() <= oldRevision && std::chrono::steady_clock::now() < reloadDeadline)
        {
            assets.update();
            jobs->WaitIdle();
            derivedAssets.update();
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        const auto newSnapshot = watchedShader->getSnapshot();
        if (watchedShader->getRevision() <= oldRevision || newSnapshot == nullptr || newSnapshot == oldSnapshot ||
            oldSnapshot == nullptr || oldSnapshot->m_Stages[1].m_Text.find("0.2, 0.3, 0.4") == std::string::npos ||
            newSnapshot->m_Stages[1].m_Text.find("0.8, 0.1, 0.2") == std::string::npos)
            { return fail("watched shader dependency reload and held snapshot") ? 0 : 1; }

        auto failedReplacement = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid));
        if (failedReplacement != heldOldGpuHandle || derivedAssets.getStatus(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != KLS_ASSET_STATUS::KLSAS_FAILED ||
            derivedAssets.get(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != heldOldGpuHandle ||
            !heldOldGpuHandle->isReady() || heldOldGpuHandle->m_SourceRevision != oldRevision || liveGpuHandles->load() != 2)
            { return fail("failed derived replacement preserves last published handle and discards staging") ? 0 : 1; }
        failedReplacement.reset();

        failDerivedBuild->store(false, std::memory_order_release);
        if (!derivedAssets.requestRebuild(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid))
            { return fail("explicit retry queues failed derived build") ? 0 : 1; }
        derivedAssets.update();
        if (derivedAssets.getStatus(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != KLS_ASSET_STATUS::KLSAS_LOADED)
            { return fail("explicit derived rebuild retry recovers from transient failure") ? 0 : 1; }

        auto currentGpuHandle = std::dynamic_pointer_cast<DerivedHandleProbe>(
            derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid));
        if (currentGpuHandle == nullptr || currentGpuHandle == heldOldGpuHandle ||
            currentGpuHandle->m_SourceRevision != watchedShader->getRevision() ||
            heldOldGpuHandle->m_SourceRevision != oldRevision || !heldOldGpuHandle->isReady() ||
            liveGpuHandles->load() != 3)
            { return fail("held derived GPU handle survives watcher replacement") ? 0 : 1; }

        if (!assets.unloadAllAssets(KLS_ASSET_TYPE::KLSAT_SHADER)) { return fail("watched source unload") ? 0 : 1; }
        derivedAssets.update();
        if (derivedAssets.find(KLS_ASSET_TYPE::KLSAT_SHADER_GPU, derivedUuid) != nullptr ||
            !heldOldGpuHandle->isReady() || !currentGpuHandle->isReady() || liveGpuHandles->load() != 3)
            { return fail("held derived GPU handles survive source unload") ? 0 : 1; }
        if (derivedAssets.cleanup() != KLS_FAILURE || liveGpuHandles->load() != 2)
            { return fail("derived manager releases its GPU handles while caller handles remain valid") ? 0 : 1; }
        heldOldGpuHandle.reset();
        currentGpuHandle.reset();
        if (liveGpuHandles->load() != 0) { return fail("held GPU handles release after caller references drop") ? 0 : 1; }
        if (assets.cleanup() != KLS_FAILURE) { return fail("watched asset manager cleanup") ? 0 : 1; }
    }

    const std::filesystem::path shutdownWatchDirectory = assetFixtures.m_Path / "watcher_shutdown";
    std::filesystem::create_directories(shutdownWatchDirectory, fileError);
    if (fileError) { return fail("watcher shutdown fixture directory creation") ? 0 : 1; }
    const std::filesystem::path shutdownWatchPath = shutdownWatchDirectory / "pending.slowasset";
    { std::ofstream source(shutdownWatchPath, std::ios::binary); source << "initial"; }
    {
        KLS_AssetManager assets(*jobs);
        auto slowLoader = std::make_shared<SlowTestLoader>(std::chrono::milliseconds(500));
        if (!assets.registerLoader(slowLoader) || !assets.watchDirectory(shutdownWatchDirectory))
            { return fail("watcher shutdown setup") ? 0 : 1; }
        const KLS_UUID slowUuid = assets.getAsset(KLS_ASSET_TYPE::KLSAT_AUDIO, shutdownWatchPath);
        if (slowUuid.m_UUID == 0 || !jobs->WaitIdle() || slowLoader->m_LoadCount.load() != 1)
            { return fail("watched slow asset initial load") ? 0 : 1; }
        auto heldSlowAsset = std::dynamic_pointer_cast<SlowTestAsset>(assets.findAsset(KLS_ASSET_TYPE::KLSAT_AUDIO, slowUuid));
        if (heldSlowAsset == nullptr) { return fail("watched slow asset handle") ? 0 : 1; }

        { std::ofstream source(shutdownWatchPath, std::ios::binary | std::ios::trunc); source << "reload in flight"; }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const auto reloadDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (slowLoader->m_LoadCount.load(std::memory_order_acquire) < 2 &&
            std::chrono::steady_clock::now() < reloadDeadline)
        {
            assets.update();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (slowLoader->m_LoadCount.load(std::memory_order_acquire) < 2)
            { return fail("watcher reload request starts before shutdown") ? 0 : 1; }

        // Queue another watcher event while the second load is still in flight. cleanup() must stop
        // and join the watcher, discard queued work, and wait for the active load before returning.
        { std::ofstream source(shutdownWatchPath, std::ios::binary | std::ios::trunc); source << "pending watcher event"; }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const auto cleanupStarted = std::chrono::steady_clock::now();
        const bool cleanupResult = assets.cleanup();
        const auto cleanupDuration = std::chrono::steady_clock::now() - cleanupStarted;
        if (cleanupResult != KLS_FAILURE || !jobs->WaitIdle() || slowLoader->m_LoadCount.load() != 2 ||
            !slowLoader->m_Completed.load(std::memory_order_acquire) ||
            heldSlowAsset->getStatus() != KLS_ASSET_STATUS::KLSAS_LOADED ||
            cleanupDuration < std::chrono::milliseconds(100) || assets.cleanup() != KLS_FAILURE)
            { return fail("watcher callback and in-flight reload shutdown ordering") ? 0 : 1; }
    }

    const std::filesystem::path slowAssetPath = assetFixtures.m_Path / "pending.slowasset";
    { std::ofstream source(slowAssetPath, std::ios::binary); source << "pending"; }
    {
        KLS_AssetManager assets(*jobs);
        auto slowLoader = std::make_shared<SlowTestLoader>();
        if (!assets.registerLoader(slowLoader)) { return fail("slow test loader registration") ? 0 : 1; }
        const KLS_UUID slowUuid = assets.getAsset(KLS_ASSET_TYPE::KLSAT_AUDIO, slowAssetPath);
        auto heldSlowAsset = std::dynamic_pointer_cast<SlowTestAsset>(assets.findAsset(KLS_ASSET_TYPE::KLSAT_AUDIO, slowUuid));
        if (slowUuid.m_UUID == 0 || heldSlowAsset == nullptr) { return fail("pending slow asset request") ? 0 : 1; }
        if (assets.cleanup() != KLS_FAILURE || !slowLoader->m_Completed.load(std::memory_order_acquire) ||
            heldSlowAsset->m_Value.load(std::memory_order_acquire) != 7 || heldSlowAsset->getStatus() != KLS_ASSET_STATUS::KLSAS_LOADED)
            { return fail("asset manager drains pending load on cleanup") ? 0 : 1; }
    }

    if (jobs->cleanup() != KLS_FAILURE || jobs->cleanup() != KLS_FAILURE) { return fail("repeated job cleanup") ? 0 : 1; }
    std::future<int> rejected;
    if (jobs->TrySubmit(rejected, []() { return 1; })) { return fail("submission after shutdown") ? 0 : 1; }
    delete jobs;

    KLS_Application app;
    app.initialize();
    KLS_EngineCreationParameters invalidParams;
    invalidParams.m_ThreadCount = 2;
    invalidParams.m_DriverType = static_cast<KLS_DRIVERTYPE>(999);
    if (app.create(invalidParams)) { return fail("injected application creation failure") ? 0 : 1; }
    if (app.getJobSystem() != nullptr || app.cleanup() != KLS_FAILURE || app.cleanup() != KLS_FAILURE)
        { return fail("application creation rollback/repeated cleanup") ? 0 : 1; }

    HWND hostWindow = CreateWindowExW(0, L"STATIC", L"KLS Core Validation Host", WS_OVERLAPPED,
        0, 0, 32, 32, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (hostWindow == nullptr) { return fail("external host window creation") ? 0 : 1; }

    TickProbeApplication tickApp;
    tickApp.initialize();
    KLS_WindowCreationParameters hostWindowParams;
    hostWindowParams.m_WindowId = 1;
    hostWindowParams.m_NativeHandle = hostWindow;
    if (tickApp.getWindowManager().createWindow(KLS_PLATFORM::KLSP_WIN64, hostWindowParams) == nullptr)
    {
        DestroyWindow(hostWindow);
        return fail("external host window wrapping") ? 0 : 1;
    }
    tickApp.postCreate();
    const std::vector<double> hostFrameDeltas{ 1.0 / 60.0, 0.025, 0.01 };
    for (const double deltaSeconds : hostFrameDeltas)
    {
        if (!tickApp.tick(deltaSeconds))
        {
            tickApp.cleanup();
            DestroyWindow(hostWindow);
            return fail("repeated host tick") ? 0 : 1;
        }
    }
    if (tickApp.m_FrameOrder != std::vector<int>{ 1, 2, 3, 1, 2, 3, 1, 2, 3 } ||
        tickApp.m_ElapsedTimes != std::vector<double>{ hostFrameDeltas[0], hostFrameDeltas[0], hostFrameDeltas[0],
            hostFrameDeltas[1], hostFrameDeltas[1], hostFrameDeltas[1], hostFrameDeltas[2], hostFrameDeltas[2], hostFrameDeltas[2] })
    {
        tickApp.cleanup();
        DestroyWindow(hostWindow);
        return fail("host tick order and elapsed-time propagation") ? 0 : 1;
    }
    tickApp.cleanup();
    if (!IsWindow(hostWindow))
    {
        DestroyWindow(hostWindow);
        return fail("external host window ownership after engine cleanup") ? 0 : 1;
    }
    DestroyWindow(hostWindow);

    std::cout << "PASS: core lifecycle validation\n";
    return 0;
}
