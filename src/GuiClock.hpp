
#pragma once

#include <format>
#include <zephyr/kernel.h>
namespace gui
{
    class GuiClock
    {
      public:
        GuiClock();
        ~GuiClock();

        void SyncTime(uint32_t hours, uint32_t minutes, uint32_t seconds);

        uint32_t GetSeconds() const
        {
            const k_spinlock_key_t key = k_spin_lock(&clockLock);
            const uint32_t currentSeconds = seconds;
            k_spin_unlock(&clockLock, key);
            return currentSeconds;
        }

        std::string GetFormatetTime() const
        {
            const k_spinlock_key_t key = k_spin_lock(&clockLock);
            const uint32_t currentHours = hours;
            const uint32_t currentMinutes = minutes;
            k_spin_unlock(&clockLock, key);

            return std::format("{:02}:{:02}", currentHours, currentMinutes);
        }

        std::string GetFormattedSeconds() const
        {
            const k_spinlock_key_t key = k_spin_lock(&clockLock);
            const uint32_t currentSeconds = seconds;
            k_spin_unlock(&clockLock, key);

            return std::format(":{:02}", currentSeconds);
        }

      private:
        mutable struct k_spinlock clockLock = {};
        k_timer clockTimer;
        uint32_t seconds = 0;
        uint32_t minutes = 0;
        uint32_t hours = 0;

        static void Callback(k_timer *timer);
    };
} // namespace gui
