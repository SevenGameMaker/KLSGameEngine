#pragma once

#include <KLS_Core/_Include/KLS_TextureTypes.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Asset.h>
#include <KLS_Core/KLS_AssetManager/_Include/KLS_Texture_CPU.h>

namespace KLS
{
	namespace core
	{
		// GPU representation of a texture asset. The GPU texture is created from the CPU texture data.
		class KLS_Texture_GPU : public KLS_Asset
		{
		public:
			// class constructor and destructor. The default constructor is for the "missing asset" placeholder.
			~KLS_Texture_GPU() override = default;
			KLS_Texture_GPU(const KLS_Texture_GPU&) = delete;
			KLS_Texture_GPU& operator=(const KLS_Texture_GPU&) = delete;

			// Creates a GPU texture from the given description and CPU texture data. Returns false if the description or data is invalid.
			virtual bool create(const KLS_TextureDescription& description, const KLS_Texture_CPU::KLS_Texture_CPU_Info& source) = 0;

			// Uploads the given CPU texture data to the GPU texture. Returns false if the data is invalid or if the GPU texture has not been created yet.
			virtual bool upload(const KLS_Texture_CPU::KLS_Texture_CPU_Info& source) = 0;

			// Cleans up the GPU texture and returns the base cleanup cascade sentinel.
			virtual bool cleanup() { return KLS_FAILURE; }

			// Returns the description of the GPU texture. Safe from any thread.
			const KLS_TextureDescription& getDescription() const noexcept { return m_Description; }

			// In KLS_Texture_GPU, public:
			virtual unsigned long long getImGuiTextureId() const { return 0; }

		protected:
			explicit KLS_Texture_GPU(const KLS_UUID& uuid);
			KLS_TextureDescription m_Description{};
		};

	} // namespace core
} // namespace KLS
