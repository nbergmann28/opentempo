#include "Birthday.hpp"
#include "../Gui.hpp"
#include "../ScreenManager.hpp"

namespace gui
{
    void Birthday::OnCreate()
    {
        // This method is called when the screen is created.
        // You can initialize widgets and set up the UI here.
        screen = GetRoot();
        lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);

        label = lv_label_create(screen);
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_text_font(label, &lv_font_roboto_mono_30, LV_PART_MAIN);
        lv_label_set_text(label, "Happy Birthday!");
        lv_obj_center(label);

        lv_obj_t * image = lv_image_create(screen);
        lv_image_set_src(image, &HappyBirthday);
        lv_obj_center(image);

        // Tap anywhere to dismiss
        lv_obj_add_event_cb(screen, &Birthday::HandleClicked, LV_EVENT_CLICKED, this);
    }

    uint32_t Birthday::GetIdleTimeoutMs() const
    {
        return 30000;
    }

    ScreenTransition Birthday::GetTransition() const
    {
        return {LV_SCREEN_LOAD_ANIM_FADE_IN, 1500};
    }

    void Birthday::HandleClicked(lv_event_t * event)
    {
        auto * self = static_cast<Birthday *>(lv_event_get_user_data(event));
        self->manager.Request(ScreenId::home);
    }
} // namespace gui
