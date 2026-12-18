#include <KLS_Core/KLS_AssetManager/_Include/KLS_Mesh_GPU.h>

namespace KLS
{
	namespace core
	{
		// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
		KLS_Mesh_GPU::KLS_Mesh_GPU(const KLS_UUID& uuid) : KLS_Asset(uuid, KLS_ASSET_TYPE::KLSAT_MESH_GPU)
		{}
	}
}
