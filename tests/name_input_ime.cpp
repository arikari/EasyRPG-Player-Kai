#include <sstream>
#include <string>
#include "doctest.h"
#include "filesystem_stream.h"
#include "game_config.h"

TEST_SUITE_BEGIN("NameInputIme");

TEST_CASE("Name input config enforces mutual exclusion") {
	Game_ConfigPlayer config;

	CHECK(config.extra_pinyin_input.Get());
	CHECK_FALSE(config.extra_ime_input.Get());
	CHECK(config.GetEffectiveNameInputMode(true) == NameInputMode::Pinyin);

	config.extra_pinyin_input.Set(false);
	config.extra_ime_input.Set(true);
	CHECK(config.GetEffectiveNameInputMode(true) == NameInputMode::Ime);
	CHECK(config.GetEffectiveNameInputMode(false) == NameInputMode::None);

	config.NormalizeNameInputConfig();
	CHECK(config.extra_ime_input.Get());
	CHECK_FALSE(config.extra_pinyin_input.Get());

	config.extra_ime_input.Set(false);
	config.extra_pinyin_input.Set(true);
	CHECK(config.GetEffectiveNameInputMode(true) == NameInputMode::Pinyin);
	CHECK(config.GetEffectiveNameInputMode(false) == NameInputMode::Pinyin);

	config.extra_ime_input.Set(true);
	config.extra_pinyin_input.Set(true);
	CHECK(config.GetEffectiveNameInputMode(true) == NameInputMode::Ime);
	CHECK(config.GetEffectiveNameInputMode(false) == NameInputMode::Pinyin);

	config.NormalizeNameInputConfig();
	CHECK(config.extra_ime_input.Get());
	CHECK_FALSE(config.extra_pinyin_input.Get());
}

TEST_CASE("Name input config load normalizes conflicting INI") {
	Game_Config config;
	Filesystem_Stream::InputStream ini(
		new std::stringbuf("[Player]\nExtraPinyinInput=true\nExtraImeInput=true\n"),
		"test.ini");
	config.LoadFromStream(ini);

	CHECK(config.player.extra_ime_input.Get());
	CHECK_FALSE(config.player.extra_pinyin_input.Get());
	CHECK(config.player.GetEffectiveNameInputMode(true) == NameInputMode::Ime);
}

TEST_CASE("Legacy pinyin config remains unchanged without IME key") {
	Game_Config config;
	Filesystem_Stream::InputStream ini(
		new std::stringbuf("[Player]\nExtraPinyinInput=true\n"),
		"test.ini");
	config.LoadFromStream(ini);

	CHECK_FALSE(config.player.extra_ime_input.Get());
	CHECK(config.player.extra_pinyin_input.Get());
	CHECK(config.player.GetEffectiveNameInputMode(true) == NameInputMode::Pinyin);

	Game_Config disabled;
	Filesystem_Stream::InputStream ini_disabled(
		new std::stringbuf("[Player]\nExtraPinyinInput=false\n"),
		"test.ini");
	disabled.LoadFromStream(ini_disabled);

	CHECK_FALSE(disabled.player.extra_ime_input.Get());
	CHECK_FALSE(disabled.player.extra_pinyin_input.Get());
	CHECK(disabled.player.GetEffectiveNameInputMode(true) == NameInputMode::None);
}

TEST_SUITE_END();