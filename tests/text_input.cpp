#include <cstdlib>
#include "baseui.h"
#include "doctest.h"

namespace {

class StubUi final : public BaseUi {
public:
	StubUi() : BaseUi(Game_Config{}) {}

	bool ProcessEvents() override { return true; }
	void UpdateDisplay() override {}
	void vGetConfig(Game_ConfigVideo&) const override {}
#ifdef SUPPORT_AUDIO
	AudioInterface& GetAudio() override { std::abort(); }
#endif
};

} // namespace

TEST_SUITE_BEGIN("TextInput");

TEST_CASE("BaseUi text input defaults are safe no-ops") {
	StubUi ui;
	CHECK_FALSE(ui.SupportsTextInput());

	ui.StartTextInput(Rect{1, 2, 3, 4});
	ui.SetTextInputRect(Rect{5, 6, 7, 8});
	ui.StopTextInput();

	TextInputEvent event;
	CHECK(event.cursor == -1);
	CHECK_FALSE(ui.PollTextInput(event));

	TextInputEvent editing{TextInputEvent::Type::Editing, "ab", 1};
	CHECK(editing.cursor == 1);
}

TEST_SUITE_END();