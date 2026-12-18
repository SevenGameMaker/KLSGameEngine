#pragma once

#include <KLS_Core/KLS_Renderer/_Include/KLS_RenderPipeline.h>

#include <cstddef>
#include <cstdint>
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

    enum class KLS_SystemPhase : std::uint8_t
    {
        UPDATE
    };

    struct KLS_SystemUpdateContext
    {
        std::uint64_t m_FrameIndex = 0;
        double m_DeltaSeconds = 0.0;
    };

    // Accumulated render-preparation CPU cost of one system; reported and reset periodically.
    struct KLS_SystemTimingStats
    {
        std::uint64_t m_Calls = 0;
        double m_TotalMs = 0.0;
        double m_MaxMs = 0.0;
    };

    // Simulation systems update the live world and remain independent of graphics APIs.
    class KLS_System
    {
    public:
		KLS_System(KLS_Application* app) : m_Application(app) {}
        virtual ~KLS_System() { m_Application = nullptr; }
        virtual const char* getName() const noexcept = 0;
        // Implementations report failures through false and the error string; systems must not throw.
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
        virtual bool prepareRender(const KLS_RenderFrameContext&, KLS_RenderData&, std::string&) = 0;
    };

    // Owns simulation/update systems only. Render preparation uses KLS_RenderPreparationGraph.
    class KLS_SystemManager final
    {
    public:
        bool addSystem(std::shared_ptr<KLS_System> system, KLS_SystemPhase phase,
            std::string& error, std::vector<std::string> after = {});
        bool addSystem(std::shared_ptr<KLS_System> system, std::string& error, std::vector<std::string> after = {})
        {
            return addSystem(std::move(system), KLS_SystemPhase::UPDATE, error, std::move(after));
        }
        // Registration/removal changes manager topology; perform them during setup. Use the
        // enabled-state request APIs for safe frame-boundary changes during a running app.
        bool removeSystem(KLS_SystemPhase phase, const std::string& name, std::string& error);
        bool removeSystem(const std::string& name, std::string& error)
        {
            return removeSystem(KLS_SystemPhase::UPDATE, name, error);
        }
        bool requestSystemEnabled(KLS_SystemPhase phase, const std::string& name, bool enabled,
            std::string& error);
        bool requestSystemEnabled(const std::string& name, bool enabled, std::string& error)
        {
            return requestSystemEnabled(KLS_SystemPhase::UPDATE, name, enabled, error);
        }
        void applyPendingChanges();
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
            bool m_Enabled = true;
        };
        struct PendingState
        {
            KLS_SystemPhase m_Phase = KLS_SystemPhase::UPDATE;
            std::string m_Name;
            bool m_Enabled = true;
        };
        bool getEffectiveEnabledState(KLS_SystemPhase phase, const std::string& name) const noexcept;
        std::vector<Entry> m_Entries;
        std::vector<PendingState> m_PendingStates;
    };

    // Schedules render-feature preparation independently from simulation updates and GPU execution.
    // Scene nodes populate a shared frame snapshot once; view nodes consume it per camera/view.
    enum class KLS_RenderPreparationScope : std::uint8_t { SCENE, VIEW };

    class KLS_RenderPreparationGraph final
    {
    public:
        bool addNode(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::string& error, std::vector<std::string> after = {});
        bool addSystem(std::shared_ptr<KLS_RenderPreparationSystem> system, KLS_RenderPreparationScope scope,
            std::string& error, std::vector<std::string> after = {})
        {
            return addNode(std::move(system), scope, error, std::move(after));
        }
        bool removeNode(KLS_RenderPreparationScope scope, const std::string& name, std::string& error);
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

		void setVerbose(bool value) { m_Verbose = value; }
		bool getVerbose() const { return m_Verbose; }
    private:
        struct Node
        {
            std::shared_ptr<KLS_RenderPreparationSystem> m_System;
            KLS_RenderPreparationScope m_Scope = KLS_RenderPreparationScope::SCENE;
            std::string m_Name;
            std::vector<std::string> m_After;
            bool m_Enabled = true;
            mutable KLS_SystemTimingStats m_Timing;
        };
        struct PendingState
        {
            KLS_RenderPreparationScope m_Scope = KLS_RenderPreparationScope::SCENE;
            std::string m_Name;
            bool m_Enabled = true;
        };
        bool getEffectiveEnabledState(KLS_RenderPreparationScope scope, const std::string& name) const noexcept;
        bool buildOrder(KLS_RenderPreparationScope scope, std::vector<std::size_t>& order, std::string& error) const;
        bool prepare(KLS_RenderPreparationScope scope, const KLS_RenderFrameContext& context,
            KLS_RenderData& output, std::string& error) const;
        void reportTimings(const Node& node) const;

        std::vector<Node> m_Nodes;
        std::vector<PendingState> m_PendingStates;
        mutable std::array<std::vector<std::size_t>, 2> m_Orders;
        mutable bool m_OrderDirty = true;
		bool m_Verbose = true;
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
