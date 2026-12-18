#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>
#include <KLS_Core/KLS_Driver/KLS_Driver_Vulkan/_Include/KLS_Driver_Vulkan.h>
#include <KLS_Core/_Include/KLS_Logger.h>
#include <KLS_Core/_Include/KLS_EnumMagic.h>

namespace KLS
{
namespace core
{
	KLS_Driver* KLS_createDriver(KLS_DRIVERTYPE type)
	{
		KLS_INFO("Selecting graphics driver backend '{}'", KLS_ENUM_TO_STRING(type));
		switch (type)
		{
		case KLS_DRIVERTYPE::KLSDT_VULKAN:
		{
			KLS_Driver* driver = new KLS_Driver_Vulkan();
			KLS_INFO("Created graphics driver backend 'Vulkan'");
			return driver;
		}
		default:
			KLS_ERROR("Unsupported graphics driver type {}", static_cast<int>(type));
			return nullptr;
		}
	}
}
}
