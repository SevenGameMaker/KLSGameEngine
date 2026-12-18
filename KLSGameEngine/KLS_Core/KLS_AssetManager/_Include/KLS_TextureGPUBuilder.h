#pragma once

#include <KLS_Core/KLS_AssetManager/_Include/KLS_AssetBuilder.h>
#include <KLS_Core/KLS_Driver/_Include/KLS_Driver.h>

namespace KLS
{
namespace core
{
	// Builds a GPU texture from one CPU texture. Backend independent: all GPU work goes through the driver.
	class KLS_TextureGPUBuilder final : public KLS_AssetBuilder
	{
	public:
		// The driver must be ready to create GPU resources when this is constructed.
		explicit KLS_TextureGPUBuilder(KLS_Driver& driver) : m_Driver(driver) {}

		// Returns KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU
		KLS_ASSET_TYPE getDerivedType() const noexcept override { return KLS_ASSET_TYPE::KLSAT_TEXTURE_GPU; }

		// Returns true when the driver is ready to create GPU resources.
		bool canCreateDefault() override { return m_Driver.isDeviceReady(); }
			bool canBuild() override { return m_Driver.isDeviceReady(); }

		// Creates a GPU texture with no content. The driver must be ready to create GPU resources.
		std::unique_ptr<KLS_Asset> createDefault(const KLS_UUID& uuid) override;

		// Builds or refreshes a GPU texture from one CPU texture. The driver must be ready to create GPU resources.
		bool build(const KLS_UUID& derivedUuid, std::span<const KLS_Asset* const> sources, std::shared_ptr<KLS_Asset>& derived) override;

	private:
		// The driver must be ready to create GPU resources when this is constructed.
		KLS_Driver& m_Driver;
	};
}
}
