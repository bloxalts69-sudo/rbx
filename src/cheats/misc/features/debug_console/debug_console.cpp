#include "debug_console.h"

void c_debug_console::log(const std::string& msg, ImVec4 color) {
	std::lock_guard<std::mutex> lock(m_mutex);
	auto elapsed = (float)GetTickCount64() / 1000.f;
	m_entries.push_back({ msg, elapsed, color });
	if (m_entries.size() > k_max_entries)
		m_entries.pop_front();
}

void c_debug_console::log_warn(const std::string& msg) {
	log("[WARN] " + msg, { 1.f, 0.85f, 0.f, 1.f });
}

void c_debug_console::log_error(const std::string& msg) {
	log("[ERROR] " + msg, { 1.f, 0.3f, 0.3f, 1.f });
}

void c_debug_console::log_ok(const std::string& msg) {
	log("[OK] " + msg, { 0.3f, 1.f, 0.5f, 1.f });
}

void c_debug_console::clear() {
	std::lock_guard<std::mutex> lock(m_mutex);
	m_entries.clear();
}

void c_debug_console::draw() {
	using namespace rbx::globals;

	gui->begin_child("##debug_console_container", 1, 1);
	{
		// Toolbar background
		gui->begin_def_child("##debug_toolbar", ImVec2(0, 35), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
		{
			gui->set_cursor_pos(ImVec2(10, 8));
			if (gui->button("Clear")) clear();

			gui->sameline();
			gui->set_cursor_pos(ImVec2(ImGui::GetCursorPosX(), 11));
			ImGui::TextColored(clr->widgets.text_inactive.Value, "(%llu entries)", (unsigned long long)m_entries.size());
		}
		gui->end_def_child();

		// Log view
		gui->begin_def_child("##log_region", ImVec2(0, 0));
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			ImGuiListClipper clipper;
			clipper.Begin((int)m_entries.size());
			while (clipper.Step()) {
				for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
					auto& entry = m_entries[i];

					// Draw time in subtle text
					char buf[16];
					sprintf_s(buf, "[%.1fs] ", entry.timestamp);
					ImGui::TextColored(clr->widgets.text_inactive.Value, buf);
					
					// Draw message in requested color
					ImGui::SameLine(0, 0);
					ImGui::TextColored(entry.color, "%s", entry.message.c_str());
				}
			}
			clipper.End();

			// Auto-scroll to bottom
			if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
				ImGui::SetScrollHereY(1.f);
		}
		gui->end_def_child();
	}
	gui->end_child();
}
