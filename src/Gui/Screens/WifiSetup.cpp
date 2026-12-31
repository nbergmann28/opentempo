#include "WifiSetup.hpp"
#include "../Gui.hpp"
#include "../ScreenManager.hpp"

#include <array>
#include <cstring>
#include <zephyr/logging/log.h>

// At debug level, the touch driver logs the position of every tap. Together with the keyboard
// layout, that is the password. Refuse to build such a firmware.
static_assert(CONFIG_INPUT_LOG_LEVEL < LOG_LEVEL_DBG && CONFIG_LOG_OVERRIDE_LEVEL < LOG_LEVEL_DBG,
              "This log configuration would reveal what is typed on the touch keyboard");

namespace gui
{
    namespace
    {
        constexpr int32_t kFieldHeight = 34;
        constexpr int32_t kRevealWidth = 40;
        constexpr int32_t kKeyboardHeight = 132;

        // The end of this string is shown in place of the password, which avoids any allocation
        constexpr auto kMask = []
        {
            std::array<char, net::kMaxPasswordLength + 1> mask = {};
            mask.fill('*');
            mask.back() = '\0';
            return mask;
        }();

        const char * GetStatusText(net::SyncState state)
        {
            switch (state)
            {
            case net::SyncState::connecting:
                return "Connecting...";
            case net::SyncState::syncing:
                return "Syncing time...";
            case net::SyncState::synced:
                return "Time synced";
            case net::SyncState::wrongPassword:
                return "Wrong password";
            case net::SyncState::networkNotFound:
                return "Network not found";
            case net::SyncState::connectFailed:
                return "Connection failed";
            case net::SyncState::syncFailed:
                return "Time sync failed";
            case net::SyncState::idle:
                break;
            }
            return "Not connected";
        }

        WifiSetup * GetSelf(lv_event_t * event)
        {
            return static_cast<WifiSetup *>(lv_event_get_user_data(event));
        }
    } // namespace

    void WifiSetup::OnCreate()
    {
        lv_obj_t * screen = GetRoot();
        lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
        lv_obj_set_style_text_color(screen, lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_text_font(screen, &lv_font_montserrat_14, LV_PART_MAIN);
        lv_obj_set_scrollable(screen, false);

        lv_obj_t * title = lv_label_create(screen);
        lv_label_set_text_static(title, LV_SYMBOL_WIFI " Wi-Fi");
        lv_obj_align(title, LV_ALIGN_TOP_LEFT, 8, 6);

        shownState = manager.GetTimeSync().GetState();
        statusLabel = lv_label_create(screen);
        lv_label_set_text_static(statusLabel, GetStatusText(shownState));
        lv_obj_align(statusLabel, LV_ALIGN_TOP_RIGHT, -8, 6);

        ssidField = lv_textarea_create(screen);
        lv_textarea_set_one_line(ssidField, true);
        lv_textarea_set_max_length(ssidField, net::kMaxSsidLength);
        lv_textarea_set_placeholder_text(ssidField, "Network name");
        lv_textarea_set_text(ssidField, credentials.ssid.CStr());
        lv_obj_set_style_pad_all(ssidField, 7, LV_PART_MAIN);
        lv_obj_set_size(ssidField, LV_PCT(96), kFieldHeight);
        lv_obj_align(ssidField, LV_ALIGN_TOP_MID, 0, 28);
        lv_obj_add_event_cb(ssidField, HandleSsidClicked, LV_EVENT_CLICKED, this);
        lv_obj_add_event_cb(ssidField, HandleSsidDone, LV_EVENT_READY, this);

        // Looks like a text area, but only ever refers to the password by pointer
        passwordField = lv_obj_create(screen);
        lv_obj_set_scrollable(passwordField, false);
        lv_obj_set_style_pad_all(passwordField, 7, LV_PART_MAIN);
        lv_obj_set_size(passwordField, 260, kFieldHeight);
        lv_obj_align_to(passwordField, ssidField, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);
        lv_obj_add_event_cb(passwordField, HandlePasswordClicked, LV_EVENT_CLICKED, this);
        passwordLabel = lv_label_create(passwordField);

        // Shows the password only while it is held down
        lv_obj_t * revealButton = lv_button_create(screen);
        lv_obj_set_size(revealButton, kRevealWidth, kFieldHeight);
        lv_obj_align(revealButton, LV_ALIGN_TOP_RIGHT, -6, 28 + kFieldHeight + 4);
        lv_obj_add_event_cb(revealButton, HandleReveal, LV_EVENT_PRESSED, this);
        lv_obj_add_event_cb(revealButton, HandleReveal, LV_EVENT_RELEASED, this);
        lv_obj_add_event_cb(revealButton, HandleReveal, LV_EVENT_PRESS_LOST, this);
        lv_obj_t * revealIcon = lv_label_create(revealButton);
        lv_label_set_text_static(revealIcon, LV_SYMBOL_EYE_OPEN);
        lv_obj_center(revealIcon);

        keyboard = lv_keyboard_create(screen);
        lv_obj_set_size(keyboard, LV_PCT(100), kKeyboardHeight);
        lv_obj_align(keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
        // HandleKey() calls the default handler itself
        lv_obj_remove_event_cb(keyboard, lv_keyboard_def_event_cb);
        lv_obj_add_event_cb(keyboard, HandleKey, LV_EVENT_VALUE_CHANGED, this);
        lv_obj_add_event_cb(keyboard, HandleKeyboardOk, LV_EVENT_READY, this);
        lv_obj_add_event_cb(keyboard, HandleClose, LV_EVENT_CANCEL, this);

        SetActiveField(credentials.ssid.Size() == 0 ? Field::ssid : Field::password);
        RefreshPassword();
    }

    void WifiSetup::OnUpdate()
    {
        const net::SyncState state = manager.GetTimeSync().GetState();
        if (state == shownState)
        {
            return;
        }

        shownState = state;
        lv_label_set_text_static(statusLabel, GetStatusText(state));
        // The hourly sync must not interrupt somebody who is still typing
        if (state == net::SyncState::synced && hasSubmitted)
        {
            manager.Request(ScreenId::home);
        }
    }

    void WifiSetup::OnExit()
    {
        StoreSsid();
        credentials.password.Wipe();
        isPasswordRevealed = false;
        hasSubmitted = false;
        RefreshPassword();
    }

    uint32_t WifiSetup::GetIdleTimeoutMs() const
    {
        return 60000;
    }

    void WifiSetup::SetActiveField(Field field)
    {
        activeField = field;
        const bool isSsid = field == Field::ssid;

        // Without a text area, the keyboard only handles its control keys
        lv_keyboard_set_textarea(keyboard, isSsid ? ssidField : nullptr);
        lv_obj_set_state(ssidField, LV_STATE_FOCUSED, isSsid);
        lv_obj_set_style_border_color(passwordField,
                                      lv_palette_main(isSsid ? LV_PALETTE_GREY : LV_PALETTE_BLUE),
                                      LV_PART_MAIN);
    }

    void WifiSetup::HandlePasswordKey(const char * key)
    {
        if (strcmp(key, LV_SYMBOL_NEW_LINE) == 0)
        {
            Submit();
            return;
        }

        if (strcmp(key, LV_SYMBOL_BACKSPACE) == 0)
        {
            credentials.password.PopBack();
        }
        else if (key[0] >= ' ' && key[0] <= '~' && key[1] == '\0')
        {
            credentials.password.PushBack(key[0]);
        }
        RefreshPassword();
    }

    void WifiSetup::RefreshPassword()
    {
        const size_t length = credentials.password.Size();
        if (length == 0)
        {
            lv_label_set_text_static(passwordLabel, "Password");
        }
        else
        {
            lv_label_set_text_static(passwordLabel, isPasswordRevealed
                                                        ? credentials.password.CStr()
                                                        : &kMask[net::kMaxPasswordLength - length]);
        }
        lv_obj_set_style_text_opa(passwordLabel, length == 0 ? LV_OPA_50 : LV_OPA_COVER,
                                  LV_PART_MAIN);

        // Keep the end visible if the text is wider than the field
        lv_obj_update_layout(passwordLabel);
        const bool isTooWide =
            lv_obj_get_width(passwordLabel) > lv_obj_get_content_width(passwordField);
        lv_obj_align(passwordLabel, isTooWide ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, 0, 0);
    }

    void WifiSetup::StoreSsid()
    {
        credentials.ssid.Wipe();
        for (const char * character = lv_textarea_get_text(ssidField); *character != '\0';
             character++)
        {
            credentials.ssid.PushBack(*character);
        }
    }

    void WifiSetup::Submit()
    {
        StoreSsid();
        const size_t passwordLength = credentials.password.Size();
        if (credentials.ssid.Size() == 0)
        {
            lv_label_set_text_static(statusLabel, "Enter a network name");
            return;
        }
        if (passwordLength != 0 && passwordLength < net::kMinPasswordLength)
        {
            lv_label_set_text_static(statusLabel, "Password too short");
            return;
        }

        manager.GetTimeSync().Connect(credentials); // Also wipes the credentials
        hasSubmitted = true;
        shownState = net::SyncState::connecting;
        lv_label_set_text_static(statusLabel, GetStatusText(shownState));
        RefreshPassword();
    }

    void WifiSetup::HandleKey(lv_event_t * event)
    {
        auto * self = GetSelf(event);

        // Read everything first: the default handler may change the layout or the active field
        const uint32_t button = lv_keyboard_get_selected_button(self->keyboard);
        if (button == LV_BUTTONMATRIX_BUTTON_NONE)
        {
            return;
        }
        const char * key = lv_keyboard_get_button_text(self->keyboard, button);
        const Field field = self->activeField;

        // Replaces a previous input error
        lv_label_set_text_static(self->statusLabel, GetStatusText(self->shownState));

        lv_keyboard_def_event_cb(event);
        if (field == Field::password && key != nullptr)
        {
            self->HandlePasswordKey(key);
        }
    }

    void WifiSetup::HandleKeyboardOk(lv_event_t * event)
    {
        auto * self = GetSelf(event);
        if (self->activeField == Field::ssid)
        {
            self->SetActiveField(Field::password);
        }
        else
        {
            self->Submit();
        }
    }

    void WifiSetup::HandleClose(lv_event_t * event)
    {
        GetSelf(event)->manager.Request(ScreenId::home);
    }

    void WifiSetup::HandleSsidClicked(lv_event_t * event)
    {
        GetSelf(event)->SetActiveField(Field::ssid);
    }

    void WifiSetup::HandleSsidDone(lv_event_t * event)
    {
        GetSelf(event)->SetActiveField(Field::password);
    }

    void WifiSetup::HandlePasswordClicked(lv_event_t * event)
    {
        GetSelf(event)->SetActiveField(Field::password);
    }

    void WifiSetup::HandleReveal(lv_event_t * event)
    {
        auto * self = GetSelf(event);
        self->isPasswordRevealed = lv_event_get_code(event) == LV_EVENT_PRESSED;
        self->RefreshPassword();
    }
} // namespace gui
