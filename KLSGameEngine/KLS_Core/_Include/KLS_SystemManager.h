#pragma once

#include <KLS_Core/KLS_Diagnostics/_Include/KLS_DiagnosticTrace.h>

#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>
#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace KLS::core
{
    class KLS_Application;
    class KLS_RenderPreparationGraph;
    enum class KLS_RenderPreparationScope : std::uint8_t;
    struct KLS_RenderPreparationRegistration;

    enum class KLS_SystemPhase : std::uint8_t
    {
        UPDATE,
        FIXED_UPDATE
    };

    enum class KLS_RegisteredSystemKind : std::uint8_t { SIMULATION, SCENE_PREPARATION, VIEW_PREPARATION, RENDERER };

    struct KLS_RegisteredSystemInfo final
    {
        KLS_RegisteredSystemKind m_Kind = KLS_RegisteredSystemKind::SIMULATION;
        std::string m_Name;
        std::string m_Owner;
        bool m_Enabled = true;
        bool m_Paused = false;
        bool m_Ready = false; // Can run with the current committed schedule and available inputs.
        KLS_SystemPhase m_Phase = KLS_SystemPhase::UPDATE;
    };

    struct KLS_SystemHandle final
    {
        std::uint64_t m_ManagerId = 0;
        std::uint64_t m_Id = 0;
        explicit operator bool() const noexcept { return m_ManagerId != 0 && m_Id != 0; }
        friend bool operator==(KLS_SystemHandle, KLS_SystemHandle) noexcept = default;
    };

    struct KLS_SystemUpdateContext
    {
        std::uint64_t m_FrameIndex = 0;
        double m_DeltaSeconds = 0.0;
        // Frame-owned packets. Only valid during the system update callback.
        KLS_RenderData* m_Data = nullptr;
    };
    struct KLS_SystemRegistration final
    {
        std::shared_ptr<class KLS_System> m_System;
        KLS_SystemPhase m_Phase = KLS_SystemPhase::UPDATE;
        std::vector<std::string> m_After;
    };

    // Simulation systems update the live world and remain independent of graphics APIs.
    class KLS_System
    {
    public:
		KLS_System(KLS_Application* app) : m_Application(app) {}
        virtual ~KLS_System() { m_Application = nullptr; }
        virtual const char* getName() const noexcept = 0;
        // Implementations report failures through false and the error string; systems must not throw.
        virtual void describeDataflow(KLS_RenderSystemDataContract&) const {}
        virtual bool update(const KLS_SystemUpdateContext&, std::string&) { return true; }
		virtual bool updateWhileSimulationPaused() const noexcept { return false; }
		// Managers invoke this once at their frame-boundary commit point for queued system-owned settings.
		virtual void commitPendingConfiguration() noexcept {}
		KLS_Application* getApplication() const noexcept { return m_Application; }
    private:
        KLS_Application* m_Application = nullptr;
    };

    // Render-preparation systems consume immutable scene/view inputs and publish typed packets.
    // They never update simulation state or issue backend commands.
    class KLS_RenderPreparationSystem : public KLS_System
    {
    public:
        using KLS_System::KLS_System;
        virtual void describeDataflow(KLS_RenderSystemDataContract&) const override {}
        virtual bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData&, std::string&) = 0;
    };

    // Coordinates simulation, render preparation, and renderer lifecycles through specialized executors.
    class KLS_SystemManager final
    {
    public:
        void bindDiagnostics(KLS_Diagnostics* diagnostics) noexcept { m_Diagnostics = diagnostics; }
        void appendDiagnostics(KLS_DiagnosticSnapshot& snapshot) const;
        KLS_SystemManager() noexcept;
        KLS_SystemManager(const KLS_SystemManager&) = delete;
        KLS_SystemManager& operator=(const KLS_SystemManager&) = delete;
        KLS_SystemManager(KLS_SystemManager&&) = delete;
        KLS_SystemManager& operator=(KLS_SystemManager&&) = delete;
        bool addSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase,
            std::string& error, std::vector<std::string> after = {});
        bool addSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase, KLS_SystemHandle& handle,
            std::string& error, std::vector<std::string> after = {});
        KLS_SystemHandle getSystemHandle(KLS_SystemPhase phase, const std::string& name) const noexcept;
        KLS_SystemHandle getSystemHandle(const std::string& name) const noexcept
        {
            return getSystemHandle(KLS_SystemPhase::UPDATE, name);
        }
        bool addSystem(std::shared_ptr<KLS_System> system, std::string& error, std::vector<std::string> after = {})
        {
            return addSystem(std::move(system), KLS_SystemPhase::UPDATE, error, std::move(after));
        }
        // Registration/removal changes manager topology; perform them during setup. Use the
        // enabled-state request APIs for safe frame-boundary changes during a running app.
        bool removeSystem(KLS_SystemPhase phase, const std::string& name, std::string& error);
        bool removeSystem(KLS_SystemHandle handle, std::string& error);
        bool removeSystem(const std::string& name, std::string& error)
        {
            return removeSystem(KLS_SystemPhase::UPDATE, name, error);
        }
        void bindRenderManagers(KLS_RenderPreparationGraph* preparation, KLS_RenderPipeline* pipeline) noexcept
        {
            m_RenderPreparationGraph = preparation;
            m_RenderPipeline = pipeline;
        }
        bool addSystem(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::string& error, std::vector<std::string> after = {});
        bool addSystem(std::shared_ptr<KLS_RendererModule> renderer, std::string& error);
        bool requestAddSystem(std::shared_ptr<KLS_RenderPreparationSystem> system,
            KLS_RenderPreparationScope scope, std::vector<std::string> after = {});
        bool requestAddSystem(std::shared_ptr<KLS_RendererModule> renderer);
        bool requestRemoveRenderPreparationSystem(KLS_RenderPreparationScope scope, std::string name);
        bool requestReplaceRenderPreparationOwner(std::string owner, std::vector<KLS_RenderPreparationRegistration> systems);
        bool requestReplaceRendererOwner(std::string owner, std::vector<std::shared_ptr<KLS_RendererModule>> renderers);
        bool requestRemoveRenderer(std::string name);
        bool requestRenderPreparationSystemEnabled(KLS_RenderPreparationScope scope,
            const std::string& name, bool enabled, std::string& error);
        bool requestRendererEnabled(const std::string& name, bool enabled);
        bool requestRenderPreparationSystemPaused(KLS_RenderPreparationScope scope, const std::string& name, bool paused, std::string& error);
        bool requestRendererPaused(const std::string& name, bool paused);
        // Pause queries report the committed state; queued requests become visible after applyPendingChanges().
        bool isRenderPreparationSystemPaused(KLS_RenderPreparationScope scope, const std::string& name) const noexcept;
        bool isRendererPaused(const std::string& name) const noexcept;
        bool requestAddSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase, std::vector<std::string> after = {});
        bool requestRemoveSystem(KLS_SystemPhase phase, std::string name);
        bool requestRemoveSystem(KLS_SystemHandle handle);
        bool requestSystemEnabled(KLS_SystemPhase phase, const std::string& name, bool enabled,
            std::string& error);
        bool requestSystemEnabled(KLS_SystemHandle handle, bool enabled, std::string& error);
        bool requestSystemEnabled(const std::string& name, bool enabled, std::string& error)
        {
            return requestSystemEnabled(KLS_SystemPhase::UPDATE, name, enabled, error);
        }
        bool requestSystemPaused(KLS_SystemPhase phase, const std::string& name, bool paused, std::string& error);
        bool requestSystemPaused(KLS_SystemHandle handle, bool paused, std::string& error);
        bool requestSystemPaused(const std::string& name, bool paused, std::string& error)
        {
            return requestSystemPaused(KLS_SystemPhase::UPDATE, name, paused, error);
        }
        // Replaces all simulation systems owned by owner as one validated frame-boundary operation.
        // A failed replacement leaves the currently registered owner set untouched.
        bool requestReplaceSystemOwner(std::string owner, std::vector<KLS_SystemRegistration> systems);
        // Replace one owner's simulation, preparation and renderer sets as a single boundary transaction.
        // Install a complete owner set at a safe startup/lifecycle boundary.
        // During frame execution use requestReplaceOwnerSet instead.
        bool installSystems(std::string owner, std::vector<KLS_SystemRegistration> systems,
            std::vector<KLS_RenderPreparationRegistration> preparation,
            std::vector<std::shared_ptr<KLS_RendererModule>> renderers, std::string& error);
        bool requestReplaceOwnerSet(std::string owner, std::vector<KLS_SystemRegistration> systems,
            std::vector<KLS_RenderPreparationRegistration> preparation,
            std::vector<std::shared_ptr<KLS_RendererModule>> renderers);
        // Snapshot of committed registrations, including disabled and dormant systems.
        std::vector<KLS_RegisteredSystemInfo> getRegisteredSystems() const;
        bool isSystemPaused(KLS_SystemPhase phase, const std::string& name) const noexcept;
        bool isSystemPaused(KLS_SystemHandle handle) const noexcept;
        bool isSystemPaused(const std::string& name) const noexcept
        {
            return isSystemPaused(KLS_SystemPhase::UPDATE, name);
        }
        void applyPendingChanges();
        // Fixed steps execute before UPDATE. Configure on the application thread.
        bool setFixedStepSeconds(double seconds) noexcept;
        double getFixedStepSeconds() const noexcept { return m_FixedStepSeconds; }
        bool update(const KLS_SystemUpdateContext& context, std::string& error) const;
		bool updateWhileSimulationPaused(const KLS_SystemUpdateContext& context, std::string& error) const;
        void clear() noexcept;
        std::size_t getSystemCount(KLS_SystemPhase phase) const noexcept;
        std::size_t getEnabledSystemCount(KLS_SystemPhase phase) const noexcept;
        std::size_t getSystemCount() const noexcept { return m_Entries.size(); }
        std::size_t getEnabledSystemCount() const noexcept { return getEnabledSystemCount(KLS_SystemPhase::UPDATE); }
        bool isSystemEnabled(KLS_SystemPhase phase, const std::string& name) const noexcept
        {
            return getEffectiveEnabledState(phase, name);
        }
        bool isSystemEnabled(KLS_SystemHandle handle) const noexcept;
        bool isSystemEnabled(const std::string& name) const noexcept
        {
            return isSystemEnabled(KLS_SystemPhase::UPDATE, name);
        }
        template<typename T> T* findSystem(KLS_SystemPhase phase, std::string_view name) noexcept;
        template<typename T> const T* findSystem(KLS_SystemPhase phase, std::string_view name) const noexcept;
        template<typename T> T* findSystem(std::string_view name) noexcept
        {
            return findSystem<T>(KLS_SystemPhase::UPDATE, name);
        }
        template<typename T> const T* findSystem(std::string_view name) const noexcept
        {
            return findSystem<T>(KLS_SystemPhase::UPDATE, name);
        }

    private:
        struct Entry
        {
            std::shared_ptr<KLS_System> m_System;
            KLS_SystemPhase m_Phase = KLS_SystemPhase::UPDATE;
            std::string m_Name;
            std::vector<std::string> m_After;
            std::string m_Owner;
            bool m_Enabled = true;
            bool m_Paused = false;
            std::uint64_t m_Handle = 0;
            KLS_RenderSystemDataContract m_Dataflow;
            mutable KLS_DiagnosticMetricId m_TimingMetric = 0, m_PacketMetric = 0;
            mutable std::uint64_t m_Executions = 0, m_Skips = 0;
            mutable KLS_DiagnosticTrace m_Trace;
        };
        struct PendingState
        {
            KLS_SystemPhase m_Phase = KLS_SystemPhase::UPDATE;
            std::string m_Name;
            bool m_Enabled = true;
            bool m_Paused = false;
            std::uint64_t m_Handle = 0;
        };
        struct PendingOwnerReplacement
        {
            std::string m_Owner;
            std::vector<KLS_SystemRegistration> m_Systems;
        };
        bool replaceSystemOwner(const std::string& owner, const std::vector<KLS_SystemRegistration>& systems,
            std::string& error);
        struct PendingOwnerSet
        {
            std::string m_Owner;
            std::vector<KLS_SystemRegistration> m_Systems;
            std::vector<KLS_RenderPreparationRegistration> m_Preparation;
            std::vector<std::shared_ptr<KLS_RendererModule>> m_Renderers;
        };
        bool replaceOwnerSet(const PendingOwnerSet& replacement, std::string& error);
        bool getEffectiveEnabledState(KLS_SystemPhase phase, const std::string& name) const noexcept;
        KLS_Diagnostics* m_Diagnostics = nullptr;
        std::vector<Entry> m_Entries;
        std::uint64_t m_ManagerId = 0;
        std::uint64_t m_NextSystemHandle = 1;
        double m_FixedStepSeconds = 1.0 / 60.0;
        mutable double m_FixedAccumulator = 0.0;
        std::vector<PendingState> m_PendingStates;
        std::vector<std::function<void()>> m_PendingMutations;
        std::vector<PendingOwnerReplacement> m_PendingOwnerReplacements;
        std::vector<PendingOwnerSet> m_PendingOwnerSets;
        KLS_RenderPreparationGraph* m_RenderPreparationGraph = nullptr;
        KLS_RenderPipeline* m_RenderPipeline = nullptr;
    };

    // Schedules render-feature preparation independently from simulation updates and GPU execution.
    // Scene nodes populate a shared frame snapshot once; view nodes consume it per camera/view.
    enum class KLS_RenderPreparationScope : std::uint8_t { SCENE, VIEW };

    struct KLS_RenderPreparationRegistration final
    {
        std::shared_ptr<KLS_RenderPreparationSystem> m_System;
        KLS_RenderPreparationScope m_Scope = KLS_RenderPreparationScope::SCENE;
        std::vector<std::string> m_After;
    };

    // Collect a startup or level-owned set. The manager validates the complete set
    // before committing it. Runtime requests use the same manager independently.
    class KLS_SystemRegistrar final
    {
    public:
        void add(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase = KLS_SystemPhase::UPDATE,
            std::vector<std::string> after = {})
        { m_Systems.push_back({ std::move(system), phase, std::move(after) }); }
        void add(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::vector<std::string> after = {})
        { m_Preparation.push_back({ std::move(system), scope, std::move(after) }); }
        void add(std::shared_ptr<KLS_RendererModule> renderer) { m_Renderers.push_back(std::move(renderer)); }
        bool empty() const noexcept { return m_Systems.empty() && m_Preparation.empty() && m_Renderers.empty(); }
        bool install(KLS_SystemManager& manager, std::string owner, std::string& error) &&
        {
            return manager.installSystems(std::move(owner), std::move(m_Systems),
                std::move(m_Preparation), std::move(m_Renderers), error);
        }
    private:
        std::vector<KLS_SystemRegistration> m_Systems;
        std::vector<KLS_RenderPreparationRegistration> m_Preparation;
        std::vector<std::shared_ptr<KLS_RendererModule>> m_Renderers;
    };

    class KLS_RenderPreparationGraph final
    {
        friend class KLS_SystemManager;
    public:
        bool addNode(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::string& error, std::vector<std::string> after = {});
        bool addSystem(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::string& error, std::vector<std::string> after = {})
        {
            return addNode(std::move(system), scope, error, std::move(after));
        }
        bool removeNode(KLS_RenderPreparationScope scope, const std::string& name, std::string& error);
        bool requestAddNode(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope, std::vector<std::string> after = {});
        bool requestRemoveNode(KLS_RenderPreparationScope scope, std::string name);
        bool requestReplaceOwner(std::string owner, std::vector<KLS_RenderPreparationRegistration> systems);
        bool removeSystem(KLS_RenderPreparationScope scope, const std::string& name, std::string& error)
        {
            return removeNode(scope, name, error);
        }
        bool requestSystemEnabled(KLS_RenderPreparationScope scope, const std::string& name,
            bool enabled, std::string& error)
        {
            return requestNodeEnabled(scope, name, enabled, error);
        }
        bool isSystemEnabled(KLS_RenderPreparationScope scope, const std::string& name) const noexcept
        {
            return isNodeEnabled(scope, name);
        }
        bool requestNodeEnabled(KLS_RenderPreparationScope scope, const std::string& name,
            bool enabled, std::string& error);
        bool requestNodePaused(KLS_RenderPreparationScope scope, const std::string& name, bool paused, std::string& error);
        bool isNodePaused(KLS_RenderPreparationScope scope, const std::string& name) const noexcept;
        bool hasPendingChanges() const noexcept
        { return !m_PendingStates.empty() || !m_PendingMutations.empty() || !m_PendingOwnerReplacements.empty(); }
        void applyPendingChanges();
        bool prepareScene(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const;
        bool prepareView(const KLS_RenderFrameContext& context, KLS_RenderData& output, std::string& error) const;
        bool validate(std::string& error) const;
        void clear() noexcept;
        std::size_t nodeCount(KLS_RenderPreparationScope scope) const noexcept;
        std::size_t enabledNodeCount(KLS_RenderPreparationScope scope) const noexcept;
        bool isNodeEnabled(KLS_RenderPreparationScope scope, const std::string& name) const noexcept;
        template<typename T> T* findSystem(KLS_RenderPreparationScope scope, std::string_view name) noexcept;
        template<typename T> const T* findSystem(KLS_RenderPreparationScope scope, std::string_view name) const noexcept;

        void bindDiagnostics(KLS_Diagnostics* diagnostics) noexcept { m_Diagnostics = diagnostics; }
    private:
        struct Node
        {
            std::shared_ptr<KLS_RenderPreparationSystem> m_System;
            KLS_RenderSystemDataContract m_Dataflow;
            KLS_RenderPreparationScope m_Scope = KLS_RenderPreparationScope::SCENE;
            std::string m_Name;
            std::vector<std::string> m_After;
            bool m_Enabled = true;
            bool m_Paused = false;
            mutable KLS_DiagnosticMetricId m_TimingMetric = 0, m_PacketMetric = 0;
            mutable std::uint64_t m_Executions = 0, m_Skips = 0;
            mutable KLS_DiagnosticTrace m_Trace;
            std::string m_Owner;
        };
        struct PendingOwnerReplacement
        {
            std::string m_Owner;
            std::vector<KLS_RenderPreparationRegistration> m_Systems;
        };
        bool replaceOwner(const PendingOwnerReplacement& replacement, std::string& error);
        struct PendingState
        {
            KLS_RenderPreparationScope m_Scope = KLS_RenderPreparationScope::SCENE;
            std::string m_Name;
            bool m_Enabled = true;
            bool m_Paused = false;
        };
        bool getEffectiveEnabledState(KLS_RenderPreparationScope scope, const std::string& name) const noexcept;
        bool buildOrder(KLS_RenderPreparationScope scope, std::vector<std::size_t>& order, std::string& error) const;
        bool prepare(KLS_RenderPreparationScope scope, const KLS_RenderFrameContext& context,
            KLS_RenderData& output, std::string& error) const;
        KLS_Diagnostics* m_Diagnostics = nullptr;

        std::vector<Node> m_Nodes;
        std::vector<PendingOwnerReplacement> m_PendingOwnerReplacements;
        std::vector<PendingState> m_PendingStates;
        std::vector<std::function<void()>> m_PendingMutations;
        KLS_RenderPreparationGraph* m_RenderPreparationGraph = nullptr;
        KLS_RenderPipeline* m_RenderPipeline = nullptr;
        mutable std::array<std::vector<std::size_t>, 2> m_Orders;
        mutable bool m_OrderDirty = true;

    };

    // Returned pointers are borrowed from the manager and become invalid when that system is removed or the manager is cleared.
    template<typename T>
    T* KLS_SystemManager::findSystem(KLS_SystemPhase phase, std::string_view name) noexcept
    {
        static_assert(std::is_base_of_v<KLS_System, T>, "T must derive from KLS_System");
        for (Entry& entry : m_Entries)
            if (entry.m_Phase == phase && entry.m_Name == name) return dynamic_cast<T*>(entry.m_System.get());
        return nullptr;
    }

    template<typename T>
    const T* KLS_SystemManager::findSystem(KLS_SystemPhase phase, std::string_view name) const noexcept
    {
        static_assert(std::is_base_of_v<KLS_System, T>, "T must derive from KLS_System");
        for (const Entry& entry : m_Entries)
            if (entry.m_Phase == phase && entry.m_Name == name) return dynamic_cast<const T*>(entry.m_System.get());
        return nullptr;
    }

    template<typename T>
    T* KLS_RenderPreparationGraph::findSystem(KLS_RenderPreparationScope scope, std::string_view name) noexcept
    {
        static_assert(std::is_base_of_v<KLS_RenderPreparationSystem, T>, "T must derive from KLS_RenderPreparationSystem");
        for (Node& node : m_Nodes)
            if (node.m_Scope == scope && node.m_Name == name) return dynamic_cast<T*>(node.m_System.get());
        return nullptr;
    }

    template<typename T>
    const T* KLS_RenderPreparationGraph::findSystem(KLS_RenderPreparationScope scope, std::string_view name) const noexcept
    {
        static_assert(std::is_base_of_v<KLS_RenderPreparationSystem, T>, "T must derive from KLS_RenderPreparationSystem");
        for (const Node& node : m_Nodes)
            if (node.m_Scope == scope && node.m_Name == name) return dynamic_cast<const T*>(node.m_System.get());
        return nullptr;
    }
}
