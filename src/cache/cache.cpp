#include "cache.h"
#include "misc/globals.h"
#include "cheats/misc/features/debug_console/debug_console.h"
using namespace rbx;

int get_waifu_hash(std::string name) {
	auto hash = 0;
	for (auto c : name) hash = hash + 31 * c % 10007;
	return abs(hash) % 4;
}

rbx::cache::rig_part rbx::cache::get_part_index(const std::string& name) {
	using namespace rbx::cache;
	// standard
	if (name == "Head")             return rig_part::head;
	if (name == "HumanoidRootPart") return rig_part::humanoidrootpart;
	if (name == "Torso")            return rig_part::torso;
	if (name == "Right Arm")        return rig_part::right_arm;
	if (name == "Left Arm")         return rig_part::left_arm;
	if (name == "Right Leg")        return rig_part::right_leg;
	if (name == "Left Leg")         return rig_part::left_leg;
	// r15
	if (name == "UpperTorso")       return rig_part::upper_torso;
	if (name == "LowerTorso")       return rig_part::lower_torso;
	if (name == "RightUpperArm")    return rig_part::right_upper_arm;
	if (name == "RightLowerArm")    return rig_part::right_lower_arm;
	if (name == "RightHand")        return rig_part::right_hand;
	if (name == "LeftUpperArm")     return rig_part::left_upper_arm;
	if (name == "LeftLowerArm")     return rig_part::left_lower_arm;
	if (name == "LeftHand")         return rig_part::left_hand;
	if (name == "RightUpperLeg")    return rig_part::right_upper_leg;
	if (name == "RightLowerLeg")    return rig_part::right_lower_leg;
	if (name == "RightFoot")        return rig_part::right_foot;
	if (name == "LeftUpperLeg")     return rig_part::left_upper_leg;
	if (name == "LeftLowerLeg")     return rig_part::left_lower_leg;
	if (name == "LeftFoot")         return rig_part::left_foot;
	// Bad Business specific
	if (name == "Abdomen")          return rig_part::humanoidrootpart;
	if (name == "Chest")            return rig_part::torso;
	if (name == "RightArm")         return rig_part::right_arm;
	if (name == "LeftArm")          return rig_part::left_arm;
	if (name == "RightLeg")         return rig_part::right_leg;
	if (name == "LeftLeg")          return rig_part::left_leg;

	return rig_part::count;
}

bool get_player_parts(rbx::cache::cache_entity& player) {
	using namespace rbx;
	using namespace rbx::globals::instances;
	auto character = player.player.get_character();
	if (!character.addr) return false;
	auto children = character.get_children();
	if (children.empty()) return false;
	auto any = false;
	for (auto& child : children) {
		if (!child.addr) continue;
		auto part = rbx::part(child.addr);
		auto partid = rbx::cache::get_part_index(part.get_name());
		if (partid == rbx::cache::rig_part::count) continue;
		auto index = (int)(partid);
		player.parts[index] = part;
		player.partsizes[index] = part.get_part_size();
		if (partid == rbx::cache::rig_part::head) player.head = part;
		if (partid == rbx::cache::rig_part::humanoidrootpart) player.humanoidrootpart = part;
		any = true;
	}
	return any;
}

bool update_player_parts_positions(rbx::cache::cache_entity& player) {
	using namespace rbx;
	using namespace rbx::globals::instances;
	auto any = false;
	for (auto index = 0; index < (int)(rbx::cache::rig_part::count); ++index) {
		auto& part = player.parts[index];
		if (!part.addr) {
			player.parts_screen[index] = { false, {} };
			continue;
		}
		auto cframe = part.get_part_cframe();
		auto screen = g_visual_engine.world_to_screen(cframe.position);
		auto valid = g_visual_engine.on_screen(screen);
		player.parts_screen[index] = { valid, screen };
		player.partsizes[index] = part.get_part_size();
		if (index == (int)(rbx::cache::rig_part::head)) player.head = part;
		if (index == (int)(rbx::cache::rig_part::humanoidrootpart)) player.humanoidrootpart = part;
		any = true;
	}
	return any;
}

std::vector<rbx::instance> get_bb_players() {
	using namespace rbx::globals::instances;
	std::vector<rbx::instance> target_players;
	auto characters = g_workspace.find_first_child("Characters");
	if (!characters.addr) return target_players;
	return characters.get_children();
}

void rbx::cache::thread() {
	using namespace rbx::globals::instances;
	while (true) {
		if (!globals::g_running) break;
		if (globals::instances::game::curr_game == rbx::supported_game::none) { sleep_ms(100); continue; }

		static std::vector<cache_entity> local;
		local.clear();

		vector3_t local_position;
		auto lp_hrp = g_local_player.get_humanoid_root_part();
		if (lp_hrp.addr) local_position = lp_hrp.get_part_position();
		else local_position = g_camera.get_camera_position();

		// ── Bad Business ──────────────────────────────────────────────────────
		if (game::curr_game == rbx::supported_game::bad_business) {
			static DWORD last_fetch = 0;
			static std::vector<rbx::instance> bb_models;

			if (GetTickCount() - last_fetch > 1000) {
				bb_models = get_bb_players();
				last_fetch = GetTickCount();
			}

			auto local_name = g_local_player.get_name();

			for (auto& model : bb_models) {
				if (!model.addr) continue;
				if (model.get_class_name() != "Model") continue;

				// skip local player — local has no "Clothes" child
				auto clothes = model.find_first_child("Clothes");
				if (!clothes.addr) continue;

				cache_entity entity;
				entity.player.addr = model.addr;
				entity.name = model.get_name();
				entity.waifu_idx = get_waifu_hash(entity.name);
				entity.tool = "[none]";
				entity.is_teammate = false;
				entity.team_name = "Enemy";

				// team check via Players service
				if (rbx::globals::cheats::visuals::checks_enabled[1]) {
					auto target_inst = g_players.find_first_child(entity.name);
					auto local_inst = g_players.find_first_child(local_name);
					if (target_inst.addr && local_inst.addr) {
						rbx::entity target_e(target_inst.addr);
						rbx::entity local_e(local_inst.addr);
						auto target_team = target_e.get_team();
						auto local_team = local_e.get_team();
						if (target_team.addr && local_team.addr &&
							target_team.addr == local_team.addr)
							continue;
						entity.team = target_team;
						entity.team_name = target_team.addr ? target_team.get_name() : "Enemy";
						entity.is_teammate = false;
					}
				}

				// parts from Body folder
				auto body = model.find_first_child("Body");
				if (!body.addr) continue;

				for (auto& child : body.get_children()) {
					if (!child.addr) continue;
					auto part = rbx::part(child.addr);
					auto cn = part.get_class_name();
					if (cn != "Part" && cn != "MeshPart") continue;
					auto partid = rbx::cache::get_part_index(part.get_name());
					if (partid == rbx::cache::rig_part::count) continue;
					auto index = (int)(partid);
					entity.parts[index] = part;
					entity.partsizes[index] = part.get_part_size();
					if (partid == rbx::cache::rig_part::head)             entity.head = part;
					if (partid == rbx::cache::rig_part::humanoidrootpart) entity.humanoidrootpart = part;
				}

				if (!entity.humanoidrootpart.addr) {
					debug_console.log_warn(std::format("BB: no Abdomen for {}", entity.name));
					continue;
				}

				auto hrp_pos = rbx::part(entity.humanoidrootpart.addr).get_part_position();
				entity.distance = hrp_pos.distance(local_position);

				auto screen = g_visual_engine.world_to_screen(hrp_pos);
				if (!g_visual_engine.on_screen(screen)) continue;

				auto health_inst = model.find_first_child("Health");
				if (health_inst.addr) {
					entity.health = (float)value_object(health_inst.addr).read_value<double>();
					auto max_health_inst = health_inst.find_first_child("MaxHealth");
					entity.max_health = max_health_inst.addr
						? (float)value_object(max_health_inst.addr).read_value<double>()
						: 100.f;
				}
				else {
					entity.health = entity.max_health = 100.f;
				}
				entity.is_alive = entity.health > 0.f;

				if (!update_player_parts_positions(entity)) continue;
				local.push_back(entity);
			}

			{
				std::lock_guard<std::mutex> lock(cache_mutex);
				cached_entities.swap(local);
			}
			sleep_ms(3);
			continue;
		}

		// ── Phantom Forces ────────────────────────────────────────────────────
		if (game::curr_game == rbx::supported_game::phantom_forces) {
			static DWORD last_fetch = 0;
			static std::vector<rbx::instance> pf_enemy_models;

			if (GetTickCount() - last_fetch > 1000) {
				pf_enemy_models.clear();

				// Players folder is NOT encrypted — find it by name directly
				auto players_folder = g_workspace.find_first_child("Players");
				if (!players_folder.addr) {
					debug_console.log_warn("PF: Players folder not found");
					sleep_ms(100); continue;
				}

				auto team_folders = players_folder.get_children();
				if (team_folders.size() < 2) {
					debug_console.log_warn(std::format("PF: expected 2 team folders, got {}", team_folders.size()));
					sleep_ms(100); continue;
				}

				auto local_name = g_local_player.get_name();
				int local_team_idx = -1;

				// ── determine which folder belongs to local player ────────────
				// scan each folder's models for a BillboardGui TextLabel matching local name
				for (int t = 0; t < (int)team_folders.size() && local_team_idx < 0; ++t) {
					auto& folder = team_folders[t];
					if (!folder.addr) continue;

					for (auto& model : folder.get_children()) {
						if (!model.addr) continue;
						bool found = false;

						// collect parts — direct children OR inside an encrypted Folder child
						std::vector<rbx::instance> parts;
						for (auto& c : model.get_children()) {
							if (!c.addr) continue;
							auto cn = c.get_class_name();
							if (cn == "Part" || cn == "MeshPart") {
								parts.push_back(c);
							}
							else if (cn == "Folder") {
								for (auto& s : c.get_children()) {
									if (!s.addr) continue;
									auto scn = s.get_class_name();
									if (scn == "Part" || scn == "MeshPart")
										parts.push_back(s);
								}
							}
						}

						for (auto& p : parts) {
							for (auto& sub : p.get_children()) {
								if (!sub.addr) continue;
								if (sub.get_class_name() != "BillboardGui") continue;
								auto tl = sub.find_first_child_of_class("TextLabel");
								if (!tl.addr) continue;
								auto text = read_string(tl.addr + Offsets::GuiObject::Text);
								if (text == local_name) { found = true; break; }
							}
							if (found) break;
						}

						if (found) {
							local_team_idx = t;
							debug_console.log_ok(std::format("PF: local player in team folder [{}]", t));
							break;
						}
					}
				}

				// ── collect enemies from the other folder ─────────────────────
				for (int t = 0; t < (int)team_folders.size(); ++t) {
					if (t == local_team_idx) continue; // skip our own team
					for (auto& model : team_folders[t].get_children()) {
						if (model.addr) pf_enemy_models.push_back(model);
					}
				}

				last_fetch = GetTickCount();
				debug_console.log_ok(std::format("PF: {} enemies found (local_team={})",
					pf_enemy_models.size(), local_team_idx));
			}

			// ── process each enemy model ──────────────────────────────────────
			for (auto& model : pf_enemy_models) {
				if (!model.addr) continue;

				cache_entity entity;
				entity.player.addr = model.addr;
				entity.name = "Unknown";
				entity.waifu_idx = 0;
				entity.tool = "[none]";
				entity.is_teammate = false;
				entity.team_name = "Enemy";
				entity.health = 100.f;
				entity.max_health = 100.f;
				entity.is_alive = true;

				// ── collect all Part/MeshPart (direct + inside Folder) ────────
				std::vector<rbx::instance> all_parts;
				for (auto& child : model.get_children()) {
					if (!child.addr) continue;
					auto cn = child.get_class_name();
					if (cn == "Part" || cn == "MeshPart") {
						all_parts.push_back(child);
					}
					else if (cn == "Folder") {
						for (auto& sub : child.get_children()) {
							if (!sub.addr) continue;
							auto scn = sub.get_class_name();
							if (scn == "Part" || scn == "MeshPart")
								all_parts.push_back(sub);
						}
					}
				}

				if (all_parts.empty()) continue;

				// ── identify torso (light child) and head (BillboardGui) ──────
				rbx::instance torso_inst, head_inst;
				std::vector<rbx::instance> other_parts;

				for (auto& p : all_parts) {
					bool is_torso = false, is_head = false;

					for (auto& sub : p.get_children()) {
						if (!sub.addr) continue;
						auto cn = sub.get_class_name();

						if (cn == "SpotLight" || cn == "PointLight" || cn == "SurfaceLight") {
							is_torso = true;
						}
						if (cn == "BillboardGui") {
							is_head = true;
							auto tl = sub.find_first_child_of_class("TextLabel");
							if (tl.addr) {
								auto text = read_string(tl.addr + Offsets::GuiObject::Text);
								if (!text.empty()) {
									entity.name = text;
									entity.waifu_idx = get_waifu_hash(text);
								}
							}
						}
					}

					if (is_torso && !torso_inst.addr) torso_inst = p;
					else if (is_head && !head_inst.addr)  head_inst = p;
					else                                   other_parts.push_back(p);
				}

				// torso is required — it anchors all position math
				if (!torso_inst.addr) continue;

				auto torso_part = rbx::part(torso_inst.addr);
				auto torso_pos = torso_part.get_part_position();

				// assign torso + use as HRP
				{
					auto i_torso = (int)rbx::cache::rig_part::torso;
					auto i_hrp = (int)rbx::cache::rig_part::humanoidrootpart;
					entity.parts[i_torso] = torso_part;
					entity.parts[i_hrp] = torso_part;
					entity.partsizes[i_torso] = torso_part.get_part_size();
					entity.partsizes[i_hrp] = entity.partsizes[i_torso];
					entity.humanoidrootpart = torso_part;
				}

				// assign head
				if (head_inst.addr) {
					auto head_part = rbx::part(head_inst.addr);
					auto i_head = (int)rbx::cache::rig_part::head;
					entity.parts[i_head] = head_part;
					entity.partsizes[i_head] = head_part.get_part_size();
					entity.head = head_part;
				}

				// ── assign arms/legs by position relative to torso ────────────
				// build list of remaining parts with their world positions
				struct part_with_pos { rbx::instance inst; float x, y; };
				std::vector<part_with_pos> sorted;
				sorted.reserve(other_parts.size());

				for (auto& p : other_parts) {
					auto pos = rbx::part(p.addr).get_part_position();
					sorted.push_back({ p, pos.x, pos.y });
				}

				// sort descending by Y: highest = arms, lowest = legs
				std::sort(sorted.begin(), sorted.end(),
					[](const part_with_pos& a, const part_with_pos& b) {
						return a.y > b.y;
					});

				int half = (int)sorted.size() / 2;
				std::vector<part_with_pos> arms(sorted.begin(), sorted.begin() + half);
				std::vector<part_with_pos> legs(sorted.begin() + half, sorted.end());

				// within each pair: sort by X descending → [0]=right, [1]=left
				auto by_x_desc = [](const part_with_pos& a, const part_with_pos& b) {
					return a.x > b.x;
					};
				std::sort(arms.begin(), arms.end(), by_x_desc);
				std::sort(legs.begin(), legs.end(), by_x_desc);

				auto assign = [&](rbx::cache::rig_part slot, rbx::instance& inst) {
					auto i = (int)slot;
					entity.parts[i] = rbx::part(inst.addr);
					entity.partsizes[i] = rbx::part(inst.addr).get_part_size();
					};

				if (arms.size() >= 1) assign(rbx::cache::rig_part::right_arm, arms[0].inst);
				if (arms.size() >= 2) assign(rbx::cache::rig_part::left_arm, arms[1].inst);
				if (legs.size() >= 1) assign(rbx::cache::rig_part::right_leg, legs[0].inst);
				if (legs.size() >= 2) assign(rbx::cache::rig_part::left_leg, legs[1].inst);

				// ── distance + screen check ───────────────────────────────────
				entity.distance = torso_pos.distance(local_position);
				auto screen = g_visual_engine.world_to_screen(torso_pos);
				if (!g_visual_engine.on_screen(screen)) continue;

				if (!update_player_parts_positions(entity)) continue;
				local.push_back(entity);
			}

			{
				std::lock_guard<std::mutex> lock(cache_mutex);
				cached_entities.swap(local);
			}
			sleep_ms(3);
			continue;
		}

		// ── Normal path (all other games) ─────────────────────────────────────
		auto players = g_players.get_active_players();
		if (!players.size()) { sleep_ms(100); continue; }
		local.reserve(players.size());

		for (auto& player : players) {
			if (!player.addr) continue;

			auto character = player.get_character();
			if (!character.addr) continue;

			auto humanoid = player.get_humanoid();
			if (!humanoid.addr) continue;

			auto humanoid_root_part = player.get_humanoid_root_part();
			if (!humanoid_root_part.addr) continue;

			auto screen = g_visual_engine.world_to_screen(humanoid_root_part.get_part_position());
			if (!g_visual_engine.on_screen(screen)) continue;

			cache_entity entity;
			entity.player = player;
			entity.name = rbx::globals::cheats::visuals::name::type == 0 ? player.get_name() : player.get_display_name();
			entity.waifu_idx = get_waifu_hash(entity.name);

			std::string tool_name;
			auto tool = character.find_first_child_of_class("Tool");
			tool_name = tool.addr ? tool.get_name() : "none";
			entity.tool = std::format("[{}]", tool_name);

			entity.team = player.get_team();
			entity.team_name = entity.team.addr ? entity.team.get_name() : "Neutral";
			entity.is_teammate = player.is_teammate();
			entity.distance = humanoid_root_part.get_part_position().distance(local_position);
			entity.health = player.get_health();
			entity.is_alive = entity.health > 0.f;
			entity.max_health = player.get_max_health();
			entity.move_direction = player.get_move_direction();
			entity.rig = player.get_rig_type();
			entity.state_id = player.get_humanoid_state_id();

			entity.humanoid = humanoid;
			entity.humanoidrootpart = humanoid_root_part;

			if (!get_player_parts(entity)) continue;
			if (!update_player_parts_positions(entity)) continue;

			switch (game::curr_game) {
			case rbx::supported_game::arsenal: {
				auto& ar = entity.arsenal;
				ar.nrpbs = player.find_first_child("NRPBS");
				ar.health = value_object(ar.nrpbs.find_first_child("Health").addr);
				ar.max_health = value_object(ar.nrpbs.find_first_child("MaxHealth").addr);
				entity.health = (float)(ar.health.read_value<double>());
				entity.max_health = (float)(ar.max_health.read_value<double>());
				entity.is_alive = entity.health > 0.f;
				ar.status = player.find_first_child("Status");
				entity.team = ar.status.find_first_child("Team");
				ar.team = value_object(entity.team);
				entity.team_name = ar.team_name = ar.team.read_string_value();
				break;
			}
			case rbx::supported_game::rivals:
			case rbx::supported_game::da_hood:
			case rbx::supported_game::hood_customs:
			case rbx::supported_game::universal:
			default:
				break;
			}

			local.push_back(entity);
		}

		{
			std::lock_guard<std::mutex> lock(cache_mutex);
			cached_entities.swap(local);
		}
		sleep_ms(3);
	}
}