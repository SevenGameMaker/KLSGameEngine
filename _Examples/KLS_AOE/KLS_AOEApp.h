#pragma once

#include <KLS_Core/_Include/KLS_Application.h>
#include "KLS_AOE_SystemsPanel.h"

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
		void ImGuiPreFrame(const double& elapsedtime) override;

	protected:
		// the main application window ID for the application
		static constexpr KLS::core::KLS_WindowId k_MainWindowId = 1;

	private:
		KLS_AOE_SystemsPanel m_SystemsPanel;

	protected:
		virtual bool onKeyDown(const KLS::core::KLS_Event& e) override;
	};
}