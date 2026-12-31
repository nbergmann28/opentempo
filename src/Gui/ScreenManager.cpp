#include "ScreenManager.hpp"

namespace gui
{
    void ScreenManager::Request(ScreenId screenId)
    {
        pendingScreen = screenId;
    }

    void ScreenManager::Update()
    {
        // While an animation runs, LVGL still needs the outgoing screen. Keep requests pending
        // until it is done, otherwise going back could reload a screen that is being deleted.
        const bool isTransitioning =
            lv_display_get_screen_loading(lv_display_get_default()) != nullptr;
        if (!isTransitioning)
        {
            CheckIdleTimeout();
            SwitchToPending();
        }

        if (currentScreen != nullptr)
        {
            currentScreen->OnUpdate();
        }
    }

    Screen & ScreenManager::GetScreen(ScreenId screenId)
    {
        switch (screenId)
        {
        case ScreenId::birthday:
            return birthday;
        case ScreenId::flashlight:
            return flashlight;
        case ScreenId::wifiSetup:
            return wifiSetup;
        case ScreenId::home:
            break;
        }
        return homeScreen;
    }

    void ScreenManager::CheckIdleTimeout()
    {
        // An explicit request takes precedence over the timeout
        if (currentScreen == nullptr || pendingScreen.has_value())
        {
            return;
        }

        const uint32_t timeoutMs = currentScreen->GetIdleTimeoutMs();
        if (timeoutMs != 0 && lv_display_get_inactive_time(lv_display_get_default()) >= timeoutMs)
        {
            Request(ScreenId::home);
        }
    }

    void ScreenManager::SwitchToPending()
    {
        if (!pendingScreen.has_value())
        {
            return;
        }

        Screen & nextScreen = GetScreen(*pendingScreen);
        pendingScreen.reset();
        if (&nextScreen == currentScreen)
        {
            return;
        }

        if (currentScreen != nullptr)
        {
            currentScreen->OnExit();
        }
        currentScreen = &nextScreen;
        currentScreen->Load();

        // Start the idle timeout from now, even if the change was not caused by a touch
        lv_display_trigger_activity(lv_display_get_default());
    }
} // namespace gui
