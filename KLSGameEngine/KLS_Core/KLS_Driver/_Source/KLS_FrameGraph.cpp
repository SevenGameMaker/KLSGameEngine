#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>

#include <algorithm>
#include <exception>
#include <set>
#include <utility>

namespace KLS
{
namespace core
{
    void KLS_FrameGraph::reset()
    {
        m_Resources.clear();
        m_Passes.clear();
        m_ExecutionOrder.clear();
        m_Transitions.clear();
        m_BackbufferWindowId = KLS_INVALID_WINDOW_ID;
        m_Backbuffer = {};
        m_IsCompiled = false;
    }

    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::importBackbuffer(KLS_WindowId windowId, std::string name)
    {
        if (m_IsCompiled || windowId == KLS_INVALID_WINDOW_ID || m_Backbuffer.isValid()) { return {}; }
        m_BackbufferWindowId = windowId;
        m_Backbuffer = { static_cast<std::uint32_t>(m_Resources.size()) };
        Resource backbuffer;
        backbuffer.m_Name = std::move(name);
        backbuffer.m_Type = ResourceType::BACKBUFFER;
        backbuffer.m_WindowId = windowId;
        backbuffer.m_Description = { ResourceExtent::BACKBUFFER, ResourceFormat::BACKBUFFER_COLOR, 1,
            ResourceUsage::COLOR_ATTACHMENT | ResourceUsage::PRESENT, ResourceLifetime::IMPORTED };
        m_Resources.push_back(std::move(backbuffer));
        return m_Backbuffer;
    }

    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::importDepthAttachment(KLS_WindowId windowId, std::string name)
    {
        if (m_IsCompiled || windowId == KLS_INVALID_WINDOW_ID || windowId != m_BackbufferWindowId) { return {}; }
        for (std::uint32_t index = 0; index < m_Resources.size(); ++index)
        {
            if (m_Resources[index].m_Type == ResourceType::DEPTH_ATTACHMENT && m_Resources[index].m_WindowId == windowId)
            {
                return { index };
            }
        }
        const ResourceHandle handle{ static_cast<std::uint32_t>(m_Resources.size()) };
        Resource depth;
        depth.m_Name = std::move(name);
        depth.m_Type = ResourceType::DEPTH_ATTACHMENT;
        depth.m_WindowId = windowId;
        depth.m_Description = { ResourceExtent::BACKBUFFER, ResourceFormat::BACKBUFFER_DEPTH, 1,
            ResourceUsage::DEPTH_ATTACHMENT, ResourceLifetime::IMPORTED };
        m_Resources.push_back(std::move(depth));
        return handle;
    }
    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::importTexture(KLS_AssetId assetId, std::string name)
    {
        if (m_IsCompiled || !assetId.isValid()) { return {}; }
        for (std::uint32_t index = 0; index < m_Resources.size(); ++index)
        {
            if (m_Resources[index].m_Type == ResourceType::SAMPLED_TEXTURE && m_Resources[index].m_AssetId == assetId)
            {
                return { index };
            }
        }
        if (name.empty()) { name = "Asset " + assetId.toString(); }
        const ResourceHandle handle{ static_cast<std::uint32_t>(m_Resources.size()) };
        Resource imported;
        imported.m_Name = std::move(name);
        imported.m_Type = ResourceType::SAMPLED_TEXTURE;
        imported.m_AssetId = assetId;
        imported.m_Description = { ResourceExtent::BACKBUFFER, ResourceFormat::IMPORTED_TEXTURE, 1,
            ResourceUsage::SAMPLED, ResourceLifetime::IMPORTED };
        m_Resources.push_back(std::move(imported));
        return handle;
    }

    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::createTransientColor(std::string name, ResourceDescription description)
    {
        const ResourceUsage requiredUsage = ResourceUsage::COLOR_ATTACHMENT | ResourceUsage::SAMPLED;
        if (m_IsCompiled || name.empty() || !m_Backbuffer.isValid() ||
            description.m_Extent != ResourceExtent::BACKBUFFER || description.m_Format != ResourceFormat::BACKBUFFER_COLOR ||
            description.m_SampleCount != 1 || description.m_Lifetime != ResourceLifetime::TRANSIENT ||
            !hasUsage(description.m_Usage, requiredUsage)) { return {}; }
        for (std::uint32_t index = 0; index < m_Resources.size(); ++index)
        {
            if (m_Resources[index].m_Type == ResourceType::TRANSIENT_COLOR && m_Resources[index].m_Name == name)
            {
                return m_Resources[index].m_Description.m_SampleCount == description.m_SampleCount &&
                    m_Resources[index].m_Description.m_Usage == description.m_Usage ? ResourceHandle{ index } : ResourceHandle{};
            }
        }
        const ResourceHandle handle{ static_cast<std::uint32_t>(m_Resources.size()) };
        Resource color;
        color.m_Name = std::move(name);
        color.m_Type = ResourceType::TRANSIENT_COLOR;
        color.m_WindowId = m_BackbufferWindowId;
        color.m_Description = description;
        m_Resources.push_back(std::move(color));
        return handle;
    }

    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::createTransientDepth(ResourceHandle colorTarget, std::string name)
    {
        const Resource* color = getResource(colorTarget);
        if (m_IsCompiled || name.empty() || color == nullptr || color->m_Type != ResourceType::TRANSIENT_COLOR) { return {}; }
        for (std::uint32_t index = 0; index < m_Resources.size(); ++index)
        {
            const Resource& resource = m_Resources[index];
            if (resource.m_Type == ResourceType::TRANSIENT_DEPTH && resource.m_ParentResource == colorTarget.m_Index)
            {
                return { index };
            }
        }
        const ResourceHandle handle{ static_cast<std::uint32_t>(m_Resources.size()) };
        Resource resource;
        resource.m_Name = std::move(name);
        resource.m_Type = ResourceType::TRANSIENT_DEPTH;
        resource.m_WindowId = m_BackbufferWindowId;
        resource.m_ParentResource = colorTarget.m_Index;
        resource.m_Description = { color->m_Description.m_Extent, ResourceFormat::MATCHING_COLOR_DEPTH,
            color->m_Description.m_SampleCount, ResourceUsage::DEPTH_ATTACHMENT, ResourceLifetime::TRANSIENT };
        m_Resources.push_back(std::move(resource));
        return handle;
    }

    bool KLS_FrameGraph::PassBuilder::declare(ResourceHandle resource, Access access, LoadOp load, StoreOp store)
    {
        if (!resource.isValid() || m_Graph.getResource(resource) == nullptr)
        {
            m_Error = "Pass description references an invalid resource";
            return false;
        }
        if (std::any_of(m_Uses.begin(), m_Uses.end(), [resource](const ResourceUse& use) { return use.m_Resource == resource; }))
        {
            m_Error = "Pass description declares a resource more than once";
            return false;
        }
        m_Uses.push_back({ resource, access, load, store });
        return true;
    }

    bool KLS_FrameGraph::PassBuilder::isWritten(ResourceHandle resource) const
    {
        return m_Graph.isWritten(resource);
    }

    bool KLS_FrameGraph::PassBuilder::read(ResourceHandle resource)
    {
        return declare(resource, Access::SAMPLED_READ);
    }

    bool KLS_FrameGraph::PassBuilder::readDepth(ResourceHandle resource)
    {
        const Resource* target = m_Graph.getResource(resource);
        if (target == nullptr || target->m_Type != ResourceType::DEPTH_ATTACHMENT)
        {
            m_Error = "Read-only depth access currently requires an imported window depth attachment";
            return false;
        }
        return declare(resource, Access::DEPTH_ATTACHMENT_READ);
    }

    bool KLS_FrameGraph::PassBuilder::write(ResourceHandle resource, LoadOp load, StoreOp store)
    {
        return declare(resource, Access::COLOR_ATTACHMENT_WRITE, load, store);
    }

    bool KLS_FrameGraph::PassBuilder::writeDepth(ResourceHandle resource, LoadOp load, StoreOp store)
    {
        return declare(resource, Access::DEPTH_ATTACHMENT_WRITE, load, store);
    }

    bool KLS_FrameGraph::isWritten(ResourceHandle resource) const noexcept
    {
        return std::any_of(m_Passes.begin(), m_Passes.end(), [resource](const Pass& pass)
        {
            return std::any_of(pass.m_Uses.begin(), pass.m_Uses.end(), [resource](const ResourceUse& use)
            {
                return use.m_Resource == resource &&
                    (use.m_Access == Access::COLOR_ATTACHMENT_WRITE || use.m_Access == Access::DEPTH_ATTACHMENT_WRITE);
            });
        });
    }
    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::PassBuilder::importTexture(
        KLS_AssetId assetId, std::string name)
    {
        const ResourceHandle handle = m_Graph.importTexture(assetId, std::move(name));
        if (!handle.isValid()) { m_Error = "Pass description could not import texture"; }
        return handle;
    }
    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::PassBuilder::createTransientColor(std::string name, ResourceDescription description)
    {
        const ResourceHandle handle = m_Graph.createTransientColor(std::move(name), description);
        if (!handle.isValid()) { m_Error = "Pass description could not create transient color target"; }
        return handle;
    }
    KLS_FrameGraph::ResourceHandle KLS_FrameGraph::PassBuilder::createTransientDepth(ResourceHandle colorTarget, std::string name)
    {
        const ResourceHandle handle = m_Graph.createTransientDepth(colorTarget, std::move(name));
        if (!handle.isValid()) { m_Error = "Pass description could not create transient depth target"; }
        return handle;
    }
    bool KLS_FrameGraph::addPass(std::string name, DescribeCallback describe, ExecuteCallback execute, std::string& error)
    {
        error.clear();
        if (m_IsCompiled || name.empty() || !describe || !execute || hasPass(name))
        {
            error = "Pass registration requires an uncompiled graph, a unique name, and both callbacks";
            return false;
        }
        const std::size_t resourceCount = m_Resources.size();
        PassBuilder builder(*this);
        bool described = false;
        try
        {
            described = describe(builder, error);
        }
        catch (const std::exception& exception) { error = exception.what(); }
        catch (...) { error = "Pass description callback threw an unknown exception"; }
        if (!described || !builder.error().empty() || builder.m_Uses.empty())
        {
            m_Resources.resize(resourceCount);
            if (error.empty()) { error = !builder.error().empty() ? builder.error() : "Pass description failed or declared no resources"; }
            return false;
        }
        Pass pass;
        pass.m_Name = std::move(name);
        pass.m_Type = PassType::CUSTOM;
        pass.m_Uses = std::move(builder.m_Uses);
        pass.m_Execute = std::move(execute);
        m_Passes.push_back(std::move(pass));
        return true;
    }
    bool KLS_FrameGraph::updateCustomPass(std::string_view name, ExecuteCallback execute)
    {
        if (!m_IsCompiled || !execute) { return false; }
        auto found = std::find_if(m_Passes.begin(), m_Passes.end(), [name](const Pass& pass) { return pass.m_Name == name; });
        if (found == m_Passes.end() || found->m_Type != PassType::CUSTOM) { return false; }
        found->m_Execute = std::move(execute);
        return true;
    }


    bool KLS_FrameGraph::addPresentPass(ResourceHandle backbuffer, std::string name)
    {
        if (m_IsCompiled || !backbuffer.isValid() || backbuffer != m_Backbuffer || name.empty() || hasPass(name)) { return false; }
        Pass pass;
        pass.m_Name = std::move(name);
        pass.m_Type = PassType::PRESENT;
        pass.m_Uses.push_back({ backbuffer, Access::PRESENT_READ });
        m_Passes.push_back(std::move(pass));
        return true;
    }

    bool KLS_FrameGraph::hasPass(std::string_view name) const noexcept
    {
        return std::any_of(m_Passes.begin(), m_Passes.end(), [name](const Pass& pass) { return pass.m_Name == name; });
    }

    bool KLS_FrameGraph::compile(std::string& error)
    {
        m_IsCompiled = false;
        m_ExecutionOrder.clear();
        m_Transitions.clear();
        error.clear();
        if (!m_Backbuffer.isValid() || m_BackbufferWindowId == KLS_INVALID_WINDOW_ID)
        {
            error = "Framegraph must import one valid window backbuffer";
            return false;
        }
        if (m_Passes.size() < 2)
        {
            error = "Framegraph needs at least one render pass and a present pass";
            return false;
        }

        const std::size_t presentCount = static_cast<std::size_t>(std::count_if(m_Passes.begin(), m_Passes.end(), [](const Pass& pass) { return pass.m_Type == PassType::PRESENT; }));
        if (presentCount != 1)
        {
            error = "Framegraph must contain exactly one present pass";
            return false;
        }
        const std::size_t passCount = m_Passes.size();
        std::vector<std::set<std::uint32_t>> edges(passCount);
        std::vector<std::uint32_t> indegree(passCount, 0);
        std::vector<std::int64_t> lastWriter(m_Resources.size(), -1);
        std::vector<std::vector<std::uint32_t>> readers(m_Resources.size());
        std::vector<bool> initialized(m_Resources.size(), false);
        std::vector<ResourceState> states(m_Resources.size(), ResourceState::UNDEFINED);
        std::vector<std::uint32_t> lastAccessPass(m_Resources.size(), std::numeric_limits<std::uint32_t>::max());
        for (std::size_t i = 0; i < m_Resources.size(); ++i)
        {
            if (m_Resources[i].m_Type == ResourceType::SAMPLED_TEXTURE)
            {
                initialized[i] = m_Resources[i].m_AssetId.isValid();
                states[i] = ResourceState::SHADER_READ;
            }
        }

        for (std::uint32_t passIndex = 0; passIndex < passCount; ++passIndex)
        {
            const Pass& pass = m_Passes[passIndex];
            if (pass.m_Name.empty() || (pass.m_Type == PassType::CUSTOM && !pass.m_Execute))
            {
                error = "Framegraph contains a pass with an empty name or missing custom execute callback";
                return false;
            }
            std::set<std::uint32_t> seenResources;
            for (const ResourceUse& use : pass.m_Uses)
            {
                const std::uint32_t resourceIndex = use.m_Resource.m_Index;
                if (!use.m_Resource.isValid() || resourceIndex >= m_Resources.size())
                {
                    error = "Pass '" + pass.m_Name + "' references an invalid resource";
                    return false;
                }
                if (!seenResources.insert(resourceIndex).second)
                {
                    error = "Pass '" + pass.m_Name + "' declares the same resource more than once";
                    return false;
                }
                const Resource& resource = m_Resources[resourceIndex];
                const bool compatible =
                    (resource.m_Type == ResourceType::BACKBUFFER &&
                        (use.m_Access == Access::COLOR_ATTACHMENT_WRITE || use.m_Access == Access::PRESENT_READ)) ||
                    ((resource.m_Type == ResourceType::DEPTH_ATTACHMENT || resource.m_Type == ResourceType::TRANSIENT_DEPTH) && use.m_Access == Access::DEPTH_ATTACHMENT_WRITE) ||
                    (resource.m_Type == ResourceType::DEPTH_ATTACHMENT && use.m_Access == Access::DEPTH_ATTACHMENT_READ) ||
                    (resource.m_Type == ResourceType::SAMPLED_TEXTURE && use.m_Access == Access::SAMPLED_READ) ||
                    (resource.m_Type == ResourceType::TRANSIENT_COLOR &&
                        (use.m_Access == Access::COLOR_ATTACHMENT_WRITE || use.m_Access == Access::SAMPLED_READ));
                if (!compatible)
                {
                    error = "Pass '" + pass.m_Name + "' uses resource '" + resource.m_Name + "' with an incompatible access";
                    return false;
                }
                const ResourceUsage requiredUsage = use.m_Access == Access::COLOR_ATTACHMENT_WRITE ? ResourceUsage::COLOR_ATTACHMENT :
                    (use.m_Access == Access::DEPTH_ATTACHMENT_WRITE || use.m_Access == Access::DEPTH_ATTACHMENT_READ) ? ResourceUsage::DEPTH_ATTACHMENT :
                    use.m_Access == Access::SAMPLED_READ ? ResourceUsage::SAMPLED : ResourceUsage::PRESENT;
                if (!hasUsage(resource.m_Description.m_Usage, requiredUsage))
                {
                    error = "Pass '" + pass.m_Name + "' uses resource '" + resource.m_Name + "' outside its declared usage";
                    return false;
                }
                if (resource.m_Type == ResourceType::TRANSIENT_DEPTH)
                {
                    const bool pairedColorWrite = resource.m_ParentResource < m_Resources.size() &&
                        m_Resources[resource.m_ParentResource].m_Description.m_Extent == resource.m_Description.m_Extent &&
                        m_Resources[resource.m_ParentResource].m_Description.m_SampleCount == resource.m_Description.m_SampleCount &&
                        std::any_of(pass.m_Uses.begin(), pass.m_Uses.end(), [parent = resource.m_ParentResource](const ResourceUse& parentUse)
                        {
                            return parentUse.m_Resource.m_Index == parent && parentUse.m_Access == Access::COLOR_ATTACHMENT_WRITE;
                        });
                    if (!pairedColorWrite)
                    {
                        error = "Pass '" + pass.m_Name + "' writes transient depth without its paired color target";
                        return false;
                    }
                }
                if (resource.m_Type == ResourceType::TRANSIENT_COLOR && use.m_Access == Access::COLOR_ATTACHMENT_WRITE)
                {
                    bool pairedDepthWrite = false;
                    for (const ResourceUse& depthUse : pass.m_Uses)
                    {
                        if (depthUse.m_Access != Access::DEPTH_ATTACHMENT_WRITE || depthUse.m_Resource.m_Index >= m_Resources.size()) { continue; }
                        const Resource& depthResource = m_Resources[depthUse.m_Resource.m_Index];
                        pairedDepthWrite |= depthResource.m_Type == ResourceType::TRANSIENT_DEPTH &&
                            depthResource.m_ParentResource == resourceIndex &&
                            depthResource.m_Description.m_Extent == resource.m_Description.m_Extent &&
                            depthResource.m_Description.m_SampleCount == resource.m_Description.m_SampleCount;
                    }
                    if (!pairedDepthWrite)
                    {
                        error = "Pass '" + pass.m_Name + "' writes transient color without its paired depth target";
                        return false;
                    }
                }

                const bool write = use.m_Access == Access::COLOR_ATTACHMENT_WRITE || use.m_Access == Access::DEPTH_ATTACHMENT_WRITE;
                if (!write && (use.m_Load != LoadOp::LOAD || use.m_Store != StoreOp::STORE))
                {
                    error = "Pass '" + pass.m_Name + "' declares load/store operations for a read-only access";
                    return false;
                }
                if (write && use.m_Load == LoadOp::LOAD && !initialized[resourceIndex])
                {
                    error = "Pass '" + pass.m_Name + "' loads resource '" + resource.m_Name + "' before it is written";
                    return false;
                }
                if (!write && !initialized[resourceIndex])
                {
                    error = "Pass '" + pass.m_Name + "' reads resource '" + resource.m_Name + "' before it is written";
                    return false;
                }
                if (lastWriter[resourceIndex] >= 0)
                {
                    const auto writer = static_cast<std::uint32_t>(lastWriter[resourceIndex]);
                    if (writer != passIndex) { edges[writer].insert(passIndex); }
                }
                if (write)
                {
                    for (const std::uint32_t reader : readers[resourceIndex])
                    {
                        if (reader != passIndex) { edges[reader].insert(passIndex); }
                    }
                    readers[resourceIndex].clear();
                    lastWriter[resourceIndex] = passIndex;
                    initialized[resourceIndex] = use.m_Store == StoreOp::STORE;
                }
                else
                {
                    readers[resourceIndex].push_back(passIndex);
                }

                const ResourceState nextState = use.m_Access == Access::COLOR_ATTACHMENT_WRITE ? ResourceState::COLOR_ATTACHMENT :
                    (use.m_Access == Access::DEPTH_ATTACHMENT_WRITE || use.m_Access == Access::DEPTH_ATTACHMENT_READ) ? ResourceState::DEPTH_ATTACHMENT :
                    use.m_Access == Access::SAMPLED_READ ? ResourceState::SHADER_READ : ResourceState::PRESENT;
                if (states[resourceIndex] != nextState)
                {
                    m_Transitions.push_back({ use.m_Resource, states[resourceIndex], nextState, lastAccessPass[resourceIndex], passIndex });
                    states[resourceIndex] = nextState;
                }
                lastAccessPass[resourceIndex] = passIndex;
            }
        }

        for (std::size_t from = 0; from < edges.size(); ++from)
        {
            for (const std::uint32_t to : edges[from]) { ++indegree[to]; }
        }
        std::set<std::uint32_t> ready;
        for (std::uint32_t i = 0; i < passCount; ++i) { if (indegree[i] == 0) { ready.insert(i); } }
        while (!ready.empty())
        {
            const std::uint32_t pass = *ready.begin();
            ready.erase(ready.begin());
            m_ExecutionOrder.push_back(pass);
            for (const std::uint32_t dependent : edges[pass])
            {
                if (--indegree[dependent] == 0) { ready.insert(dependent); }
            }
        }
        if (m_ExecutionOrder.size() != passCount)
        {
            error = "Framegraph contains a dependency cycle";
            m_ExecutionOrder.clear();
            return false;
        }

        for (Transition& transition : m_Transitions)
        {
            if (transition.m_BeforePass != std::numeric_limits<std::uint32_t>::max())
            {
                const auto before = std::find(m_ExecutionOrder.begin(), m_ExecutionOrder.end(), transition.m_BeforePass);
                transition.m_BeforePass = static_cast<std::uint32_t>(std::distance(m_ExecutionOrder.begin(), before));
            }
            const auto after = std::find(m_ExecutionOrder.begin(), m_ExecutionOrder.end(), transition.m_AfterPass);
            if (after == m_ExecutionOrder.end())
            {
                error = "Framegraph transition references a pass outside the compiled schedule";
                m_ExecutionOrder.clear();
                return false;
            }
            transition.m_AfterPass = static_cast<std::uint32_t>(std::distance(m_ExecutionOrder.begin(), after));
        }
        std::stable_sort(m_Transitions.begin(), m_Transitions.end(), [](const Transition& left, const Transition& right)
        {
            return left.m_AfterPass < right.m_AfterPass;
        });

        if (m_Passes[m_ExecutionOrder.back()].m_Type != PassType::PRESENT)
        {
            error = "Framegraph execution must end with present";
            m_ExecutionOrder.clear();
            return false;
        }
        for (std::size_t i = 1; i + 1 < m_ExecutionOrder.size(); ++i)
        {
            const PassType type = m_Passes[m_ExecutionOrder[i]].m_Type;
            if (type != PassType::CUSTOM)
            {
                error = "Framegraph contains an unsupported pass before present";
                m_ExecutionOrder.clear();
                return false;
            }
        }

        m_IsCompiled = true;
        return true;
    }

    const KLS_FrameGraph::Resource* KLS_FrameGraph::getResource(ResourceHandle handle) const noexcept
    {
        return handle.isValid() && handle.m_Index < m_Resources.size() ? &m_Resources[handle.m_Index] : nullptr;
    }

    const KLS_FrameGraph::Pass* KLS_FrameGraph::getPass(std::size_t executionIndex) const noexcept
    {
        if (!m_IsCompiled || executionIndex >= m_ExecutionOrder.size()) { return nullptr; }
        return &m_Passes[m_ExecutionOrder[executionIndex]];
    }
}
}








