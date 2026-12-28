#include <sstream>
#include <string>
#include <vector>
#include "doctest.h"
#include "filesystem_stream.h"
#include "game_config.h"

TEST_SUITE_BEGIN("MediaAccelerationConfig");

TEST_CASE("Fast-forward media options default off and load from INI") {
	Game_ConfigPlayer defaults;
	CHECK_FALSE(defaults.extra_fast_forward_bgm.Get());
	CHECK_FALSE(defaults.extra_fast_forward_se.Get());
	CHECK_FALSE(defaults.extra_fast_forward_movie.Get());

	const std::string ini = "[Player]\n"
		"ExtraFastForwardBgm=1\n"
		"ExtraFastForwardSe=1\n"
		"ExtraFastForwardMovie=1\n";
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::vector<uint8_t>(ini.begin(), ini.end())), "config.ini");
	Game_Config config;
	config.LoadFromStream(stream);

	CHECK(config.player.extra_fast_forward_bgm.Get());
	CHECK(config.player.extra_fast_forward_se.Get());
	CHECK(config.player.extra_fast_forward_movie.Get());
}

TEST_CASE("Fast-forward media options accept Android ini4j formatting") {
	const std::string ini = "[Player]\n"
		"ExtraFastForwardBgm = 1\n"
		"ExtraFastForwardSe = 0\n"
		"ExtraFastForwardMovie = 1\n";
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::vector<uint8_t>(ini.begin(), ini.end())), "config.ini");
	Game_Config config;
	config.LoadFromStream(stream);

	CHECK(config.player.extra_fast_forward_bgm.Get());
	CHECK_FALSE(config.player.extra_fast_forward_se.Get());
	CHECK(config.player.extra_fast_forward_movie.Get());
}

TEST_CASE("Fast-forward media options serialize under Player") {
	Game_ConfigPlayer cfg;
	REQUIRE(cfg.extra_fast_forward_bgm.Set(true));
	REQUIRE(cfg.extra_fast_forward_se.Set(true));
	REQUIRE(cfg.extra_fast_forward_movie.Set(true));

	std::ostringstream out;
	cfg.extra_fast_forward_bgm.ToIni(out);
	cfg.extra_fast_forward_se.ToIni(out);
	cfg.extra_fast_forward_movie.ToIni(out);
	const std::string text = out.str();

	CHECK(text.find("ExtraFastForwardBgm=1\n") != std::string::npos);
	CHECK(text.find("ExtraFastForwardSe=1\n") != std::string::npos);
	CHECK(text.find("ExtraFastForwardMovie=1\n") != std::string::npos);
}

TEST_SUITE_END();
