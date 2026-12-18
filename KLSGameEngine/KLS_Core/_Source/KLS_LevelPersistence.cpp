#include <KLS_Core/_Include/KLS_Level.h>
#include <KLS_Core/_Include/KLS_Application.h>
#include <KLS_Core/KLS_ECS/_Include/KLS_ECSComponents.h>
#include <KLS_Core/_Include/KLS_Logger.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace KLS::core
{
	namespace
	{
		constexpr std::uint32_t k_FileVersion = 1;
		constexpr std::uint64_t k_MaxEntities = 1'000'000;
		constexpr std::uint32_t k_MaxComponents = 128;
		constexpr std::uint32_t k_MaxFields = 128;
		constexpr std::uint32_t k_MaxElements = 4096;
		constexpr std::uintmax_t k_MaxFileSize = 256ull * 1024ull * 1024ull;

		bool isValidUtf8(std::string_view text)
		{
			const auto* bytes = reinterpret_cast<const unsigned char*>(text.data());
			std::size_t index = 0;
			while (index < text.size())
			{
				const unsigned char lead = bytes[index++];
				if (lead <= 0x7f) continue;
				std::uint32_t codePoint = 0;
				std::size_t continuationCount = 0;
				if (lead >= 0xc2 && lead <= 0xdf) { codePoint = lead & 0x1f; continuationCount = 1; }
				else if (lead >= 0xe0 && lead <= 0xef) { codePoint = lead & 0x0f; continuationCount = 2; }
				else if (lead >= 0xf0 && lead <= 0xf4) { codePoint = lead & 0x07; continuationCount = 3; }
				else return false;
				if (continuationCount > text.size() - index) return false;
				for (std::size_t continuation = 0; continuation < continuationCount; ++continuation)
				{
					const unsigned char byte = bytes[index++];
					if ((byte & 0xc0) != 0x80) return false;
					codePoint = (codePoint << 6) | (byte & 0x3f);
				}
				if ((continuationCount == 1 && codePoint < 0x80) ||
					(continuationCount == 2 && codePoint < 0x800) ||
					(continuationCount == 3 && codePoint < 0x10000) ||
					(codePoint >= 0xd800 && codePoint <= 0xdfff) || codePoint > 0x10ffff) return false;
			}
			return true;
		}

		struct ComponentData { std::string m_Name; std::uint32_t m_Version = 0; std::vector<KLS_ECSFieldInfo> m_Fields; };
		struct EntityData { std::string m_Name; std::vector<ComponentData> m_Components; };
		struct LevelData { std::string m_Name; std::vector<EntityData> m_Entities; };

		const char* kindName(KLS_ECSFieldKind kind)
		{
			switch (kind)
			{
			case KLS_ECSFieldKind::Float32: return "F32";
			case KLS_ECSFieldKind::UInt32: return "U32";
			case KLS_ECSFieldKind::UInt64: return "U64";
			default: return nullptr;
			}
		}

		bool parseKind(const std::string& text, KLS_ECSFieldKind& kind)
		{
			if (text == "F32") { kind = KLS_ECSFieldKind::Float32; return true; }
			if (text == "U32") { kind = KLS_ECSFieldKind::UInt32; return true; }
			if (text == "U64") { kind = KLS_ECSFieldKind::UInt64; return true; }
			return false;
		}

		template<typename T>
		bool encodeNumber(T number, std::string& text)
		{
			if constexpr (std::is_same_v<T, float>) { if (!std::isfinite(number)) return false; }
			std::array<char, 64> buffer{};
			std::to_chars_result result;
			if constexpr (std::is_same_v<T, float>)
				result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number, std::chars_format::general, std::numeric_limits<float>::max_digits10);
			else
				result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), number);
			if (result.ec != std::errc{}) return false;
			text.assign(buffer.data(), result.ptr);
			return true;
		}

		template<typename T>
		bool decodeNumber(const std::string& text, T& number)
		{
			const auto* begin = text.data();
			const auto* end = begin + text.size();
			std::from_chars_result result;
			if constexpr (std::is_same_v<T, float>)
			{
				result = std::from_chars(begin, end, number, std::chars_format::general);
				return result.ec == std::errc{} && result.ptr == end && std::isfinite(number);
			}
			else
			{
				result = std::from_chars(begin, end, number, 10);
				return result.ec == std::errc{} && result.ptr == end;
			}
		}

		bool captureReflected(const KLS_ECSWorld& world, KLS_Entity entity, std::string_view name,
			ComponentData& component, std::string& error)
		{
			KLS_ECSComponentStorage storage;
			if (!world.getReflectedComponentStorage(entity, name, storage))
				{ error = "Component has no registered stable reflection schema"; return false; }
			component.m_Name = storage.m_Name;
			if (!isValidUtf8(component.m_Name)) { error = "Component reflection name is not valid UTF-8"; return false; }
			component.m_Version = storage.m_Version;
			for (const auto& descriptor : storage.m_Fields)
			{
				if (!descriptor.m_Persisted) continue;
				if (!isValidUtf8(descriptor.m_Name)) { error = "Component reflection field name is not valid UTF-8"; return false; }
				if (kindName(descriptor.m_Kind) == nullptr) { error = "Unsupported reflected field kind"; return false; }
				const std::size_t size = descriptor.m_Kind == KLS_ECSFieldKind::Float32 ? sizeof(float) :
					descriptor.m_Kind == KLS_ECSFieldKind::UInt32 ? sizeof(std::uint32_t) : sizeof(std::uint64_t);
				if (descriptor.m_Offset > storage.m_Data.size() || descriptor.m_Count > (storage.m_Data.size() - descriptor.m_Offset) / size)
					{ error = "Reflected field layout exceeds component storage"; return false; }
				KLS_ECSFieldInfo field;
				field.m_Name.assign(descriptor.m_Name);
				field.m_Kind = descriptor.m_Kind;
				field.m_Values.reserve(descriptor.m_Count);
				for (std::uint32_t i = 0; i < descriptor.m_Count; ++i)
				{
					const auto* address = storage.m_Data.data() + descriptor.m_Offset + i * size;
					std::string encoded;
					if (descriptor.m_Kind == KLS_ECSFieldKind::Float32)
					{
						float number = 0.0f; std::memcpy(&number, address, size);
						if (!encodeNumber(number, encoded)) { error = "Cannot serialize non-finite float"; return false; }
					}
					else if (descriptor.m_Kind == KLS_ECSFieldKind::UInt32)
					{
						std::uint32_t number = 0; std::memcpy(&number, address, size);
						if (!encodeNumber(number, encoded)) { error = "Cannot serialize uint32 field"; return false; }
					}
					else
					{
						std::uint64_t number = 0; std::memcpy(&number, address, size);
						if (!encodeNumber(number, encoded)) { error = "Cannot serialize uint64 field"; return false; }
					}
					field.m_Values.push_back(std::move(encoded));
				}
				component.m_Fields.push_back(std::move(field));
			}
			return true;
		}

		bool restoreReflected(KLS_ECSWorld& world, KLS_Entity entity, const ComponentData& component, std::string& error)
		{
			KLS_ECSComponentStorage storage;
			if (!world.initializeReflectedComponentStorage(component.m_Name, storage))
				{ error = "Unsupported component reflection schema '" + component.m_Name + "'"; return false; }
			if (component.m_Version != storage.m_Version) { error = "Unsupported component schema version"; return false; }
			std::size_t index = 0;
			for (const auto& descriptor : storage.m_Fields)
			{
				if (!descriptor.m_Persisted) continue;
				const std::size_t fieldSize = descriptor.m_Kind == KLS_ECSFieldKind::Float32 ? sizeof(float) :
					descriptor.m_Kind == KLS_ECSFieldKind::UInt32 ? sizeof(std::uint32_t) : sizeof(std::uint64_t);
				if (descriptor.m_Offset > storage.m_Data.size() ||
					descriptor.m_Count > (storage.m_Data.size() - descriptor.m_Offset) / fieldSize)
					{ error = "Reflected field layout exceeds component storage"; return false; }
				if (index >= component.m_Fields.size()) { error = "Missing serialized component field"; return false; }
				const auto& field = component.m_Fields[index++];
				if (field.m_Name != descriptor.m_Name || field.m_Kind != descriptor.m_Kind || field.m_Values.size() != descriptor.m_Count)
					{ error = "Component field schema mismatch for '" + component.m_Name + "'"; return false; }
				const std::size_t size = descriptor.m_Kind == KLS_ECSFieldKind::Float32 ? sizeof(float) :
					descriptor.m_Kind == KLS_ECSFieldKind::UInt32 ? sizeof(std::uint32_t) : sizeof(std::uint64_t);
				auto* address = storage.m_Data.data() + descriptor.m_Offset;
				for (std::uint32_t i = 0; i < descriptor.m_Count; ++i)
				{
					const auto& encoded = field.m_Values[i];
					if (descriptor.m_Kind == KLS_ECSFieldKind::Float32)
					{
						float number = 0.0f; if (!decodeNumber(encoded, number)) { error = "Invalid finite float"; return false; }
						std::memcpy(address + i * size, &number, size);
					}
					else if (descriptor.m_Kind == KLS_ECSFieldKind::UInt32)
					{
						std::uint32_t number = 0; if (!decodeNumber(encoded, number)) { error = "Invalid uint32"; return false; }
						std::memcpy(address + i * size, &number, size);
					}
					else
					{
						std::uint64_t number = 0; if (!decodeNumber(encoded, number)) { error = "Invalid uint64"; return false; }
						std::memcpy(address + i * size, &number, size);
					}
				}
				if (descriptor.m_Normalize)
				{
					double lengthSquared = 0.0;
					for (std::uint32_t i = 0; i < descriptor.m_Count; ++i)
					{
						float number = 0.0f; std::memcpy(&number, address + i * sizeof(float), sizeof(float));
						lengthSquared += static_cast<double>(number) * number;
					}
					if (!(lengthSquared > 1.0e-12) || !std::isfinite(lengthSquared)) { error = "Invalid normalized component field"; return false; }
					const float inverse = static_cast<float>(1.0 / std::sqrt(lengthSquared));
					for (std::uint32_t i = 0; i < descriptor.m_Count; ++i)
					{
						float number = 0.0f; std::memcpy(&number, address + i * sizeof(float), sizeof(float));
						number *= inverse; std::memcpy(address + i * sizeof(float), &number, sizeof(float));
					}
				}
			}
			if (index != component.m_Fields.size()) { error = "Unexpected extra component field"; return false; }
			if (!world.setReflectedComponentStorage(entity, storage))
				{ error = "Could not attach component '" + component.m_Name + "'"; return false; }
			return true;
		}

		bool validateAssetReference(KLS_Application* app, KLS_AssetId id, KLS_ASSET_TYPE expectedType,
			const char* label, std::string& error)
		{
			if (!id.isValid()) return true;
			auto* assets = app != nullptr ? app->getAssetManager() : nullptr;
			if (assets == nullptr)
			{
				error = "Cannot verify persistent " + std::string(label) + " AssetId";
				return false;
			}
			const auto diagnostic = assets->getAssetDiagnostic(id);
			if (!diagnostic.m_Known || !diagnostic.m_Persistent || diagnostic.m_Type != expectedType)
			{
				error = "Cannot use non-catalog or type-mismatched " + std::string(label) +
					" AssetId " + id.toString();
				return false;
			}
			return true;
		}

		bool validateEntityAssetReferences(KLS_Application* app, const KLS_ECSWorld& world,
			KLS_Entity entity, std::string_view reflectionName, std::string& error)
		{
			if (reflectionName == KLS_ECSComponentReflection<KLSC_Mesh>::name())
			{
				KLSC_Mesh mesh;
				if (!world.getComponent(entity, mesh)) { error = "Could not read mesh asset references"; return false; }
				if (!validateAssetReference(app, mesh.m_MeshAsset, KLS_ASSET_TYPE::KLSAT_MESH_CPU, "mesh", error) ||
					!validateAssetReference(app, mesh.m_MaterialAsset, KLS_ASSET_TYPE::KLSAT_MATERIAL, "material", error)) return false;
				for (const auto id : mesh.m_SubMeshMaterials)
					if (!validateAssetReference(app, id, KLS_ASSET_TYPE::KLSAT_MATERIAL, "submesh material", error)) return false;
			}
			else if (reflectionName == KLS_ECSComponentReflection<KLSC_Terrain>::name())
			{
				KLSC_Terrain terrain;
				if (!world.getComponent(entity, terrain)) { error = "Could not read terrain asset references"; return false; }
				if (!validateAssetReference(app, terrain.m_HeightmapAsset, KLS_ASSET_TYPE::KLSAT_TEXTURE_CPU, "terrain heightmap", error) ||
					!validateAssetReference(app, terrain.m_MaterialAsset, KLS_ASSET_TYPE::KLSAT_MATERIAL, "terrain material", error)) return false;
			}
			return true;
		}

		bool writeFileAtomically(const std::filesystem::path& path, const LevelData& level, std::string& error)
		{
			for (const auto& entity : level.m_Entities)
				for (const auto& component : entity.m_Components)
					for (const auto& field : component.m_Fields)
						if (kindName(field.m_Kind) == nullptr) { error = "Unsupported reflected field kind"; return false; }
			std::error_code ec;
			if (!path.parent_path().empty())
			{
				std::filesystem::create_directories(path.parent_path(), ec);
				if (ec) { error = "Could not create level directory: " + ec.message(); return false; }
			}
			auto temporary = path;
			temporary += ".tmp";
			{
				std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
				if (!output) { error = "Could not open temporary level file"; return false; }
				output.imbue(std::locale::classic());
				output << "KLS_LEVEL " << k_FileVersion << '\n'
					<< "name " << std::quoted(level.m_Name) << '\n'
					<< "entities " << level.m_Entities.size() << '\n';
				for (const auto& entity : level.m_Entities)
				{
					output << "entity " << std::quoted(entity.m_Name) << ' ' << entity.m_Components.size() << '\n';
					for (const auto& component : entity.m_Components)
					{
						output << "component " << std::quoted(component.m_Name) << ' ' << component.m_Version << ' '
							<< component.m_Fields.size() << '\n';
						for (const auto& field : component.m_Fields)
						{
							const char* kind = kindName(field.m_Kind);
							output << "field " << std::quoted(field.m_Name) << ' ' << kind << ' ' << field.m_Values.size();
							for (const auto& value : field.m_Values) output << ' ' << std::quoted(value);
							output << '\n';
						}
					}
				}
				output << "end\n";
				output.flush();
				const auto outputPosition = output.tellp();
				if (!output.good() || outputPosition == std::streampos(-1) ||
					static_cast<std::streamoff>(outputPosition) > static_cast<std::streamoff>(k_MaxFileSize))
				{
					error = "Could not write complete level file or snapshot exceeds the 256 MiB limit";
					output.close();
					std::filesystem::remove(temporary, ec);
					return false;
				}
			}
#ifdef _WIN32
			if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			{
				error = "Could not replace level file (Windows error " + std::to_string(GetLastError()) + ")";
				std::filesystem::remove(temporary, ec);
				return false;
			}
#else
			std::filesystem::rename(temporary, path, ec);
			if (ec)
			{
				error = "Could not replace level file: " + ec.message();
				std::filesystem::remove(temporary, ec);
				return false;
			}
#endif
			return true;
		}

		bool readFile(const std::filesystem::path& path, LevelData& level, std::string& error)
		{
			std::error_code sizeError;
			const auto fileSize = std::filesystem::file_size(path, sizeError);
			if (sizeError || fileSize > k_MaxFileSize) { error = "Level file is missing or exceeds the 256 MiB limit"; return false; }
			std::ifstream input(path, std::ios::binary);
			if (!input) { error = "Could not open level file"; return false; }
			input.imbue(std::locale::classic());
			std::string token;
			std::uint32_t version = 0;
			std::uint64_t entityCount = 0;
			LevelData candidate;
			if (!(input >> token >> version) || token != "KLS_LEVEL" || version != k_FileVersion)
				{ error = "Invalid or unsupported level file header"; return false; }
			if (!(input >> token >> std::quoted(candidate.m_Name)) || token != "name" || candidate.m_Name.empty())
				{ error = "Invalid level name"; return false; }
			if (!isValidUtf8(candidate.m_Name)) { error = "Level name is not valid UTF-8"; return false; }
			if (!(input >> token >> entityCount) || token != "entities" || entityCount > k_MaxEntities)
				{ error = "Invalid level entity count"; return false; }
			candidate.m_Entities.reserve(static_cast<std::size_t>(entityCount));
			for (std::uint64_t i = 0; i < entityCount; ++i)
			{
				EntityData entity;
				std::uint32_t componentCount = 0;
				if (!(input >> token >> std::quoted(entity.m_Name) >> componentCount) || token != "entity" || entity.m_Name.empty())
					{ error = "Invalid entity record"; return false; }
				if (!isValidUtf8(entity.m_Name)) { error = "Entity name is not valid UTF-8"; return false; }
				if (componentCount > k_MaxComponents) { error = "Entity component count exceeds the limit"; return false; }
				entity.m_Components.reserve(componentCount);
				for (std::uint32_t c = 0; c < componentCount; ++c)
				{
					ComponentData component;
					std::uint32_t fieldCount = 0;
					if (!(input >> token >> std::quoted(component.m_Name) >> component.m_Version >> fieldCount) ||
						token != "component" || component.m_Name.empty())
						{ error = "Invalid component record"; return false; }
					if (!isValidUtf8(component.m_Name)) { error = "Component name is not valid UTF-8"; return false; }
					if (fieldCount > k_MaxFields) { error = "Component field count exceeds the limit"; return false; }
					if (std::any_of(entity.m_Components.begin(), entity.m_Components.end(), [&component](const auto& item) { return item.m_Name == component.m_Name; }))
						{ error = "Duplicate component in entity record"; return false; }
					component.m_Fields.reserve(fieldCount);
					for (std::uint32_t f = 0; f < fieldCount; ++f)
					{
						KLS_ECSFieldInfo field;
						std::string encodedKind;
						std::uint32_t valueCount = 0;
						if (!(input >> token >> std::quoted(field.m_Name) >> encodedKind >> valueCount) || token != "field" ||
							field.m_Name.empty() || valueCount == 0 || valueCount > k_MaxElements || !parseKind(encodedKind, field.m_Kind))
							{ error = "Invalid component field record"; return false; }
						if (!isValidUtf8(field.m_Name)) { error = "Component field name is not valid UTF-8"; return false; }
						if (std::any_of(component.m_Fields.begin(), component.m_Fields.end(), [&field](const auto& item) { return item.m_Name == field.m_Name; }))
							{ error = "Duplicate field in component record"; return false; }
						field.m_Values.resize(valueCount);
						for (auto& value : field.m_Values)
							if (!(input >> std::quoted(value))) { error = "Truncated component field values"; return false; }
						component.m_Fields.push_back(std::move(field));
					}
					entity.m_Components.push_back(std::move(component));
				}
				candidate.m_Entities.push_back(std::move(entity));
			}
			if (!(input >> token) || token != "end") { error = "Level file is missing its end marker"; return false; }
			input >> std::ws;
			if (!input.eof()) { error = "Level file contains unexpected trailing data"; return false; }
			level = std::move(candidate);
			return true;
		}
	}

	bool KLS_Level::saveToFile(const std::filesystem::path& path, std::string& error) const
	{
		error.clear();
		if (path.empty()) { error = "Level file path is empty"; return false; }
		if (!m_IsInitialized) { error = "Cannot save an uninitialized level"; return false; }
		if (m_Name.empty()) { error = "Cannot save a level without a name"; return false; }
		if (!isValidUtf8(m_Name)) { error = "Cannot save a level with a name that is not valid UTF-8"; return false; }
		const auto* world = getECSWorld();
		if (world == nullptr) { error = "Level has no live ECS world"; return false; }

		LevelData document;
		document.m_Name = m_Name;
		const auto entities = world->getEntities();
		document.m_Entities.reserve(entities.size());
		for (const auto handle : entities)
		{
			EntityData entity;
			if (!world->getEntityName(handle, entity.m_Name) || entity.m_Name.empty())
			{
				error = "Cannot persist an unnamed entity";
				return false;
			}
			if (!isValidUtf8(entity.m_Name)) { error = "Cannot save an entity name that is not valid UTF-8"; return false; }
			for (const auto& componentInfo : world->getEntityComponents(handle))
			{
				if (componentInfo.m_ReflectionName.empty() || componentInfo.m_ReflectionVersion == 0)
				{
					error = "Cannot persist component without a stable reflected schema '" + componentInfo.m_Name + "' on entity '" + entity.m_Name + "'";
					return false;
				}
				if (componentInfo.m_ReflectionName == KLS_ECSComponentReflection<KLSC_EntityScript>::name())
				{
					error = "Cannot persist runtime-only EntityScript on entity '" + entity.m_Name + "'; script assets need persistent IDs first";
					return false;
				}
				if (!validateEntityAssetReferences(m_Application, *world, handle, componentInfo.m_ReflectionName, error)) return false;
				ComponentData component;
				if (!captureReflected(*world, handle, componentInfo.m_ReflectionName, component, error))
				{
					if (error.empty()) error = "Cannot persist component '" + componentInfo.m_Name + "' on entity '" + entity.m_Name + "'";
					return false;
				}
				entity.m_Components.push_back(std::move(component));
			}
			std::sort(entity.m_Components.begin(), entity.m_Components.end(), [](const auto& left, const auto& right)
				{ return left.m_Name < right.m_Name; });
			document.m_Entities.push_back(std::move(entity));
		}
		std::stable_sort(document.m_Entities.begin(), document.m_Entities.end(), [](const auto& left, const auto& right)
			{ return left.m_Name < right.m_Name; });
		return writeFileAtomically(path, document, error);
	}

	bool KLS_Level::loadFromFile(KLS_Application* app, int id, const std::filesystem::path& path,
		std::unique_ptr<KLS_Level>& level, std::string& error)
	{
		error.clear();
		LevelData document;
		if (!readFile(path, document, error)) return false;

		auto candidate = std::unique_ptr<KLS_Level>(new KLS_Level());
		candidate->initialize();
		if (!candidate->create(app, id, document.m_Name)) { error = "Could not create the level ECS world"; return false; }
		auto* world = candidate->getECSWorld();
		for (const auto& entityData : document.m_Entities)
		{
			const auto entity = world->createEntity(entityData.m_Name);
			if (!entity.isValid()) { error = "Could not create entity '" + entityData.m_Name + "'"; return false; }
			for (const auto& component : entityData.m_Components)
			{
				if (!restoreReflected(*world, entity, component, error) ||
					!validateEntityAssetReferences(app, *world, entity, component.m_Name, error)) return false;
			}
		}
		level = std::move(candidate);
		return true;
	}
}
