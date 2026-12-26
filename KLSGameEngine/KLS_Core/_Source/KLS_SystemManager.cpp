#include <cmath>
#include <unordered_set>
#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <set>
#include <utility>

namespace KLS::core
{
    namespace
    {
        std::atomic<std::uint64_t> g_NextSystemManagerId{ 1 };
    }

    KLS_SystemManager::KLS_SystemManager() noexcept
        : m_ManagerId(g_NextSystemManagerId.fetch_add(1, std::memory_order_relaxed))
    {
        if (m_ManagerId == 0) m_ManagerId = g_NextSystemManagerId.fetch_add(1, std::memory_order_relaxed);
    }

    bool KLS_SystemManager::addSystem(std::shared_ptr<KLS_RenderPreparationSystem> system,
        KLS_RenderPreparationScope scope, std::string& error, std::vector<std::string> after)
    {
        if (m_RenderPreparationGraph == nullptr) { error = "Render-preparation manager is not bound"; return false; }
        return m_RenderPreparationGraph->addSystem(std::move(system), scope, error, std::move(after));
    }

    bool KLS_SystemManager::addSystem(std::shared_ptr<KLS_RendererModule> renderer, std::string& error)
    {
        if (m_RenderPipeline == nullptr) { error = "Renderer pipeline is not bound"; return false; }
        return m_RenderPipeline->addRenderer(std::move(renderer), error);
    }

    bool KLS_SystemManager::requestAddSystem(std::shared_ptr<KLS_RenderPreparationSystem> system,
        KLS_RenderPreparationScope scope, std::vector<std::string> after)
    {
        return m_RenderPreparationGraph != nullptr &&
            m_RenderPreparationGraph->requestAddNode(std::move(system), scope, std::move(after));
    }

    bool KLS_SystemManager::requestAddSystem(std::shared_ptr<KLS_RendererModule> renderer)
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->requestAddRenderer(std::move(renderer));
    }

    bool KLS_SystemManager::requestRemoveRenderPreparationSystem(KLS_RenderPreparationScope scope, std::string name)
    {
        return m_RenderPreparationGraph != nullptr && m_RenderPreparationGraph->requestRemoveNode(scope, std::move(name));
    }

    bool KLS_SystemManager::requestReplaceRenderPreparationOwner(
        std::string owner, std::vector<KLS_RenderPreparationRegistration> systems)
    {
        return m_RenderPreparationGraph != nullptr &&
            m_RenderPreparationGraph->requestReplaceOwner(std::move(owner), std::move(systems));
    }

    bool KLS_SystemManager::requestReplaceRendererOwner(
        std::string owner, std::vector<std::shared_ptr<KLS_RendererModule>> renderers)
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->requestReplaceOwner(std::move(owner), std::move(renderers));
    }

    bool KLS_SystemManager::requestReplaceOwnerSet(std::string owner, std::vector<KLS_SystemRegistration> systems,
        std::vector<KLS_RenderPreparationRegistration> preparation, std::vector<std::shared_ptr<KLS_RendererModule>> renderers)
    {
        if (owner.empty() || (!m_RenderPreparationGraph && !preparation.empty()) || (!m_RenderPipeline && !renderers.empty()))
            return false;
        const auto pending = std::find_if(m_PendingOwnerSets.begin(), m_PendingOwnerSets.end(),
            [&owner](const PendingOwnerSet& item) { return item.m_Owner == owner; });
        PendingOwnerSet replacement{ std::move(owner), std::move(systems), std::move(preparation), std::move(renderers) };
        if (pending != m_PendingOwnerSets.end()) *pending = std::move(replacement);
        else m_PendingOwnerSets.push_back(std::move(replacement));
        return true;
    }

    bool KLS_SystemManager::installSystems(std::string owner, std::vector<KLS_SystemRegistration> systems,
        std::vector<KLS_RenderPreparationRegistration> preparation,
        std::vector<std::shared_ptr<KLS_RendererModule>> renderers, std::string& error)
    {
        if (owner.empty()) { error = "System owner cannot be empty"; return false; }
        return replaceOwnerSet({ std::move(owner), std::move(systems), std::move(preparation), std::move(renderers) }, error);
    }

    bool KLS_SystemManager::replaceOwnerSet(const PendingOwnerSet& replacement, std::string& error)
    {
        // Stage each executor independently. No active schedule is modified until all validate.
        KLS_SystemManager simulation;
        simulation.m_Entries = m_Entries;
        simulation.m_NextSystemHandle = m_NextSystemHandle;
        if (!simulation.replaceSystemOwner(replacement.m_Owner, replacement.m_Systems, error)) return false;

        KLS_RenderPreparationGraph preparation;
        if (m_RenderPreparationGraph)
        {
            preparation.m_Nodes = m_RenderPreparationGraph->m_Nodes;
            preparation.m_Diagnostics = m_RenderPreparationGraph->m_Diagnostics;
            if (!preparation.replaceOwner({ replacement.m_Owner, replacement.m_Preparation }, error)) return false;
        }
        else if (!replacement.m_Preparation.empty()) { error = "Render-preparation graph is not bound"; return false; }

        KLS_RenderPipeline pipeline;
        if (m_RenderPipeline)
        {
            pipeline.m_Entries = m_RenderPipeline->m_Entries;
            if (!pipeline.replaceOwner(replacement.m_Owner, replacement.m_Renderers, error)) return false;
        }
        else if (!replacement.m_Renderers.empty()) { error = "Renderer pipeline is not bound"; return false; }

        m_Entries = std::move(simulation.m_Entries);
        m_NextSystemHandle = simulation.m_NextSystemHandle;
        if (m_RenderPreparationGraph)
        {
            m_RenderPreparationGraph->m_Nodes = std::move(preparation.m_Nodes);
            m_RenderPreparationGraph->m_Orders = std::move(preparation.m_Orders);
            m_RenderPreparationGraph->m_OrderDirty = false;
        }
        if (m_RenderPipeline)
        {
            m_RenderPipeline->m_Entries = std::move(pipeline.m_Entries);
            m_RenderPipeline->m_Order = std::move(pipeline.m_Order);
            m_RenderPipeline->m_OrderError.clear();
            ++m_RenderPipeline->m_TopologyVersion;
        }
        KLS_INFO("Owner set '{}' committed across executors", replacement.m_Owner);
        return true;
    }

    bool KLS_SystemManager::requestRemoveRenderer(std::string name)
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->requestRemoveRenderer(std::move(name));
    }

    bool KLS_SystemManager::requestRenderPreparationSystemEnabled(KLS_RenderPreparationScope scope,
        const std::string& name, bool enabled, std::string& error)
    {
        if (m_RenderPreparationGraph == nullptr) { error = "Render-preparation manager is not bound"; return false; }
        return m_RenderPreparationGraph->requestNodeEnabled(scope, name, enabled, error);
    }

    bool KLS_SystemManager::requestRendererEnabled(const std::string& name, bool enabled)
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->requestRendererEnabled(name, enabled);
    }

    bool KLS_SystemManager::requestRenderPreparationSystemPaused(KLS_RenderPreparationScope scope,
        const std::string& name, bool paused, std::string& error)
    {
        if (m_RenderPreparationGraph == nullptr) { error = "Render-preparation manager is not bound"; return false; }
        return m_RenderPreparationGraph->requestNodePaused(scope, name, paused, error);
    }

    bool KLS_SystemManager::requestRendererPaused(const std::string& name, bool paused)
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->requestRendererPaused(name, paused);
    }

    bool KLS_SystemManager::isRenderPreparationSystemPaused(KLS_RenderPreparationScope scope,
        const std::string& name) const noexcept
    {
        return m_RenderPreparationGraph != nullptr && m_RenderPreparationGraph->isNodePaused(scope, name);
    }

    bool KLS_SystemManager::isRendererPaused(const std::string& name) const noexcept
    {
        return m_RenderPipeline != nullptr && m_RenderPipeline->isRendererPaused(name);
    }
    bool KLS_SystemManager::requestAddSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase,
        std::vector<std::string> after)
    {
        if (!system) return false;
        m_PendingMutations.emplace_back([this, system = std::move(system), phase, after = std::move(after)]() mutable
        {
            std::string error;
            if (!addSystem(std::move(system), phase, error, std::move(after)))
                KLS_ERROR("Queued system addition failed at frame boundary: {}", error);
        });
        return true;
    }

    bool KLS_SystemManager::requestRemoveSystem(KLS_SystemPhase phase, std::string name)
    {
        m_PendingMutations.emplace_back([this, phase, name = std::move(name)]
        {
            std::string error;
            if (!removeSystem(phase, name, error)) KLS_ERROR("Queued system removal failed at frame boundary: {}", error);
        });
        return true;
    }

    bool KLS_SystemManager::requestRemoveSystem(KLS_SystemHandle handle)
    {
        if (!handle || handle.m_ManagerId != m_ManagerId ||
            std::none_of(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& entry)
            { return entry.m_Handle == handle.m_Id; })) return false;
        m_PendingMutations.emplace_back([this, handle]
        {
            const auto current = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& entry)
                { return entry.m_Handle == handle.m_Id; });
            if (current == m_Entries.end()) return;
            std::string error;
            if (!removeSystem(current->m_Phase, current->m_Name, error))
                KLS_ERROR("Queued system removal failed at frame boundary: {}", error);
        });
        return true;
    }

    bool KLS_SystemManager::requestReplaceSystemOwner(std::string owner,
        std::vector<KLS_SystemRegistration> systems)
    {
        if (owner.empty()) return false;
        const auto pending = std::find_if(m_PendingOwnerReplacements.begin(), m_PendingOwnerReplacements.end(),
            [&owner](const PendingOwnerReplacement& replacement) { return replacement.m_Owner == owner; });
        if (pending != m_PendingOwnerReplacements.end())
            pending->m_Systems = std::move(systems);
        else
            m_PendingOwnerReplacements.push_back({ std::move(owner), std::move(systems) });
        return true;
    }

    bool KLS_SystemManager::replaceSystemOwner(const std::string& owner,
        const std::vector<KLS_SystemRegistration>& systems, std::string& error)
    {
        error.clear();
        std::vector<Entry> candidate;
        candidate.reserve(m_Entries.size() + systems.size());
        for (const Entry& entry : m_Entries)
            if (owner.empty() || entry.m_Owner != owner) candidate.push_back(entry);

        for (const KLS_SystemRegistration& registration : systems)
        {
            if (registration.m_System == nullptr)
            {
                error = "Owner replacement contains a null system";
                return false;
            }
            if (std::dynamic_pointer_cast<KLS_RenderPreparationSystem>(registration.m_System) != nullptr)
            {
                error = "Render-preparation systems cannot be placed in a simulation owner set";
                return false;
            }
            const char* rawName = registration.m_System->getName();
            const std::string name = rawName != nullptr ? rawName : "";
            if (name.empty())
            {
                error = "Owner replacement contains a system with an empty name";
                return false;
            }
            if (std::any_of(candidate.begin(), candidate.end(), [&name, &registration](const Entry& entry)
                { return entry.m_Phase == registration.m_Phase && entry.m_Name == name; }))
            {
                error = "Owner replacement would register duplicate system name '" + name + "'";
                return false;
            }
            for (std::size_t dependencyIndex = 0; dependencyIndex < registration.m_After.size(); ++dependencyIndex)
            {
                const std::string& dependency = registration.m_After[dependencyIndex];
                if (dependency == name || std::find(registration.m_After.begin(),
                    registration.m_After.begin() + dependencyIndex, dependency) !=
                    registration.m_After.begin() + dependencyIndex)
                {
                    error = "Owner replacement dependencies must be unique and cannot be self references";
                    return false;
                }
            }
            if (m_NextSystemHandle == 0)
            {
                error = "System registration handle space is exhausted";
                return false;
            }
            candidate.push_back({ registration.m_System, registration.m_Phase, name,
                registration.m_After, owner, true, false, m_NextSystemHandle++ });
        }

        // Compile explicit ordering hints and typed packet edges together.
        std::vector<std::size_t> indegree(candidate.size(), 0);
        std::vector<std::vector<std::size_t>> dependents(candidate.size());
        const auto addEdge = [&](std::size_t from, std::size_t to)
        {
            if (from == to) return;
            auto& edges = dependents[from];
            if (std::find(edges.begin(), edges.end(), to) == edges.end())
            { edges.push_back(to); ++indegree[to]; }
        };
        std::vector<KLS_RenderSystemDataContract> contracts(candidate.size());
        for (std::size_t i = 0; i < candidate.size(); ++i)
        {
            candidate[i].m_System->describeDataflow(contracts[i]);
            candidate[i].m_Dataflow = contracts[i];
        }
        for (std::size_t i = 0; i < candidate.size(); ++i)
        {
            const Entry& entry = candidate[i];
            for (const auto& dependency : entry.m_After)
                for (std::size_t j = 0; j < candidate.size(); ++j)
                    if (candidate[j].m_Phase == entry.m_Phase && candidate[j].m_Name == dependency) addEdge(j, i);
            for (const auto& input : contracts[i].m_Inputs)
                for (std::size_t j = 0; j < candidate.size(); ++j)
                    if (i != j && candidate[j].m_Phase == entry.m_Phase)
                        for (const auto& output : contracts[j].m_Outputs)
                            if (output.m_Type == input.m_Type) addEdge(j, i);
        }
        for (std::size_t i = 0; i < candidate.size(); ++i)
            for (const auto& output : contracts[i].m_Outputs)
                if (output.m_Fallback)
                {
                    if (contracts[i].m_Outputs.size() != 1)
                    { error = "A fallback system must produce exactly one packet type"; return false; }
                    for (std::size_t j = 0; j < candidate.size(); ++j)
                        if (i != j && candidate[j].m_Phase == candidate[i].m_Phase)
                            for (const auto& primary : contracts[j].m_Outputs)
                                if (primary.m_Type == output.m_Type && !primary.m_Fallback) addEdge(j, i);
                }
        for (std::size_t i = 0; i < candidate.size(); ++i)
            for (const auto& output : contracts[i].m_Outputs)
            {
                std::size_t count = 0, fallback = 0;
                bool append = true;
                for (std::size_t j = 0; j < candidate.size(); ++j)
                    if (candidate[j].m_Phase == candidate[i].m_Phase)
                        for (const auto& other : contracts[j].m_Outputs)
                            if (other.m_Type == output.m_Type)
                            { ++count; if (other.m_Fallback) ++fallback; append = append && other.m_Merge == KLS_RenderPacketMerge::APPEND; }
                if (count > 1 && !append && !(count == 2 && fallback == 1)) { error = "Duplicate simulation packet producer"; return false; }
            }
        std::vector<Entry> ordered;
        ordered.reserve(candidate.size());
        std::vector<bool> emitted(candidate.size(), false);
        while (ordered.size() < candidate.size())
        {
            std::size_t next = 0;
            while (next < candidate.size() && (emitted[next] || indegree[next] != 0)) ++next;
            if (next == candidate.size())
            {
                error = "Simulation system dependencies contain a cycle";
                return false;
            }
            emitted[next] = true;
            ordered.push_back(std::move(candidate[next]));
            for (const std::size_t dependent : dependents[next]) --indegree[dependent];
        }

        for (const Entry& oldEntry : m_Entries)
        {
            if (oldEntry.m_Owner != owner) continue;
            m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(),
                [&oldEntry](const PendingState& state) { return state.m_Handle == oldEntry.m_Handle; }), m_PendingStates.end());
        }
        m_Entries = std::move(ordered);
        KLS_INFO("System owner '{}' atomically replaced with {} systems", owner, systems.size());
        return true;
    }
    bool KLS_SystemManager::addSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase,
        std::string& error, std::vector<std::string> after)
    {
        error.clear();
        if (system == nullptr)
        {
            error = "Cannot register a null system";
            return false;
        }
        if (std::dynamic_pointer_cast<KLS_RenderPreparationSystem>(system) != nullptr)
        {
            error = "Render-preparation systems must be registered with KLS_RenderPreparationGraph";
            return false;
        }
        const char* rawName = system->getName();
        const std::string name = rawName != nullptr ? rawName : "";
        if (name.empty())
        {
            error = "Cannot register a system with an empty name";
            return false;
        }
        if (std::any_of(m_Entries.begin(), m_Entries.end(), [&name, phase](const Entry& entry)
            { return entry.m_Phase == phase && entry.m_Name == name; }))
        {
            error = "A system with this name is already registered in the phase";
            return false;
        }
        for (std::size_t index = 0; index < after.size(); ++index)
        {
            const std::string& dependency = after[index];
            if (dependency == name || std::find(after.begin(), after.begin() + index, dependency) != after.begin() + index)
            {
                error = "System dependencies must be unique and cannot depend on the system itself";
                return false;
            }

        }
        if (m_NextSystemHandle == 0)
        {
            error = "System registration handle space is exhausted";
            return false;
        }
        const std::uint64_t handle = m_NextSystemHandle++;
        m_Entries.push_back({ std::move(system), phase, name, std::move(after), {}, true, false, handle });
        if (!replaceSystemOwner({}, {}, error)) { m_Entries.pop_back(); return false; }
        return true;
    }

    bool KLS_SystemManager::addSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase,
        KLS_SystemHandle& handle, std::string& error, std::vector<std::string> after)
    {
        handle = {};
        if (system == nullptr)
        {
            error = "Cannot register a null system";
            return false;
        }
        const std::string name = system->getName() != nullptr ? system->getName() : "";
        if (!addSystem(std::move(system), phase, error, std::move(after))) return false;
        handle = getSystemHandle(phase, name);
        return static_cast<bool>(handle);
    }

    KLS_SystemHandle KLS_SystemManager::getSystemHandle(KLS_SystemPhase phase, const std::string& name) const noexcept
    {
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& entry)
            { return entry.m_Phase == phase && entry.m_Name == name; });
        return found == m_Entries.end() ? KLS_SystemHandle{} : KLS_SystemHandle{ m_ManagerId, found->m_Handle };
    }

    bool KLS_SystemManager::removeSystem(KLS_SystemPhase phase, const std::string& name, std::string& error)
    {
        error.clear();
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& entry)
            { return entry.m_Phase == phase && entry.m_Name == name; });
        if (found == m_Entries.end())
        {
            error = "No system with this name is registered in the requested phase";
            return false;
        }
        const std::uint64_t removedHandle = found->m_Handle;
        m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(), [removedHandle](const PendingState& state)
            { return state.m_Handle == removedHandle; }), m_PendingStates.end());
        m_Entries.erase(found);
        return true;
    }

    bool KLS_SystemManager::removeSystem(KLS_SystemHandle handle, std::string& error)
    {
        error.clear();
        if (!handle || handle.m_ManagerId != m_ManagerId) { error = "System handle is invalid or belongs to another manager"; return false; }
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& entry)
            { return entry.m_Handle == handle.m_Id; });
        if (found == m_Entries.end()) { error = "System handle is stale or not registered"; return false; }
        return removeSystem(found->m_Phase, found->m_Name, error);
    }

    bool KLS_SystemManager::getEffectiveEnabledState(KLS_SystemPhase phase, const std::string& name) const noexcept
    {
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& candidate)
            { return candidate.m_Phase == phase && candidate.m_Name == name; });
        if (entry == m_Entries.end()) { return false; }
        bool enabled = entry->m_Enabled;
        for (const PendingState& pending : m_PendingStates)
        {
            if (pending.m_Handle == entry->m_Handle) { enabled = pending.m_Enabled; }
        }
        return enabled;
    }

    bool KLS_SystemManager::requestSystemEnabled(KLS_SystemPhase phase, const std::string& name,
        bool enabled, std::string& error)
    {
        error.clear();
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& candidate)
            { return candidate.m_Phase == phase && candidate.m_Name == name; });
        if (entry == m_Entries.end())
        {
            error = "No system with this name is registered in the requested phase";
            return false;
        }
        const std::uint64_t entryHandle = entry->m_Handle;

        const auto pending = std::find_if(m_PendingStates.begin(), m_PendingStates.end(), [entryHandle](const PendingState& state)
            { return state.m_Handle == entryHandle; });
        if (pending != m_PendingStates.end()) { pending->m_Enabled = enabled; }
        else { m_PendingStates.push_back({ phase, name, enabled, false, entryHandle }); }
        return true;
    }

    bool KLS_SystemManager::requestSystemEnabled(KLS_SystemHandle handle, bool enabled, std::string& error)
    {
        error.clear();
        if (!handle || handle.m_ManagerId != m_ManagerId) { error = "System handle is invalid or belongs to another manager"; return false; }
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& entry)
            { return entry.m_Handle == handle.m_Id; });
        if (found == m_Entries.end()) { error = "System handle is stale or not registered"; return false; }
        return requestSystemEnabled(found->m_Phase, found->m_Name, enabled, error);
    }

    bool KLS_SystemManager::requestSystemPaused(KLS_SystemPhase phase, const std::string& name,
        bool paused, std::string& error)
    {
        error.clear();
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& candidate)
            { return candidate.m_Phase == phase && candidate.m_Name == name; });
        if (entry == m_Entries.end()) { error = "No system with this name is registered in the requested phase"; return false; }
        const std::uint64_t entryHandle = entry->m_Handle;
        m_PendingMutations.emplace_back([this, entryHandle, name, paused]
        {
            const auto current = std::find_if(m_Entries.begin(), m_Entries.end(), [entryHandle](const Entry& candidate)
                { return candidate.m_Handle == entryHandle; });
            if (current == m_Entries.end()) return;
            current->m_Paused = paused;
            KLS_INFO("System '{}' {} at frame boundary", name, paused ? "paused" : "resumed");
        });
        return true;
    }

    bool KLS_SystemManager::requestSystemPaused(KLS_SystemHandle handle, bool paused, std::string& error)
    {
        error.clear();
        if (!handle || handle.m_ManagerId != m_ManagerId) { error = "System handle is invalid or belongs to another manager"; return false; }
        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& entry)
            { return entry.m_Handle == handle.m_Id; });
        if (found == m_Entries.end()) { error = "System handle is stale or not registered"; return false; }
        return requestSystemPaused(found->m_Phase, found->m_Name, paused, error);
    }

    bool KLS_SystemManager::isSystemPaused(KLS_SystemPhase phase, const std::string& name) const noexcept
    {
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& candidate)
            { return candidate.m_Phase == phase && candidate.m_Name == name; });
        return entry != m_Entries.end() && entry->m_Paused;
    }

    bool KLS_SystemManager::isSystemPaused(KLS_SystemHandle handle) const noexcept
    {
        if (!handle || handle.m_ManagerId != m_ManagerId) return false;
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& candidate)
            { return candidate.m_Handle == handle.m_Id; });
        return entry != m_Entries.end() && entry->m_Paused;
    }

    bool KLS_SystemManager::isSystemEnabled(KLS_SystemHandle handle) const noexcept
    {
        if (!handle || handle.m_ManagerId != m_ManagerId) return false;
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&handle](const Entry& candidate)
            { return candidate.m_Handle == handle.m_Id; });
        if (entry == m_Entries.end()) return false;
        bool enabled = entry->m_Enabled;
        for (const PendingState& pending : m_PendingStates)
            if (pending.m_Handle == entry->m_Handle) enabled = pending.m_Enabled;
        return enabled;
    }

    void KLS_SystemManager::applyPendingChanges()
    {
        std::vector<std::function<void()>> mutations;
        mutations.swap(m_PendingMutations);
        for (auto& mutation : mutations) mutation();
        std::vector<PendingOwnerReplacement> ownerReplacements;
        ownerReplacements.swap(m_PendingOwnerReplacements);
        for (const PendingOwnerReplacement& replacement : ownerReplacements)
        {
            std::string error;
            if (!replaceSystemOwner(replacement.m_Owner, replacement.m_Systems, error))
                KLS_ERROR("System owner '{}' replacement rejected at frame boundary: {}", replacement.m_Owner, error);
        }
        for (const PendingState& pending : m_PendingStates)
        {
            const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&pending](const Entry& candidate)
                { return candidate.m_Handle == pending.m_Handle; });
            if (entry == m_Entries.end() || entry->m_Enabled == pending.m_Enabled) { continue; }
            entry->m_Enabled = pending.m_Enabled;
            KLS_INFO("System '{}' {} at frame boundary", entry->m_Name, entry->m_Enabled ? "enabled" : "disabled");
            if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC))
                m_Diagnostics->event(KLS_DiagnosticSeverity::Info, "Systems",
                    entry->m_Name + (entry->m_Enabled ? " enabled" : " disabled"));
        }
        m_PendingStates.clear();
        for (Entry& entry : m_Entries) entry.m_System->commitPendingConfiguration();
        if (m_RenderPreparationGraph != nullptr)
        {
            if (m_RenderPreparationGraph->hasPendingChanges() && m_RenderPipeline) m_RenderPipeline->invalidateTopology();
            m_RenderPreparationGraph->applyPendingChanges();
        }
        if (m_RenderPipeline != nullptr) m_RenderPipeline->applyPendingChanges();
        std::vector<PendingOwnerSet> ownerSets;
        ownerSets.swap(m_PendingOwnerSets);
        for (const auto& replacement : ownerSets)
        {
            std::string error;
            if (!replaceOwnerSet(replacement, error))
                KLS_ERROR("Owner set '{}' rejected at frame boundary: {}", replacement.m_Owner, error);
        }
    }

    bool KLS_SystemManager::setFixedStepSeconds(double seconds) noexcept
    {
        if (!std::isfinite(seconds) || seconds <= 0.0) return false;
        m_FixedStepSeconds = seconds;
        m_FixedAccumulator = 0.0;
        return true;
    }

    bool KLS_SystemManager::update(const KLS_SystemUpdateContext& context, std::string& error) const
    {
        error.clear();
        const auto runPhase = [this, &error](KLS_SystemPhase phase, KLS_SystemUpdateContext frame)
        {
            KLS_RenderData packets;
            frame.m_Data = &packets;
            for (const Entry& entry : m_Entries)
            {
                if (entry.m_Phase != phase) continue;
                const bool tracing = m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC);
                const bool detailed = tracing && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED);
                const auto skip = [&](KLS_DiagnosticExecutionStatus status)
                { if (tracing) { ++entry.m_Skips; entry.m_Trace.skip(frame.m_FrameIndex, status); } };
                if (!entry.m_Enabled || entry.m_Paused)
                { skip(!entry.m_Enabled ? KLS_DiagnosticExecutionStatus::Disabled : KLS_DiagnosticExecutionStatus::Paused); continue; }
                const auto& contract = entry.m_Dataflow;
                bool ready = true;
                for (const auto& input : contract.m_Inputs)
                    if (input.m_Required && !packets.isAvailable(input.m_Type)) { ready = false; break; }
                if (!ready) { skip(KLS_DiagnosticExecutionStatus::MissingInput); continue; }
                if (!contract.m_Outputs.empty() && contract.m_Outputs.front().m_Fallback &&
                    packets.isAvailable(contract.m_Outputs.front().m_Type)) { skip(KLS_DiagnosticExecutionStatus::Fallback); continue; }
                for (const auto& output : contract.m_Outputs) output.m_Declare(packets);
                error.clear();
                if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING) && !entry.m_TimingMetric)
                    entry.m_TimingMetric = m_Diagnostics->registerMetric(
                        phase == KLS_SystemPhase::FIXED_UPDATE ? "Systems/Fixed" : "Systems/Update",
                        entry.m_Owner + "/" + entry.m_Name, KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
                KLS_DiagnosticScope timing(m_Diagnostics, entry.m_TimingMetric, frame.m_FrameIndex);
                if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC)) ++entry.m_Executions;
                if (tracing) entry.m_Trace.begin(frame.m_FrameIndex, contract, packets, detailed);
                const bool succeeded = entry.m_System->update(frame, error);
                if (!succeeded)
                {
                    if (tracing) entry.m_Trace.finish(contract, packets, false, detailed);
                    if (error.empty()) error = "System update failed";
                    error = entry.m_Name + ": " + error;
                    return false;
                }
                for (const auto& output : contract.m_Outputs) packets.markAvailable(output.m_Type);
                if (tracing) entry.m_Trace.finish(contract, packets, true, detailed);
                if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED) && !contract.m_Outputs.empty())
                {
                    if (!entry.m_PacketMetric) entry.m_PacketMetric = m_Diagnostics->registerMetric(
                        phase == KLS_SystemPhase::FIXED_UPDATE ? "Packets/Fixed" : "Packets/Update",
                        entry.m_Owner + "/" + entry.m_Name, KLS_DiagnosticUnit::COUNT);
                    std::size_t count = 0;
                    for (const auto& output : contract.m_Outputs) count += packets.countType(output.m_Type);
                    m_Diagnostics->record(entry.m_PacketMetric, static_cast<double>(count), frame.m_FrameIndex);
                }
            }
            return true;
        };

        const bool hasFixedSystems = std::any_of(m_Entries.begin(), m_Entries.end(), [](const Entry& entry)
        { return entry.m_Phase == KLS_SystemPhase::FIXED_UPDATE && entry.m_Enabled && !entry.m_Paused; });
        if (!hasFixedSystems) m_FixedAccumulator = 0.0;
        else if (std::isfinite(context.m_DeltaSeconds) && context.m_DeltaSeconds > 0.0)
        {
            m_FixedAccumulator += context.m_DeltaSeconds;
            KLS_SystemUpdateContext fixed = context;
            fixed.m_DeltaSeconds = m_FixedStepSeconds;
            while (m_FixedAccumulator >= m_FixedStepSeconds)
            {
                m_FixedAccumulator -= m_FixedStepSeconds;
                if (!runPhase(KLS_SystemPhase::FIXED_UPDATE, fixed)) return false;
            }
        }
        return runPhase(KLS_SystemPhase::UPDATE, context);
    }

	bool KLS_SystemManager::updateWhileSimulationPaused(const KLS_SystemUpdateContext& context, std::string& error) const
	{
		error.clear();
        KLS_RenderData packets;
        KLS_SystemUpdateContext frame = context;
        frame.m_Data = &packets;
		for (const Entry& entry : m_Entries)
		{
			if (entry.m_Phase != KLS_SystemPhase::UPDATE || !entry.m_Enabled || entry.m_Paused ||
				!entry.m_System->updateWhileSimulationPaused()) { continue; }
            const auto& contract = entry.m_Dataflow;
            bool ready = true;
            for (const auto& input : contract.m_Inputs)
                if (input.m_Required && !packets.isAvailable(input.m_Type)) { ready = false; break; }
            if (!ready) continue;
            if (!contract.m_Outputs.empty() && contract.m_Outputs.front().m_Fallback &&
                packets.isAvailable(contract.m_Outputs.front().m_Type)) continue;
            for (const auto& output : contract.m_Outputs) output.m_Declare(packets);
            error.clear();
            if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING) && !entry.m_TimingMetric)
                entry.m_TimingMetric = m_Diagnostics->registerMetric("Systems/Update",
                    entry.m_Owner + "/" + entry.m_Name, KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
            KLS_DiagnosticScope timing(m_Diagnostics, entry.m_TimingMetric, frame.m_FrameIndex);
            const bool tracing = m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC);
            const bool detailed = tracing && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED);
            if (tracing) { ++entry.m_Executions; entry.m_Trace.begin(frame.m_FrameIndex, contract, packets, detailed); }
			if (!entry.m_System->update(frame, error))
			{
                if (tracing) entry.m_Trace.finish(contract, packets, false, detailed);
				if (error.empty()) { error = "Paused system update failed"; }
				error = entry.m_Name + ": " + error;
				return false;
			}
            for (const auto& output : contract.m_Outputs) packets.markAvailable(output.m_Type);
            if (tracing) entry.m_Trace.finish(contract, packets, true, detailed);
		}
		return true;
	}

    void KLS_SystemManager::clear() noexcept
    {
        m_Entries.clear();
        m_FixedAccumulator = 0.0;
        m_PendingStates.clear();
        m_PendingMutations.clear();
        m_PendingOwnerReplacements.clear();
        m_PendingOwnerSets.clear();
    }

    std::vector<KLS_RegisteredSystemInfo> KLS_SystemManager::getRegisteredSystems() const
    {
        using Kind = KLS_RegisteredSystemKind;
        std::vector<KLS_RegisteredSystemInfo> result;
        std::unordered_set<std::type_index> available;
        const auto ready = [&available](const KLS_RenderSystemDataContract& contract)
        {
            for (const auto& input : contract.m_Inputs)
                if (input.m_Required && !available.contains(input.m_Type)) return false;
            if (!contract.m_Outputs.empty() && contract.m_Outputs.front().m_Fallback &&
                available.contains(contract.m_Outputs.front().m_Type)) return false;
            return true;
        };
        const auto publish = [&available](const KLS_RenderSystemDataContract& contract)
        { for (const auto& output : contract.m_Outputs) available.insert(output.m_Type); };
        for (const auto phase : { KLS_SystemPhase::FIXED_UPDATE, KLS_SystemPhase::UPDATE })
        {
            available.clear();
            for (const auto& entry : m_Entries)
            {
                if (entry.m_Phase != phase) continue;
                const bool run = entry.m_Enabled && !entry.m_Paused && ready(entry.m_Dataflow);
                result.push_back({ Kind::SIMULATION, entry.m_Name, entry.m_Owner, entry.m_Enabled, entry.m_Paused, run, phase });
                if (run) publish(entry.m_Dataflow);
            }
        }
        available.clear();
        if (m_RenderPreparationGraph)
        {
            const auto& graph = *m_RenderPreparationGraph;
            std::string error;
            if (graph.m_OrderDirty && !graph.validate(error)) return result;
            for (std::size_t scope = 0; scope < 2; ++scope)
                for (const std::size_t index : graph.m_Orders[scope])
                {
                    const auto& node = graph.m_Nodes[index];
                    const bool run = node.m_Enabled && !node.m_Paused && ready(node.m_Dataflow);
                    result.push_back({ scope == 0 ? Kind::SCENE_PREPARATION : Kind::VIEW_PREPARATION,
                        node.m_Name, node.m_Owner, node.m_Enabled, node.m_Paused, run });
                    if (run) publish(node.m_Dataflow);
                }
        }
        if (m_RenderPipeline)
        {
            const auto& pipeline = *m_RenderPipeline;
            for (std::size_t i = 0; i < pipeline.m_Entries.size(); ++i)
            {
                const auto& entry = pipeline.m_Entries[i];
                const bool ordered = std::find(pipeline.m_Order.begin(), pipeline.m_Order.end(), i) != pipeline.m_Order.end();
                KLS_RenderSystemDataContract contract;
                entry.m_Module->describeDataflow(contract);
                result.push_back({ Kind::RENDERER, entry.m_Name, entry.m_Owner, entry.m_Enabled,
                    entry.m_Paused, ordered && ready(contract) });
            }
        }
        return result;
    }

    void KLS_SystemManager::appendDiagnostics(KLS_DiagnosticSnapshot& snapshot) const
    {
        using Kind = KLS_RegisteredSystemKind;
        const auto systems = getRegisteredSystems();
        const std::size_t firstSystem = snapshot.m_Systems.size();
        std::unordered_set<std::type_index> available;
        std::string previousPhase;
        for (const auto& system : systems)
        {
            const char* phase = system.m_Kind == Kind::SIMULATION ?
                (system.m_Phase == KLS_SystemPhase::FIXED_UPDATE ? "Fixed" : "Update") :
                system.m_Kind == Kind::SCENE_PREPARATION ? "Scene" :
                system.m_Kind == Kind::VIEW_PREPARATION ? "View" : "Renderer";
            // Scene outputs remain available to view preparation and renderers.
            if (previousPhase != phase && (previousPhase.empty() || previousPhase == "Fixed" ||
                std::string_view(phase) == "Scene")) available.clear();
            previousPhase = phase;
            KLS_DiagnosticSystem item;
            item.m_Id = KLS_DiagnosticCombineId(KLS_DiagnosticId(phase),
                KLS_DiagnosticCombineId(KLS_DiagnosticId(system.m_Owner), KLS_DiagnosticId(system.m_Name)));
            item.m_Enabled = system.m_Enabled;
            item.m_Paused = system.m_Paused;
            item.m_Name = system.m_Name;
            item.m_Owner = system.m_Owner;
            item.m_Phase = phase;
            item.m_State = !system.m_Enabled ? "Off" : system.m_Paused ? "Paused" : system.m_Ready ? "Ready" : "Waiting";
            KLS_RenderSystemDataContract contract;
            if (system.m_Kind == Kind::SIMULATION)
            {
                const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&system](const Entry& entry)
                { return entry.m_Phase == system.m_Phase && entry.m_Name == system.m_Name; });
                if (found != m_Entries.end())
                {
                    contract = found->m_Dataflow;
                    item.m_LastExecution = found->m_Trace.get();
                    item.m_TimingMetric = found->m_TimingMetric;
                    item.m_Executions = found->m_Executions;
                    item.m_Skips = found->m_Skips;
                }
            }
            else if (system.m_Kind == Kind::SCENE_PREPARATION || system.m_Kind == Kind::VIEW_PREPARATION)
            {
                const auto scope = system.m_Kind == Kind::SCENE_PREPARATION ? KLS_RenderPreparationScope::SCENE : KLS_RenderPreparationScope::VIEW;
                const auto found = std::find_if(m_RenderPreparationGraph->m_Nodes.begin(), m_RenderPreparationGraph->m_Nodes.end(),
                    [&system, scope](const auto& node) { return node.m_Scope == scope && node.m_Name == system.m_Name; });
                if (found != m_RenderPreparationGraph->m_Nodes.end())
                {
                    contract = found->m_Dataflow;
                    item.m_LastExecution = found->m_Trace.get();
                    item.m_TimingMetric = found->m_TimingMetric;
                    item.m_Executions = found->m_Executions;
                    item.m_Skips = found->m_Skips;
                }
            }
            else if (m_RenderPipeline)
            {
                const auto found = std::find_if(m_RenderPipeline->m_Entries.begin(), m_RenderPipeline->m_Entries.end(),
                    [&system](const auto& entry) { return entry.m_Name == system.m_Name; });
                if (found != m_RenderPipeline->m_Entries.end())
                {
                    found->m_Module->describeDataflow(contract);
                    item.m_LastExecution = found->m_Trace.get();
                    item.m_TimingMetric = found->m_TimingMetric;
                    item.m_Executions = found->m_Trace.totalCalls();
                    item.m_Skips = found->m_Trace.totalSkips();
                }
            }
            for (const auto& input : contract.m_Inputs)
            {
                item.m_Inputs.emplace_back(input.m_Type.name());
                item.m_InputRequired.push_back(input.m_Required);
                if (system.m_Enabled && !system.m_Paused && input.m_Required && !available.contains(input.m_Type))
                    item.m_Reason += (item.m_Reason.empty() ? "Missing " : ", ") + std::string(input.m_Type.name());
            }
            for (const auto& output : contract.m_Outputs)
            {
                item.m_Outputs.emplace_back(output.m_Type.name());
                if (system.m_Enabled && !system.m_Paused && system.m_Ready) available.insert(output.m_Type);
            }
            if (system.m_Enabled && !system.m_Paused && !system.m_Ready && item.m_Reason.empty())
                item.m_Reason = "Fallback not needed or dependency unavailable";
            snapshot.m_Systems.push_back(std::move(item));
        }

        // Simulation phases use separate packet stores. Scene packets feed views and renderers.
        const auto compatible = [](const std::string& from, const std::string& to)
        {
            if (from == "Fixed" || from == "Update") return from == to;
            if (from == "Scene") return to == "Scene" || to == "View" || to == "Renderer";
            if (from == "View") return to == "View" || to == "Renderer";
            return false;
        };
        for (std::size_t to = firstSystem; to < snapshot.m_Systems.size(); ++to)
        {
            const auto& consumer = snapshot.m_Systems[to];
            for (std::size_t input = 0; input < consumer.m_Inputs.size(); ++input)
                for (std::size_t from = firstSystem; from < snapshot.m_Systems.size(); ++from)
                {
                    if (from == to) continue;
                    const auto& producer = snapshot.m_Systems[from];
                    if (!compatible(producer.m_Phase, consumer.m_Phase)) continue;
                    for (std::size_t output = 0; output < producer.m_Outputs.size(); ++output)
                        if (producer.m_Outputs[output] == consumer.m_Inputs[input])
                        {
                            KLS_DiagnosticLink link{ from, output, to, input,
                                producer.m_State == "Ready" && consumer.m_State == "Ready" };
                            link.m_PacketId = KLS_DiagnosticId(producer.m_Outputs[output]);
                            link.m_Id = KLS_DiagnosticCombineId(KLS_DiagnosticCombineId(producer.m_Id, link.m_PacketId), consumer.m_Id);
                            const auto& execution = producer.m_LastExecution;
                            if (execution.m_HasPacketSamples && output < execution.m_Outputs.size())
                            {
                                const auto& sample = execution.m_Outputs[output];
                                if (sample.m_Id == link.m_PacketId && sample.m_Available)
                                {
                                    link.m_HasSample = true;
                                    link.m_Frame = execution.m_Frame;
                                    link.m_Count = sample.m_Count;
                                }
                            }
                            snapshot.m_Links.push_back(link);
                        }
                }
        }
    }

    std::size_t KLS_SystemManager::getSystemCount(KLS_SystemPhase phase) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(m_Entries.begin(), m_Entries.end(), [phase](const Entry& entry)
            { return entry.m_Phase == phase; }));
    }

    std::size_t KLS_SystemManager::getEnabledSystemCount(KLS_SystemPhase phase) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(m_Entries.begin(), m_Entries.end(), [phase](const Entry& entry)
            { return entry.m_Phase == phase && entry.m_Enabled; }));
    }

    namespace
    {
        std::size_t RenderScopeIndex(KLS_RenderPreparationScope scope) noexcept
        {
            return scope == KLS_RenderPreparationScope::SCENE ? 0u : 1u;
        }
    }

    bool KLS_RenderPreparationGraph::requestAddNode(std::shared_ptr<KLS_RenderPreparationSystem> system,
        KLS_RenderPreparationScope scope, std::vector<std::string> after)
    {
        if (!system) return false;
        m_PendingMutations.emplace_back([this, system = std::move(system), scope, after = std::move(after)]() mutable
        {
            std::string error;
            KLS_RenderPreparationGraph candidate;
            candidate.m_Nodes = m_Nodes;
            if (!candidate.addNode(std::move(system), scope, error, std::move(after)) || !candidate.validate(error))
            {
                KLS_ERROR("Queued render-preparation addition rejected: {}", error);
                return;
            }
            m_Nodes = std::move(candidate.m_Nodes);
            m_Orders = std::move(candidate.m_Orders);
            m_OrderDirty = false;
        });
        return true;
    }

    bool KLS_RenderPreparationGraph::requestRemoveNode(KLS_RenderPreparationScope scope, std::string name)
    {
        m_PendingMutations.emplace_back([this, scope, name = std::move(name)]
        {
            std::string error;
            if (!removeNode(scope, name, error)) KLS_ERROR("Queued render-preparation removal failed at frame boundary: {}", error);
        });
        return true;
    }

    bool KLS_RenderPreparationGraph::requestReplaceOwner(
        std::string owner, std::vector<KLS_RenderPreparationRegistration> systems)
    {
        if (owner.empty()) return false;
        const auto pending = std::find_if(m_PendingOwnerReplacements.begin(), m_PendingOwnerReplacements.end(),
            [&owner](const PendingOwnerReplacement& entry) { return entry.m_Owner == owner; });
        if (pending != m_PendingOwnerReplacements.end()) pending->m_Systems = std::move(systems);
        else m_PendingOwnerReplacements.push_back({ std::move(owner), std::move(systems) });
        return true;
    }

    bool KLS_RenderPreparationGraph::replaceOwner(const PendingOwnerReplacement& replacement, std::string& error)
    {
        KLS_RenderPreparationGraph candidate;
        candidate.m_Diagnostics = m_Diagnostics;
        for (const Node& node : m_Nodes)
            if (node.m_Owner != replacement.m_Owner) candidate.m_Nodes.push_back(node);

        for (const KLS_RenderPreparationRegistration& registration : replacement.m_Systems)
        {
            if (!candidate.addNode(registration.m_System, registration.m_Scope, error, registration.m_After))
                return false;
            candidate.m_Nodes.back().m_Owner = replacement.m_Owner;
        }
        if (!candidate.validate(error)) return false;

        for (const Node& node : m_Nodes)
        {
            if (node.m_Owner != replacement.m_Owner) continue;
            m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(),
                [&node](const PendingState& state)
                { return state.m_Scope == node.m_Scope && state.m_Name == node.m_Name; }), m_PendingStates.end());
        }
        m_Nodes = std::move(candidate.m_Nodes);
        m_Orders = std::move(candidate.m_Orders);
        m_OrderDirty = false;
        KLS_INFO("Render-preparation owner '{}' replaced with {} nodes", replacement.m_Owner, replacement.m_Systems.size());
        return true;
    }
    bool KLS_RenderPreparationGraph::addNode(std::shared_ptr<KLS_RenderPreparationSystem> system,
        KLS_RenderPreparationScope scope, std::string& error, std::vector<std::string> after)
    {
        error.clear();
        if (!system) { error = "Cannot register a null render-preparation node"; return false; }
        if (std::any_of(m_Nodes.begin(), m_Nodes.end(), [&system](const Node& node)
            { return node.m_System == system; }))
        {
            error = "A render-preparation system cannot be registered more than once";
            return false;
        }
        const char* rawName = system->getName();
        const std::string name = rawName != nullptr ? rawName : "";
        if (name.empty()) { error = "Cannot register a render-preparation node with an empty name"; return false; }
        if (std::any_of(m_Nodes.begin(), m_Nodes.end(), [&name, scope](const Node& node)
            { return node.m_Scope == scope && node.m_Name == name; }))
        {
            error = "A render-preparation node with this name is already registered in the scope";
            return false;
        }
        for (std::size_t index = 0; index < after.size(); ++index)
        {
            if (after[index] == name || std::find(after.begin(), after.begin() + index, after[index]) != after.begin() + index)
            {
                error = "Render-preparation dependencies must be unique and cannot depend on the node itself";
                return false;
            }
        }
        KLS_RenderSystemDataContract dataflow;
        system->describeDataflow(dataflow);
        for (std::size_t i = 0; i < dataflow.m_Inputs.size(); ++i)
        {
            if (std::any_of(dataflow.m_Inputs.begin(), dataflow.m_Inputs.begin() + i,
                [&dataflow, i](const KLS_RenderPacketInput& input) { return input.m_Type == dataflow.m_Inputs[i].m_Type; }))
            {
                error = "Render-preparation node '" + name + "' declares an input packet more than once";
                return false;
            }
        }
        for (std::size_t i = 0; i < dataflow.m_Outputs.size(); ++i)
        {
            if (dataflow.m_Outputs[i].m_Declare == nullptr || std::any_of(dataflow.m_Outputs.begin(), dataflow.m_Outputs.begin() + i,
                [&dataflow, i](const KLS_RenderPacketOutput& output) { return output.m_Type == dataflow.m_Outputs[i].m_Type; }))
            {
                error = "Render-preparation node '" + name + "' declares an invalid or duplicate output packet";
                return false;
            }
        }
        m_Nodes.push_back({ std::move(system), std::move(dataflow), scope, name, std::move(after), true });
        m_OrderDirty = true;
        return true;
    }

    bool KLS_RenderPreparationGraph::removeNode(KLS_RenderPreparationScope scope, const std::string& name,
        std::string& error)
    {
        error.clear();
        const auto found = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& node)
            { return node.m_Scope == scope && node.m_Name == name; });
        if (found == m_Nodes.end())
        {
            error = "No render-preparation system with this name is registered in the requested scope";
            return false;
        }
        m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(), [&scope, &name](const PendingState& state)
            { return state.m_Scope == scope && state.m_Name == name; }), m_PendingStates.end());
        m_Nodes.erase(found);
        m_OrderDirty = true;
        return true;
    }

    bool KLS_RenderPreparationGraph::getEffectiveEnabledState(KLS_RenderPreparationScope scope,
        const std::string& name) const noexcept
    {
        const auto node = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& candidate)
            { return candidate.m_Scope == scope && candidate.m_Name == name; });
        if (node == m_Nodes.end()) return false;
        bool enabled = node->m_Enabled;
        for (const PendingState& pending : m_PendingStates)
        {
            if (pending.m_Scope == scope && pending.m_Name == name) enabled = pending.m_Enabled;
        }
        return enabled;
    }

    bool KLS_RenderPreparationGraph::requestNodeEnabled(KLS_RenderPreparationScope scope,
        const std::string& name, bool enabled, std::string& error)
    {
        error.clear();
        const auto node = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& candidate)
            { return candidate.m_Scope == scope && candidate.m_Name == name; });
        if (node == m_Nodes.end()) { error = "No render-preparation node with this name is registered in the scope"; return false; }

        const auto pending = std::find_if(m_PendingStates.begin(), m_PendingStates.end(), [&scope, &name](const PendingState& state)
            { return state.m_Scope == scope && state.m_Name == name; });
        if (pending != m_PendingStates.end()) pending->m_Enabled = enabled;
        else m_PendingStates.push_back({ scope, name, enabled });
        return true;
    }

    bool KLS_RenderPreparationGraph::requestNodePaused(KLS_RenderPreparationScope scope,
        const std::string& name, bool paused, std::string& error)
    {
        error.clear();
        const auto node = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& candidate)
            { return candidate.m_Scope == scope && candidate.m_Name == name; });
        if (node == m_Nodes.end()) { error = "No render-preparation node with this name is registered in the scope"; return false; }
        m_PendingMutations.emplace_back([this, scope, name, paused]
        {
            const auto current = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& candidate)
                { return candidate.m_Scope == scope && candidate.m_Name == name; });
            if (current == m_Nodes.end()) return;
            current->m_Paused = paused;
            KLS_INFO("Render-preparation node '{}' {} at frame boundary", name, paused ? "paused" : "resumed");
        });
        return true;
    }

    bool KLS_RenderPreparationGraph::isNodePaused(KLS_RenderPreparationScope scope,
        const std::string& name) const noexcept
    {
        const auto node = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& candidate)
            { return candidate.m_Scope == scope && candidate.m_Name == name; });
        return node != m_Nodes.end() && node->m_Paused;
    }

    void KLS_RenderPreparationGraph::applyPendingChanges()
    {
        std::vector<std::function<void()>> mutations;
        mutations.swap(m_PendingMutations);
        for (auto& mutation : mutations) mutation();
        std::vector<PendingOwnerReplacement> replacements;
        replacements.swap(m_PendingOwnerReplacements);
        for (const PendingOwnerReplacement& replacement : replacements)
        {
            std::string error;
            if (!replaceOwner(replacement, error))
                KLS_ERROR("Render-preparation owner '{}' replacement rejected at frame boundary: {}", replacement.m_Owner, error);
        }
        for (const PendingState& pending : m_PendingStates)
        {
            const auto node = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&pending](const Node& candidate)
                { return candidate.m_Scope == pending.m_Scope && candidate.m_Name == pending.m_Name; });
            if (node == m_Nodes.end() || node->m_Enabled == pending.m_Enabled) continue;
            node->m_Enabled = pending.m_Enabled;
            KLS_INFO("Render-preparation node '{}' {} at frame boundary", node->m_Name, node->m_Enabled ? "enabled" : "disabled");
        }
        m_PendingStates.clear();
        for (Node& node : m_Nodes) node.m_System->commitPendingConfiguration();
    }

    bool KLS_RenderPreparationGraph::buildOrder(KLS_RenderPreparationScope scope,
        std::vector<std::size_t>& order, std::string& error) const
    {
        order.clear();
        error.clear();
        const auto sceneScope = KLS_RenderPreparationScope::SCENE;
        std::vector<std::size_t> scopedNodes;
        for (std::size_t index = 0; index < m_Nodes.size(); ++index)
        {
            if (m_Nodes[index].m_Scope == scope) scopedNodes.push_back(index);
        }

        std::vector<std::vector<std::size_t>> dependents(m_Nodes.size());
        std::vector<std::size_t> indegree(m_Nodes.size(), 0);
        const auto addEdge = [&dependents, &indegree](std::size_t producer, std::size_t consumer)
        {
            if (producer == consumer) return;
            auto& targets = dependents[producer];
            if (std::find(targets.begin(), targets.end(), consumer) != targets.end()) return;
            targets.push_back(consumer);
            ++indegree[consumer];
        };

        for (const std::size_t index : scopedNodes)
        {
            for (const std::string& dependency : m_Nodes[index].m_After)
            {
                const auto found = std::find_if(m_Nodes.begin(), m_Nodes.end(), [scope, &dependency](const Node& candidate)
                    { return candidate.m_Scope == scope && candidate.m_Name == dependency; });
                if (found == m_Nodes.end()) continue; // optional ordering hint
                addEdge(static_cast<std::size_t>(std::distance(m_Nodes.begin(), found)), index);
            }

            for (const KLS_RenderPacketInput& input : m_Nodes[index].m_Dataflow.m_Inputs)
            {
                std::vector<std::size_t> producers;
                for (std::size_t candidate = 0; candidate < m_Nodes.size(); ++candidate)
                {
                    const Node& producer = m_Nodes[candidate];
                    const bool scopeCanFeed = producer.m_Scope == scope ||
                        (scope == KLS_RenderPreparationScope::VIEW && producer.m_Scope == sceneScope);
                    if (!scopeCanFeed) continue;
                    if (std::any_of(producer.m_Dataflow.m_Outputs.begin(), producer.m_Dataflow.m_Outputs.end(),
                        [&input](const KLS_RenderPacketOutput& output) { return output.m_Type == input.m_Type; }))
                        producers.push_back(candidate);
                }
                if (producers.empty() && scope == KLS_RenderPreparationScope::SCENE)
                {
                    for (const Node& other : m_Nodes)
                        if (other.m_Scope == KLS_RenderPreparationScope::VIEW &&
                            std::any_of(other.m_Dataflow.m_Outputs.begin(), other.m_Dataflow.m_Outputs.end(),
                                [&input](const auto& output) { return output.m_Type == input.m_Type; }))
                        { error = "Scene preparation cannot consume a view-only packet"; return false; }
                }
                // Missing required producers leave the consumer dormant until one is registered.
                for (const std::size_t producer : producers)
                    if (m_Nodes[producer].m_Scope == scope) addEdge(producer, index);
            }
        }

        // Fallback producers execute after the primary, before all consumers.
        for (const std::size_t index : scopedNodes)
        {
            for (const auto& output : m_Nodes[index].m_Dataflow.m_Outputs)
            {
                if (!output.m_Fallback) continue;
                if (m_Nodes[index].m_Dataflow.m_Outputs.size() != 1)
                { error = "A fallback system must produce exactly one packet type"; return false; }
                for (const std::size_t primary : scopedNodes)
                    if (primary != index && std::any_of(m_Nodes[primary].m_Dataflow.m_Outputs.begin(),
                        m_Nodes[primary].m_Dataflow.m_Outputs.end(), [&](const auto& p)
                        { return p.m_Type == output.m_Type && !p.m_Fallback; }))
                        addEdge(primary, index);
            }
        }

        // A packet with multiple producers is legal only when every producer declares append semantics.
        for (std::size_t i = 0; i < m_Nodes.size(); ++i)
        {
            for (const KLS_RenderPacketOutput& output : m_Nodes[i].m_Dataflow.m_Outputs)
            {
                std::size_t producerCount = 0;
                bool allAppend = true;
                std::size_t primaryCount = 0, fallbackCount = 0;
                for (const Node& producer : m_Nodes)
                {
                    if (producer.m_Scope != m_Nodes[i].m_Scope) continue;
                    const auto found = std::find_if(producer.m_Dataflow.m_Outputs.begin(), producer.m_Dataflow.m_Outputs.end(),
                        [&output](const KLS_RenderPacketOutput& candidate) { return candidate.m_Type == output.m_Type; });
                    if (found == producer.m_Dataflow.m_Outputs.end()) continue;
                    ++producerCount;
                    if (found->m_Fallback) ++fallbackCount; else ++primaryCount;
                    allAppend = allAppend && found->m_Merge == KLS_RenderPacketMerge::APPEND;
                }
                if (producerCount > 1 && !allAppend && !(primaryCount == 1 && fallbackCount == 1))
                {
                    error = "Render packet has multiple producers but is not declared APPEND by all producers";
                    return false;
                }
                for (const Node& otherScopeProducer : m_Nodes)
                {
                    if (otherScopeProducer.m_Scope == m_Nodes[i].m_Scope) continue;
                    if (std::any_of(otherScopeProducer.m_Dataflow.m_Outputs.begin(), otherScopeProducer.m_Dataflow.m_Outputs.end(),
                        [&output](const KLS_RenderPacketOutput& candidate) { return candidate.m_Type == output.m_Type; }))
                    {
                        error = "A render packet type cannot be produced in both scene and view scopes";
                        return false;
                    }
                }
            }
        }

        std::set<std::size_t> ready;
        for (const std::size_t index : scopedNodes) if (indegree[index] == 0) ready.insert(index);
        while (!ready.empty())
        {
            const std::size_t current = *ready.begin();
            ready.erase(ready.begin());
            order.push_back(current);
            for (const std::size_t dependent : dependents[current])
            {
                if (--indegree[dependent] == 0) ready.insert(dependent);
            }
        }
        if (order.size() != scopedNodes.size())
        {
            error = "Render-preparation dependency cycle detected in the " +
                std::string(scope == KLS_RenderPreparationScope::SCENE ? "scene" : "view") + " graph";
            order.clear();
            return false;
        }
        return true;
    }

    bool KLS_RenderPreparationGraph::validate(std::string& error) const
    {
        std::array<std::vector<std::size_t>, 2> orders;
        if (!buildOrder(KLS_RenderPreparationScope::SCENE, orders[0], error) ||
            !buildOrder(KLS_RenderPreparationScope::VIEW, orders[1], error)) return false;
        m_Orders = std::move(orders);
        m_OrderDirty = false;
        return true;
    }

    bool KLS_RenderPreparationGraph::prepareScene(const KLS_RenderFrameContext& context,
        KLS_RenderData& output, std::string& error) const
    {
        return prepare(KLS_RenderPreparationScope::SCENE, context, output, error);
    }

    bool KLS_RenderPreparationGraph::prepareView(const KLS_RenderFrameContext& context,
        KLS_RenderData& output, std::string& error) const
    {
        return prepare(KLS_RenderPreparationScope::VIEW, context, output, error);
    }

    bool KLS_RenderPreparationGraph::prepare(KLS_RenderPreparationScope scope,
        const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const
    {
        if (m_OrderDirty && !validate(error)) return false;
        error.clear();
        // Materialize declared channels before producers run. A disabled producer therefore
        // supplies a valid empty packet, never stale output retained from an earlier frame.
        for (const Node& node : m_Nodes)
        {
            if (node.m_Scope != scope) continue;
            for (const KLS_RenderPacketOutput& outputPacket : node.m_Dataflow.m_Outputs)
                outputPacket.m_Declare(output);
        }
        const auto& order = m_Orders[RenderScopeIndex(scope)];
        for (const std::size_t index : order)
        {
            const Node& node = m_Nodes[index];
            const bool tracing = m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC);
            const bool detailed = tracing && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED);
            const auto skip = [&](KLS_DiagnosticExecutionStatus status)
            { if (tracing) { ++node.m_Skips; node.m_Trace.skip(context.m_FrameIndex, status); } };
            if (!node.m_Enabled || node.m_Paused)
            { skip(!node.m_Enabled ? KLS_DiagnosticExecutionStatus::Disabled : KLS_DiagnosticExecutionStatus::Paused); continue; }
            bool ready = true;
            for (const auto& input : node.m_Dataflow.m_Inputs)
                if (input.m_Required && !output.isAvailable(input.m_Type)) { ready = false; break; }
            if (!ready) { skip(KLS_DiagnosticExecutionStatus::MissingInput); continue; }
            // A fallback owns one output and runs only when no primary published it.
            if (!node.m_Dataflow.m_Outputs.empty() && node.m_Dataflow.m_Outputs.front().m_Fallback &&
                output.isAvailable(node.m_Dataflow.m_Outputs.front().m_Type)) { skip(KLS_DiagnosticExecutionStatus::Fallback); continue; }
            if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING) && !node.m_TimingMetric)
                node.m_TimingMetric = m_Diagnostics->registerMetric(
                    node.m_Scope == KLS_RenderPreparationScope::SCENE ? "Systems/Scene" : "Systems/View",
                    node.m_Name, KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
            KLS_DiagnosticScope timing(m_Diagnostics, node.m_TimingMetric, context.m_FrameIndex);
            if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC)) ++node.m_Executions;
            if (tracing) node.m_Trace.begin(context.m_FrameIndex, node.m_Dataflow, output, detailed);
            if (!node.m_System->prepareRender(context, output, error))
            {
                if (tracing) node.m_Trace.finish(node.m_Dataflow, output, false, detailed);
                if (error.empty()) error = "Render preparation failed";
                error = node.m_Name + ": " + error;
                return false;
            }
            for (const auto& packet : node.m_Dataflow.m_Outputs) output.markAvailable(packet.m_Type);
            if (tracing) node.m_Trace.finish(node.m_Dataflow, output, true, detailed);
            if (m_Diagnostics && m_Diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED) && !node.m_Dataflow.m_Outputs.empty())
            {
                if (!node.m_PacketMetric) node.m_PacketMetric = m_Diagnostics->registerMetric(
                    scope == KLS_RenderPreparationScope::SCENE ? "Packets/Scene" : "Packets/View",
                    node.m_Name, KLS_DiagnosticUnit::COUNT);
                std::size_t count = 0;
                for (const auto& packet : node.m_Dataflow.m_Outputs) count += output.countType(packet.m_Type);
                m_Diagnostics->record(node.m_PacketMetric, static_cast<double>(count), context.m_FrameIndex);
            }
        }
        return true;
    }

    void KLS_RenderPreparationGraph::clear() noexcept
    {
        m_Nodes.clear();
        m_PendingStates.clear();
        m_PendingMutations.clear();
        m_PendingOwnerReplacements.clear();
        for (auto& order : m_Orders) order.clear();
        m_OrderDirty = true;
    }

    std::size_t KLS_RenderPreparationGraph::nodeCount(KLS_RenderPreparationScope scope) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(m_Nodes.begin(), m_Nodes.end(), [scope](const Node& node)
            { return node.m_Scope == scope; }));
    }

    std::size_t KLS_RenderPreparationGraph::enabledNodeCount(KLS_RenderPreparationScope scope) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(m_Nodes.begin(), m_Nodes.end(), [scope](const Node& node)
            { return node.m_Scope == scope && node.m_Enabled; }));
    }

    bool KLS_RenderPreparationGraph::isNodeEnabled(KLS_RenderPreparationScope scope, const std::string& name) const noexcept
    {
        return getEffectiveEnabledState(scope, name);
    }

}

namespace KLS::core
{
    bool KLS_RenderPipeline::requestReplaceOwner(std::string owner,
        std::vector<std::shared_ptr<KLS_RendererModule>> renderers)
    {
        if (owner.empty()) return false;
        const auto pending = std::find_if(m_PendingOwners.begin(), m_PendingOwners.end(),
            [&owner](const PendingOwner& item) { return item.m_Name == owner; });
        if (pending != m_PendingOwners.end()) pending->m_Renderers = std::move(renderers);
        else m_PendingOwners.push_back({ std::move(owner), std::move(renderers) });
        return true;
    }

    bool KLS_RenderPipeline::replaceOwner(const std::string& owner,
        const std::vector<std::shared_ptr<KLS_RendererModule>>& renderers, std::string& error)
    {
        error.clear();
        // Build the complete candidate first, allowing dependencies in any registration order.
        KLS_RenderPipeline candidate;
        for (const Entry& entry : m_Entries)
            if (entry.m_Owner != owner) candidate.m_Entries.push_back(entry);

        for (const auto& renderer : renderers)
        {
            if (!renderer || !renderer->getName() || !*renderer->getName())
            {
                error = "Renderer must have a nonempty name";
                return false;
            }
            const std::string name = renderer->getName();
            if (std::any_of(candidate.m_Entries.begin(), candidate.m_Entries.end(), [&](const Entry& entry)
                { return entry.m_Name == name || entry.m_Module == renderer; }))
            {
                error = "Duplicate renderer name or instance: " + name;
                return false;
            }
            KLS_RenderSystemDataContract contract;
            renderer->describeDataflow(contract);
            for (std::size_t i = 0; i < contract.m_Inputs.size(); ++i)
            {
                for (std::size_t j = 0; j < i; ++j)
                    if (contract.m_Inputs[i].m_Type == contract.m_Inputs[j].m_Type)
                    {
                        error = "Duplicate renderer input: " + name;
                        return false;
                    }
            }
            candidate.m_Entries.push_back({ renderer, name, true, false, owner });
        }

        for (const Entry& entry : candidate.m_Entries)
        {
            if (!entry.m_Enabled) continue;
            const auto dependencies = entry.m_Module->getDependencies();
            for (std::size_t i = 0; i < dependencies.size(); ++i)
            {
                const auto& dependency = dependencies[i];
                if (dependency == entry.m_Name || std::find(dependencies.begin(), dependencies.begin() + i, dependency) != dependencies.begin() + i)
                {
                    error = "Invalid renderer dependency '" + dependency + "' for '" + entry.m_Name + "'";
                    return false;
                }
            }
        }
        candidate.rebuildOrder();
        if (!candidate.validate(error)) return false;
        m_Entries = std::move(candidate.m_Entries);
        m_Order = std::move(candidate.m_Order);
        m_OrderError.clear();
        ++m_TopologyVersion;
        KLS_INFO("Renderer owner '{}' replaced with {} modules", owner, renderers.size());
        return true;
    }
}
