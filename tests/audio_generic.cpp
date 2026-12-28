#include "system.h"
#include "doctest.h"

#if defined(WANT_DRWAV) || defined(HAVE_LIBSNDFILE)

#include "audio_decoder_midi.h"
#include "audio_generic.h"
#include "audio_midi.h"
#include "audio_secache.h"
#include "decoder_mpg123.h"
#include "decoder_oggvorbis.h"
#include "filesystem_stream.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#if (defined(EP_TEST_THREADS) || defined(HAVE_PTHREAD)) && (!defined(EMSCRIPTEN) || defined(__EMSCRIPTEN_PTHREADS__))
#define EP_AUDIO_TEST_THREADS 1
#include <atomic>
#include <mutex>
#include <thread>
#endif

namespace {

constexpr int sample_rate = 22050;
constexpr int block_frames = 64;
using PcmBlock = std::array<int16_t, block_frames * 2>;

// Exercise the real mixer and decoder. This mutex has the same contract as
// GenericAudio's platform backends: the callback holds it throughout Decode.
class TestAudio final : public GenericAudio {
public:
	explicit TestAudio(const Game_ConfigAudio& cfg) : GenericAudio(cfg) {
		SetFormat(sample_rate, AudioDecoder::Format::S16, 2);
	}

#ifdef EP_AUDIO_TEST_THREADS
	void LockMutex() const override { mutex.lock(); }
	void UnlockMutex() const override { mutex.unlock(); }
#else
	void LockMutex() const override {}
	void UnlockMutex() const override {}
#endif

	PcmBlock Callback() {
		PcmBlock pcm{};
#ifdef EP_AUDIO_TEST_THREADS
		std::lock_guard<std::mutex> guard(mutex);
#endif
		Decode(reinterpret_cast<uint8_t*>(pcm.data()), sizeof(pcm));
		return pcm;
	}

private:
#ifdef EP_AUDIO_TEST_THREADS
	mutable std::mutex mutex;
#endif
};

struct ClearSeCache {
	ClearSeCache() { AudioSeCache::Clear(); }
	~ClearSeCache() { AudioSeCache::Clear(); }
};

struct AudioFixture {
	// Destruction clears the cache only after the mixer and its decoders die.
	ClearSeCache clear_cache;
	Game_ConfigAudio cfg;
	TestAudio audio{cfg};
};

std::vector<uint8_t> MakeWavData(int channels, int16_t left, int16_t right, int frames) {
	std::vector<uint8_t> wav;
	const auto u16 = [&](uint16_t value) {
		wav.push_back(value & 0xff);
		wav.push_back(value >> 8);
	};
	const auto u32 = [&](uint32_t value) {
		for (int shift = 0; shift != 32; shift += 8) {
			wav.push_back((value >> shift) & 0xff);
		}
	};
	const auto tag = [&](const char* value) {
		wav.insert(wav.end(), value, value + 4);
	};
	const auto data_size = static_cast<uint32_t>(frames * channels * 2);
	tag("RIFF"); u32(36 + data_size); tag("WAVE");
	tag("fmt "); u32(16); u16(1); u16(channels);
	u32(sample_rate); u32(sample_rate * channels * 2);
	u16(channels * 2); u16(16);
	tag("data"); u32(data_size);
	for (int i = 0; i < frames; ++i) {
		u16(static_cast<uint16_t>(left));
		if (channels == 2) u16(static_cast<uint16_t>(right));
	}
	return wav;
}

std::unique_ptr<AudioSeCache> MakeSe(const std::string& name, int channels,
	int16_t left, int16_t right, int frames = block_frames * 4) {
	auto wav = MakeWavData(channels, left, right, frames);
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::move(wav)), name);
	return AudioSeCache::Create(std::move(stream), name);
}

Filesystem_Stream::InputStream MakeWavStream(const std::string& name,
	int16_t left, int16_t right, int frames) {
	auto wav = MakeWavData(2, left, right, frames);
	return Filesystem_Stream::InputStream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::move(wav)), name);
}

class CountingMidiDecoder final : public MidiDecoder {
public:
	int fill_calls = 0;
	int message_calls = 0;
	bool SupportsMidiMessages() override { return true; }
	int FillBuffer(uint8_t* buffer, int length) override {
		++fill_calls;
		std::memset(buffer, 0, length);
		return length;
	}
	void SendMidiMessage(uint32_t) override { ++message_calls; }
	std::string GetName() override { return "counting"; }
};

Filesystem_Stream::InputStream MakeMidiStream(uint32_t tempo = 500000) {
	std::vector<uint8_t> midi = {
		'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0,
		'M', 'T', 'r', 'k', 0, 0, 0, 20,
		0x00, 0xFF, 0x51, 0x03,
		static_cast<uint8_t>((tempo >> 16) & 0xFF),
		static_cast<uint8_t>((tempo >> 8) & 0xFF),
		static_cast<uint8_t>(tempo & 0xFF),
		0x00, 0x90, 0x3C, 0x64,
		0x83, 0x60, 0x80, 0x3C, 0x00,
		0x00, 0xFF, 0x2F, 0x00
	};
	return Filesystem_Stream::InputStream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::move(midi)), "test.mid");
}

void CheckPcm(const PcmBlock& pcm, double left, double right) {
	// Check every frame, including the end of the callback containing EOF.
	bool matches = true;
	for (int i = 0; i < block_frames; ++i) {
		matches &= std::abs(pcm[i * 2] - left) <= 1.1;
		matches &= std::abs(pcm[i * 2 + 1] - right) <= 1.1;
	}
	INFO("expected L/R: ", left, "/", right,
		"; first L/R: ", pcm[0], "/", pcm[1]);
	CHECK(matches);
}

bool Silent(const PcmBlock& pcm) {
	return std::all_of(pcm.begin(), pcm.end(), [](int16_t sample) { return sample == 0; });
}

#ifdef EP_AUDIO_TEST_THREADS
int StressIterations() {
	const char* text = std::getenv("EASYRPG_AUDIO_STRESS_ITERATIONS");
	if (!text) return 10000;
	char* end = nullptr;
	const auto value = std::strtol(text, &end, 10);
	return end != text && *end == '\0' && value >= 100 && value <= 10000000
		? static_cast<int>(value) : 10000;
}

// Join even when a test assertion or allocation on the producer throws.
// Only the callback owns these counters; the test reads them after joining.
class CallbackThread {
public:
	explicit CallbackThread(TestAudio& audio) : worker([this, &audio]() {
		while (!stop.load(std::memory_order_relaxed)) {
			const auto pcm = audio.Callback();
			++callbacks;
			if (!Silent(pcm)) ++audible_callbacks;
			if (std::any_of(pcm.begin(), pcm.end(), [](int16_t sample) { return sample < 0; })) {
				invalid_pcm = true;
			}
			if (callbacks == 1) started.store(true, std::memory_order_release);
			std::this_thread::yield();
		}
	}) {}

	~CallbackThread() { Join(); }
	void Join() {
		stop.store(true, std::memory_order_relaxed);
		if (worker.joinable()) worker.join();
	}
	void WaitForStart() const {
		while (!started.load(std::memory_order_acquire)) std::this_thread::yield();
	}

	unsigned callbacks = 0;
	unsigned audible_callbacks = 0;
	bool invalid_pcm = false;

private:
	std::atomic<bool> stop{false};
	std::atomic<bool> started{false};
	std::thread worker;
};
#endif

} // namespace

TEST_SUITE_BEGIN("GenericAudio");

TEST_CASE_FIXTURE(AudioFixture, "Mono and stereo SE retain their per-playback balance") {
	// Independent expected amplitude: the endpoint is 30 dB attenuation.
	const double quiet = std::pow(10.0, -30.0 / 20.0);
	for (int channels : {1, 2}) {
		const std::string name = "audio-test-balance-" + std::to_string(channels) + ".wav";
		const double source_right = channels == 1 ? 1000 : -2000;
		for (int balance : {0, 50, 100}) {
			INFO("channels: ", channels, "; balance: ", balance);
			auto se = MakeSe(name, channels, 1000, -2000);
			REQUIRE(se);
			audio.SE_Play(std::move(se), 100, 100, balance);
			CheckPcm(audio.Callback(), 1000 * (balance == 100 ? quiet : 1),
				source_right * (balance == 0 ? quiet : 1));
			audio.SE_Stop();
			CHECK(Silent(audio.Callback()));
		}
	}
}

TEST_CASE_FIXTURE(AudioFixture, "Two plays of one cached SE keep independent gains and immutable PCM") {
	const std::string name = "audio-test-overlap.wav";
	auto se = MakeSe(name, 2, 1000, 2000);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 0);
	auto cached = AudioSeCache::GetCachedSe(name);
	REQUIRE(cached);
	const auto data = cached->GetSeData();
	const auto original = data->buffer;
	audio.SE_Play(std::move(cached), 100, 100, 100);
	const double gain = 1 + std::pow(10.0, -30.0 / 20.0);
	CheckPcm(audio.Callback(), 1000 * gain, 2000 * gain);
	CHECK(data->buffer == original);
	audio.SE_Stop();
	CHECK(Silent(audio.Callback()));
	// Reusing the now empty channel must replace its previous balance.
	cached = AudioSeCache::GetCachedSe(name);
	REQUIRE(cached);
	audio.SE_Play(std::move(cached), 100, 100, 50);
	CheckPcm(audio.Callback(), 1000, 2000);
}

TEST_CASE_FIXTURE(AudioFixture, "Natural EOF releases the decoder and the channel can be reused") {
	const std::string name = "audio-test-eof.wav";
	auto se = MakeSe(name, 2, 700, 1400, block_frames);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 0);
	auto cached = AudioSeCache::GetCachedSe(name);
	REQUIRE(cached);
	std::weak_ptr<AudioSeData> lifetime = cached->GetSeData();
	AudioSeCache::Clear();
	CHECK_FALSE(lifetime.expired());
	CheckPcm(audio.Callback(), 700, 1400 * std::pow(10.0, -30.0 / 20.0));
	CHECK(lifetime.expired());
	CHECK(Silent(audio.Callback()));
	se = MakeSe(name, 2, 700, 1400, block_frames);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 100);
	CheckPcm(audio.Callback(), 700 * std::pow(10.0, -30.0 / 20.0), 1400);
}

TEST_CASE_FIXTURE(AudioFixture, "Stopping a cache-evicted sound releases PCM on the audio callback") {
	const std::string name = "audio-test-stop.wav";
	auto se = MakeSe(name, 2, 600, 1200);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	auto cached = AudioSeCache::GetCachedSe(name);
	REQUIRE(cached);
	std::weak_ptr<AudioSeData> lifetime = cached->GetSeData();
	AudioSeCache::Clear();
	CHECK_FALSE(lifetime.expired());
	CheckPcm(audio.Callback(), 600, 1200);
	audio.SE_Stop();
	CHECK_FALSE(lifetime.expired());
	CHECK(Silent(audio.Callback()));
	CHECK(lifetime.expired());
	audio.SE_Stop();
	CHECK(Silent(audio.Callback()));
}

TEST_CASE_FIXTURE(AudioFixture, "Full SE channels drop a cold sound without decoding then allow reuse") {
	const std::string name = "audio-test-full.wav";
	const std::string dropped_name = "audio-test-dropped.wav";
	auto se = MakeSe(name, 2, 256, 512);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	for (int i = 1; i < 31; ++i) {
		auto cached = AudioSeCache::GetCachedSe(name);
		REQUIRE(cached);
		audio.SE_Play(std::move(cached), 100, 100, 50);
	}
	auto dropped = MakeSe(dropped_name, 2, 3000, 6000);
	REQUIRE(dropped);
	CHECK_FALSE(AudioSeCache::GetCachedSe(dropped_name));
	audio.SE_Play(std::move(dropped), 100, 100, 50);
	CHECK_FALSE(AudioSeCache::GetCachedSe(dropped_name));
	CheckPcm(audio.Callback(), 31 * 256, 31 * 512);
	audio.SE_Stop();
	CHECK(Silent(audio.Callback()));
	dropped = MakeSe(dropped_name, 2, 3000, 6000);
	REQUIRE(dropped);
	audio.SE_Play(std::move(dropped), 100, 100, 50);
	CHECK(AudioSeCache::GetCachedSe(dropped_name));
	CheckPcm(audio.Callback(), 3000, 6000);
}

#ifdef EP_AUDIO_TEST_THREADS
TEST_CASE_FIXTURE(AudioFixture, "SE publication stop and EOF race against Decode") {
	const std::string name = "audio-test-stress.wav";
	auto se = MakeSe(name, 2, 256, 512, block_frames * 2);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	// Allocate mix buffers before launching the callback, and require real PCM.
	CheckPcm(audio.Callback(), 256, 512);
	const int iterations = StressIterations();
	INFO("EASYRPG_AUDIO_STRESS_ITERATIONS=", iterations);
	CallbackThread callback(audio);
	callback.WaitForStart();
	bool cache_missing = false;
	// One producer, just like the game thread. The callback never accesses the
	// cache map, and no test-side lock/barrier orders individual publications.
	for (int i = 0; i < iterations; ++i) {
		auto cached = AudioSeCache::GetCachedSe(name);
		if (!cached) {
			cache_missing = true;
			break;
		}
		audio.SE_Play(std::move(cached), 100, 100, (i & 1) ? 100 : 0);
		if (i % 7 == 0) audio.SE_Stop();
		if (i % 8 == 0) std::this_thread::yield();
	}
	callback.Join();
	std::printf("Audio stress: iterations=%d callbacks=%u audible_callbacks=%u\n",
		iterations, callback.callbacks, callback.audible_callbacks);
	CHECK_FALSE(cache_missing);
	CHECK(callback.callbacks > 1);
	CHECK(callback.audible_callbacks > 1);
	CHECK_FALSE(callback.invalid_pcm);
	audio.SE_Stop();
	CHECK(Silent(audio.Callback()));
	auto cached = AudioSeCache::GetCachedSe(name);
	REQUIRE(cached);
	audio.SE_Play(std::move(cached), 100, 100, 50);
	CheckPcm(audio.Callback(), 256, 512);
}
#endif

TEST_CASE_FIXTURE(AudioFixture, "Fast-forward threshold keeps 10x audible and mutes above 10x") {
	const std::string se_name = "audio-test-ff-se.wav";
	audio.SetMediaAcceleration({1.0, 10.0});
	auto se = MakeSe(se_name, 2, 1000, 2000);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	bool audible = false;
	for (int i = 0; i < 8; ++i) {
		audible |= !Silent(audio.Callback());
	}
	CHECK(audible);
	audio.SE_Stop();

	audio.SetMediaAcceleration({1.0, 10.0001});
	se = MakeSe(se_name, 2, 1000, 2000);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	CHECK(Silent(audio.Callback()));

	audio.SetMediaAcceleration({1.0, 1.0});
	const std::string bgm_name = "audio-test-ff-bgm.wav";
	audio.SetMediaAcceleration({10.0, 1.0});
	audio.PlayBgm(MakeWavStream(bgm_name, 1000, 2000, sample_rate * 4), 100, 100, 0, false, 50);
	audible = false;
	for (int i = 0; i < 8; ++i) {
		audible |= !Silent(audio.Callback());
	}
	CHECK(audible);
	audio.BGM_Stop();

	audio.SetMediaAcceleration({10.0001, 1.0});
	audio.PlayBgm(MakeWavStream(bgm_name, 1000, 2000, sample_rate * 4), 100, 100, 0, false, 50);
	CHECK(Silent(audio.Callback()));
	CHECK(audio.BGM_GetTicks() > 0);
	audio.BGM_Stop();
}

TEST_CASE_FIXTURE(AudioFixture, "BGM and SE acceleration remain independent") {
	audio.SetMediaAcceleration({20.0, 10.0});
	audio.PlayBgm(MakeWavStream("audio-test-ff-independent-bgm.wav", 1000, 2000, sample_rate * 4),
		100, 100, 0, false, 50);
	auto se = MakeSe("audio-test-ff-independent-se.wav", 2, 3000, 6000);
	REQUIRE(se);
	audio.SE_Play(std::move(se), 100, 100, 50);
	CHECK_FALSE(Silent(audio.Callback()));
	audio.SE_Stop();
	audio.BGM_Stop();
	audio.SetMediaAcceleration({1.0, 1.0});
}

TEST_CASE_FIXTURE(AudioFixture, "Muted fast-forward advances loops and resumes audible BGM") {
	const int frames = std::max(block_frames * 2, sample_rate / 20);
	audio.SetMediaAcceleration({20.0, 1.0});
	audio.PlayBgm(MakeWavStream("audio-test-ff-loop.wav", 1000, 2000, frames),
		100, 100, 0, false, 50);
	for (int i = 0; i < 16; ++i) {
		CHECK(Silent(audio.Callback()));
	}
	CHECK(audio.BGM_PlayedOnce());
	const int paused_ticks = audio.BGM_GetTicks();
	audio.BGM_Pause();
	CHECK(Silent(audio.Callback()));
	CHECK(audio.BGM_GetTicks() == paused_ticks);
	audio.BGM_Resume();
	for (int i = 0; i < 2; ++i) {
		CHECK(Silent(audio.Callback()));
	}

	audio.SetMediaAcceleration({1.0, 1.0});
	bool audible = false;
	for (int i = 0; i < 8; ++i) {
		audible |= !Silent(audio.Callback());
	}
	CHECK(audible);
	audio.BGM_Stop();
}

TEST_CASE_FIXTURE(AudioFixture, "Muted fast-forward advances source time without per-buffer drift") {
	const std::string name = "audio-test-ff-no-drift.wav";
	const int frames = 200000;
	audio.SetMediaAcceleration({100.0, 1.0});
	audio.PlayBgm(MakeWavStream(name, 1000, 2000, frames), 100, 100, 0, false, 50);
	bool all_silent = true;
	for (int i = 0; i < 1000; ++i) {
		all_silent &= Silent(audio.Callback());
	}
	CHECK(all_silent);
	// 1000 callbacks at 100x advance exactly 6,400,000 frames. The 200000
	// frame loop therefore ends at its starting position, not one second behind.
	CHECK(audio.BGM_GetTicks() <= 1);
	audio.BGM_Stop();
}

#if defined(HAVE_LIBMPG123)
TEST_CASE("Muted MP3 fast-forward keeps a valid looping position") {
	std::ifstream file(std::string(EP_TEST_PATH) + "/audio/fast_forward.mp3", std::ios::binary);
	std::vector<uint8_t> bytes(
		(std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	REQUIRE(!bytes.empty());

	Mpg123Decoder decoder;
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::move(bytes)), "fast_forward.mp3");
	REQUIRE(decoder.Open(std::move(stream)));
	REQUIRE(decoder.SetFormat(8000, AudioDecoderBase::Format::S16, 1));
	decoder.SetLooping(true);

	decoder.AdvanceSilent(std::chrono::duration<double>(10.0));
	CHECK(decoder.GetLoopCount() > 0);
	const int position = decoder.GetTicks();
	CHECK(position >= 0);

	decoder.ResetResamplingState();
	std::array<uint8_t, 256> pcm{};
	CHECK(decoder.Decode(pcm.data(), static_cast<int>(pcm.size())) > 0);
}
#endif

#if defined(HAVE_TREMOR) || defined(HAVE_OGGVORBIS)
TEST_CASE("Muted OGG fast-forward keeps loop position lazily") {
	std::ifstream file(std::string(EP_TEST_PATH) + "/audio/fast_forward.ogg", std::ios::binary);
	std::vector<uint8_t> bytes(
		(std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	REQUIRE(!bytes.empty());

	OggVorbisDecoder decoder;
	Filesystem_Stream::InputStream stream(
		new Filesystem_Stream::InputMemoryStreamBuf(std::move(bytes)), "fast_forward.ogg");
	REQUIRE(decoder.Open(std::move(stream)));
	decoder.SetLooping(true);

	// The fixture has 2000 source frames at 8000 Hz. Advancing 80008 frames
	// means 40 loops plus 8 frames, without decoding PCM while muted.
	decoder.AdvanceSilent(std::chrono::duration<double>(10.001));
	CHECK(decoder.GetLoopCount() == 40);
	CHECK(decoder.GetTicks() == 8);

	decoder.ResetResamplingState();
	std::array<uint8_t, 128> pcm{};
	CHECK(decoder.Decode(pcm.data(), static_cast<int>(pcm.size())) == 128);
	CHECK(decoder.GetTicks() == 72);
}
#endif

TEST_CASE_FIXTURE(AudioFixture, "Repeated muted fast-forward cycles do not accumulate audio latency") {
	const std::string name = "audio-test-ff-repeated-cycles.wav";
	constexpr int frames = 200000;
	audio.PlayBgm(MakeWavStream(name, 1000, 2000, frames), 100, 100, 0, false, 50);

	int expected = 0;
	for (int cycle = 0; cycle < 10; ++cycle) {
		audio.SetMediaAcceleration({100.0, 1.0});
		for (int i = 0; i < 100; ++i) {
			CHECK(Silent(audio.Callback()));
		}
		expected = (expected + 100 * 6400) % frames;

		audio.SetMediaAcceleration({1.0, 1.0});
		auto distance = [&](int actual) {
			const int diff = std::abs(actual - expected);
			return std::min(diff, frames - diff);
		};
		CHECK(distance(audio.BGM_GetTicks()) <= 1);

		for (int i = 0; i < 2; ++i) {
			audio.Callback();
		}
		expected = (expected + 2 * block_frames) % frames;
		CHECK(distance(audio.BGM_GetTicks()) <= 1);
	}

	CHECK(audio.BGM_PlayedOnce());
	audio.BGM_Stop();
}

TEST_CASE("Muted MIDI fast-forward preserves loop timing without rendering PCM") {
	constexpr uint32_t tempo = 500123;
	auto device = std::make_unique<CountingMidiDecoder>();
	auto* device_ptr = device.get();
	AudioDecoderMidi decoder(std::move(device));
	REQUIRE(decoder.Open(MakeMidiStream(tempo)));
	decoder.SetLooping(true);
	decoder.AdvanceSilent(std::chrono::duration<double>(10.0));
	CHECK(device_ptr->fill_calls == 0);
	CHECK(device_ptr->message_calls > 0);
	// 10 seconds spans 19 full loops plus 497663 us with this non-divisible
	// loop length. Every wrap must keep the leftover time.
	CHECK(decoder.GetLoopCount() == 19);
	CHECK(decoder.GetTicks() >= 476);
	CHECK(decoder.GetTicks() <= 478);
}

TEST_CASE("Audible MIDI rendering keeps loop phase across buffers") {
	constexpr uint32_t tempo = 500123;
	auto device = std::make_unique<CountingMidiDecoder>();
	auto* device_ptr = device.get();
	AudioDecoderMidi decoder(std::move(device));
	REQUIRE(decoder.Open(MakeMidiStream(tempo)));
	decoder.SetLooping(true);
	decoder.SetPitch(100);
	decoder.SetPlaybackSpeed(1.0);
	REQUIRE(decoder.SetFormat(EP_MIDI_FREQ, AudioDecoderBase::Format::S16, 2));

	std::array<uint8_t, 4096> buffer{};
	int frames_left = EP_MIDI_FREQ * 10;
	while (frames_left > 0) {
		const int frames = std::min(1024, frames_left);
		const int bytes = decoder.Decode(buffer.data(), frames * 4);
		REQUIRE(bytes == frames * 4);
		frames_left -= frames;
	}

	CHECK(device_ptr->fill_calls > 0);
	CHECK(decoder.GetLoopCount() == 19);
	CHECK(decoder.GetTicks() >= 476);
	CHECK(decoder.GetTicks() <= 478);
}

TEST_CASE_FIXTURE(AudioFixture, "Silent BGM advances decode position at the media speed") {
	const int frames = sample_rate * 10;
	auto measure = [&](double speed) {
		audio.SetMediaAcceleration({speed, 1.0});
		audio.PlayBgm(MakeWavStream("audio-test-ff-silent.wav", 1000, 2000, frames),
			100, 100, 0, false, 50);
		for (int i = 0; i < 16; ++i) {
			const auto pcm = audio.Callback();
			if (speed > 10.0) {
				CHECK(Silent(pcm));
			}
		}
		const int ticks = audio.BGM_GetTicks();
		audio.BGM_Stop();
		return ticks;
	};

	const int ticks_1x = measure(1.0);
	const int ticks_20x = measure(20.0);
	CHECK(ticks_1x > 0);
	CHECK(ticks_20x > ticks_1x * 10);
}

#ifdef USE_AUDIO_RESAMPLER
TEST_CASE_FIXTURE(AudioFixture, "Accelerated BGM advances its decode position faster") {
	const std::string name = "audio-test-ff-speed.wav";
	const int frames = sample_rate * 4;

	auto measure = [&](double speed) {
		audio.SetMediaAcceleration({speed, 1.0});
		audio.PlayBgm(MakeWavStream(name, 1000, 2000, frames), 100, 100, 0, false, 50);
		for (int i = 0; i < 32; ++i) {
			audio.Callback();
		}
		const int ticks = audio.BGM_GetTicks();
		audio.BGM_Stop();
		return ticks;
	};

	const int ticks_1x = measure(1.0);
	const int ticks_3x = measure(3.0);
	CHECK(ticks_1x > 0);
	CHECK(ticks_3x > ticks_1x * 2);
}
#endif

TEST_SUITE_END();

#endif
