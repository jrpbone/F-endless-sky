/* StationPanel.h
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

#include "Panel.h"

#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

class Mission;
class Outfit;
class Planet;
class PlayerInfo;
class Ship;
class StellarObject;
class System;



// Some stations have rooms, which come with a plugin like the decks of ships. Whoever lands there walks
// around in them, and buys and sells things where they are, instead of looking at the usual screens.
class StationPanel : public Panel {
public:
	// The callback is called when the player goes back to his ship to depart.
	StationPanel(PlayerInfo &player, std::function<void(bool)> callback);
	virtual ~StationPanel() override;

	// Check if this place has rooms, and if they can be shown.
	static bool IsPossible(const Planet &planet);
	// Get the station in this system that has rooms, if there is one.
	static const StellarObject *Find(const System &system);
	// The player flies into the station, and out of it, without leaving the page that he is in. As long
	// as the page is kept, the next panel goes on in it.
	enum class Page {NONE, ARRIVING, LEAVING};
	static void Keep(Page page);
	static Page Kept();

	virtual void Step() override;
	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;


private:
	// The outfitter does the work here too, but nobody sees it.
	class Counter;


private:
	std::string Request();
	// Everything that changes when the player buys or sells something.
	std::string State(const std::string &message, bool isGood);
	void Rooms(std::ostringstream &out);
	void WriteJob(std::ostringstream &out, const Mission &mission, int index, bool &isFirst) const;
	int Bunks() const;
	void FindShips();
	void Handle(const std::string &line);
	bool HandleRooms(const std::string &key, std::istringstream &in);
	void Trade(const std::string &commodity, int64_t amount);
	void End(bool isLeaving);


private:
	PlayerInfo &player;
	std::function<void(bool)> callback;
	std::shared_ptr<Counter> counter;
	std::vector<const Outfit *> outfits;
	std::vector<const Ship *> models;
	std::vector<std::shared_ptr<Ship>> ships;
	std::vector<std::shared_ptr<Ship>> stored;
	size_t ship = 0;
	int step = 0;
	bool isOpen = false;
};
