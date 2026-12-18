
#include <KLS_Core/KLS_ImGui/_Include/KLS_ImGuiInput.h>

#include <imgui.h>

#include <cfloat>
#include <cstddef>

namespace KLS
{
    namespace core
    {
        int KLS_AOE_ImGuiInput::toImGuiKey(KLS::core::KLS_KEYCODE key) noexcept
        {
            using K = KLS::core::KLS_KEYCODE;

            // Number keys
            if (key >= K::KEY_0 && key <= K::KEY_9)
                return ImGuiKey_0 + (static_cast<int>(key) - static_cast<int>(K::KEY_0));

            // Alphabetic keys
            if (key >= K::KEY_A && key <= K::KEY_Z)
                return ImGuiKey_A + (static_cast<int>(key) - static_cast<int>(K::KEY_A));

            // Function keys (F1-F24)
            if (key >= K::KEY_F1 && key <= K::KEY_F24)
                return ImGuiKey_F1 + (static_cast<int>(key) - static_cast<int>(K::KEY_F1));

            // Keypad numbers
            if (key >= K::KEY_KP_0 && key <= K::KEY_KP_9)
                return ImGuiKey_Keypad0 + (static_cast<int>(key) - static_cast<int>(K::KEY_KP_0));

            switch (key)
            {
                // Punctuation
            case K::KEY_APOSTROPHE:     return ImGuiKey_Apostrophe;
            case K::KEY_COMMA:          return ImGuiKey_Comma;
            case K::KEY_MINUS:          return ImGuiKey_Minus;
            case K::KEY_PERIOD:         return ImGuiKey_Period;
            case K::KEY_SLASH:          return ImGuiKey_Slash;
            case K::KEY_SEMICOLON:      return ImGuiKey_Semicolon;
            case K::KEY_EQUAL:          return ImGuiKey_Equal;
            case K::KEY_LEFT_BRACKET:   return ImGuiKey_LeftBracket;
            case K::KEY_BACKSLASH:      return ImGuiKey_Backslash;
            case K::KEY_RIGHT_BRACKET:  return ImGuiKey_RightBracket;
            case K::KEY_GRAVE_ACCENT:   return ImGuiKey_GraveAccent;

                // Navigation
            case K::KEY_TAB:            return ImGuiKey_Tab;
            case K::KEY_LEFT:           return ImGuiKey_LeftArrow;
            case K::KEY_RIGHT:          return ImGuiKey_RightArrow;
            case K::KEY_UP:             return ImGuiKey_UpArrow;
            case K::KEY_DOWN:           return ImGuiKey_DownArrow;
            case K::KEY_PAGE_UP:        return ImGuiKey_PageUp;
            case K::KEY_PAGE_DOWN:      return ImGuiKey_PageDown;
            case K::KEY_HOME:           return ImGuiKey_Home;
            case K::KEY_END:            return ImGuiKey_End;
            case K::KEY_INSERT:         return ImGuiKey_Insert;
            case K::KEY_DELETE:         return ImGuiKey_Delete;

                // Control
            case K::KEY_BACKSPACE:      return ImGuiKey_Backspace;
            case K::KEY_SPACE:          return ImGuiKey_Space;
            case K::KEY_ENTER:          return ImGuiKey_Enter;
            case K::KEY_ESCAPE:         return ImGuiKey_Escape;
            case K::KEY_CAPS_LOCK:      return ImGuiKey_CapsLock;
            case K::KEY_NUM_LOCK:       return ImGuiKey_NumLock;
            case K::KEY_SCROLL_LOCK:    return ImGuiKey_ScrollLock;
            case K::KEY_PRINT_SCREEN:   return ImGuiKey_PrintScreen;
            case K::KEY_PAUSE:          return ImGuiKey_Pause;
            case K::KEY_MENU:           return ImGuiKey_Menu;

                // Modifiers
            case K::KEY_LEFT_SHIFT:     return ImGuiKey_LeftShift;
            case K::KEY_RIGHT_SHIFT:    return ImGuiKey_RightShift;
            case K::KEY_LEFT_CONTROL:   return ImGuiKey_LeftCtrl;
            case K::KEY_RIGHT_CONTROL:  return ImGuiKey_RightCtrl;
            case K::KEY_LEFT_ALT:       return ImGuiKey_LeftAlt;
            case K::KEY_RIGHT_ALT:      return ImGuiKey_RightAlt;
            case K::KEY_LEFT_SUPER:     return ImGuiKey_LeftSuper;
            case K::KEY_RIGHT_SUPER:    return ImGuiKey_RightSuper;

                // Keypad
            case K::KEY_KP_DECIMAL:     return ImGuiKey_KeypadDecimal;
            case K::KEY_KP_DIVIDE:      return ImGuiKey_KeypadDivide;
            case K::KEY_KP_MULTIPLY:    return ImGuiKey_KeypadMultiply;
            case K::KEY_KP_SUBTRACT:    return ImGuiKey_KeypadSubtract;
            case K::KEY_KP_ADD:         return ImGuiKey_KeypadAdd;
            case K::KEY_KP_ENTER:       return ImGuiKey_KeypadEnter;
            case K::KEY_KP_EQUAL:       return ImGuiKey_KeypadEqual;

            default:
                return ImGuiKey_None;
            }
        }

        int KLS_AOE_ImGuiInput::toImGuiMouseButton(KLS::core::KLS_MOUSE_BUTTON button) noexcept
        {
            switch (button)
            {
            case KLS_MOUSE_BUTTON::LEFT:   return 0;
            case KLS_MOUSE_BUTTON::RIGHT:  return 1;
            case KLS_MOUSE_BUTTON::MIDDLE: return 2;
            case KLS_MOUSE_BUTTON::X1:     return 3;
            case KLS_MOUSE_BUTTON::X2:     return 4;
            default:                      return -1;
            }
        }

        void KLS_AOE_ImGuiInput::releaseInputs(ImGuiIO& io)
        {
            // Release all currently held keyboard keys.
            for (std::size_t key = 0; key < m_Keys.size(); ++key)
            {
                if (!m_Keys[key])
                    continue;

                const auto imguiKey = toImGuiKey(static_cast<KLS_KEYCODE>(key));

                if (imguiKey != ImGuiKey_None)
                    io.AddKeyEvent(imguiKey, false);

                m_Keys[key] = false;
            }

            // Release all currently held mouse buttons.
            for (std::size_t button = 0; button < m_MouseButtons.size(); ++button)
            {
                if (!m_MouseButtons[button])
                    continue;

                io.AddMouseButtonEvent(static_cast<int>(button), false);
                m_MouseButtons[button] = false;
            }

            // Reset mouse position.
            io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }

        void KLS_AOE_ImGuiInput::handleEvent(const KLS::core::KLS_Event& event)
        {
            ImGuiIO& io = ImGui::GetIO();

            switch (event.EventType)
            {
            case KLS_EVENT_TYPE::KLS_EVT_SYSTEM:
                break;

            case KLS_EVENT_TYPE::KLS_EVT_KEYBOARD:
            {
                const auto key = static_cast<KLS_KEYCODE>(event.Keyboard.Key);
                const int keyIndex = static_cast<int>(key);

                // Validate keycode before accessing the tracking array.
                if (keyIndex < 0 || keyIndex >= static_cast<int>(m_Keys.size()))
                {
                    KLS_ERROR("ImGui input: keycode {} outside m_Keys range [0,{}) — event dropped",
                        keyIndex, m_Keys.size());
                    break;
                }
               
                const auto imguiKey = toImGuiKey(key);

                if (imguiKey == ImGuiKey_None) 
                {
                    KLS_ERROR("ImGui input: keycode {} could not be mapped to an ImGui key — event dropped", keyIndex);
                    break;
                }

                const bool keyDown = event.Keyboard.KeyDown;

                // Send key press/release to ImGui.
                io.AddKeyEvent(imguiKey, keyDown);

                // Track key state for releaseInputs().
                m_Keys[static_cast<std::size_t>(keyIndex)] = keyDown;

                break;
            }

            case KLS_EVENT_TYPE::KLS_EVT_TEXT:
            {
                if (event.Text.IsUTF16)
                {
                    io.AddInputCharacterUTF16(static_cast<ImWchar16>(event.Text.Character));
                }
                else
                {
                    io.AddInputCharacter(static_cast<unsigned int>(event.Text.Character));
                }

                break;
            }


            case KLS_EVENT_TYPE::KLS_EVT_MOUSE:
            {
                io.AddMousePosEvent(
                    static_cast<float>(event.Mouse.X),
                    static_cast<float>(event.Mouse.Y));

                switch (event.Mouse.EventType)
                {
                case KLS_EVT_LMOUSE_PRESSED:
                    io.AddMouseButtonEvent(0, true);
                    m_MouseButtons[0] = true;
                    break;

                case KLS_EVT_LMOUSE_RELEASED:
                    io.AddMouseButtonEvent(0, false);
                    m_MouseButtons[0] = false;
                    break;

                case KLS_EVT_RMOUSE_PRESSED:
                    io.AddMouseButtonEvent(1, true);
                    m_MouseButtons[1] = true;
                    break;

                case KLS_EVT_RMOUSE_RELEASED:
                    io.AddMouseButtonEvent(1, false);
                    m_MouseButtons[1] = false;
                    break;

                case KLS_EVT_MMOUSE_PRESSED:
                    io.AddMouseButtonEvent(2, true);
                    m_MouseButtons[2] = true;
                    break;

                case KLS_EVT_MMOUSE_RELEASED:
                    io.AddMouseButtonEvent(2, false);
                    m_MouseButtons[2] = false;
                    break;

                case KLS_EVT_MOUSE_WHEEL:
                    io.AddMouseWheelEvent(
                        0.0f,
                        static_cast<float>(event.Mouse.Wheel));
                    break;

                case KLS_EVT_MOUSE_MOVED:
                    break;

                default:
                    break;
                }

                break;
            }

            default:
                break;
            }
        }
    }
}
