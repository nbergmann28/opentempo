#pragma once

#include <lvgl.h>

namespace gui
{
    class Birthday
    {
      public:
        Birthday();
        ~Birthday() = default;

        void Render();
        lv_obj_t *GetScreen() const { return screen; }

      private:
        lv_obj_t *screen;
        lv_obj_t *label;
    };
} // namespace gui
