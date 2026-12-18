#include <KLS_Core/KLS_Editor/_Include/KLS_Editor.h>
#include <KLS_Core/_Include/KLS_Logger.h>

namespace KLS
{
    namespace core
    {
        bool KLS_Editor::onEvent(const KLS_Event& event)
        {
            return KLS::core::KLS_Level::onEvent(event);
        }
        bool KLS_Editor::onLMousePressed(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onLMousePressed(e);
        }
        bool KLS_Editor::onMMousePressed(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onMMousePressed(e);
        }
        bool KLS_Editor::onRMousePressed(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onRMousePressed(e);
        }
        bool KLS_Editor::onLMouseReleased(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onLMouseReleased(e);
        }
        bool KLS_Editor::onMMouseReleased(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onMMouseReleased(e);
        }
        bool KLS_Editor::onRMouseReleased(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onRMouseReleased(e);
        }
        bool KLS_Editor::onMouseMoved(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onMouseMoved(e);
        }
        bool KLS_Editor::onMouseWheel(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onMouseWheel(e);
        }
        bool KLS_Editor::onEventKeyboard(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onEventKeyboard(e);
        }
        bool KLS_Editor::onKeyDown(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onKeyDown(e);
        }
        bool KLS_Editor::onKeyUp(const KLS_Event& e)
        {
            return KLS::core::KLS_Level::onKeyUp(e);
        }


    } // namespace core
} // namespace KLS
