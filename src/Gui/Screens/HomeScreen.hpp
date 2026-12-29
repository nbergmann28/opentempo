#pragma once

#include "../../GuiClock.hpp"
#include "Screen.hpp"
#include <lvgl.h>

namespace gui
{
    class HomeScreen : public Screen
    {
      public:
        HomeScreen() = default;
        ~HomeScreen() = default;

        void OnCreate() override;
        void OnUpdate() override;
        void OnEnter() override;

        lv_obj_t * GetScreen() const
        {
            return GetRoot();
        }

      private:
        lv_obj_t * screen;
        lv_obj_t * button;

        gui::GuiClock clock;

        uint32_t renderedSecond = 60;
        uint32_t clickCount = 0;
        uint32_t renderedClickCount = 0;

        static void ButtonEventHandler(lv_event_t * event);

        void BuildModernClockUi();

        /* Widget References for Dynamic Updates */
        lv_subject_t * timeHmSubject;
        char timeHmBuffer[16]; // Buffer to hold the formatted time string
        lv_subject_t * timeSecSubject;
        char timeSecBuffer[16]; // Buffer to hold the formatted seconds string

        lv_obj_t * lblTimeHM;
        lv_obj_t * lblTimeSec;
        lv_obj_t * lblDate;
        lv_obj_t * lblAlarm;
        lv_obj_t * lblTemperature;
        lv_obj_t * lblCondition;
        lv_obj_t * lblHiLo;
        lv_obj_t * lblRain;
        lv_obj_t * lblBattery;
    };
} // namespace gui
