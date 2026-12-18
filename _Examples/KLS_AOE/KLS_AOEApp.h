#pragma once

#include <KLS_Core/_Include/KLS_Application.h>

namespace KLS::aoe
{
	class KLS_AOEApp final : public KLS::core::KLS_Application
	{
	public:
		// override to provide the main application window ID for the AOE sample application
		bool create(KLS::core::KLS_EngineCreationParameters& params) override;

		// overide the base class methods to provide functionality
		bool postCreate() override;
		bool cleanup() override;
		void frame(const double& elapsedSeconds) override;
		virtual void ImGuiPreFrame(const double& elapsedtime);

	protected:
		// the main application window ID for the application
		static constexpr KLS::core::KLS_WindowId k_MainWindowId = 1;

	protected:
		virtual bool onKeyDown(const KLS::core::KLS_Event& e) override;
	};
}