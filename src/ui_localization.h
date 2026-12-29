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

#ifndef EP_UI_LOCALIZATION_H
#define EP_UI_LOCALIZATION_H

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <fmt/format.h>

/**
 * Localization of EasyRPG Player's own UI.
 *
 * This is intentionally independent from the game content translation
 * (Translation / Player::translation). UI language never reloads game data.
 */
namespace UiTr {
	struct LanguageInfo {
		std::string_view code;
		std::string_view name;
	};

	/** Initialize the UI language service. requested can be "auto" or a locale code. */
	void Initialize(std::string_view requested);

	/** Change the current UI language. Returns true when the resolved language changed. */
	bool SetLanguage(std::string_view requested);

	/** Current resolved language code, e.g. "en" or "zh-Hans". */
	std::string_view GetLanguage();

	/** Revision incremented whenever the resolved UI language changes. */
	uint64_t GetRevision();

	/** Translate a message without a context. Missing entries fall back to the msgid. */
	std::string_view Get(std::string_view msgid);

	/** Translate a message with a context. Missing entries fall back to msgid. */
	std::string_view Get(std::string_view context, std::string_view msgid);

	template <typename... Args>
	std::string Format(std::string_view msgid, Args&&... args) {
		return fmt::format(Get(msgid), std::forward<Args>(args)...);
	}

	template <typename... Args>
	std::string FormatContext(std::string_view context, std::string_view msgid, Args&&... args) {
		return fmt::format(Get(context, msgid), std::forward<Args>(args)...);
	}

	/** Normalize a platform locale (zh_CN.UTF-8, zh-TW, en-US, ...) to a catalog code candidate. */
	std::string NormalizeLanguageCode(std::string_view locale);

	/** Pure language resolution helper used by runtime and unit tests. */
	std::string ResolveLanguage(std::string_view requested, std::string_view system_locale);

	/** Detect the operating system / runtime locale. Returns an empty string when unknown. */
	std::string DetectSystemLanguage();

	/** Available UI language choices, including "auto". */
	std::vector<LanguageInfo> GetAvailableLanguages();

	/** Human-readable label for a configured or resolved language code. */
	std::string_view GetLanguageDisplayName(std::string_view code);

	/** Wrap text to the given pixel width using the current default font. */
	std::vector<std::string> WrapText(std::string_view text, int max_width);
}

#endif
