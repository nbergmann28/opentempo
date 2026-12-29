#include <cstdint>

#include "GuiClock.hpp"

namespace gui
{
    GuiClock::GuiClock()
    {
        k_timer_init(&clockTimer, Callback, nullptr);
        k_timer_user_data_set(&clockTimer, this);
        k_timer_start(&clockTimer, K_SECONDS(1), K_SECONDS(1));
    }

    GuiClock::~GuiClock() { k_timer_stop(&clockTimer); }

    void GuiClock::SyncTime(uint32_t hours, uint32_t minutes, uint32_t seconds)
    {
        const k_spinlock_key_t key = k_spin_lock(&clockLock);
        this->hours = hours;
        this->minutes = minutes;
        this->seconds = seconds;
        k_spin_unlock(&clockLock, key);
    }

    void GuiClock::Callback(k_timer *timer)
    {
        GuiClock *instance = static_cast<GuiClock *>(k_timer_user_data_get(timer));

        const k_spinlock_key_t key = k_spin_lock(&instance->clockLock);
        instance->seconds++;

        if (instance->seconds >= 60)
        {
            instance->seconds = 0;
            instance->minutes++;
        }

        if (instance->minutes >= 60)
        {
            instance->minutes = 0;
            instance->hours++;
        }

        if (instance->hours >= 24)
        {
            instance->hours = 0;
        }
        k_spin_unlock(&instance->clockLock, key);
    }
} // namespace gui
