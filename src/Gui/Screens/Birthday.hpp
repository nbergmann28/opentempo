#pragma once

#include "Screen.hpp"
#include <lvgl.h>

namespace gui
{
    class Birthday : public Screen
    {
      public:
        Birthday() = default;
        ~Birthday() = default;

        void OnCreate() override;

        lv_obj_t * GetScreen() const
        {
            return GetRoot();
        }

      private:
        lv_obj_t * screen;
        lv_obj_t * label;
    };
} // namespace gui
