#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/_Include/KLS_AssetId.h>

#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace KLS
{
namespace core
{
    class KLS_FrameGraph
    {
    public:
        using ExecuteCallback = std::function<bool(KLS_RenderPassContext&, std::string&)>;

        struct ResourceHandle
        {
            std::uint32_t m_Index = std::numeric_limits<std::uint32_t>::max();
            bool isValid() const noexcept { return m_Index != std::numeric_limits<std::uint32_t>::max(); }
            friend bool operator==(ResourceHandle, ResourceHandle) = default;
        };

        enum class ResourceType : std::uint8_t { BACKBUFFER, SAMPLED_TEXTURE, DEPTH_ATTACHMENT, TRANSIENT_COLOR, TRANSIENT_DEPTH };
        enum class ResourceExtent : std::uint8_t { BACKBUFFER };
        enum class ResourceFormat : std::uint8_t { BACKBUFFER_COLOR, BACKBUFFER_DEPTH, MATCHING_COLOR_DEPTH, IMPORTED_TEXTURE };
        enum class ResourceLifetime : std::uint8_t { IMPORTED, TRANSIENT };
        enum class ResourceUsage : std::uint8_t { NONE = 0, COLOR_ATTACHMENT = 1u << 0, DEPTH_ATTACHMENT = 1u << 1, SAMPLED = 1u << 2, PRESENT = 1u << 3 };
        friend constexpr ResourceUsage operator|(ResourceUsage left, ResourceUsage right) noexcept
        {
            return static_cast<ResourceUsage>(static_cast<std::uint8_t>(left) | static_cast<std::uint8_t>(right));
        }
        static constexpr bool hasUsage(ResourceUsage usages, ResourceUsage usage) noexcept
        {
            return (static_cast<std::uint8_t>(usages) & static_cast<std::uint8_t>(usage)) == static_cast<std::uint8_t>(usage);
        }
        struct ResourceDescription
        {
            ResourceExtent m_Extent = ResourceExtent::BACKBUFFER;
            ResourceFormat m_Format = ResourceFormat::BACKBUFFER_COLOR;
            std::uint32_t m_SampleCount = 1;
            ResourceUsage m_Usage = ResourceUsage::COLOR_ATTACHMENT | ResourceUsage::SAMPLED;
            ResourceLifetime m_Lifetime = ResourceLifetime::TRANSIENT;
        };
        enum class Access : std::uint8_t { COLOR_ATTACHMENT_WRITE, DEPTH_ATTACHMENT_WRITE, DEPTH_ATTACHMENT_READ, SAMPLED_READ, PRESENT_READ };
        // How a pass treats existing attachment contents: LOAD preserves a prior write, CLEAR replaces it, DONT_CARE overwrites it fully.
        enum class LoadOp : std::uint8_t { LOAD, CLEAR, DONT_CARE };
        // STORE makes the result available to later graph passes; DONT_CARE invalidates it after this pass.
        enum class StoreOp : std::uint8_t { STORE, DONT_CARE };
        enum class PassType : std::uint8_t { CUSTOM, PRESENT };
        enum class ResourceState : std::uint8_t { UNDEFINED, COLOR_ATTACHMENT, DEPTH_ATTACHMENT, SHADER_READ, PRESENT };

        struct ResourceUse
        {
            ResourceHandle m_Resource;
            Access m_Access = Access::COLOR_ATTACHMENT_WRITE;
            LoadOp m_Load = LoadOp::LOAD;
            StoreOp m_Store = StoreOp::STORE;
        };

        class PassBuilder
        {
        public:
            bool read(ResourceHandle resource);
            // Reads an initialized imported window depth attachment without claiming to modify it.
            bool readDepth(ResourceHandle resource);
            bool write(ResourceHandle resource, LoadOp load = LoadOp::LOAD, StoreOp store = StoreOp::STORE);
            bool writeDepth(ResourceHandle resource, LoadOp load = LoadOp::LOAD, StoreOp store = StoreOp::STORE);
            // True if a previously registered pass already writes the resource this frame.
            bool isWritten(ResourceHandle resource) const;
            ResourceHandle importTexture(KLS_AssetId assetId, std::string name = {});
            ResourceHandle createTransientColor(std::string name, ResourceDescription description = {});
            ResourceHandle createTransientDepth(ResourceHandle colorTarget, std::string name);
            const std::string& error() const noexcept { return m_Error; }
        private:
            friend class KLS_FrameGraph;
            explicit PassBuilder(KLS_FrameGraph& graph) : m_Graph(graph) {}
            bool declare(ResourceHandle resource, Access access, LoadOp load = LoadOp::LOAD, StoreOp store = StoreOp::STORE);
            KLS_FrameGraph& m_Graph;
            std::vector<ResourceUse> m_Uses;
            std::string m_Error;
        };
        using DescribeCallback = std::function<bool(PassBuilder&, std::string&)>;

        struct Resource
        {
            std::string m_Name;
            ResourceType m_Type = ResourceType::BACKBUFFER;
            KLS_WindowId m_WindowId = KLS_INVALID_WINDOW_ID;
            KLS_AssetId m_AssetId;
            std::uint32_t m_ParentResource = std::numeric_limits<std::uint32_t>::max();
            ResourceDescription m_Description{ ResourceExtent::BACKBUFFER, ResourceFormat::BACKBUFFER_COLOR, 1,
                ResourceUsage::COLOR_ATTACHMENT | ResourceUsage::PRESENT, ResourceLifetime::IMPORTED };
        };

        struct Pass
        {
            std::string m_Name;
            PassType m_Type = PassType::CUSTOM;
            std::vector<ResourceUse> m_Uses;
            ExecuteCallback m_Execute;

            // Operations this pass may record, derived only from its declared resource access.
            std::uint8_t getPermittedOperations() const noexcept
            {
                bool color = false, depth = false, depthWrite = false, sampled = false, colorClear = false;
                for (const ResourceUse& use : m_Uses)
                {
                    color |= use.m_Access == Access::COLOR_ATTACHMENT_WRITE;
                    colorClear |= use.m_Access == Access::COLOR_ATTACHMENT_WRITE && use.m_Load == LoadOp::CLEAR;
                    depth |= use.m_Access == Access::DEPTH_ATTACHMENT_WRITE || use.m_Access == Access::DEPTH_ATTACHMENT_READ;
                    depthWrite |= use.m_Access == Access::DEPTH_ATTACHMENT_WRITE;
                    sampled |= use.m_Access == Access::SAMPLED_READ;
                }
                std::uint8_t permitted = 0;
                if (color) { permitted |= KLS_RenderPassContext::k_OpDrawQuads; }
                if (colorClear) { permitted |= KLS_RenderPassContext::k_OpClearColor; }
                if (color && sampled) { permitted |= KLS_RenderPassContext::k_OpDrawTargetQuads; }
                if (color && depthWrite) { permitted |= KLS_RenderPassContext::k_OpDrawMeshes; }
                if (color && depthWrite) { permitted |= KLS_RenderPassContext::k_OpDrawTriangles; }
                if (color) { permitted |= KLS_RenderPassContext::k_OpDrawIndexedGeometry; }
                if (color && depth) { permitted |= KLS_RenderPassContext::k_OpDrawLines; }
                if (color && depth) { permitted |= KLS_RenderPassContext::k_OpSetViewport; }
                return permitted;
            }
        };

        struct Transition
        {
            ResourceHandle m_Resource;
            ResourceState m_Before = ResourceState::UNDEFINED;
            ResourceState m_After = ResourceState::UNDEFINED;
            std::uint32_t m_BeforePass = std::numeric_limits<std::uint32_t>::max();
            std::uint32_t m_AfterPass = std::numeric_limits<std::uint32_t>::max();
        };

        void reset();
        ResourceHandle importBackbuffer(KLS_WindowId windowId, std::string name = "Window Backbuffer");
        ResourceHandle importDepthAttachment(KLS_WindowId windowId, std::string name = "Window Depth");
        ResourceHandle importTexture(KLS_AssetId assetId, std::string name = {});
        ResourceHandle createTransientColor(std::string name, ResourceDescription description = {});
        ResourceHandle createTransientDepth(ResourceHandle colorTarget, std::string name);
        bool hasPass(std::string_view name) const noexcept;
        bool isWritten(ResourceHandle resource) const noexcept;
        bool addPass(std::string name, DescribeCallback describe, ExecuteCallback execute, std::string& error);
        bool updateCustomPass(std::string_view name, ExecuteCallback execute);
        bool addPresentPass(ResourceHandle backbuffer, std::string name = "Present Backbuffer");
        bool compile(std::string& error);

        bool isCompiled() const noexcept { return m_IsCompiled; }
        KLS_WindowId getBackbufferWindowId() const noexcept { return m_BackbufferWindowId; }
        ResourceHandle getBackbuffer() const noexcept { return m_Backbuffer; }
        std::size_t getResourceCount() const noexcept { return m_Resources.size(); }
        std::size_t getPassCount() const noexcept { return m_ExecutionOrder.size(); }
        const Resource* getResource(ResourceHandle handle) const noexcept;
        const Pass* getPass(std::size_t executionIndex) const noexcept;
        const std::vector<Transition>& getTransitions() const noexcept { return m_Transitions; }

    private:
        std::vector<Resource> m_Resources;
        std::vector<Pass> m_Passes;
        std::vector<std::uint32_t> m_ExecutionOrder;
        std::vector<Transition> m_Transitions;
        KLS_WindowId m_BackbufferWindowId = KLS_INVALID_WINDOW_ID;
        ResourceHandle m_Backbuffer;
        bool m_IsCompiled = false;
    };
}
}





