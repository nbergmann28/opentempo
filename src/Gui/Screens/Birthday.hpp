#pragma once

#include "Screen.hpp"
#include <lvgl.h>

namespace gui
{
    class Birthday : public Screen
    {
      public:
        using Screen::Screen;
        ~Birthday() = default;

        void OnCreate() override;
        uint32_t GetIdleTimeoutMs() const override;
        ScreenTransition GetTransition() const override;

        lv_obj_t * GetScreen() const
        {
            return GetRoot();
        }

      private:
        lv_obj_t * screen;
        lv_obj_t * label;

        static void HandleClicked(lv_event_t * event);
    };
} // namespace gui
