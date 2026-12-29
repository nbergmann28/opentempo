
#pragma once

#include "Gui.hpp"
#include <cstdint>
#include <lvgl.h>
#include <variant>
#include <zephyr/input/input.h>

namespace gui
{
    class GuiThread
    {
      public:
        GuiThread();

        void GuiThreadEntry();
        static void TouchEventCallback(struct input_event * event, void * user_data);

      private:
        struct k_timer screenTimer;
        Screen currentScreen;

        bool isTouchPressed = false;
        static bool isScreenTimerElapsed;

        static void HandleTimer(struct k_timer * timer);
        static void SetBacklightBrightness(const struct pwm_dt_spec * backlight_dev,
                                           uint32_t brightness);
        void LoadScreen();
        void UpdateScreen();
    };
} // namespace gui
