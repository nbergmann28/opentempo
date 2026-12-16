#pragma once

// #include "../Gui.hpp"
#include "Screen.hpp"

namespace gui
{
    class Flashlight : public Screen
    {
      public:
        Flashlight() = default;
        ~Flashlight() = default;

        void OnCreate() override;
        void OnEnter() override;
        void OnUpdate() override;

      private:
        lv_obj_t * container = nullptr;
        lv_obj_t * slider = nullptr;
        lv_obj_t * valueLabel = nullptr;

        static constexpr int kMinPercent = 10;
        static constexpr int kMaxPercent = 100;

        static void HandleValueChanged(lv_event_t * event);
        void SetPercent(uint8_t percent);
    };
} // namespace gui
