#include "bitmap.h"
#include "cmdline_parser.h"
#include "doctest.h"
#include "filesystem_stream.h"
#include "game_config_game.h"
#include "maniac_picture_renderer.h"
#include "player.h"

#include <sstream>
#include <string>
#include <vector>

namespace {

void FillOpaque(Bitmap& bitmap, Color color) {
	for (int y = 0; y < bitmap.GetHeight(); ++y) {
		for (int x = 0; x < bitmap.GetWidth(); ++x) {
			bitmap.SetColorAt(x, y, color);
		}
	}
}

lcf::rpg::SavePicture MakePicture() {
	lcf::rpg::SavePicture picture;
	picture.spritesheet_cols = 1;
	picture.spritesheet_rows = 1;
	picture.spritesheet_frame = 0;
	picture.current_top_trans = 0.0;
	picture.finish_bot_trans = 0;
	picture.current_magnify = 100.0;
	picture.maniac_current_magnify_height = 100.0;
	picture.current_rotation = 0.0;
	picture.effect_mode = 0;
	return picture;
}

struct BitmapFormatGuard {
	BitmapFormatGuard()
		: pixel(Bitmap::pixel_format)
		, opaque(Bitmap::opaque_pixel_format)
		, image(Bitmap::image_format)
		, opaque_image(Bitmap::opaque_image_format)
	{
		Bitmap::SetFormat(format_R8G8B8A8_a().format());
	}

	~BitmapFormatGuard() {
		Bitmap::pixel_format = pixel;
		Bitmap::opaque_pixel_format = opaque;
		Bitmap::image_format = image;
		Bitmap::opaque_image_format = opaque_image;
	}

	DynamicFormat pixel;
	DynamicFormat opaque;
	DynamicFormat image;
	DynamicFormat opaque_image;
};

struct PictureAlphaGuard {
	explicit PictureAlphaGuard(int value)
		: previous(Player::game_config.picture_alpha.Get())
	{
		Player::game_config.picture_alpha.Set(value);
	}

	~PictureAlphaGuard() {
		Player::game_config.picture_alpha.Set(previous);
	}

	int previous;
};

} // namespace

TEST_SUITE_BEGIN("ManiacPictureAlpha");

TEST_CASE("PictureAlpha defaults to enabled and disables at zero") {
	Game_ConfigGame config;
	CHECK(config.picture_alpha.Get() == 1);

	Filesystem_Stream::InputStream ini(new std::stringbuf("[Patch]\nPictureAlpha=0\n"), "test.ini");
	config.LoadFromStream(ini);
	CHECK(config.picture_alpha.Get() == 0);
	CHECK(!config.patch_override);

	std::vector<std::string> args = { "player", "--picture-alpha", "0" };
	CmdlineParser parser(args);
	Game_ConfigGame cli_config;
	cli_config.LoadFromArgs(parser);
	CHECK(cli_config.picture_alpha.Get() == 0);
	CHECK(!cli_config.patch_override);
}

TEST_CASE("Maniac picture direct copy blends source alpha when enabled") {
	BitmapFormatGuard format_guard;
	PictureAlphaGuard alpha_guard(1);

	auto dest = Bitmap::Create(2, 2, false);
	FillOpaque(*dest, Color(0, 0, 255, 255));

	auto source = Bitmap::Create(2, 2, true);
	source->SetManiacColorAt(0, 0, Color(255, 0, 0, 128));
	source->SetManiacColorAt(1, 0, Color(0, 255, 0, 0));
	source->SetManiacColorAt(0, 1, Color(255, 255, 255, 255));
	source->SetManiacColorAt(1, 1, Color(100, 150, 200, 64));

	auto picture = MakePicture();
	ManiacPicture::Draw(*dest, *source, picture, 1, 1, true);

	const Color blended_partial = dest->GetColorAt(0, 0);
	const Color blended_transparent = dest->GetColorAt(1, 0);
	const Color blended_opaque = dest->GetColorAt(0, 1);
	const Color blended_quarter = dest->GetColorAt(1, 1);

	Player::game_config.picture_alpha.Set(0);
	FillOpaque(*dest, Color(0, 0, 255, 255));
	ManiacPicture::Draw(*dest, *source, picture, 1, 1, true);

	CHECK(blended_partial == Color(128, 0, 127, 255));
	CHECK(blended_transparent == Color(0, 0, 255, 255));
	CHECK(blended_opaque == Color(255, 255, 255, 255));
	CHECK(blended_quarter == Color(25, 38, 241, 255));
	CHECK(dest->GetColorAt(0, 0) == Color(255, 0, 0, 255));
	CHECK(dest->GetColorAt(1, 0) == Color(0, 0, 255, 255));
	CHECK(dest->GetColorAt(1, 1) == Color(100, 150, 200, 255));

	// PictureAlpha applies the PNG alpha channel even without the legacy chromakey flag.
	Player::game_config.picture_alpha.Set(1);
	FillOpaque(*dest, Color(0, 0, 255, 255));
	ManiacPicture::Draw(*dest, *source, picture, 1, 1, false);
	CHECK(dest->GetColorAt(0, 0) == Color(128, 0, 127, 255));
	CHECK(dest->GetColorAt(1, 0) == Color(0, 0, 255, 255));
}

TEST_CASE("Maniac picture scaled rendering blends source alpha when enabled") {
	BitmapFormatGuard format_guard;
	PictureAlphaGuard alpha_guard(1);

	auto dest = Bitmap::Create(3, 3, false);
	FillOpaque(*dest, Color(0, 0, 255, 255));

	auto source = Bitmap::Create(1, 1, true);
	source->SetManiacColorAt(0, 0, Color(255, 0, 0, 128));

	auto picture = MakePicture();
	picture.current_magnify = 200.0;
	picture.maniac_current_magnify_height = 200.0;
	ManiacPicture::Draw(*dest, *source, picture, 1, 1, true);

	const Color blended = dest->GetColorAt(1, 1);
	const Color blended_corner = dest->GetColorAt(2, 2);
	const Color untouched = dest->GetColorAt(0, 0);

	Player::game_config.picture_alpha.Set(0);
	FillOpaque(*dest, Color(0, 0, 255, 255));
	ManiacPicture::Draw(*dest, *source, picture, 1, 1, true);

	CHECK(blended == Color(128, 0, 127, 255));
	CHECK(blended_corner == Color(128, 0, 127, 255));
	CHECK(untouched == Color(0, 0, 255, 255));
	CHECK(dest->GetColorAt(0, 0) == Color(0, 0, 255, 255));
	CHECK(dest->GetColorAt(1, 1) == Color(255, 0, 0, 255));
	CHECK(dest->GetColorAt(2, 2) == Color(255, 0, 0, 255));
}

TEST_SUITE_END();
