#pragma once

#include "../../Net/TimeSync.hpp"
#include "../../Net/WifiCredentials.hpp"
#include "Screen.hpp"

namespace gui
{
    /**
     * Asks for the Wi-Fi credentials.
     *
     * The password never enters LVGL's heap. A text area in password mode would leave plaintext
     * copies there, as it reallocates its buffer on every key without clearing the old one.
     */
    class WifiSetup : public Screen
    {
      public:
        using Screen::Screen;
        ~WifiSetup() = default;

        void OnCreate() override;
        void OnUpdate() override;
        void OnExit() override;
        uint32_t GetIdleTimeoutMs() const override;

      private:
        enum class Field : uint8_t
        {
            ssid,
            password,
        };

        lv_obj_t * statusLabel = nullptr;
        lv_obj_t * ssidField = nullptr;
        lv_obj_t * passwordField = nullptr;
        lv_obj_t * passwordLabel = nullptr;
        lv_obj_t * keyboard = nullptr;

        Field activeField = Field::ssid;
        bool isPasswordRevealed = false;
        bool hasSubmitted = false; // Since the screen was opened
        net::SyncState shownState = net::SyncState::idle;
        net::WifiCredentials credentials;

        void SetActiveField(Field field);
        void HandlePasswordKey(const char * key);
        void RefreshPassword();
        void StoreSsid();
        void Submit();

        static void HandleKey(lv_event_t * event);
        static void HandleKeyboardOk(lv_event_t * event);
        static void HandleClose(lv_event_t * event);
        static void HandleSsidClicked(lv_event_t * event);
        static void HandleSsidDone(lv_event_t * event);
        static void HandlePasswordClicked(lv_event_t * event);
        static void HandleReveal(lv_event_t * event);
    };
} // namespace gui
