#pragma once

#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiInput.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiRenderer.h>
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacketSystem.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Shader_GPU.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>
#include <KLS_Core/_Include/KLS_Event.h>
#include <memory>
#include <cstdint>

namespace KLS
{
	namespace core
	{
		// TODO this is a hack, we need multiple windows supported in the engine, and then we can remove this constant
		static constexpr KLS::core::KLS_WindowId k_MainWindowId = 1;
		class KLS_Application;

		class KLS_ImGui
		{
		private:
			KLS::core::KLS_Application* m_Application = nullptr;

			static constexpr std::uintptr_t k_FontTextureToken = 1;
			KLS_ImGuiInput m_Input;
			std::shared_ptr<KLS_ImGuiRenderer> m_Renderer;
            std::shared_ptr<KLS_ImGuiDrawPacketSystem> m_DrawPacketSystem;
			std::shared_ptr<KLS::core::KLS_GraphicsPipelineResource> m_Pipeline;
			std::shared_ptr<KLS::core::KLS_ResourceSetResource> m_FontResources;
			std::shared_ptr<const KLS::core::KLS_Texture_GPU> m_FontTexture;
			std::shared_ptr<const KLS::core::KLS_Shader_GPU> m_UiShader;
			KLS::core::KLS_UUID m_FontTextureGpuHandle = 0;
			KLS::core::KLS_UUID m_UiShaderSourceHandle = 0;
			KLS::core::KLS_UUID m_UiShaderGpuHandle = 0;
			KLS::core::KLS_AssetId m_UiShaderSourceId = {};
			std::uint64_t m_ShaderRevision = 0;
			bool m_ImGuiCreated = false;

		public:
			// Registers a resource set for an ImGui texture token. Returns a unique
			// ImTextureID that the resolver in frame() can resolve. Call once per texture.
			ImTextureID registerTextureResource(std::shared_ptr<const KLS::core::KLS_ResourceSetResource> resource);

			// Releases a previously registered token. Idempotent.
			void unregisterTextureResource(ImTextureID token);

			// Optional convenience: given an engine KLS_Texture_GPU and a pipeline (e.g. m_Pipeline),
			// create a resource set for it, register it, and return the token. Caches internally
			// by texture UUID; returns 0 if the texture has no descriptor set yet.
			ImTextureID registerTexture(const std::shared_ptr<const KLS::core::KLS_Texture_GPU>& texture);

		private:
			std::unordered_map<ImTextureID, std::shared_ptr<const KLS::core::KLS_ResourceSetResource>> m_TextureResources;
			std::unordered_map<KLS_UUID, ImTextureID> m_TextureTokenCache;
			std::atomic<std::uintptr_t> m_NextTextureToken{ 100 };  // font token is separate; start above i

		public:
			bool createFontTexture();
			void updateUiResources();
			void feedInput(const KLS_Event& e);

		public:
			KLS_ImGui();
			~KLS_ImGui();

			virtual void initalize();
			virtual bool create(KLS::core::KLS_Application* app);
			virtual bool postCreate();
			virtual bool cleanup();

			virtual void preFrame(const double& elapsedSeconds);
			virtual void frame(const double& elapsedSeconds);
			virtual void postFrame(const double& elapsedSeconds);
		};

	} // namespace core
} // namespace KLS