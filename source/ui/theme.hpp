#pragma once
#include <string>
#include "types.hpp"

struct Theme {
	bool dark_icons = false;

	// All colors are stored as ABGR8888 (0xAABBGGRR), matching citro2d / colors.hpp.
	// Defaults match romfs:/themes/light.json.
	u32 text = 0xFF000000;
	u32 text_secondary = 0xFF333333;
	u32 text_muted = 0xFF777777;
	u32 background = 0xFFFFFFFF;
	u32 background_pressed = 0xFFD0D0D0;
	u32 surface_0 = 0xFFDDDDDD;
	u32 surface_1 = 0xFFAAAAAA;
	u32 surface_2 = 0xFF777777;
	u32 surface_3 = 0xFF333333;
	u32 link = 0xFFCB6600;
	u32 accent_positive = 0x5000FF00;
	u32 accent_negative = 0x500000FF;
	u32 menu_bg = 0xFFC0C0C0;
	u32 menu_bg_selected = 0xFFA0A0A0;
	u32 menu_line = 0xFF333333;
	u32 menu_border = 0xFFDDDDDD;
};

extern Theme g_theme;

// Apply a theme by id: "light", "dark", or "custom" (loads /3ds/FourthTube/theme.json, falling back to light).
void theme_apply(const std::string &theme_id);

// Linearly interpolate two ABGR8888 colors by t in [0, 1].
u32 theme_lerp_color(u32 a, u32 b, double t);
