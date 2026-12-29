#pragma once

#include <cstdint>
#include <lvgl.h>

namespace gui
{
    class ScreenManager;

    struct ScreenTransition
    {
        lv_screen_load_anim_t animation = LV_SCREEN_LOAD_ANIM_NONE;
        uint32_t durationMs = 0;
    };

    /**
     * Base class for all screens.
     *
     * The C++ object lives as long as the ScreenManager, so state that must survive navigation
     * belongs in members. The LVGL widget tree only exists while the screen is shown: OnCreate()
     * runs on every visit, and LVGL deletes the tree once the next screen has replaced it.
     */
    class Screen
    {
      public:
        explicit Screen(ScreenManager & screenManager) : manager(screenManager)
        {
        }

        virtual ~Screen()
        {
            if (root != nullptr)
            {
                lv_obj_delete(root);
            }
        }

        // LVGL callbacks and timers hold pointers to the screen, so it must never move
        Screen(const Screen &) = delete;
        Screen & operator=(const Screen &) = delete;

        // Lifecycle hooks called by the ScreenManager
        virtual void OnUpdate()
        {
        } // Optional periodic UI polling
        virtual void OnExit()
        {
        } // Unbind observers, pause timers

        // Time without touch input before returning to the home screen, 0 = never
        virtual uint32_t GetIdleTimeoutMs() const
        {
            return 0;
        }

        // Animation used when this screen is shown
        virtual ScreenTransition GetTransition() const
        {
            return {};
        }

        // Builds the widget tree and shows it. LVGL deletes the previously shown screen.
        void Load()
        {
            if (root == nullptr)
            {
                root = lv_obj_create(nullptr);
                lv_obj_null_on_delete(&root);
                OnCreate();
            }
            OnEnter();

            const ScreenTransition transition = GetTransition();
            lv_screen_load_anim(root, transition.animation, transition.durationMs, 0, true);
        }

        lv_obj_t * GetRoot() const
        {
            return root;
        }

      protected:
        ScreenManager & manager;
        lv_obj_t * root = nullptr;

        virtual void OnCreate() = 0; // Build widgets on root
        virtual void OnEnter()
        {
        } // Bind data/observers, start animations
    };
} // namespace gui
