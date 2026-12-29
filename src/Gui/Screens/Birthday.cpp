#include "Birthday.hpp"
#include "../Gui.hpp"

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

        lv_scr_load(screen);
        lv_screen_load_anim(screen, LV_SCREEN_LOAD_ANIM_FADE_IN, 1500, 0, false);

        lv_obj_t * image = lv_image_create(screen);
        lv_image_set_src(image, &HappyBirthday);
        lv_obj_center(image);
    }
} // namespace gui
