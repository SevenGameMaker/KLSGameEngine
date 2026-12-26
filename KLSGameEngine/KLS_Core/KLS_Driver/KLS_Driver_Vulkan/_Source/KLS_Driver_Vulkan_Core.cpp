#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Vulkan_QuadShaders.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Texture_Vulkan_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Mesh_Vulkan_GPU.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_VulkanPipelineResources.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_FrameGraph.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_EngineCreationParameters.h>
#include <KLS_Core/_Include/KLS_EnumMagic.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <exception>
#include <limits>
#include <memory>


namespace KLS
{
	namespace core
	{
		namespace
		{

#ifdef _DEBUG
			VKAPI_ATTR VkBool32 VKAPI_CALL validationCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
				VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* data, void*)
			{
				const char* message = data != nullptr && data->pMessage != nullptr ? data->pMessage : "(no message)";
				if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) { KLS_ERROR("Vulkan validation: {}", message); }
				else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) { KLS_WARN("Vulkan validation: {}", message); }
				else { KLS_INFO("Vulkan validation: {}", message); }
				return VK_FALSE;
			}
#endif

			struct StateSync
			{
				VkImageLayout m_Layout = VK_IMAGE_LAYOUT_UNDEFINED;
				VkAccessFlags m_Access = 0;
				VkPipelineStageFlags m_Stage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			};

			StateSync describeState(KLS_FrameGraph::ResourceState state, bool isSource)
			{
				switch (state)
				{
				case KLS_FrameGraph::ResourceState::COLOR_ATTACHMENT:
					return { VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
				case KLS_FrameGraph::ResourceState::DEPTH_ATTACHMENT:
					return { VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
						VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT };
				case KLS_FrameGraph::ResourceState::SHADER_READ:
					return { VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT };
				case KLS_FrameGraph::ResourceState::PRESENT:
					return { VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT };
				default:
					return { VK_IMAGE_LAYOUT_UNDEFINED, 0, static_cast<VkPipelineStageFlags>(isSource ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT : VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT) };
				}
			}

			// layoutAlreadyApplied: a render pass final layout already moved the image into the target layout.
			void recordStateBarrier(VkCommandBuffer commandBuffer, VkImage image, VkImageAspectFlags aspect,
				KLS_FrameGraph::ResourceState before, KLS_FrameGraph::ResourceState after, bool layoutAlreadyApplied)
			{
				const StateSync source = describeState(before, true);
				const StateSync destination = describeState(after, false);
				VkImageMemoryBarrier barrier{};
				barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
				barrier.srcAccessMask = source.m_Access;
				barrier.dstAccessMask = destination.m_Access;
				barrier.oldLayout = layoutAlreadyApplied ? destination.m_Layout : source.m_Layout;
				barrier.newLayout = destination.m_Layout;
				barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
				barrier.image = image;
				barrier.subresourceRange = { aspect, 0, 1, 0, 1 };
				vkCmdPipelineBarrier(commandBuffer, source.m_Stage, destination.m_Stage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
			}
		}

		bool KLS_Driver_Vulkan::isDeviceReady()
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			return m_Device != VK_NULL_HANDLE;
		}

		bool KLS_Driver_Vulkan::initialize(const KLS_EngineCreationParameters& params)
		{
			if (m_Instance != VK_NULL_HANDLE || m_Device != VK_NULL_HANDLE)
			{
				KLS_ERROR("KLS_Driver_Vulkan::initialize() called more than once");
				return false;
			}
			m_RequestedPresentMode = params.m_PresentMode;
			KLS_INFO("Vulkan requested present mode: {}", KLS_ENUM_TO_STRING(m_RequestedPresentMode));
			if (params.m_FramesInFlight == 0 || params.m_FramesInFlight > 3)
			{
				KLS_ERROR("Frames in flight must be between 1 and 3 (got {})", params.m_FramesInFlight);
				return false;
			}
			m_RequestedFramesInFlight = params.m_FramesInFlight;
			KLS_INFO("Vulkan requested frames in flight: {}", m_RequestedFramesInFlight);

			std::uint32_t loaderVersion = VK_API_VERSION_1_0;
			const VkResult loaderVersionResult = vkEnumerateInstanceVersion(&loaderVersion);
			if (loaderVersionResult != VK_SUCCESS)
			{
				KLS_WARN("vkEnumerateInstanceVersion failed with VkResult {}; assuming Vulkan 1.0 loader", static_cast<int>(loaderVersionResult));
				loaderVersion = VK_API_VERSION_1_0;
			}
			KLS_INFO("Vulkan loader version {}.{}.{}; requesting Vulkan API {}.{}.{}",
				VK_VERSION_MAJOR(loaderVersion), VK_VERSION_MINOR(loaderVersion), VK_VERSION_PATCH(loaderVersion),
				VK_VERSION_MAJOR(VK_API_VERSION_1_0), VK_VERSION_MINOR(VK_API_VERSION_1_0), VK_VERSION_PATCH(VK_API_VERSION_1_0));

			VkApplicationInfo applicationInfo{};
			applicationInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
			applicationInfo.pApplicationName = "KLSGameEngine";
			applicationInfo.applicationVersion = VK_MAKE_API_VERSION(0, 1, 0, 0);
			applicationInfo.pEngineName = "KLSGameEngine";
			applicationInfo.engineVersion = VK_MAKE_API_VERSION(0, 1, 0, 0);
			applicationInfo.apiVersion = VK_API_VERSION_1_0;

			std::uint32_t extensionCount = 0;
			VkResult result = vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkEnumerateInstanceExtensionProperties failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			std::vector<VkExtensionProperties> availableExtensions(extensionCount);
			result = vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, availableExtensions.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkEnumerateInstanceExtensionProperties failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			const auto hasInstanceExtension = [&availableExtensions](const char* name)
				{
					return std::any_of(availableExtensions.begin(), availableExtensions.end(), [name](const VkExtensionProperties& extension)
						{
							return std::strcmp(extension.extensionName, name) == 0;
						});
				};
			if (!hasInstanceExtension(VK_KHR_SURFACE_EXTENSION_NAME) || !hasInstanceExtension(VK_KHR_WIN32_SURFACE_EXTENSION_NAME))
			{
				KLS_ERROR("Vulkan loader is missing required Win32 surface extensions");
				return false;
			}
			std::vector<const char*> instanceExtensions = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
			std::vector<const char*> instanceLayers;
			VkInstanceCreateInfo instanceInfo{};
			instanceInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
			instanceInfo.pApplicationInfo = &applicationInfo;

#ifdef _DEBUG
			// Validation is debug-only; each piece is optional so a machine without the SDK layers still runs.
			bool validationEnabled = false;
			std::uint32_t layerCount = 0;
			std::vector<VkLayerProperties> availableLayers;
			if (vkEnumerateInstanceLayerProperties(&layerCount, nullptr) == VK_SUCCESS && layerCount > 0)
			{
				availableLayers.resize(layerCount);
				vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());
			}
			const bool hasValidationLayer = std::any_of(availableLayers.begin(), availableLayers.end(), [](const VkLayerProperties& layer) { return std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0; });
			const bool hasDebugUtils = hasInstanceExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			if (hasValidationLayer && hasDebugUtils)
			{
				validationEnabled = true;
				instanceLayers.push_back("VK_LAYER_KHRONOS_validation");
				instanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			}
			else
			{
				KLS_WARN("Vulkan validation layer unavailable (layer: {}, debug utils: {}); continuing without validation", hasValidationLayer, hasDebugUtils);
			}
			const VkValidationFeatureEnableEXT enabledFeatures[] = {
				VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT,
				VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT };
			VkValidationFeaturesEXT validationFeatures{};
			validationFeatures.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
			validationFeatures.enabledValidationFeatureCount = static_cast<std::uint32_t>(std::size(enabledFeatures));
			validationFeatures.pEnabledValidationFeatures = enabledFeatures;
			if (validationEnabled && hasInstanceExtension(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME))
			{
				instanceExtensions.push_back(VK_EXT_VALIDATION_FEATURES_EXTENSION_NAME);
				instanceInfo.pNext = &validationFeatures;
			}
#endif

			instanceInfo.enabledLayerCount = static_cast<std::uint32_t>(instanceLayers.size());
			instanceInfo.ppEnabledLayerNames = instanceLayers.data();
			instanceInfo.enabledExtensionCount = static_cast<std::uint32_t>(instanceExtensions.size());
			instanceInfo.ppEnabledExtensionNames = instanceExtensions.data();
			result = vkCreateInstance(&instanceInfo, nullptr, &m_Instance);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateInstance failed with VkResult {}", static_cast<int>(result));
				return false;
			}

#ifdef _DEBUG
			if (validationEnabled)
			{
				const auto createMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
					vkGetInstanceProcAddr(m_Instance, "vkCreateDebugUtilsMessengerEXT"));
				VkDebugUtilsMessengerCreateInfoEXT messengerInfo{};
				messengerInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
				messengerInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
					VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
				messengerInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
					VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
				messengerInfo.pfnUserCallback = validationCallback;
				if (createMessenger != nullptr &&
					createMessenger(m_Instance, &messengerInfo, nullptr, &m_DebugMessenger) == VK_SUCCESS)
				{
					KLS_INFO("Vulkan validation layer enabled (synchronization + best practices)");
				}
				else
				{
					KLS_WARN("Vulkan validation layer loaded but the debug messenger could not be created");
				}
			}
#endif

			KLS_INFO("Vulkan instance initialized with Win32 surface support; physical device selection will use the first render window");
			return true;
		}

		bool KLS_Driver_Vulkan::createDeviceForSurface(VkSurfaceKHR surface)
		{
			std::uint32_t physicalDeviceCount = 0;
			VkResult result = vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, nullptr);
			if (result != VK_SUCCESS || physicalDeviceCount == 0)
			{
				KLS_ERROR("Vulkan found no physical devices (VkResult {})", static_cast<int>(result));
				return false;
			}

			std::vector<VkPhysicalDevice> physicalDevices(physicalDeviceCount);
			result = vkEnumeratePhysicalDevices(m_Instance, &physicalDeviceCount, physicalDevices.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkEnumeratePhysicalDevices failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			int bestScore = std::numeric_limits<int>::min();
			VkPhysicalDevice selectedDevice = VK_NULL_HANDLE;
			std::uint32_t selectedQueueFamily = UINT32_MAX;
			VkPhysicalDeviceProperties selectedProperties{};
			for (VkPhysicalDevice candidate : physicalDevices)
			{
				std::uint32_t extensionCount = 0;
				result = vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, nullptr);
				if (result != VK_SUCCESS)
				{
					continue;
				}
				std::vector<VkExtensionProperties> extensions(extensionCount);
				result = vkEnumerateDeviceExtensionProperties(candidate, nullptr, &extensionCount, extensions.data());
				if (result != VK_SUCCESS || std::none_of(extensions.begin(), extensions.end(), [](const VkExtensionProperties& extension)
					{
						return std::strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
					}))
				{
					continue;
				}

				std::uint32_t queueCount = 0;
				vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, nullptr);
				std::vector<VkQueueFamilyProperties> queues(queueCount);
				vkGetPhysicalDeviceQueueFamilyProperties(candidate, &queueCount, queues.data());
				for (std::uint32_t index = 0; index < queueCount; ++index)
				{
					VkBool32 supportsPresent = VK_FALSE;
					result = vkGetPhysicalDeviceSurfaceSupportKHR(candidate, index, surface, &supportsPresent);
					if (result != VK_SUCCESS || queues[index].queueCount == 0 ||
						(queues[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0 || supportsPresent == VK_FALSE)
					{
						continue;
					}

					VkPhysicalDeviceProperties properties{};
					vkGetPhysicalDeviceProperties(candidate, &properties);
					const int score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 :
						(properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0);
					if (score > bestScore)
					{
						bestScore = score;
						selectedDevice = candidate;
						selectedQueueFamily = index;
						selectedProperties = properties;
						m_TimestampValidBits = queues[index].timestampValidBits;
					}
				}
			}

			if (selectedDevice == VK_NULL_HANDLE)
			{
				KLS_ERROR("No Vulkan device has a queue supporting both graphics and Win32 presentation with VK_KHR_swapchain");
				return false;
			}

			constexpr float queuePriority = 1.0f;
			VkDeviceQueueCreateInfo queueInfo{};
			queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
			queueInfo.queueFamilyIndex = selectedQueueFamily;
			queueInfo.queueCount = 1;
			queueInfo.pQueuePriorities = &queuePriority;

			VkPhysicalDeviceFeatures features{};
			const char* deviceExtensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
			VkDeviceCreateInfo deviceInfo{};
			deviceInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
			deviceInfo.queueCreateInfoCount = 1;
			deviceInfo.pQueueCreateInfos = &queueInfo;
			deviceInfo.enabledExtensionCount = 1;
			deviceInfo.ppEnabledExtensionNames = deviceExtensions;
			deviceInfo.pEnabledFeatures = &features;
			result = vkCreateDevice(selectedDevice, &deviceInfo, nullptr, &m_Device);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateDevice failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			m_PhysicalDevice = selectedDevice;
			m_GraphicsQueueFamily = selectedQueueFamily;
			m_PresentQueueFamily = selectedQueueFamily;
			vkGetDeviceQueue(m_Device, m_GraphicsQueueFamily, 0, &m_GraphicsQueue);
			vkGetDeviceQueue(m_Device, m_PresentQueueFamily, 0, &m_PresentQueue);
			std::memcpy(m_DeviceName, selectedProperties.deviceName, sizeof(m_DeviceName));
			m_DeviceName[sizeof(m_DeviceName) - 1] = '\0';
			m_DeviceApiVersion = selectedProperties.apiVersion;
			m_DriverVersion = selectedProperties.driverVersion;
			m_VendorId = selectedProperties.vendorID;
			m_DeviceId = selectedProperties.deviceID;
			m_DeviceType = selectedProperties.deviceType;
			m_TimestampPeriodNanoseconds = selectedProperties.limits.timestampPeriod;
			if (m_TimestampValidBits == 0 || m_TimestampPeriodNanoseconds <= 0.0)
			{
				KLS_INFO("Vulkan graphics queue does not support usable timestamp queries; GPU frame timing disabled");
			}
			else
			{
				KLS_INFO("Vulkan GPU timestamp timing enabled ({} valid bits, {:.3f} ns per tick)", m_TimestampValidBits, m_TimestampPeriodNanoseconds);
			}

			VkCommandPoolCreateInfo commandPoolInfo{};
			commandPoolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
			commandPoolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
			commandPoolInfo.queueFamilyIndex = m_GraphicsQueueFamily;
			result = vkCreateCommandPool(m_Device, &commandPoolInfo, nullptr, &m_CommandPool);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateCommandPool failed with VkResult {}", static_cast<int>(result));
				vkDestroyDevice(m_Device, nullptr);
				m_Device = VK_NULL_HANDLE;
				m_GraphicsQueue = VK_NULL_HANDLE;
				m_PresentQueue = VK_NULL_HANDLE;
				m_PhysicalDevice = VK_NULL_HANDLE;
				return false;
			}

			KLS_INFO("Vulkan device selected for rendering: '{}', type={}, vendor=0x{:04X}, deviceId=0x{:04X}, API={}.{}.{}, driverVersion=0x{:08X}",
				m_DeviceName, static_cast<int>(m_DeviceType), m_VendorId, m_DeviceId,
				VK_VERSION_MAJOR(m_DeviceApiVersion), VK_VERSION_MINOR(m_DeviceApiVersion), VK_VERSION_PATCH(m_DeviceApiVersion),
				m_DriverVersion);
			return true;
		}

		bool KLS_Driver_Vulkan::ensurePresentationResources(KLS_Window& window, SwapchainResources*& resources)
		{
			if (window.getHandle() == nullptr || !window.isOpen())
			{
				KLS_ERROR("Cannot create a Vulkan surface for a closed or invalid window");
				return false;
			}

			int width = 0;
			int height = 0;
			if (!window.getClientSize(width, height))
			{
				KLS_ERROR("Unable to query client size for window ID {}", window.getId());
				return false;
			}
			if (width <= 0 || height <= 0)
			{
				resources = nullptr;
				return true;
			}

			auto found = m_Swapchains.find(window.getId());
			if (found == m_Swapchains.end())
			{
				SwapchainResources newResources{};
				VkWin32SurfaceCreateInfoKHR surfaceInfo{};
				surfaceInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
				surfaceInfo.hinstance = GetModuleHandleW(nullptr);
				surfaceInfo.hwnd = static_cast<HWND>(window.getHandle());
				VkResult result = vkCreateWin32SurfaceKHR(m_Instance, &surfaceInfo, nullptr, &newResources.m_Surface);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkCreateWin32SurfaceKHR failed for window ID {} with VkResult {}", window.getId(), static_cast<int>(result));
					return false;
				}

				if (m_Device == VK_NULL_HANDLE && !createDeviceForSurface(newResources.m_Surface))
				{
					vkDestroySurfaceKHR(m_Instance, newResources.m_Surface, nullptr);
					return false;
				}
				if (m_Device != VK_NULL_HANDLE)
				{
					VkBool32 supportsPresent = VK_FALSE;
					result = vkGetPhysicalDeviceSurfaceSupportKHR(m_PhysicalDevice, m_PresentQueueFamily, newResources.m_Surface, &supportsPresent);
					if (result != VK_SUCCESS || supportsPresent == VK_FALSE)
					{
						KLS_ERROR("Vulkan device cannot present to window ID {} (VkResult {})", window.getId(), static_cast<int>(result));
						vkDestroySurfaceKHR(m_Instance, newResources.m_Surface, nullptr);
						return false;
					}
				}
				found = m_Swapchains.emplace(window.getId(), std::move(newResources)).first;
			}

			resources = &found->second;
			if (resources->m_Swapchain == VK_NULL_HANDLE || resources->m_RequestedWidth != static_cast<std::uint32_t>(width) ||
				resources->m_RequestedHeight != static_cast<std::uint32_t>(height))
			{
				if (!createSwapchain(*resources, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height)))
				{
					return false;
				}
			}
			return true;
		}

		bool KLS_Driver_Vulkan::createImage2D(VkFormat format, VkExtent2D extent, VkImageUsageFlags usage, VkImageAspectFlags aspect,
			VkImage& image, VkDeviceMemory& memory, VkImageView& view)
		{
			image = VK_NULL_HANDLE; memory = VK_NULL_HANDLE; view = VK_NULL_HANDLE;
			auto fail = [&](const char* what, VkResult result)
			{
				KLS_ERROR("{} failed with VkResult {}", what, static_cast<int>(result));
				if (view != VK_NULL_HANDLE) { vkDestroyImageView(m_Device, view, nullptr); view = VK_NULL_HANDLE; }
				if (image != VK_NULL_HANDLE) { vkDestroyImage(m_Device, image, nullptr); image = VK_NULL_HANDLE; }
				if (memory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, memory, nullptr); memory = VK_NULL_HANDLE; }
				return false;
			};
			VkImageCreateInfo imageInfo{};
			imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			imageInfo.imageType = VK_IMAGE_TYPE_2D;
			imageInfo.format = format;
			imageInfo.extent = { extent.width, extent.height, 1 };
			imageInfo.mipLevels = 1;
			imageInfo.arrayLayers = 1;
			imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
			imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
			imageInfo.usage = usage;
			imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			VkResult result = vkCreateImage(m_Device, &imageInfo, nullptr, &image);
			if (result != VK_SUCCESS) { return fail("vkCreateImage (render target)", result); }
			VkMemoryRequirements requirements{};
			vkGetImageMemoryRequirements(m_Device, image, &requirements);
			std::uint32_t memoryType = 0;
			VkMemoryPropertyFlags memoryFlags = 0;
			if (!findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, memoryType, memoryFlags))
			{
				return fail("finding device-local memory for render target", VK_ERROR_OUT_OF_DEVICE_MEMORY);
			}
			VkMemoryAllocateInfo allocate{};
			allocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocate.allocationSize = requirements.size;
			allocate.memoryTypeIndex = memoryType;
			result = vkAllocateMemory(m_Device, &allocate, nullptr, &memory);
			if (result != VK_SUCCESS) { return fail("vkAllocateMemory (render target)", result); }
			result = vkBindImageMemory(m_Device, image, memory, 0);
			if (result != VK_SUCCESS) { return fail("vkBindImageMemory (render target)", result); }
			VkImageViewCreateInfo viewInfo{};
			viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			viewInfo.image = image;
			viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
			viewInfo.format = format;
			viewInfo.subresourceRange.aspectMask = aspect;
			viewInfo.subresourceRange.levelCount = 1;
			viewInfo.subresourceRange.layerCount = 1;
			result = vkCreateImageView(m_Device, &viewInfo, nullptr, &view);
			if (result != VK_SUCCESS) { return fail("vkCreateImageView (render target)", result); }
			return true;
		}

		VkRenderPass KLS_Driver_Vulkan::getBackbufferRenderPass(SwapchainResources& resources, int loadMode, bool storeDepth)
		{
			const std::size_t index = static_cast<std::size_t>(loadMode) * 2u + (storeDepth ? 1u : 0u);
			if (index >= resources.m_BackbufferPasses.size()) { return VK_NULL_HANDLE; }
			if (resources.m_BackbufferPasses[index] != VK_NULL_HANDLE) { return resources.m_BackbufferPasses[index]; }
			const bool resume = loadMode == 2;
			VkAttachmentDescription attachments[2]{};
			attachments[0].format = resources.m_ColorFormat;
			attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
			attachments[0].loadOp = loadMode == 1 ? VK_ATTACHMENT_LOAD_OP_CLEAR : resume ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[0].initialLayout = resume ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
			attachments[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			attachments[1].format = resources.m_DepthFormat;
			attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
			attachments[1].loadOp = resume ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR;
			attachments[1].storeOp = storeDepth ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[1].initialLayout = resume ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
			attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			VkAttachmentReference colorReference{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
			VkAttachmentReference depthReference{ 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 1;
			subpass.pColorAttachments = &colorReference;
			subpass.pDepthStencilAttachment = &depthReference;
			VkSubpassDependency dependency{};
			dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
			dependency.dstSubpass = 0;
			dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			dependency.dstStageMask = dependency.srcStageMask;
			// Identical in every variant: render-pass compatibility includes dependency access masks.
			dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
				VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			VkRenderPassCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			info.attachmentCount = 2;
			info.pAttachments = attachments;
			info.subpassCount = 1;
			info.pSubpasses = &subpass;
			info.dependencyCount = 1;
			info.pDependencies = &dependency;
			const VkResult result = vkCreateRenderPass(m_Device, &info, nullptr, &resources.m_BackbufferPasses[index]);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateRenderPass (backbuffer variant {}) failed with VkResult {}", index, static_cast<int>(result));
				resources.m_BackbufferPasses[index] = VK_NULL_HANDLE;
			}
			return resources.m_BackbufferPasses[index];
		}

		bool KLS_Driver_Vulkan::ensureOffscreenRenderPass(SwapchainResources& resources)
		{
			if (std::all_of(resources.m_OffscreenPasses.begin(), resources.m_OffscreenPasses.end(), [](VkRenderPass pass) { return pass != VK_NULL_HANDLE; })) { return true; }
			VkAttachmentDescription attachments[2]{};
			attachments[0].format = resources.m_ColorFormat;
			attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
			attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
			attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
			attachments[1].format = resources.m_DepthFormat;
			attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
			attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
			attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
			attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
			attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
			VkAttachmentReference colorReference{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
			VkAttachmentReference depthReference{ 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
			VkSubpassDescription subpass{};
			subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
			subpass.colorAttachmentCount = 1;
			subpass.pColorAttachments = &colorReference;
			subpass.pDepthStencilAttachment = &depthReference;
			// Keep the dependency identical to the backbuffer pass so the mesh and quad pipelines remain compatible.
			VkSubpassDependency dependency{};
			dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
			dependency.dstSubpass = 0;
			dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
			dependency.dstStageMask = dependency.srcStageMask;
			dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
				VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			VkRenderPassCreateInfo info{};
			info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
			info.attachmentCount = 2;
			info.pAttachments = attachments;
			info.subpassCount = 1;
			info.pSubpasses = &subpass;
			info.dependencyCount = 1;
			info.pDependencies = &dependency;

			for (std::size_t variant = 0; variant < resources.m_OffscreenPasses.size(); ++variant)
			{
				std::size_t value = variant;
				const bool reuseLayout = (value % 2u) != 0; value /= 2u;
				const bool storeDepth = (value % 2u) != 0; value /= 2u;
				const bool storeColor = (value % 2u) != 0; value /= 2u;
				const bool finalShaderRead = (value % 2u) != 0; value /= 2u;
				const std::size_t depthLoad = value % 3u; value /= 3u;
				const std::size_t colorLoad = value % 3u;
				const VkAttachmentLoadOp loadOps[] = { VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_LOAD_OP_LOAD };
				attachments[0].loadOp = loadOps[colorLoad];
				attachments[1].loadOp = loadOps[depthLoad];
				attachments[0].storeOp = storeColor ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
				attachments[0].initialLayout = (reuseLayout || colorLoad == 2u)
					? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
				attachments[0].finalLayout = finalShaderRead ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
				attachments[1].storeOp = storeDepth ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
				attachments[1].initialLayout = depthLoad == 2u ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
				const VkResult result = vkCreateRenderPass(m_Device, &info, nullptr, &resources.m_OffscreenPasses[variant]);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkCreateRenderPass (offscreen variant {}) failed with VkResult {}", variant, static_cast<int>(result));
					for (VkRenderPass& pass : resources.m_OffscreenPasses)
					{
						if (pass != VK_NULL_HANDLE) { vkDestroyRenderPass(m_Device, pass, nullptr); pass = VK_NULL_HANDLE; }
					}
					return false;
				}
			}
			return true;
		}

		void KLS_Driver_Vulkan::destroyOffscreenTargets(SwapchainResources& resources)
		{
			for (auto& entry : resources.m_OffscreenTargets)
			{
				SwapchainResources::OffscreenTarget& target = entry.second;
				if (target.m_DescriptorSet != VK_NULL_HANDLE && m_QuadDescriptorPool != VK_NULL_HANDLE)
				{
					vkFreeDescriptorSets(m_Device, m_QuadDescriptorPool, 1, &target.m_DescriptorSet);
				}
				if (target.m_Framebuffer != VK_NULL_HANDLE) { vkDestroyFramebuffer(m_Device, target.m_Framebuffer, nullptr); }
				if (target.m_View != VK_NULL_HANDLE) { vkDestroyImageView(m_Device, target.m_View, nullptr); }
				if (target.m_DepthView != VK_NULL_HANDLE) { vkDestroyImageView(m_Device, target.m_DepthView, nullptr); }
				if (target.m_Image != VK_NULL_HANDLE) { vkDestroyImage(m_Device, target.m_Image, nullptr); }
				if (target.m_DepthImage != VK_NULL_HANDLE) { vkDestroyImage(m_Device, target.m_DepthImage, nullptr); }
				if (target.m_Memory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, target.m_Memory, nullptr); }
				if (target.m_DepthMemory != VK_NULL_HANDLE) { vkFreeMemory(m_Device, target.m_DepthMemory, nullptr); }
			}
			resources.m_OffscreenTargets.clear();
		}

		bool KLS_Driver_Vulkan::ensureOffscreenTarget(SwapchainResources& resources, const KLS_FrameGraph::Resource& color,
			const KLS_FrameGraph::Resource* depth, SwapchainResources::OffscreenTarget*& target)
		{
			target = nullptr;
			const auto& colorDescription = color.m_Description;
			const auto supportedColorUsage = KLS_FrameGraph::ResourceUsage::COLOR_ATTACHMENT | KLS_FrameGraph::ResourceUsage::SAMPLED;
			if (color.m_Type != KLS_FrameGraph::ResourceType::TRANSIENT_COLOR ||
				colorDescription.m_Extent != KLS_FrameGraph::ResourceExtent::BACKBUFFER ||
				colorDescription.m_Format != KLS_FrameGraph::ResourceFormat::BACKBUFFER_COLOR || colorDescription.m_SampleCount != 1 ||
				colorDescription.m_Lifetime != KLS_FrameGraph::ResourceLifetime::TRANSIENT ||
				colorDescription.m_Usage != supportedColorUsage || depth == nullptr ||
				depth->m_Type != KLS_FrameGraph::ResourceType::TRANSIENT_DEPTH ||
				depth->m_Description.m_Format != KLS_FrameGraph::ResourceFormat::MATCHING_COLOR_DEPTH ||
				depth->m_Description.m_SampleCount != colorDescription.m_SampleCount ||
				depth->m_Description.m_Extent != colorDescription.m_Extent ||
				depth->m_Description.m_Usage != KLS_FrameGraph::ResourceUsage::DEPTH_ATTACHMENT ||
				depth->m_Description.m_Lifetime != KLS_FrameGraph::ResourceLifetime::TRANSIENT)
			{
				KLS_ERROR("Vulkan offscreen target '{}' has an unsupported or incomplete resource description", color.m_Name);
				return false;
			}
			target = nullptr;
			const auto existing = resources.m_OffscreenTargets.find(color.m_Name);
			if (existing != resources.m_OffscreenTargets.end()) { target = &existing->second; return true; }
			if (!ensureOffscreenRenderPass(resources) || (m_QuadSampler == VK_NULL_HANDLE && !ensureQuadResources())) { return false; }
			SwapchainResources::OffscreenTarget created;
			const VkImageUsageFlags colorUsage =
				(KLS_FrameGraph::hasUsage(colorDescription.m_Usage, KLS_FrameGraph::ResourceUsage::COLOR_ATTACHMENT) ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0) |
				(KLS_FrameGraph::hasUsage(colorDescription.m_Usage, KLS_FrameGraph::ResourceUsage::SAMPLED) ? VK_IMAGE_USAGE_SAMPLED_BIT : 0);
			const VkImageUsageFlags depthUsage = KLS_FrameGraph::hasUsage(depth->m_Description.m_Usage, KLS_FrameGraph::ResourceUsage::DEPTH_ATTACHMENT)
				? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : 0;
			bool ok = createImage2D(resources.m_ColorFormat, resources.m_Extent, colorUsage, VK_IMAGE_ASPECT_COLOR_BIT,
				created.m_Image, created.m_Memory, created.m_View);
			if (ok)
			{
				ok = createImage2D(resources.m_DepthFormat, resources.m_Extent, depthUsage,
					VK_IMAGE_ASPECT_DEPTH_BIT, created.m_DepthImage, created.m_DepthMemory, created.m_DepthView);
			}
			if (ok)
			{
				const VkImageView attachments[] = { created.m_View, created.m_DepthView };
				VkFramebufferCreateInfo framebufferInfo{};
				framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
				framebufferInfo.renderPass = resources.m_OffscreenPasses[0];
				framebufferInfo.attachmentCount = 2;
				framebufferInfo.pAttachments = attachments;
				framebufferInfo.width = resources.m_Extent.width;
				framebufferInfo.height = resources.m_Extent.height;
				framebufferInfo.layers = 1;
				const VkResult result = vkCreateFramebuffer(m_Device, &framebufferInfo, nullptr, &created.m_Framebuffer);
				if (result != VK_SUCCESS) { KLS_ERROR("vkCreateFramebuffer (offscreen) failed with VkResult {}", static_cast<int>(result)); ok = false; }
			}
			if (ok)
			{
				VkDescriptorSetAllocateInfo allocateInfo{};
				allocateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
				allocateInfo.descriptorPool = m_QuadDescriptorPool;
				allocateInfo.descriptorSetCount = 1;
				allocateInfo.pSetLayouts = &m_QuadDescriptorSetLayout;
				const VkResult result = vkAllocateDescriptorSets(m_Device, &allocateInfo, &created.m_DescriptorSet);
				if (result != VK_SUCCESS) { KLS_ERROR("vkAllocateDescriptorSets (offscreen) failed with VkResult {}", static_cast<int>(result)); created.m_DescriptorSet = VK_NULL_HANDLE; ok = false; }
			}
			if (ok)
			{
				VkDescriptorImageInfo imageInfo{ m_QuadSampler, created.m_View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
				VkWriteDescriptorSet write{};
				write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				write.dstSet = created.m_DescriptorSet;
				write.dstBinding = 0;
				write.descriptorCount = 1;
				write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
				write.pImageInfo = &imageInfo;
				vkUpdateDescriptorSets(m_Device, 1, &write, 0, nullptr);
			}
			SwapchainResources::OffscreenTarget& stored = resources.m_OffscreenTargets[color.m_Name];
			stored = created;
			if (!ok)
			{
				destroyOffscreenTargets(resources);
				return false;
			}
			target = &stored;
			return true;
		}

		void KLS_Driver_Vulkan::destroySwapchain(SwapchainResources& resources)
		{
			if (m_Device == VK_NULL_HANDLE)
			{
				return;
			}
			if (!resources.m_CommandBuffers.empty() && m_CommandPool != VK_NULL_HANDLE)
			{
				vkFreeCommandBuffers(m_Device, m_CommandPool, static_cast<std::uint32_t>(resources.m_CommandBuffers.size()), resources.m_CommandBuffers.data());
				resources.m_CommandBuffers.clear();
			}
			for (VkFramebuffer framebuffer : resources.m_Framebuffers) { vkDestroyFramebuffer(m_Device, framebuffer, nullptr); }
			resources.m_Framebuffers.clear();
			destroyOffscreenTargets(resources);
			for (VkImageView view : resources.m_DepthImageViews) { vkDestroyImageView(m_Device, view, nullptr); }
            resources.m_DepthImageViews.clear();
            for (VkImage image : resources.m_DepthImages) { vkDestroyImage(m_Device, image, nullptr); }
            resources.m_DepthImages.clear();
            for (VkDeviceMemory memory : resources.m_DepthMemories) { vkFreeMemory(m_Device, memory, nullptr); }
            resources.m_DepthMemories.clear();
            for (VkImageView view : resources.m_ImageViews) { vkDestroyImageView(m_Device, view, nullptr); }
            resources.m_ImageViews.clear();
            if (resources.m_MeshPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(m_Device, resources.m_MeshPipeline, nullptr); resources.m_MeshPipeline = VK_NULL_HANDLE; }
            if (resources.m_MeshPipelineLayout != VK_NULL_HANDLE) { vkDestroyPipelineLayout(m_Device, resources.m_MeshPipelineLayout, nullptr); resources.m_MeshPipelineLayout = VK_NULL_HANDLE; }
            if (resources.m_QuadPipeline != VK_NULL_HANDLE) { vkDestroyPipeline(m_Device, resources.m_QuadPipeline, nullptr); resources.m_QuadPipeline = VK_NULL_HANDLE; }
			if (resources.m_RenderPass != VK_NULL_HANDLE) { vkDestroyRenderPass(m_Device, resources.m_RenderPass, nullptr); resources.m_RenderPass = VK_NULL_HANDLE; }
			for (VkRenderPass& variant : resources.m_BackbufferPasses)
			{
				if (variant != VK_NULL_HANDLE) { vkDestroyRenderPass(m_Device, variant, nullptr); variant = VK_NULL_HANDLE; }
			}
			for (VkRenderPass& pass : resources.m_OffscreenPasses)
			{
				if (pass != VK_NULL_HANDLE) { vkDestroyRenderPass(m_Device, pass, nullptr); pass = VK_NULL_HANDLE; }
			}
			resources.m_Images.clear();
			destroyInstanceChunks(resources);
			for (auto& frame : resources.m_FrameResources)
			{
				if (frame.m_InFlightFence != VK_NULL_HANDLE) { vkDestroyFence(m_Device, frame.m_InFlightFence, nullptr); }
				if (frame.m_GpuTimestampQueryPool != VK_NULL_HANDLE) { vkDestroyQueryPool(m_Device, frame.m_GpuTimestampQueryPool, nullptr); }
				if (frame.m_ImageAvailable != VK_NULL_HANDLE) { vkDestroySemaphore(m_Device, frame.m_ImageAvailable, nullptr); }
			}
			resources.m_FrameResources.clear();
			resources.m_ImagesInFlight.clear();
			resources.m_CurrentFrameIndex = 0;
			for (VkSemaphore semaphore : resources.m_RenderFinished) { vkDestroySemaphore(m_Device, semaphore, nullptr); }
			resources.m_RenderFinished.clear();
			if (resources.m_Swapchain != VK_NULL_HANDLE) { vkDestroySwapchainKHR(m_Device, resources.m_Swapchain, nullptr); resources.m_Swapchain = VK_NULL_HANDLE; }
			resources.m_Extent = {};
		}

		bool KLS_Driver_Vulkan::createSwapchain(SwapchainResources& resources, std::uint32_t width, std::uint32_t height)
		{
			if (m_Device == VK_NULL_HANDLE || width == 0 || height == 0)
			{
				return false;
			}
			vkDeviceWaitIdle(m_Device);
			destroySwapchain(resources);

			VkSurfaceCapabilitiesKHR capabilities{};
			VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, resources.m_Surface, &capabilities);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			std::uint32_t formatCount = 0;
			result = vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, resources.m_Surface, &formatCount, nullptr);
			if (result != VK_SUCCESS || formatCount == 0)
			{
				KLS_ERROR("Vulkan surface has no formats (VkResult {})", static_cast<int>(result));
				return false;
			}
			std::vector<VkSurfaceFormatKHR> formats(formatCount);
			result = vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, resources.m_Surface, &formatCount, formats.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkGetPhysicalDeviceSurfaceFormatsKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			VkSurfaceFormatKHR surfaceFormat = formats.front();
			for (const VkSurfaceFormatKHR& format : formats)
			{
				if (format.format == VK_FORMAT_B8G8R8A8_SRGB && format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
				{
					surfaceFormat = format;
					break;
				}
			}

			VkExtent2D extent{};
			if (capabilities.currentExtent.width != UINT32_MAX)
			{
				extent = capabilities.currentExtent;
			}
			else
			{
				extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
				extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
			}
			if (extent.width == 0 || extent.height == 0)
			{
				return true;
			}
			if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)
			{
				KLS_ERROR("Vulkan surface does not support color-attachment swapchain images");
				return false;
			}

			std::uint32_t imageCount = capabilities.minImageCount + 1;
			if (capabilities.maxImageCount != 0 && imageCount > capabilities.maxImageCount)
			{
				imageCount = capabilities.maxImageCount;
			}
			VkCompositeAlphaFlagBitsKHR compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
			if ((capabilities.supportedCompositeAlpha & compositeAlpha) == 0)
			{
				constexpr VkCompositeAlphaFlagBitsKHR options[] = {
					VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
					VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
					VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
				};
				for (VkCompositeAlphaFlagBitsKHR option : options)
				{
					if ((capabilities.supportedCompositeAlpha & option) != 0) { compositeAlpha = option; break; }
				}
			}

			std::uint32_t presentModeCount = 0;
			result = vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, resources.m_Surface, &presentModeCount, nullptr);
			if (result != VK_SUCCESS || presentModeCount == 0)
			{
				KLS_ERROR("vkGetPhysicalDeviceSurfacePresentModesKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			std::vector<VkPresentModeKHR> presentModes(presentModeCount);
			result = vkGetPhysicalDeviceSurfacePresentModesKHR(m_PhysicalDevice, resources.m_Surface, &presentModeCount, presentModes.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkGetPhysicalDeviceSurfacePresentModesKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			VkPresentModeKHR selectedPresentMode = VK_PRESENT_MODE_FIFO_KHR;
			VkPresentModeKHR requestedPresentMode = VK_PRESENT_MODE_FIFO_KHR;
			switch (m_RequestedPresentMode)
			{
			case KLS_PRESENT_MODE::KLS_MAILBOX: requestedPresentMode = VK_PRESENT_MODE_MAILBOX_KHR; break;
			case KLS_PRESENT_MODE::KLS_IMMEDIATE: requestedPresentMode = VK_PRESENT_MODE_IMMEDIATE_KHR; break;
			default: break;
			}
			if (std::find(presentModes.begin(), presentModes.end(), requestedPresentMode) != presentModes.end())
			{
				selectedPresentMode = requestedPresentMode;
			}
			else if (m_RequestedPresentMode != KLS_PRESENT_MODE::KLS_FIFO)
			{
				KLS_WARN("Requested Vulkan present mode {} is unsupported; falling back to FIFO", KLS_ENUM_TO_STRING(m_RequestedPresentMode));
			}
			const char* selectedModeName = selectedPresentMode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "IMMEDIATE" :
				selectedPresentMode == VK_PRESENT_MODE_MAILBOX_KHR ? "MAILBOX" : "FIFO";
			KLS_INFO("Vulkan swapchain selected present mode: {}", selectedModeName);

			VkSwapchainCreateInfoKHR swapchainInfo{};
			swapchainInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
			swapchainInfo.surface = resources.m_Surface;
			swapchainInfo.minImageCount = imageCount;
			swapchainInfo.imageFormat = surfaceFormat.format;
			swapchainInfo.imageColorSpace = surfaceFormat.colorSpace;
			swapchainInfo.imageExtent = extent;
			swapchainInfo.imageArrayLayers = 1;
			swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
			swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
			swapchainInfo.preTransform = capabilities.currentTransform;
			swapchainInfo.compositeAlpha = compositeAlpha;
			swapchainInfo.presentMode = selectedPresentMode;
			swapchainInfo.clipped = VK_TRUE;
			result = vkCreateSwapchainKHR(m_Device, &swapchainInfo, nullptr, &resources.m_Swapchain);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkCreateSwapchainKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}

			std::uint32_t imageTotal = 0;
			result = vkGetSwapchainImagesKHR(m_Device, resources.m_Swapchain, &imageTotal, nullptr);
			if (result != VK_SUCCESS || imageTotal == 0)
			{
				KLS_ERROR("vkGetSwapchainImagesKHR failed with VkResult {}", static_cast<int>(result));
				destroySwapchain(resources);
				return false;
			}
			std::vector<VkImage> images(imageTotal);
			result = vkGetSwapchainImagesKHR(m_Device, resources.m_Swapchain, &imageTotal, images.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkGetSwapchainImagesKHR failed with VkResult {}", static_cast<int>(result));
				destroySwapchain(resources);
				return false;
			}

			VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;
            VkFormatProperties depthProperties{};
            vkGetPhysicalDeviceFormatProperties(m_PhysicalDevice, depthFormat, &depthProperties);
            if ((depthProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0)
            {
                depthFormat = VK_FORMAT_D24_UNORM_S8_UINT;
                vkGetPhysicalDeviceFormatProperties(m_PhysicalDevice, depthFormat, &depthProperties);
                if ((depthProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0)
                {
                    KLS_ERROR("Vulkan device has no supported depth attachment format");
                    destroySwapchain(resources);
                    return false;
                }
            }
            resources.m_ColorFormat = surfaceFormat.format;
            resources.m_DepthFormat = depthFormat;
            VkAttachmentDescription attachments[2]{};
            attachments[0].format = surfaceFormat.format;
            attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
            attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            attachments[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachments[1].format = depthFormat;
            attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
            attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
            VkAttachmentReference colorReference{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
            VkAttachmentReference depthReference{ 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };
            VkSubpassDescription subpass{};
            subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpass.colorAttachmentCount = 1;
            subpass.pColorAttachments = &colorReference;
            subpass.pDepthStencilAttachment = &depthReference;
            VkSubpassDependency dependency{};
            dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
            dependency.dstSubpass = 0;
            dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dependency.dstStageMask = dependency.srcStageMask;
            dependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            VkRenderPassCreateInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            renderPassInfo.attachmentCount = 2;
            renderPassInfo.pAttachments = attachments;
            renderPassInfo.subpassCount = 1;
            renderPassInfo.pSubpasses = &subpass;
            renderPassInfo.dependencyCount = 1;
            renderPassInfo.pDependencies = &dependency;
            result = vkCreateRenderPass(m_Device, &renderPassInfo, nullptr, &resources.m_RenderPass);
            if (result != VK_SUCCESS)
            {
                KLS_ERROR("vkCreateRenderPass failed with VkResult {}", static_cast<int>(result));
                destroySwapchain(resources);
                return false;
            }
            resources.m_Images = images;
            if (!createQuadPipeline(resources) || !createMeshPipeline(resources, depthFormat))
            {
                destroySwapchain(resources);
                return false;
            }

			resources.m_ImageViews.reserve(images.size());
			resources.m_Framebuffers.reserve(images.size());
			for (VkImage image : images)
			{
				VkImageViewCreateInfo viewInfo{};
				viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
				viewInfo.image = image;
				viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
				viewInfo.format = surfaceFormat.format;
				viewInfo.components = { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY,
					VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY };
				viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				viewInfo.subresourceRange.baseMipLevel = 0;
				viewInfo.subresourceRange.levelCount = 1;
				viewInfo.subresourceRange.baseArrayLayer = 0;
				viewInfo.subresourceRange.layerCount = 1;
				VkImageView view = VK_NULL_HANDLE;
				result = vkCreateImageView(m_Device, &viewInfo, nullptr, &view);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkCreateImageView failed with VkResult {}", static_cast<int>(result));
					destroySwapchain(resources);
					return false;
				}
                resources.m_ImageViews.push_back(view);

                VkImageCreateInfo depthInfo{};
                depthInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
                depthInfo.imageType = VK_IMAGE_TYPE_2D;
                depthInfo.format = depthFormat;
                depthInfo.extent = { extent.width, extent.height, 1 };
                depthInfo.mipLevels = 1;
                depthInfo.arrayLayers = 1;
                depthInfo.samples = VK_SAMPLE_COUNT_1_BIT;
                depthInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
                depthInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
                depthInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
                depthInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                VkImage depthImage = VK_NULL_HANDLE;
                result = vkCreateImage(m_Device, &depthInfo, nullptr, &depthImage);
                if (result != VK_SUCCESS)
                {
                    KLS_ERROR("vkCreateImage for depth attachment failed with VkResult {}", static_cast<int>(result));
                    destroySwapchain(resources);
                    return false;
                }
                resources.m_DepthImages.push_back(depthImage);
                VkMemoryRequirements depthRequirements{};
                vkGetImageMemoryRequirements(m_Device, depthImage, &depthRequirements);
                std::uint32_t depthMemoryType = 0;
                VkMemoryPropertyFlags depthMemoryFlags = 0;
                if (!findMemoryType(depthRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, depthMemoryType, depthMemoryFlags))
                {
                    KLS_ERROR("No device-local memory type for depth attachment");
                    destroySwapchain(resources);
                    return false;
                }
                VkMemoryAllocateInfo depthAllocate{};
                depthAllocate.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
                depthAllocate.allocationSize = depthRequirements.size;
                depthAllocate.memoryTypeIndex = depthMemoryType;
                VkDeviceMemory depthMemory = VK_NULL_HANDLE;
                result = vkAllocateMemory(m_Device, &depthAllocate, nullptr, &depthMemory);
                if (result != VK_SUCCESS)
                {
                    KLS_ERROR("vkAllocateMemory for depth attachment failed with VkResult {}", static_cast<int>(result));
                    destroySwapchain(resources);
                    return false;
                }
                resources.m_DepthMemories.push_back(depthMemory);
                result = vkBindImageMemory(m_Device, depthImage, depthMemory, 0);
                if (result != VK_SUCCESS)
                {
                    KLS_ERROR("vkBindImageMemory for depth attachment failed with VkResult {}", static_cast<int>(result));
                    destroySwapchain(resources);
                    return false;
                }
                VkImageViewCreateInfo depthViewInfo{};
                depthViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
                depthViewInfo.image = depthImage;
                depthViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
                depthViewInfo.format = depthFormat;
                depthViewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
                depthViewInfo.subresourceRange.levelCount = 1;
                depthViewInfo.subresourceRange.layerCount = 1;
                VkImageView depthView = VK_NULL_HANDLE;
                result = vkCreateImageView(m_Device, &depthViewInfo, nullptr, &depthView);
                if (result != VK_SUCCESS)
                {
                    KLS_ERROR("vkCreateImageView for depth attachment failed with VkResult {}", static_cast<int>(result));
                    destroySwapchain(resources);
                    return false;
                }
                resources.m_DepthImageViews.push_back(depthView);

                VkImageView framebufferAttachments[] = { view, depthView };
                VkFramebufferCreateInfo framebufferInfo{};
				framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
				framebufferInfo.renderPass = resources.m_RenderPass;
				framebufferInfo.attachmentCount = 2;
				framebufferInfo.pAttachments = framebufferAttachments;
				framebufferInfo.width = extent.width;
				framebufferInfo.height = extent.height;
				framebufferInfo.layers = 1;
				VkFramebuffer framebuffer = VK_NULL_HANDLE;
				result = vkCreateFramebuffer(m_Device, &framebufferInfo, nullptr, &framebuffer);
				if (result != VK_SUCCESS)
				{
					KLS_ERROR("vkCreateFramebuffer failed with VkResult {}", static_cast<int>(result));
					destroySwapchain(resources);
					return false;
				}
				resources.m_Framebuffers.push_back(framebuffer);
			}

			VkCommandBufferAllocateInfo commandInfo{};
			commandInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			commandInfo.commandPool = m_CommandPool;
			commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			commandInfo.commandBufferCount = imageTotal;
			resources.m_CommandBuffers.resize(imageTotal);
			result = vkAllocateCommandBuffers(m_Device, &commandInfo, resources.m_CommandBuffers.data());
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkAllocateCommandBuffers for swapchain failed with VkResult {}", static_cast<int>(result));
				destroySwapchain(resources);
				return false;
			}

			VkSemaphoreCreateInfo semaphoreInfo{};
			semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
			for (std::uint32_t i = 0; i < imageTotal && result == VK_SUCCESS; ++i)
			{
				VkSemaphore renderFinished = VK_NULL_HANDLE;
				result = vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &renderFinished);
				if (result == VK_SUCCESS) { resources.m_RenderFinished.push_back(renderFinished); }
			}
			VkFenceCreateInfo fenceInfo{};
			fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
			fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
			const std::uint32_t frameCount = (std::min)(m_RequestedFramesInFlight, imageTotal);
			resources.m_FrameResources.resize(frameCount);
			resources.m_ImagesInFlight.assign(imageTotal, VK_NULL_HANDLE);
			for (auto& frame : resources.m_FrameResources)
			{
				if (result == VK_SUCCESS) { result = vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &frame.m_ImageAvailable); }
				if (result == VK_SUCCESS) { result = vkCreateFence(m_Device, &fenceInfo, nullptr, &frame.m_InFlightFence); }
			}
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("Failed to create Vulkan frame synchronization objects (VkResult {})", static_cast<int>(result));
				destroySwapchain(resources);
				return false;
			}
			if (m_TimestampValidBits != 0 && m_TimestampPeriodNanoseconds > 0.0)
			{
				VkQueryPoolCreateInfo queryPoolInfo{};
				queryPoolInfo.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
				queryPoolInfo.queryType = VK_QUERY_TYPE_TIMESTAMP;
				queryPoolInfo.queryCount = 2;
				for (auto& frame : resources.m_FrameResources)
				{
					result = vkCreateQueryPool(m_Device, &queryPoolInfo, nullptr, &frame.m_GpuTimestampQueryPool);
					if (result != VK_SUCCESS)
					{
						KLS_WARN("Could not create GPU timestamp query pool (VkResult {}); GPU frame timing disabled for this frame slot", static_cast<int>(result));
						frame.m_GpuTimestampQueryPool = VK_NULL_HANDLE;
						result = VK_SUCCESS;
					}
				}
			}

			resources.m_Extent = extent;
			resources.m_RequestedWidth = width;
			resources.m_RequestedHeight = height;
			KLS_INFO("Created Vulkan swapchain {}x{} with {} images and {} frame slots", extent.width, extent.height, imageTotal, frameCount);
			return true;
		}

		bool KLS_Driver_Vulkan::clearWindow(KLS_Window& window, const KLS_ClearColor& color)
		{
			return renderWindow(window, color, {});
		}

		bool KLS_Driver_Vulkan::renderWindow(KLS_Window& window, const KLS_ClearColor& color,
			std::span<const KLS_TexturedQuad> quads, const KLS_FrameGraph* graph, std::uint64_t frameIndex)
		{
			std::lock_guard<std::mutex> lock(m_Mutex);
			m_LastFrameStats = {};
			if (m_Instance == VK_NULL_HANDLE)
			{
				KLS_ERROR("Vulkan driver must be initialized before rendering");
				return false;
			}

			retirePendingUploads(false);
			collectRetiredBuffers(false);
			collectRetiredTextures(false);

			SwapchainResources* resources = nullptr;
			if (!ensurePresentationResources(window, resources))
			{
				return false;
			}
			if (resources == nullptr || resources->m_Swapchain == VK_NULL_HANDLE)
			{
				return true;
			}
			if (resources->m_FrameResources.empty() || resources->m_CurrentFrameIndex >= resources->m_FrameResources.size())
			{
				KLS_ERROR("Vulkan swapchain has no valid in-flight frame resources");
				return false;
			}
			auto& frame = resources->m_FrameResources[resources->m_CurrentFrameIndex];

			const auto fenceWaitStart = std::chrono::steady_clock::now();
			VkResult result = vkWaitForFences(m_Device, 1, &frame.m_InFlightFence, VK_TRUE, UINT64_MAX);
			m_LastFrameStats.m_FenceWaitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - fenceWaitStart).count();
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkWaitForFences failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			if (frame.m_GpuTimestampPending && frame.m_GpuTimestampQueryPool != VK_NULL_HANDLE)
			{
				std::uint64_t timestamps[2]{};
				const VkResult queryResult = vkGetQueryPoolResults(m_Device, frame.m_GpuTimestampQueryPool, 0, 2,
					sizeof(timestamps), timestamps, sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT);
				frame.m_GpuTimestampPending = false;
				if (queryResult == VK_SUCCESS)
				{
					const std::uint64_t mask = m_TimestampValidBits >= 64 ? UINT64_MAX : ((std::uint64_t{1} << m_TimestampValidBits) - 1);
					const std::uint64_t ticks = (timestamps[1] - timestamps[0]) & mask;
					m_LastFrameStats.m_GpuExecutionMs = static_cast<double>(ticks) * m_TimestampPeriodNanoseconds / 1000000.0;
					m_LastFrameStats.m_HasGpuTimestamp = true;
                    m_LastFrameStats.m_GpuFrameIndex = frame.m_GpuFrameIndex;
				}
				else { KLS_WARN("Could not read completed GPU timestamp queries (VkResult {})", static_cast<int>(queryResult)); }
			}
            collectRetiredPipelines(false);
			frame.m_InstanceChunkIndex = 0;
			frame.m_InstanceCursor = 0;
			std::uint32_t imageIndex = 0;
			const auto acquireStart = std::chrono::steady_clock::now();
			result = vkAcquireNextImageKHR(m_Device, resources->m_Swapchain, UINT64_MAX,
				frame.m_ImageAvailable, VK_NULL_HANDLE, &imageIndex);
			m_LastFrameStats.m_AcquireWaitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - acquireStart).count();
			if (result == VK_ERROR_OUT_OF_DATE_KHR)
			{
				int width = 0, height = 0;
				if (!window.getClientSize(width, height) || width <= 0 || height <= 0) { return true; }
				return createSwapchain(*resources, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
			}
			if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
			{
				KLS_ERROR("vkAcquireNextImageKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			const bool recreateAfterPresent = result == VK_SUBOPTIMAL_KHR;
			if (imageIndex >= resources->m_CommandBuffers.size() || imageIndex >= resources->m_ImagesInFlight.size())
			{
				KLS_ERROR("Vulkan acquired swapchain image index {} is out of range", imageIndex);
				return false;
			}
			VkFence imageFence = resources->m_ImagesInFlight[imageIndex];
			if (imageFence != VK_NULL_HANDLE && imageFence != frame.m_InFlightFence)
			{
				const auto imageFenceWaitStart = std::chrono::steady_clock::now();
				const VkResult imageFenceResult = vkWaitForFences(m_Device, 1, &imageFence, VK_TRUE, UINT64_MAX);
				m_LastFrameStats.m_FenceWaitMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - imageFenceWaitStart).count();
				if (imageFenceResult != VK_SUCCESS)
				{
					KLS_ERROR("vkWaitForFences for acquired swapchain image failed with VkResult {}", static_cast<int>(imageFenceResult));
					return false;
				}
			}
			resources->m_ImagesInFlight[imageIndex] = frame.m_InFlightFence;

			VkCommandBuffer commandBuffer = resources->m_CommandBuffers[imageIndex];
			result = vkResetCommandBuffer(commandBuffer, 0);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkResetCommandBuffer failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			VkCommandBufferBeginInfo beginInfo{};
			beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			result = vkBeginCommandBuffer(commandBuffer, &beginInfo);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkBeginCommandBuffer failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			if (frame.m_GpuTimestampQueryPool != VK_NULL_HANDLE)
			{
				vkCmdResetQueryPool(commandBuffer, frame.m_GpuTimestampQueryPool, 0, 2);
				vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, frame.m_GpuTimestampQueryPool, 0);
			}
			const auto recordStart = std::chrono::steady_clock::now();
            // Render passes begin at the first recorded operation so a leading clear becomes the load op.
            // The backbuffer may be split into several segments by offscreen passes; later segments load existing contents.
            bool renderPassActive = false;
            bool backbufferStarted = false;
            bool backbufferResumeFollows = false;
            bool pendingOffscreenTarget = false;
            bool pendingOffscreenReuse = false;
            bool pendingOffscreenFinalShaderRead = false;
            bool pendingOffscreenColorStore = true;
            bool pendingOffscreenDepthStore = false;
            KLS_FrameGraph::LoadOp pendingOffscreenColorLoad = KLS_FrameGraph::LoadOp::CLEAR;
            KLS_FrameGraph::LoadOp pendingOffscreenDepthLoad = KLS_FrameGraph::LoadOp::CLEAR;
            // Load behavior declared by the pass that is currently executing for its color attachment.
            KLS_FrameGraph::LoadOp passColorLoad = KLS_FrameGraph::LoadOp::CLEAR;
            SwapchainResources::OffscreenTarget* pendingOffscreen = nullptr;
            std::vector<SwapchainResources::OffscreenTarget*> graphOffscreenTargets(graph != nullptr ? graph->getResourceCount() : 0, nullptr);
            // Returns false if the pass could not begin; clearApplied reports whether the clear became the load op.
            auto beginRenderPass = [&](const KLS_ClearColor* clear, bool& clearApplied)
            {
                clearApplied = false;
                bool resumeClear = false;
                VkRenderPassBeginInfo renderPassBegin{};
                renderPassBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
                renderPassBegin.renderArea.extent = resources->m_Extent;
                VkClearValue clearValues[2]{};
                clearValues[0].color = { { 0.0f, 0.0f, 0.0f, 1.0f } };
                clearValues[1].depthStencil = { 1.0f, 0 };
                if (pendingOffscreenTarget)
                {
                    const auto loadIndex = [](KLS_FrameGraph::LoadOp load)
                    {
                        switch (load)
                        {
                        case KLS_FrameGraph::LoadOp::CLEAR: return std::size_t{ 0 };
                        case KLS_FrameGraph::LoadOp::DONT_CARE: return std::size_t{ 1 };
                        case KLS_FrameGraph::LoadOp::LOAD: return std::size_t{ 2 };
                        }
                        return std::size_t{ 0 };
                    };
                    const std::size_t variant = ((loadIndex(pendingOffscreenColorLoad) * 3u + loadIndex(pendingOffscreenDepthLoad)) * 2u +
                        (pendingOffscreenFinalShaderRead ? 1u : 0u)) * 8u +
                        (pendingOffscreenColorStore ? 4u : 0u) + (pendingOffscreenDepthStore ? 2u : 0u) + (pendingOffscreenReuse ? 1u : 0u);
                    const VkRenderPass offscreenPass = resources->m_OffscreenPasses[variant];
                    if (pendingOffscreen == nullptr || offscreenPass == VK_NULL_HANDLE) { return false; }
                    renderPassBegin.renderPass = offscreenPass;
                    renderPassBegin.framebuffer = pendingOffscreen->m_Framebuffer;
                    if (clear != nullptr) { clearValues[0].color = { { clear->m_R, clear->m_G, clear->m_B, clear->m_A } }; }
                    clearApplied = clear != nullptr;
                }
                else
                {
                    const bool resumeSegment = backbufferStarted;
                    const bool declaredClear = passColorLoad == KLS_FrameGraph::LoadOp::CLEAR;
                    const int loadMode = resumeSegment ? 2 : (declaredClear ? 1 : 0);
                    renderPassBegin.renderPass = getBackbufferRenderPass(*resources, loadMode, backbufferResumeFollows);
                    if (renderPassBegin.renderPass == VK_NULL_HANDLE) { return false; }
                    renderPassBegin.framebuffer = resources->m_Framebuffers[imageIndex];
                    if (loadMode == 1)
                    {
                        if (clear != nullptr)
                        {
                            clearValues[0].color = { { clear->m_R, clear->m_G, clear->m_B, clear->m_A } };
                            clearApplied = true;
                        }
                    }
                    backbufferStarted = true;
                    resumeClear = resumeSegment && declaredClear;
                }
                renderPassBegin.clearValueCount = 2;
                renderPassBegin.pClearValues = clearValues;
                vkCmdBeginRenderPass(commandBuffer, &renderPassBegin, VK_SUBPASS_CONTENTS_INLINE);
                ++m_LastFrameStats.m_RenderPasses;
                renderPassActive = true;
                const VkViewport fullViewport{ 0.0f, 0.0f, static_cast<float>(resources->m_Extent.width), static_cast<float>(resources->m_Extent.height), 0.0f, 1.0f };
                const VkRect2D fullScissor{ { 0, 0 }, resources->m_Extent };
                vkCmdSetViewport(commandBuffer, 0, 1, &fullViewport);
                vkCmdSetScissor(commandBuffer, 0, 1, &fullScissor);
                pendingOffscreenReuse = false;
                if (resumeClear)
                {
                    // A later segment loads the previous contents, so a declared clear is recorded explicitly.
                    VkClearAttachment attachment{};
                    attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                    attachment.colorAttachment = 0;
                    attachment.clearValue = clearValues[0];
                    VkClearRect rect{};
                    rect.rect.extent = resources->m_Extent;
                    rect.layerCount = 1;
                    vkCmdClearAttachments(commandBuffer, 1, &attachment, 1, &rect);
                    clearApplied = true;
                }
                return true;
            };
            auto endRenderPass = [&]()
            {
                if (!renderPassActive) { return; }
                vkCmdEndRenderPass(commandBuffer);
                renderPassActive = false;
            };
            auto recordQuad = [this, commandBuffer, resources](VkDescriptorSet descriptorSet, float quadX, float quadY, float quadWidth, float quadHeight)
            {
                const float extentWidth = static_cast<float>(resources->m_Extent.width);
                const float extentHeight = static_cast<float>(resources->m_Extent.height);
                const float scale[2] = { 1.0f, 1.0f };
                const float x = std::clamp(quadX, 0.0f, 1.0f) * extentWidth;
                const float y = std::clamp(quadY, 0.0f, 1.0f) * extentHeight;
                const float width = std::clamp(quadWidth * extentWidth, 0.0f, extentWidth - x);
                const float height = std::clamp(quadHeight * extentHeight, 0.0f, extentHeight - y);
                if (width < 1.0f || height < 1.0f) { return; }
                VkViewport viewport{ x, y, width, height, 0.0f, 1.0f };
                VkRect2D scissor{ { static_cast<int32_t>(x), static_cast<int32_t>(y) },
                    { static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height) } };
                vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
                vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_QuadPipelineLayout,
                    0, 1, &descriptorSet, 0, nullptr);
                vkCmdPushConstants(commandBuffer, m_QuadPipelineLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(scale), scale);
                vkCmdDraw(commandBuffer, 4, 1, 0, 0);
                ++m_LastFrameStats.m_DrawCalls;
                ++m_LastFrameStats.m_ResourceSetBinds;
                m_LastFrameStats.m_Triangles += 2;
            };
            auto drawTexturedQuads = [this, commandBuffer, resources, &renderPassActive, &beginRenderPass, &recordQuad](std::span<const KLS_TexturedQuad> drawQuads)
            {
                if (resources->m_QuadPipeline == VK_NULL_HANDLE) { return true; }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for quads"); return false; }
                }
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, resources->m_QuadPipeline);
                ++m_LastFrameStats.m_PipelineBinds;
                for (const KLS_TexturedQuad& quad : drawQuads)
                {
                    auto* texture = const_cast<KLS_Texture_Vulkan_GPU*>(dynamic_cast<const KLS_Texture_Vulkan_GPU*>(quad.m_Texture));
                    if (texture == nullptr || texture->m_Image == VK_NULL_HANDLE ||
                        texture->m_Layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL || !ensureTextureDescriptor(*texture))
                    {
                        continue;
                    }
                    recordQuad(texture->m_DescriptorSet, quad.m_X, quad.m_Y, quad.m_Width, quad.m_Height);
                }
                return true;
            };
            auto drawTargetQuad = [this, commandBuffer, resources, graph, &renderPassActive, &beginRenderPass, &recordQuad](
                std::uint32_t resourceIndex, float quadX, float quadY, float quadWidth, float quadHeight)
            {
                const KLS_FrameGraph::Resource* resource = graph != nullptr ? graph->getResource(KLS_FrameGraph::ResourceHandle{ resourceIndex }) : nullptr;
                if (resource == nullptr || resource->m_Type != KLS_FrameGraph::ResourceType::TRANSIENT_COLOR) { return false; }
                const auto target = resources->m_OffscreenTargets.find(resource->m_Name);
                if (target == resources->m_OffscreenTargets.end() || target->second.m_DescriptorSet == VK_NULL_HANDLE)
                {
                    KLS_ERROR("Render target '{}' was sampled before any pass wrote it", resource->m_Name);
                    return false;
                }
                if (resources->m_QuadPipeline == VK_NULL_HANDLE) { return true; }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for a target quad"); return false; }
                }
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, resources->m_QuadPipeline);
                ++m_LastFrameStats.m_PipelineBinds;
                recordQuad(target->second.m_DescriptorSet, quadX, quadY, quadWidth, quadHeight);
                return true;
            };

            auto drawMeshes = [this, commandBuffer, resources, &renderPassActive, &beginRenderPass](std::span<const KLS_MeshDrawCommand> draws)
            {
                if (draws.empty()) { return true; }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for mesh draws"); return false; }
                }
                VkPipeline boundPipeline = VK_NULL_HANDLE;
                const KLS_ResourceSetResource_Vulkan* boundResourceSet = nullptr;
                for (const KLS_MeshDrawCommand& draw : draws)
                {
                    VkPipeline pipeline = resources->m_MeshPipeline;
                    VkPipelineLayout layout = resources->m_MeshPipelineLayout;
                    const KLS_GraphicsPipelineResource_Vulkan* custom = nullptr;
                    if (draw.m_Pipeline)
                    {
                        custom = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(draw.m_Pipeline);
                        if (custom == nullptr) { KLS_ERROR("Mesh draw received a pipeline from another graphics backend"); return false; }
                        pipeline = custom->getPipeline();
                        layout = custom->getLayout();
                    }
                    if (pipeline == VK_NULL_HANDLE || layout == VK_NULL_HANDLE) { KLS_ERROR("Mesh draw has no usable graphics pipeline"); return false; }
                    if (pipeline != boundPipeline)
                    {
                        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
                        ++m_LastFrameStats.m_PipelineBinds;
                        boundPipeline = pipeline;
                        boundResourceSet = nullptr;
                    }
                    const std::size_t expectedSetCount = custom != nullptr ? custom->getSetLayouts().size() : 0;
                    if (expectedSetCount > 0)
                    {
                        const auto* resourceSet = dynamic_cast<const KLS_ResourceSetResource_Vulkan*>(draw.m_ResourceSet);
                        if (resourceSet == nullptr || !resourceSet->matchesPipeline(draw.m_Pipeline) ||
                            resourceSet->getSets().size() != expectedSetCount)
                        {
                            KLS_ERROR("Mesh draw requires a Vulkan resource set compatible with its graphics pipeline");
                            return false;
                        }
                        if (resourceSet != boundResourceSet)
                        {
                            vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0,
                                static_cast<std::uint32_t>(resourceSet->getSets().size()), resourceSet->getSets().data(), 0, nullptr);
                            boundResourceSet = resourceSet;
                            ++m_LastFrameStats.m_ResourceSetBinds;
                        }
                    }
                    else if (draw.m_ResourceSet)
                    {
                        KLS_ERROR("Mesh draw supplied a resource set to a pipeline with no descriptor layouts");
                        return false;
                    }
                    const auto* mesh = dynamic_cast<const KLS_Mesh_Vulkan_GPU*>(draw.m_Mesh);
                    if (mesh == nullptr || mesh->m_VertexBuffer == VK_NULL_HANDLE || mesh->m_IndexBuffer == VK_NULL_HANDLE)
                    {
                        KLS_ERROR("Mesh pass received an invalid or non-Vulkan GPU mesh");
                        return false;
                    }
                    const VkDeviceSize offset = 0;
                    vkCmdBindVertexBuffers(commandBuffer, 0, 1, &mesh->m_VertexBuffer, &offset);
                    vkCmdBindIndexBuffer(commandBuffer, mesh->m_IndexBuffer, 0, VK_INDEX_TYPE_UINT32);
                    const std::uint32_t pushConstantSize = custom != nullptr
                        ? custom->getDescription().m_PushConstantSize : static_cast<std::uint32_t>(sizeof(float) * 16);
                    const bool instanced = draw.m_InstanceCount > 0 && draw.m_InstanceModels != nullptr;
                    const std::uint32_t instanceCount = instanced ? draw.m_InstanceCount : 1u;
                    if (instanced)
                    {
                        if (custom == nullptr || custom->getDescription().m_DrawMode != KLS_DRAW_MODE::KLS_INSTANCED || pushConstantSize != 80u)
                        {
                            KLS_ERROR("Instanced mesh draw requires an instanced pipeline permutation with 80-byte push constants");
                            return false;
                        }
                        VkBuffer instanceBuffer = VK_NULL_HANDLE;
                        VkDeviceSize instanceOffset = 0;
                        void* instanceMemory = nullptr;
                        const VkDeviceSize instanceBytes = static_cast<VkDeviceSize>(sizeof(float) * 16) * draw.m_InstanceCount;
                        if (!allocateInstanceSpace(*resources, instanceBytes, instanceBuffer, instanceOffset, instanceMemory)) return false;
                        std::memcpy(instanceMemory, draw.m_InstanceModels, static_cast<std::size_t>(instanceBytes));
                        vkCmdBindVertexBuffers(commandBuffer, 1, 1, &instanceBuffer, &instanceOffset);
                        std::array<float, 20> pushConstants{};
                        std::copy(draw.m_ViewProjection.begin(), draw.m_ViewProjection.end(), pushConstants.begin());
                        std::copy(draw.m_LightDirectionIntensity.begin(), draw.m_LightDirectionIntensity.end(), pushConstants.begin() + 16);
                        vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                            pushConstantSize, pushConstants.data());
                    }
                    else if (pushConstantSize == 64u)
                    {
                        vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                            pushConstantSize, draw.m_ModelViewProjection.data());
                    }
                    else if (pushConstantSize == 112u)
                    {
                        std::array<float, 28> pushConstants{};
                        std::copy(draw.m_ModelViewProjection.begin(), draw.m_ModelViewProjection.end(), pushConstants.begin());
                        std::copy(draw.m_NormalMatrix.begin(), draw.m_NormalMatrix.end(), pushConstants.begin() + draw.m_ModelViewProjection.size());
                        vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                            pushConstantSize, pushConstants.data());
                    }
                    else if (pushConstantSize == 128u)
                    {
                        std::array<float, 32> pushConstants{};
                        std::copy(draw.m_ModelViewProjection.begin(), draw.m_ModelViewProjection.end(), pushConstants.begin());
                        std::copy(draw.m_NormalMatrix.begin(), draw.m_NormalMatrix.end(), pushConstants.begin() + draw.m_ModelViewProjection.size());
                        std::copy(draw.m_LightDirectionIntensity.begin(), draw.m_LightDirectionIntensity.end(), pushConstants.begin() + 28);
                        vkCmdPushConstants(commandBuffer, layout, VK_SHADER_STAGE_VERTEX_BIT, 0,
                            pushConstantSize, pushConstants.data());
                    }
                    else if (pushConstantSize != 0)
                    {
                        KLS_ERROR("Mesh pipeline declares unsupported {}-byte push constants; supported sizes are 0, 64, 112, and 128", pushConstantSize);
                        return false;
                    }
                    const auto drawSubmesh = [&](std::uint32_t subMeshIndex)
                    {
                        if (subMeshIndex >= mesh->m_SubMeshes.size())
                        {
                            KLS_ERROR("Mesh draw requested submesh {} but the GPU mesh contains {} submeshes",
                                subMeshIndex, mesh->m_SubMeshes.size());
                            return false;
                        }
                        const auto& subMesh = mesh->m_SubMeshes[subMeshIndex];
                        if (draw.m_LOD >= subMesh.m_LODs.size())
                        {
                            KLS_ERROR("Mesh draw requested LOD {} for submesh {}, which contains {} LODs",
                                draw.m_LOD, subMeshIndex, subMesh.m_LODs.size());
                            return false;
                        }
                        const auto& lod = subMesh.m_LODs[draw.m_LOD];
                        if (lod.m_IndexCount == 0 || lod.m_IndexOffset > mesh->getDescription().m_IndexCount ||
                            lod.m_IndexCount > mesh->getDescription().m_IndexCount - lod.m_IndexOffset)
                        {
                            KLS_ERROR("GPU mesh submesh {} LOD {} has an invalid indexed draw range", subMeshIndex, draw.m_LOD);
                            return false;
                        }
                        vkCmdDrawIndexed(commandBuffer, lod.m_IndexCount, instanceCount, lod.m_IndexOffset, 0, 0);
                        ++m_LastFrameStats.m_DrawCalls;
                        if (instanced) { ++m_LastFrameStats.m_InstancedDrawCalls; m_LastFrameStats.m_InstancesDrawn += instanceCount; }
                        m_LastFrameStats.m_Triangles += (lod.m_IndexCount / 3) * instanceCount;
                        return true;
                    };
                    if (draw.m_SubMeshIndex == KLS_MESH_ALL_SUBMESHES)
                    {
                        for (std::uint32_t subMeshIndex = 0; subMeshIndex < mesh->m_SubMeshes.size(); ++subMeshIndex)
                            if (!drawSubmesh(subMeshIndex)) return false;
                    }
                    else if (!drawSubmesh(draw.m_SubMeshIndex)) return false;
                }
                return true;
            };

            auto drawLines = [this, commandBuffer, resources, &renderPassActive, &beginRenderPass](const KLS_LineDrawCommand& draw)
            {
                if (draw.m_Vertices.empty()) { return true; }
                if (draw.m_Vertices.size() % 2 != 0 || draw.m_Pipeline == nullptr)
                {
                    KLS_ERROR("Line draw requires a graphics pipeline and an even number of vertices");
                    return false;
                }
                const auto* pipeline = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(draw.m_Pipeline);
                if (pipeline == nullptr)
                {
                    KLS_ERROR("Line draw received a pipeline from another graphics backend");
                    return false;
                }
                const auto& description = pipeline->getDescription();
                if (description.m_Topology != KLS_PIPELINE_TOPOLOGY::KLS_LINE_LIST ||
                    description.m_PushConstantSize != sizeof(float) * 16 ||
                    !pipeline->getSetLayouts().empty())
                {
                    KLS_ERROR("Line draw pipeline must use line-list topology, a 64-byte vertex push constant, and no descriptor sets");
                    return false;
                }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for line draws"); return false; }
                }
                VkBuffer vertexBuffer = VK_NULL_HANDLE;
                VkDeviceSize vertexOffset = 0;
                void* vertexMemory = nullptr;
                const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(sizeof(KLS_LineVertex)) * draw.m_Vertices.size();
                if (!allocateInstanceSpace(*resources, vertexBytes, vertexBuffer, vertexOffset, vertexMemory)) { return false; }
                std::memcpy(vertexMemory, draw.m_Vertices.data(), static_cast<std::size_t>(vertexBytes));
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
                ++m_LastFrameStats.m_PipelineBinds;
                vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);
                vkCmdPushConstants(commandBuffer, pipeline->getLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0,
                    sizeof(float) * 16, draw.m_ViewProjection.data());
                vkCmdDraw(commandBuffer, static_cast<std::uint32_t>(draw.m_Vertices.size()), 1, 0, 0);
                ++m_LastFrameStats.m_DrawCalls;
                return true;
            };

            auto drawTriangles = [this, commandBuffer, resources, &renderPassActive, &beginRenderPass](const KLS_TriangleDrawCommand& draw)
            {
                if (draw.m_Vertices.empty()) { return true; }
                if (draw.m_Vertices.size() % 3 != 0 || draw.m_Pipeline == nullptr ||
                    draw.m_Vertices.size() > std::numeric_limits<std::uint32_t>::max())
                {
                    KLS_ERROR("Triangle draw requires a pipeline and a non-indexed vertex count divisible by three");
                    return false;
                }
                const auto* pipeline = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(draw.m_Pipeline);
                if (pipeline == nullptr)
                {
                    KLS_ERROR("Triangle draw received a pipeline from another graphics backend");
                    return false;
                }
                const auto& description = pipeline->getDescription();
                if (description.m_Topology != KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST ||
                    description.m_PushConstantSize != sizeof(float) * 16 ||
                    !pipeline->getSetLayouts().empty() || description.m_VertexBindings.size() != 1 ||
                    description.m_VertexBindings[0].m_Binding != 0 ||
                    description.m_VertexBindings[0].m_Rate != KLS_VERTEX_RATE::KLS_PER_VERTEX ||
                    description.m_VertexBindings[0].m_Stride != sizeof(KLS_TriangleVertex) ||
                    description.m_VertexAttributes.size() != 2 ||
                    description.m_VertexAttributes[0] != KLS_VertexAttributeLayout{ 0, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT3,
                        static_cast<std::uint32_t>(offsetof(KLS_TriangleVertex, m_Position)) } ||
                    description.m_VertexAttributes[1] != KLS_VertexAttributeLayout{ 1, 0, KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4,
                        static_cast<std::uint32_t>(offsetof(KLS_TriangleVertex, m_Color)) })
                {
                    KLS_ERROR("Triangle draw pipeline must match the colored triangle vertex format, triangle-list topology, 64-byte view-projection push constant, and no descriptor sets");
                    return false;
                }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for triangle draws"); return false; }
                }
                VkBuffer vertexBuffer = VK_NULL_HANDLE;
                VkDeviceSize vertexOffset = 0;
                void* vertexMemory = nullptr;
                const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(sizeof(KLS_TriangleVertex)) * draw.m_Vertices.size();
                if (!allocateInstanceSpace(*resources, vertexBytes, vertexBuffer, vertexOffset, vertexMemory)) { return false; }
                std::memcpy(vertexMemory, draw.m_Vertices.data(), static_cast<std::size_t>(vertexBytes));
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->getPipeline());
                ++m_LastFrameStats.m_PipelineBinds;
                vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);
                vkCmdPushConstants(commandBuffer, pipeline->getLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0,
                    sizeof(float) * 16, draw.m_ViewProjection.data());
                vkCmdDraw(commandBuffer, static_cast<std::uint32_t>(draw.m_Vertices.size()), 1, 0, 0);
                ++m_LastFrameStats.m_DrawCalls;
                m_LastFrameStats.m_Triangles += static_cast<std::uint32_t>(draw.m_Vertices.size() / 3);
                return true;
            };

            auto setViewport = [commandBuffer, resources, &renderPassActive, &beginRenderPass](std::uint32_t x,
                std::uint32_t y, std::uint32_t width, std::uint32_t height)
            {
                bool clearApplied = false;
                if (!renderPassActive && !beginRenderPass(nullptr, clearApplied)) return false;
                if (x >= resources->m_Extent.width || y >= resources->m_Extent.height) return false;
                width = (std::min)(width, resources->m_Extent.width - x);
                height = (std::min)(height, resources->m_Extent.height - y);
                if (width == 0 || height == 0) return false;
                const VkViewport viewport{ static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
                const VkRect2D scissor{ { static_cast<std::int32_t>(x), static_cast<std::int32_t>(y) }, { width, height } };
                vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
                vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
                return true;
            };

            auto drawIndexedGeometry = [this, commandBuffer, resources, &renderPassActive, &beginRenderPass](const KLS_IndexedGeometryDrawCommand& geometry)
            {
                const auto* pipeline = dynamic_cast<const KLS_GraphicsPipelineResource_Vulkan*>(geometry.m_Pipeline);
                if (pipeline == nullptr || geometry.m_VertexStride == 0 || geometry.m_VertexData.empty() ||
                    geometry.m_Indices.empty() || geometry.m_DrawCalls.empty() ||
                    geometry.m_VertexData.size() % geometry.m_VertexStride != 0 ||
                    static_cast<std::uint64_t>(geometry.m_VertexData.size() / geometry.m_VertexStride) >
                        static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()) ||
                    geometry.m_Indices.size() > std::numeric_limits<std::uint32_t>::max())
                {
                    KLS_ERROR("Indexed geometry draw has an invalid pipeline or geometry payload");
                    return false;
                }
                const auto& description = pipeline->getDescription();
                const std::uint32_t knownPushConstantStages = KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_VERTEX) |
                    KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_HULL) | KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_DOMAIN) |
                    KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_GEOMETRY) | KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_FRAGMENT);
                if (description.m_VertexBindings.size() != 1 || description.m_VertexBindings[0].m_Binding != 0 ||
                    description.m_VertexBindings[0].m_Stride != geometry.m_VertexStride ||
                    geometry.m_PushConstants.size() != description.m_PushConstantSize ||
                    (description.m_PushConstantStageMask & ~knownPushConstantStages) != 0 ||
                    (description.m_PushConstantSize != 0 && description.m_PushConstantStageMask == 0) ||
                    (description.m_PushConstantSize == 0 && description.m_PushConstantStageMask != 0))
                {
                    KLS_ERROR("Indexed geometry payload does not match its pipeline vertex or push-constant layout");
                    return false;
                }
                const std::int64_t vertexCount = static_cast<std::int64_t>(geometry.m_VertexData.size() / geometry.m_VertexStride);
                for (const KLS_IndexedDrawCall& draw : geometry.m_DrawCalls)
                {
                    if (draw.m_IndexCount == 0 || draw.m_FirstIndex > geometry.m_Indices.size() ||
                        draw.m_IndexCount > geometry.m_Indices.size() - draw.m_FirstIndex ||
                        (description.m_ResourceBindings.empty() != (draw.m_Resources == nullptr)))
                    {
                        KLS_ERROR("Indexed geometry draw call has invalid index bounds or resource bindings");
                        return false;
                    }
                    const std::size_t indexEnd = static_cast<std::size_t>(draw.m_FirstIndex) + draw.m_IndexCount;
                    for (std::size_t index = draw.m_FirstIndex; index < indexEnd; ++index)
                    {
                        const std::int64_t vertex = static_cast<std::int64_t>(geometry.m_Indices[index]) + draw.m_VertexOffset;
                        if (vertex < 0 || vertex >= vertexCount)
                        {
                            KLS_ERROR("Indexed geometry draw call references a vertex outside its uploaded vertex data");
                            return false;
                        }
                    }
                    if (draw.m_Resources != nullptr)
                    {
                        const auto* resourceSet = dynamic_cast<const KLS_ResourceSetResource_Vulkan*>(draw.m_Resources);
                        if (resourceSet == nullptr || !resourceSet->matchesPipeline(pipeline) ||
                            resourceSet->getSets().size() != pipeline->getSetLayouts().size())
                        {
                            KLS_ERROR("Indexed geometry draw call uses an incompatible resource set");
                            return false;
                        }
                    }
                }
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the render pass for indexed geometry"); return false; }
                }

                const VkDeviceSize vertexBytes = static_cast<VkDeviceSize>(geometry.m_VertexData.size());
                const VkDeviceSize indexBytes = static_cast<VkDeviceSize>(geometry.m_Indices.size_bytes());
                VkBuffer vertexBuffer = VK_NULL_HANDLE, indexBuffer = VK_NULL_HANDLE;
                VkDeviceSize vertexOffset = 0, indexOffset = 0;
                void* vertexMemory = nullptr;
                void* indexMemory = nullptr;
                if (!allocateInstanceSpace(*resources, vertexBytes, vertexBuffer, vertexOffset, vertexMemory) ||
                    !allocateInstanceSpace(*resources, indexBytes, indexBuffer, indexOffset, indexMemory)) { return false; }
                std::memcpy(vertexMemory, geometry.m_VertexData.data(), geometry.m_VertexData.size());
                std::memcpy(indexMemory, geometry.m_Indices.data(), geometry.m_Indices.size_bytes());

                const VkPipeline vkPipeline = pipeline->getPipeline();
                const VkPipelineLayout layout = pipeline->getLayout();
                if (vkPipeline == VK_NULL_HANDLE || layout == VK_NULL_HANDLE) { return false; }
                vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, vkPipeline);
                ++m_LastFrameStats.m_PipelineBinds;
                vkCmdBindVertexBuffers(commandBuffer, 0, 1, &vertexBuffer, &vertexOffset);
                vkCmdBindIndexBuffer(commandBuffer, indexBuffer, indexOffset, VK_INDEX_TYPE_UINT32);
                const VkViewport viewport{ 0.0f, 0.0f, static_cast<float>(resources->m_Extent.width),
                    static_cast<float>(resources->m_Extent.height), 0.0f, 1.0f };
                const VkRect2D fullScissor{ { 0, 0 }, resources->m_Extent };
                vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
                VkShaderStageFlags pushConstantStages = 0;
                const std::uint32_t stageMask = description.m_PushConstantStageMask;
                if ((stageMask & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_VERTEX)) != 0) pushConstantStages |= VK_SHADER_STAGE_VERTEX_BIT;
                if ((stageMask & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_HULL)) != 0) pushConstantStages |= VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
                if ((stageMask & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_DOMAIN)) != 0) pushConstantStages |= VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
                if ((stageMask & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_GEOMETRY)) != 0) pushConstantStages |= VK_SHADER_STAGE_GEOMETRY_BIT;
                if ((stageMask & KLS_ShaderStageMask(KLS_SHADER_STAGE::KLS_FRAGMENT)) != 0) pushConstantStages |= VK_SHADER_STAGE_FRAGMENT_BIT;

                for (const KLS_IndexedDrawCall& draw : geometry.m_DrawCalls)
                {
                    VkRect2D scissor = fullScissor;
                    if (draw.m_UseScissor)
                    {
                        if (draw.m_ScissorX >= resources->m_Extent.width || draw.m_ScissorY >= resources->m_Extent.height) continue;
                        scissor.offset = { static_cast<std::int32_t>(draw.m_ScissorX), static_cast<std::int32_t>(draw.m_ScissorY) };
                        scissor.extent.width = (std::min)(draw.m_ScissorWidth, resources->m_Extent.width - draw.m_ScissorX);
                        scissor.extent.height = (std::min)(draw.m_ScissorHeight, resources->m_Extent.height - draw.m_ScissorY);
                        if (scissor.extent.width == 0 || scissor.extent.height == 0) continue;
                    }
                    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
                    if (draw.m_Resources != nullptr)
                    {
                        const auto* resourceSet = static_cast<const KLS_ResourceSetResource_Vulkan*>(draw.m_Resources);
                        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0,
                            static_cast<std::uint32_t>(resourceSet->getSets().size()), resourceSet->getSets().data(), 0, nullptr);
                        ++m_LastFrameStats.m_ResourceSetBinds;
                    }
                    if (!geometry.m_PushConstants.empty())
                    {
                        if (pushConstantStages == 0) { KLS_ERROR("Indexed geometry pipeline has push constants without shader stages"); return false; }
                        vkCmdPushConstants(commandBuffer, layout, pushConstantStages, 0,
                            static_cast<std::uint32_t>(geometry.m_PushConstants.size()), geometry.m_PushConstants.data());
                    }
                    vkCmdDrawIndexed(commandBuffer, draw.m_IndexCount, 1, draw.m_FirstIndex, draw.m_VertexOffset, 0);
                    ++m_LastFrameStats.m_DrawCalls;
                    if (description.m_Topology == KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST)
                        m_LastFrameStats.m_Triangles += draw.m_IndexCount / 3;
                }
                return true;
            };

            auto clearColor = [commandBuffer, resources, &renderPassActive, &beginRenderPass](const KLS_ClearColor& clear)
            {
                if (!renderPassActive)
                {
                    bool clearApplied = false;
                    if (!beginRenderPass(&clear, clearApplied)) { KLS_ERROR("Could not begin the render pass for a clear"); return false; }
                    if (clearApplied) { return true; }
                }
                VkClearAttachment attachment{};
                attachment.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
                attachment.colorAttachment = 0;
                attachment.clearValue.color = { { clear.m_R, clear.m_G, clear.m_B, clear.m_A } };
                VkClearRect rect{};
                rect.rect.extent = resources->m_Extent;
                rect.layerCount = 1;
                vkCmdClearAttachments(commandBuffer, 1, &attachment, 1, &rect);
                return true;
            };
            bool graphPassesSucceeded = true;
            if (graph != nullptr)
            {
                using State = KLS_FrameGraph::ResourceState;
                for (const KLS_FrameGraph::Transition& transition : graph->getTransitions())
                {
                    const KLS_FrameGraph::Resource* resource = graph->getResource(transition.m_Resource);
                    const KLS_FrameGraph::Pass* afterPass = graph->getPass(transition.m_AfterPass);
                    const bool implicitColor = transition.m_Before == State::UNDEFINED && transition.m_After == State::COLOR_ATTACHMENT &&
                        resource != nullptr && (resource->m_Type == KLS_FrameGraph::ResourceType::BACKBUFFER || resource->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_COLOR);
                    const bool implicitDepth = transition.m_Before == State::UNDEFINED && transition.m_After == State::DEPTH_ATTACHMENT &&
                        resource != nullptr && (resource->m_Type == KLS_FrameGraph::ResourceType::DEPTH_ATTACHMENT || resource->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_DEPTH);
                    const bool sampled = transition.m_Before == State::COLOR_ATTACHMENT && transition.m_After == State::SHADER_READ &&
                        resource != nullptr && resource->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_COLOR;
                    const bool reusedColor = transition.m_Before == State::SHADER_READ && transition.m_After == State::COLOR_ATTACHMENT &&
                        resource != nullptr && resource->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_COLOR;
                    const bool present = transition.m_Before == State::COLOR_ATTACHMENT && transition.m_After == State::PRESENT &&
                        resource != nullptr && resource->m_Type == KLS_FrameGraph::ResourceType::BACKBUFFER && afterPass != nullptr &&
                        afterPass->m_Type == KLS_FrameGraph::PassType::PRESENT;
                    bool passDeclaresAccess = false;
                    if (resource != nullptr && afterPass != nullptr)
                    {
                        const KLS_FrameGraph::Access expected = implicitColor || reusedColor ? KLS_FrameGraph::Access::COLOR_ATTACHMENT_WRITE :
                            implicitDepth ? KLS_FrameGraph::Access::DEPTH_ATTACHMENT_WRITE :
                            sampled ? KLS_FrameGraph::Access::SAMPLED_READ : KLS_FrameGraph::Access::PRESENT_READ;
                        for (const KLS_FrameGraph::ResourceUse& use : afterPass->m_Uses)
                        {
                            passDeclaresAccess |= use.m_Resource == transition.m_Resource && use.m_Access == expected;
                        }
                    }
                    if ((!implicitColor && !implicitDepth && !sampled && !reusedColor && !present) || !passDeclaresAccess ||
                        (transition.m_BeforePass != std::numeric_limits<std::uint32_t>::max() && graph->getPass(transition.m_BeforePass) == nullptr))
                    {
                        KLS_ERROR("Framegraph transition for resource '{}' is unsupported or does not match the compiled pass schedule",
                            resource != nullptr ? resource->m_Name : std::string("<invalid>"));
                        graphPassesSucceeded = false;
                        break;
                    }
                }
            }
            auto applyTransitionsForPass = [&](std::size_t passIndex)
            {
                if (graph == nullptr) { return true; }
                using State = KLS_FrameGraph::ResourceState;
                for (const KLS_FrameGraph::Transition& transition : graph->getTransitions())
                {
                    if (transition.m_AfterPass != passIndex) { continue; }
                    const KLS_FrameGraph::Resource* resource = graph->getResource(transition.m_Resource);
                    if (resource == nullptr) { return false; }
                    if (transition.m_Before == State::COLOR_ATTACHMENT && transition.m_After == State::SHADER_READ)
                    {
                        endRenderPass();
                        const std::uint32_t resourceIndex = transition.m_Resource.m_Index;
                        if (resourceIndex >= graphOffscreenTargets.size() || graphOffscreenTargets[resourceIndex] == nullptr)
                        {
                            KLS_ERROR("Framegraph sampled transition for '{}' has no realized Vulkan target", resource->m_Name);
                            return false;
                        }
                        recordStateBarrier(commandBuffer, graphOffscreenTargets[resourceIndex]->m_Image, VK_IMAGE_ASPECT_COLOR_BIT,
                            transition.m_Before, transition.m_After, true);
                        ++m_LastFrameStats.m_Barriers;
                    }
                    else if (transition.m_Before == State::SHADER_READ && transition.m_After == State::COLOR_ATTACHMENT)
                    {
                        endRenderPass();
                        const std::uint32_t resourceIndex = transition.m_Resource.m_Index;
                        if (resourceIndex >= graphOffscreenTargets.size() || graphOffscreenTargets[resourceIndex] == nullptr)
                        {
                            KLS_ERROR("Framegraph reuse transition for '{}' has no realized Vulkan target", resource->m_Name);
                            return false;
                        }
                        recordStateBarrier(commandBuffer, graphOffscreenTargets[resourceIndex]->m_Image, VK_IMAGE_ASPECT_COLOR_BIT,
                            transition.m_Before, transition.m_After, false);
                        ++m_LastFrameStats.m_Barriers;
                        pendingOffscreenReuse = true;
                    }
                    else if (transition.m_Before == State::COLOR_ATTACHMENT && transition.m_After == State::PRESENT)
                    {
                        endRenderPass();
                        recordStateBarrier(commandBuffer, resources->m_Images[imageIndex], VK_IMAGE_ASPECT_COLOR_BIT,
                            transition.m_Before, transition.m_After, false);
                        ++m_LastFrameStats.m_Barriers;
                    }
                }
                return true;
            };
            if (graph != nullptr && graphPassesSucceeded)
            {
                for (std::size_t passIndex = 0; passIndex + 1 < graph->getPassCount(); ++passIndex)
                {
                    const KLS_FrameGraph::Pass* pass = graph->getPass(passIndex);
                    if (pass == nullptr || !applyTransitionsForPass(passIndex)) { graphPassesSucceeded = false; break; }
                    if (pass->m_Type == KLS_FrameGraph::PassType::CUSTOM && pass->m_Execute)
                    {
                        // Choose the render target this pass draws into; switching targets ends the active render pass.
                        const KLS_FrameGraph::Resource* offscreenWrite = nullptr;
                        const KLS_FrameGraph::Resource* offscreenDepthWrite = nullptr;
                        std::uint32_t offscreenWriteIndex = std::numeric_limits<std::uint32_t>::max();
                        std::vector<std::uint32_t> readableResources;
                        bool writesBackbuffer = false;
                        bool offscreenColorStore = true;
                        bool offscreenDepthStore = false;
                        bool offscreenFinalShaderRead = false;
                        KLS_FrameGraph::LoadOp offscreenColorLoad = KLS_FrameGraph::LoadOp::CLEAR;
                        KLS_FrameGraph::LoadOp offscreenDepthLoad = KLS_FrameGraph::LoadOp::CLEAR;
                        passColorLoad = KLS_FrameGraph::LoadOp::CLEAR;
                        for (const KLS_FrameGraph::ResourceUse& use : pass->m_Uses)
                        {
                            const KLS_FrameGraph::Resource* used = graph->getResource(use.m_Resource);
                            if (used == nullptr) { continue; }
                            if (use.m_Access == KLS_FrameGraph::Access::SAMPLED_READ) { readableResources.push_back(use.m_Resource.m_Index); }
                            if (use.m_Access == KLS_FrameGraph::Access::DEPTH_ATTACHMENT_WRITE &&
                                used->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_DEPTH)
                            {
                                offscreenDepthWrite = used;
                                offscreenDepthStore = use.m_Store == KLS_FrameGraph::StoreOp::STORE;
                                offscreenDepthLoad = use.m_Load;
                            }
                            if (use.m_Access != KLS_FrameGraph::Access::COLOR_ATTACHMENT_WRITE) { continue; }
                            passColorLoad = use.m_Load;
                            if (used->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_COLOR)
                            {
                                offscreenWrite = used;
                                offscreenWriteIndex = use.m_Resource.m_Index;
                                offscreenColorStore = use.m_Store == KLS_FrameGraph::StoreOp::STORE;
                                offscreenColorLoad = use.m_Load;
                            }
                            else { writesBackbuffer = true; }
                        }
                        if (offscreenWrite != nullptr && writesBackbuffer)
                        {
                            KLS_ERROR("Framegraph pass {} writes the backbuffer and an offscreen target; multiple render targets are unsupported", pass->m_Name);
                            graphPassesSucceeded = false;
                            break;
                        }
                        if (offscreenDepthWrite != nullptr && (offscreenWrite == nullptr ||
                            offscreenDepthWrite->m_ParentResource != offscreenWriteIndex))
                        {
                            KLS_ERROR("Framegraph pass {} declares transient depth without its paired color target", pass->m_Name);
                            graphPassesSucceeded = false;
                            break;
                        }
                        SwapchainResources::OffscreenTarget* wantedOffscreen = nullptr;
                        if (offscreenWrite != nullptr && !ensureOffscreenTarget(*resources, *offscreenWrite, offscreenDepthWrite, wantedOffscreen))
                        {
                            KLS_ERROR("Framegraph pass {} could not allocate its offscreen target", pass->m_Name);
                            graphPassesSucceeded = false;
                            break;
                        }
                        if (offscreenWrite != nullptr)
                        {
                            for (const KLS_FrameGraph::Transition& transition : graph->getTransitions())
                            {
                                offscreenFinalShaderRead |= transition.m_Resource.m_Index == offscreenWriteIndex &&
                                    transition.m_BeforePass == passIndex && transition.m_After == KLS_FrameGraph::ResourceState::SHADER_READ;
                            }
                            // A distinct graph pass needs a distinct Vulkan render pass so its declared load
                            // operation is honored even when it targets the same image as the prior pass.
                            if (renderPassActive) { endRenderPass(); }
                            pendingOffscreenTarget = true;
                            pendingOffscreen = wantedOffscreen;
                            graphOffscreenTargets[offscreenWriteIndex] = wantedOffscreen;
                            pendingOffscreenColorStore = offscreenColorStore;
                            pendingOffscreenDepthStore = offscreenDepthStore;
                            pendingOffscreenColorLoad = offscreenColorLoad;
                            pendingOffscreenDepthLoad = offscreenDepthLoad;
                            pendingOffscreenFinalShaderRead = offscreenFinalShaderRead;
                        }
                        const bool wantsOffscreen = offscreenWrite != nullptr;
                        if (renderPassActive && (wantsOffscreen != pendingOffscreenTarget || wantedOffscreen != pendingOffscreen))
                        {
                            endRenderPass();
                        }
                        if (!renderPassActive)
                        {
                            pendingOffscreenTarget = wantsOffscreen;
                            pendingOffscreen = wantedOffscreen;
                            if (!wantsOffscreen)
                            {
                                // The depth buffer must survive if a later backbuffer segment follows an offscreen one.
                                bool sawOffscreen = false;
                                backbufferResumeFollows = false;
                                for (std::size_t later = passIndex + 1; later + 1 < graph->getPassCount() && !backbufferResumeFollows; ++later)
                                {
                                    const KLS_FrameGraph::Pass* laterPass = graph->getPass(later);
                                    if (laterPass == nullptr) { continue; }
                                    for (const KLS_FrameGraph::ResourceUse& laterUse : laterPass->m_Uses)
                                    {
                                        const KLS_FrameGraph::Resource* laterResource = graph->getResource(laterUse.m_Resource);
                                        if (laterResource == nullptr || laterUse.m_Access != KLS_FrameGraph::Access::COLOR_ATTACHMENT_WRITE) { continue; }
                                        if (laterResource->m_Type == KLS_FrameGraph::ResourceType::TRANSIENT_COLOR) { sawOffscreen = true; }
                                        else if (sawOffscreen) { backbufferResumeFollows = true; }
                                    }
                                }
                            }
                        }
                        KLS_RenderPassContext context(drawTexturedQuads, clearColor, drawMeshes, drawLines, drawTriangles, drawIndexedGeometry, setViewport);
                        context.restrictOperations(pass->getPermittedOperations());
                        context.setTargetQuadDraw(drawTargetQuad, std::move(readableResources));
                        std::string passError;
                        try
                        {
                            graphPassesSucceeded = pass->m_Execute(context, passError);
                            ++m_LastFrameStats.m_PassesExecuted;
                            if (context.hadUndeclaredAccess())
                            {
                                passError = "pass recorded an operation its declared resource access does not permit";
                                graphPassesSucceeded = false;
                            }
                        }
                        catch (const std::exception& exception)
                        {
                            passError = exception.what();
                            graphPassesSucceeded = false;
                        }
                        catch (...)
                        {
                            passError = "custom pass threw an unknown exception";
                            graphPassesSucceeded = false;
                        }
                        if (!graphPassesSucceeded)
                        {
                            KLS_ERROR("Framegraph pass {} failed during Vulkan execution: {}", pass->m_Name, passError);
                        }
                    }
                    else
                    {
                        KLS_ERROR("Unsupported framegraph pass {} reached Vulkan execution", pass->m_Name);
                        graphPassesSucceeded = false;
                    }
                    if (!graphPassesSucceeded) { break; }
                }
            }
            else if (graph == nullptr)
            {
                graphPassesSucceeded = clearColor(color) && drawTexturedQuads(quads);
            }
			if (renderPassActive)
			{
				endRenderPass();
			}
			if (graphPassesSucceeded)
			{
				if (!backbufferStarted)
				{
					// Passes that recorded nothing still need the backbuffer in a defined layout.
					pendingOffscreenTarget = false;
					backbufferResumeFollows = false;
					passColorLoad = KLS_FrameGraph::LoadOp::DONT_CARE;
					bool clearApplied = false;
					if (!beginRenderPass(nullptr, clearApplied)) { KLS_ERROR("Could not begin the backbuffer render pass"); graphPassesSucceeded = false; }
					else { endRenderPass(); }
				}
				if (graphPassesSucceeded && graph != nullptr)
				{
					graphPassesSucceeded = applyTransitionsForPass(graph->getPassCount() - 1);
				}
				else if (graphPassesSucceeded)
				{
					recordStateBarrier(commandBuffer, resources->m_Images[imageIndex], VK_IMAGE_ASPECT_COLOR_BIT,
						KLS_FrameGraph::ResourceState::COLOR_ATTACHMENT, KLS_FrameGraph::ResourceState::PRESENT, false);
				}
			}
			if (frame.m_GpuTimestampQueryPool != VK_NULL_HANDLE)
			{
				vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, frame.m_GpuTimestampQueryPool, 1);
			}
			result = vkEndCommandBuffer(commandBuffer);
			m_LastFrameStats.m_RecordMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - recordStart).count();
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkEndCommandBuffer failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			if (!graphPassesSucceeded) { return false; }

			result = vkResetFences(m_Device, 1, &frame.m_InFlightFence);
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkResetFences failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			VkSubmitInfo submitInfo{};
			submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
			submitInfo.waitSemaphoreCount = 1;
			submitInfo.pWaitSemaphores = &frame.m_ImageAvailable;
			submitInfo.pWaitDstStageMask = &waitStage;
			submitInfo.commandBufferCount = 1;
			submitInfo.pCommandBuffers = &commandBuffer;
			submitInfo.signalSemaphoreCount = 1;
			submitInfo.pSignalSemaphores = &resources->m_RenderFinished[imageIndex];
			const auto submitStart = std::chrono::steady_clock::now();
			result = vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, frame.m_InFlightFence);
			m_LastFrameStats.m_QueueSubmitMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - submitStart).count();
			if (result != VK_SUCCESS)
			{
				KLS_ERROR("vkQueueSubmit failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			frame.m_GpuTimestampPending = frame.m_GpuTimestampQueryPool != VK_NULL_HANDLE;
            frame.m_GpuFrameIndex = frameIndex;

			VkPresentInfoKHR presentInfo{};
			presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
			presentInfo.waitSemaphoreCount = 1;
			presentInfo.pWaitSemaphores = &resources->m_RenderFinished[imageIndex];
			presentInfo.swapchainCount = 1;
			presentInfo.pSwapchains = &resources->m_Swapchain;
			presentInfo.pImageIndices = &imageIndex;
			const auto presentStart = std::chrono::steady_clock::now();
			result = vkQueuePresentKHR(m_PresentQueue, &presentInfo);
			m_LastFrameStats.m_QueuePresentMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - presentStart).count();
			m_LastFrameStats.m_SubmitPresentMs = m_LastFrameStats.m_QueueSubmitMs + m_LastFrameStats.m_QueuePresentMs;
			if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR && result != VK_ERROR_OUT_OF_DATE_KHR)
			{
				KLS_ERROR("vkQueuePresentKHR failed with VkResult {}", static_cast<int>(result));
				return false;
			}
			const bool recreate = recreateAfterPresent || result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR;
			if (recreate)
			{
				int width = 0, height = 0;
				if (!window.getClientSize(width, height) || width <= 0 || height <= 0) { return true; }
				return createSwapchain(*resources, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height));
			}
			resources->m_CurrentFrameIndex = (resources->m_CurrentFrameIndex + 1) % resources->m_FrameResources.size();
			return true;
		}

		bool KLS_Driver_Vulkan::cleanup()
		{
			// Release registry ownership before taking m_Mutex: Vulkan resource destructors enqueue fence-safe retirement under that lock.
			clearRetainedResources();
			std::lock_guard<std::mutex> lock(m_Mutex);
			const bool wasInitialized = m_Instance != VK_NULL_HANDLE || m_Device != VK_NULL_HANDLE;
			if (wasInitialized)
			{
				KLS_INFO("Vulkan driver backend cleanup started");
			}
			if (m_Device != VK_NULL_HANDLE)
			{
				const VkResult waitResult = vkDeviceWaitIdle(m_Device);
				if (waitResult != VK_SUCCESS)
				{
					KLS_ERROR("vkDeviceWaitIdle failed during driver cleanup with VkResult {}", static_cast<int>(waitResult));
				}
				retirePendingUploads(true);
				collectRetiredTextures(true);
				collectRetiredMeshes(true);
				collectRetiredPipelines(true);
				// Releasing retired descriptor sets can drop the last retained buffer reference.
				collectRetiredBuffers(true);

				for (auto& entry : m_Swapchains)
				{
					destroySwapchain(entry.second);
					if (entry.second.m_Surface != VK_NULL_HANDLE)
					{
						vkDestroySurfaceKHR(m_Instance, entry.second.m_Surface, nullptr);
						entry.second.m_Surface = VK_NULL_HANDLE;
					}
				}
				m_Swapchains.clear();

				destroyQuadResources();

				for (const auto& entry : m_Buffers)
				{
					if (entry.second.m_Buffer != VK_NULL_HANDLE)
					{
						vkDestroyBuffer(m_Device, entry.second.m_Buffer, nullptr);
					}
					if (entry.second.m_Memory != VK_NULL_HANDLE)
					{
						vkFreeMemory(m_Device, entry.second.m_Memory, nullptr);
					}
				}
				m_Buffers.clear();

				if (m_CommandPool != VK_NULL_HANDLE)
				{
					vkDestroyCommandPool(m_Device, m_CommandPool, nullptr);
					m_CommandPool = VK_NULL_HANDLE;
				}
				vkDestroyDevice(m_Device, nullptr);
				m_Device = VK_NULL_HANDLE;
			}
			else if (!m_Swapchains.empty())
			{
				for (auto& entry : m_Swapchains)
				{
					if (entry.second.m_Surface != VK_NULL_HANDLE)
					{
						vkDestroySurfaceKHR(m_Instance, entry.second.m_Surface, nullptr);
					}
				}
				m_Swapchains.clear();
			}

			m_GraphicsQueue = VK_NULL_HANDLE;
			m_PresentQueue = VK_NULL_HANDLE;
			m_GraphicsQueueFamily = UINT32_MAX;
			m_PresentQueueFamily = UINT32_MAX;
			m_TimestampValidBits = 0;
			m_TimestampPeriodNanoseconds = 0.0;
			m_PhysicalDevice = VK_NULL_HANDLE;
			if (m_Instance != VK_NULL_HANDLE)
			{
				if (m_DebugMessenger != VK_NULL_HANDLE)
				{
					const auto destroyMessenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
						vkGetInstanceProcAddr(m_Instance, "vkDestroyDebugUtilsMessengerEXT"));
					if (destroyMessenger != nullptr) { destroyMessenger(m_Instance, m_DebugMessenger, nullptr); }
					m_DebugMessenger = VK_NULL_HANDLE;
				}
				vkDestroyInstance(m_Instance, nullptr);
				m_Instance = VK_NULL_HANDLE;
			}
			m_DeviceName[0] = '\0';
			if (wasInitialized)
			{
				KLS_INFO("Vulkan driver backend cleanup completed");
			}
			return KLS_Driver::cleanup();
		}

		bool KLS_Driver_Vulkan::allocateInstanceSpace(SwapchainResources& resources, VkDeviceSize bytes,
			VkBuffer& buffer, VkDeviceSize& offset, void*& mapped)
		{
			if (resources.m_CurrentFrameIndex >= resources.m_FrameResources.size()) { return false; }
			auto& frame = resources.m_FrameResources[resources.m_CurrentFrameIndex];
			bytes = (bytes + 63u) & ~static_cast<VkDeviceSize>(63u);
			while (frame.m_InstanceChunkIndex < frame.m_InstanceChunks.size())
			{
				auto& chunk = frame.m_InstanceChunks[frame.m_InstanceChunkIndex];
				if (frame.m_InstanceCursor + bytes <= chunk.m_Size)
				{
					buffer = chunk.m_Buffer;
					offset = frame.m_InstanceCursor;
					mapped = static_cast<char*>(chunk.m_Mapped) + offset;
					frame.m_InstanceCursor += bytes;
					return true;
				}
				++frame.m_InstanceChunkIndex;
				frame.m_InstanceCursor = 0;
			}
			SwapchainResources::InstanceChunk chunk;
			chunk.m_Size = std::max<VkDeviceSize>(bytes, 4u * 1024u * 1024u);
			VkBufferCreateInfo bufferInfo{}; bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
			bufferInfo.size = chunk.m_Size; bufferInfo.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT; bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			if (vkCreateBuffer(m_Device, &bufferInfo, nullptr, &chunk.m_Buffer) != VK_SUCCESS)
			{
				KLS_ERROR("Could not create an instance-data buffer");
				return false;
			}
			VkMemoryRequirements requirements{};
			vkGetBufferMemoryRequirements(m_Device, chunk.m_Buffer, &requirements);
			std::uint32_t memoryType = 0;
			VkMemoryPropertyFlags memoryFlags = 0;
			bool ok = findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, 0, memoryType, memoryFlags);
			if (ok)
			{
				VkMemoryAllocateInfo allocation{}; allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
				allocation.allocationSize = requirements.size; allocation.memoryTypeIndex = memoryType;
				ok = vkAllocateMemory(m_Device, &allocation, nullptr, &chunk.m_Memory) == VK_SUCCESS &&
					vkBindBufferMemory(m_Device, chunk.m_Buffer, chunk.m_Memory, 0) == VK_SUCCESS &&
					vkMapMemory(m_Device, chunk.m_Memory, 0, VK_WHOLE_SIZE, 0, &chunk.m_Mapped) == VK_SUCCESS;
			}
			if (!ok)
			{
				KLS_ERROR("Could not allocate or map host-visible instance-data memory");
				if (chunk.m_Memory != VK_NULL_HANDLE) vkFreeMemory(m_Device, chunk.m_Memory, nullptr);
				vkDestroyBuffer(m_Device, chunk.m_Buffer, nullptr);
				return false;
			}
			frame.m_InstanceChunks.push_back(chunk);
			frame.m_InstanceChunkIndex = frame.m_InstanceChunks.size() - 1;
			buffer = chunk.m_Buffer;
			offset = 0;
			mapped = chunk.m_Mapped;
			frame.m_InstanceCursor = bytes;
			KLS_INFO("Allocated a {} KiB instance-data chunk", chunk.m_Size / 1024);
			return true;
		}

		void KLS_Driver_Vulkan::destroyInstanceChunks(SwapchainResources& resources)
		{
			for (auto& frame : resources.m_FrameResources)
			{
				for (auto& chunk : frame.m_InstanceChunks)
				{
					if (chunk.m_Mapped != nullptr) vkUnmapMemory(m_Device, chunk.m_Memory);
					if (chunk.m_Buffer != VK_NULL_HANDLE) vkDestroyBuffer(m_Device, chunk.m_Buffer, nullptr);
					if (chunk.m_Memory != VK_NULL_HANDLE) vkFreeMemory(m_Device, chunk.m_Memory, nullptr);
				}
				frame.m_InstanceChunks.clear();
				frame.m_InstanceChunkIndex = 0;
				frame.m_InstanceCursor = 0;
			}
		}

		bool KLS_Driver_Vulkan::findMemoryType(std::uint32_t typeBits, VkMemoryPropertyFlags required,
			VkMemoryPropertyFlags preferred, std::uint32_t& memoryTypeIndex,
			VkMemoryPropertyFlags& memoryProperties) const
		{
			VkPhysicalDeviceMemoryProperties properties{};
			vkGetPhysicalDeviceMemoryProperties(m_PhysicalDevice, &properties);

			int bestScore = -1;
			for (std::uint32_t index = 0; index < properties.memoryTypeCount; ++index)
			{
				if ((typeBits & (1u << index)) == 0)
				{
					continue;
				}

				const VkMemoryPropertyFlags flags = properties.memoryTypes[index].propertyFlags;
				if ((flags & required) != required)
				{
					continue;
				}

				const VkMemoryPropertyFlags preferredFlags = flags & preferred;
				int score = 0;
				for (VkMemoryPropertyFlags remaining = preferredFlags; remaining != 0; remaining &= remaining - 1)
				{
					++score;
				}
				if (score > bestScore)
				{
					bestScore = score;
					memoryTypeIndex = index;
					memoryProperties = flags;
				}
			}
			return bestScore >= 0;
		}




	}
}
