#include "doctest.h"
#include "game_clock.h"

namespace {

struct GameClockReset {
	~GameClockReset() {
		Game_Clock::SetTargetGameFps(DEFAULT_FPS);
		Game_Clock::SetGameSpeedFactor(1.0f);
		Game_Clock::ResetFrame(Game_Clock::now(), true);
	}
};

}

TEST_SUITE_BEGIN("GameClock");

TEST_CASE("Media acceleration speed includes fast-forward and Maniac FPS") {
	GameClockReset reset;

	Game_Clock::SetTargetGameFps(60);
	Game_Clock::SetGameSpeedFactor(1.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(1.0));

	Game_Clock::SetGameSpeedFactor(3.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(3.0));

	Game_Clock::SetGameSpeedFactor(10.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(10.0));

	Game_Clock::SetTargetGameFps(120);
	Game_Clock::SetGameSpeedFactor(5.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(10.0));

	Game_Clock::SetGameSpeedFactor(6.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(12.0));
}

TEST_CASE("Media acceleration speed clamps slowdowns to 1x") {
	GameClockReset reset;

	Game_Clock::SetTargetGameFps(30);
	Game_Clock::SetGameSpeedFactor(1.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(1.0));

	Game_Clock::SetGameSpeedFactor(3.0f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(1.5));

	Game_Clock::SetTargetGameFps(60);
	Game_Clock::SetGameSpeedFactor(0.25f);
	CHECK(Game_Clock::GetMediaAccelerationSpeed() == doctest::Approx(1.0));
}

TEST_SUITE_END();
