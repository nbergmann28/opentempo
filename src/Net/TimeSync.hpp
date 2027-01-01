#pragma once

#include "../GuiClock.hpp"
#include "WifiCredentials.hpp"
#include <atomic>
#include <cstdint>
#include <zephyr/kernel.h>

namespace net
{
    enum class SyncState : uint8_t
    {
        idle,
        connecting,
        syncing,
        synced,
        wrongPassword,
        networkNotFound,
        connectFailed,
        syncFailed,
    };

    /**
     * Keeps the clock in sync with TimeAPI, on a thread of its own.
     *
     * To save battery, Wi-Fi is only on during a session: connect, run all queries, switch off.
     * The credentials stay in RAM for the next session, but are never stored in flash.
     * The exception are development builds with CONFIG_OPENTEMPO_WIFI_SSID, which have them built in.
     *
     * Only one instance may exist.
     */
    class TimeSync
    {
      public:
        explicit TimeSync(gui::GuiClock & clock);

        TimeSync(const TimeSync &) = delete;
        TimeSync & operator=(const TimeSync &) = delete;

        // Starts connecting in the background. The credentials are taken over and wiped.
        void Connect(WifiCredentials & credentials);

        SyncState GetState() const
        {
            return state;
        }

      private:
        gui::GuiClock & clock;
        std::atomic<SyncState> state = SyncState::idle;
        k_mutex pendingLock;
        WifiCredentials pending; // Guarded by pendingLock

        // Only used on the sync thread
        WifiCredentials credentials;
        bool isLinkActive = false;

        k_thread thread;

        void Run();
        bool ConnectWifi();
        void SwitchOffWifi();
        bool RunQueries();
        bool SyncClock();

        static void ThreadEntry(void * self, void * unused1, void * unused2);
    };
} // namespace net
