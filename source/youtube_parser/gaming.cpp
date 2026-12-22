#include "internal_common.hpp"
#include "parser.hpp"
#include "../oauth/oauth.hpp"

YouTubeGamingResult youtube_load_gaming_page() {
	YouTubeGamingResult res;

	const bool authenticated = OAuth::is_authenticated();
	if (authenticated) {
		OAuth::refresh_access_token();
	}

	/* Couldn't figure out how to make a request to Android Gaming, did WEB at first, but it is a very large JSON and hard to parse, MWEB is around half the size. */
	std::string post_content =
		R"({"context": {"client": {"hl": "$0", "gl": "$1", "clientName": "MWEB", "clientVersion": "2.20261201.01.00"}}, "browseId": "UCOpNcN46UbXVtpKMrmU4Abg"})";
	str_replace_all(post_content, "$0", language_code);
	str_replace_all(post_content, "$1", country_code);

	std::map<std::string, std::string> headers;
	if (authenticated) {
		headers["Authorization"] = "Bearer " + OAuth::get_access_token();
	}

	/* This is 'MWEB' so it will be differently structured then the rest! */
	access_and_parse_json(
	    [&]() { return http_post_json(get_innertube_api_url("browse"), post_content, headers); },
	    [&](Document &json_root, RJson yt_result) {
		    res.visitor_data = yt_result["responseContext"]["visitorData"].string_value();

		    for (auto tab : yt_result["contents"]["singleColumnBrowseResultsRenderer"]["tabs"].array_items()) {
			    if (tab["tabRenderer"]["content"].has_key("sectionListRenderer")) {
				    auto section_list = tab["tabRenderer"]["content"]["sectionListRenderer"];
				    
					for (auto section : section_list["contents"].array_items()) {
					    if (section.has_key("itemSectionRenderer")) {
							logger.info("gaming/Parser", "Section has itemSectionRenderer!");

							/*  This was a bit confusing for me at first. So in MWEB the has multiple itemSectionRenderer like Android. But inside
								they're sometimes different structures so we are just going to go with the ones that have a 'horizontalCardListRenderer' in contents directly (for now)!
							*/
							if (section["itemSectionRenderer"].has_key("contents")) { 

								/* We are inside the itemSectionRenderer, after this we will look for the right one!!*/
								logger.info("gaming/Parser", "Has contents in a itemSectionRenderer!");

								/* There is normally one but I think somtimes more than 1!  */
								for (auto horizontal_card : section["itemSectionRenderer"]["contents"].array_items()) {
									logger.info("gaming/Parser", "Looping through horizontalCardListRenderers!");

									/* They're cards inside of it with videos! */
									if (horizontal_card["horizontalCardListRenderer"].has_key("cards")) { 
										logger.info("gaming/Parser", "Has cards in a horizontalCardListRenderer!");

										for (auto item : horizontal_card["horizontalCardListRenderer"]["cards"].array_items()) {
											if (item.has_key("videoCardRenderer")) {
												logger.info("gaming/Parser", "Found a videoCardRenderer!");

												res.videos.push_back(parse_succinct_video_mweb(item["videoCardRenderer"]));
											}
										}
									}

								}
							}
					    }
				    }
			    }
		    }
	    },
	    [&](const std::string &error) {
		    res.error = "[game] " + error;
		    debug_error(res.error);
	    });

	return res;
}
void YouTubeGamingResult::load_more_results() {
	if (continue_token == "") {
		error = "[game] continue token not set";
	}
	if (visitor_data == "") {
		error = "[game] visitor data not set";
	}
	if (error != "") {
		debug_error(error);
		return;
	}

	const bool authenticated = OAuth::is_authenticated();
	if (authenticated) {
		OAuth::refresh_access_token();
	}

	std::string post_content =
	    R"({"context": {"client": {"hl": "$0", "gl": "$1", "clientName": "ANDROID_VR", "clientVersion": "1.65.10", "deviceMake": "Oculus", "deviceModel": "Quest 3", "osName": "Android", "osVersion": "14", "androidSdkVersion": "34", "visitorData": "$2"}}, "continuation": "$3"})";
	str_replace_all(post_content, "$0", language_code);
	str_replace_all(post_content, "$1", country_code);
	str_replace_all(post_content, "$2", visitor_data);
	str_replace_all(post_content, "$3", continue_token);

	continue_token = "";

	std::map<std::string, std::string> headers;
	if (authenticated) {
		headers["Authorization"] = "Bearer " + OAuth::get_access_token();
	}

	access_and_parse_json(
	    [&]() { return http_post_json(get_innertube_api_url("browse"), post_content, headers); },
	    [&](Document &json_root, RJson yt_result) {
		    if (yt_result["responseContext"]["visitorData"].string_value() != "") {
			    visitor_data = yt_result["responseContext"]["visitorData"].string_value();
		    }

		    if (yt_result.has_key("continuationContents")) {
			    auto section_continuation = yt_result["continuationContents"]["sectionListContinuation"];

			    for (auto section : section_continuation["contents"].array_items()) {
				    if (section.has_key("shelfRenderer")) {
					    for (auto item :
					         section["shelfRenderer"]["content"]["verticalListRenderer"]["items"].array_items()) {
						    if (item.has_key("compactVideoRenderer")) {
							    videos.push_back(parse_succinct_video(item["compactVideoRenderer"]));
						    }
					    }
				    }
			    }

			    if (section_continuation.has_key("continuations")) {
				    for (auto continuation : section_continuation["continuations"].array_items()) {
					    if (continuation.has_key("nextContinuationData")) {
						    continue_token = continuation["nextContinuationData"]["continuation"].string_value();
						    break;
					    }
				    }
			    }
		    }
	    },
	    [&](const std::string &error) { debug_error((this->error = "[game-c] " + error)); });
}
