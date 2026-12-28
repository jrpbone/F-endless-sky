/* BoardingBattle.h
Copyright (c) 2026 by John Ralph P. Bone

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

#include "Point.h"

#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Ship;



// The battle that is fought inside a ship when the player boards it. It is a
// separate screen that covers the game, and the game waits until it is over.
// There are battles on Android and on Windows.
class BoardingBattle {
public:
	// How a battle ended.
	class Result {
	public:
		// Read the result that the battle handed over.
		explicit Result(const std::string &text);

		// The ways a battle can end: "capture", "steal", "left", "blown", "dead", "cancel", or "error".
		std::string outcome = "error";
		// If something went wrong, what it was.
		std::string why;
		bool won = false;
		// The number of men that the player lost, and of enemies who were beaten.
		int lost = 0;
		int fallen = 0;
		// How long it took, in seconds.
		int seconds = 0;
		// How many of the enemies who surrendered want to join the player, and how
		// many were shot after they had surrendered.
		int joined = 0;
		// How many of them refused, and only come along to the next port.
		int refused = 0;
		int shot = 0;
		// Whether the captain was beaten, so that nobody aboard fights anymore.
		bool beaten = false;
		// Whether the player blew up the ship, and whether it was still docked by then.
		bool sabotage = false;
		bool damaged = false;
		// What was taken: the index in the list of plunder, and how many.
		std::vector<std::pair<int, int>> taken;
		// The men who survived the most battles, as text that only the battle understands.
		bool hasVeterans = false;
		std::string veterans;
		// Weapons of the player's fallen men that stayed behind: the name, and how many.
		std::vector<std::pair<std::string, int>> weaponsLost;
		// What became of the ships around, in the order in which the battle got them.
		class Neighbor {
		public:
			enum class State { HERE = 0, DESTROYED = 1, GONE = 2 };
			int index = 0;
			State state = State::HERE;
			double shields = 0.;
			double hull = 0.;
			// Relative to the ship that was boarded.
			Point position;
			Point velocity;
			double angle = 0.;
		};
		std::vector<Neighbor> neighbors;
		// The hull that the boarded ship has left, or a negative number if nothing hit it.
		double victimHull = -1.;
		// Whether the player's ship was destroyed in the meantime, and if so, how many
		// people, including the player, were on the other ship.
		bool lostShip = false;
		// When the player defended his own ship: how many attackers surrendered, and how much
		// of the cargo they got away with, in percent.
		int gave = 0;
		int stolen = 0;
		int aboard = 1;
	};

	// Something that can be taken from the ship.
	class Item {
	public:
		std::string name;
		int count = 0;
		double mass = 0.;
		int64_t value = 0;
		std::string category;
		// The ship cannot fly without this.
		bool isEssential = false;
		bool inCargo = false;
	};

	// Everything that the battle must know besides the two ships.
	class Setup {
	public:
		std::vector<Item> items;
		// If the ship cannot be captured, the reason.
		std::string noCapture;
		// Whether the crew has fought the player before.
		bool isAlert = false;
		std::string veterans;
		// The player's own ship is being boarded. The "victim" is the ship that attacks.
		bool isDefense = false;
		// The player goes through the hole that the attackers made.
		bool isCounterattack = false;
		// Why the player cannot go over to the ship that attacks, if so.
		std::string noReturn;
		// Passengers of the player who take bunks.
		int guests = 0;
	};

	// How the people are shared between two ships after one was captured.
	class Split {
	public:
		int yours = 0;
		int captured = 0;
		// People who do not fit into either ship.
		int left = 0;
		// Whether both ships have the crew that they need.
		bool isEnough = false;
	};

	// What the crew of a ship knows about a player who boarded it before.
	static constexpr int ALERT = 1;
	static constexpr int BEATEN = 2;
	static constexpr int STRIPPED = 4;


public:
	// Check if there can be a battle inside the given ship. Drones, creatures,
	// and ships from plugins do not have any rooms.
	static bool IsAvailable(const Ship &victim);
	// Check if there are rooms for a battle in the given ship.
	static bool HasRooms(const Ship &ship);
	// Check if the player fights when the given ship boards his own.
	static bool IsDefended(const Ship &you, const Ship &attacker);
	// Remember which ships are around, so that the player can see them from the ship that he boards.
	static void SetScene(const std::list<std::shared_ptr<Ship>> &ships);
	// Bring the ships around into the state in which the battle left them.
	static void Settle(const Result &result, Ship &victim);
	// Get the ships that arrived in the meantime, and forget them.
	static std::list<std::shared_ptr<Ship>> TakeArrivals();
	// Open the battle.
	static void Start(const Ship &you, const Ship &victim, const Setup &setup);
	// Share the crew: first the player's ship gets what it needs, then the captured
	// one. The people who joined go there first, and then the player's extra crew.
	static Split ShareCrew(const Ship &you, const Ship &victim, int yourCrew, int joined, int guests = 0);
	// Get what the battle handed over, or an empty string if it is not over yet.
	static std::string Poll();
	// Stop waiting for the battle.
	static void Cancel();
	// The music of loud and of stealthy battles is a song that the player chose from his
	// device. Get its name, or an empty string if there is none.
	static const std::string &Song(bool isLoud);
	// Open the file picker to choose a song, or remove the song.
	static void ChooseSong(bool isLoud);
	static void RemoveSong(bool isLoud);
};
