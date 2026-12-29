#pragma once

#include <cstdint>
#include <optional>

#include "Screens/Birthday.hpp"
#include "Screens/Flashlight.hpp"
#include "Screens/HomeScreen.hpp"

namespace gui
{
    enum class ScreenId : uint8_t
    {
        home,
        birthday,
        flashlight,
    };

    /**
     * Owns all screens and decides which one is shown.
     *
     * Not thread-safe: LVGL is not locked, so everything here must run on the GUI thread.
     */
    class ScreenManager
    {
      public:
        ScreenManager() = default;

        ScreenManager(const ScreenManager &) = delete;
        ScreenManager & operator=(const ScreenManager &) = delete;

        /**
         * Requests a screen change, which the next Update() performs. This makes it safe to call
         * from LVGL event callbacks, whose widgets are deleted by the change. If several requests
         * are made before the change happens, the latest wins.
         */
        void Request(ScreenId screenId);

        // Performs a pending change and updates the current screen. Call once per GUI loop,
        // outside of lv_timer_handler().
        void Update();

      private:
        HomeScreen homeScreen{*this};
        Birthday birthday{*this};
        Flashlight flashlight{*this};

        Screen * currentScreen = nullptr;
        std::optional<ScreenId> pendingScreen;

        Screen & GetScreen(ScreenId screenId);
        void CheckIdleTimeout();
        void SwitchToPending();
    };
} // namespace gui
