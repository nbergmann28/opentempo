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
     * Connects to Wi-Fi and keeps the clock in sync with TimeAPI, on a thread of its own.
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
        bool isConnected = false; // Only used on the sync thread

        k_mutex pendingLock;
        WifiCredentials pending; // Guarded by pendingLock

        k_thread thread;

        void Run();
        void HandleConnectRequest();
        void Sync();

        static void ThreadEntry(void * self, void * unused1, void * unused2);
    };
} // namespace net
