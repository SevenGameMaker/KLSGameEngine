#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/_Include/KLS_PipelineTypes.h>

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

namespace KLS::core
{
    struct KLS_PipelineVariantHash
    {
        std::size_t operator()(const KLS_PipelineVariantDescription& key) const noexcept;
    };

    // Render-thread-owned identity cache. The backend owns resources; this cache retains IDs only.
    class KLS_PipelineVariantCache final
    {
    public:
        KLS_AssetId find(const KLS_PipelineVariantDescription& key) const;
        bool publish(KLS_PipelineVariantDescription key, KLS_AssetId resource);
        std::vector<KLS_AssetId> invalidateShader(KLS_AssetId shader, std::uint64_t keepRevision = 0);
        void clear() noexcept;
        std::size_t size() const noexcept { return m_Entries.size(); }
    private:
        std::unordered_map<KLS_PipelineVariantDescription, KLS_AssetId, KLS_PipelineVariantHash> m_Entries;
    };
}
