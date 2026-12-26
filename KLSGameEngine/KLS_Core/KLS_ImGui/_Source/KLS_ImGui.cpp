#include <KLS_Core/_Include/KLS_Application.h>

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_DerivedAssetManager.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_CPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_ShaderInterface.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGui.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_DiagnosticsGraphImGui.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <limits>
#include <span>
#include <string>
#include <vector>

namespace KLS
{
	namespace core
	{
		KLS_ImGui::KLS_ImGui()
		{}

		KLS_ImGui::~KLS_ImGui()
		{}

		void KLS_ImGui::initalize()
		{}

		bool KLS_ImGui::create(KLS::core::KLS_Application* app)
		{
			if (app == nullptr) return false;
			m_Application = app;
			return true;
		}

		bool KLS_ImGui::postCreate()
		{
			auto assetmanager = m_Application->getAssetManager();
			auto derivedAssets = m_Application->getDerivedAssets();
			if (assetmanager == nullptr || derivedAssets == nullptr) return false;

			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			m_ImGuiCreated = true;
			ImGuiIO& io = ImGui::GetIO();
			io.IniFilename = "KLS_ImGui.ini";
			io.BackendPlatformName = "KLS_EngineEvents";
			io.BackendRendererName = "KLS_FrameGraph";
			io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

			ImGui::StyleColorsDark();
			if (!createFontTexture())
			{
				KLS_ERROR("Failed to create the Dear ImGui runtime font texture");
				return false;
			}

			m_UiShaderSourceHandle = assetmanager->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, std::filesystem::current_path() / "Assets" / "Shaders" / "ImGui" / "ImGui.kshader");
			m_UiShaderSourceId = assetmanager->getPersistentAssetId(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, std::filesystem::current_path() / "Assets" / "Shaders" / "ImGui" / "ImGui.kshader");
			if (m_UiShaderSourceHandle.m_UUID == 0 || !m_UiShaderSourceId.isValid()) return false;
            m_DrawPacketSystem = std::make_shared<KLS_ImGuiDrawPacketSystem>();
            std::string error;
            if (!m_Application->getSystemManager().addSystem(m_DrawPacketSystem,
                KLS_RenderPreparationScope::SCENE, error))
            {
                KLS_ERROR("Failed to register the ImGui draw packet system: {}", error);
                return false;
            }
            m_Renderer = std::make_shared<KLS_ImGuiRenderer>();
            if (!m_Application->getSystemManager().addSystem(m_Renderer, error))
            {
                KLS_ERROR("Failed to register the ImGui renderer: {}", error);
                (void)m_Application->getSystemManager().requestRemoveRenderPreparationSystem(
                    KLS_RenderPreparationScope::SCENE, KLS_ImGuiDrawPacketSystem::k_Name);
                m_DrawPacketSystem.reset();
                return false;
            }

			return true;
		}

        bool KLS_ImGui::cleanup()
        {
            if (m_ImGuiCreated)
            {
                ShutdownDiagnosticsGraphImGui();
                ImGui::DestroyContext();
                m_ImGuiCreated = false;
            }
            if (m_Application != nullptr)
            {
                std::string error;
                if (m_Renderer) (void)m_Application->getSystemManager().requestRemoveRenderer(KLS_ImGuiRenderer::k_Name);
                if (m_DrawPacketSystem) (void)m_Application->getSystemManager().requestRemoveRenderPreparationSystem(
                    KLS_RenderPreparationScope::SCENE, KLS_ImGuiDrawPacketSystem::k_Name);
                if (m_Application->getDriver() != nullptr)
                {
                    if (m_FontResources) (void)m_Application->getDriver()->releaseResourceSet(m_FontResources->getAssetId());
                    if (m_Pipeline) (void)m_Application->getDriver()->releaseGraphicsPipeline(m_Pipeline->getAssetId());
                }
            }
            m_Renderer.reset();
            m_DrawPacketSystem.reset();
            m_FontResources.reset();
            m_Pipeline.reset();
            m_FontTexture.reset();
            m_UiShader.reset();
            m_ImGuiCreated = false;
            m_Application = nullptr;
            return false;
        }

        void KLS_ImGui::preFrame(const double& elapsedSeconds)
		{
			if (m_ImGuiCreated && m_Renderer)
			{
				KLS::core::KLS_Window* window = m_Application->getWindowManager().getWindowById(k_MainWindowId);
				int width = 0;
				int height = 0;
				if (window != nullptr && window->getClientSize(width, height) && width > 0 && height > 0)
				{
					updateUiResources();
					ImGuiIO& io = ImGui::GetIO();
					io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
					io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
					io.DeltaTime = static_cast<float>(std::clamp(elapsedSeconds, 1.0 / 1000.0, 0.25));
					ImGui::NewFrame();
				}
			}
		}

		void KLS_ImGui::frame(const double& elapsedSeconds)
		{
			(void)elapsedSeconds;

			if (!m_ImGuiCreated || !m_Renderer)
			{
				return;
			}

			KLS::core::KLS_Window* window = m_Application->getWindowManager().getWindowById(k_MainWindowId);
			int width = 0;
			int height = 0;
			if (window == nullptr || !window->getClientSize(width, height) || width <= 0 || height <= 0)
			{
				return;
			}

			ImGui::Render();
			KLS_ImGuiDrawPacket packet;

			if (m_Pipeline && m_FontResources)
			{
				std::string error;

				const auto resolver = [this](ImTextureID textureId)
					-> std::shared_ptr<const KLS::core::KLS_ResourceSetResource>
					{
						// Font atlas token
						if (textureId == reinterpret_cast<ImTextureID>(k_FontTextureToken))
						{
							return m_FontResources;
						}

						// Registered icon/UI tokens
						auto it = m_TextureResources.find(textureId);
						if (it != m_TextureResources.end())
						{
							return it->second;
						}

						return nullptr;
					};

				if (!packet.build(*ImGui::GetDrawData(), m_Pipeline, resolver,
					static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), error))
				{
					KLS_ERROR("Could not build the ImGui draw packet: {}", error);
				}
			}

			if (m_DrawPacketSystem) m_DrawPacketSystem->setPacket(std::move(packet));
		}

		void KLS_ImGui::postFrame(const double& elapsedSeconds)
		{}

		bool KLS_ImGui::createFontTexture()
		{
			auto assetmanager = m_Application->getAssetManager();
			auto derivedAssets = m_Application->getDerivedAssets();
			if (assetmanager == nullptr || derivedAssets == nullptr) return false;

			ImGuiIO& io = ImGui::GetIO();
			unsigned char* pixels = nullptr;
			int width = 0;
			int height = 0;
			io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
			if (pixels == nullptr || width <= 0 || height <= 0 || static_cast<std::size_t>(width) > std::numeric_limits<std::size_t>::max() / 4 / static_cast<std::size_t>(height))
			{
				KLS_ERROR("Dear ImGui did not produce a valid font atlas");
				return false;
			}

			KLS::core::KLS_Texture_CPU::KLS_Texture_CPU_Info info;
			info.m_Width = width;
			info.m_Height = height;
			info.m_Channels = 4;
			info.m_Format = KLS::core::KLS_TEXTURE_FORMAT::RGBA;
			info.m_DataType = KLS::core::KLS_TEXTURE_DATA_TYPE::UNORM8;
			info.m_ColorSpace = KLS::core::KLS_TEXTURE_COLOR_SPACE::LINEAR;
			info.m_RowPitch = static_cast<std::size_t>(width) * 4;
			info.m_SlicePitch = info.m_RowPitch * static_cast<std::size_t>(height);
			info.m_TextureData.assign(pixels, pixels + info.m_SlicePitch);

			auto fontAsset = std::make_shared<KLS::core::KLS_Texture_CPU>(assetmanager->allocateUuid());
			fontAsset->setName("KLS ImGui Font Atlas");
			if (!fontAsset->create(std::move(info))) return false;
			if (!assetmanager->registerRuntimeAsset(fontAsset).isValid()) return false;

			m_FontTextureGpuHandle = derivedAssets->request(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, { { KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, fontAsset->getUUID() } });
			auto registeredFont = assetmanager->findAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, fontAsset->getUUID());
			if (m_FontTextureGpuHandle.m_UUID == 0) return false;
			io.Fonts->SetTexID(reinterpret_cast<ImTextureID>(k_FontTextureToken));
			return true;
		}

		void KLS_ImGui::updateUiResources()
		{
			auto assetmanager = m_Application->getAssetManager();
			auto derivedAssets = m_Application->getDerivedAssets();
			auto driver = m_Application->getDriver();
			auto& windowmanager = m_Application->getWindowManager();
			if (assetmanager == nullptr || derivedAssets == nullptr || driver == nullptr) return;

			if (m_UiShaderGpuHandle.m_UUID == 0)
			{
				auto source = assetmanager->getAsset(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, m_UiShaderSourceHandle);
				if (source && source->isReady()) m_UiShaderGpuHandle = derivedAssets->request(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, { { KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER, m_UiShaderSourceHandle } });
			}

			auto texture = derivedAssets->find(KLS::core::KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU, m_FontTextureGpuHandle);
			if (texture)
			{
				if (texture->isReady())
				{
					m_FontTexture = std::dynamic_pointer_cast<const KLS::core::KLS_Texture_GPU>(texture);
				}
			}

			if (m_UiShaderGpuHandle.m_UUID != 0)
			{
				auto shader = derivedAssets->find(KLS::core::KLS_ASSET_TYPE::KLSAT_SHADER_GPU, m_UiShaderGpuHandle);
				if (shader)
				{
					if (shader->isReady())
					{
						m_UiShader = std::dynamic_pointer_cast<const KLS::core::KLS_Shader_GPU>(shader);
					}
				}
			}

			if (!m_FontTexture || !m_UiShader) return;

			const auto shaderSnapshot = m_UiShader->getSnapshot();
			if (shaderSnapshot == nullptr || shaderSnapshot->m_Stages.empty()) return;
			if (m_Pipeline && m_ShaderRevision == shaderSnapshot->m_SourceRevision && m_FontResources) return;

			if (m_FontResources)
			{
				(void)driver->releaseResourceSet(m_FontResources->getAssetId());
				m_FontResources.reset();
			}
			if (m_Pipeline)
			{
				(void)driver->releaseGraphicsPipeline(m_Pipeline->getAssetId());
				m_Pipeline.reset();
			}

			KLS::core::KLS_PipelineVariantDescription description;
			description.m_ShaderAsset = m_UiShaderSourceId;
			description.m_ShaderRevision = shaderSnapshot->m_SourceRevision;
			const std::uint32_t fragmentStage = KLS::core::KLS_ShaderStageMask(KLS::core::KLS_SHADER_STAGE::KLS_FRAGMENT);
			description.m_ResourceBindings.push_back({ 0, 0, KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE, 1, fragmentStage });
			description.m_ResourceBindings.push_back({ 0, 1, KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER, 1, fragmentStage });
			description.m_PushConstantSize = sizeof(float) * 4;
			description.m_PushConstantStageMask = KLS::core::KLS_ShaderStageMask(KLS::core::KLS_SHADER_STAGE::KLS_VERTEX);
			description.m_VertexBindings.push_back({ 0, 32, KLS::core::KLS_VERTEX_RATE::KLS_PER_VERTEX });
			description.m_VertexAttributes = {
				{ 0, 0, KLS::core::KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT2, 0 },
				{ 1, 0, KLS::core::KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT2, 8 },
				{ 2, 0, KLS::core::KLS_VERTEX_ELEMENT_FORMAT::KLS_FLOAT4, 16 }
			};
			description.m_ColorFormats = { KLS::core::KLS_RENDER_TARGET_FORMAT::KLS_BGRA8_SRGB };
			description.m_Topology = KLS::core::KLS_PIPELINE_TOPOLOGY::KLS_TRIANGLE_LIST;
			description.m_CullMode = KLS::core::KLS_PIPELINE_CULL_MODE::KLS_NONE;
			description.m_DepthMode = KLS::core::KLS_PIPELINE_DEPTH_MODE::KLS_DISABLED;
			description.m_BlendMode = KLS::core::KLS_PIPELINE_BLEND_MODE::KLS_ALPHA;

			std::vector<KLS::core::KLS_ShaderStageInterface> interfaces;
			std::vector<KLS::core::KLS_ShaderModuleBinding> modules;
			for (const auto& stage : shaderSnapshot->m_Stages)
			{
				if (!stage.m_Module || stage.m_EntryPoint.empty()) return;
				interfaces.push_back(stage.m_Interface);
				modules.push_back({ stage.m_Stage, stage.m_EntryPoint, stage.m_Module });
			}
			std::string error;
			if (!KLS::core::KLS_ValidatePipelineInterface(description, interfaces, error))
			{
				KLS_ERROR("ImGui shader interface is invalid: {}", error);
				return;
			}
			KLS::core::KLS_Window* window = windowmanager.getWindowById(k_MainWindowId);
			if (window == nullptr) return;
			m_Pipeline = driver->createGraphicsPipelineResource(window->getId(), description, modules);
			if (!m_Pipeline) return;

			KLS::core::KLS_ResourceBindingValue fontBinding;
			fontBinding.m_Set = 0;
			fontBinding.m_Binding = 0;
			fontBinding.m_Type = KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE;
			fontBinding.m_Texture = m_FontTexture;
			KLS::core::KLS_ResourceBindingValue samplerBinding;
			samplerBinding.m_Set = 0;
			samplerBinding.m_Binding = 1;
			samplerBinding.m_Type = KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER;
			const std::array<KLS::core::KLS_ResourceBindingValue, 2> bindings{ fontBinding, samplerBinding };
			m_FontResources = driver->createResourceSet(m_Pipeline, bindings);
			if (!m_FontResources)
			{
				(void)driver->releaseGraphicsPipeline(m_Pipeline->getAssetId());
				m_Pipeline.reset();
				return;
			}
			m_ShaderRevision = shaderSnapshot->m_SourceRevision;
		}

		ImTextureID KLS_ImGui::registerTextureResource(std::shared_ptr<const KLS::core::KLS_ResourceSetResource> resource)
		{
			if (!resource) return 0;
			const ImTextureID token = reinterpret_cast<ImTextureID>(m_NextTextureToken.fetch_add(1));
			m_TextureResources[token] = std::move(resource);
			return token;
		}

		ImTextureID KLS_ImGui::registerTexture(const std::shared_ptr<const KLS::core::KLS_Texture_GPU>& texture)
		{
			if (!texture || !m_Pipeline || !m_Application || !m_Application->getDriver()) return 0;

			// Cached?
			auto cit = m_TextureTokenCache.find(texture->getUUID());
			if (cit != m_TextureTokenCache.end()) return cit->second;

			auto driver = m_Application->getDriver();

			// Create a resource set for this texture, using the same binding shape as the font:
			// set 0, binding 0 = sampled image; set 0, binding 1 = sampler.
			KLS::core::KLS_ResourceBindingValue imageBinding;
			imageBinding.m_Set = 0;
			imageBinding.m_Binding = 0;
			imageBinding.m_Type = KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLED_IMAGE;
			imageBinding.m_Texture = texture;

			KLS::core::KLS_ResourceBindingValue samplerBinding;
			samplerBinding.m_Set = 0;
			samplerBinding.m_Binding = 1;
			samplerBinding.m_Type = KLS::core::KLS_RESOURCE_BINDING_TYPE::KLS_SAMPLER;

			const std::array<KLS::core::KLS_ResourceBindingValue, 2> bindings{ imageBinding, samplerBinding };
			auto resources = driver->createResourceSet(m_Pipeline, bindings);
			if (!resources) return 0;

			const ImTextureID token = registerTextureResource(resources);
			if (token != 0) m_TextureTokenCache[texture->getUUID()] = token;
			return token;
		}

		void KLS_ImGui::unregisterTextureResource(ImTextureID token)
		{
			if (token == 0)
			{
				return;
			}

			auto it = m_TextureResources.find(token);
			if (it == m_TextureResources.end())
			{
				// Already unregistered, or never registered. Nothing to do.
				return;
			}

			// Release the GPU resource set through the driver, mirroring the font-atlas
			// cleanup in KLS_ImGui::cleanup().
			if (m_Application != nullptr && m_Application->getDriver() != nullptr && it->second != nullptr)
			{
				(void)m_Application->getDriver()->releaseResourceSet(it->second->getAssetId());
			}

			m_TextureResources.erase(it);

			// Remove any texture→token cache entries that referenced this token.
			// m_TextureTokenCache is keyed by KLS_UUID (the GPU texture's UUID) and
			// stores the ImTextureID token.
			for (auto cacheIt = m_TextureTokenCache.begin(); cacheIt != m_TextureTokenCache.end(); )
			{
				if (cacheIt->second == token)
				{
					cacheIt = m_TextureTokenCache.erase(cacheIt);
				}
				else
				{
					++cacheIt;
				}
			}
		}

		void KLS_ImGui::feedInput(const KLS_Event& e)
		{
			m_Input.handleEvent(e);
			/*
			KLS::core::KLS_WindowEvent event;
			switch (e.EventType)
			{
			case KLS_EVT_MOUSE:
			{
				event.m_WindowId = e.FromID;
				event.m_MouseX = e.Mouse.X;
				event.m_MouseY = e.Mouse.Y;
				event.m_MouseWheelDelta = e.Mouse.Wheel;
	
				switch (e.Mouse.EventType)
				{
				case KLS_EVT_MOUSE_MOVED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_MOVE;
					event.m_MouseButton = KLS_MOUSE_BUTTON::NONE;
					break;
				case KLS_EVT_LMOUSE_PRESSED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN;
					event.m_MouseButton = KLS_MOUSE_BUTTON::LEFT;
					break;
				case KLS_EVT_MMOUSE_PRESSED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN;
					event.m_MouseButton = KLS_MOUSE_BUTTON::MIDDLE;
					break;
				case KLS_EVT_RMOUSE_PRESSED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_DOWN;
					event.m_MouseButton = KLS_MOUSE_BUTTON::RIGHT;
					break;
				case KLS_EVT_LMOUSE_RELEASED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_UP;
					event.m_MouseButton = KLS_MOUSE_BUTTON::LEFT;
					break;
				case KLS_EVT_MMOUSE_RELEASED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_UP;
					event.m_MouseButton = KLS_MOUSE_BUTTON::MIDDLE;
					break;
				case KLS_EVT_RMOUSE_RELEASED:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_BUTTON_UP;
					event.m_MouseButton = KLS_MOUSE_BUTTON::RIGHT;
					break;
				case KLS_EVT_MOUSE_WHEEL:
					event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::MOUSE_WHEEL;
					event.m_MouseButton = KLS_MOUSE_BUTTON::NONE;
					event.m_MouseWheelDelta = e.Mouse.Wheel;
					break;
				}
			} break;
			case KLS_EVT_KEYBOARD:
			{
				event.m_Type = KLS::core::KLS_WINDOW_EVENT_TYPE::KEY_DOWN;
				event.m_KeyCode = (KLS_KEYCODE)e.Keyboard.Key;
			} break;

			default: return;
			}
			m_Input.handleEvent(event);
			*/
		}



	} // namespace core
} // namespace KLS


