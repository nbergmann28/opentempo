
#pragma once

#include "ScreenManager.hpp"
#include <atomic>
#include <cstdint>
#include <lvgl.h>
#include <zephyr/input/input.h>

namespace gui
{
    class GuiThread
    {
      public:
        void GuiThreadEntry();
        static void TouchEventCallback(struct input_event * event, void * user_data);

      private:
        ScreenManager screenManager;

        static inline std::atomic<bool> isTouchPressed = false; // Set on the input thread

        static void SetBacklightBrightness(const struct pwm_dt_spec * backlight_dev,
                                           uint32_t brightness);
    };
} // namespace gui
