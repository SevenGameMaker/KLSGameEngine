#include <KLS_Core/_Include/KLS_SystemManager.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <chrono>
#include <set>
#include <utility>

namespace KLS::core
{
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
            const bool foundEarlierDependency = std::any_of(m_Entries.begin(), m_Entries.end(),
                [&dependency, phase](const Entry& entry) { return entry.m_Phase == phase && entry.m_Name == dependency; });
            if (!foundEarlierDependency)
            {
                error = "System dependency '" + dependency + "' must be registered earlier in the same phase";
                return false;
            }
            if (!getEffectiveEnabledState(phase, dependency))
            {
                error = "System dependency '" + dependency + "' must be enabled before registering this system";
                return false;
            }
        }
        m_Entries.push_back({ std::move(system), phase, name, std::move(after), true });
        return true;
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
        const auto dependent = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& entry)
            { return entry.m_Phase == phase && std::find(entry.m_After.begin(), entry.m_After.end(), name) != entry.m_After.end(); });
        if (dependent != m_Entries.end())
        {
            error = "Cannot remove system '" + name + "' while system '" + dependent->m_Name + "' depends on it";
            return false;
        }
        m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(), [&phase, &name](const PendingState& state)
            { return state.m_Phase == phase && state.m_Name == name; }), m_PendingStates.end());
        m_Entries.erase(found);
        return true;
    }

    bool KLS_SystemManager::getEffectiveEnabledState(KLS_SystemPhase phase, const std::string& name) const noexcept
    {
        const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&phase, &name](const Entry& candidate)
            { return candidate.m_Phase == phase && candidate.m_Name == name; });
        if (entry == m_Entries.end()) { return false; }
        bool enabled = entry->m_Enabled;
        for (const PendingState& pending : m_PendingStates)
        {
            if (pending.m_Phase == phase && pending.m_Name == name) { enabled = pending.m_Enabled; }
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

        if (enabled)
        {
            for (const std::string& dependency : entry->m_After)
            {
                if (!getEffectiveEnabledState(phase, dependency))
                {
                    error = "Cannot enable system '" + name + "' while dependency '" + dependency + "' is disabled";
                    return false;
                }
            }
        }
        else
        {
            for (const Entry& candidate : m_Entries)
            {
                if (candidate.m_Phase != phase || candidate.m_Name == name ||
                    !getEffectiveEnabledState(phase, candidate.m_Name)) { continue; }
                if (std::find(candidate.m_After.begin(), candidate.m_After.end(), name) != candidate.m_After.end())
                {
                    const auto pendingDisable = std::find_if(m_PendingStates.rbegin(), m_PendingStates.rend(),
                        [&candidate, phase](const PendingState& pending)
                        { return pending.m_Phase == phase && pending.m_Name == candidate.m_Name; });
                    if (pendingDisable == m_PendingStates.rend() || pendingDisable->m_Enabled)
                    {
                        error = "Cannot disable system '" + name + "' while dependent system '" + candidate.m_Name + "' is enabled";
                        return false;
                    }
                }
            }
        }

        const auto pending = std::find_if(m_PendingStates.begin(), m_PendingStates.end(), [&phase, &name](const PendingState& state)
            { return state.m_Phase == phase && state.m_Name == name; });
        if (pending != m_PendingStates.end()) { pending->m_Enabled = enabled; }
        else { m_PendingStates.push_back({ phase, name, enabled }); }
        return true;
    }

    void KLS_SystemManager::applyPendingChanges()
    {
        for (const PendingState& pending : m_PendingStates)
        {
            const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&pending](const Entry& candidate)
                { return candidate.m_Phase == pending.m_Phase && candidate.m_Name == pending.m_Name; });
            if (entry == m_Entries.end() || entry->m_Enabled == pending.m_Enabled) { continue; }
            entry->m_Enabled = pending.m_Enabled;
            KLS_INFO("System '{}' {} at frame boundary", entry->m_Name, entry->m_Enabled ? "enabled" : "disabled");
        }
        m_PendingStates.clear();
        for (Entry& entry : m_Entries) entry.m_System->commitPendingConfiguration();
    }

    bool KLS_SystemManager::update(const KLS_SystemUpdateContext& context, std::string& error) const
    {
        error.clear();
        for (const Entry& entry : m_Entries)
        {
            if (entry.m_Phase != KLS_SystemPhase::UPDATE || !entry.m_Enabled) { continue; }
            bool succeeded = false;
            error.clear();
            succeeded = entry.m_System->update(context, error);
            if (!succeeded)
            {
                if (error.empty()) { error = "System update failed"; }
                error = entry.m_Name + ": " + error;
                return false;
            }
        }
        return true;
    }

	bool KLS_SystemManager::updateWhileSimulationPaused(const KLS_SystemUpdateContext& context, std::string& error) const
	{
		error.clear();
		for (const Entry& entry : m_Entries)
		{
			if (entry.m_Phase != KLS_SystemPhase::UPDATE || !entry.m_Enabled ||
				!entry.m_System->updateWhileSimulationPaused()) { continue; }
			error.clear();
			if (!entry.m_System->update(context, error))
			{
				if (error.empty()) { error = "Paused system update failed"; }
				error = entry.m_Name + ": " + error;
				return false;
			}
		}
		return true;
	}

    void KLS_SystemManager::clear() noexcept
    {
        m_Entries.clear();
        m_PendingStates.clear();
    }

    std::size_t KLS_SystemManager::getSystemCount(KLS_SystemPhase) const noexcept
    {
        return m_Entries.size();
    }

    std::size_t KLS_SystemManager::getEnabledSystemCount(KLS_SystemPhase) const noexcept
    {
        return static_cast<std::size_t>(std::count_if(m_Entries.begin(), m_Entries.end(), [](const Entry& entry)
            { return entry.m_Enabled; }));
    }

    namespace
    {
        std::size_t RenderScopeIndex(KLS_RenderPreparationScope scope) noexcept
        {
            return scope == KLS_RenderPreparationScope::SCENE ? 0u : 1u;
        }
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
            const bool foundDependency = std::any_of(m_Nodes.begin(), m_Nodes.end(), [&after, index, scope](const Node& node)
                { return node.m_Scope == scope && node.m_Name == after[index]; });
            if (!foundDependency)
            {
                error = "Render-preparation dependency '" + after[index] + "' must be registered earlier in the same scope";
                return false;
            }
            if (!getEffectiveEnabledState(scope, after[index]))
            {
                error = "Render-preparation dependency '" + after[index] + "' must be enabled before registering this system";
                return false;
            }
        }
        m_Nodes.push_back({ std::move(system), scope, name, std::move(after), true });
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
        const auto dependent = std::find_if(m_Nodes.begin(), m_Nodes.end(), [&scope, &name](const Node& node)
            { return node.m_Scope == scope && std::find(node.m_After.begin(), node.m_After.end(), name) != node.m_After.end(); });
        if (dependent != m_Nodes.end())
        {
            error = "Cannot remove render-preparation system '" + name + "' while system '" + dependent->m_Name + "' depends on it";
            return false;
        }
        reportTimings(*found);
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

        if (enabled)
        {
            for (const std::string& dependency : node->m_After)
            {
                if (!getEffectiveEnabledState(scope, dependency))
                {
                    error = "Cannot enable node '" + name + "' while dependency '" + dependency + "' is disabled";
                    return false;
                }
            }
        }
        else
        {
            for (const Node& candidate : m_Nodes)
            {
                if (candidate.m_Scope != scope || candidate.m_Name == name ||
                    !getEffectiveEnabledState(scope, candidate.m_Name) ||
                    std::find(candidate.m_After.begin(), candidate.m_After.end(), name) == candidate.m_After.end()) continue;
                const auto pendingDisable = std::find_if(m_PendingStates.rbegin(), m_PendingStates.rend(),
                    [&candidate, scope](const PendingState& pending)
                    { return pending.m_Scope == scope && pending.m_Name == candidate.m_Name; });
                if (pendingDisable == m_PendingStates.rend() || pendingDisable->m_Enabled)
                {
                    error = "Cannot disable node '" + name + "' while dependent node '" + candidate.m_Name + "' is enabled";
                    return false;
                }
            }
        }

        const auto pending = std::find_if(m_PendingStates.begin(), m_PendingStates.end(), [&scope, &name](const PendingState& state)
            { return state.m_Scope == scope && state.m_Name == name; });
        if (pending != m_PendingStates.end()) pending->m_Enabled = enabled;
        else m_PendingStates.push_back({ scope, name, enabled });
        return true;
    }

    void KLS_RenderPreparationGraph::applyPendingChanges()
    {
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
        std::vector<std::size_t> scopedNodes;
        for (std::size_t index = 0; index < m_Nodes.size(); ++index)
        {
            if (m_Nodes[index].m_Scope == scope) scopedNodes.push_back(index);
        }
        std::vector<std::vector<std::size_t>> dependents(m_Nodes.size());
        std::vector<std::size_t> indegree(m_Nodes.size(), 0);
        for (const std::size_t index : scopedNodes)
        {
            for (const std::string& dependency : m_Nodes[index].m_After)
            {
                const auto found = std::find_if(scopedNodes.begin(), scopedNodes.end(), [this, &dependency](std::size_t candidate)
                    { return m_Nodes[candidate].m_Name == dependency; });
                if (found == scopedNodes.end())
                {
                    error = "Render-preparation node '" + m_Nodes[index].m_Name + "' references missing " +
                        (scope == KLS_RenderPreparationScope::SCENE ? "scene" : "view") + " dependency '" + dependency + "'";
                    return false;
                }
                const std::size_t dependencyIndex = *found;
                dependents[dependencyIndex].push_back(index);
                ++indegree[index];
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
        const auto& order = m_Orders[RenderScopeIndex(scope)];
        for (const std::size_t index : order)
        {
            const Node& node = m_Nodes[index];
            if (!node.m_Enabled) continue;
            const auto start = std::chrono::steady_clock::now();
            if (!node.m_System->prepareRender(context, output, error))
            {
                if (error.empty()) error = "Render preparation failed";
                error = node.m_Name + ": " + error;
                return false;
            }
            const double elapsedMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            KLS_SystemTimingStats& timing = node.m_Timing;
            ++timing.m_Calls;
            timing.m_TotalMs += elapsedMs;
            timing.m_MaxMs = (std::max)(timing.m_MaxMs, elapsedMs);
            if (timing.m_Calls >= 600) reportTimings(node);
        }
        return true;
    }

    void KLS_RenderPreparationGraph::reportTimings(const Node& node) const
    {
        if (!m_Verbose) return;
        KLS_SystemTimingStats& timing = node.m_Timing;
        if (timing.m_Calls == 0) return;
        const char* scope = node.m_Scope == KLS_RenderPreparationScope::SCENE ? "scene" : "view";
        KLS_INFO("Prepare timing [{}] {}: {} calls, avg {:.4f} ms, max {:.4f} ms",
            scope, node.m_Name, timing.m_Calls, timing.m_TotalMs / static_cast<double>(timing.m_Calls), timing.m_MaxMs);
        timing = {};
    }

    void KLS_RenderPreparationGraph::clear() noexcept
    {
        for (const Node& node : m_Nodes) reportTimings(node);
        m_Nodes.clear();
        m_PendingStates.clear();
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
