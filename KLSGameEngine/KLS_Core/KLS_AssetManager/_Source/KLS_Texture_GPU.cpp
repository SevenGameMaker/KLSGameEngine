#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_GPU.h>

namespace KLS
{
namespace core
{
	// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
	KLS_Texture_GPU::KLS_Texture_GPU(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU)
	{
	}
}
}
