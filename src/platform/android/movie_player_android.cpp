/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "platform/android/movie_player_android.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <SDL3/SDL.h>
#include "bitmap.h"
#include "audio.h"
#include "filefinder.h"
#include "filesystem_stream.h"
#include "output.h"
#include "player.h"
#include "pixel_format.h"

extern "C" {
	int movie_open(const char* path);
	int movie_step_budget(int max_steps);
	void movie_close(void);
	const char* movie_error(void);
	double movie_duration(void);
	int movie_seek_time(double target_seconds);
	void movie_set_audio_enabled(int enabled);
	void movie_set_drop_before(double seconds);
	double movie_video_progress(void);
}

namespace {
	using Clock = std::chrono::steady_clock;

	constexpr int kDecodeStepBudget = 192;
	constexpr double kDecodeTimeBudgetSeconds = 0.005;
	constexpr size_t kVideoQueueByteLimit = 32 * 1024 * 1024;
	constexpr double kAudibleLookaheadSeconds = 0.5;
	constexpr double kMutedLookaheadSeconds = 0.25;
	constexpr double kSeekGapSeconds = 0.5;
	constexpr double kSeekCooldownSeconds = 0.25;
	constexpr int kAvErrorEof = -541478725;

	struct VideoFrame {
		std::vector<uint8_t> pixels;
		int width = 0, height = 0;
		double time = 0;
	};

	struct DecoderOutput {
		Filesystem_Stream::InputStream input;
		std::deque<VideoFrame> frames;
		SDL_AudioStream* audio = nullptr;
		int audio_rate = 0;
		size_t bytes = 0;
		double end_time = 0;
		double playback_rate = 1.0;
		double applied_frequency_ratio = 1.0;
		float audio_gain = 1.0f;
		bool audio_muted = false;
		bool failed = false;
		uint64_t video_frames = 0, audio_frames = 0;
	};

	// One active movie; decode callbacks run synchronously in Update.
	DecoderOutput* output = nullptr;

	void CloseAudioStream(DecoderOutput& d) {
		if (d.audio) {
			SDL_DestroyAudioStream(d.audio);
			d.audio = nullptr;
		}
		d.audio_rate = 0;
		d.applied_frequency_ratio = 1.0;
	}

	void ClearQueuedVideo(DecoderOutput& d) {
		d.frames.clear();
		d.bytes = 0;
	}

	bool ApplyAudioSettings(DecoderOutput& d) {
		if (!d.audio) {
			return true;
		}
		const float ratio = static_cast<float>(std::clamp(d.playback_rate, 0.01, 100.0));
		if (std::abs(d.applied_frequency_ratio - ratio) > 1e-4) {
			if (!SDL_SetAudioStreamFrequencyRatio(d.audio, ratio)) {
				return false;
			}
			d.applied_frequency_ratio = ratio;
		}
		return SDL_SetAudioStreamGain(d.audio, d.audio_gain);
	}
}

extern "C" int movie_read(void*, uint8_t* data, int size) {
	if (!output) {
		return kAvErrorEof;
	}
	output->input.read(reinterpret_cast<char*>(data), size);
	const auto count = output->input.gcount();
	return count > 0 ? static_cast<int>(count) : kAvErrorEof;
}

extern "C" int64_t movie_seek(void*, int64_t offset, int whence) {
	if (!output) {
		return -1;
	}
	if (whence & 0x10000) {
		return output->input.GetSize(); // AVSEEK_SIZE
	}
	output->input.clear();
	whence &= ~0x20000; // AVSEEK_FORCE
	const auto mode = whence == SEEK_SET ? std::ios_base::beg :
		whence == SEEK_CUR ? std::ios_base::cur : std::ios_base::end;
	output->input.seekg(offset, mode);
	return output->input ? static_cast<int64_t>(output->input.tellg()) : -1;
}

extern "C" void movie_video(const uint8_t* data, int size, int width, int height, double time, double duration) {
	if (!output || !data || size <= 0 || width <= 0 || height <= 0) {
		return;
	}
	output->frames.push_back({std::vector<uint8_t>(data, data + size), width, height, time});
	output->bytes += size;
	output->end_time = std::max(output->end_time, time + duration);
	++output->video_frames;
}

extern "C" void movie_audio(const uint8_t* data, int count, int rate, double time) {
	if (!output || !data || rate <= 0 || count <= 0) {
		return;
	}
	auto& d = *output;
	const double duration = static_cast<double>(count) / rate;
	d.end_time = std::max(d.end_time, time + duration);
	d.audio_frames += count;

	if (Player::no_audio_flag || d.audio_muted || d.failed) {
		return;
	}

	if (!d.audio || d.audio_rate != rate) {
		CloseAudioStream(d);
		const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, rate};
		d.audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
		d.audio_rate = rate;
		d.applied_frequency_ratio = 1.0;
		if (!d.audio || !ApplyAudioSettings(d) || !SDL_ResumeAudioStreamDevice(d.audio)) {
			d.failed = true;
			CloseAudioStream(d);
			return;
		}
	} else if (!ApplyAudioSettings(d)) {
		d.failed = true;
		return;
	}

	if (!SDL_PutAudioStreamData(d.audio, data, count * 2 * sizeof(float))) {
		d.failed = true;
	}
}

struct AndroidMoviePlayer::Impl {
	DecoderOutput decoder;
	Clock::time_point last_wall{};
	VideoFrame visible;
	int last_audio_queue = -1;
	double audio_progress_time = 0;
	double wall_time = 0;
	double media_time = 0;
	double duration = 0;
	double requested_rate = 1.0;
	bool requested_muted = false;
	double playback_rate = 1.0;
	bool audio_muted = false;
	bool fast_mode = false;
	bool has_movie = false;
	bool seek_supported = true;
	bool catching_up = false;
	double last_seek_time = 0;
	bool playing = false, eof = false, error = false;
};

AndroidMoviePlayer::AndroidMoviePlayer() : impl(std::make_unique<Impl>()) {}
AndroidMoviePlayer::~AndroidMoviePlayer() { Stop(); }

void AndroidMoviePlayer::ApplyPlaybackRate() {
	if (!impl->has_movie) {
		return;
	}

	const double rate = std::max(0.01, impl->requested_rate);
	const bool fast = rate > 10.0 && impl->requested_muted;
	const bool mode_changed = fast != impl->fast_mode;
	impl->playback_rate = rate;
	impl->audio_muted = fast;
	impl->fast_mode = fast;

	auto& d = impl->decoder;
	d.playback_rate = rate;
	d.audio_muted = fast;

	if (!mode_changed) {
		if (!fast && !ApplyAudioSettings(d)) {
			d.failed = true;
		}
		return;
	}

	CloseAudioStream(d);
	impl->last_audio_queue = -1;
	impl->audio_progress_time = impl->wall_time;
	movie_set_audio_enabled(fast ? 0 : 1);
	ClearQueuedVideo(d);
	impl->eof = false;

	if (impl->seek_supported && movie_seek_time(impl->media_time) == 0) {
		d.end_time = impl->media_time;
		impl->last_seek_time = impl->media_time;
		impl->catching_up = fast;
	} else {
		if (impl->seek_supported) {
			Output::Debug("Android movie seek failed at {:.3f}s; falling back to ordered frame dropping", impl->media_time);
			impl->seek_supported = false;
		}
		impl->catching_up = false;
		if (!fast) {
			// No backward seek is available: flush the decoder that was disabled
			// during muted playback before accepting audio packets again.
			movie_set_audio_enabled(0);
			movie_set_audio_enabled(1);
		}
		d.end_time = std::max(d.end_time, impl->media_time);
		movie_set_drop_before(impl->media_time);
	}
}

void AndroidMoviePlayer::SetPlaybackRate(double rate, bool mute_audio) {
	impl->requested_rate = std::max(0.01, rate);
	impl->requested_muted = mute_audio;
	ApplyPlaybackRate();
}

double AndroidMoviePlayer::GetAppliedPlaybackRate() const {
	return impl->playback_rate;
}

bool AndroidMoviePlayer::IsAudioMuted() const {
	return impl->audio_muted;
}

bool AndroidMoviePlayer::Open(std::string_view path, std::string& error_message) {
	Stop();

	impl->decoder.input = FileFinder::Game().OpenInputStream(path);
	if (!impl->decoder.input) {
		error_message = "Could not open movie stream";
		return false;
	}

	output = &impl->decoder;
	if (movie_open(std::string(path).c_str()) < 0) {
		error_message = movie_error();
		Stop();
		return false;
	}

	impl->has_movie = true;
	impl->playing = true;
	impl->eof = false;
	impl->error = false;
	impl->duration = std::max(0.0, movie_duration());
	impl->decoder.playback_rate = impl->playback_rate;
	impl->decoder.audio_muted = impl->audio_muted;
	impl->decoder.audio_gain = Audio().GetManiacOutputGain();
	impl->decoder.applied_frequency_ratio = 1.0;
	impl->media_time = 0;
	impl->wall_time = 0;
	impl->last_seek_time = 0;
	impl->seek_supported = true;
	impl->catching_up = false;
	impl->last_wall = Clock::now();
	movie_set_audio_enabled(impl->audio_muted ? 0 : 1);
	movie_set_drop_before(-1.0);

	Update({});
	return impl->playing;
}

void AndroidMoviePlayer::Update(const Rect&) {
	if (!impl->playing) {
		return;
	}

	const auto now_wall = Clock::now();
	double wall_delta = std::chrono::duration<double>(now_wall - impl->last_wall).count();
	impl->last_wall = now_wall;
	wall_delta = std::max(0.0, wall_delta);
	impl->wall_time += wall_delta;
	impl->media_time += wall_delta * impl->playback_rate;
	if (impl->duration > 0.0) {
		impl->media_time = std::min(impl->media_time, impl->duration);
	}

	auto& d = impl->decoder;
	d.playback_rate = impl->playback_rate;
	d.audio_gain = Audio().GetManiacOutputGain();
	const double now = impl->media_time;
	const auto decode_start = Clock::now();

	if (impl->fast_mode) {
		d.audio_muted = true;
		if (d.audio) {
			CloseAudioStream(d);
			impl->last_audio_queue = -1;
		}

		const double progress_before = movie_video_progress();
		if (impl->seek_supported && !impl->catching_up && now > 0.0 &&
				progress_before + kSeekGapSeconds < now &&
				now >= impl->last_seek_time + kSeekCooldownSeconds) {
			ClearQueuedVideo(d);
			impl->eof = false;
			if (movie_seek_time(now) == 0) {
				d.end_time = std::max(d.end_time, now);
				impl->last_seek_time = now;
				impl->catching_up = true;
			} else {
				Output::Debug("Android movie seek failed at {:.3f}s; falling back to ordered frame dropping", now);
				impl->seek_supported = false;
				impl->catching_up = false;
				movie_set_drop_before(now);
			}
		}

		movie_set_drop_before(now);
		const double lookahead = now + kMutedLookaheadSeconds;
		int remaining = kDecodeStepBudget;
		while (!impl->eof && remaining > 0 && d.bytes < kVideoQueueByteLimit &&
				movie_video_progress() < lookahead) {
			const int used = movie_step_budget(remaining);
			if (used < 0) {
				impl->error = true;
				break;
			}
			if (used == 0) {
				impl->eof = true;
				break;
			}
			remaining -= used;
			if (std::chrono::duration<double>(Clock::now() - decode_start).count() >= kDecodeTimeBudgetSeconds) {
				break;
			}
		}

		if (impl->eof) {
			impl->catching_up = false;
		} else if (impl->catching_up && movie_video_progress() >= now) {
			impl->catching_up = false;
		}

		while (!d.frames.empty() && d.frames.front().time <= now) {
			d.bytes -= d.frames.front().pixels.size();
			impl->visible = std::move(d.frames.front());
			d.frames.pop_front();
		}

		if (d.failed) {
			Output::Warning("Android movie audio: {}", SDL_GetError());
			impl->error = true;
		}

		const double end_time = impl->duration > 0.0 ? impl->duration : d.end_time;
		if (impl->error || (impl->eof && now >= end_time && d.frames.empty() && !d.audio)) {
			Output::Debug("Android movie completed: decoded_video={} decoded_audio_frames={} muted=true error={}",
				d.video_frames, d.audio_frames, impl->error);
			impl->playing = false;
		}
		return;
	}

	d.audio_muted = false;
	if (!ApplyAudioSettings(d)) {
		d.failed = true;
	}

	int remaining = kDecodeStepBudget;
	while (!impl->eof && remaining > 0 && d.bytes < kVideoQueueByteLimit &&
			d.end_time <= now + kAudibleLookaheadSeconds) {
		const int used = movie_step_budget(remaining);
		if (used < 0) {
			impl->error = true;
			break;
		}
		if (used == 0) {
			impl->eof = true;
			break;
		}
		remaining -= used;
		if (std::chrono::duration<double>(Clock::now() - decode_start).count() >= kDecodeTimeBudgetSeconds) {
			break;
		}
	}

	while (!d.frames.empty() && d.frames.front().time <= now) {
		d.bytes -= d.frames.front().pixels.size();
		impl->visible = std::move(d.frames.front());
		d.frames.pop_front();
	}

	if (d.failed) {
		Output::Warning("Android movie audio: {}", SDL_GetError());
		impl->error = true;
	}

	const bool audio_drained = !d.audio ||
		(SDL_GetAudioStreamQueued(d.audio) == 0 && SDL_GetAudioStreamAvailable(d.audio) == 0);
	const int queued = d.audio ? SDL_GetAudioStreamQueued(d.audio) : 0;
	if (queued != impl->last_audio_queue) {
		impl->last_audio_queue = queued;
		impl->audio_progress_time = impl->wall_time;
	}
	if (impl->eof && !audio_drained && impl->wall_time - impl->audio_progress_time > 2.0) {
		Output::Warning("Android movie audio output stalled with {} queued bytes", queued);
		impl->error = true;
	}

	if (impl->error || (impl->eof && now >= d.end_time && d.frames.empty() && audio_drained)) {
		Output::Debug("Android movie completed: decoded_video={} decoded_audio_frames={} error={}",
			d.video_frames, d.audio_frames, impl->error);
		impl->playing = false;
	}
}

void AndroidMoviePlayer::Stop() {
	if (output == &impl->decoder) {
		movie_close();
		output = nullptr;
	}

	CloseAudioStream(impl->decoder);
	impl->decoder.input.Close();
	ClearQueuedVideo(impl->decoder);
	impl->decoder.end_time = 0;
	impl->decoder.failed = false;
	impl->decoder.video_frames = 0;
	impl->decoder.audio_frames = 0;
	impl->decoder.audio_muted = false;
	impl->decoder.playback_rate = impl->requested_rate;
	impl->decoder.audio_gain = 1.0f;
	impl->visible = {};
	impl->last_audio_queue = -1;
	impl->audio_progress_time = 0;
	impl->wall_time = 0;
	impl->media_time = 0;
	impl->duration = 0;
	impl->has_movie = false;
	impl->playing = false;
	impl->eof = false;
	impl->error = false;
	impl->seek_supported = true;
	impl->catching_up = false;
	impl->last_seek_time = 0;
	impl->playback_rate = std::max(0.01, impl->requested_rate);
	impl->audio_muted = impl->playback_rate > 10.0 && impl->requested_muted;
	impl->fast_mode = impl->audio_muted;
	impl->last_wall = Clock::now();
}

bool AndroidMoviePlayer::IsPlaying() const { return impl->playing; }
bool AndroidMoviePlayer::HasError() const { return impl->error; }
int AndroidMoviePlayer::GetNativeWidth() const { return impl->visible.width; }
int AndroidMoviePlayer::GetNativeHeight() const { return impl->visible.height; }

void AndroidMoviePlayer::Draw(Bitmap& dst, const Rect& rect) {
	auto& frame = impl->visible;
	if (frame.pixels.empty()) return;
	auto bitmap = Bitmap::Create(frame.pixels.data(), frame.width, frame.height, frame.width * 4,
		format_R8G8B8A8_n().format());
	dst.StretchBlit(rect, *bitmap, bitmap->GetRect(), Opacity::Opaque());
}
