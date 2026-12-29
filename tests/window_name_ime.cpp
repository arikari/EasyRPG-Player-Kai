#include <string>
#include "bitmap.h"
#include "doctest.h"
#include "graphics.h"
#include "mock_game.h"
#include "pixel_format.h"
#include "player.h"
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