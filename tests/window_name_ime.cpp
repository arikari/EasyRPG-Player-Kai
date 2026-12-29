#include <string>
#include "bitmap.h"
#include "doctest.h"
#include "font.h"
#include "graphics.h"
#include "mock_game.h"
#include "pixel_format.h"
#include "player.h"
#include "text.h"
#include "window_name.h"

namespace {

struct EncodingGuard {
	explicit EncodingGuard(std::string value) : previous(std::move(Player::encoding)) {
		Player::encoding = std::move(value);
	}
	~EncodingGuard() {
		Player::encoding = std::move(previous);
	}
	std::string previous;
};

} // namespace

TEST_SUITE_BEGIN("WindowNameIme");

TEST_CASE("Composition is displayed separately from committed name") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		Window_Name window(0, 0, 192, 32);
		window.Set("Ab");
		window.SetComposition("ni");

		CHECK(window.Get() == "Ab");
		CHECK(window.GetComposition() == "ni");

		window.SetComposition("");
		CHECK(window.GetComposition().empty());
		CHECK(window.Get() == "Ab");

		window.SetComposition("hao");
		window.Set("X");
		CHECK(window.GetComposition().empty());
		CHECK(window.Get() == "X");
	}
	Graphics::Quit();
}

TEST_CASE("AppendCommitted filters controls and enforces width incrementally") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		EncodingGuard encoding("CP936");
		Window_Name window(0, 0, 192, 32);
		bool truncated = false;

		CHECK(window.AppendCommitted("a\nb\tc", truncated));
		CHECK_FALSE(truncated);
		CHECK(window.Get() == "abc");

		window.Set("");
		truncated = false;
		CHECK(window.AppendCommitted("中中中中中中", truncated));
		CHECK_FALSE(truncated);
		CHECK(window.Get().size() == 18);

		CHECK_FALSE(window.AppendCommitted("中", truncated));
		CHECK(truncated);
		CHECK(window.Get().size() == 18);

		window.Set("");
		truncated = false;
		CHECK_FALSE(window.AppendCommitted("😀", truncated));
		CHECK(truncated);
		CHECK(window.Get().empty());
	}
	Graphics::Quit();
}

TEST_CASE("Input cursor marks the insertion point after visible text") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		Window_Name window(0, 0, 192, 32);
		window.Set("Ab");
		window.SetComposition("ni");
		window.SetInputCursorVisible(true);

		const int text_width = Text::GetSize(*Font::Default(), window.Get()).width
			+ Text::GetSize(*Font::Default(), window.GetComposition()).width;
		const int cursor_x = text_width + 2;
		const auto contents = window.GetContents();
		const Color composition_caret_shadow = contents->GetColorAt(cursor_x, 2);
		const Color composition_caret = contents->GetColorAt(cursor_x + 1, 2);
		CHECK(composition_caret_shadow == Color(0, 0, 0, 255));
		CHECK(composition_caret.alpha == 255);
		CHECK(composition_caret.red >= 250);
		CHECK(composition_caret.green >= 250);
		CHECK(composition_caret.blue >= 250);
		CHECK(window.GetCursorRect().IsEmpty());

		window.SetComposition({});
		const int name_width = Text::GetSize(*Font::Default(), window.Get()).width;
		const int name_cursor_x = name_width + 2;
		const Color name_caret_shadow = contents->GetColorAt(name_cursor_x, 2);
		const Color name_caret = contents->GetColorAt(name_cursor_x + 1, 2);
		CHECK(name_caret_shadow == Color(0, 0, 0, 255));
		CHECK(name_caret.alpha == 255);
		CHECK(name_caret.red >= 250);
		CHECK(name_caret.green >= 250);
		CHECK(name_caret.blue >= 250);

		window.SetInputCursorVisible(false);
		CHECK_FALSE(window.GetCursorRect().IsEmpty());
		CHECK(contents->GetColorAt(name_cursor_x, 2).alpha == 0);
		CHECK(contents->GetColorAt(name_cursor_x + 1, 2).alpha == 0);
	}
	Graphics::Quit();
}

TEST_CASE("IME composition cursor positions the text cursor within the composition") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		Window_Name window(0, 0, 192, 32);
		window.Set("A");
		window.SetInputCursorVisible(true);
		window.SetComposition("かなめまどか", 3);

		const int name_width = Text::GetSize(*Font::Default(), window.Get()).width;
		const int after_me = name_width + Text::GetSize(*Font::Default(), "かなめ").width + 2;
		CHECK(window.GetInputCursorX() == after_me);
		const auto contents = window.GetContents();
		CHECK(contents->GetColorAt(after_me, 2) == Color(0, 0, 0, 255));

		window.SetComposition("かなめまどか", 2);
		const int after_na = name_width + Text::GetSize(*Font::Default(), "かな").width + 2;
		CHECK(window.GetInputCursorX() == after_na);
		CHECK(window.GetInputCursorX() < after_me);
		CHECK(contents->GetColorAt(after_na, 2) == Color(0, 0, 0, 255));

		window.SetComposition("かなめまどか", -1);
		const int composition_end = name_width
			+ Text::GetSize(*Font::Default(), "かなめまどか").width + 2;
		CHECK(window.GetInputCursorX() == composition_end);
	}
	Graphics::Quit();
}

TEST_CASE("Legacy Append remains all-or-nothing") {
	Bitmap::SetFormat(format_R8G8B8A8_a().format());
	Graphics::Init();
	{
		MockGame game(MockMap::eNone);
		Window_Name window(0, 0, 192, 32);
		CHECK(window.Append("123456789012345") == false);
		CHECK(window.Get().empty());
	}
	Graphics::Quit();
}

TEST_SUITE_END();