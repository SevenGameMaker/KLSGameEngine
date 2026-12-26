#include <KLS_Core/KLS_Diagnostics/_Include/KLS_Diagnostics.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <limits>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace KLS::core
{
    namespace
    {
        constexpr std::size_t k_History = 600;
        constexpr std::size_t k_Events = 256;
        std::int64_t clockTicks() noexcept
        {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        }
    }

    KLS_DiagnosticStableId KLS_DiagnosticId(std::string_view value) noexcept
    {
        std::uint64_t hash = 14695981039346656037ull;
        for (const unsigned char c : value) { hash ^= c; hash *= 1099511628211ull; }
        return hash ? hash : 1;
    }

    KLS_DiagnosticStableId KLS_DiagnosticCombineId(KLS_DiagnosticStableId a, KLS_DiagnosticStableId b) noexcept
    {
        a ^= b + 0x9e3779b97f4a7c15ull + (a << 6) + (a >> 2);
        return a ? a : 1;
    }

    struct KLS_Diagnostics::Impl
    {
        struct Metric
        {
            KLS_DiagnosticMetric m_Value;
            double m_Sum = 0;
            std::deque<double> m_Samples;
        };
        std::atomic<KLS_DiagnosticLevel> m_Level{ KLS_DiagnosticLevel::BASIC };
        mutable std::mutex m_Mutex;
        std::vector<Metric> m_Metrics;
        std::unordered_map<std::string, KLS_DiagnosticMetricId> m_Ids;
        std::deque<KLS_DiagnosticEvent> m_Events;
        mutable std::mutex m_ProviderMutex;
        KLS_DiagnosticProviderId m_NextProvider = 1;
        std::unordered_map<KLS_DiagnosticProviderId, std::function<void(KLS_DiagnosticSnapshot&)>> m_Providers;
    };

    KLS_Diagnostics::KLS_Diagnostics() : m_Impl(std::make_unique<Impl>()) {}
    KLS_Diagnostics::~KLS_Diagnostics() = default;
    void KLS_Diagnostics::setLevel(KLS_DiagnosticLevel level) noexcept { m_Impl->m_Level.store(level); }
    KLS_DiagnosticLevel KLS_Diagnostics::getLevel() const noexcept { return m_Impl->m_Level.load(); }
    bool KLS_Diagnostics::isEnabled(KLS_DiagnosticLevel level) const noexcept { return getLevel() >= level; }

    KLS_DiagnosticMetricId KLS_Diagnostics::registerMetric(const std::string& category, const std::string& name,
        KLS_DiagnosticUnit unit, KLS_DiagnosticDomain domain)
    {
        const std::string key = std::to_string(category.size()) + ":" + category + name + ":" +
            std::to_string(static_cast<int>(unit)) + ":" + std::to_string(static_cast<int>(domain));
        std::lock_guard lock(m_Impl->m_Mutex);
        const auto found = m_Impl->m_Ids.find(key);
        if (found != m_Impl->m_Ids.end()) return found->second;
        if (m_Impl->m_Metrics.size() >= std::numeric_limits<KLS_DiagnosticMetricId>::max()) return 0;
        const auto id = static_cast<KLS_DiagnosticMetricId>(m_Impl->m_Metrics.size() + 1);
        Impl::Metric metric;
        metric.m_Value = { id, category, name, unit, domain };
        m_Impl->m_Metrics.push_back(std::move(metric));
        m_Impl->m_Ids.emplace(key, id);
        return id;
    }

    void KLS_Diagnostics::record(KLS_DiagnosticMetricId id, double value, std::uint64_t frame)
    {
        const auto level = getLevel();
        if (level == KLS_DiagnosticLevel::OFF || id == 0 || !std::isfinite(value)) return;
        std::lock_guard lock(m_Impl->m_Mutex);
        if (id > m_Impl->m_Metrics.size()) return;
        auto& metric = m_Impl->m_Metrics[id - 1];
        auto& out = metric.m_Value;
        if (out.m_Unit == KLS_DiagnosticUnit::MILLISECONDS && level < KLS_DiagnosticLevel::TIMING) return;
        out.m_Last = value;
        out.m_Frame = frame;
        out.m_Max = out.m_Count == 0 ? value : (std::max)(out.m_Max, value);
        ++out.m_Count;
        metric.m_Sum += value;
        out.m_Average = metric.m_Sum / static_cast<double>(out.m_Count);
        if (level >= KLS_DiagnosticLevel::TIMING)
        {
            if (metric.m_Samples.size() == k_History) metric.m_Samples.pop_front();
            metric.m_Samples.push_back(value);
        }
        else metric.m_Samples.clear();
    }

    void KLS_Diagnostics::event(KLS_DiagnosticSeverity severity, std::string category, std::string message, std::uint64_t frame)
    {
        if (!isEnabled(KLS_DiagnosticLevel::BASIC)) return;
        std::lock_guard lock(m_Impl->m_Mutex);
        if (m_Impl->m_Events.size() == k_Events) m_Impl->m_Events.pop_front();
        m_Impl->m_Events.push_back({ frame, severity, std::move(category), std::move(message) });
    }

    KLS_DiagnosticProviderId KLS_Diagnostics::addProvider(std::function<void(KLS_DiagnosticSnapshot&)> provider)
    {
        if (!provider) return 0;
        std::lock_guard lock(m_Impl->m_ProviderMutex);
        const auto id = m_Impl->m_NextProvider++;
        m_Impl->m_Providers.emplace(id, std::move(provider));
        return id;
    }

    void KLS_Diagnostics::removeProvider(KLS_DiagnosticProviderId id)
    {
        std::lock_guard lock(m_Impl->m_ProviderMutex);
        m_Impl->m_Providers.erase(id);
    }

    KLS_DiagnosticSnapshot KLS_Diagnostics::snapshot() const
    {
        KLS_DiagnosticSnapshot result;
        result.m_Level = getLevel();
        if (result.m_Level == KLS_DiagnosticLevel::OFF) return result;
        {
            std::lock_guard lock(m_Impl->m_Mutex);
            for (const auto& metric : m_Impl->m_Metrics)
            {
                auto value = metric.m_Value;
                if (!metric.m_Samples.empty())
                {
                    std::vector<double> samples(metric.m_Samples.begin(), metric.m_Samples.end());
                    std::sort(samples.begin(), samples.end());
                    const auto percentile = [&samples](double q)
                    { return samples[static_cast<std::size_t>(std::ceil(q * samples.size())) - 1]; };
                    value.m_P50 = percentile(0.5);
                    value.m_P95 = percentile(0.95);
                    value.m_HasPercentiles = true;
                }
                result.m_Metrics.push_back(std::move(value));
            }
            result.m_Events.assign(m_Impl->m_Events.begin(), m_Impl->m_Events.end());
        }
        std::lock_guard lock(m_Impl->m_ProviderMutex);
        for (const auto& [id, provider] : m_Impl->m_Providers) { (void)id; provider(result); }
        return result;
    }

    void KLS_Diagnostics::resetMetrics(const std::string& prefix)
    {
        std::lock_guard lock(m_Impl->m_Mutex);
        for (auto& metric : m_Impl->m_Metrics)
        {
            if (!metric.m_Value.m_Category.starts_with(prefix)) continue;
            auto& value = metric.m_Value;
            value.m_Count = value.m_Frame = 0;
            value.m_Last = value.m_Average = value.m_Max = value.m_P50 = value.m_P95 = 0;
            value.m_HasPercentiles = false;
            metric.m_Sum = 0;
            metric.m_Samples.clear();
        }
    }

    KLS_DiagnosticScope::KLS_DiagnosticScope(KLS_Diagnostics* diagnostics, KLS_DiagnosticMetricId id, std::uint64_t frame) noexcept
    {
        if (diagnostics && id && diagnostics->isEnabled(KLS_DiagnosticLevel::TIMING))
        {
            m_Diagnostics = diagnostics;
            m_Id = id;
            m_Frame = frame;
            m_Start = clockTicks();
        }
    }
    KLS_DiagnosticScope::~KLS_DiagnosticScope()
    {
        if (m_Diagnostics) m_Diagnostics->record(m_Id, static_cast<double>(clockTicks() - m_Start) / 1000000.0, m_Frame);
    }
}

