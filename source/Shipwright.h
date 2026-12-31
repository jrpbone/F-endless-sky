/* Shipwright.h
Copyright (c) 2026 by the Boarding Battles fork

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#pragma once

#include <cstdint>
#include <string>
#include <vector>

class PlayerInfo;
class Ship;



// The shipyard of a station that belongs to the player. It has nothing in stock: it builds what he
// asks for, one ship at a time, and that takes at least a month. All of this is kept in the
// conditions of the player.
class Shipwright {
public:
	class Order {
	public:
		const Ship *model = nullptr;
		int64_t price = 0;
		// What he still has to pay when he picks it up.
		int64_t rest = 0;
		int start = 0;
		int ready = 0;
	};


public:
	// The player has seen this ship.
	static void Note(PlayerInfo &player, const Ship &ship);
	// Everything that he can order.
	static std::vector<const Ship *> Models(PlayerInfo &player);
	// A ship that no port sells is more expensive, and it takes longer.
	static bool IsSold(const Ship &model);
	static int64_t Price(const Ship &model);
	static int Days(const Ship &model);
	// The licenses that he needs for it and does not have.
	static std::string Missing(const PlayerInfo &player, const Ship &model);

	static Order Current(PlayerInfo &player);
	// All of these return what the shipwright says. They only do something if it is possible.
	static std::string Begin(PlayerInfo &player, const Ship &model, bool &isDone);
	static std::string PickUp(PlayerInfo &player, const std::string &name, bool &isDone);
	static std::string Cancel(PlayerInfo &player, bool &isDone);
};
