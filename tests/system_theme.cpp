#include <sstream>
#include <string>
#include <vector>
#include "bitmap.h"
#include "color.h"
#include "doctest.h"
#include "filesystem_stream.h"
#include "game_config.h"
#include "graphics.h"
#include "mock_game.h"
#include "pixel_format.h"
#include "player.h"
#include "window.h"
#include "window_help.h"

TEST_SUITE_BEGIN("SystemTheme");

TEST_CASE("System theme pattern defaults to stretch and round-trips") {
	Game_ConfigPlayer defaults;
	CHECK(defaults.extra_system_theme_pattern.Get() == ConfigEnum::ExtraSystemThemePattern::Stretch);

	const std::string ini = "[Player]\n"
		"ExtraSystemThemePattern=tile\n";
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::vector<uint8_t>(ini.begin(), ini.end())), "config.ini");
	Game_Config config;
	config.LoadFromStream(stream);
	CHECK(config.player.extra_system_theme_pattern.Get() == ConfigEnum::ExtraSystemThemePattern::Tile);

	Game_ConfigPlayer cfg;
	REQUIRE(cfg.extra_system_theme_pattern.Set(ConfigEnum::ExtraSystemThemePattern::None));
	std::ostringstream out;
	cfg.extra_system_theme_pattern.ToIni(out);
	CHECK(out.str() == "ExtraSystemThemePattern=none\n");
}

TEST_CASE("Window supports tile, stretch, and no background pattern") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		auto windowskin = Bitmap::Create(160, 80, true);
		windowskin->Fill(Color(255, 0, 0, 255));
		auto dst = Bitmap::Create(32, 32, Color(0, 0, 255, 255));

		Window window;
		window.SetX(0);
		window.SetY(0);
		window.SetWidth(32);
		window.SetHeight(32);
		window.SetWindowskin(windowskin);

		window.SetStretch(true);
		window.Draw(*dst);
		CHECK(window.GetBackgroundMode() == Window::BackgroundMode::Stretch);
		auto color = dst->GetColorAt(16, 16);
		CHECK(color.red > 200);
		CHECK(color.blue == 0);

		window.SetStretch(false);
		dst->Fill(Color(0, 0, 255, 255));
		window.Draw(*dst);
		CHECK(window.GetBackgroundMode() == Window::BackgroundMode::Tile);
		color = dst->GetColorAt(16, 16);
		CHECK(color.red > 200);
		CHECK(color.blue == 0);

		window.SetBackgroundMode(Window::BackgroundMode::None);
		dst->Fill(Color(0, 0, 255, 255));
		window.Draw(*dst);
		CHECK(window.GetBackgroundMode() == Window::BackgroundMode::None);
		color = dst->GetColorAt(16, 16);
		CHECK(color.red == 0);
		CHECK(color.blue > 200);
	}
	Graphics::Quit();
}

TEST_CASE("Window_Base refreshes theme pattern mode before drawing") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		const auto original_mode = Player::player_config.extra_system_theme_pattern.Get();
		struct RestoreMode {
			ConfigEnum::ExtraSystemThemePattern mode;
			~RestoreMode() {
				Player::player_config.extra_system_theme_pattern.Set(mode);
			}
		} restore{original_mode};

		REQUIRE(Player::player_config.extra_system_theme_pattern.Set(ConfigEnum::ExtraSystemThemePattern::Stretch));
		Window_Help window(0, 0, 32, 32);
		CHECK(window.GetBackgroundMode() == Window::BackgroundMode::Stretch);

		// Emulate changing the setting while this window stays alive and is not Updated.
		REQUIRE(Player::player_config.extra_system_theme_pattern.Set(ConfigEnum::ExtraSystemThemePattern::None));
		auto dst = Bitmap::Create(32, 32, Color(0, 0, 255, 255));
		window.Draw(*dst);
		CHECK(window.GetBackgroundMode() == Window::BackgroundMode::None);
		auto color = dst->GetColorAt(16, 16);
		CHECK(color.red == 0);
		CHECK(color.blue > 200);
	}
	Graphics::Quit();
}

TEST_SUITE_END();
