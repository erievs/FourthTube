#include <functional>
#include "ui/views/view.hpp"
#include "ui/colors.hpp"
#include "variables.hpp"

const std::function<u32(const View &)> View::STANDARD_BACKGROUND = [](const View &view) {
	if (view.touch_darkness > 0 && view.touch_darkness < 1) {
		var_need_refresh = true;
	}
	return theme_lerp_color(g_theme.background, g_theme.background_pressed, view.touch_darkness);
};
