#include "TimeSync.hpp"
#include "TimeApi.hpp"

#include <optional>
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
        constexpr k_timeout_t kResyncInterval = K_HOURS(1);
        constexpr k_timeout_t kRetryInterval = K_MINUTES(1);
        // TimeAPI often answers with 502 for a moment
        constexpr int kFetchAttempts = 5;
        constexpr int32_t kFetchRetryDelayMs = 2000;

        constexpr uint32_t kEventRequest = BIT(0);
        constexpr uint32_t kEventGotAddress = BIT(1);
        constexpr uint32_t kEventConnectFailed = BIT(2);
        constexpr uint32_t kEventDisconnected = BIT(3);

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
        while (true)
        {
            k_timeout_t timeout = K_FOREVER;
            if (isConnected)
            {
                timeout = state == SyncState::synced ? kResyncInterval : kRetryInterval;
            }

            if (k_event_wait(&syncEvents, kEventRequest, false, timeout) != 0)
            {
                k_event_clear(&syncEvents, kEventRequest);
                HandleConnectRequest();
            }
            if (isConnected)
            {
                Sync();
            }
        }
    }

    void TimeSync::HandleConnectRequest()
    {
        // A previous attempt may have reported its result after this request was made
        state = SyncState::connecting;

        net_if * iface = net_if_get_wifi_sta();
        if (iface == nullptr)
        {
            k_mutex_lock(&pendingLock, K_FOREVER);
            pending.Wipe();
            k_mutex_unlock(&pendingLock);
            state = SyncState::connectFailed;
            return;
        }

        // The driver rejects a connect request while an older connection exists
        if (isConnected)
        {
            isConnected = false;
            k_event_clear(&syncEvents, kEventDisconnected);
            if (net_mgmt(NET_REQUEST_WIFI_DISCONNECT, iface, nullptr, 0) == 0)
            {
                k_event_wait(&syncEvents, kEventDisconnected, false, kDisconnectTimeout);
            }
        }

        k_event_clear(&syncEvents, kEventGotAddress | kEventConnectFailed);

        // The driver keeps its own copy in RAM to reconnect, so this one can go right away
        WifiCredentials credentials;
        k_mutex_lock(&pendingLock, K_FOREVER);
        credentials.MoveFrom(pending);
        k_mutex_unlock(&pendingLock);
        const int ret = RequestConnect(iface, credentials);
        credentials.Wipe();

        if (ret != 0)
        {
            LOG_ERR("Connect request failed: %d", ret);
            state = SyncState::connectFailed;
            return;
        }

        const uint32_t events = k_event_wait(&syncEvents, kEventGotAddress | kEventConnectFailed,
                                             false, kAddressTimeout);
        if ((events & kEventGotAddress) != 0)
        {
            isConnected = true;
            return;
        }

        LOG_ERR("Connecting failed, status %d", connectStatus.load());
        state = events != 0 ? ToSyncState(connectStatus) : SyncState::connectFailed;
        if (events == 0)
        {
            // Associated but no address. Drop the link, so that the next request is accepted.
            net_mgmt(NET_REQUEST_WIFI_DISCONNECT, iface, nullptr, 0);
        }
    }

    void TimeSync::Sync()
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
            return;
        }

        clock.SyncTime(time->hours, time->minutes, time->seconds);
        state = SyncState::synced;
        LOG_INF("Clock synced");
    }
} // namespace net
