#pragma once

#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <imgui.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace KLS
{
	namespace core
	{
		// Owns copied ImGui data until the corresponding frame-graph pass executes.
		class KLS_AOE_ImGuiDrawPacket final
		{
		public:
			using TextureResolver = std::function<std::shared_ptr<const KLS::core::KLS_ResourceSetResource>(ImTextureID)>;

			bool build(const ImDrawData& drawData, std::shared_ptr<const KLS::core::KLS_GraphicsPipelineResource> pipeline,
				const TextureResolver& resolveTexture, std::uint32_t framebufferWidth,
				std::uint32_t framebufferHeight, std::string& error);
			KLS::core::KLS_IndexedGeometryDrawCommand getCommand() const noexcept;
			bool empty() const noexcept { return m_DrawCalls.empty(); }

		private:
			struct Vertex
			{
				float m_Position[2]{};
				float m_UV[2]{};
				float m_Color[4]{};
			};
			std::shared_ptr<const KLS::core::KLS_GraphicsPipelineResource> m_Pipeline;
			std::vector<std::shared_ptr<const KLS::core::KLS_ResourceSetResource>> m_ResourceOwners;
			std::vector<Vertex> m_Vertices;
			std::vector<std::uint32_t> m_Indices;
			std::vector<KLS::core::KLS_IndexedDrawCall> m_DrawCalls;
			std::array<float, 4> m_Projection{};
		};

	} // namespace core
} // namespace KLS
