#pragma once

#include <KLS_Core/_Include/_KLS_Enums.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_TextureTypes.h>
#include <KLS_Core/_Include/KLS_MeshTypes.h>
#include <KLS_Core/_Include/KLS_Window.h>
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_AssetId.h>
#include <KLS_Core/_Include/KLS_ShaderTypes.h>
#include <KLS_Core/_Include/KLS_PipelineTypes.h>
#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <unordered_map>
#include <vector>

namespace KLS
{
namespace core
{
	class KLS_Texture_GPU;
	class KLS_Mesh_GPU;
	class KLS_FrameGraph;
	class KLS_GraphicsPipelineResource;
	class KLS_GraphicsPipelineResource
	{
	public:
		KLS_AssetId getAssetId() const noexcept { return m_AssetId; }
		virtual ~KLS_GraphicsPipelineResource() = default;
	private:
		KLS_AssetId m_AssetId = KLS_AssetId::generate();
	};
	class KLS_ShaderModuleResource
	{
	public:
		virtual ~KLS_ShaderModuleResource() = default;
	};

	struct KLS_ShaderModuleBinding
	{
		KLS_SHADER_STAGE m_Stage = KLS_SHADER_STAGE::KLS_VERTEX;
		std::string m_EntryPoint = "main";
		std::shared_ptr<const KLS_ShaderModuleResource> m_Module;
	};

	enum class KLS_BUFFER_USAGE
	{
		NONE = 0,
		VERTEX = 1u << 0,
		INDEX = 1u << 1,
		UNIFORM = 1u << 2,
		STORAGE = 1u << 3,
		TRANSFER_SOURCE = 1u << 4,
		TRANSFER_DESTINATION = 1u << 5
	};

	constexpr KLS_BUFFER_USAGE operator|(KLS_BUFFER_USAGE lhs, KLS_BUFFER_USAGE rhs) noexcept
	{
		return static_cast<KLS_BUFFER_USAGE>(static_cast<std::uint32_t>(lhs) | static_cast<std::uint32_t>(rhs));
	}

	enum class KLS_BUFFER_MEMORY_USAGE : std::uint8_t
	{
		GPU_ONLY,
		CPU_TO_GPU,
		GPU_TO_CPU
	};

	struct KLS_BufferCreateInfo
	{
		std::uint64_t m_Size = 0;
		KLS_BUFFER_USAGE m_Usage = KLS_BUFFER_USAGE::NONE;
		KLS_BUFFER_MEMORY_USAGE m_MemoryUsage = KLS_BUFFER_MEMORY_USAGE::GPU_ONLY;
	};

	struct KLS_DriverBuffer
	{
		std::uint64_t m_Id = 0;
		std::uint64_t m_Size = 0;

		bool isValid() const noexcept { return m_Id != 0; }
	};

	struct KLS_ResourceBindingValue
	{
		std::uint32_t m_Set = 0;
		std::uint32_t m_Binding = 0;
		std::uint32_t m_ArrayElement = 0;
		KLS_RESOURCE_BINDING_TYPE m_Type = KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE;
		std::shared_ptr<const KLS_Texture_GPU> m_Texture;
		KLS_DriverBuffer m_Buffer{};
		std::uint64_t m_BufferOffset = 0;
		std::uint64_t m_BufferRange = 0;
	};

	class KLS_ResourceSetResource
	{
	public:
		KLS_AssetId getAssetId() const noexcept { return m_AssetId; }
		virtual ~KLS_ResourceSetResource() = default;
	private:
		KLS_AssetId m_AssetId = KLS_AssetId::generate();
	};


	struct KLS_TextureUploadDescription
	{
		KLS_TEXTURE_FORMAT m_Format = KLS_TEXTURE_FORMAT::RGBA;
		KLS_TEXTURE_DATA_TYPE m_DataType = KLS_TEXTURE_DATA_TYPE::UNORM8;
		KLS_TEXTURE_COLOR_SPACE m_ColorSpace = KLS_TEXTURE_COLOR_SPACE::LINEAR;
		std::uint32_t m_Width = 0;
		std::uint32_t m_Height = 1;
		std::uint32_t m_Depth = 1;
		std::size_t m_RowPitch = 0;
		std::size_t m_SlicePitch = 0;
	};

	struct KLS_ClearColor
	{
		float m_R = 0.0f;
		float m_G = 0.0f;
		float m_B = 0.0f;
		float m_A = 1.0f;
	};

	// One textured rectangle. The rectangle is given in normalized window coordinates, origin at the top left,
	// and the whole texture is stretched over it.
	struct KLS_TexturedQuad
	{
		const KLS_Texture_GPU* m_Texture = nullptr;
		float m_X = 0.0f;
		float m_Y = 0.0f;
		float m_Width = 1.0f;
		float m_Height = 1.0f;
	};

	struct KLS_MeshDrawCommand
{
    KLS_AssetId m_MeshAsset;
    const KLS_Mesh_GPU* m_Mesh = nullptr;
    std::uint32_t m_SubMeshIndex = KLS_MESH_ALL_SUBMESHES;
    std::uint32_t m_LOD = 0;
	KLS_AssetId m_PipelineAsset;
	KLS_AssetId m_ResourceSetAsset;
	const KLS_GraphicsPipelineResource* m_Pipeline = nullptr;
	const KLS_ResourceSetResource* m_ResourceSet = nullptr;
    std::array<float, 16> m_ModelViewProjection{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    // Three column-major vec3 columns padded to vec4 for shader push-constant layout.
    std::array<float, 12> m_NormalMatrix{ 1,0,0,0, 0,1,0,0, 0,0,1,0 };
    // xyz is the active directional light's world direction; w is diffuse intensity.
    std::array<float, 4> m_LightDirectionIntensity{ -0.45f, 0.8f, -0.35f, 0.95f };
    // Instanced submission: m_InstanceCount > 0 draws the mesh once per entry of m_InstanceModels (column-major
    // model matrices, 16 floats each) using m_ViewProjection. The caller keeps the array alive until the pass executes.
    std::uint32_t m_InstanceCount = 0;
    const std::array<float, 16>* m_InstanceModels = nullptr;
    std::array<float, 16> m_ViewProjection{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
};

    // A colored vertex in world space. Line lists consume pairs of these vertices.
    struct KLS_LineVertex
    {
        std::array<float, 3> m_Position{ 0.0f, 0.0f, 0.0f };
        std::array<float, 4> m_Color{ 1.0f, 1.0f, 1.0f, 1.0f };
    };

    struct KLS_LineDrawCommand
    {
        std::span<const KLS_LineVertex> m_Vertices;
        const KLS_GraphicsPipelineResource* m_Pipeline = nullptr;
        std::array<float, 16> m_ViewProjection{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    };

    // A colored world-space vertex for renderer-owned, non-indexed triangle geometry.
    struct KLS_TriangleVertex
    {
        std::array<float, 3> m_Position{ 0.0f, 0.0f, 0.0f };
        std::array<float, 4> m_Color{ 1.0f, 1.0f, 1.0f, 1.0f };
    };

    struct KLS_TriangleDrawCommand
    {
        std::span<const KLS_TriangleVertex> m_Vertices;
        const KLS_GraphicsPipelineResource* m_Pipeline = nullptr;
        std::array<float, 16> m_ViewProjection{ 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 };
    };

    // Indexed, pipeline-driven geometry for custom 2D/3D features. The graph owns synchronization;
    // the selected pipeline defines vertex layout, topology, blend/depth behavior, and shaders.
    struct KLS_IndexedDrawCall
    {
        const KLS_ResourceSetResource* m_Resources = nullptr;
        std::uint32_t m_IndexCount = 0;
        std::uint32_t m_FirstIndex = 0;
        std::int32_t m_VertexOffset = 0;
        bool m_UseScissor = false;
        std::uint32_t m_ScissorX = 0;
        std::uint32_t m_ScissorY = 0;
        std::uint32_t m_ScissorWidth = 0;
        std::uint32_t m_ScissorHeight = 0;
    };

    struct KLS_IndexedGeometryDrawCommand
    {
        const KLS_GraphicsPipelineResource* m_Pipeline = nullptr;
        std::span<const std::byte> m_VertexData;
        std::uint32_t m_VertexStride = 0;
        std::span<const std::uint32_t> m_Indices;
        std::span<const KLS_IndexedDrawCall> m_DrawCalls;
        std::span<const std::byte> m_PushConstants;
    };

// Backend-neutral commands a renderer module can request while its graph pass is recorded.
	class KLS_RenderPassContext
	{
	public:
		using TexturedQuadDraw = std::function<bool(std::span<const KLS_TexturedQuad>)>;
        using ColorClear = std::function<bool(const KLS_ClearColor&)>;
		using MeshDraw = std::function<bool(std::span<const KLS_MeshDrawCommand>)>;
		using LineDraw = std::function<bool(const KLS_LineDrawCommand&)>;
		using TriangleDraw = std::function<bool(const KLS_TriangleDrawCommand&)>;
		using IndexedGeometryDraw = std::function<bool(const KLS_IndexedGeometryDrawCommand&)>;
		using ViewportSet = std::function<bool(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>;
		KLS_RenderPassContext(TexturedQuadDraw drawTexturedQuads, ColorClear clearColor, MeshDraw drawMeshes,
			LineDraw drawLines, TriangleDraw drawTriangles, IndexedGeometryDraw drawIndexedGeometry, ViewportSet setViewport)
			: m_DrawTexturedQuads(std::move(drawTexturedQuads)), m_ClearColor(std::move(clearColor)),
			m_DrawMeshes(std::move(drawMeshes)), m_DrawLines(std::move(drawLines)),
			m_DrawTriangles(std::move(drawTriangles)), m_DrawIndexedGeometry(std::move(drawIndexedGeometry)), m_SetViewport(std::move(setViewport)) {}
		bool drawTexturedQuads(std::span<const KLS_TexturedQuad> quads)
		{
			return permit(k_OpDrawQuads) && m_DrawTexturedQuads && m_DrawTexturedQuads(quads);
		}
			bool clearColor(const KLS_ClearColor& color)
		{
			return permit(k_OpClearColor) && m_ClearColor && m_ClearColor(color);
		}
			bool drawMeshes(std::span<const KLS_MeshDrawCommand> meshes)
		{
			return permit(k_OpDrawMeshes) && m_DrawMeshes && m_DrawMeshes(meshes);
		}
		bool drawLines(const KLS_LineDrawCommand& lines)
		{
			return permit(k_OpDrawLines) && m_DrawLines && m_DrawLines(lines);
		}
		bool drawTriangles(const KLS_TriangleDrawCommand& triangles)
		{
			return permit(k_OpDrawTriangles) && m_DrawTriangles && m_DrawTriangles(triangles);
		}
		bool drawIndexedGeometry(const KLS_IndexedGeometryDrawCommand& geometry)
		{
			return permit(k_OpDrawIndexedGeometry) && m_DrawIndexedGeometry && m_DrawIndexedGeometry(geometry);
		}
		bool setViewport(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height)
		{
			return permit(k_OpSetViewport) && width > 0 && height > 0 && m_SetViewport && m_SetViewport(x, y, width, height);
		}
		// Operations a pass may record. A graph pass is only granted what its declared resource access allows.
		static constexpr std::uint8_t k_OpClearColor = 1u << 0;
		static constexpr std::uint8_t k_OpDrawQuads = 1u << 1;
		static constexpr std::uint8_t k_OpDrawMeshes = 1u << 2;
		static constexpr std::uint8_t k_OpDrawTargetQuads = 1u << 3;
		static constexpr std::uint8_t k_OpSetViewport = 1u << 4;
		static constexpr std::uint8_t k_OpDrawLines = 1u << 5;
		static constexpr std::uint8_t k_OpDrawTriangles = 1u << 6;
		static constexpr std::uint8_t k_OpDrawIndexedGeometry = 1u << 7;
		static constexpr std::uint8_t k_OpAll = k_OpClearColor | k_OpDrawQuads | k_OpDrawMeshes | k_OpDrawTargetQuads | k_OpSetViewport | k_OpDrawLines | k_OpDrawTriangles | k_OpDrawIndexedGeometry;
		void restrictOperations(std::uint8_t permitted) noexcept { m_Permitted = permitted; }
		bool hadUndeclaredAccess() const noexcept { return m_UndeclaredAccess; }

		// Draws a graph-owned render target (identified by its graph resource index) as a normalized-rect quad.
		// Only targets the pass declared as sampled reads may be drawn.
		using TargetQuadDraw = std::function<bool(std::uint32_t, float, float, float, float)>;
		void setTargetQuadDraw(TargetQuadDraw draw, std::vector<std::uint32_t> readableResources)
		{
			m_DrawTargetQuad = std::move(draw);
			m_ReadableResources = std::move(readableResources);
		}
		bool drawTargetQuad(std::uint32_t resource, float x, float y, float width, float height)
		{
			if (!permit(k_OpDrawTargetQuads)) { return false; }
			if (std::find(m_ReadableResources.begin(), m_ReadableResources.end(), resource) == m_ReadableResources.end())
			{
				m_UndeclaredAccess = true;
				return false;
			}
			return m_DrawTargetQuad && m_DrawTargetQuad(resource, x, y, width, height);
		}
	private:
		bool permit(std::uint8_t operation) noexcept
		{
			if ((m_Permitted & operation) != 0) { return true; }
			m_UndeclaredAccess = true;
			return false;
		}
		std::uint8_t m_Permitted = k_OpAll;
		bool m_UndeclaredAccess = false;
		TargetQuadDraw m_DrawTargetQuad;
		std::vector<std::uint32_t> m_ReadableResources;
		TexturedQuadDraw m_DrawTexturedQuads;
        ColorClear m_ClearColor;
		MeshDraw m_DrawMeshes;
		LineDraw m_DrawLines;
		TriangleDraw m_DrawTriangles;
		IndexedGeometryDraw m_DrawIndexedGeometry;
		ViewportSet m_SetViewport;
	};

	// Per-frame work counters a backend records while executing one graph; used for baseline measurement.
	struct KLS_DriverFrameStats
	{
		std::uint32_t m_PassesExecuted = 0;
		std::uint32_t m_RenderPasses = 0;
		std::uint32_t m_Barriers = 0;
		std::uint32_t m_PipelineBinds = 0;
		std::uint32_t m_ResourceSetBinds = 0;
		std::uint32_t m_DrawCalls = 0;
		std::uint32_t m_InstancedDrawCalls = 0;
		std::uint32_t m_InstancesDrawn = 0;
		std::uint32_t m_Triangles = 0;
		double m_FenceWaitMs = 0.0;
		double m_AcquireWaitMs = 0.0;
		double m_RecordMs = 0.0;
		double m_QueueSubmitMs = 0.0;
		double m_QueuePresentMs = 0.0;
		double m_SubmitPresentMs = 0.0;
		// GPU duration from timestamp queries for the most recently completed submission (one frame delayed).
		double m_GpuExecutionMs = 0.0;
        std::uint64_t m_GpuFrameIndex = 0;
		bool m_HasGpuTimestamp = false;
	};

	class KLS_Driver 
	{
	public:
		virtual ~KLS_Driver() = default;

		// Resource owners remain in the backend. Render packets use these IDs and resolve a temporary owner at submission.
		std::shared_ptr<const KLS_GraphicsPipelineResource> findGraphicsPipeline(KLS_AssetId id) const
		{ const auto found = m_GraphicsPipelines.find(id); return found == m_GraphicsPipelines.end() ? nullptr : found->second; }
		std::shared_ptr<const KLS_ResourceSetResource> findResourceSet(KLS_AssetId id) const
		{ const auto found = m_ResourceSets.find(id); return found == m_ResourceSets.end() ? nullptr : found->second; }
		bool releaseGraphicsPipeline(KLS_AssetId id) { return m_GraphicsPipelines.erase(id) != 0; }
		bool releaseResourceSet(KLS_AssetId id) { return m_ResourceSets.erase(id) != 0; }

		// Counters from the most recent executeFrameGraph call.
		virtual KLS_DriverFrameStats getLastFrameStats() const noexcept { return {}; }

		virtual const char* getBackendName() const noexcept = 0;
		virtual bool initialize(const KLS_EngineCreationParameters& params) = 0;
		// True once GPU resources can be created (some backends need a window surface before they have a device).
		virtual bool isDeviceReady() = 0;
		// Base cleanup returns the KLS_FAILURE sentinel used to terminate cleanup cascades.
		virtual bool cleanup() { clearRetainedResources(); return KLS_FAILURE; }
		virtual bool clearWindow(KLS_Window& window, const KLS_ClearColor& color) = 0;
		// Executes a compiled backend-neutral graph and presents its backbuffer.
		virtual bool executeFrameGraph(KLS_Window& window, const KLS_FrameGraph& graph, std::uint64_t frameIndex = 0) = 0;
		// Prototype path: clears the window, draws the texture aspect-fit as a quad, and presents. Superseded by the framegraph.
		virtual bool drawTexturedQuad(KLS_Window& window, const KLS_Texture_GPU& texture, const KLS_ClearColor& color) = 0;
		// Clears the window, draws the quads in order (later quads on top), and presents.
		virtual bool drawTexturedQuads(KLS_Window& window, std::span<const KLS_TexturedQuad> quads, const KLS_ClearColor& color) = 0;
		virtual bool createBuffer(const KLS_BufferCreateInfo& createInfo, KLS_DriverBuffer& buffer) = 0;
		virtual bool destroyBuffer(KLS_DriverBuffer& buffer) = 0;
		virtual bool writeBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, const void* data, std::size_t size) = 0;
		virtual bool readBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, void* data, std::size_t size) = 0;

		virtual std::unique_ptr<KLS_Texture_GPU> createTextureResource(const KLS_UUID& uuid) = 0;
		virtual std::unique_ptr<KLS_Mesh_GPU> createMeshResource(const KLS_UUID& uuid) = 0;
		virtual std::unique_ptr<KLS_ShaderModuleResource> createShaderModuleResource(KLS_SHADER_BINARY_FORMAT format, std::span<const std::uint32_t> bytecode) = 0;
		virtual std::shared_ptr<KLS_GraphicsPipelineResource> createGraphicsPipelineResource(KLS_WindowId windowId,
			const KLS_PipelineVariantDescription& description, std::span<const KLS_ShaderModuleBinding> modules) = 0;
		// Creates an immutable descriptor/resource set compatible with the pipeline layout.
		// The set retains all GPU resources it references until fence-safe reclamation.
		virtual std::shared_ptr<KLS_ResourceSetResource> createResourceSet(
			const std::shared_ptr<const KLS_GraphicsPipelineResource>& pipeline,
			std::span<const KLS_ResourceBindingValue> values) = 0;
	protected:
		void retainGraphicsPipeline(const std::shared_ptr<KLS_GraphicsPipelineResource>& resource)
		{ if (resource) m_GraphicsPipelines.insert_or_assign(resource->getAssetId(), resource); }
		void retainResourceSet(const std::shared_ptr<KLS_ResourceSetResource>& resource)
		{ if (resource) m_ResourceSets.insert_or_assign(resource->getAssetId(), resource); }
		void clearRetainedResources()
		{ m_ResourceSets.clear(); m_GraphicsPipelines.clear(); }
	private:
		std::unordered_map<KLS_AssetId, std::shared_ptr<KLS_GraphicsPipelineResource>> m_GraphicsPipelines;
		std::unordered_map<KLS_AssetId, std::shared_ptr<KLS_ResourceSetResource>> m_ResourceSets;
	};

	KLS_Driver* KLS_createDriver(KLS_DRIVERTYPE type);
}
}


