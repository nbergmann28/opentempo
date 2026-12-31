#include "HomeScreen.hpp"
#include "../Gui.hpp"
#include "../ScreenManager.hpp"
#include "lvgl/core/lv_obj.h"
#include <string>

/* High-Contrast Palette for Non-IPS / TN TFT Displays */
#define COLOR_BG_MAIN lv_color_hex(0x05070A)      /* Deeper pure-black base for max contrast */
#define COLOR_SURFACE lv_color_hex(0x222936)      /* Brighter slate-blue surface for cards & dock */
#define COLOR_SURFACE_EDGE lv_color_hex(0x3B4659) /* Subtle crisp edge highlight */
#define COLOR_ICON_BG lv_color_hex(0x323C4E)      /* Distinct circular button fill */
#define COLOR_TEXT_PRIMARY lv_color_hex(0xFFFFFF) /* Pure white for maximum readability */
#define COLOR_TEXT_MUTED lv_color_hex(0xB8C4D4)   /* Lighter silver-gray (avoids fading on TN) */
#define COLOR_ACCENT_TEAL lv_color_hex(0x4CE065)  /* Brighter emerald green */
#define COLOR_ACCENT_BLUE lv_color_hex(0x6CB6FF)  /* Brighter sky blue */
#define COLOR_ACCENT_WARM lv_color_hex(0xFF6B63)  /* Brighter coral red */
#define COLOR_SUN_GOLD lv_color_hex(0xFFD866)     /* Vivid yellow-gold */

namespace gui
{
    void HomeScreen::OnCreate()
    {
        screen = GetRoot();
        BuildModernClockUi();
    }

    void HomeScreen::OnEnter()
    {
        // This method is called when the screen is entered.
        // You can perform actions like starting animations or binding data here.
        timeHmSubject = lv_subject_create(LV_SUBJECT_TYPE_STRING);
        lv_subject_set_string_buffer_static(timeHmSubject, timeHmBuffer, nullptr,
                                            sizeof(timeHmBuffer));
        lv_subject_set_string(timeHmSubject, manager.GetClock().GetFormatetTime().c_str());

        timeSecSubject = lv_subject_create(LV_SUBJECT_TYPE_STRING);
        lv_subject_set_string_buffer_static(timeSecSubject, timeSecBuffer, nullptr,
                                            sizeof(timeSecBuffer));
        lv_subject_set_string(timeSecSubject, manager.GetClock().GetFormattedSeconds().c_str());

        lv_label_bind_text(lblTimeHM, timeHmSubject, nullptr);
        lv_label_bind_text(lblTimeSec, timeSecSubject, nullptr);
    }

    void HomeScreen::OnExit()
    {
        // Also detaches the labels, which may stay visible during the transition
        lv_subject_delete(timeHmSubject);
        timeHmSubject = nullptr;
        lv_subject_delete(timeSecSubject);
        timeSecSubject = nullptr;
    }

    void HomeScreen::OnUpdate()
    {
        const uint32_t currentSecond = manager.GetClock().GetSeconds();
        if (currentSecond != renderedSecond)
        {
            renderedSecond = currentSecond;
            lv_subject_set_string(timeHmSubject, manager.GetClock().GetFormatetTime().c_str());
            lv_subject_set_string(timeSecSubject, manager.GetClock().GetFormattedSeconds().c_str());
        }
    }

    void HomeScreen::ButtonEventHandler(lv_event_t * event)
    {
        HomeScreen * instance = static_cast<HomeScreen *>(lv_event_get_user_data(event));
        instance->clickCount++;
    }

    void HomeScreen::HandleFlashlightClicked(lv_event_t * event)
    {
        auto * self = static_cast<HomeScreen *>(lv_event_get_user_data(event));
        self->manager.Request(ScreenId::flashlight);
    }

    void HomeScreen::HandleSettingsClicked(lv_event_t * event)
    {
        auto * self = static_cast<HomeScreen *>(lv_event_get_user_data(event));
        self->manager.Request(ScreenId::wifiSetup);
    }

    /* Helper to strip default LVGL container padding and borders */
    static lv_obj_t * CreateCleanContainer(lv_obj_t * parent)
    {
        lv_obj_t * cont = lv_obj_create(parent);
        lv_obj_remove_style_all(cont);
        lv_obj_set_scrollable(cont, false);
        return cont;
    }

    /* Helper to style elevated surfaces so they pop on TN panels */
    static void ApplyCardSurfaceStyle(lv_obj_t * obj, int32_t radius)
    {
        lv_obj_set_style_bg_color(obj, COLOR_SURFACE, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(obj, radius, 0);
        lv_obj_set_style_border_color(obj, COLOR_SURFACE_EDGE, 0);
        lv_obj_set_style_border_width(obj, 1, 0);
        lv_obj_set_style_border_opa(obj, LV_OPA_COVER, 0);
    }

    /* Generic click callback for dock icons and top-right buttons */
    static void OnButtonClick(lv_event_t * event)
    {
        const char * name = (const char *)lv_event_get_user_data(event);
        LV_LOG_USER("Button clicked: %s", name);
    }

    /* Helper to create a circular monochrome dock button */
    static lv_obj_t * CreateDockButton(lv_obj_t * parent, const char * symbol, const char * name,
                                       lv_event_cb_t callback = OnButtonClick,
                                       void * callbackUserData = nullptr)
    {
        lv_obj_t * btn = lv_button_create(parent);
        lv_obj_remove_style_all(btn);
        lv_obj_set_size(btn, 36, 36);
        lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(btn, COLOR_ICON_BG, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x30363D), LV_STATE_PRESSED);
        lv_obj_add_event_cb(btn, callback, LV_EVENT_CLICKED,
                            callbackUserData != nullptr ? callbackUserData : (void *)name);

        lv_obj_t * icon = lv_label_create(btn);
        lv_label_set_text(icon, symbol);
        lv_obj_set_style_text_color(icon, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
        lv_obj_center(icon);

        return btn;
    }

    void HomeScreen::BuildModernClockUi(void)
    {
        /* Root Screen Setup (320x240) */
        lv_obj_set_style_bg_color(screen, COLOR_BG_MAIN, 0);
        lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(screen, 8, 0);
        lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(screen, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);

        /* ============================================================
         * 1. TOP STATUS BAR (304 x 24)
         * ============================================================ */
        lv_obj_t * topBar = CreateCleanContainer(screen);
        lv_obj_set_size(topBar, lv_pct(100), 24);
        lv_obj_set_flex_flow(topBar, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(topBar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);

        /* Left Status Group: Wi-Fi + Battery */
        lv_obj_t * statusLeft = CreateCleanContainer(topBar);
        lv_obj_set_size(statusLeft, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(statusLeft, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(statusLeft, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(statusLeft, 8, 0);

        lv_obj_t * wifiIcon = lv_label_create(statusLeft);
        lv_label_set_text(wifiIcon, LV_SYMBOL_WIFI);
        lv_obj_set_style_text_color(wifiIcon, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(wifiIcon, &lv_font_montserrat_14, 0);

        lblBattery = lv_label_create(statusLeft);
        lv_label_set_text(lblBattery, LV_SYMBOL_BATTERY_3 " 84%");
        lv_obj_set_style_text_color(lblBattery, COLOR_ACCENT_TEAL, 0);
        lv_obj_set_style_text_font(lblBattery, &lv_font_montserrat_12, 0);

        /* Right Action Group: App Drawer + Settings Cog */
        lv_obj_t * statusRight = CreateCleanContainer(topBar);
        lv_obj_set_size(statusRight, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(statusRight, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(statusRight, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(statusRight, 10, 0);

        lv_obj_t * buttonApps = lv_button_create(statusRight);
        lv_obj_remove_style_all(buttonApps);
        lv_obj_add_event_cb(buttonApps, OnButtonClick, LV_EVENT_CLICKED, (void *)"App Grid");
        lv_obj_t * lbl_apps = lv_label_create(buttonApps);
        lv_label_set_text(lbl_apps, LV_SYMBOL_LIST);
        lv_obj_set_style_text_color(lbl_apps, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lbl_apps, &lv_font_montserrat_16, 0);

        lv_obj_t * buttonSettings = lv_button_create(statusRight);
        lv_obj_remove_style_all(buttonSettings);
        lv_obj_set_ext_click_area(buttonSettings, 10);
        lv_obj_add_event_cb(buttonSettings, &HomeScreen::HandleSettingsClicked, LV_EVENT_CLICKED,
                            this);
        lv_obj_t * lblSettings = lv_label_create(buttonSettings);
        lv_label_set_text(lblSettings, LV_SYMBOL_SETTINGS);
        lv_obj_set_style_text_color(lblSettings, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lblSettings, &lv_font_montserrat_16, 0);

        /* ============================================================
         * 2. MIDDLE MAIN SECTION (Clock Left + Weather Card Right)
         * ============================================================ */
        lv_obj_t * midSection = CreateCleanContainer(screen);
        lv_obj_set_size(midSection, lv_pct(100), 138);
        lv_obj_set_flex_flow(midSection, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(midSection, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);

        /* Left Column: Borderless Clock, Date & Next Alarm */
        lv_obj_t * clockColumn = CreateCleanContainer(midSection);
        lv_obj_set_size(clockColumn, 186, lv_pct(100));
        lv_obj_set_style_pad_left(clockColumn, 4, 0);
        lv_obj_set_flex_flow(clockColumn, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(clockColumn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        lv_obj_set_style_pad_row(clockColumn, 6, 0);

        /* Time Row (Large Hours:Minutes + Muted Seconds/AM) */
        lv_obj_t * timeRow = CreateCleanContainer(clockColumn);
        lv_obj_set_size(timeRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(timeRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(timeRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_set_style_pad_column(timeRow, 3, 0);

        lblTimeHM = lv_label_create(timeRow);
        lv_obj_set_style_text_color(lblTimeHM, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lblTimeHM, &lv_font_montserrat_40, 0);

        lblTimeSec = lv_label_create(timeRow);
        lv_obj_set_style_text_color(lblTimeSec, COLOR_TEXT_MUTED, 0);
        lv_obj_set_style_text_font(lblTimeSec, &lv_font_montserrat_14, 0);
        lv_obj_set_style_pad_bottom(lblTimeSec, 6, 0);

        /* Date Label */
        lblDate = lv_label_create(clockColumn);
        lv_label_set_text(lblDate, "TUE, DEC 8");
        lv_obj_set_style_text_color(lblDate, COLOR_TEXT_MUTED, 0);
        lv_obj_set_style_text_font(lblDate, &lv_font_montserrat_14, 0);

        /* Next Alarm Pill Badge */
        lv_obj_t * alarmPill = CreateCleanContainer(clockColumn);
        lv_obj_set_size(alarmPill, LV_SIZE_CONTENT, 26);
        ApplyCardSurfaceStyle(alarmPill, LV_RADIUS_CIRCLE);
        lv_obj_set_style_pad_hor(alarmPill, 10, 0);
        lv_obj_set_flex_flow(alarmPill, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(alarmPill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(alarmPill, 6, 0);

        lv_obj_t * bellIcon = lv_label_create(alarmPill);
        lv_label_set_text(bellIcon, LV_SYMBOL_BELL);
        lv_obj_set_style_text_color(bellIcon, COLOR_ACCENT_TEAL, 0);
        lv_obj_set_style_text_font(bellIcon, &lv_font_montserrat_12, 0);

        lblAlarm = lv_label_create(alarmPill);
        lv_label_set_text(lblAlarm, "Next Alarm • 7:00 AM");
        lv_obj_set_style_text_color(lblAlarm, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lblAlarm, &lv_font_montserrat_12, 0);

        /* Right Column: Filled Borderless Weather Card */
        lv_obj_t * weatherCard = CreateCleanContainer(midSection);
        lv_obj_set_size(weatherCard, 110, lv_pct(100));
        ApplyCardSurfaceStyle(weatherCard, 16);
        lv_obj_set_style_pad_ver(weatherCard, 8, 0);
        lv_obj_set_flex_flow(weatherCard, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(weatherCard, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);

        /* Weather Icon Placeholder (Replace with custom LV_IMG_DECLARE for sun/cloud) */
        lv_obj_t * weatherIcon = lv_label_create(weatherCard);
        lv_label_set_text(weatherIcon, LV_SYMBOL_IMAGE);
        lv_obj_set_style_text_color(weatherIcon, COLOR_SUN_GOLD, 0);
        lv_obj_set_style_text_font(weatherIcon, &lv_font_montserrat_22, 0);

        lblTemperature = lv_label_create(weatherCard);
        lv_label_set_text(lblTemperature, "22°C");
        lv_obj_set_style_text_color(lblTemperature, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lblTemperature, &lv_font_montserrat_24, 0);

        lblCondition = lv_label_create(weatherCard);
        lv_label_set_text(lblCondition, "Partly Cloudy");
        lv_obj_set_style_text_color(lblCondition, COLOR_TEXT_MUTED, 0);
        lv_obj_set_style_text_font(lblCondition, &lv_font_montserrat_12, 0);

        /* Enable recolor for H/L arrows */
        lblHiLo = lv_label_create(weatherCard);
        lv_label_set_recolor(lblHiLo, true);
        lv_label_set_text(lblHiLo,
                          "#F85149 " LV_SYMBOL_UP "# 24°  #3FB950 " LV_SYMBOL_DOWN "# 14°");
        lv_obj_set_style_text_color(lblHiLo, COLOR_TEXT_PRIMARY, 0);
        lv_obj_set_style_text_font(lblHiLo, &lv_font_montserrat_10, 0);

        lblRain = lv_label_create(weatherCard);
        lv_label_set_recolor(lblRain, true);
        lv_label_set_text(lblRain, "#58A6FF " LV_SYMBOL_TINT "# 20% Rain");
        lv_obj_set_style_text_color(lblRain, COLOR_TEXT_MUTED, 0);
        lv_obj_set_style_text_font(lblRain, &lv_font_montserrat_10, 0);

        /* ============================================================
         * 3. BOTTOM FULL-WIDTH DOCK (Equal Outer & Inner Spacing)
         * ============================================================ */
        lv_obj_t * dock = CreateCleanContainer(screen);
        lv_obj_set_size(dock, lv_pct(100), 48);
        ApplyCardSurfaceStyle(dock, 16);
        /* LV_FLEX_ALIGN_SPACE_EVENLY creates equal spacing between walls & icons */
        lv_obj_set_flex_flow(dock, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(dock, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        CreateDockButton(dock, LV_SYMBOL_LIST, "Calendar");
        CreateDockButton(dock, LV_SYMBOL_REFRESH, "Timer");
        CreateDockButton(dock, LV_SYMBOL_AUDIO, "Media");
        CreateDockButton(dock, LV_SYMBOL_CHARGE, "Telemetry");
        CreateDockButton(dock, LV_SYMBOL_EYE_OPEN, "Flashlight",
                         &HomeScreen::HandleFlashlightClicked, this);
    }

} // namespace gui
