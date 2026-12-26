#pragma once

#include <KLS_Core/_Include/KLS_SystemManager.h>

// A small application-owned system demonstrating the registration hook.
class HelloWorldFrameCounterSystem final : public KLS::core::KLS_System
{
public:
    explicit HelloWorldFrameCounterSystem(KLS::core::KLS_Application* app) : KLS_System(app) {}
    const char* getName() const noexcept override { return "HelloWorld Frame Counter"; }
    bool update(const KLS::core::KLS_SystemUpdateContext&, std::string&) override;
    std::uint64_t getFrames() const noexcept { return m_Frames; }
private:
    std::uint64_t m_Frames = 0;
};
