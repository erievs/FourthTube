#pragma once
#include "view.hpp"
#include "../ui_common.hpp"

template <typename Derived, typename BaseView> struct TabViewBase : public BaseView {
  protected:
	std::vector<UI::FlexibleString<Derived>> tab_texts;

	void draw_tab_bar(float bar_y) const {
		int tab_num = get_tab_num();
		Draw_texture(var_square_image[0], LIGHT1_BACK_COLOR, this->x0, bar_y, this->x1 - this->x0, tab_selector_height);
		Draw_texture(var_square_image[0], LIGHT2_BACK_COLOR, tab_pos_x(selected_tab), bar_y, tab_width(),
		             tab_selector_height);
		Draw_texture(var_square_image[0], LIGHT3_BACK_COLOR, tab_pos_x(selected_tab), bar_y, tab_width(),
		             tab_selector_selected_line_height);
		for (int i = 0; i < tab_num; i++) {
			float y = bar_y + (tab_selector_height - Draw_get_height(tab_texts[i], tab_font_size)) / 2;
			if (i == selected_tab) {
				y -= 2;
			} else {
				y -= 3;
			}
			Draw_x_centered(tab_texts[i], tab_pos_x(i), tab_pos_x(i + 1), y, tab_font_size, tab_font_size,
			                DEFAULT_TEXT_COLOR);
		}
	}

	void handle_tab_input(Hid_info key, float bar_y) {
		if (lr_tab_switch_enabled) {
			if (key.p_r) {
				selected_tab++;
				if (selected_tab >= (int)views.size()) {
					selected_tab -= views.size();
				}
				var_need_refresh = true;
			}
			if (key.p_l) {
				selected_tab--;
				if (selected_tab < 0) {
					selected_tab += views.size();
				}
				var_need_refresh = true;
			}
		}
		int tab_holded = -1;
		if (key.touch_y >= bar_y && key.touch_y < bar_y + tab_selector_height) {
			tab_holded =
			    std::max(0, std::min<int>(get_tab_num() - 1, (key.touch_x - this->x0) * get_tab_num() / (this->x1 - this->x0)));
		}

		if (key.p_touch) {
			tab_holding = tab_holded;
		}
		if (key.touch_x == -1 && tab_holding != -1) {
			selected_tab = tab_holding, var_need_refresh = true;
		}
		if (tab_holded != tab_holding) {
			tab_holding = -1;
		}
	}

  public:
	using CallBackFuncType = std::function<void(const Derived &value)>;
	using BaseView::BaseView;
	virtual ~TabViewBase() {}

	std::vector<View *> views;
	double tab_selector_height = 20;
	double tab_selector_selected_line_height = 3;
	double tab_font_size = 0.5;
	int selected_tab = 0;
	int tab_holding = -1;
	bool lr_tab_switch_enabled = true;

	int get_tab_num() const { return std::min(tab_texts.size(), views.size()); }
	float tab_width() const { return (this->x1 - this->x0) / get_tab_num(); }
	float tab_pos_x(int tab) const { return this->x0 + (this->x1 - this->x0) * tab / get_tab_num(); }

	template <typename T> Derived *set_tab_texts(const std::vector<T> &tab_texts) {
		this->tab_texts = std::vector<UI::FlexibleString<Derived>>(tab_texts.begin(), tab_texts.end());
		return static_cast<Derived *>(this);
	}
	Derived *set_views(const std::vector<View *> &views, int selected_tab = 0) {
		this->views = views;
		this->selected_tab = selected_tab;
		return static_cast<Derived *>(this);
	}
	Derived *set_tab_font_size(double tab_font_size) {
		this->tab_font_size = tab_font_size;
		return static_cast<Derived *>(this);
	}
	Derived *set_lr_tab_switch_enabled(bool lr_tab_switch_enabled) {
		this->lr_tab_switch_enabled = lr_tab_switch_enabled;
		return static_cast<Derived *>(this);
	}
	void recursive_delete_subviews() override {
		for (auto view : views) {
			view->recursive_delete_subviews();
			delete view;
		}
		views.clear();
	}
};

// Tab selector at the bottom, fixed height
struct TabView : public TabViewBase<TabView, FixedSizeView> {
	TabView(double x0, double y0, double width, double height)
	    : View(x0, y0), TabViewBase<TabView, FixedSizeView>(x0, y0, width, height) {}

	bool stretch_subview = false;

	TabView *set_stretch_subview(bool stretch_subview) {
		this->stretch_subview = stretch_subview;
		return this;
	}
	void on_scroll() override { tab_holding = -1; }
	void reset_holding_status_() override { tab_holding = -1; }

	void draw_() const override {
		if (!get_tab_num()) {
			return;
		}
		if (stretch_subview) {
			FixedHeightView *cur_view = dynamic_cast<FixedHeightView *>(views[selected_tab]);
			if (cur_view) {
				cur_view->update_y_range(0, y1 - tab_selector_height - y0);
			}
		}
		views[selected_tab]->draw(x0, y0);
		draw_tab_bar(y1 - tab_selector_height);
	}
	void update_(Hid_info key) override {
		handle_tab_input(key, y1 - tab_selector_height);
		if (stretch_subview) {
			FixedHeightView *cur_view = dynamic_cast<FixedHeightView *>(views[selected_tab]);
			if (cur_view) {
				cur_view->update_y_range(0, y1 - tab_selector_height - y0);
			}
		}
		views[selected_tab]->update(key, x0, y0);
	}
};

// Tab selector at the top, unfixed height
struct Tab2View : public TabViewBase<Tab2View, FixedWidthView> {
	Tab2View(double x0, double y0, double width)
	    : View(x0, y0), TabViewBase<Tab2View, FixedWidthView>(x0, y0, width) {}

	void on_scroll() override {
		tab_holding = -1;
		views[selected_tab]->on_scroll();
	}
	void reset_holding_status_() override {
		tab_holding = -1;
		views[selected_tab]->reset_holding_status();
	}
	float get_height() const override { return tab_selector_height + views[selected_tab]->get_height(); }

	void draw_() const override {
		if (!get_tab_num()) {
			return;
		}
		views[selected_tab]->draw(x0, y0 + tab_selector_height);
		draw_tab_bar(y0);
	}
	void update_(Hid_info key) override {
		handle_tab_input(key, y0);
		views[selected_tab]->update(key, x0, y0 + tab_selector_height);
	}
};
