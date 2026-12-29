#pragma once

#include <lvgl.h>
#include <variant>

#include "Screens/Birthday.hpp"
#include "Screens/Flashlight.hpp"
#include "Screens/HomeScreen.hpp"

LV_FONT_DECLARE(lv_font_roboto_mono_30);
LV_FONT_DECLARE(lv_font_montserrat_10);
LV_FONT_DECLARE(lv_font_montserrat_12);
LV_FONT_DECLARE(lv_font_montserrat_14);
LV_FONT_DECLARE(lv_font_montserrat_16);
LV_FONT_DECLARE(lv_font_montserrat_22);
LV_FONT_DECLARE(lv_font_montserrat_24);
LV_FONT_DECLARE(lv_font_montserrat_40);

LV_IMAGE_DECLARE(HappyBirthday);

namespace gui
{
    using Screen = std::variant<HomeScreen, Birthday, Flashlight>;
} // namespace gui
