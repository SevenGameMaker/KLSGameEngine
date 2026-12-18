// parse this file only once
#pragma once

// include the needed header files
#include <KLS_Core/_Include/_KLS_Defines.h>
#include <KLS_Core/_Include/_KLS_Includes.h>
#include <KLS_Core/_Include/_KLS_Enums.h>

#include <cstdint>
#include <format>
#include <functional>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		using UUID_TYPE = std::uint64_t;

		class KLS_UUID
		{
		private:

		public:
			// class constructor and destructor. 
			KLS_UUID();

			KLS_UUID(UUID_TYPE uuid);

			~KLS_UUID() = default;

			UUID_TYPE m_UUID;

			bool operator==(const KLS_UUID& other) const noexcept { return m_UUID == other.m_UUID; }

			bool operator<(const KLS_UUID& other) const noexcept { return m_UUID < other.m_UUID; }
		};

	} // end core
} // end KLS

/**
* @brief Hash specialization for KLS_UUID to allow use in unordered containers.
*/
namespace std
{
	template<> struct hash<KLS::core::KLS_UUID>
	{
		size_t operator()(const KLS::core::KLS_UUID& uuid) const noexcept
		{
			return hash<KLS::core::UUID_TYPE>{}(uuid.m_UUID);
		}
	};

	template<> struct formatter<KLS::core::KLS_UUID> : formatter<KLS::core::UUID_TYPE>
	{
		template<typename FormatContext>
		auto format(const KLS::core::KLS_UUID& uuid, FormatContext& context) const
		{
			return formatter<KLS::core::UUID_TYPE>::format(uuid.m_UUID, context);
		}
	};
}
