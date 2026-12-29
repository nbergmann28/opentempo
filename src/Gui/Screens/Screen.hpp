#pragma once

#include <lvgl.h>

class Screen
{
  public:
    Screen() = default;

    virtual ~Screen()
    {
        // Automatically clean up the LVGL screen object if it still exists
        if (root != nullptr)
        {
            lv_obj_delete(root);
            root = nullptr;
        }
    }

    // Prevent copying to avoid double-freeing LVGL widgets
    Screen(const Screen &) = delete;
    Screen &operator=(const Screen &) = delete;

    // Lifecycle hooks called by your ScreenManager / GuiThread
    virtual void OnUpdate() {} // Optional periodic UI polling
    virtual void OnExit() {}   // Unbind observers, pause timers

    // Helper to load this screen onto the display
    void Load(lv_screen_load_anim_t anim = LV_SCR_LOAD_ANIM_NONE, uint32_t time = 0)
    {
        if (root == nullptr)
        {
            root = lv_obj_create(nullptr);
            OnCreate();
        }
        OnEnter();
        lv_screen_load_anim(root, anim, time, 0, false);
    }

    lv_obj_t *GetRoot() const { return root; }

  protected:
    lv_obj_t *root = nullptr;

    virtual void OnCreate() = 0; // Build widgets on root
    virtual void OnEnter() {}    // Bind data/observers, start animations
};
