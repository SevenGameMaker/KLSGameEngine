#pragma once

#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticTrace.h>

#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderData.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_WindowCreationParameters.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace KLS::core
{
    struct KLS_ViewportRect
    {
        KLS_ViewId m_ViewId = KLS_INVALID_VIEW_ID;
        // Normalized client-area coordinates; origin is the top-left corner.
        float m_X = 0.0f;
        float m_Y = 0.0f;
        float m_Width = 1.0f;
        float m_Height = 1.0f;
    };

    // Backend-neutral camera and viewport data for one render view. Matrices are column-major;
    // The engine convention is right-handed, +Y up, camera forward -Z, clip depth 0..1.
    struct KLS_RenderViewContext
    {
        KLS_ViewId m_ViewId = KLS_INVALID_VIEW_ID;
        std::array<float, 16> m_ViewMatrix{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
        std::array<float, 16> m_ProjectionMatrix{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
        std::array<float, 3> m_CameraPosition{ 0.0f, 0.0f, 0.0f };
        std::uint32_t m_ViewportX = 0;
        std::uint32_t m_ViewportY = 0;
        std::uint32_t m_ViewportWidth = 0;
        std::uint32_t m_ViewportHeight = 0;
    };

    // View-local render packets remain separate so systems cannot accidentally mix
    // visibility, material, or draw data prepared for different cameras.
    struct KLS_RenderViewSubmission
    {
        KLS_RenderViewContext m_View;
        const KLS_RenderData* m_Data = nullptr;
    };

    // Scene preparation receives one context per engine frame with an invalid window ID
    // and default view. View preparation receives the concrete window and camera context.
    // During graph construction, m_WindowViews points to the current window's prepared views
    // and remains valid until that window graph finishes executing.
    struct KLS_RenderFrameContext
    {
        std::uint64_t m_FrameIndex = 0;
        KLS_WindowId m_WindowId = KLS_INVALID_WINDOW_ID;
        double m_DeltaSeconds = 0.0;
        KLS_RenderViewContext m_View;
        const std::vector<KLS_RenderViewSubmission>* m_WindowViews = nullptr;
    };

    // Coarse ordering bands. A module never runs before a module in an earlier stage; within a
    // stage, explicit dependencies decide order and registration order breaks remaining ties.
    enum class KLS_RenderStage : std::uint8_t
    {
        BACKGROUND,
        OPAQUE_GEOMETRY,
        TRANSPARENT_GEOMETRY,
        POST_PROCESS,
        OVERLAY
    };

    inline const char* KLS_RenderStageName(KLS_RenderStage stage) noexcept
    {
        switch (stage)
        {
        case KLS_RenderStage::BACKGROUND: return "background";
        case KLS_RenderStage::OPAQUE_GEOMETRY: return "opaque";
        case KLS_RenderStage::TRANSPARENT_GEOMETRY: return "transparent";
        case KLS_RenderStage::POST_PROCESS: return "post";
        case KLS_RenderStage::OVERLAY: return "overlay";
        }
        return "unknown";
    }

    // Renderer modules translate system packets into graph passes and declare resource usage.
    // They do not receive a backend or issue Vulkan/Direct3D commands. The caller imports
    // the backbuffer and adds clear before this phase, then adds present and compiles afterward.
    class KLS_RendererModule
    {
    public:
        virtual ~KLS_RendererModule() = default;
        virtual const char* getName() const noexcept = 0;
        virtual KLS_RenderStage getStage() const noexcept { return KLS_RenderStage::OPAQUE_GEOMETRY; }
        virtual void describeDataflow(KLS_RenderSystemDataContract&) const {}
        // View-scoped modules contribute/update once for each view in a window graph.
        virtual bool isViewScoped() const noexcept { return false; }
        // Names of modules that must contribute their passes before this one (same or earlier stage).
        virtual std::vector<std::string> getDependencies() const { return {}; }
        virtual bool addPasses(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error) = 0;
        // Refresh dynamic
        virtual bool updatePasses(const KLS_RenderFrameContext&, const KLS_RenderData&, KLS_FrameGraph&,bool& topologyChanged, std::string&) { topologyChanged = false; return true; }
    };

    // Registration order is deterministic. The system manager prepares packet data; this
    // object owns renderer modules and their graph-contribution/update phases.
    class KLS_RenderPipeline final
    {
        friend class KLS_SystemManager;
    public:
        // Add/remove changes the pass topology; register during setup. Use requestRendererEnabled
        // when toggling a module while the application is running.
        bool addRenderer(std::shared_ptr<KLS_RendererModule> renderer)
        {
            std::string error;
            return addRenderer(std::move(renderer), error);
        }

        bool addRenderer(std::shared_ptr<KLS_RendererModule> renderer, std::string& error)
        {
            error.clear();
            if (renderer == nullptr) { error = "Cannot register a null renderer module"; return false; }
            const char* rawName = renderer->getName();
            std::string name = rawName != nullptr ? rawName : "";
            if (name.empty()) { error = "Cannot register a renderer module with an empty name"; return false; }
            for (const Entry& existing : m_Entries)
            {
                if (existing.m_Module == renderer || existing.m_Name == name)
                {
                    error = "This renderer module or its name is already registered";
                    return false;
                }
            }
            const std::vector<std::string> dependencies = renderer->getDependencies();
            for (std::size_t index = 0; index < dependencies.size(); ++index)
            {
                const std::string& dependency = dependencies[index];
                if (dependency == name || std::find(dependencies.begin(), dependencies.begin() + index, dependency) != dependencies.begin() + index)
                {
                    error = "Renderer dependencies must be unique and cannot depend on the module itself";
                    return false;
                }

            }
            KLS_RenderSystemDataContract dataflow;
            renderer->describeDataflow(dataflow);
            for (std::size_t inputIndex = 0; inputIndex < dataflow.m_Inputs.size(); ++inputIndex)
            {
                const auto duplicate = std::find_if(dataflow.m_Inputs.begin(), dataflow.m_Inputs.begin() + inputIndex,
                    [&dataflow, inputIndex](const KLS_RenderPacketInput& input)
                    { return input.m_Type == dataflow.m_Inputs[inputIndex].m_Type; });
                if (duplicate != dataflow.m_Inputs.begin() + inputIndex)
                {
                    error = "Renderer module '" + name + "' declares an input packet more than once";
                    return false;
                }
            }
            const std::uint64_t previousTopologyVersion = m_TopologyVersion;
            m_Entries.push_back({ std::move(renderer), std::move(name), true });
            rebuildOrder();
            if (!m_OrderError.empty())
            {
                error = m_OrderError;
                m_Entries.pop_back();
                rebuildOrder();
                m_TopologyVersion = previousTopologyVersion;
                return false;
            }
            return true;
        }

        bool requestAddRenderer(std::shared_ptr<KLS_RendererModule> renderer)
        {
            if (!renderer) return false;
            m_PendingMutations.emplace_back([this, renderer = std::move(renderer)]
            {
                std::string error;
                if (!addRenderer(renderer, error)) KLS_ERROR("Queued renderer addition failed at frame boundary: {}", error);
            });
            return true;
        }

        bool requestRemoveRenderer(std::string name)
        {
            if (name.empty()) return false;
            m_PendingMutations.emplace_back([this, name = std::move(name)]
            {
                std::string error;
                if (!removeRenderer(name, error)) KLS_ERROR("Queued renderer removal failed at frame boundary: {}", error);
            });
            return true;
        }
        // Replace a complete owner set at the next frame boundary. Invalid sets leave the active pipeline intact.
        bool requestReplaceOwner(std::string owner, std::vector<std::shared_ptr<KLS_RendererModule>> renderers);
        // Requests an enabled-state change for the next application frame boundary.
        bool requestRendererEnabled(const std::string& name, bool enabled)
        {
            const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& candidate)
                { return candidate.m_Name == name; });
            if (entry == m_Entries.end()) { return false; }

            const auto pending = std::find_if(m_PendingStates.begin(), m_PendingStates.end(), [&name](const PendingState& state)
                { return state.m_Name == name; });
            if (pending != m_PendingStates.end()) { pending->m_Enabled = enabled; }
            else { m_PendingStates.push_back({ name, enabled }); }
            return true;
        }

        // Pausing preserves registration and dependencies but skips this module at the next boundary.
        bool requestRendererPaused(const std::string& name, bool paused)
        {
            const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& candidate)
                { return candidate.m_Name == name; });
            if (found == m_Entries.end()) return false;
            m_PendingMutations.emplace_back([this, name, paused]
            {
                const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& candidate)
                    { return candidate.m_Name == name; });
                if (entry == m_Entries.end()) return;
                entry->m_Paused = paused;
                rebuildOrder();
                KLS_INFO("Renderer module '{}' {} at frame boundary", name, paused ? "paused" : "resumed");
            });
            return true;
        }

        // Backward-compatible name; changes take effect at the next frame boundary.
        bool setRendererEnabled(const std::string& name, bool enabled)
        {
            return requestRendererEnabled(name, enabled);
        }

        void applyPendingChanges()
        {
            std::vector<std::function<void()>> mutations;
            mutations.swap(m_PendingMutations);
            for (auto& mutation : mutations) mutation();
            bool changed = false;
            for (const PendingState& pending : m_PendingStates)
            {
                const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&pending](const Entry& candidate)
                    { return candidate.m_Name == pending.m_Name; });
                if (entry == m_Entries.end() || entry->m_Enabled == pending.m_Enabled) { continue; }
                entry->m_Enabled = pending.m_Enabled;
                changed = true;
                KLS_INFO("Renderer module '{}' {} at frame boundary", entry->m_Name, entry->m_Enabled ? "enabled" : "disabled");
            }
            m_PendingStates.clear();
            if (changed) { rebuildOrder(); }
            std::vector<PendingOwner> owners;
            owners.swap(m_PendingOwners);
            for (const auto& owner : owners)
            {
                std::string error;
                if (!replaceOwner(owner.m_Name, owner.m_Renderers, error))
                    KLS_ERROR("Renderer owner '{}' replacement rejected at frame boundary: {}", owner.m_Name, error);
            }
        }

        bool isRendererEnabled(const std::string& name) const noexcept
        {
            return getEffectiveEnabledState(name);
        }

        bool isRendererPaused(const std::string& name) const noexcept
        {
            const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& candidate)
                { return candidate.m_Name == name; });
            return entry != m_Entries.end() && entry->m_Paused;
        }

        bool removeRenderer(const std::string& name)
        {
            std::string error;
            return removeRenderer(name, error);
        }

        bool removeRenderer(const std::string& name, std::string& error)
        {
            error.clear();
            const auto found = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& entry) { return entry.m_Name == name; });
            if (found == m_Entries.end()) { error = "No renderer module with this name is registered"; return false; }
            m_PendingStates.erase(std::remove_if(m_PendingStates.begin(), m_PendingStates.end(), [&name](const PendingState& state)
                { return state.m_Name == name; }), m_PendingStates.end());
            m_Entries.erase(found);
            rebuildOrder();
            return true;
        }

        // False when the registered modules have an unknown dependency, a cycle, or a stage inversion.
        bool validate(std::string& error) const
        {
            error = m_OrderError;
            return m_OrderError.empty();
        }

        std::vector<std::string> getExecutionOrder() const
        {
            std::vector<std::string> names;
            names.reserve(m_Order.size());
            for (const std::size_t index : m_Order) { names.push_back(m_Entries[index].m_Name); }
            return names;
        }

        void bindDiagnostics(KLS_Diagnostics* diagnostics) noexcept { m_Diagnostics = diagnostics; }

        bool contribute(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error) const
        {
            error.clear();
            if (!m_OrderError.empty()) { error = m_OrderError; return false; }
            for (const std::size_t index : m_Order)
            {
                const auto& renderer = m_Entries[index].m_Module;
                if (m_Entries[index].m_Paused) continue;
                if (!contributeEntry(*renderer, frame, data, graph, error, m_Entries[index], m_Diagnostics))
                {
                    return false;
                }
            }
            return true;
        }

        bool update(const KLS_RenderFrameContext& frame, const KLS_RenderData& data, KLS_FrameGraph& graph, bool& topologyChanged, std::string& error) const
        {
            error.clear();
            topologyChanged = false;
            if (!m_OrderError.empty()) { error = m_OrderError; return false; }
            for (const std::size_t index : m_Order)
            {
                const auto& renderer = m_Entries[index].m_Module;
                if (m_Entries[index].m_Paused) continue;
                bool rendererTopologyChanged = false;
                if (!updateEntry(*renderer, frame, data, graph, rendererTopologyChanged, error, m_Entries[index], m_Diagnostics))
                {
                    return false;
                }
                topologyChanged |= rendererTopologyChanged;
            }
            return true;
        }
        void clear() noexcept
        {
            m_PendingOwners.clear();
            m_PendingStates.clear();
            m_PendingMutations.clear();
            if (m_Entries.empty()) { return; }
            m_Entries.clear();
            rebuildOrder();
        }

        std::size_t rendererCount() const noexcept { return m_Entries.size(); }
        std::size_t enabledRendererCount() const noexcept { return m_Order.size(); }
        void invalidateTopology() noexcept { ++m_TopologyVersion; }
        std::uint64_t topologyVersion() const noexcept { return m_TopologyVersion; }

    private:
        struct Entry;
        static bool contributeEntry(KLS_RendererModule& renderer, const KLS_RenderFrameContext& frame,
            const KLS_RenderData& data, KLS_FrameGraph& graph, std::string& error,
            const Entry& entry, KLS_Diagnostics* diagnostics)
        {
            const auto add = [&](const KLS_RenderFrameContext& context, const KLS_RenderData& packets)
            {
                const bool tracing = diagnostics && diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC);
                const bool detailed = tracing && diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED);
                if (!inputsAvailable(renderer, packets))
                {
                    if (tracing) entry.m_Trace.skip(context.m_FrameIndex, KLS_DiagnosticExecutionStatus::MissingInput);
                    return true;
                }
                if (!validateInputs(renderer, packets, error)) return false;
                KLS_RenderSystemDataContract contract;
                if (detailed) renderer.describeDataflow(contract);
                if (tracing) entry.m_Trace.begin(context.m_FrameIndex, contract, packets, detailed);
                if (diagnostics && diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING) && !entry.m_TimingMetric)
                    entry.m_TimingMetric = diagnostics->registerMetric("Systems/Renderer", entry.m_Owner + "/" + entry.m_Name,
                        KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
                KLS_DiagnosticScope timing(diagnostics, entry.m_TimingMetric, context.m_FrameIndex);
                const bool success = renderer.addPasses(context, packets, graph, error);
                if (tracing) entry.m_Trace.finish(contract, packets, success, detailed);
                if (success) return true;
                if (error.empty())
                {
                    const char* name = renderer.getName();
                    error = std::string("Renderer module ") + (name != nullptr ? name : "<unnamed>") + " failed to add passes";
                }
                return false;
            };
            if (frame.m_WindowViews != nullptr && renderer.isViewScoped())
            {
                for (const KLS_RenderViewSubmission& view : *frame.m_WindowViews)
                {
                    if (view.m_Data == nullptr) { error = "Window view submission has no render packets"; return false; }
                    KLS_RenderFrameContext viewFrame = frame;
                    viewFrame.m_View = view.m_View;
                    if (!add(viewFrame, *view.m_Data)) return false;
                }
                return true;
            }
            return add(frame, data);
        }

        static bool updateEntry(KLS_RendererModule& renderer, const KLS_RenderFrameContext& frame,
            const KLS_RenderData& data, KLS_FrameGraph& graph, bool& topologyChanged, std::string& error,
            const Entry& entry, KLS_Diagnostics* diagnostics)
        {
            const auto update = [&](const KLS_RenderFrameContext& context, const KLS_RenderData& packets, bool& changed)
            {
                const bool tracing = diagnostics && diagnostics->isEnabled(KLS_DiagnosticLevel::BASIC);
                const bool detailed = tracing && diagnostics->isEnabled(KLS_DiagnosticLevel::DETAILED);
                if (!inputsAvailable(renderer, packets))
                {
                    if (tracing) entry.m_Trace.skip(context.m_FrameIndex, KLS_DiagnosticExecutionStatus::MissingInput);
                    return true;
                }
                if (!validateInputs(renderer, packets, error)) return false;
                KLS_RenderSystemDataContract contract;
                if (detailed) renderer.describeDataflow(contract);
                if (tracing) entry.m_Trace.begin(context.m_FrameIndex, contract, packets, detailed);
                if (diagnostics && diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING) && !entry.m_TimingMetric)
                    entry.m_TimingMetric = diagnostics->registerMetric("Systems/Renderer", entry.m_Owner + "/" + entry.m_Name,
                        KLS_DiagnosticUnit::MILLISECONDS, KLS_DiagnosticDomain::CPU);
                KLS_DiagnosticScope timing(diagnostics, entry.m_TimingMetric, context.m_FrameIndex);
                const bool success = renderer.updatePasses(context, packets, graph, changed, error);
                if (tracing) entry.m_Trace.finish(contract, packets, success, detailed);
                if (success) return true;
                if (error.empty())
                {
                    const char* name = renderer.getName();
                    error = std::string("Renderer module ") + (name != nullptr ? name : "<unnamed>") + " failed to update frame inputs";
                }
                return false;
            };
            if (frame.m_WindowViews != nullptr && renderer.isViewScoped())
            {
                for (const KLS_RenderViewSubmission& view : *frame.m_WindowViews)
                {
                    if (view.m_Data == nullptr) { error = "Window view submission has no render packets"; return false; }
                    KLS_RenderFrameContext viewFrame = frame;
                    viewFrame.m_View = view.m_View;
                    bool changed = false;
                    if (!update(viewFrame, *view.m_Data, changed)) return false;
                    topologyChanged |= changed;
                }
                return true;
            }
            return update(frame, data, topologyChanged);
        }

        static bool inputsAvailable(const KLS_RendererModule& renderer, const KLS_RenderData& packets)
        {
            KLS_RenderSystemDataContract contract;
            renderer.describeDataflow(contract);
            for (const auto& input : contract.m_Inputs)
                if (input.m_Required && !packets.isAvailable(input.m_Type)) return false;
            return true;
        }

        static bool validateInputs(const KLS_RendererModule& renderer, const KLS_RenderData& packets,
            std::string& error)
        {
            KLS_RenderSystemDataContract contract;
            renderer.describeDataflow(contract);
            for (const KLS_RenderPacketInput& input : contract.m_Inputs)
            {
                if (input.m_Required && !packets.hasChannelType(input.m_Type))
                {
                    const char* rawName = renderer.getName();
                    error = std::string("Renderer module ") + (rawName != nullptr ? rawName : "<unnamed>") +
                        " is missing a required render packet";
                    return false;
                }
            }
            return true;
        }
        struct PendingState
        {
            std::string m_Name;
            bool m_Enabled = true;
        };

        struct Entry
        {
            std::shared_ptr<KLS_RendererModule> m_Module;
            std::string m_Name;
            bool m_Enabled = true;
            bool m_Paused = false;
            std::string m_Owner;
            mutable KLS_DiagnosticMetricId m_TimingMetric = 0;
            mutable KLS_DiagnosticTrace m_Trace;
        };
        struct PendingOwner
        {
            std::string m_Name;
            std::vector<std::shared_ptr<KLS_RendererModule>> m_Renderers;
        };
        bool replaceOwner(const std::string& owner,
            const std::vector<std::shared_ptr<KLS_RendererModule>>& renderers, std::string& error);

        bool getEffectiveEnabledState(const std::string& name) const noexcept
        {
            const auto entry = std::find_if(m_Entries.begin(), m_Entries.end(), [&name](const Entry& candidate)
                { return candidate.m_Name == name; });
            if (entry == m_Entries.end()) { return false; }
            bool enabled = entry->m_Enabled;
            for (const PendingState& pending : m_PendingStates)
            {
                if (pending.m_Name == name) { enabled = pending.m_Enabled; }
            }
            return enabled;
        }

        // Kahn ordering over enabled modules, preferring (stage, registration order) among ready modules.
        void rebuildOrder()
        {
            ++m_TopologyVersion;
            m_Order.clear();
            m_OrderError.clear();
            const std::size_t count = m_Entries.size();
            std::vector<std::vector<std::size_t>> dependents(count);
            std::vector<std::size_t> indegree(count, 0);
            std::vector<bool> active(count);
            for (std::size_t i = 0; i < count; ++i) active[i] = m_Entries[i].m_Enabled && !m_Entries[i].m_Paused;
            bool changed;
            do
            {
                changed = false;
                for (std::size_t i = 0; i < count; ++i)
                {
                    if (!active[i]) continue;
                    for (const auto& name : m_Entries[i].m_Module->getDependencies())
                    {
                        const auto found = std::find_if(m_Entries.begin(), m_Entries.end(),
                            [&name](const Entry& e) { return e.m_Name == name; });
                        if (found == m_Entries.end() || !active[static_cast<std::size_t>(found - m_Entries.begin())])
                        { active[i] = false; changed = true; break; }
                    }
                }
            } while (changed);
            for (std::size_t index = 0; index < count; ++index)
            {
                const Entry& entry = m_Entries[index];
                if (!active[index]) { continue; }
                for (const std::string& dependencyName : entry.m_Module->getDependencies())
                {
                    const auto found = std::find_if(m_Entries.begin(), m_Entries.end(),
                        [&dependencyName](const Entry& candidate) { return candidate.m_Name == dependencyName; });
                    if (found == m_Entries.end())
                    {
                        m_OrderError = "Renderer module '" + entry.m_Name + "' depends on unregistered module '" + dependencyName + "'";
                        return;
                    }
                    if (!found->m_Enabled) { continue; }
                    if (found->m_Module->getStage() > entry.m_Module->getStage())
                    {
                        m_OrderError = "Renderer module '" + entry.m_Name + "' (" + KLS_RenderStageName(entry.m_Module->getStage()) +
                            ") cannot depend on later-stage module '" + dependencyName + "'";
                        return;
                    }
                    dependents[static_cast<std::size_t>(found - m_Entries.begin())].push_back(index);
                    ++indegree[index];
                }
            }
            std::set<std::pair<std::uint8_t, std::size_t>> ready;
            std::size_t enabledCount = 0;
            for (std::size_t index = 0; index < count; ++index)
            {
                if (!active[index]) { continue; }
                ++enabledCount;
                if (indegree[index] == 0) { ready.insert({ static_cast<std::uint8_t>(m_Entries[index].m_Module->getStage()), index }); }
            }
            while (!ready.empty())
            {
                const std::size_t index = ready.begin()->second;
                ready.erase(ready.begin());
                m_Order.push_back(index);
                for (const std::size_t dependent : dependents[index])
                {
                    if (--indegree[dependent] == 0)
                        ready.insert({ static_cast<std::uint8_t>(m_Entries[dependent].m_Module->getStage()), dependent });
                }
            }
            if (m_Order.size() != enabledCount)
            {
                m_Order.clear();
                m_OrderError = "Renderer module dependencies contain a cycle";
            }
        }

        std::vector<Entry> m_Entries;
        std::vector<PendingState> m_PendingStates;
        std::vector<std::function<void()>> m_PendingMutations;
        std::vector<PendingOwner> m_PendingOwners;
        KLS_Diagnostics* m_Diagnostics = nullptr;
        std::vector<std::size_t> m_Order;
        std::string m_OrderError;
        std::uint64_t m_TopologyVersion = 1;
    };
}
