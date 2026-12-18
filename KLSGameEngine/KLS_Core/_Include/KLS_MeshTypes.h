#pragma once
// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>
//#include <glm/glm.hpp>
#include <cstdint>
#include <limits>

namespace KLS
{
	namespace core
	{
        inline constexpr std::uint32_t KLS_MESH_ALL_SUBMESHES = std::numeric_limits<std::uint32_t>::max();

		struct KLS_Vertex
		{
			glm::vec3 m_Position;
			glm::vec3 m_Normal;
			glm::vec2 m_UV;
			glm::vec4 m_Tangent;
		};

		struct KLS_MeshDescription
		{
			std::uint32_t m_VertexCount = 0;
			std::uint32_t m_IndexCount = 0;
			std::uint32_t m_SubMeshCount = 0;
			std::uint32_t m_VertexStride = sizeof(KLS_Vertex);
		};

		struct KLS_MeshUploadDescription
		{
			std::uint32_t m_VertexCount = 0;
			std::uint32_t m_IndexCount = 0;
			std::uint32_t m_SubMeshCount = 0;
			std::uint32_t m_VertexStride = 0;
		};

		struct KLS_MeshLOD
		{
			uint32_t m_IndexOffset = 0;
			uint32_t m_IndexCount = 0;
		};

		struct KLS_SubMesh
		{
			std::vector<KLS_MeshLOD> m_LODs;
		};
	}
}
