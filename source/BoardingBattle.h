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

class Flotsam;
class PlayerInfo;
class Projectile;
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
		// "switch" is a capture after which the player flies the other ship himself.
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
		// Whether the player fixed his own ship at the reactor.
		bool repaired = false;
		// The cargo that goes along when the player changes to the captured ship: the index in
		// the list that the battle got, and how many.
		std::vector<std::pair<int, int>> haul;
		// When a ship docked while the player walked around in his own: which one of the ships
		// around it was, and where the player stood.
		int boarder = -1;
		// The player wants to hail one of the ships around him, or to look at the map, and then
		// go on walking.
		int hail = -1;
		bool showMap = false;
		// Cargo that the player threw out: the index in the list that the battle got, and how many.
		std::vector<std::pair<int, int>> jettisoned;
		// Ammunition that he used at one of the ship's own guns.
		std::vector<std::pair<std::string, int>> ammoUsed;
		// Prisoners who changed their minds and join the crew.
		int enlisted = 0;
		std::string standing;
		// The player went over to the ship that attacked, and this is how that ended.
		std::string second;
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
		// The player only walks around in his own ship.
		// A fire that broke out while he was not on the deck.
		bool isBurning = false;
		bool hasTakenOff = false;
		bool isWalk = false;
		// The player only moves the things inside his ship, while it is landed.
		bool isArranging = false;
		// Whether a plugin has a rift that leads somewhere.
		std::string station;
		bool isAtStation = false;
		bool hasRift = false;
		// Afterward the player stays on his own deck.
		bool canStay = false;
		// What the crew talks about: the day, their salaries, and what is still owed to them.
		int day = 0;
		int64_t salaries = 0;
		int64_t owed = 0;
		// Where the player already stands, if he walked around when the attackers came.
		std::string standing;
		// Why the player cannot go over to the ship that attacks, if so.
		std::string noReturn;
		// Passengers of the player who take bunks.
		int guests = 0;
		// How many of the crew come from where.
		std::string people;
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
	// Check if this system can show the page of the battles.
	static bool HasPage();
	// Check if the player fights when the given ship boards his own.
	static bool IsDefended(const Ship &you, const Ship &attacker);
	// Remember which ships are around, so that the player can see them from the ship that he boards.
	static void SetScene(const std::list<std::shared_ptr<Ship>> &ships);
	// Bring the ships around into the state in which the battle left them.
	static void Settle(const Result &result, Ship &victim);
	// Get one of the ships that the battle knows about. This only works until they are settled.
	static std::shared_ptr<Ship> Known(int index);
	// Ships that arrived while the player walked around are still there when he goes on.
	static void KeepScene();
	// Throw out the cargo that the player chose.
	static void Jettison(const Result &result, Ship &ship);
	// Move the cargo that the player chose to his new ship.
	static void Haul(const Result &result, Ship &from, Ship &to);
	// Get the ships that arrived in the meantime, and forget them.
	static std::list<std::shared_ptr<Ship>> TakeArrivals();
	// Open the battle.
	static void Start(const Ship &you, const Ship &victim, const Setup &setup);
	// Open the page for something else, like the rooms of a station.
	static void Open(const std::string &request);
	// Everything that the page has to know about a battle, in one line. The deck gets it while it is open.
	static std::string Request(const Ship &you, const Ship &victim, const Setup &setup);
	// If the page stays open after a battle, get its result once it is complete.
	static std::string TakeFight();
	// Share the crew: first the player's ship gets what it needs, then the captured
	// one. The people who joined go there first, and then the player's extra crew.
	static Split ShareCrew(const Ship &you, const Ship &victim, int yourCrew, int joined, int guests = 0);
	// The same if the player goes on in the captured ship: that one gets what it needs first.
	static Split ShareCrewSwitch(const Ship &you, const Ship &victim, int people);
	// While the player flies his ship from the deck, the game and the deck talk to each other all the time.
	// Get everything that the deck sent since the last time, one message per line.
	static std::string Receive();
	static void Send(const std::string &text);
	// Forget what the deck knows, because it starts to follow the real ships.
	static void StartLive();
	// The page that is open already shows something else now.
	static void Enter(const std::string &request);
	// Everything that moves right now.
	static std::string Snapshot(PlayerInfo &player, const std::list<std::shared_ptr<Ship>> &ships,
		const std::vector<Projectile> &projectiles, int step,
		const std::list<std::shared_ptr<Flotsam>> &flotsam);
	// What is around the ship when the player gets up again.
	static std::string Nearby(const Ship &ship);
	// The systems that the player knows, and his route.
	static std::string StarMap(const PlayerInfo &player);
	// The systems that one jump can take him to, for the second in command.
	static std::string NextSystems(const PlayerInfo &player);
	// Get what the battle handed over, or an empty string if it is not over yet.
	static std::string Poll();
	// Check if the battle has covered the game for a while, so that nobody can see the game.
	static bool IsCovering();
	// Stop waiting for the battle.
	static void Cancel();
	// The player landed, and the page of his deck waits behind the game until he takes off again. It can only
	// go on if he still has the same ship with the same rooms.
	static bool IsParked();
	static void KeepParked(const Ship &you);
	static bool CanUnpark(const Ship &you);
	static void Unpark(const Ship &you, const Setup &setup);
	// The music of loud and of stealthy battles is a song that the player chose from his
	// device. Get its name, or an empty string if there is none.
	static const std::string &Song(bool isLoud);
	// Open the file picker to choose a song, or remove the song.
	static void ChooseSong(bool isLoud);
	static void RemoveSong(bool isLoud);
};
