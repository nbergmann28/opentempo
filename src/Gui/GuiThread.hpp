
#pragma once

#include "ScreenManager.hpp"
#include <cstdint>
#include <lvgl.h>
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
        ScreenManager screenManager;

        bool isTouchPressed = false;

        static void SetBacklightBrightness(const struct pwm_dt_spec * backlight_dev,
                                           uint32_t brightness);
    };
} // namespace gui
