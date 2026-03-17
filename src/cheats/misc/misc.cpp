#include <thread>
#include <mutex>
#include "misc.h"
#include "features/desync/desync.h"
#include "features/fly/fly.h"

void rbx::cheats::misc::thread() {
    static std::once_flag desync_init;
    std::call_once(desync_init, []() {
        std::thread(desync_thread).detach();
        std::thread(fly_thread).detach();
        });

    while (true) {
        if (!globals::g_running) break;
        if (globals::instances::game::curr_game == rbx::supported_game::none) { sleep_ms(100); continue; }
        tickrate.update();
        animation_changer.update();
        lighting_cheat.update();
        sleep_ms(50);
    }
}