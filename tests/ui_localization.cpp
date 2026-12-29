#include <sstream>
#include <string>
#include <vector>
#include "bitmap.h"
#include "doctest.h"
#include "filesystem_stream.h"
#include "font.h"
#include "game_config.h"
#include "pixel_format.h"
#include "text.h"
#include "ui_localization.h"

TEST_SUITE_BEGIN("UiLocalization");

TEST_CASE("UiLanguage config defaults to auto and round-trips") {
	Game_ConfigPlayer defaults;
	CHECK(defaults.ui_language.Get() == "auto");

	const std::string ini = "[Player]\n"
		"UiLanguage=zh-CN\n";
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::vector<uint8_t>(ini.begin(), ini.end())), "config.ini");
	Game_Config config;
	config.LoadFromStream(stream);
	CHECK(config.player.ui_language.Get() == "zh-CN");

	Game_ConfigPlayer cfg;
	REQUIRE(cfg.ui_language.Set("en"));
	std::ostringstream out;
	cfg.ui_language.ToIni(out);
	CHECK(out.str() == "UiLanguage=en\n");
}

TEST_CASE("Locale normalization and fallback rules") {
	CHECK(UiTr::NormalizeLanguageCode("en-US") == "en");
	CHECK(UiTr::NormalizeLanguageCode("zh_CN.UTF-8") == "zh-Hans");
	CHECK(UiTr::NormalizeLanguageCode("zh-Hans-CN") == "zh-Hans");
	CHECK(UiTr::NormalizeLanguageCode("zh-TW") == "zh-Hant");
	CHECK(UiTr::NormalizeLanguageCode("ja-JP") == "ja");
	CHECK(UiTr::NormalizeLanguageCode("") == "");

	CHECK(UiTr::ResolveLanguage("auto", "zh-CN") == "zh-Hans");
	CHECK(UiTr::ResolveLanguage("auto", "en-US") == "en");
	CHECK(UiTr::ResolveLanguage("auto", "zh-TW") == "en");
	CHECK(UiTr::ResolveLanguage("auto", "ja-JP") == "en");
	CHECK(UiTr::ResolveLanguage("", "") == "en");
	CHECK(UiTr::ResolveLanguage("zh-Hans", "en-US") == "zh-Hans");
	CHECK(UiTr::ResolveLanguage("zh-Hant", "zh-TW") == "en");
	CHECK(UiTr::ResolveLanguage("bogus", "en-US") == "en");
}

TEST_CASE("UI catalog lookup and fallback") {
	UiTr::Initialize("en");
	CHECK(UiTr::GetLanguage() == "en");
	CHECK(UiTr::Get("Games") == "Games");
	CHECK(UiTr::Get("UI Language") == "UI Language");
	CHECK(UiTr::Get("debug_menu", "Save") == "Save");
	CHECK(UiTr::Get("debug_picture", "Multiply") == "Multiply");

	REQUIRE(UiTr::SetLanguage("zh-CN"));
	CHECK(UiTr::GetLanguage() == "zh-Hans");
	CHECK(UiTr::Get("Games") == "游戏");
	CHECK(UiTr::Get("UI Language") == "界面语言");
	CHECK(UiTr::Get("Select the System graphic used by the EasyRPG Player interface") == "选择 EasyRPG Player 界面使用的 System 图像");
	CHECK(UiTr::Get("debug_menu", "Save") == "保存");
	CHECK(UiTr::Get("debug_menu", "Map {}: {}") == "地图 {}：{}");
	CHECK(UiTr::Get("debug_menu", "{}Main") == "{}主解释器");
	CHECK(UiTr::Get("debug_varlist", "Party") == "全体");
	CHECK(UiTr::Get("debug_stringview", "Pretty Print:") == "格式化输出：");
	CHECK(UiTr::Get("debug_interpreter", "[(EV{:04d}) from another map..]") == "[（EV{:04d}）来自其他地图..]");
	CHECK(UiTr::Get("debug_picture", "Multiply") == "正片叠底");
	CHECK(UiTr::Get("debug_picture", "Overlay") == "叠加");
	CHECK(UiTr::Get("input_buttons.name", "Multiply") == "乘号");
	CHECK(UiTr::Get("video_config", "Overlay") == "叠加显示");
	CHECK(UiTr::Get("common", "[ON]") == "[开启]");
	CHECK(UiTr::Get("input_buttons.help", "Run the game at x{} speed") == "以 x{} 倍速度运行游戏");
	CHECK(UiTr::Get("Key not present in catalog") == "Key not present in catalog");
	CHECK(UiTr::GetLanguageDisplayName("auto") == "跟随系统");
	CHECK(UiTr::GetLanguageDisplayName("en") == "English");

	REQUIRE(UiTr::SetLanguage("zh-Hant"));
	CHECK(UiTr::GetLanguage() == "en");
	CHECK(UiTr::Get("Games") == "Games");
	CHECK(UiTr::GetLanguageDisplayName("auto") == "Follow System");

	UiTr::SetLanguage("en");
	CHECK(UiTr::GetLanguage() == "en");
}

TEST_CASE("Text wrapping keeps lines within width") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	const std::string text = "EasyRPG Player is a RPG Maker 2000/2003 interpreter.";
	const auto lines = UiTr::WrapText(text, 240);
	REQUIRE(lines.size() >= 2);
	for (const auto& line: lines) {
		CHECK(Text::GetSize(*Font::Default(), line).width <= 240);
		CHECK_FALSE(line.empty());
	}
}

TEST_SUITE_END();
