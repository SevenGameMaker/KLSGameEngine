#pragma once

#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_WindowCreationParameters.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace KLS
{
    namespace core
    {
        struct KLSC_HelloWorldMetadata final
        {
            std::uint32_t m_Revision = 7;
            std::array<float, 2> m_Weights{ 0.125f, 0.875f };
        };

        template<>
        struct KLS_ECSComponentReflection<KLSC_HelloWorldMetadata>
        {
            static constexpr std::string_view name() noexcept { return "HelloWorld::Metadata"; }
            static constexpr std::uint32_t version() noexcept { return 1; }
            static std::span<const KLS_ECSFieldDescriptor> fields() noexcept
            {
                static constexpr KLS_ECSFieldDescriptor descriptors[]{
                    { "m_Revision", KLS_ECSFieldKind::UInt32, offsetof(KLSC_HelloWorldMetadata, m_Revision), 1 },
                    { "m_Weights", KLS_ECSFieldKind::Float32, offsetof(KLSC_HelloWorldMetadata, m_Weights), 2 }
                };
                return descriptors;
            }
        };

        // A level owns the scene ECS world. The active level is selected and owned by the application.
        class myLevel : public KLS_Level
        {
        private:
            KLS_Map2D* m_Map = nullptr;
            KLS_AssetId m_RuntimeScriptAssetId{};
            std::uint32_t m_MeshGridSize = 2;
            bool m_EnableRuntimeScriptExample = true;
            bool m_PerformanceProfileMode = false;
            bool m_PerformanceProfileOverviewView = false;
            bool m_EnableEntityChurn = false;
            std::array<KLS_ViewId, 3> m_ValidationViewIds{};
            std::array<KLS_Entity, 3> m_ValidationCameras{};
            std::uint32_t m_EntityChurnFrame = 0;
            std::uint32_t m_EntityChurnBatch = 0;
            std::uint32_t m_EntityChurnAddCount = 0;
            std::uint32_t m_EntityChurnRemoveCount = 0;
            std::array<KLS_AssetId, 4> m_EntityChurnMeshAssets{};
            KLS_AssetId m_EntityChurnMaterial{};
            std::vector<KLS_Entity> m_ActiveEntityChurnBatch;
        public:
            myLevel();
            virtual ~myLevel();
            myLevel(const myLevel&) = delete;
            myLevel& operator=(const myLevel&) = delete;
            myLevel(myLevel&&) = delete;
            myLevel& operator=(myLevel&&) = delete;

            virtual void initialize();
			virtual bool create(KLS_Application* app, int id, std::string name);
            virtual bool cleanup();
			virtual bool frame(const KLS_SystemUpdateContext& context, std::string& error);
            virtual void ImGuiPreFrame(const double& elapsedtime);

			KLS_Map2D* getMap() { return m_Map; }
            void configurePerformanceProfile(std::uint32_t meshGridSize, bool overviewView, bool entityChurn) noexcept
            {
                m_MeshGridSize = meshGridSize;
                m_EnableRuntimeScriptExample = false;
                m_PerformanceProfileMode = true;
                m_PerformanceProfileOverviewView = overviewView;
                m_EnableEntityChurn = entityChurn;
            }
            void enableRuntimeEntityChurn() noexcept { m_EnableEntityChurn = true; }
            std::uint32_t getEntityChurnAddCount() const noexcept { return m_EntityChurnAddCount; }
            std::uint32_t getEntityChurnRemoveCount() const noexcept { return m_EntityChurnRemoveCount; }
            bool createEntities();
            bool createStack();
            bool updateEntityChurn(std::string& error);
            bool configureIndependentViews(KLS_ViewId mainView, KLS_ViewId firstView, KLS_ViewId secondView);
            bool hasIndependentViewCameraAssignments() const;
        };

    } // namespace core
} // namespace KLS
