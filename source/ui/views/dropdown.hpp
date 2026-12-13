#pragma once
#include <vector>
#include "view.hpp"
#include "../ui_common.hpp"

struct DropdownView : public FixedWidthView {
  private:
	UI::FlexibleString<DropdownView> title;
	UI::FlexibleString<DropdownView> info_text;
	bool has_info = false;
	int popup_height = 30;

	static constexpr double HEADER_HEIGHT = 22.0;
	static constexpr double ITEM_HEIGHT = 20.0;
	static constexpr double BOTTOM_MARGIN = 6.0;
	static constexpr double BOX_MARGIN_X = 8.0;

	bool holding_header = false;
	int holding_item = -1;

	inline double get_title_height() const { return (std::string)title != "" ? DEFAULT_FONT_INTERVAL + 2 : 0; }
	inline double box_x0() const { return x0 + BOX_MARGIN_X; }
	inline double box_x1() const { return x1 - BOX_MARGIN_X; }
	inline double box_width() const { return box_x1() - box_x0(); }
	inline double header_y0() const { return y0 + get_title_height(); }
	inline double header_y1() const { return header_y0() + HEADER_HEIGHT; }
	inline double list_y0() const { return header_y1(); }
	inline double list_y1() const { return list_y0() + item_texts.size() * ITEM_HEIGHT; }

	int get_item_from_pos(double x, double y) const {
		if (!is_open || x < box_x0() || x >= box_x1() || y < list_y0() || y >= list_y1()) {
			return -1;
		}
		int idx = (int)((y - list_y0()) / ITEM_HEIGHT);
		if (idx < 0 || idx >= (int)item_texts.size()) {
			return -1;
		}
		return idx;
	}

	bool is_in_header(double x, double y) const {
		return x >= box_x0() && x < box_x1() && y >= header_y0() && y < header_y1();
	}

	static void draw_box_border(double bx, double by, double bw, double bh, u32 color) {
		Draw_texture(var_square_image[0], color, bx, by, bw, 1);
		Draw_texture(var_square_image[0], color, bx, by + bh - 1, bw, 1);
		Draw_texture(var_square_image[0], color, bx, by, 1, bh);
		Draw_texture(var_square_image[0], color, bx + bw - 1, by, 1, bh);
	}

  public:
	using CallBackFuncType = std::function<void(const DropdownView &value)>;

	int selected_index = 0;
	bool is_open = false;
	std::vector<UI::FlexibleString<DropdownView>> item_texts;
	CallBackFuncType on_change_func;

	DropdownView(double x0, double y0, double width) : View(x0, y0), FixedWidthView(x0, y0, width) {}
	virtual ~DropdownView() {}

	float get_height() const override {
		double h = get_title_height() + HEADER_HEIGHT + BOTTOM_MARGIN;
		if (is_open) {
			h += item_texts.size() * ITEM_HEIGHT;
		}
		return (float)h;
	}

	void reset_holding_status_() override {
		holding_header = false;
		holding_item = -1;
	}
	void on_scroll() override {
		holding_header = false;
		holding_item = -1;
	}

	DropdownView *set_texts(const std::vector<UI::FlexibleString<DropdownView>> &texts, int init_selected) {
		this->item_texts = texts;
		this->selected_index = (init_selected >= 0 && init_selected < (int)texts.size()) ? init_selected : 0;
		return this;
	}
	DropdownView *set_title(const std::string &title) {
		this->title = UI::FlexibleString<DropdownView>(title);
		return this;
	}
	DropdownView *set_title(std::function<std::string(const DropdownView &)> title_func) {
		this->title = UI::FlexibleString<DropdownView>(title_func, *this);
		return this;
	}
	DropdownView *set_info(const std::string &info_text) {
		this->info_text = UI::FlexibleString<DropdownView>(info_text);
		this->has_info = true;
		return this;
	}
	DropdownView *set_info(std::function<std::string(const DropdownView &)> info_func) {
		this->info_text = UI::FlexibleString<DropdownView>(info_func, *this);
		this->has_info = true;
		return this;
	}
	DropdownView *set_popup_height(int height) {
		this->popup_height = height;
		return this;
	}
	DropdownView *set_on_change(CallBackFuncType on_change_func) {
		this->on_change_func = on_change_func;
		return this;
	}

	void draw_() const override {
		if ((std::string)title != "") {
			Draw(title, x0 + SMALL_MARGIN, y0, 0.5, 0.5, DEFAULT_TEXT_COLOR);

			if (has_info) {
				double title_width = Draw_get_width(title, 0.5);
				double info_x = x0 + SMALL_MARGIN + title_width + 5;
				Draw("ⓘ", info_x, y0, 0.45, 0.5, 0xFFFF9030);
			}
		}

		// Header box
		u32 header_bg = holding_header ? LIGHT1_BACK_COLOR : LIGHT0_BACK_COLOR;
		Draw_texture(var_square_image[0], header_bg, box_x0(), header_y0(), box_width(), HEADER_HEIGHT);
		draw_box_border(box_x0(), header_y0(), box_width(), HEADER_HEIGHT, LIGHT2_BACK_COLOR);

		if (selected_index >= 0 && selected_index < (int)item_texts.size()) {
			Draw(item_texts[selected_index], box_x0() + 6, header_y0() + 3, 0.5, 0.5, DEFAULT_TEXT_COLOR);
		}
		Draw(is_open ? "^" : "v", box_x1() - 14, header_y0() + 3, 0.5, 0.5, DEFAULT_TEXT_COLOR);

		// Expanded item list
		if (is_open && !item_texts.empty()) {
			double list_h = item_texts.size() * ITEM_HEIGHT;
			Draw_texture(var_square_image[0], DEFAULT_BACK_COLOR, box_x0(), list_y0(), box_width(), list_h);

			for (int i = 0; i < (int)item_texts.size(); i++) {
				double row_y = list_y0() + i * ITEM_HEIGHT;
				if (i == selected_index) {
					Draw_texture(var_square_image[0], g_theme.accent_positive, box_x0() + 1, row_y, box_width() - 2,
					             ITEM_HEIGHT);
				} else if (i == holding_item) {
					Draw_texture(var_square_image[0], LIGHT0_BACK_COLOR, box_x0() + 1, row_y, box_width() - 2,
					             ITEM_HEIGHT);
				}
				Draw(item_texts[i], box_x0() + 6, row_y + 2, 0.5, 0.5, DEFAULT_TEXT_COLOR);
				if (i + 1 < (int)item_texts.size()) {
					Draw_texture(var_square_image[0], LIGHT0_BACK_COLOR, box_x0() + 1, row_y + ITEM_HEIGHT - 1,
					             box_width() - 2, 1);
				}
			}
			draw_box_border(box_x0(), list_y0(), box_width(), list_h, LIGHT2_BACK_COLOR);
		}
	}

	void update_(Hid_info key) override {
		if (has_info && key.p_touch && key.touch_y >= y0 && key.touch_y < y0 + get_title_height()) {
			double title_width = Draw_get_width(title, 0.5);
			double info_x = x0 + SMALL_MARGIN + title_width + 5;
			double info_width = Draw_get_width("ⓘ", 0.45);

			if (key.touch_x >= info_x - 3 && key.touch_x < info_x + info_width + 3) {
				extern void (*show_info_popup_callback)(const std::string &, int);
				if (show_info_popup_callback) {
					show_info_popup_callback(info_text, popup_height);
				}
				return;
			}
		}

		if (key.p_touch) {
			if (is_in_header(key.touch_x, key.touch_y)) {
				holding_header = true;
				holding_item = -1;
				var_need_refresh = true;
			} else if (is_open) {
				int item = get_item_from_pos(key.touch_x, key.touch_y);
				if (item != -1) {
					holding_item = item;
					holding_header = false;
					var_need_refresh = true;
				} else {
					// Tapped outside the open dropdown -> close it
					is_open = false;
					holding_header = false;
					holding_item = -1;
					var_need_refresh = true;
				}
			}
		}

		if (key.touch_x != -1 && key.touch_y != -1) {
			if (holding_header && !is_in_header(key.touch_x, key.touch_y)) {
				holding_header = false;
				var_need_refresh = true;
			}
			if (holding_item != -1 && get_item_from_pos(key.touch_x, key.touch_y) != holding_item) {
				holding_item = -1;
				var_need_refresh = true;
			}
		}

		if (key.touch_x == -1) {
			if (holding_header) {
				is_open = !is_open;
				holding_header = false;
				var_need_refresh = true;
			} else if (holding_item != -1) {
				selected_index = holding_item;
				is_open = false;
				holding_item = -1;
				var_need_refresh = true;
				if (on_change_func) {
					on_change_func(*this);
				}
			}
		}
	}
};
