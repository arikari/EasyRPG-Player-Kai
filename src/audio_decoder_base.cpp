/*
 * This file is part of EasyRPG Player.
 *
 * EasyRPG Player is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EasyRPG Player is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with EasyRPG Player. If not, see <http://www.gnu.org/licenses/>.
 */

// Headers
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include "audio_decoder_base.h"
#include "output.h"
#include "system.h"
#include "utils.h"

float AudioDecoderBase::AdjustVolume(float volume) {
	// Adjust to RPG_RT (Direct Sound) volume scale
	if (volume > 0) {
		return 100.0f * std::pow(10.0f, -(35.0f / 20.0f) * (1.0f - volume / 100.0f));
	}
	return 0.0f;
}

int AudioDecoderBase::GetSamplesizeForFormat(Format format) {
	switch (format) {
		case Format::S8:
		case Format::U8:
			return 1;
		case Format::S16:
		case Format::U16:
			return 2;
		case Format::S32:
		case Format::U32:
		case Format::F32:
			return 4;
	}
	assert(false && "Bad format");
	return -1;
}

bool AudioDecoderBase::SetPlaybackSpeed(double) {
	return false;
}

void AudioDecoderBase::ResetResamplingState() {
}

uint64_t AudioDecoderBase::ConsumeSilentFrames(double frames) {
	if (!(frames > 0.0)) {
		return 0;
	}

	const double accumulated = frames + silent_frames_remainder;
	const double rounded = std::round(accumulated);
	if (rounded <= 0.0) {
		silent_frames_remainder = accumulated;
		return 0;
	}

	silent_frames_remainder = accumulated - rounded;
	return static_cast<uint64_t>(rounded);
}

uint64_t AudioDecoderBase::AdvanceSilentPosition(uint64_t frames, uint64_t position,
	uint64_t loop_begin, uint64_t loop_end, bool& finished) {
	finished = false;

	if (frames == 0) {
		return position;
	}

	if (loop_end <= loop_begin) {
		finished = true;
		return loop_end;
	}

	if (position > loop_end) {
		position = loop_end;
	}

	if (position == loop_end) {
		if (!looping) {
			finished = true;
			return loop_end;
		}
		if (loop_count < std::numeric_limits<int>::max()) {
			++loop_count;
		}
		position = loop_begin;
	}

	const uint64_t until_end = loop_end - position;
	if (frames < until_end) {
		return position + frames;
	}

	frames -= until_end;
	if (!looping) {
		finished = true;
		return loop_end;
	}

	if (loop_count < std::numeric_limits<int>::max()) {
		++loop_count;
	}

	const uint64_t loop_length = loop_end - loop_begin;
	const uint64_t full_loops = frames / loop_length;
	if (full_loops > 0) {
		const uint64_t remaining_loops =
			static_cast<uint64_t>(std::numeric_limits<int>::max() - loop_count);
		if (full_loops >= remaining_loops) {
			loop_count = std::numeric_limits<int>::max();
		} else {
			loop_count += static_cast<int>(full_loops);
		}
	}

	return loop_begin + frames % loop_length;
}

void AudioDecoderBase::AdvanceSilent(std::chrono::duration<double> media_delta) {
	if (media_delta.count() <= 0) {
		return;
	}

	int frequency = 0;
	Format format = Format::S16;
	int channels = 0;
	GetFormat(frequency, format, channels);
	const int sample_size = GetSamplesizeForFormat(format);
	if (frequency <= 0 || channels <= 0 || sample_size <= 0) {
		return;
	}
	const int frame_size = channels * sample_size;
	uint64_t remaining = ConsumeSilentFrames(media_delta.count() * frequency);
	if (remaining == 0) {
		return;
	}

	constexpr size_t scratch_size = 16384;
	std::array<uint8_t, scratch_size> scratch{};
	const size_t max_frames = std::max<size_t>(1, scratch_size / frame_size);
	int no_progress = 0;

	while (remaining > 0) {
		const uint64_t chunk_frames = std::min<uint64_t>(remaining, max_frames);
		const int chunk_bytes = static_cast<int>(chunk_frames * frame_size);
		const int bytes_read = FillBuffer(scratch.data(), chunk_bytes);
		if (bytes_read < 0) {
			error_message = GetError();
			return;
		}

		const uint64_t consumed_frames =
			static_cast<uint64_t>(std::min(bytes_read, chunk_bytes)) / frame_size;
		remaining -= std::min<uint64_t>(remaining, consumed_frames);

		const bool finished = IsFinished();
		if (finished && looping) {
			++loop_count;
			if (!Seek(0, std::ios_base::beg)) {
				error_message = "Audio decoder rewind failed";
				return;
			}
			if (consumed_frames == 0) {
				if (++no_progress > 1000) {
					return;
				}
			} else {
				no_progress = 0;
			}
			continue;
		}

		if (remaining == 0) {
			break;
		}
		if (consumed_frames == 0) {
			if (finished || ++no_progress > 1000) {
				return;
			}
		} else {
			no_progress = 0;
		}
	}
}

int AudioDecoderBase::Decode(uint8_t* buffer, int length) {
	return Decode(buffer, length, 0);
}

std::vector<uint8_t> AudioDecoderBase::DecodeAll() {
	const int buffer_size = 8192;

	std::vector<uint8_t> buffer;
	buffer.resize(buffer_size);

	while (!IsFinished()) {
		int read = Decode(buffer.data() + buffer.size() - buffer_size, buffer_size);
		if (read < buffer_size) {
			buffer.resize(buffer.size() - (buffer_size - read));
			break;
		}

		buffer.resize(buffer.size() + buffer_size);
	}

	return buffer;
}

void AudioDecoderBase::Rewind() {
	if (!Seek(0, std::ios_base::beg)) {
		// The libs guarantee that Rewind works
		assert(false && "Rewind");
	}
}

bool AudioDecoderBase::GetLooping() const {
	return looping;
}

void AudioDecoderBase::SetLooping(bool enable) {
	looping = enable;
}

int AudioDecoderBase::GetLoopCount() const {
	return loop_count;
}

int AudioDecoderBase::GetBalance() const {
	return balance;
}

void AudioDecoderBase::SetBalance(int new_balance) {
	balance = Utils::Clamp(new_balance, 0, 100);
}

bool AudioDecoderBase::WasInited() const {
	return true;
}

std::string AudioDecoderBase::GetError() const {
	return error_message;
}

void AudioDecoderBase::GetSourceFormat(int& frequency, Format& format, int& channels) const {
	// Simple forwarder when not resampling
	GetFormat(frequency, format, channels);
}

std::string AudioDecoderBase::GetType() const {
	return music_type;
}

void AudioDecoderBase::UpdateMidi(std::chrono::microseconds delta) {
	(void)delta;
}

bool AudioDecoderBase::SetFormat(int, AudioDecoderBase::Format, int) {
	return false;
}

int AudioDecoderBase::GetPitch() const {
	return 0;
}

bool AudioDecoderBase::SetPitch(int) {
	return false;
}

std::streampos AudioDecoderBase::Tell() const {
	return -1;
}

int AudioDecoderBase::Decode(uint8_t* buffer, int length, int recursion_depth) {
	int res = FillBuffer(buffer, length);

	if (res < 0) {
		memset(buffer, '\0', length);
	}
	else if (res < length) {
		memset(&buffer[res], '\0', length - res);
	}

	if (IsFinished() && looping && recursion_depth < 10) {
		++loop_count;
		Rewind();
		if (length - res > 0) {
			int res2 = Decode(&buffer[res], length - res, ++recursion_depth);
			if (res2 <= 0) {
				return res;
			}
			return res + res2;
		}
	}

	if (recursion_depth == 10 && loop_count < 50) {
		// Only report this a few times in the hope that this is only a temporary problem and to prevent log spamming
		Output::Debug("Audio Decoder: Recursion depth exceeded. Probably stream error.");
	}

	return res;
}
