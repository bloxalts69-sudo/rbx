#pragma once
#include "misc/globals.h"
#include <deque>
#include <string>
#include <mutex>

struct debug_log_entry {
	std::string message;
	float timestamp;
	ImVec4 color;
};

class c_debug_console {
private:
	std::deque<debug_log_entry> m_entries;
	std::mutex m_mutex;
	static constexpr size_t k_max_entries = 200;

public:
	void log(const std::string& msg, ImVec4 color = { 1.f, 1.f, 1.f, 1.f });
	void log_warn(const std::string& msg);
	void log_error(const std::string& msg);
	void log_ok(const std::string& msg);
	void clear();
	void draw();
};

inline c_debug_console debug_console;
