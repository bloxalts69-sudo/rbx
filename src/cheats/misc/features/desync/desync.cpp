#include "desync.h"
#include "misc/fflags.h"
#include <chrono>
#include <algorithm>

namespace rbx::cheats::misc {
    void desync_thread() {
        using namespace rbx::globals::cheats::misc::desync;
        using namespace rbx::globals::instances;

        static bool cycle_active = false;
        static bool is_currently_lagging = false;
        static int  prev_method = -1;
        static std::chrono::steady_clock::time_point last_change_time;

        const uintptr_t bandwidth_offset = FFlagOffsets::FFlags::PhysicsSenderMaxBandwidthBps;
        const uintptr_t scaling_offset = FFlagOffsets::FFlags::PhysicsSenderMaxBandwidthBpsScaling;
        const uintptr_t nextgen_offset = FFlagOffsets::FFlags::NextGenReplicatorEnabledWrite4;

        auto write_bandwidth = [&](bool lag) {
            int val = lag ? 0 : 1000;
            write<int>(mem::rbx_base + bandwidth_offset, val);
            write<int>(mem::rbx_base + scaling_offset, val);
            };

        auto write_nextgen = [&](bool lag) {
            write<bool>(mem::rbx_base + nextgen_offset, lag);
            };

        auto write_lag = [&](bool lag) {
            if (method == 0) write_bandwidth(lag);
            else             write_nextgen(lag);
            };

        while (true) {
            if (!rbx::globals::g_running) break;

            if (game::curr_game == rbx::supported_game::none) {
                sleep_ms(100);
                continue;
            }

            // --- key state ---
            bool is_active = gui->is_key_enabled(&keybind, &keybind_type);

            // --- reset on method change or feature disabled ---
            bool method_changed = (prev_method != method);
            if (method_changed || !enabled) {
                write_bandwidth(false); // always restore bandwidth
                write_nextgen(false);   // always restore nextgen
                cycle_active = false;
                is_currently_lagging = false;
                interval_is_lagging = false;
                interval_time_left = 0.f;
                interval_total_time = 0.f;
                active = false;
                prev_method = method;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                continue;
            }

            prev_method = method;
            active = is_active && enabled;

            bool normal_active = enabled && !interval_enabled;
            bool interval_active_mode = enabled && interval_enabled;

            static bool prev_is_active = false;

            if (normal_active) {
                if (!prev_is_active && is_active) {
                    write_lag(true);
                    is_currently_lagging = true;
                }
                if (prev_is_active && !is_active) {
                    write_lag(false);
                    is_currently_lagging = false;
                }
            }
            else if (interval_active_mode) {
                if (!prev_is_active && is_active) {
                    write_lag(true);
                    cycle_active = true;
                    is_currently_lagging = true;
                    last_change_time = std::chrono::steady_clock::now();

                    interval_is_lagging = true;
                    int hold_lag = (pulse_interval_ms * 15 > 50) ? pulse_interval_ms * 15 : 50;
                    interval_total_time = hold_lag / 1000.f;
                    interval_time_left = interval_total_time;
                }

                if (is_active && cycle_active) {
                    auto now = std::chrono::steady_clock::now();
                    auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_change_time).count();

                    if (is_currently_lagging) {
                        int hold_lag = (pulse_interval_ms * 15 > 50) ? pulse_interval_ms * 15 : 50;
                        interval_is_lagging = true;
                        interval_total_time = hold_lag / 1000.f;
                        interval_time_left = (float)fmax(0.0, (hold_lag - elapsed_ms) / 1000.0);

                        if (elapsed_ms >= hold_lag) {
                            write_lag(false);
                            is_currently_lagging = false;
                            last_change_time = now;

                            interval_is_lagging = false;
                            int hold_normal = (pulse_interval_ms * 20 > 100) ? pulse_interval_ms * 20 : 100;
                            interval_total_time = hold_normal / 1000.f;
                            interval_time_left = interval_total_time;
                        }
                    }
                    else {
                        int hold_normal = (pulse_interval_ms * 20 > 100) ? pulse_interval_ms * 20 : 100;
                        interval_is_lagging = false;
                        interval_total_time = hold_normal / 1000.f;
                        interval_time_left = (float)fmax(0.0, (hold_normal - elapsed_ms) / 1000.0);

                        if (elapsed_ms >= hold_normal) {
                            write_lag(true);
                            is_currently_lagging = true;
                            last_change_time = now;

                            interval_is_lagging = true;
                            int hold_lag = (pulse_interval_ms * 15 > 50) ? pulse_interval_ms * 15 : 50;
                            interval_total_time = hold_lag / 1000.f;
                            interval_time_left = interval_total_time;
                        }
                    }
                }

                if (prev_is_active && !is_active) {
                    write_lag(false);
                    cycle_active = false;
                    is_currently_lagging = false;
                    interval_is_lagging = false;
                    interval_time_left = 0.f;
                    interval_total_time = 0.f;
                }
            }

            prev_is_active = is_active;

            if (server_cham && !is_currently_lagging) {
                std::lock_guard<std::mutex> lock(rbx::cache::cache_mutex);
                for (auto& entity : rbx::cache::cached_entities) {
                    if (entity.player.addr != 0 && entity.player.addr == g_local_player.addr) {
                        for (int i = 0; i < (int)rbx::cache::rig_part::count; ++i) {
                            auto& part = entity.parts[i];
                            if (!part.addr) continue;
                            auto cframe = part.get_part_cframe();
                            server_parts[i] = { cframe.position, cframe.rotation, entity.partsizes[i] };
                        }
                        server_rig = entity.rig;
                        has_server_parts = true;
                        break;
                    }
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}
