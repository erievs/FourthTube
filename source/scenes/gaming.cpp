#include "headers.hpp"
#include <vector>
#include <string>
#include <set>
#include <map>
#include <numeric>

#include "scenes/gaming.hpp"
#include "scenes/search.hpp"
#include "scenes/video_player.hpp"
#include "youtube_parser/parser.hpp"
#include "ui/ui.hpp"
#include "ui/overlay.hpp"
#include "network_decoder/thumbnail_loader.hpp"
#include "util/misc_tasks.hpp"
#include "util/async_task.hpp"
#include "rapidjson_wrapper.hpp"

#define MAX_THUMBNAIL_LOAD_REQUEST 12

#define FEED_RELOAD_BUTTON_HEIGHT 18
#define TOP_HEIGHT 25
#define VIDEO_TITLE_MAX_WIDTH (320 - SMALL_MARGIN * 2 - VIDEO_LIST_THUMBNAIL_WIDTH)

namespace Gaming {
bool thread_suspend = false;
bool already_init = false;
bool exiting = false;

Mutex resource_lock;

YouTubeGamingResult Gaming_info;
bool clicked_is_video;
std::string clicked_url;

bool last_oauth_state = false;

int feed_loading_progress = 0;
int feed_loading_total = 0;

int CONTENT_Y_HIGH = 240; // changes according to whether the video playing bar is drawn or not

VerticalListView *main_view = NULL;
TabView *main_tab_view = NULL;
ScrollView *Gaming_tab_view = NULL;
VerticalListView *Gaming_videos_list_view = NULL;
View *Gaming_videos_bottom_view = new EmptyView(0, 0, 320, 0);
View *channels_tab_view = NULL;
ScrollView *local_channels_tab_view = NULL;
VerticalListView *local_channels_list_view = NULL;
ScrollView *oauth_channels_tab_view = NULL;
VerticalListView *oauth_channels_list_view = NULL;
View *feed_tab_view = NULL;
ScrollView *local_feed_videos_view = NULL;
VerticalListView *local_feed_videos_list_view = NULL;
ScrollView *oauth_feed_videos_view = NULL;
VerticalListView *oauth_feed_videos_list_view = NULL;
View *oauth_feed_videos_bottom_view = new EmptyView(0, 0, 320, 0);

std::string oauth_feed_continuation_token = "";
bool oauth_feed_has_more = true;
std::string oauth_feed_error = "";
}; // namespace Gaming
using namespace Gaming;

static void load_gaming_page(void *);
static void load_gaming_page_more(void *);
static void load_subscription_feed(void *);
static void load_oauth_subscription_feed(void *);
static void load_oauth_subscription_feed_more(void *);
static void load_oauth_subscribed_channels(void *);
static void update_subscribed_channels(void *);
static void update_oauth_subscribed_channels(void *);

void Gaming_init(void) {
	logger.info("gaming/init", "Initializing...");

	Gaming_videos_list_view = (new VerticalListView(0, 0, 320))
	                            ->set_margin(SMALL_MARGIN)
	                            ->enable_thumbnail_request_update(MAX_THUMBNAIL_LOAD_REQUEST, SceneType::GAMING);
	Gaming_tab_view = (new ScrollView(0, 0, 320, 0))
	                    ->set_views({Gaming_videos_list_view, Gaming_videos_bottom_view})
	                    ->set_pull_to_refresh(!var_disable_pull_to_refresh, []() {
		                    if (!is_async_task_running(load_gaming_page)) {
			                    queue_async_task(load_gaming_page, NULL);
		                    }
	                    });
	local_channels_list_view = (new VerticalListView(0, 0, 320))
	                               ->set_margin(SMALL_MARGIN)
	                               ->enable_thumbnail_request_update(MAX_THUMBNAIL_LOAD_REQUEST, SceneType::GAMING);
	local_channels_tab_view = (new ScrollView(0, 0, 320, 0))->set_views({local_channels_list_view});
	oauth_channels_list_view = (new VerticalListView(0, 0, 320))
	                               ->set_margin(SMALL_MARGIN)
	                               ->enable_thumbnail_request_update(MAX_THUMBNAIL_LOAD_REQUEST, SceneType::GAMING);
	oauth_channels_tab_view = (new ScrollView(0, 0, 320, 0))
	                              ->set_views({oauth_channels_list_view})
	                              ->set_pull_to_refresh(!var_disable_pull_to_refresh, []() {
		                              if (!is_async_task_running(load_oauth_subscribed_channels)) {
			                              queue_async_task(load_oauth_subscribed_channels, NULL);
		                              }
	                              });


	channels_tab_view = local_channels_tab_view;

	local_feed_videos_list_view = (new VerticalListView(0, 0, 320))
	                                  ->set_margin(SMALL_MARGIN)
	                                  ->enable_thumbnail_request_update(MAX_THUMBNAIL_LOAD_REQUEST, SceneType::GAMING);

	if (var_disable_pull_to_refresh) {
		local_feed_videos_view = (new ScrollView(0, 0, 320, 0))->set_views({local_feed_videos_list_view});
		feed_tab_view =
		    (new VerticalListView(0, 0, 320))
		        ->set_views(
		            {(new TextView(0, 0, 320, FEED_RELOAD_BUTTON_HEIGHT))
		                 ->set_text((std::function<std::string()>)[]() {
			                 auto res = LOCALIZED(RELOAD);
			                 if (is_async_task_running(load_subscription_feed)) {
				                 res += " (" + std::to_string(feed_loading_progress) + "/" +
				                        std::to_string(feed_loading_total) + ")";
			                 }
			                 return res;
		                 })
		                 ->set_text_offset(SMALL_MARGIN, -1)
		                 ->set_on_view_released([](View &) {
			                 if (!is_async_task_running(load_subscription_feed)) {
				                 queue_async_task(load_subscription_feed, NULL);
			                 }
		                 })
		                 ->set_get_background_color([](const View &view) -> u32 {
			                 if (is_async_task_running(load_subscription_feed)) {
				                 return LIGHT0_BACK_COLOR;
			                 }
			                 return View::STANDARD_BACKGROUND(view);
		                 }),
		             (new RuleView(0, 0, 320, SMALL_MARGIN))->set_margin(0)->set_get_background_color([](const View &) {
			             return DEFAULT_BACK_COLOR;
		             }),
		             local_feed_videos_view})
		        ->set_draw_order({2, 1, 0});
	} else {
		local_feed_videos_view =
		    (new ScrollView(0, 0, 320, 0))->set_views({local_feed_videos_list_view})->set_pull_to_refresh(true, []() {
			    if (!is_async_task_running(load_subscription_feed)) {
				    queue_async_task(load_subscription_feed, NULL);
			    }
		    });
		feed_tab_view = local_feed_videos_view;
	}

	oauth_feed_videos_list_view = (new VerticalListView(0, 0, 320))
	                                  ->set_margin(SMALL_MARGIN)
	                                  ->enable_thumbnail_request_update(MAX_THUMBNAIL_LOAD_REQUEST, SceneType::GAMING);

	if (var_disable_pull_to_refresh) {
		oauth_feed_videos_view =
		    (new ScrollView(0, 0, 320, 0))->set_views({oauth_feed_videos_list_view, oauth_feed_videos_bottom_view});
	} else {
		oauth_feed_videos_view = (new ScrollView(0, 0, 320, 0))
		                             ->set_views({oauth_feed_videos_list_view, oauth_feed_videos_bottom_view})
		                             ->set_pull_to_refresh(true, []() {
			                             if (!is_async_task_running(load_oauth_subscription_feed)) {
				                             queue_async_task(load_oauth_subscription_feed, NULL);
			                             }
		                             });
	}

	main_tab_view = (new TabView(0, 0, 320, CONTENT_Y_HIGH - TOP_HEIGHT))
	                    ->set_views({Gaming_tab_view, channels_tab_view, feed_tab_view})
	                    ->set_tab_texts<std::function<std::string()>>({[]() { return LOCALIZED(GAMING); }});
	main_view = (new VerticalListView(0, 0, 320))
	                ->set_views({(new CustomView(0, 0, 320, 25))
	                                 ->set_draw([](const CustomView &) { return Search_get_search_bar_view()->draw(); })
	                                 ->set_update([](const CustomView &, Hid_info key) {
		                                 return Search_get_search_bar_view()->update(key);
	                                 }),
	                             main_tab_view})
	                ->set_draw_order({1, 0});

	queue_async_task(load_gaming_page, NULL);

	Gaming_resume("");
	already_init = true;
}
void Gaming_exit(void) {
	already_init = false;
	thread_suspend = false;
	exiting = true;

	resource_lock.lock();

	main_view->recursive_delete_subviews();
	delete main_view;
	main_view = NULL;
	main_tab_view = NULL;
	feed_tab_view = NULL;
	local_feed_videos_view = NULL;
	local_feed_videos_list_view = NULL;
	oauth_feed_videos_view = NULL;
	oauth_feed_videos_list_view = NULL;
	channels_tab_view = NULL;
	local_channels_tab_view = NULL;
	local_channels_list_view = NULL;
	oauth_channels_tab_view = NULL;
	oauth_channels_list_view = NULL;

	resource_lock.unlock();

	logger.info("subsc/exit", "Exited.");
}
void Gaming_suspend(void) { thread_suspend = true; }

static void delete_wrapper_vlist(VerticalListView *vlist, const std::vector<View *> &persistent_views) {
	if (!vlist) {
		return;
	}
	for (auto subview : vlist->views) {
		if (std::find(persistent_views.begin(), persistent_views.end(), subview) == persistent_views.end()) {
			subview->recursive_delete_subviews();
			delete subview;
		}
	}
	vlist->views.clear();
	delete vlist;
}

void Gaming_rebuild_channels_tab(void) {
	if (!already_init) {
		return;
	}

	resource_lock.lock();

	if (channels_tab_view) {
		std::vector<View *> main_views = main_tab_view->views;
		std::vector<View *> persistent_views = {oauth_channels_tab_view, local_channels_tab_view};

		TabView *old_tab = dynamic_cast<TabView *>(channels_tab_view);
		if (old_tab) {
			for (auto view : old_tab->views) {
				if (std::find(persistent_views.begin(), persistent_views.end(), view) == persistent_views.end()) {
					delete_wrapper_vlist(dynamic_cast<VerticalListView *>(view), persistent_views);
				}
			}
			old_tab->views.clear();
			delete old_tab;
		}
		channels_tab_view = NULL;

		oauth_channels_tab_view->set_pull_to_refresh(!var_disable_pull_to_refresh, []() {
			if (!is_async_task_running(load_oauth_subscribed_channels)) {
				queue_async_task(load_oauth_subscribed_channels, NULL);
			}
		});


		channels_tab_view = local_channels_tab_view;
		
		main_views[1] = channels_tab_view;
		main_tab_view->views = main_views;
	}

	resource_lock.unlock();
	var_need_refresh = true;
}

void Gaming_update_local_channels(void) {
	return;	
}

void Gaming_rebuild_feed_tab(void) {
	if (!already_init) {
		return;
	}

	resource_lock.lock();

	if (feed_tab_view) {
		std::vector<View *> main_views = main_tab_view->views;
		std::vector<View *> persistent_views = {local_feed_videos_view, oauth_feed_videos_view};

		TabView *old_tab = dynamic_cast<TabView *>(feed_tab_view);
		if (old_tab) {
			for (auto view : old_tab->views) {
				if (std::find(persistent_views.begin(), persistent_views.end(), view) == persistent_views.end()) {
					delete_wrapper_vlist(dynamic_cast<VerticalListView *>(view), persistent_views);
				}
			}
			old_tab->views.clear();
			delete old_tab;
		} else if (std::find(persistent_views.begin(), persistent_views.end(), feed_tab_view) ==
		           persistent_views.end()) {
			delete_wrapper_vlist(dynamic_cast<VerticalListView *>(feed_tab_view), persistent_views);
		}
		feed_tab_view = NULL;

		if (var_disable_pull_to_refresh) {
			local_feed_videos_view->set_pull_to_refresh(false, nullptr);
			feed_tab_view =
			    (new VerticalListView(0, 0, 320))
			        ->set_views({(new TextView(0, 0, 320, FEED_RELOAD_BUTTON_HEIGHT))
			                         ->set_text((std::function<std::string()>)[]() {
				                         auto res = LOCALIZED(RELOAD);
				                         if (is_async_task_running(load_subscription_feed)) {
					                         res += " (" + std::to_string(feed_loading_progress) + "/" +
					                                std::to_string(feed_loading_total) + ")";
				                         }
				                         return res;
			                         })
			                         ->set_text_offset(SMALL_MARGIN, -1)
			                         ->set_on_view_released([](View &) {
				                         if (!is_async_task_running(load_subscription_feed)) {
					                         queue_async_task(load_subscription_feed, NULL);
				                         }
			                         })
			                         ->set_get_background_color([](const View &view) -> u32 {
				                         if (is_async_task_running(load_subscription_feed)) {
					                         return LIGHT0_BACK_COLOR;
				                         }
				                         return View::STANDARD_BACKGROUND(view);
			                         }),
			                     (new RuleView(0, 0, 320, SMALL_MARGIN))
			                         ->set_margin(0)
			                         ->set_get_background_color([](const View &) { return DEFAULT_BACK_COLOR; }),
			                     local_feed_videos_view})
			        ->set_draw_order({2, 1, 0});
		} else {
			local_feed_videos_view->set_pull_to_refresh(true, []() {
				if (!is_async_task_running(load_subscription_feed)) {
					queue_async_task(load_subscription_feed, NULL);
				}
			});
			feed_tab_view = local_feed_videos_view;
		}


		main_views[2] = feed_tab_view;
		main_tab_view->views = main_views;
	}

	resource_lock.unlock();
	var_need_refresh = true;
}

void Gaming_update_pull_to_refresh(void) {
	if (!already_init) {
		return;
	}

	resource_lock.lock();

	Gaming_tab_view->set_pull_to_refresh(!var_disable_pull_to_refresh, []() {
		if (!is_async_task_running(load_gaming_page)) {
			queue_async_task(load_gaming_page, NULL);
		}
	});

	resource_lock.unlock();
	var_need_refresh = true;
}

void Gaming_resume(std::string arg) {
	(void)arg;

	// main_tab_view->on_resume();
	overlay_menu_on_resume();
	thread_suspend = false;
	var_need_refresh = true;
}

// async functions
static SuccinctVideoView *convert_video_to_view(const YouTubeVideoSuccinct &video) {
	SuccinctVideoView *res = new SuccinctVideoView(0, 0, 320, VIDEO_LIST_THUMBNAIL_HEIGHT);
	res->set_title_lines(truncate_str(video.title, 320 - (VIDEO_LIST_THUMBNAIL_WIDTH + 3), 2, 0.5, 0.5));
	res->set_auxiliary_lines({video.views_str, video.publish_date});
	res->set_bottom_right_overlay(video.duration_text);
	res->set_thumbnail_url(video.thumbnail_url);
	res->set_get_background_color(View::STANDARD_BACKGROUND);
	res->set_on_view_released([video](View &view) {
		clicked_url = video.url;
		clicked_is_video = true;
	});
	return res;
}
static void update_Gaming_bottom_view(bool force_show_loading) {
	delete Gaming_videos_bottom_view;
	if (Gaming_info.has_more_results() || force_show_loading) {
		Gaming_videos_bottom_view = (new TextView(0, 0, 320, DEFAULT_FONT_INTERVAL + SMALL_MARGIN * 2))
		                              ->set_text([]() {
			                              if (Gaming_info.error != "") {
				                              return Gaming_info.error;
			                              } else {
				                              return LOCALIZED(LOADING);
			                              }
		                              })
		                              ->set_x_alignment(TextView::XAlign::CENTER)
		                              ->set_on_drawn([](View &) {
			                              if (!is_async_task_running(load_gaming_page) &&
			                                  !is_async_task_running(load_gaming_page_more) && Gaming_info.error == "") {
				                              queue_async_task(load_gaming_page_more, NULL);
			                              }
		                              });
	} else {
		Gaming_videos_bottom_view = new EmptyView(0, 0, 320, 0);
	}
	Gaming_tab_view->set_views({Gaming_videos_list_view, Gaming_videos_bottom_view});
}

static void update_oauth_feed_bottom_view(bool force_show_loading) {
	delete oauth_feed_videos_bottom_view;
	if (oauth_feed_has_more || force_show_loading) {
		oauth_feed_videos_bottom_view = (new TextView(0, 0, 320, DEFAULT_FONT_INTERVAL + SMALL_MARGIN * 2))
		                                    ->set_text([]() {
			                                    if (oauth_feed_error != "") {
				                                    return oauth_feed_error;
			                                    } else {
				                                    return LOCALIZED(LOADING);
			                                    }
		                                    })
		                                    ->set_x_alignment(TextView::XAlign::CENTER)
		                                    ->set_on_drawn([](View &) {
			        
		                                    });
	} else {
		oauth_feed_videos_bottom_view = new EmptyView(0, 0, 320, 0);
	}
	oauth_feed_videos_view->set_views({oauth_feed_videos_list_view, oauth_feed_videos_bottom_view});
}

static void load_gaming_page(void *) {
	resource_lock.lock();
	update_Gaming_bottom_view(true);
	var_need_refresh = true;
	resource_lock.unlock();

	add_cpu_limit(ADDITIONAL_CPU_LIMIT);
	auto results = youtube_load_gaming_page();
	remove_cpu_limit(ADDITIONAL_CPU_LIMIT);

	logger.info("game", "truncate/view creation start");
	std::vector<View *> new_videos_view;
	for (auto video : results.videos) {
		new_videos_view.push_back(convert_video_to_view(video));
	}
	logger.info("game", "truncate/view creation end");

	resource_lock.lock();
	if (results.error == "") {
		Gaming_info = results;
		Gaming_videos_list_view->recursive_delete_subviews();
		Gaming_videos_list_view->set_views(new_videos_view);
		update_Gaming_bottom_view(false);
	} else {
		Gaming_info.error = results.error;
	}

	if (Gaming_tab_view) {
		Gaming_tab_view->finish_pull_refresh();
	}

	var_need_refresh = true;
	resource_lock.unlock();
}
static void load_gaming_page_more(void *) {
	auto new_result = Gaming_info;
	new_result.load_more_results();

	logger.info("game-c", "truncate/view creation start");
	std::vector<View *> new_videos_view;
	for (size_t i = Gaming_info.videos.size(); i < new_result.videos.size(); i++) {
		new_videos_view.push_back(convert_video_to_view(new_result.videos[i]));
	}
	logger.info("game-c", "truncate/view creation end");

	resource_lock.lock();
	Gaming_info = new_result;
	if (new_result.error == "") {
		Gaming_videos_list_view->views.insert(Gaming_videos_list_view->views.end(), new_videos_view.begin(),
		                                    new_videos_view.end());
		update_Gaming_bottom_view(false);
	}
	resource_lock.unlock();
}
static void load_subscription_feed(void *) {
	return;
}

static void load_oauth_subscription_feed(void *) {
	return;
}

static void load_oauth_subscription_feed_more(void *) {
	return;
}

static void update_subscribed_channels(void *) {
	return;
}

static void update_oauth_subscribed_channels() {
	return;
}

static void load_oauth_subscribed_channels(void *) {
	return;
}

void Gaming_draw(void) {
	Hid_info key;
	Util_hid_query_key_state(&key);

	thumbnail_set_active_scene(SceneType::GAMING);

	bool video_playing_bar_show = video_is_playing();
	CONTENT_Y_HIGH = video_playing_bar_show ? 240 - VIDEO_PLAYING_BAR_HEIGHT : 240;
	main_tab_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT);

	if (var_need_refresh || !var_eco_mode) {
		var_need_refresh = false;
		Draw_frame_ready();
		video_draw_top_screen();

		Draw_screen_ready(2, DEFAULT_BACK_COLOR);

		resource_lock.lock();
		main_view->draw();
		resource_lock.unlock();

		if (video_playing_bar_show) {
			video_draw_playing_bar();
		}
		draw_overlay_menu(CONTENT_Y_HIGH - OVERLAY_MENU_ICON_SIZE - main_tab_view->tab_selector_height);


		if (Util_err_query_error_show_flag()) {
			Util_err_draw();
		}

		Draw_touch_pos();

		Draw_apply_draw();
	} else {
		gspWaitForVBlank();
	}

	resource_lock.lock();

	if (Util_err_query_error_show_flag()) {
		Util_err_main(key);
	} else {
		update_overlay_menu(&key);

		Gaming_tab_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height);

		TabView *channels_tab_as_tabview = dynamic_cast<TabView *>(channels_tab_view);
		if (channels_tab_as_tabview) {
			local_channels_tab_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
			                                               main_tab_view->tab_selector_height -
			                                               channels_tab_as_tabview->tab_selector_height);
			oauth_channels_tab_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
			                                               main_tab_view->tab_selector_height -
			                                               channels_tab_as_tabview->tab_selector_height);
		} else {
			local_channels_tab_view->update_y_range(0,
			                                        CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height);
		}

		FixedHeightView *channels_fixed = dynamic_cast<FixedHeightView *>(channels_tab_view);
		if (channels_fixed) {
			channels_fixed->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height);
		}

		TabView *feed_tab_as_tabview = dynamic_cast<TabView *>(feed_tab_view);
		if (feed_tab_as_tabview) {
			if (var_disable_pull_to_refresh) {
				local_feed_videos_view->update_y_range(
				    0, CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height -
				           feed_tab_as_tabview->tab_selector_height - FEED_RELOAD_BUTTON_HEIGHT - SMALL_MARGIN);
				oauth_feed_videos_view->update_y_range(
				    0, CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height -
				           feed_tab_as_tabview->tab_selector_height - FEED_RELOAD_BUTTON_HEIGHT - SMALL_MARGIN);
			} else {
				local_feed_videos_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
				                                              main_tab_view->tab_selector_height -
				                                              feed_tab_as_tabview->tab_selector_height);
				oauth_feed_videos_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
				                                              main_tab_view->tab_selector_height -
				                                              feed_tab_as_tabview->tab_selector_height);
			}
		} else {
			VerticalListView *feed_list = dynamic_cast<VerticalListView *>(feed_tab_view);
			if (feed_list && var_disable_pull_to_refresh) {
				local_feed_videos_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
				                                              main_tab_view->tab_selector_height -
				                                              FEED_RELOAD_BUTTON_HEIGHT - SMALL_MARGIN);
			} else {
				local_feed_videos_view->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT -
				                                              main_tab_view->tab_selector_height);
			}
		}

		FixedHeightView *feed_fixed = dynamic_cast<FixedHeightView *>(feed_tab_view);
		if (feed_fixed) {
			feed_fixed->update_y_range(0, CONTENT_Y_HIGH - TOP_HEIGHT - main_tab_view->tab_selector_height);
		}
		main_view->update(key);
		if (clicked_url != "") {
			global_intent.next_scene = clicked_is_video ? SceneType::VIDEO_PLAYER : SceneType::CHANNEL;
			global_intent.arg = clicked_url;
			clicked_url = "";
		}
		if (video_playing_bar_show) {
			video_update_playing_bar(key);
		}

		if (key.p_a) {
			Search_show_search_keyboard();
		}

		if (key.p_b) {
			global_intent.next_scene = SceneType::BACK;
		}
	}
	resource_lock.unlock();
}
