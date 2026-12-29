#include "Flashlight.hpp"
#include "../ScreenManager.hpp"
#include "lvgl/draw/lv_color.h"

namespace gui
{
    void Flashlight::HandleValueChanged(lv_event_t * event)
    {
        auto * self = static_cast<Flashlight *>(lv_event_get_user_data(event));
        auto * slider = static_cast<lv_obj_t *>(lv_event_get_target(event));
        const auto percent = static_cast<uint8_t>(lv_slider_get_value(slider));

        self->currentPercent = percent;
        lv_label_set_text_fmt(self->valueLabel, "%u%%", static_cast<unsigned>(percent));
    }

    void Flashlight::HandleBackClicked(lv_event_t * event)
    {
        auto * self = static_cast<Flashlight *>(lv_event_get_user_data(event));
        self->manager.Request(ScreenId::home);
    }

    void Flashlight::SetPercent(uint8_t percent)
    {
        if (percent < kMinPercent)
        {
            percent = kMinPercent;
        }
        else if (percent > kMaxPercent)
        {
            percent = kMaxPercent;
        }

        currentPercent = percent;
        lv_slider_set_value(slider, percent, LV_ANIM_OFF);
        lv_label_set_text_fmt(valueLabel, "%u%%", static_cast<unsigned>(percent));
    }

    void Flashlight::OnCreate()
    {
        // Initialize the flashlight screen here
        lv_obj_t * screen = GetRoot();
        lv_obj_set_style_bg_color(screen, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

        container = lv_obj_create(screen);
        lv_obj_set_size(container, LV_PCT(90), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(container, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(container, 8, 0);

        lv_obj_t * header = lv_obj_create(container);
        lv_obj_remove_style_all(header);
        lv_obj_set_size(header, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(header, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(header, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);

        lv_obj_t * title = lv_label_create(header);
        lv_label_set_text(title, LV_SYMBOL_SETTINGS " Brightness");

        valueLabel = lv_label_create(header);

        slider = lv_slider_create(container);
        lv_obj_set_width(slider, LV_PCT(100));
        lv_slider_set_range(slider, kMinPercent, kMaxPercent);
        lv_obj_add_event_cb(slider, &Flashlight::HandleValueChanged, LV_EVENT_VALUE_CHANGED, this);

        SetPercent(currentPercent);

        lv_obj_t * backButton = lv_button_create(screen);
        lv_obj_align(backButton, LV_ALIGN_BOTTOM_LEFT, 8, -8);
        lv_obj_add_event_cb(backButton, &Flashlight::HandleBackClicked, LV_EVENT_CLICKED, this);

        lv_obj_t * backLabel = lv_label_create(backButton);
        lv_label_set_text(backLabel, LV_SYMBOL_LEFT " Back");
    }

    void Flashlight::OnEnter()
    {
        // Actions to perform when entering the flashlight screen
    }

    void Flashlight::OnUpdate()
    {
        // Update logic for the flashlight screen
    }
} // namespace gui
