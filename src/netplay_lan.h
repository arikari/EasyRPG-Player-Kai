#ifndef EP_NETPLAY_LAN_H
#define EP_NETPLAY_LAN_H

#include "netplay_legacy.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NetplayLan {
	bool Available();
	int State();
	bool HasPeer();
	int JoinResult();
	int Online();
	int Finish();
	bool TakeRouteEnded();
	int Latency();
	std::string Rooms();
	std::string Identity();
	std::string RoomSettings();
	void StopDirectory();
	void SetProfile(std::string version, std::string name, std::string avatar);
	void Open(int room, bool join, std::string_view password = {});
	void SetPassword(bool enabled, std::string_view password);
	void Send(int value);
	std::optional<int> Receive();
	void SendFrame(int match, int frame, int input);
	bool ReceiveFrame(std::array<int, 3>& frame);
	void StartRecording(int match, int seed, int map, const NetplayLegacy::Start& legacy,
		unsigned maniac_seed, std::string_view rng, std::string_view session, const std::vector<int32_t>& variables);
	void RecordFrame(int index, const std::array<int, 2>& inputs);
	void Terminal(int frame, const std::array<int, 2>& values, std::string_view outcome);
	std::string TakeReplay();
	void Close();
}

#endif
