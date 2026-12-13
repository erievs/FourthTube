#include "ui/theme.hpp"
#include "definitions.hpp"
#include "system/file.hpp"
#include "util/log.hpp"
#include "rapidjson/document.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

Theme g_theme;

static bool parse_hex_color(const std::string &raw, u32 &out) {
	std::string s = raw;
	if (!s.empty() && s[0] == '#') {
		s.erase(0, 1);
	}
	if (s.size() != 6 && s.size() != 8) {
		return false;
	}
	for (char c : s) {
		if (!std::isxdigit((unsigned char)c)) {
			return false;
		}
	}
	auto byte_at = [&](size_t pos) -> u32 {
		return (u32)strtoul(s.substr(pos, 2).c_str(), nullptr, 16);
	};
	u32 r = byte_at(0);
	u32 g = byte_at(2);
	u32 b = byte_at(4);
	u32 a = (s.size() == 8) ? byte_at(6) : 0xFF;
	// 3DS / citro2d uses ABGR8888
	out = (a << 24) | (b << 16) | (g << 8) | r;
	return true;
}

static bool load_theme_file(const std::string &path, Theme &out, bool allow_base) {
	constexpr u32 MAX_THEME_FILE_SIZE = 16384;
	std::string buf(MAX_THEME_FILE_SIZE + 1, '\0');
	u32 read_size = 0;
	Result_with_string res = Path(path).read_file((u8 *)&buf[0], MAX_THEME_FILE_SIZE, read_size);
	if (res.code != 0 || read_size == 0) {
		logger.warning("theme", "Failed to read " + path + ": " + res.string + res.error_description);
		return false;
	}
	buf[read_size] = '\0';

	rapidjson::Document doc;
	doc.Parse(buf.c_str());
	if (doc.HasParseError() || !doc.IsObject()) {
		logger.warning("theme", "Invalid JSON in " + path);
		return false;
	}

	if (allow_base && doc.HasMember("base") && doc["base"].IsString()) {
		std::string base = doc["base"].GetString();
		if (base == "dark") {
			load_theme_file("romfs:/themes/dark.json", out, false);
		} else if (base == "light") {
			load_theme_file("romfs:/themes/light.json", out, false);
		}
	}

	if (doc.HasMember("dark_icons") && doc["dark_icons"].IsBool()) {
		out.dark_icons = doc["dark_icons"].GetBool();
	}

	if (doc.HasMember("colors") && doc["colors"].IsObject()) {
		const auto &colors = doc["colors"];
		auto apply_color = [&](const char *key, u32 &target) {
			if (colors.HasMember(key) && colors[key].IsString()) {
				u32 parsed = 0;
				if (parse_hex_color(colors[key].GetString(), parsed)) {
					target = parsed;
				} else {
					logger.warning("theme", std::string("Invalid color for '") + key + "' in " + path);
				}
			}
		};

		apply_color("text", out.text);
		apply_color("text_secondary", out.text_secondary);
		apply_color("text_muted", out.text_muted);
		apply_color("background", out.background);
		apply_color("background_pressed", out.background_pressed);
		apply_color("surface_0", out.surface_0);
		apply_color("surface_1", out.surface_1);
		apply_color("surface_2", out.surface_2);
		apply_color("surface_3", out.surface_3);
		apply_color("link", out.link);
		apply_color("accent_positive", out.accent_positive);
		apply_color("accent_negative", out.accent_negative);
		apply_color("menu_bg", out.menu_bg);
		apply_color("menu_bg_selected", out.menu_bg_selected);
		apply_color("menu_line", out.menu_line);
		apply_color("menu_border", out.menu_border);
	}

	return true;
}

void theme_apply(const std::string &theme_id) {
	Theme next;
	if (theme_id == "dark") {
		if (!load_theme_file("romfs:/themes/dark.json", next, false)) {
			load_theme_file("romfs:/themes/light.json", next, false);
		}
	} else if (theme_id == "custom") {
		// Start from light defaults; custom theme can override base or individual colors
		load_theme_file("romfs:/themes/light.json", next, false);
		if (!load_theme_file(DEF_MAIN_DIR + "theme.json", next, true)) {
			logger.warning("theme", "Falling back to light theme");
			next = Theme();
			load_theme_file("romfs:/themes/light.json", next, false);
		}
	} else {
		load_theme_file("romfs:/themes/light.json", next, false);
	}
	g_theme = next;
}

u32 theme_lerp_color(u32 a, u32 b, double t) {
	t = std::max(0.0, std::min(1.0, t));
	auto lerp_ch = [&](int shift) -> u32 {
		int ca = (a >> shift) & 0xFF;
		int cb = (b >> shift) & 0xFF;
		int res = (int)(ca + (cb - ca) * t + 0.5);
		return (u32)std::max(0, std::min(255, res));
	};
	return (lerp_ch(24) << 24) | (lerp_ch(16) << 16) | (lerp_ch(8) << 8) | lerp_ch(0);
}
