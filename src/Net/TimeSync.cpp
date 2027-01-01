#include "TimeSync.hpp"
#include "TimeApi.hpp"

#include <algorithm>
#include <esp_wifi.h>
#include <optional>
#include <string_view>
#include <zephyr/logging/log.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/net_mgmt.h>
#include <zephyr/net/wifi_mgmt.h>

LOG_MODULE_REGISTER(time_sync, LOG_LEVEL_INF);

// At debug level, Zephyr's wifi_connect() hex-dumps the password to the console, and so does the
// supplicant if its debug prints are enabled. Refuse to build such a firmware.
static_assert(CONFIG_NET_L2_WIFI_MGMT_LOG_LEVEL < LOG_LEVEL_DBG &&
                  CONFIG_LOG_OVERRIDE_LEVEL < LOG_LEVEL_DBG &&
                  !IS_ENABLED(CONFIG_ESP32_WIFI_DEBUG_PRINT),
              "This log configuration would print the Wi-Fi password");

namespace net
{
    namespace
    {
        constexpr size_t kStackSize = 10240;
        constexpr int kPriority = 7; // Below the GUI, which must stay responsive during TLS
        constexpr int kConnectTimeoutS = 30;
        constexpr k_timeout_t kAddressTimeout = K_SECONDS(kConnectTimeoutS + 15);
        constexpr k_timeout_t kDisconnectTimeout = K_SECONDS(5);
        // Lets the driver process the stop event, before a new request may arrive
        constexpr k_timeout_t kStopDelay = K_MSEC(200);
        constexpr uint32_t kSyncIntervalMinutes = CONFIG_OPENTEMPO_SYNC_INTERVAL_MINUTES;
        constexpr uint32_t kFirstRetryMinutes = 1; // Doubled after every failure
        // TimeAPI often answers with 502 for a moment
        constexpr int kFetchAttempts = 5;
        constexpr int32_t kFetchRetryDelayMs = 2000;

        constexpr uint32_t kEventRequest = BIT(0);
        constexpr uint32_t kEventGotAddress = BIT(1);
        constexpr uint32_t kEventConnectFailed = BIT(2);
        constexpr uint32_t kEventDisconnected = BIT(3);

        // Empty, unless set for development in wifi.local.conf
        constexpr std::string_view kStaticSsid = CONFIG_OPENTEMPO_WIFI_SSID;
        constexpr std::string_view kStaticPassword = CONFIG_OPENTEMPO_WIFI_PASSWORD;
        static_assert(kStaticSsid.size() <= kMaxSsidLength, "Wi-Fi SSID is too long");
        static_assert(kStaticPassword.empty() || (kStaticPassword.size() >= kMinPasswordLength &&
                                                  kStaticPassword.size() <= kMaxPasswordLength),
                      "Wi-Fi password has an invalid length");

        K_KERNEL_STACK_DEFINE(syncStack, kStackSize);
        K_EVENT_DEFINE(syncEvents);

        net_mgmt_event_callback wifiCallback;
        net_mgmt_event_callback addressCallback;
        std::atomic<int> connectStatus = 0;

        void OnWifiEvent(net_mgmt_event_callback * callback, uint64_t event, net_if * /*iface*/)
        {
            if (event == NET_EVENT_WIFI_DISCONNECT_RESULT)
            {
                k_event_post(&syncEvents, kEventDisconnected);
                return;
            }

            const auto * status = static_cast<const wifi_status *>(callback->info);
            if (event == NET_EVENT_WIFI_CONNECT_RESULT && status != nullptr && status->status != 0)
            {
                connectStatus = status->status;
                k_event_post(&syncEvents, kEventConnectFailed);
            }
        }

        void OnAddressEvent(net_mgmt_event_callback * /*callback*/, uint64_t event,
                            net_if * /*iface*/)
        {
            if (event == NET_EVENT_IPV4_DHCP_BOUND)
            {
                k_event_post(&syncEvents, kEventGotAddress);
            }
        }

        void LoadStaticCredentials(WifiCredentials & credentials)
        {
            for (const char character : kStaticSsid)
            {
                credentials.ssid.PushBack(character);
            }
            for (const char character : kStaticPassword)
            {
                credentials.password.PushBack(character);
            }
        }

        int RequestConnect(net_if * iface, const WifiCredentials & credentials)
        {
            wifi_connect_req_params params = {};
            params.ssid = reinterpret_cast<const uint8_t *>(credentials.ssid.CStr());
            params.ssid_length = credentials.ssid.Size();
            params.psk = reinterpret_cast<const uint8_t *>(credentials.password.CStr());
            params.psk_length = credentials.password.Size();
            params.security =
                credentials.password.Size() == 0 ? WIFI_SECURITY_TYPE_NONE : WIFI_SECURITY_TYPE_PSK;
            params.channel = WIFI_CHANNEL_ANY;
            params.band = WIFI_FREQ_BAND_UNKNOWN;
            params.mfp = WIFI_MFP_OPTIONAL;
            params.timeout = kConnectTimeoutS;
            return net_mgmt(NET_REQUEST_WIFI_CONNECT, iface, &params, sizeof(params));
        }

        SyncState ToSyncState(int status)
        {
            switch (status)
            {
            case WIFI_STATUS_CONN_WRONG_PASSWORD:
                return SyncState::wrongPassword;
            case WIFI_STATUS_CONN_AP_NOT_FOUND:
                return SyncState::networkNotFound;
            default:
                return SyncState::connectFailed;
            }
        }
    } // namespace

    TimeSync::TimeSync(gui::GuiClock & clock) : clock(clock)
    {
        k_mutex_init(&pendingLock);

        net_mgmt_init_event_callback(&wifiCallback, OnWifiEvent,
                                     NET_EVENT_WIFI_CONNECT_RESULT |
                                         NET_EVENT_WIFI_DISCONNECT_RESULT);
        net_mgmt_add_event_callback(&wifiCallback);
        net_mgmt_init_event_callback(&addressCallback, OnAddressEvent, NET_EVENT_IPV4_DHCP_BOUND);
        net_mgmt_add_event_callback(&addressCallback);

        k_thread_create(&thread, syncStack, K_KERNEL_STACK_SIZEOF(syncStack), ThreadEntry, this,
                        nullptr, nullptr, kPriority, 0, K_NO_WAIT);
        k_thread_name_set(&thread, "TimeSync");
    }

    void TimeSync::Connect(WifiCredentials & credentials)
    {
        k_mutex_lock(&pendingLock, K_FOREVER);
        pending.MoveFrom(credentials);
        k_mutex_unlock(&pendingLock);

        state = SyncState::connecting;
        k_event_post(&syncEvents, kEventRequest);
    }

    void TimeSync::ThreadEntry(void * self, void * /*unused1*/, void * /*unused2*/)
    {
        static_cast<TimeSync *>(self)->Run();
    }

    void TimeSync::Run()
    {
        // The driver switches Wi-Fi on at boot
        SwitchOffWifi();

        // Static credentials are trusted, so that they survive a failed first attempt
        LoadStaticCredentials(credentials);
        bool isProven = !kStaticSsid.empty(); // The credentials have worked before
        k_timeout_t delay = isProven ? K_NO_WAIT : K_FOREVER;
        uint32_t retryMinutes = kFirstRetryMinutes;

        while (true)
        {
            if (k_event_wait(&syncEvents, kEventRequest, false, delay) != 0)
            {
                k_event_clear(&syncEvents, kEventRequest);
                k_mutex_lock(&pendingLock, K_FOREVER);
                credentials.MoveFrom(pending);
                k_mutex_unlock(&pendingLock);
                isProven = false;
                retryMinutes = kFirstRetryMinutes;
            }

            const bool isConnected = ConnectWifi();
            const bool isDone = isConnected && RunQueries();
            SwitchOffWifi();
            isProven = isProven || isConnected;

            if (isDone)
            {
                retryMinutes = kFirstRetryMinutes;
                delay = K_MINUTES(kSyncIntervalMinutes);
            }
            else if (isProven)
            {
                // Back off, as every attempt costs battery
                delay = K_MINUTES(retryMinutes);
                retryMinutes = std::min(retryMinutes * 2, kSyncIntervalMinutes);
            }
            else
            {
                // Probably mistyped, so wait for new credentials
                credentials.Wipe();
                delay = K_FOREVER;
            }
        }
    }

    bool TimeSync::ConnectWifi()
    {
        // A previous session may have reported its result after a new request was made
        state = SyncState::connecting;

        net_if * iface = net_if_get_wifi_sta();
        if (iface == nullptr)
        {
            state = SyncState::connectFailed;
            return false;
        }

        k_event_clear(&syncEvents, kEventGotAddress | kEventConnectFailed);
        const int ret = RequestConnect(iface, credentials); // Also switches Wi-Fi on
        if (ret != 0)
        {
            LOG_ERR("Connect request failed: %d", ret);
            state = SyncState::connectFailed;
            return false;
        }
        isLinkActive = true;

        const uint32_t events = k_event_wait(&syncEvents, kEventGotAddress | kEventConnectFailed,
                                             false, kAddressTimeout);
        if ((events & kEventGotAddress) != 0)
        {
            return true;
        }

        if ((events & kEventConnectFailed) != 0)
        {
            LOG_ERR("Connecting failed, status %d", connectStatus.load());
            isLinkActive = false;
            state = ToSyncState(connectStatus);
        }
        else
        {
            LOG_ERR("No address received");
            state = SyncState::connectFailed;
        }
        return false;
    }

    void TimeSync::SwitchOffWifi()
    {
        // Log off first, so that the driver does not try to reconnect
        net_if * iface = net_if_get_wifi_sta();
        if (isLinkActive && iface != nullptr)
        {
            constexpr uint32_t kLinkEnded = kEventDisconnected | kEventConnectFailed;
            k_event_clear(&syncEvents, kLinkEnded);
            if (net_mgmt(NET_REQUEST_WIFI_DISCONNECT, iface, nullptr, 0) == 0)
            {
                k_event_wait(&syncEvents, kLinkEnded, false, kDisconnectTimeout);
            }
        }
        isLinkActive = false;

        // Zephyr has no API to switch off the radio. The driver switches it on again when it
        // handles the next connect request.
        const esp_err_t error = esp_wifi_stop();
        if (error != ESP_OK)
        {
            LOG_ERR("Failed to switch off Wi-Fi: %d", error);
            return;
        }
        k_sleep(kStopDelay);
        LOG_INF("Wi-Fi off");
    }

    // Everything that needs the network belongs here, so that it shares one session
    bool TimeSync::RunQueries()
    {
        return SyncClock();
    }

    bool TimeSync::SyncClock()
    {
        state = SyncState::syncing;
        std::optional<TimeOfDay> time = FetchTime();
        for (int attempt = 1; attempt < kFetchAttempts && !time.has_value(); attempt++)
        {
            k_msleep(kFetchRetryDelayMs);
            time = FetchTime();
        }
        if (!time.has_value())
        {
            state = SyncState::syncFailed;
            return false;
        }

        clock.SyncTime(time->hours, time->minutes, time->seconds);
        state = SyncState::synced;
        LOG_INF("Clock synced");
        return true;
    }
} // namespace net
