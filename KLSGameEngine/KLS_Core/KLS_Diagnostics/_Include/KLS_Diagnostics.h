#pragma once

#include <cstdint>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace KLS::core
{
    enum class KLS_DiagnosticLevel : std::uint8_t { OFF, BASIC, TIMING, DETAILED };
    enum class KLS_DiagnosticUnit : std::uint8_t { COUNT, MILLISECONDS, BYTES, VALUE };
    enum class KLS_DiagnosticDomain : std::uint8_t { CPU, GPU, GENERAL };
    enum class KLS_DiagnosticSeverity : std::uint8_t { Info, Warning, Error };
    using KLS_DiagnosticMetricId = std::uint32_t;
    using KLS_DiagnosticProviderId = std::uint64_t;

    struct KLS_DiagnosticMetric final
    {
        KLS_DiagnosticMetricId m_Id = 0;
        std::string m_Category, m_Name;
        KLS_DiagnosticUnit m_Unit = KLS_DiagnosticUnit::VALUE;
        KLS_DiagnosticDomain m_Domain = KLS_DiagnosticDomain::GENERAL;
        std::uint64_t m_Count = 0, m_Frame = 0;
        double m_Last = 0, m_Average = 0, m_Max = 0, m_P50 = 0, m_P95 = 0;
        bool m_HasPercentiles = false;
    };

    struct KLS_DiagnosticEvent final
    {
        std::uint64_t m_Frame = 0;
        KLS_DiagnosticSeverity m_Severity = KLS_DiagnosticSeverity::Info;
        std::string m_Category, m_Message;
    };

    using KLS_DiagnosticStableId = std::uint64_t;
    // Deterministic within a build. Packet type names depend on the compiler ABI.
    KLS_DiagnosticStableId KLS_DiagnosticId(std::string_view value) noexcept;
    KLS_DiagnosticStableId KLS_DiagnosticCombineId(KLS_DiagnosticStableId a, KLS_DiagnosticStableId b) noexcept;

    enum class KLS_DiagnosticExecutionStatus : std::uint8_t
    {
        NotRun, Executed, Disabled, Paused, MissingInput, Fallback, Failed
    };

    struct KLS_DiagnosticPacketSample final
    {
        KLS_DiagnosticStableId m_Id = 0;
        std::size_t m_Count = 0;
        bool m_Available = false;
    };

    // Counts are summed across invocations in the most recently observed frame,
    // including fixed steps and views. Samples require Detailed collection.
    struct KLS_DiagnosticExecution final
    {
        std::uint64_t m_Frame = 0, m_Calls = 0, m_Skips = 0;
        KLS_DiagnosticExecutionStatus m_Status = KLS_DiagnosticExecutionStatus::NotRun;
        bool m_HasPacketSamples = false;
        std::vector<KLS_DiagnosticPacketSample> m_Inputs, m_Outputs;
    };

    struct KLS_DiagnosticSystem final
    {
        KLS_DiagnosticStableId m_Id = 0;
        std::string m_Name, m_Owner, m_Phase, m_State, m_Reason;
        bool m_Enabled = true, m_Paused = false;
        KLS_DiagnosticExecution m_LastExecution;
        std::vector<std::string> m_Inputs, m_Outputs;
        std::vector<bool> m_InputRequired;
        KLS_DiagnosticMetricId m_TimingMetric = 0;
        std::uint64_t m_Executions = 0, m_Skips = 0;
    };

    struct KLS_DiagnosticLink final
    {
        std::size_t m_FromSystem = 0, m_FromPort = 0, m_ToSystem = 0, m_ToPort = 0;
        bool m_Active = false;
        KLS_DiagnosticStableId m_Id = 0, m_PacketId = 0;
        std::uint64_t m_Frame = 0;
        std::size_t m_Count = 0;
        bool m_HasSample = false;
    };

    struct KLS_DiagnosticSnapshot final
    {
        KLS_DiagnosticLevel m_Level = KLS_DiagnosticLevel::OFF;
        std::vector<KLS_DiagnosticMetric> m_Metrics;
        std::vector<KLS_DiagnosticEvent> m_Events;
        std::vector<KLS_DiagnosticSystem> m_Systems;
        std::vector<KLS_DiagnosticLink> m_Links;
    };

    // Metrics and events may be recorded from worker threads. Snapshots containing providers
    // must be taken on the application thread. Providers run synchronously during snapshot
    // and must not register or remove providers from inside their callback.
    class KLS_Diagnostics final
    {
    public:
        KLS_Diagnostics();
        ~KLS_Diagnostics();
        KLS_Diagnostics(const KLS_Diagnostics&) = delete;
        KLS_Diagnostics& operator=(const KLS_Diagnostics&) = delete;

        void setLevel(KLS_DiagnosticLevel level) noexcept;
        KLS_DiagnosticLevel getLevel() const noexcept;
        bool isEnabled(KLS_DiagnosticLevel level) const noexcept;

        // IDs remain valid until the service is destroyed, including after reset.
        KLS_DiagnosticMetricId registerMetric(const std::string& category, const std::string& name,
            KLS_DiagnosticUnit unit, KLS_DiagnosticDomain domain = KLS_DiagnosticDomain::GENERAL);
        void record(KLS_DiagnosticMetricId id, double value, std::uint64_t frame = 0);
        void event(KLS_DiagnosticSeverity severity, std::string category, std::string message, std::uint64_t frame = 0);
        KLS_DiagnosticProviderId addProvider(std::function<void(KLS_DiagnosticSnapshot&)> provider);
        void removeProvider(KLS_DiagnosticProviderId id);
        KLS_DiagnosticSnapshot snapshot() const;
        void resetMetrics(const std::string& categoryPrefix = {});

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };

    // The caller can cache the metric ID and reuse it on the hot path.
    class KLS_DiagnosticScope final
    {
    public:
        KLS_DiagnosticScope(KLS_Diagnostics* diagnostics, KLS_DiagnosticMetricId id, std::uint64_t frame = 0) noexcept;
        ~KLS_DiagnosticScope();
        KLS_DiagnosticScope(const KLS_DiagnosticScope&) = delete;
        KLS_DiagnosticScope& operator=(const KLS_DiagnosticScope&) = delete;
    private:
        KLS_Diagnostics* m_Diagnostics = nullptr;
        KLS_DiagnosticMetricId m_Id = 0;
        std::uint64_t m_Frame = 0;
        std::int64_t m_Start = 0;
    };
}

