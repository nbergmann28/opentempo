
#include <algorithm>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>

#include "GuiThread.hpp"
namespace gui
{
    // The callback is stored in flash, so all its fields must be compile-time constants. Passing
    // `this` as user data would only write it to the cache, and it would turn into a null pointer
    // as soon as the cache line is evicted.
    INPUT_CALLBACK_DEFINE_NAMED(DEVICE_DT_GET(DT_NODELABEL(xpt2046)), GuiThread::TouchEventCallback,
                                nullptr, touch_event);

    void GuiThread::TouchEventCallback(struct input_event * event, void * /*user_data*/)
    {
        if (event->type == INPUT_EV_KEY && event->code == INPUT_BTN_TOUCH)
        {
            isTouchPressed = static_cast<bool>(event->value);
        }
    }

    void GuiThread::SetBacklightBrightness(const struct pwm_dt_spec * backlight_dev,
                                           uint32_t brightness)
    {
        if (!pwm_is_ready_dt(backlight_dev))
        {
            printk("Backlight device not ready\n");
            return;
        }

        // Ensure brightness is within 0-100% range
        brightness = std::min<uint32_t>(brightness, 100);

        // Convert brightness percentage to pulse width in nanoseconds
        uint32_t period_ns = backlight_dev->period; // Assuming period is set in the pwm_dt_spec
        uint32_t pulse_ns = (period_ns * brightness) / 100;

        int ret = pwm_set_pulse_dt(backlight_dev, pulse_ns);
        if (ret != 0)
        {
            printk("Failed to set backlight brightness: %d\n", ret);
        }
    }

    void GuiThread::GuiThreadEntry()
    {
        const struct device * display_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
        const struct pwm_dt_spec backlight_dev = PWM_DT_SPEC_GET(DT_ALIAS(backlight_pwm));

        if (!device_is_ready(display_dev))
        {
            printk("Display device not ready\n");
            return;
        }

        if (!pwm_is_ready_dt(&backlight_dev))
        {
            printk("Backlight device not ready\n");
            return;
        }

        SetBacklightBrightness(&backlight_dev, 0);

        lv_obj_t * screen = lv_screen_active();
        lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

        int ret = display_blanking_off(display_dev);
        if (ret != 0)
        {
            printk("Failed to turn display on: %d\n", ret);
            return;
        }

        printk("LVGL initialized and label created on Core %d\n", arch_curr_cpu()->id);
        k_msleep(5);
        SetBacklightBrightness(&backlight_dev, 100);

        lv_timer_handler();
        k_sleep(K_MSEC(1000)); // Wait for 1 second before starting the main loop

        screenManager.Request(ScreenId::home);

        while (true)
        {
            screenManager.Update();
            uint32_t timerResult = lv_timer_handler();
            k_sleep(K_MSEC(timerResult));
        }
    }
} // namespace gui
