/* Helm.h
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

#include "Angle.h"
#include "Command.h"
#include "Point.h"

#include <cstddef>
#include <list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

class Panel;
class PlayerInfo;
class Projectile;
class Ship;



// The player flies his ship from the captain's seat on its deck, instead of looking at it from
// above. This keeps what he does there, and how high everything is while he does. All heights
// are zero as soon as he gets up.
class Helm {
public:
	// What the men in the turret seats do.
	enum class Order { FREE = 0, TARGET = 1, HOLD = 2 };


public:
	static bool IsOn();
	static void Start(const Panel *panel);
	// The panel that covers the game meanwhile.
	static const Panel *Seat();
	static void Stop(const std::list<std::shared_ptr<Ship>> &ships);
	// Whether ships go up and down.
	static bool HasHeight();

	// Handle one line that the deck sent. This may only happen while the engine waits.
	static void Handle(PlayerInfo &player, const std::list<std::shared_ptr<Ship>> &ships, const std::string &line);
	// While they fight on the deck, everything outside is as slow as during any other boarding battle.
	static void SetFighting(bool isFighting);
	// While he flies the ship from outside, a heavy hit can start a fire. Take it over when he comes to the deck.
	static void WatchFire(const PlayerInfo &player);
	static bool TakeFire();
	// Whether he took off since he was on the deck the last time. Somebody may have come on board unseen.
	static void NoteTakeOff();
	static bool TakeTakeOff();
	// How many steps of the game to calculate now.
	static int Steps();
	// Time stands still while the ship flies through a rift.
	static void Freeze(bool isFrozen);
	static bool IsFrozen();
	// Nobody flies through the walls of a station. The deck knows how large it is.
	static void SetWall(const Point &center, double radius);
	static double WallRadius();
	static void KeepOut(const std::list<std::shared_ptr<Ship>> &ships, Ship &flagship);

	// The keys that the player holds, or that he has just pressed.
	static Command TakeKeys(Command &pressed);
	// The ship slows down without turning around, as strongly as its engines can push it.
	static void Brake(Ship &flagship);
	// The autopilot wants to fly this fast. The ship slows down for it in the same way.
	static void Glide(const Point &velocity);
	// The direction in which he wants to go, if he steers with the mouse or with his finger.
	static std::optional<Point> Steering(const Ship &flagship);
	// Check if a man sits at this weapon of the player's ship.
	static bool IsManned(int hardpoint);
	static Order GetOrder();
	// The player sits at a gun himself. Get how far it still has to turn, and whether he shoots.
	static bool IsOwnGun(int hardpoint);
	static bool IsShooting();
	static Angle GunAngle();
	// While the deck is slow, a heavy turret would take minutes to turn. Get how much faster his own gun turns then.
	static double GunBoost(const Ship &ship, int hardpoint);
	// Where the first of his guns really points now, in degrees.
	static std::optional<double> GunPoints(const Ship &ship);

	// Every ship that the deck knows has a number.
	static int Id(const std::shared_ptr<Ship> &ship);
	static std::shared_ptr<Ship> Find(int id);

	// Something that the deck shows: a jammed gun, a missile that was shot down, or a tractor beam.
	static void Note(char kind, const Point &from, const Point &to, double fromHeight = 0., double toHeight = 0.);
	// Everything that happened since the last time, as a list.
	static std::string TakeNotes();

	// Move all ships up and down.
	static void StepHeights(const std::list<std::shared_ptr<Ship>> &ships, const Ship *flagship, int step);
	// A new shot flies to the height of what it is meant for, and a missile follows its target.
	static void Aim(Projectile &projectile, const std::list<std::shared_ptr<Ship>> &ships, const Ship *flagship);
	static void Rise(Projectile &projectile);
	// Check if something at the given height meets this ship.
	static bool Reaches(const Ship &ship, double height, double margin = 0.);
};
