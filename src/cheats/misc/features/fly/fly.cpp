#include "fly.h"
#include "misc/offsets.h"

namespace rbx::cheats::misc {
    void fly_thread() {
        using namespace rbx::globals::cheats::misc::fly;
        using namespace rbx::globals::instances;

        while (true) {
            if (!rbx::globals::g_running) break;

            if (!enabled || game::curr_game == rbx::supported_game::none) {
                if (active) {
                    active = false;
                    if (g_local_player.addr) {
                        auto hum = g_local_player.get_humanoid();
                        if (hum.addr)
                            write<bool>(hum.addr + Offsets::Humanoid::PlatformStand, false);
                    }
                }
                sleep_ms(50);
                continue;
            }

            bool key_active = gui->is_key_enabled(&keybind, &keybind_type);
            active = key_active;

            if (!g_local_player.addr) { sleep_ms(10); continue; }

            auto hum = g_local_player.get_humanoid();
            if (hum.addr)
                write<bool>(hum.addr + Offsets::Humanoid::PlatformStand, key_active);

            if (!key_active) { sleep_ms(10); continue; }

            auto hrp = g_local_player.get_humanoid_root_part();
            if (!hrp.addr) { sleep_ms(10); continue; }

            auto cam_rot = g_camera.get_camera_rotation();

            rbx::vector3_t move_dir = { 0.f, 0.f, 0.f };
            if (GetAsyncKeyState('W') & 0x8000) move_dir.z -= 1.f;
            if (GetAsyncKeyState('S') & 0x8000) move_dir.z += 1.f;
            if (GetAsyncKeyState('A') & 0x8000) move_dir.x -= 1.f;
            if (GetAsyncKeyState('D') & 0x8000) move_dir.x += 1.f;
            if (GetAsyncKeyState(VK_SPACE) & 0x8000) move_dir.y += 1.f;
            if (GetAsyncKeyState(VK_LCONTROL) & 0x8000) move_dir.y -= 1.f;

            rbx::vector3_t zero = { 0.f, 0.f, 0.f };

            float mag = move_dir.magnitude();
            if (mag > 0.001f) {
                rbx::vector3_t norm = { move_dir.x / mag, move_dir.y / mag, move_dir.z / mag };
                rbx::vector3_t rotated = cam_rot * norm;

                if (method == 0) { // velocity
                    rbx::vector3_t vel = { rotated.x * speed, rotated.y * speed, rotated.z * speed };
                    hrp.set_part_velocity(vel);
                }
                else { // cframe
                    auto cur_pos = hrp.get_part_position();
                    auto cur_rot = hrp.get_part_rotation();
                    rbx::vector3_t new_pos = {
                        cur_pos.x + rotated.x * speed * 0.05f,
                        cur_pos.y + rotated.y * speed * 0.05f,
                        cur_pos.z + rotated.z * speed * 0.05f
                    };
                    hrp.set_part_rotation(cur_rot);
                    hrp.set_part_position(new_pos);
                    hrp.set_part_velocity(zero);
                }
            }
            else {
                hrp.set_part_velocity(zero);
            }

            sleep_ms(1);
        }
    }
}