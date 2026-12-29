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
#include <cstdint>
#include <string>
#include <string_view>
#include "window_name.h"
#include "bitmap.h"
#include "font.h"
#include <lcf/data.h>
#include <lcf/encoder.h>
#include "game_system.h"
#include "player.h"
#include "utils.h"

namespace {
	constexpr int kMaxNameWidth = 12 * 6;

	int GetUtf8PrefixWidth(std::string_view text, int codepoints) {
		if (codepoints <= 0) {
			return 0;
		}
		const char* it = text.data();
		const char* const end = text.data() + text.size();
		int count = 0;
		while (it < end && count < codepoints) {
			const auto result = Utils::UTF8Next(it, end);
			if (!result.next || result.next <= it) {
				break;
			}
			it = result.next;
			++count;
		}
		return Text::GetSize(*Font::Default(), std::string_view(text.data(), static_cast<size_t>(it - text.data()))).width;
	}

	bool CanEncodeForGame(std::string_view text) {
		if (text.empty() || Player::encoding.empty()) {
			return true;
		}

		lcf::Encoder to_game(Player::encoding);
		if (!to_game.IsOk()) {
			return true;
		}
		std::string encoded(text);
		to_game.Decode(encoded);

		lcf::Encoder to_utf8(Player::encoding);
		if (!to_utf8.IsOk()) {
			return true;
		}
		to_utf8.Encode(encoded);
		return encoded == text;
	}
} // namespace

Window_Name::Window_Name(int ix, int iy, int iwidth, int iheight) :
	Window_Base(ix, iy, iwidth, iheight) {

	SetContents(Bitmap::Create(width - 16, height - 16));

	name.clear();

	Refresh();
}

void Window_Name::Refresh() {
	contents->Clear();
	const int name_width = Text::GetSize(*Font::Default(), name).width;
	contents->TextDraw(2, 2, Font::ColorDefault, name);
	if (!composition.empty()) {
		contents->TextDraw(2 + name_width, 2, Font::ColorDisabled, composition);
	}
	if (input_cursor_visible) {
		const int cursor_x = GetInputCursorX();
		contents->FillRect(Rect(cursor_x, 2, 1, 14), Color(0, 0, 0, 255));
		contents->FillRect(Rect(cursor_x + 1, 2, 1, 14), Color(255, 255, 255, 255));
	}
}

void Window_Name::Set(std::string text) {
	name = std::move(text);
	composition.clear();
	composition_cursor = -1;
	Refresh();
}

bool Window_Name::TrySet(std::string text) {
	if (Text::GetSize(*Font::Default(), text).width > kMaxNameWidth) {
		Main_Data::game_system->SePlay(Main_Data::game_system->GetSystemSE(Main_Data::game_system->SFX_Buzzer));
		return false;
	}
	Set(std::move(text));
	return true;
}

bool Window_Name::Append(std::string_view text) {
	// Avoid string copies by reusing the buffer in name
	name.append(text.begin(), text.end());
	if (Text::GetSize(*Font::Default(), name).width <= kMaxNameWidth) {
		Refresh();
		return true;
	} else {
		Main_Data::game_system->SePlay(Main_Data::game_system->GetSystemSE(Main_Data::game_system->SFX_Buzzer));
		name.resize(name.size() - text.size());
		return false;
	}
}

bool Window_Name::AppendCommitted(std::string_view text, bool& truncated) {
	truncated = false;
	if (text.empty()) {
		return true;
	}

	bool changed = false;
	const char* it = text.data();
	const char* const end = text.data() + text.size();
	while (it < end) {
		const auto result = Utils::UTF8Next(it, end);
		if (!result.next || result.next <= it) {
			break;
		}
		const char* const glyph_begin = it;
		it = result.next;
		const uint32_t cp = result.ch;
		if (cp < 0x20 || cp == 0x7f || (cp >= 0xd800 && cp <= 0xdfff)) {
			continue;
		}

		std::string glyph(glyph_begin, static_cast<size_t>(it - glyph_begin));
		if (!CanEncodeForGame(glyph)) {
			truncated = true;
			continue;
		}

		const size_t old_size = name.size();
		name += glyph;
		if (Text::GetSize(*Font::Default(), name).width > kMaxNameWidth) {
			name.resize(old_size);
			truncated = true;
			break;
		}
		changed = true;
	}

	if (changed) {
		Refresh();
	}
	if (truncated) {
		Main_Data::game_system->SePlay(Main_Data::game_system->GetSystemSE(Main_Data::game_system->SFX_Buzzer));
	}
	return !truncated;
}

void Window_Name::SetComposition(std::string text, int cursor) {
	if (text.empty() || cursor < 0) {
		cursor = -1;
	} else {
		cursor = std::clamp(cursor, 0, Utils::UTF8Length(text));
	}
	if (composition == text && composition_cursor == cursor) {
		return;
	}
	composition = std::move(text);
	composition_cursor = cursor;
	Refresh();
}

int Window_Name::GetInputCursorX() const {
	int text_width = Text::GetSize(*Font::Default(), name).width;
	if (!composition.empty()) {
		text_width += composition_cursor >= 0
			? GetUtf8PrefixWidth(composition, composition_cursor)
			: Text::GetSize(*Font::Default(), composition).width;
	}
	return text_width + 2;
}

void Window_Name::SetInputCursorVisible(bool visible) {
	if (input_cursor_visible == visible) {
		return;
	}
	input_cursor_visible = visible;
	Refresh();
	Update();
}

void Window_Name::Update() {
	if (input_cursor_visible) {
		SetCursorRect(Rect());
		return;
	}
	SetCursorRect(Rect(GetInputCursorX(), 0, 16, 16));
}

void Window_Name::Erase() {
	if (name.empty())
		return;

	auto u32name = Utils::DecodeUTF32(name);
	u32name.pop_back();
	name = Utils::EncodeUTF(u32name);

	Refresh();
}

