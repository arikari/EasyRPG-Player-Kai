#ifndef EP_NETPLAY_LEGACY_H
#define EP_NETPLAY_LEGACY_H

#include <array>
#include <istream>
#include <optional>
#include <string>

// Positional v1 projection, kept solely for old clients and recordings.
namespace NetplayLegacy {
	inline int Winner(int first, int second) {
		return first == second ? 0 : first > second ? 1 : 2;
	}

	struct Start {
		bool present = false;
		std::array<int, 3> values{};
		std::optional<bool> flag;
	};

	template<class Variables>
	bool ReadStart(std::istream& args, Variables& vars, Start& legacy) {
		args >> std::ws;
		if (args.peek() != 'f') {
			for (int& value : legacy.values) {
				int id;
				if (args >> id && vars.IsValid(id)) {
					value = vars.Get(id);
					legacy.present = true;
				}
			}
		}
		std::string mode;
		args >> mode;
		int id;
		if (args >> id && vars.IsValid(id)) legacy.flag = vars.Get(id) != 0;
		return mode == "finish_sync";
	}

	template<class Json>
	void Project(Json& start, const Start& legacy) {
		if (!legacy.present) return;
		start["fighters"] = {legacy.values[0], legacy.values[1]};
		start["rounds"] = legacy.values[2];
		start["blind"] = legacy.flag.value_or(false);
	}
}
#endif
