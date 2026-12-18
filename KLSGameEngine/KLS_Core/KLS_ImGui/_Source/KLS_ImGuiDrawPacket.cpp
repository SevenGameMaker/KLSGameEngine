#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiDrawPacket.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace KLS
{
	namespace core
	{
		bool KLS_AOE_ImGuiDrawPacket::build(const ImDrawData& drawData,
			std::shared_ptr<const KLS::core::KLS_GraphicsPipelineResource> pipeline, const TextureResolver& resolveTexture,
			std::uint32_t framebufferWidth, std::uint32_t framebufferHeight, std::string& error)
		{
			error.clear();
			m_Pipeline.reset();
			m_ResourceOwners.clear();
			m_Vertices.clear();
			m_Indices.clear();
			m_DrawCalls.clear();
			m_Projection = {};
			const auto fail = [&]()
				{
					m_Pipeline.reset();
					m_ResourceOwners.clear();
					m_Vertices.clear();
					m_Indices.clear();
					m_DrawCalls.clear();
					m_Projection = {};
					return false;
				};
			if (pipeline == nullptr || !resolveTexture || framebufferWidth == 0 || framebufferHeight == 0 ||
				framebufferWidth > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
				framebufferHeight > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
				drawData.DisplaySize.x <= 0.0f || drawData.DisplaySize.y <= 0.0f ||
				drawData.FramebufferScale.x <= 0.0f || drawData.FramebufferScale.y <= 0.0f)
			{
				error = "ImGui draw conversion requires a pipeline, texture resolver, and positive display/framebuffer dimensions";
				return false;
			}
			if (drawData.TotalVtxCount < 0 || drawData.TotalIdxCount < 0 || drawData.CmdListsCount < 0 ||
				static_cast<std::uint64_t>(drawData.TotalVtxCount) > std::numeric_limits<std::uint32_t>::max() ||
				static_cast<std::uint64_t>(drawData.TotalIdxCount) > std::numeric_limits<std::uint32_t>::max())
			{
				error = "ImGui draw data exceeds the engine's indexed geometry limits";
				return false;
			}

			m_Pipeline = std::move(pipeline);
			m_Vertices.reserve(static_cast<std::size_t>(drawData.TotalVtxCount));
			m_Indices.reserve(static_cast<std::size_t>(drawData.TotalIdxCount));
			m_DrawCalls.reserve(static_cast<std::size_t>(drawData.CmdListsCount) * 8);
			const float scaleX = 2.0f / drawData.DisplaySize.x;
			const float scaleY = 2.0f / drawData.DisplaySize.y;
			m_Projection = { scaleX, scaleY, -1.0f - drawData.DisplayPos.x * scaleX, -1.0f - drawData.DisplayPos.y * scaleY };

			for (int listIndex = 0; listIndex < drawData.CmdListsCount; ++listIndex)
			{
				const ImDrawList* list = drawData.CmdLists[listIndex];
				if (list == nullptr) { error = "ImGui draw data contains a null command list"; return fail(); }
				const std::size_t baseVertex = m_Vertices.size();
				const std::size_t baseIndex = m_Indices.size();
				for (const ImDrawVert& source : list->VtxBuffer)
				{
					Vertex vertex{};
					vertex.m_Position[0] = source.pos.x;
					vertex.m_Position[1] = source.pos.y;
					vertex.m_UV[0] = source.uv.x;
					vertex.m_UV[1] = source.uv.y;
					vertex.m_Color[0] = static_cast<float>((source.col >> IM_COL32_R_SHIFT) & 0xff) / 255.0f;
					vertex.m_Color[1] = static_cast<float>((source.col >> IM_COL32_G_SHIFT) & 0xff) / 255.0f;
					vertex.m_Color[2] = static_cast<float>((source.col >> IM_COL32_B_SHIFT) & 0xff) / 255.0f;
					vertex.m_Color[3] = static_cast<float>((source.col >> IM_COL32_A_SHIFT) & 0xff) / 255.0f;
					m_Vertices.push_back(vertex);
				}
				for (const ImDrawIdx index : list->IdxBuffer) m_Indices.push_back(static_cast<std::uint32_t>(index));

				for (const ImDrawCmd& source : list->CmdBuffer)
				{
					if (source.UserCallback != nullptr)
					{
						if (source.UserCallback == ImDrawCallback_ResetRenderState) continue;
						error = "Custom ImGui draw callbacks are not supported by the frame-graph adapter";
						return fail();
					}
					if (source.ElemCount == 0) continue;
					if (source.IdxOffset > static_cast<unsigned int>(list->IdxBuffer.Size) ||
						source.ElemCount > static_cast<unsigned int>(list->IdxBuffer.Size) - source.IdxOffset ||
						source.VtxOffset > static_cast<unsigned int>(list->VtxBuffer.Size))
					{
						error = "ImGui draw command indexes outside its command list";
						return fail();
					}
					const std::size_t commandIndexEnd = static_cast<std::size_t>(source.IdxOffset) + source.ElemCount;
					for (std::size_t commandIndex = source.IdxOffset; commandIndex < commandIndexEnd; ++commandIndex)
					{
						const std::uint64_t vertex = static_cast<std::uint64_t>(list->IdxBuffer[static_cast<int>(commandIndex)]) + source.VtxOffset;
						if (vertex >= static_cast<std::uint64_t>(list->VtxBuffer.Size))
						{
							error = "ImGui draw command references a vertex outside its command list";
							return fail();
						}
					}
					const std::size_t firstIndex = baseIndex + source.IdxOffset;
					const std::size_t firstVertex = baseVertex + source.VtxOffset;
					if (firstIndex > std::numeric_limits<std::uint32_t>::max() || firstVertex > std::numeric_limits<std::int32_t>::max())
					{
						error = "ImGui draw command offset exceeds the engine's indexed geometry limits";
						return fail();
					}
					const ImVec2 clipMin((source.ClipRect.x - drawData.DisplayPos.x) * drawData.FramebufferScale.x,
						(source.ClipRect.y - drawData.DisplayPos.y) * drawData.FramebufferScale.y);
					const ImVec2 clipMax((source.ClipRect.z - drawData.DisplayPos.x) * drawData.FramebufferScale.x,
						(source.ClipRect.w - drawData.DisplayPos.y) * drawData.FramebufferScale.y);
					if (!std::isfinite(clipMin.x) || !std::isfinite(clipMin.y) || !std::isfinite(clipMax.x) || !std::isfinite(clipMax.y))
					{
						error = "ImGui draw command has a non-finite clip rectangle";
						return fail();
					}
					const float clippedX0 = (std::clamp)(clipMin.x, 0.0f, static_cast<float>(framebufferWidth));
					const float clippedY0 = (std::clamp)(clipMin.y, 0.0f, static_cast<float>(framebufferHeight));
					const float clippedX1 = (std::clamp)(clipMax.x, 0.0f, static_cast<float>(framebufferWidth));
					const float clippedY1 = (std::clamp)(clipMax.y, 0.0f, static_cast<float>(framebufferHeight));
					const int x0 = static_cast<int>(std::floor(clippedX0));
					const int y0 = static_cast<int>(std::floor(clippedY0));
					const int x1 = static_cast<int>(std::ceil(clippedX1));
					const int y1 = static_cast<int>(std::ceil(clippedY1));
					if (x1 <= x0 || y1 <= y0) continue;

					auto resources = resolveTexture(source.TextureId);
					if (!resources)
					{
						error = "ImGui texture ID could not be resolved to an engine resource set";
						return fail();
					}
					KLS::core::KLS_IndexedDrawCall draw{};
					draw.m_Resources = resources.get();
					draw.m_IndexCount = source.ElemCount;
					draw.m_FirstIndex = static_cast<std::uint32_t>(firstIndex);
					draw.m_VertexOffset = static_cast<std::int32_t>(firstVertex);
					draw.m_UseScissor = true;
					draw.m_ScissorX = static_cast<std::uint32_t>(x0);
					draw.m_ScissorY = static_cast<std::uint32_t>(y0);
					draw.m_ScissorWidth = static_cast<std::uint32_t>(x1 - x0);
					draw.m_ScissorHeight = static_cast<std::uint32_t>(y1 - y0);
					m_DrawCalls.push_back(draw);
					m_ResourceOwners.push_back(std::move(resources));
				}
			}
			return true;
		}

		KLS::core::KLS_IndexedGeometryDrawCommand KLS_AOE_ImGuiDrawPacket::getCommand() const noexcept
		{
			return { m_Pipeline.get(), std::as_bytes(std::span<const Vertex>(m_Vertices)), static_cast<std::uint32_t>(sizeof(Vertex)),
				m_Indices, m_DrawCalls, std::as_bytes(std::span<const float>(m_Projection)) };
		}

	} // namespace core
} // namespace KLS
