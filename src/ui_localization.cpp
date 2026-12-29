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

#include "ui_localization.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

#include "font.h"
#include "text.h"
#include "utils.h"

#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#elif defined(__ANDROID__)
#  include "platform/android/android.h"
#endif

namespace {
	struct CatalogEntry {
		std::string_view context;
		std::string_view msgid;
		std::string_view en;
		std::string_view zh_hans;
	};

	constexpr CatalogEntry kCatalogEntries[] = {
#include "generated/ui_localization_catalogs.inc"
	};

	struct CatalogMaps {
		std::unordered_map<std::string_view, std::string_view> zh_plain;
		std::unordered_map<std::string, std::string_view> zh_context;
	};

	std::string MakeContextKey(std::string_view context, std::string_view msgid) {
		std::string key;
		key.reserve(context.size() + 1 + msgid.size());
		key.append(context);
		key.push_back('\x1f');
		key.append(msgid);
		return key;
	}

	const CatalogMaps& GetCatalogMaps() {
		static const CatalogMaps maps = [] {
			CatalogMaps result;
			for (const auto& entry: kCatalogEntries) {
				if (entry.zh_hans != entry.msgid) {
					result.zh_plain.emplace(entry.msgid, entry.zh_hans);
				}
				if (!entry.context.empty()) {
					result.zh_context.emplace(MakeContextKey(entry.context, entry.msgid), entry.zh_hans);
				}
			}
			return result;
		}();
		return maps;
	}

	std::string current_language = "en";
	uint64_t language_revision = 0;

	std::string TrimAscii(std::string_view value) {
		size_t begin = 0;
		size_t end = value.size();
		while (begin < end && std::isspace(static_cast<unsigned char>(value[begin]))) {
			++begin;
		}
		while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
			--end;
		}
		return std::string(value.substr(begin, end - begin));
	}

	std::string LowerAscii(std::string value) {
		for (char& ch: value) {
			ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
		}
		return value;
	}

	bool IsSupportedLanguage(std::string_view code) {
		// Keep this list in sync with the embedded catalogs and route document.
		return code == "en" || code == "zh-Hans";
	}
}

void UiTr::Initialize(std::string_view requested) {
	(void)GetCatalogMaps();
	SetLanguage(requested);
}

bool UiTr::SetLanguage(std::string_view requested) {
#ifdef __ANDROID__
	// The native Android UI uses Android's locale resources. Keep the C++ UI in
	// sync with the same system locale until a unified in-app locale exists.
	requested = "auto";
#endif

	const std::string resolved = ResolveLanguage(requested, DetectSystemLanguage());
	if (current_language == resolved) {
		return false;
	}
	current_language = resolved;
	++language_revision;
	return true;
}

std::string_view UiTr::GetLanguage() {
	return current_language;
}

uint64_t UiTr::GetRevision() {
	return language_revision;
}

std::string_view UiTr::Get(std::string_view msgid) {
	return Get({}, msgid);
}

std::string_view UiTr::Get(std::string_view context, std::string_view msgid) {
	if (current_language == "en") {
		return msgid;
	}

	if (current_language == "zh-Hans") {
		const auto& maps = GetCatalogMaps();
		if (!context.empty()) {
			const auto key = MakeContextKey(context, msgid);
			auto it = maps.zh_context.find(key);
			if (it != maps.zh_context.end()) {
				return it->second;
			}
		}
		auto it = maps.zh_plain.find(msgid);
		if (it != maps.zh_plain.end()) {
			return it->second;
		}
	}

	// Missing translation: fall back to the English msgid.
	return msgid;
}

std::string UiTr::NormalizeLanguageCode(std::string_view locale) {
	std::string value = TrimAscii(locale);
	if (value.empty()) {
		return {};
	}

	if (LowerAscii(value) == "auto") {
		return "auto";
	}

	// Remove POSIX encoding/modifier suffix: zh_CN.UTF-8 -> zh_CN.
	const size_t dot = value.find('.');
	if (dot != std::string::npos) {
		value.resize(dot);
	}
	const size_t at = value.find('@');
	if (at != std::string::npos) {
		value.resize(at);
	}
	std::replace(value.begin(), value.end(), '_', '-');
	value = LowerAscii(value);

	std::vector<std::string> parts;
	size_t start = 0;
	while (start <= value.size()) {
		const size_t pos = value.find('-', start);
		const size_t end = pos == std::string::npos ? value.size() : pos;
		if (end > start) {
			parts.push_back(value.substr(start, end - start));
		}
		if (pos == std::string::npos) {
			break;
		}
		start = pos + 1;
	}
	if (parts.empty()) {
		return {};
	}

	const std::string& primary = parts.front();
	if (primary == "zh") {
		for (size_t i = 1; i < parts.size(); ++i) {
			const auto& part = parts[i];
			if (part == "hant" || part == "tw" || part == "hk" || part == "mo") {
				return "zh-Hant";
			}
		}
		return "zh-Hans";
	}
	if (primary == "en") {
		return "en";
	}
	return primary;
}

std::string UiTr::ResolveLanguage(std::string_view requested, std::string_view system_locale) {
	const std::string trimmed = TrimAscii(requested);
	const std::string requested_lower = LowerAscii(trimmed);
	if (trimmed.empty() || requested_lower == "auto") {
		const std::string detected = NormalizeLanguageCode(system_locale);
		if (IsSupportedLanguage(detected)) {
			return detected;
		}
		return "en";
	}

	const std::string normalized = NormalizeLanguageCode(trimmed);
	if (IsSupportedLanguage(normalized)) {
		return normalized;
	}
	return "en";
}

std::string UiTr::DetectSystemLanguage() {
#if defined(_WIN32)
	wchar_t locale[LOCALE_NAME_MAX_LENGTH] = {};
	if (GetUserDefaultLocaleName(locale, LOCALE_NAME_MAX_LENGTH) > 0) {
		return Utils::FromWideString(locale);
	}
#elif defined(__ANDROID__)
	return EpAndroid::GetSystemLocale();
#else
	const char* variables[] = { "LC_ALL", "LC_MESSAGES", "LANG" };
	for (const char* variable: variables) {
		const char* value = std::getenv(variable);
		if (value && *value) {
			return value;
		}
	}
#endif
	return {};
}

std::vector<UiTr::LanguageInfo> UiTr::GetAvailableLanguages() {
	return {
		{ "auto", Get("Follow System") },
		{ "en", "English" },
		{ "zh-Hans", "简体中文" }
	};
}

std::string_view UiTr::GetLanguageDisplayName(std::string_view code) {
	const std::string normalized = NormalizeLanguageCode(code);
	if (normalized.empty() || normalized == "auto") {
		return Get("Follow System");
	}
	if (normalized == "en") {
		return "English";
	}
	if (normalized == "zh-Hans") {
		return "简体中文";
	}
	if (normalized == "zh-Hant") {
		return "繁體中文";
	}
	return code;
}

std::vector<std::string> UiTr::WrapText(std::string_view text, int max_width) {
	std::vector<std::string> lines;
	if (max_width <= 0) {
		lines.emplace_back(text);
		return lines;
	}

	std::string current;
	const char* it = text.data();
	const char* end = text.data() + text.size();
	while (it < end) {
		if (*it == '\n') {
			lines.push_back(current);
			current.clear();
			++it;
			continue;
		}

		const char* glyph_begin = it;
		const auto next = Utils::UTF8Next(it, end);
		if (!next.next || next.next <= it) {
			++it;
			continue;
		}
		std::string glyph(glyph_begin, next.next - glyph_begin);
		it = next.next;

		std::string candidate = current + glyph;
		if (!current.empty() && Text::GetSize(*Font::Default(), candidate).width > max_width) {
			if (glyph == " ") {
				lines.push_back(current);
				current.clear();
				continue;
			}
			const size_t space = current.find_last_of(' ');
			if (space != std::string::npos && space > 0) {
				lines.push_back(current.substr(0, space));
				current = current.substr(space + 1) + glyph;
			} else {
				lines.push_back(current);
				current = glyph;
			}
		} else {
			current = std::move(candidate);
		}
	}

	if (!current.empty() || lines.empty()) {
		lines.push_back(current);
	}
	return lines;
}
