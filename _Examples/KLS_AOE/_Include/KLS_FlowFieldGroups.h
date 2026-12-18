#pragma once

#include <glm/glm.hpp>

#include <KLS_Core/KLS_Map2D/_Include/KLS_Map2D.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowField.h>
#include <KLS_Core/KLS_Map2D/_Include/KLS_Style_RTS_Movement.h>

#include <cstdint>
#include <cstddef>
#include <memory>
#include <unordered_map>
#include <vector>

namespace KLS
{
    namespace core
    {
        class KLS_JobSystem;

        struct KLS_FlowFieldGroup
        {
            uint32_t                                    m_Id = 0;
            bool                                        m_Active = false;
            bool                                        m_NeedsFullRebuild = false;

            KLS::rts::MoveGoal                          m_Goal;
            KLS_FlowField* m_Field = nullptr;
            KLS_FlowFieldScratch                        m_Scratch;
            uint32_t                                    m_MemberCount = 0;
        };

        class KLS_FlowFieldGroups final
        {
        public:
            KLS_FlowFieldGroups();
            ~KLS_FlowFieldGroups();

            KLS_FlowFieldGroups(const KLS_FlowFieldGroups&) = delete;
            KLS_FlowFieldGroups& operator=(const KLS_FlowFieldGroups&) = delete;
            KLS_FlowFieldGroups(KLS_FlowFieldGroups&&) noexcept = default;
            KLS_FlowFieldGroups& operator=(KLS_FlowFieldGroups&&) noexcept = default;

            bool create(const KLS_Map2D_Layer& layer,
                const KLS_FlowField_TraversalQuery& query,
                uint32_t maxGroups);

            bool cleanup();
            bool isInitialized() const noexcept;

            KLS_FlowFieldGroup* findOrCreateGroup(const KLS::rts::MoveGoal& goal);

            void addMember(uint32_t groupId, uint64_t entityId);
            void removeMember(uint32_t groupId, uint64_t entityId);
            uint32_t getGroupForEntity(uint64_t entityId) const;

            void update(KLS_Map2D_Layer& layer, KLS_JobSystem* jobs);

            KLS_FlowFieldGroup* getGroup(uint32_t groupId);
            const KLS_FlowFieldGroup* getGroup(uint32_t groupId) const;

            size_t getActiveGroupCount() const;
            size_t getPoolSize()         const;

            void setQuery(const KLS_FlowField_TraversalQuery& query);
            void markAllDirty();

        private:
            struct GoalKey
            {
                uint32_t x = 0;
                uint32_t z = 0;
                uint32_t r = 0;
                bool operator==(const GoalKey&) const = default;
            };
            struct GoalKeyHash
            {
                size_t operator()(const GoalKey& k) const noexcept
                {
                    size_t h = k.x;
                    h = h * 31 + k.z;
                    h = h * 31 + k.r;
                    return h;
                }
            };

            void RebuildOne(KLS_FlowFieldGroup* g,
                KLS_Map2D_Layer& layer,
                const std::vector<KLS_Map2D_DirtyRect>& dirtyRects,
                KLS_JobSystem* jobs);

            const KLS_Map2D_Layer* m_Layer = nullptr;
            KLS_FlowField_TraversalQuery m_Query;
            bool m_QueryChanged = false;

            std::vector<KLS_FlowFieldGroup> m_Groups;
            std::vector<std::unique_ptr<KLS_FlowField>> m_Fields;
            std::vector<uint32_t>           m_FreeGroupIds;
            std::vector<KLS_FlowFieldGroup*> m_RebuildList;

            std::unordered_map<GoalKey, uint32_t, GoalKeyHash> m_KeyToGroup;
            std::unordered_map<uint64_t, uint32_t>             m_EntityToGroup;

            void releaseGroup(uint32_t groupId);
        };

    } // namespace core
} // namespace KLS