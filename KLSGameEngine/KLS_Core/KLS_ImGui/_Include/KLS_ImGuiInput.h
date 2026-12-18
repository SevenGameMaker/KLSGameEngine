#pragma once

#include <KLS_Core/_Include/KLS_Window.h>
#include <KLS_Core/_Include/KLS_KeyCodes.h>
#include <array>

struct ImGuiIO;

namespace KLS
{
	namespace core
	{
		// Feeds the engine's per-window input events into Dear ImGui without replacing the Win32 WndProc.
		class KLS_AOE_ImGuiInput final
		{
		public:
			void handleEvent(const KLS::core::KLS_Event& event);

		private:
			static int toImGuiKey(KLS::core::KLS_KEYCODE key) noexcept;
			static int toImGuiMouseButton(KLS::core::KLS_MOUSE_BUTTON button) noexcept;
			void releaseInputs(ImGuiIO& io);

			std::array<bool, 5> m_MouseButtons{};
			std::array<bool, KLS::core::KLS_KEYCODE::KEY_COUNT> m_Keys{};
		};

	} // namespace core
} // namespace KLS
