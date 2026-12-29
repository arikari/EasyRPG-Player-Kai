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
#include <iomanip>
#include <sstream>
#include "window_about.h"
#include "game_party.h"
#include "bitmap.h"
#include "font.h"
#include "version.h"
#include "ui_localization.h"

Window_About::Window_About(int ix, int iy, int iwidth, int iheight) :
	Window_Base(ix, iy, iwidth, iheight) {

	SetContents(Bitmap::Create(width - 16, height - 16));
}

void Window_About::Refresh() {
	std::vector<std::string> about_msg;
	auto append_line = [&about_msg, this](std::string_view text) {
		auto lines = UiTr::WrapText(text, contents->GetWidth());
		about_msg.insert(about_msg.end(), lines.begin(), lines.end());
	};

	append_line(UiTr::Get("EasyRPG Player is a RPG Maker 2000/2003 interpreter."));
	append_line(UiTr::Get("Licensed under the GPLv3."));
	about_msg.emplace_back();
	about_msg.push_back("v" + Version::GetVersionString(true, true));
	about_msg.emplace_back();
	append_line(UiTr::Get("Website: easyrpg.org"));
	append_line(UiTr::Get("Contact us: easyrpg.org/contact"));
	about_msg.emplace_back();
	append_line(UiTr::Get("Bugs: github.com/EasyRPG/Player/issues"));
	append_line(UiTr::Get("Contribute: easyrpg.org/contribute"));

	contents->Clear();
	for (size_t i = 0; i < about_msg.size(); ++i) {
		contents->TextDraw(0, 2 + 14 * i, Font::ColorDefault, about_msg[i]);
	}
}
