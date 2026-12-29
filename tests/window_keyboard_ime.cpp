#include <string>
#include "bitmap.h"
#include "doctest.h"
#include "graphics.h"
#include "pixel_format.h"
#include "ui_localization.h"
#include "window_keyboard.h"

TEST_SUITE_BEGIN("WindowKeyboardIme");

TEST_CASE("IME keyboard page is compact and exposes the IME input sentinel") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		CHECK(Window_Keyboard::Ime < Window_Keyboard::MODE_END);
		CHECK(Window_Keyboard::layouts[Window_Keyboard::Ime].key_text == "<IME>");
		CHECK(Window_Keyboard::layouts[Window_Keyboard::Ime].items[0][0] == Window_Keyboard::IME_INPUT);
		CHECK(Window_Keyboard::layouts[Window_Keyboard::Ime].items[0][6] == Window_Keyboard::NEXT_PAGE);
		CHECK(Window_Keyboard::layouts[Window_Keyboard::Ime].items[0][8] == Window_Keyboard::DONE);

		Window_Keyboard keyboard(0, 0, 256, 160);
		keyboard.SetMode(Window_Keyboard::Ime, Window_Keyboard::Letter);
		CHECK(keyboard.GetHeight() == 32);
		CHECK(keyboard.GetSelected() == Window_Keyboard::IME_INPUT);
		CHECK(keyboard.GetDisplayKey(0, 0) == "IME");

		keyboard.SetMode(Window_Keyboard::Letter, Window_Keyboard::Symbol);
		CHECK(keyboard.GetHeight() == 160);
	}
	Graphics::Quit();
}

TEST_SUITE_END();