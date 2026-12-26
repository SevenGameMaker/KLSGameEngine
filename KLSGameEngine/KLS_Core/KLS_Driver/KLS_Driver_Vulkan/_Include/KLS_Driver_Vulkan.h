#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>

#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <vulkan/vulkan.h>

#include <array>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace KLS
{
namespace core
{
	class KLS_Texture_Vulkan_GPU;
	class KLS_Mesh_Vulkan_GPU;

	// Lifecycle, rendering, and resource operations are owned by the application/render thread.
	// The internal mutex serializes backend entry points that acquire it; diagnostic getters are not
	// safe to race against cleanup.
	class KLS_Driver_Vulkan final : public KLS_Driver
	{
	public:
		KLS_Driver_Vulkan() = default;
		~KLS_Driver_Vulkan() override;

		const char* getBackendName() const noexcept override { return "Vulkan"; }
		bool initialize(const KLS_EngineCreationParameters& params) override;
		bool isDeviceReady() override;
		bool cleanup() override;
		bool clearWindow(KLS_Window& window, const KLS_ClearColor& color) override;
		bool executeFrameGraph(KLS_Window& window, const KLS_FrameGraph& graph, std::uint64_t frameIndex = 0) override;
		bool drawTexturedQuad(KLS_Window& window, const KLS_Texture_GPU& texture, const KLS_ClearColor& color) override;
		bool drawTexturedQuads(KLS_Window& window, std::span<const KLS_TexturedQuad> quads, const KLS_ClearColor& color) override;
		bool createBuffer(const KLS_BufferCreateInfo& createInfo, KLS_DriverBuffer& buffer) override;
		bool destroyBuffer(KLS_DriverBuffer& buffer) override;
		bool writeBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, const void* data, std::size_t size) override;
		bool readBuffer(const KLS_DriverBuffer& buffer, std::uint64_t offset, void* data, std::size_t size) override;

		std::unique_ptr<KLS_Texture_GPU> createTextureResource(const KLS_UUID& uuid) override;
		std::unique_ptr<KLS_Mesh_GPU> createMeshResource(const KLS_UUID& uuid) override;
		std::unique_ptr<KLS_ShaderModuleResource> createShaderModuleResource(KLS_SHADER_BINARY_FORMAT format, std::span<const std::uint32_t> bytecode) override;
		std::shared_ptr<KLS_GraphicsPipelineResource> createGraphicsPipelineResource(KLS_WindowId windowId, const KLS_PipelineVariantDescription& description, std::span<const KLS_ShaderModuleBinding> modules) override;
		std::shared_ptr<KLS_ResourceSetResource> createResourceSet(
			const std::shared_ptr<const KLS_GraphicsPipelineResource>& pipeline,
			std::span<const KLS_ResourceBindingValue> values) override;

		const char* getDeviceName() const noexcept { return m_DeviceName; }
		KLS_DriverFrameStats getLastFrameStats() const noexcept override { return m_LastFrameStats; }

	private:
		KLS_PRESENT_MODE m_RequestedPresentMode = KLS_PRESENT_MODE::KLS_FIFO;
		std::uint32_t m_RequestedFramesInFlight = 1;
		KLS_DriverFrameStats m_LastFrameStats;
		struct SwapchainResources
		{
			VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
			VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
			VkRenderPass m_RenderPass = VK_NULL_HANDLE;
			// Lazily created backbuffer render-pass variants, indexed by loadMode * 2 + storeDepth
			// (loadMode: 0 don't care, 1 clear, 2 load existing contents).
			std::array<VkRenderPass, 6> m_BackbufferPasses{};
			// Variants indexed by initial-layout reuse, color store, and depth store flags.
			// 3 color loads x 3 depth loads x final color layout x color/depth stores x reused layout.
			std::array<VkRenderPass, 144> m_OffscreenPasses{};
			struct OffscreenTarget
			{
				VkImage m_Image = VK_NULL_HANDLE;
				VkDeviceMemory m_Memory = VK_NULL_HANDLE;
				VkImageView m_View = VK_NULL_HANDLE;
				VkImage m_DepthImage = VK_NULL_HANDLE;
				VkDeviceMemory m_DepthMemory = VK_NULL_HANDLE;
				VkImageView m_DepthView = VK_NULL_HANDLE;
				VkFramebuffer m_Framebuffer = VK_NULL_HANDLE;
				VkDescriptorSet m_DescriptorSet = VK_NULL_HANDLE;
			};
			std::map<std::string, OffscreenTarget> m_OffscreenTargets;
			std::vector<VkImage> m_Images;
			VkFormat m_ColorFormat = VK_FORMAT_UNDEFINED;
			VkFormat m_DepthFormat = VK_FORMAT_UNDEFINED;
			VkPipeline m_QuadPipeline = VK_NULL_HANDLE;
			VkPipeline m_MeshPipeline = VK_NULL_HANDLE;
			VkPipelineLayout m_MeshPipelineLayout = VK_NULL_HANDLE;
			std::vector<VkImageView> m_ImageViews;
			std::vector<VkImage> m_DepthImages;
			std::vector<VkDeviceMemory> m_DepthMemories;
			std::vector<VkImageView> m_DepthImageViews;
			std::vector<VkFramebuffer> m_Framebuffers;
			std::vector<VkCommandBuffer> m_CommandBuffers;
			// one per swapchain image so a presentation still waiting on a semaphore is never re-signaled
			std::vector<VkSemaphore> m_RenderFinished;
			std::vector<VkFence> m_ImagesInFlight;
			// Host-visible per-instance vertex data for instanced draws. Chunks are rewound only after their slot fence signals.
			struct InstanceChunk
			{
				VkBuffer m_Buffer = VK_NULL_HANDLE;
				VkDeviceMemory m_Memory = VK_NULL_HANDLE;
				void* m_Mapped = nullptr;
				VkDeviceSize m_Size = 0;
			};
			struct FrameResources
			{
				VkSemaphore m_ImageAvailable = VK_NULL_HANDLE;
				VkFence m_InFlightFence = VK_NULL_HANDLE;
				VkQueryPool m_GpuTimestampQueryPool = VK_NULL_HANDLE;
				bool m_GpuTimestampPending = false;
                std::uint64_t m_GpuFrameIndex = 0;
				std::vector<InstanceChunk> m_InstanceChunks;
				std::size_t m_InstanceChunkIndex = 0;
				VkDeviceSize m_InstanceCursor = 0;
			};
			std::vector<FrameResources> m_FrameResources;
			std::size_t m_CurrentFrameIndex = 0;
			VkExtent2D m_Extent{};
			std::uint32_t m_RequestedWidth = 0;
			std::uint32_t m_RequestedHeight = 0;
		};

		struct BufferAllocation
		{
			VkBuffer m_Buffer = VK_NULL_HANDLE;
			VkDeviceMemory m_Memory = VK_NULL_HANDLE;
			VkDeviceSize m_AllocationSize = 0;
			VkDeviceSize m_Size = 0;
			VkMemoryPropertyFlags m_MemoryProperties = 0;
			VkBufferUsageFlags m_Usage = 0;
			KLS_BUFFER_MEMORY_USAGE m_MemoryUsage = KLS_BUFFER_MEMORY_USAGE::GPU_ONLY;
			std::uint32_t m_ResourceSetReferences = 0;
			bool m_DestroyRequested = false;
		};

		struct RetiredBuffer
		{
			VkFence m_Fence = VK_NULL_HANDLE;
			VkBuffer m_Buffer = VK_NULL_HANDLE;
			VkDeviceMemory m_Memory = VK_NULL_HANDLE;
		};
		std::vector<RetiredBuffer> m_RetiredBuffers;
		void releaseRetiredBuffer(RetiredBuffer& retired);
		void collectRetiredBuffers(bool waitForAll);
		bool retainBufferForResourceSet(const KLS_DriverBuffer& buffer, VkDescriptorType expectedType,
			VkDeviceSize offset, VkDeviceSize range, VkDescriptorBufferInfo& descriptor);
		void releaseBufferResourceSetReference(std::uint64_t id);
		void queueBufferRetirement(std::uint64_t id, BufferAllocation& allocation);

		// Resources of an asynchronous upload that the GPU may still be reading.
		struct PendingUpload
		{
			VkFence m_Fence = VK_NULL_HANDLE;
			VkCommandBuffer m_CommandBuffer = VK_NULL_HANDLE;
			VkBuffer m_StagingBuffer = VK_NULL_HANDLE;
			VkDeviceMemory m_StagingMemory = VK_NULL_HANDLE;
		};
		void releasePendingUpload(PendingUpload& upload);
		void retirePendingUploads(bool waitForAll);

		/* TEXTURE */
		// Image objects whose destruction waits for all work submitted before they were retired.
		struct RetiredTexture
		{
			VkFence m_Fence = VK_NULL_HANDLE;
			VkImageView m_View = VK_NULL_HANDLE;
			VkImage m_Image = VK_NULL_HANDLE;
			VkDeviceMemory m_Memory = VK_NULL_HANDLE;
			VkDescriptorSet m_DescriptorSet = VK_NULL_HANDLE;
		};
		std::vector<RetiredTexture> m_RetiredTextures;

		void releaseRetiredTexture(RetiredTexture& retired);
		void collectRetiredTextures(bool waitForAll);

		bool createTexture(KLS_Texture_Vulkan_GPU& texture, const KLS_TextureDescription& description);
		bool destroyTexture(KLS_Texture_Vulkan_GPU& texture);
		bool writeTexture(KLS_Texture_Vulkan_GPU& texture, const KLS_TextureUploadDescription& source, const void* data, std::size_t size);

		
		/* MESHES */
		// Buffer objects whose destruction waits for previously submitted GPU work.
		struct RetiredPipeline
		{
			VkPipeline m_Pipeline = VK_NULL_HANDLE;
			VkPipelineLayout m_Layout = VK_NULL_HANDLE;
			std::vector<VkDescriptorSetLayout> m_SetLayouts;
		};
		std::vector<RetiredPipeline> m_RetiredPipelines;
		void retirePipeline(VkPipeline pipeline, VkPipelineLayout layout, std::vector<VkDescriptorSetLayout> setLayouts);
		void collectRetiredPipelines(bool waitForAll);
		struct RetiredResourceSet
		{
			VkDescriptorPool m_Pool = VK_NULL_HANDLE;
			std::vector<std::uint64_t> m_BufferIds;
		};
		std::vector<RetiredResourceSet> m_RetiredResourceSets;
		void retireResourceSet(VkDescriptorPool pool, std::vector<std::uint64_t> bufferIds);

		struct RetiredMesh
		{
			VkFence m_Fence = VK_NULL_HANDLE;

			VkBuffer m_VertexBuffer = VK_NULL_HANDLE;
			VkDeviceMemory m_VertexMemory = VK_NULL_HANDLE;

			VkBuffer m_IndexBuffer = VK_NULL_HANDLE;
			VkDeviceMemory m_IndexMemory = VK_NULL_HANDLE;
		};
		std::vector<RetiredMesh> m_RetiredMeshes;

		void releaseRetiredMesh(RetiredMesh& retired);
		void collectRetiredMeshes(bool waitForAll);

		bool createMesh(KLS_Mesh_Vulkan_GPU& mesh, const KLS_MeshDescription& description);
		bool destroyMesh(KLS_Mesh_Vulkan_GPU& mesh);
		bool writeMesh(KLS_Mesh_Vulkan_GPU& destination, const KLS_MeshUploadDescription& description,
			std::span<const KLS_Vertex> vertices, std::span<const std::uint32_t> indices,
			std::span<const KLS_SubMesh> subMeshes);

		friend class KLS_Texture_Vulkan_GPU;
		friend class KLS_Mesh_Vulkan_GPU;


		bool renderWindow(KLS_Window& window, const KLS_ClearColor& color, std::span<const KLS_TexturedQuad> quads, const KLS_FrameGraph* graph = nullptr, std::uint64_t frameIndex = 0);
		bool ensureQuadResources();
		bool createQuadPipeline(SwapchainResources& resources);
		bool createMeshPipeline(SwapchainResources& resources, VkFormat depthFormat);
		bool ensureTextureDescriptor(KLS_Texture_Vulkan_GPU& texture);
		void destroyQuadResources();
		bool ensurePresentationResources(KLS_Window& window, SwapchainResources*& resources);
		bool createSwapchain(SwapchainResources& resources, std::uint32_t width, std::uint32_t height);
		void destroySwapchain(SwapchainResources& resources);
		VkRenderPass getBackbufferRenderPass(SwapchainResources& resources, int loadMode, bool storeDepth);
		bool ensureOffscreenRenderPass(SwapchainResources& resources);
		bool ensureOffscreenTarget(SwapchainResources& resources, const KLS_FrameGraph::Resource& color,
			const KLS_FrameGraph::Resource* depth, SwapchainResources::OffscreenTarget*& target);
		void destroyOffscreenTargets(SwapchainResources& resources);
		bool createImage2D(VkFormat format, VkExtent2D extent, VkImageUsageFlags usage, VkImageAspectFlags aspect,
			VkImage& image, VkDeviceMemory& memory, VkImageView& view);
		bool createDeviceForSurface(VkSurfaceKHR surface);
		bool findMemoryType(std::uint32_t typeBits, VkMemoryPropertyFlags required, VkMemoryPropertyFlags preferred, std::uint32_t& memoryTypeIndex, VkMemoryPropertyFlags& memoryProperties) const;
		bool allocateInstanceSpace(SwapchainResources& resources, VkDeviceSize bytes, VkBuffer& buffer, VkDeviceSize& offset, void*& mapped);
		void destroyInstanceChunks(SwapchainResources& resources);
		bool resolveBuffer(const KLS_DriverBuffer& handle, BufferAllocation*& allocation);
		VkBufferUsageFlags toVulkanUsage(KLS_BUFFER_USAGE usage) const;
		VkFormat toVulkanFormat(KLS_TEXTURE_FORMAT format, KLS_TEXTURE_DATA_TYPE dataType, KLS_TEXTURE_COLOR_SPACE colorSpace) const;

		VkInstance m_Instance = VK_NULL_HANDLE;
		VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
		VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
		VkDevice m_Device = VK_NULL_HANDLE;
		VkQueue m_GraphicsQueue = VK_NULL_HANDLE;
		VkQueue m_PresentQueue = VK_NULL_HANDLE;
		VkCommandPool m_CommandPool = VK_NULL_HANDLE;
		VkDescriptorSetLayout m_QuadDescriptorSetLayout = VK_NULL_HANDLE;
		VkPipelineLayout m_QuadPipelineLayout = VK_NULL_HANDLE;
		VkDescriptorPool m_QuadDescriptorPool = VK_NULL_HANDLE;
		VkSampler m_QuadSampler = VK_NULL_HANDLE;
		VkShaderModule m_QuadVertexShader = VK_NULL_HANDLE;
		VkShaderModule m_QuadFragmentShader = VK_NULL_HANDLE;
		std::uint32_t m_GraphicsQueueFamily = UINT32_MAX;
		std::uint32_t m_TimestampValidBits = 0;
		double m_TimestampPeriodNanoseconds = 0.0;
		std::uint32_t m_PresentQueueFamily = UINT32_MAX;
		std::uint32_t m_DeviceApiVersion = 0;
		std::uint32_t m_DriverVersion = 0;
		std::uint32_t m_VendorId = 0;
		std::uint32_t m_DeviceId = 0;
		VkPhysicalDeviceType m_DeviceType = VK_PHYSICAL_DEVICE_TYPE_OTHER;
		char m_DeviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE]{};
		std::unordered_map<std::uint64_t, BufferAllocation> m_Buffers;
		std::unordered_map<KLS_WindowId, SwapchainResources> m_Swapchains;
		std::vector<PendingUpload> m_PendingUploads;
		std::uint64_t m_NextBufferId = 1;
		mutable std::mutex m_Mutex;
	};
}
}



