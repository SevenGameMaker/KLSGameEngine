#include <KLS_Core/KLS_Map2D/_Include/KLS_FlowFieldGroups.h>

#include <KLS_Core/_Include/KLS_JobSystem.h>
#include <KLS_Core/_Include/_KLS_Defines.h>

#include <algorithm>
#include <vector>

namespace KLS
{
    namespace core
    {
        KLS_FlowFieldGroups::KLS_FlowFieldGroups() = default;
        KLS_FlowFieldGroups::~KLS_FlowFieldGroups() { cleanup(); }

        bool KLS_FlowFieldGroups::create(const KLS_Map2D_Layer& layer,
            const KLS_FlowField_TraversalQuery& query,
            uint32_t maxGroups)
        {
            cleanup();

            if (!layer.isInitialized() || maxGroups == 0) return KLS_FAILURE;

            m_Layer = &layer;
            m_Query = query;
            m_QueryChanged = false;

            try
            {
                m_Groups.resize(maxGroups);
                m_Fields.reserve(maxGroups);
                m_FreeGroupIds.reserve(maxGroups);

                for (uint32_t i = 0; i < maxGroups; ++i)
                {
                    auto field = std::make_unique<KLS_FlowField>();
                    if (!field->create(layer)) return KLS_FAILURE;
                    m_Fields.push_back(std::move(field));

                    m_Groups[i].m_Id = i + 1;
                    m_Groups[i].m_Active = false;
                    m_Groups[i].m_NeedsFullRebuild = false;
                    m_Groups[i].m_Field = m_Fields[i].get();
                    m_Groups[i].m_MemberCount = 0;

                    m_FreeGroupIds.push_back(m_Groups[i].m_Id);
                }
            }
            catch (...)
            {
                cleanup();
                return KLS_FAILURE;
            }

            m_KeyToGroup.reserve(maxGroups);
            m_EntityToGroup.reserve(maxGroups * 64);
            return KLS_SUCCESS;
        }

        bool KLS_FlowFieldGroups::cleanup()
        {
            m_Groups.clear();
            m_Fields.clear();
            m_FreeGroupIds.clear();
            m_KeyToGroup.clear();
            m_EntityToGroup.clear();
            m_Layer = nullptr;
            m_Query = {};
            m_QueryChanged = false;
            return KLS_SUCCESS;
        }

        bool KLS_FlowFieldGroups::isInitialized() const noexcept
        {
            return !m_Groups.empty();
        }

        KLS_FlowFieldGroup* KLS_FlowFieldGroups::findOrCreateGroup(const KLS::rts::MoveGoal& goal)
        {
            if (!isInitialized()) return nullptr;

            const GoalKey key{ goal.m_Center.m_X, goal.m_Center.m_Z, goal.m_Radius };

            auto existing = m_KeyToGroup.find(key);
            if (existing != m_KeyToGroup.end())
            {
                KLS_FlowFieldGroup* g = getGroup(existing->second);
                if (g && g->m_Active)
                    return g;
            }

            if (m_FreeGroupIds.empty()) return nullptr;

            const uint32_t groupId = m_FreeGroupIds.back();
            m_FreeGroupIds.pop_back();

            KLS_FlowFieldGroup* g = getGroup(groupId);
            if (!g) return nullptr;

            g->m_Active = true;
            g->m_NeedsFullRebuild = true;
            g->m_Goal = goal;
            g->m_Goal.m_Active = true;
            g->m_MemberCount = 0;

            if (g->m_Field) g->m_Field->clearGoals();

            m_KeyToGroup[key] = groupId;
            return g;
        }

        void KLS_FlowFieldGroups::addMember(uint32_t groupId, uint64_t entityId)
        {
            KLS_FlowFieldGroup* g = getGroup(groupId);
            if (!g || !g->m_Active) return;

            auto existing = m_EntityToGroup.find(entityId);
            if (existing != m_EntityToGroup.end())
            {
                if (existing->second == groupId) return;
                removeMember(existing->second, entityId);
            }

            m_EntityToGroup[entityId] = groupId;
            ++g->m_MemberCount;
        }

        void KLS_FlowFieldGroups::removeMember(uint32_t groupId, uint64_t entityId)
        {
            KLS_FlowFieldGroup* g = getGroup(groupId);
            if (!g) return;

            auto it = m_EntityToGroup.find(entityId);
            if (it == m_EntityToGroup.end() || it->second != groupId) return;

            m_EntityToGroup.erase(it);
            if (g->m_MemberCount > 0) --g->m_MemberCount;
        }

        uint32_t KLS_FlowFieldGroups::getGroupForEntity(uint64_t entityId) const
        {
            auto it = m_EntityToGroup.find(entityId);
            return it == m_EntityToGroup.end() ? 0u : it->second;
        }

        void KLS_FlowFieldGroups::update(KLS_Map2D_Layer& layer, KLS_JobSystem* jobs)
        {
            if (!isInitialized()) return;

            const auto& dirtyRects = layer.getDirtyRects();
            const bool hasDirty = !dirtyRects.empty();

            // Phase A: cull empty groups, collect groups needing rebuild.
            m_RebuildList.clear();
            for (KLS_FlowFieldGroup& g : m_Groups)
            {
                if (!g.m_Active) continue;

                if (g.m_MemberCount == 0)
                {
                    releaseGroup(g.m_Id);
                    continue;
                }

                if (!g.m_Field) continue;

                const bool fullRebuild = g.m_NeedsFullRebuild || m_QueryChanged;
                if (fullRebuild || hasDirty)
                    m_RebuildList.push_back(&g);
            }

            // Phase B: rebuild. Parallel when supported and > 1 group.
            if (jobs && m_RebuildList.size() > 1)
            {
                jobs->ParallelFor(0, m_RebuildList.size(), [this, &layer, &dirtyRects, jobs](size_t i)
                    {
                        RebuildOne(m_RebuildList[i], layer, dirtyRects, jobs);
                    });
            }
            else
            {
                for (KLS_FlowFieldGroup* g : m_RebuildList)
                    RebuildOne(g, layer, dirtyRects, nullptr);
            }

            m_RebuildList.clear();

            m_QueryChanged = false;
            layer.clearDirtyRects();
        }

        void KLS_FlowFieldGroups::RebuildOne(KLS_FlowFieldGroup* g,
            KLS_Map2D_Layer& layer,
            const std::vector<KLS_Map2D_DirtyRect>& dirtyRects,
            KLS_JobSystem* jobs)
        {
            const bool fullRebuild = g->m_NeedsFullRebuild || m_QueryChanged;

            if (fullRebuild)
            {
                g->m_Field->clearGoals();
                g->m_Field->addGoal(g->m_Goal.m_Center);

                if (g->m_Goal.m_Radius > 0)
                {
                    const int32_t r = static_cast<int32_t>(g->m_Goal.m_Radius);
                    const int32_t cx = static_cast<int32_t>(g->m_Goal.m_Center.m_X);
                    const int32_t cz = static_cast<int32_t>(g->m_Goal.m_Center.m_Z);
                    for (int32_t dz = -r; dz <= r; ++dz)
                    {
                        for (int32_t dx = -r; dx <= r; ++dx)
                        {
                            if (dx == 0 && dz == 0) continue;
                            const int32_t x = cx + dx;
                            const int32_t z = cz + dz;
                            if (x < 0 || z < 0) continue;
                            KLS_Map2D_CellCoord c;
                            c.m_X = static_cast<uint32_t>(x);
                            c.m_Z = static_cast<uint32_t>(z);
                            if (!layer.isValidCell(c)) continue;
                            if (!KLS::rts::isPassableStatic(layer, c)) continue;
                            g->m_Field->addGoal(c);
                        }
                    }
                }

                g->m_Field->rebuild(layer, m_Query, g->m_Scratch, jobs);
                g->m_NeedsFullRebuild = false;
            }
            else if (!dirtyRects.empty())
            {
                g->m_Field->rebuildRegion(layer, dirtyRects, m_Query, g->m_Scratch, jobs);
            }
        }

        KLS_FlowFieldGroup* KLS_FlowFieldGroups::getGroup(uint32_t groupId)
        {
            if (groupId == 0 || groupId > m_Groups.size()) return nullptr;
            return &m_Groups[groupId - 1];
        }

        const KLS_FlowFieldGroup* KLS_FlowFieldGroups::getGroup(uint32_t groupId) const
        {
            if (groupId == 0 || groupId > m_Groups.size()) return nullptr;
            return &m_Groups[groupId - 1];
        }

        size_t KLS_FlowFieldGroups::getActiveGroupCount() const
        {
            size_t n = 0;
            for (const auto& g : m_Groups) if (g.m_Active) ++n;
            return n;
        }

        size_t KLS_FlowFieldGroups::getPoolSize() const { return m_Groups.size(); }

        void KLS_FlowFieldGroups::setQuery(const KLS_FlowField_TraversalQuery& query)
        {
            m_Query = query;
            m_QueryChanged = true;
        }

        void KLS_FlowFieldGroups::markAllDirty()
        {
            for (auto& g : m_Groups)
                if (g.m_Active) g.m_NeedsFullRebuild = true;
        }

        void KLS_FlowFieldGroups::releaseGroup(uint32_t groupId)
        {
            KLS_FlowFieldGroup* g = getGroup(groupId);
            if (!g || !g->m_Active) return;

            for (auto it = m_EntityToGroup.begin(); it != m_EntityToGroup.end(); )
            {
                if (it->second == groupId) it = m_EntityToGroup.erase(it);
                else                       ++it;
            }

            const GoalKey key{ g->m_Goal.m_Center.m_X, g->m_Goal.m_Center.m_Z, g->m_Goal.m_Radius };
            m_KeyToGroup.erase(key);

            g->m_Active = false;
            g->m_NeedsFullRebuild = false;
            g->m_MemberCount = 0;
            g->m_Goal = {};

            if (g->m_Field) g->m_Field->clearGoals();

            m_FreeGroupIds.push_back(groupId);
        }

    } // namespace core
} // namespace KLS