#include "bitmap.h"
#include "graphics.h"
#include "mock_game.h"
#include "pixel_format.h"
#include "window_numberinput.h"
#include "doctest.h"

TEST_SUITE_BEGIN("SettingsInput");

TEST_CASE("Fixed decimal speed input keeps one decimal digit and clamps to range") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		Window_FixedDecimalInput input(0, 0, 128, 32);
		input.SetRange(0.1, 100.0);

		input.SetValue(43.8);
		CHECK(input.GetMaxDigits() == 4);
		CHECK(input.GetValue() == doctest::Approx(43.8));

		input.SetValue(0.0);
		CHECK(input.GetValue() == doctest::Approx(0.1));

		input.SetValue(100.0);
		CHECK(input.GetValue() == doctest::Approx(100.0));

		input.SetValue(123.4);
		CHECK(input.GetValue() == doctest::Approx(100.0));
	}
	Graphics::Quit();
}

TEST_SUITE_END();
