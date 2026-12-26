#include "HelloWorldFrameCounterSystem.h"

bool HelloWorldFrameCounterSystem::update(const KLS::core::KLS_SystemUpdateContext&, std::string&)
{
    ++m_Frames;
    return true;
}
