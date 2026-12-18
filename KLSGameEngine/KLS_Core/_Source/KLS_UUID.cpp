// include the needed header files
#include <KLS_Core/_Include/KLS_UUID.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <mutex>
#include <random>

// unclutter the global namespace
namespace KLS
{
	// unclutter the global namespace
	namespace core
	{
		namespace
		{
			std::random_device s_RandomDevice;
			std::mt19937_64 s_Engine(s_RandomDevice());
			std::uniform_int_distribution<UUID_TYPE> s_UniformDistribution;
			std::mutex s_EngineMutex;
		}

		KLS_UUID::KLS_UUID()
		{
			std::lock_guard<std::mutex> m_Lock(s_EngineMutex);
			m_UUID = s_UniformDistribution(s_Engine);
		}

		KLS_UUID::KLS_UUID(UUID_TYPE uuid)
			: m_UUID(uuid)
		{}
	} // end core
} // end KLS