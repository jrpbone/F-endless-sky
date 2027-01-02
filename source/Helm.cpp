/* Helm.cpp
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

#include "Helm.h"

#include "Angle.h"
#include "GameData.h"
#include "Gamerules.h"
#include "Government.h"
#include "Hardpoint.h"
#include "Messages.h"
#include "Outfit.h"
#include "PlayerInfo.h"
#include "Projectile.h"
#include "Random.h"
#include "RoutePlan.h"
#include "Ship.h"
#include "System.h"
#include "Weapon.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <map>
#include <sstream>
#include <utility>

using namespace std;

namespace {
	// Nobody leaves this layer, because the rules of the game only know a flat space.
	constexpr double LIMIT = 1200.;
	constexpr double TO_RADIANS = 3.14159265358979 / 180.;

	bool isOn = false;
	bool hasFight = false;
	const Panel *seat = nullptr;
	// How long the deck has been silent. If it is paused, the game waits too.
	// Since when time stands still.
	optional<chrono::steady_clock::time_point> frozen;
	int silence = 0;
	// The keys that are held down, and those that were only tapped.
	Command held;
	deque<Command> tapped;
	optional<Point> steering;
	bool isBraking = false;
	// The angle at which the player's ship climbs, in degrees.
	double wantedPitch = 0.;
	// He wants to go back to the height of the planets.
	bool isLeveling = false;
	// A fire on board while the player flies the ship from outside. His second in command takes care of it.
	int fire = 0;
	bool hasTakenOff = false;
	double lastHull = 0.;
	const Ship *lastShip = nullptr;
	optional<Point> glide;
	double pace = 1.;
	double wait = 0.;
	Helm::Order order = Helm::Order::FREE;
	set<int> manned;
	// The guns that the player aims himself.
	set<int> ownGuns;
	bool isShooting = false;
	const Ship *gunShip = nullptr;
	Angle gunAngle;
	double gunSlope = 0.;

	Point wallCenter;
	double wallRadius = 0.;

	map<int, weak_ptr<Ship>> known;
	int lastId = 0;
	vector<string> notes;

	// The deck only counts the places that have a weapon.
	set<int> ReadPlaces(istringstream &in, const Ship &ship)
	{
		set<int> places;
		for(int place; in >> place; )
			places.insert(place);
		set<int> result;
		int place = 0;
		int index = 0;
		for(const Hardpoint &hardpoint : ship.Weapons())
		{
			if(hardpoint.GetOutfit() && places.contains(place++))
				result.insert(index);
			++index;
		}
		return result;
	}

	// The autopilot flies on its own, and all of these places are at height zero.
	bool IsOnAutopilot(const Ship &ship)
	{
		return ship.IsEnteringHyperspace() || ship.IsHyperspacing() || ship.Zoom() < 1.
			|| ship.Commands().Has(Command::LAND | Command::JUMP | Command::BOARD);
	}

	// Go to a height smoothly, at most this much per step.
	void GoTo(Ship &ship, double target, double most)
	{
		const double want = clamp((target - ship.Altitude()) * .03, -most, most);
		const double rise = ship.Climb() + clamp(want - ship.Climb(), -most * .04, most * .04);
		ship.SetAltitude(clamp(ship.Altitude() + rise, -LIMIT, LIMIT), rise);
	}
}



bool Helm::IsOn()
{
	return isOn;
}



const Panel *Helm::Seat()
{
	return isOn ? seat : nullptr;
}



void Helm::Start(const Panel *panel)
{
	isOn = true;
	frozen.reset();
	hasFight = false;
	seat = panel;
	silence = 0;
	held = Command();
	tapped.clear();
	steering.reset();
	wantedPitch = 0.;
	isLeveling = false;
	glide.reset();
	isBraking = false;
	pace = 1.;
	wait = 0.;
	order = Order::FREE;
	manned.clear();
	ownGuns.clear();
	isShooting = false;
	known.clear();
	notes.clear();
}



void Helm::Stop(const list<shared_ptr<Ship>> &ships)
{
	isOn = false;
	frozen.reset();
	wallRadius = 0.;
	manned.clear();
	for(const shared_ptr<Ship> &ship : ships)
		ship->SetAltitude(0., 0.);
}



void Helm::SetWall(const Point &center, double radius)
{
	wallCenter = center;
	wallRadius = radius;
}



double Helm::WallRadius()
{
	return wallRadius;
}



void Helm::KeepOut(const list<shared_ptr<Ship>> &ships, Ship &flagship)
{
	if(wallRadius <= 0.)
		return;
	for(const shared_ptr<Ship> &it : ships)
	{
		if(it->GetSystem() != flagship.GetSystem() || it->IsDestroyed() || it->Zoom() < 1.)
			continue;
		const Point out = it->Position() - wallCenter;
		const double distance = out.Length();
		const double least = wallRadius + it->Radius();
		if(distance >= least)
			continue;
		const Point unit = distance > 1. ? out / distance : Point(0., 1.);
		it->SetPosition(wallCenter + unit * least);
		const double inward = it->Velocity().Dot(unit);
		if(inward < 0.)
			it->SetVelocity(it->Velocity() - unit * inward);
	}
}



bool Helm::HasHeight()
{
	return isOn && GameData::GetGamerules().DeckHeight();
}



void Helm::Handle(PlayerInfo &player, const list<shared_ptr<Ship>> &ships, const string &line)
{
	silence = 0;
	istringstream in(line);
	string key;
	in >> key;
	Ship *flagship = player.Flagship();
	if(!flagship)
		return;

	if(key == "keys")
	{
		// Forward, back, turn, fire, missiles, afterburner, the direction in degrees or "-", and the climb.
		int forward = 0;
		int back = 0;
		int turn = 0;
		int fire = 0;
		int missiles = 0;
		int boost = 0;
		string direction;
		double climb = 0.;
		in >> forward >> back >> turn >> fire >> missiles >> boost >> direction >> climb;
		held = Command();
		if(forward)
			held |= Command::FORWARD;
		// This also ends the autopilot.
		isBraking = back;
		if(back && IsOnAutopilot(*flagship))
			held |= Command::BACK;
		if(turn)
			held |= turn < 0 ? Command::LEFT : Command::RIGHT;
		if(fire)
			held |= Command::PRIMARY;
		if(missiles)
			held |= Command::SECONDARY;
		if(boost)
			held |= Command::AFTERBURNER;
		steering.reset();
		if(!direction.empty() && direction != "-")
		{
			const double degrees = strtod(direction.c_str(), nullptr);
			if(isfinite(degrees))
				steering = Angle(degrees).Unit() * 1000.;
		}
		if(isfinite(climb))
			wantedPitch = clamp(climb, -45., 45.);
	}
	else if(key == "level")
	{
		int value = 0;
		in >> value;
		isLeveling = value;
	}
	else if(key == "pause")
		silence = 1000;
	else if(key == "do")
	{
		string action;
		in >> action;
		if(action == "jump")
			tapped.push_back(Command::JUMP);
		else if(action == "fleet")
			tapped.push_back(Command::JUMP | Command::FLEET_JUMP);
		else if(action == "land")
			tapped.push_back(Command::LAND);
		else if(action == "board")
			tapped.push_back(Command::BOARD);
		else if(action == "stop")
			tapped.push_back(Command::STOP);
		else if(action == "cloak")
			tapped.push_back(Command::CLOAK);
		else if(action == "hostile")
			tapped.push_back(Command::NEXT_HOSTILE);
		else if(action == "disabled")
			tapped.push_back(Command::NEXT_DISABLED);
		else if(action == "friendly")
			tapped.push_back(Command::NEXT_FRIENDLY);
		else if(action == "target")
		{
			int id = -1;
			in >> id;
			flagship->SetTargetShip(Find(id));
		}
	}
	else if(key == "order")
	{
		int value = 0;
		in >> value;
		order = static_cast<Order>(clamp(value, 0, 2));
	}
	else if(key == "man")
		manned = ReadPlaces(in, *flagship);
	else if(key == "gun")
	{
		// Whether he shoots, the direction in degrees, how steep, and which guns.
		int fire = 0;
		double degrees = 0.;
		double slope = 0.;
		in >> fire >> degrees >> slope;
		isShooting = fire;
		if(isfinite(degrees) && isfinite(slope))
		{
			gunAngle = Angle(degrees);
			gunSlope = clamp(slope, -1.4, 1.4);
		}
		ownGuns = ReadPlaces(in, *flagship);
		gunShip = flagship;
	}
	else if(key == "heal")
	{
		double hull = 0.;
		in >> hull;
		if(!flagship->IsDestroyed() && hull > 0.)
			flagship->SetCondition(flagship->ShieldLevel(), min(flagship->MaxHull(), flagship->HullLevel() + hull));
	}
	else if(key == "burn")
	{
		// A fire on board, or a coolant leak.
		double hull = 0.;
		double heat = 0.;
		in >> hull >> heat;
		if(!flagship->IsDestroyed() && !flagship->IsDisabled())
			flagship->Burn(clamp(hull, 0., .01), clamp(heat, 0., .01));
	}
	else if(key == "pace")
	{
		in >> pace;
		pace = clamp(pace, .1, 6.);
	}
	else if(key == "missile")
	{
		// Only this kind of missile, or all of them.
		string name;
		getline(in >> ws, name);
		player.DeselectAllSecondaries();
		set<const Outfit *> added;
		for(const Hardpoint &hardpoint : flagship->Weapons())
		{
			const Outfit *outfit = hardpoint.GetOutfit();
			if(outfit && outfit->GetWeapon()->Icon() && (name.empty() || outfit->TrueName() == name)
					&& added.insert(outfit).second)
				player.ToggleAnySecondary(outfit);
		}
	}
	else if(key == "route")
	{
		string name;
		getline(in >> ws, name);
		vector<const System *> &plan = player.TravelPlan();
		const bool isJumping = flagship->IsEnteringHyperspace();
		const System *source = isJumping ? flagship->GetTargetSystem() : flagship->GetSystem();
		const System *target = name.empty() ? nullptr : GameData::Systems().Find(name);
		if(!source || (target && !player.HasSeen(*target)))
			return;
		if(!target || target == source)
			plan.clear();
		else
		{
			const RoutePlan route(*source, *target, &player);
			if(!route.HasRoute())
				return;
			plan = route.Plan();
		}
		if(!isJumping)
			flagship->SetTargetSystem(nullptr);
		else
			plan.push_back(source);
		player.SetTravelDestination(nullptr);
	}
	else if(key == "via")
	{
		// One more stop after the end of the route, as if he held Shift on the map.
		string name;
		getline(in >> ws, name);
		vector<const System *> &plan = player.TravelPlan();
		const System *target = GameData::Systems().Find(name);
		if(!target || !player.HasSeen(*target) || plan.empty() || plan.front() == target)
			return;
		const RoutePlan route(*plan.front(), *target, &player);
		if(!route.HasRoute())
			return;
		const vector<const System *> more = route.Plan();
		plan.insert(plan.begin(), more.begin(), more.end());
		player.SetTravelDestination(nullptr);
	}
}



void Helm::WatchFire(const PlayerInfo &player)
{
	static constexpr int LENGTH = 60 * 40;
	static constexpr int PAUSE = 60 * 180;
	const Ship *flagship = player.Flagship();
	const int often = GameData::GetGamerules().DeckEmergencies();
	if(!flagship || flagship != lastShip || !often || player.GetPlanet() || flagship->IsDisabled() || flagship->IsDestroyed())
	{
		fire = 0;
		lastShip = flagship;
		lastHull = flagship ? flagship->HullLevel() : 0.;
		return;
	}
	const double hull = flagship->HullLevel();
	const bool isHit = hull < lastHull - .001 && flagship->ShieldLevel() <= 0.;
	lastHull = hull;
	const auto tell = [&player](const string &text) -> void {
		Messages::Add({text, GameData::MessageCategories().Get("normal")});
	};
	const bool hasHelp = flagship->Crew() > 1;
	if(fire > 0 && !--fire)
	{
		tell(hasHelp ? "Your crew put out the fire on board." : "The fire on board is out.");
		fire = -PAUSE;
	}
	else if(fire < 0)
		++fire;
	else if(!fire && isHit && hull < .5 * flagship->MaxHull() && !Random::Int(often > 1 ? 5 : 15))
	{
		tell(hasHelp ? "Fire on board! Your second in command is sending people." : "Fire on board!");
		fire = LENGTH;
	}
}



void Helm::NoteTakeOff()
{
	hasTakenOff = true;
}



bool Helm::TakeTakeOff()
{
	return exchange(hasTakenOff, false);
}



bool Helm::TakeFire()
{
	const bool isBurning = fire > 0;
	if(isBurning)
		fire = -60 * 180;
	return isBurning;
}



void Helm::SetFighting(bool isFighting)
{
	hasFight = isFighting;
}



void Helm::Freeze(bool isFrozen)
{
	frozen.reset();
	if(isFrozen)
		frozen = chrono::steady_clock::now();
}



bool Helm::IsFrozen()
{
	// Do not wait forever for a deck that does not answer.
	if(frozen && chrono::steady_clock::now() - *frozen > chrono::seconds(40))
		frozen.reset();
	return frozen.has_value();
}



int Helm::Steps()
{
	if(IsFrozen())
		return 0;
	if(++silence > 45)
		return 0;
	const Gamerules &rules = GameData::GetGamerules();
	wait += hasFight ? min(rules.DeckSpeed(), rules.BoardingBattleSpeed()) : rules.DeckSpeed() * pace;
	const int steps = min(3, static_cast<int>(wait));
	wait = min(1., wait - steps);
	return steps;
}



Command Helm::TakeKeys(Command &pressed)
{
	// Only one at a time, or the game overlooks some of them.
	pressed = Command();
	if(!tapped.empty())
	{
		pressed = tapped.front();
		tapped.pop_front();
	}
	return held | pressed;
}



void Helm::Brake(Ship &flagship)
{
	const optional<Point> wanted = glide;
	glide.reset();
	if(!isOn || flagship.IsDisabled() || flagship.IsDestroyed() || flagship.IsHyperspacing() || flagship.Zoom() < 1.)
		return;
	if(wanted)
	{
		// Only take away what is too much. The engines do the rest.
		const Point excess = flagship.Velocity() - *wanted;
		const Point direction = wanted->Unit();
		const double along = excess.Dot(direction);
		const Point surplus = *wanted ? excess - direction * min(0., along) : excess;
		const double size = surplus.Length();
		if(size > 0.)
			flagship.ApplyForce(surplus * (-min(1., flagship.Acceleration() / size) * flagship.InertialMass()));
		return;
	}
	if(!isBraking || IsOnAutopilot(flagship))
		return;
	const double speed = flagship.Velocity().Length();
	if(speed > 0.)
		flagship.ApplyForce(flagship.Velocity() * (-min(1., flagship.Acceleration() / speed) * flagship.InertialMass()));
}



void Helm::Glide(const Point &velocity)
{
	glide = velocity;
}



optional<Point> Helm::Steering(const Ship &flagship)
{
	return IsOnAutopilot(flagship) ? nullopt : steering;
}



bool Helm::IsManned(int hardpoint)
{
	return isOn && (manned.contains(hardpoint) || ownGuns.contains(hardpoint));
}



bool Helm::IsOwnGun(int hardpoint)
{
	return isOn && ownGuns.contains(hardpoint);
}



bool Helm::IsShooting()
{
	return isShooting;
}



double Helm::GunBoost(const Ship &ship, int hardpoint)
{
	static constexpr double LEAST = 6.;
	if(pace >= .5 || &ship != gunShip || !IsOwnGun(hardpoint))
		return 1.;
	const double rate = ship.Weapons()[hardpoint].TurnRate(ship);
	return rate > 0. ? max(1., LEAST / rate) : 1.;
}



optional<double> Helm::GunPoints(const Ship &ship)
{
	if(!isOn || &ship != gunShip || ownGuns.empty() || *ownGuns.begin() >= static_cast<int>(ship.Weapons().size()))
		return nullopt;
	return (ship.Facing() + ship.Weapons()[*ownGuns.begin()].GetAngle()).AbsDegrees();
}



Angle Helm::GunAngle()
{
	return gunAngle;
}



Helm::Order Helm::GetOrder()
{
	return order;
}



int Helm::Id(const shared_ptr<Ship> &ship)
{
	if(!ship)
		return -1;
	for(const auto &[id, other] : known)
		if(other.lock() == ship)
			return id;
	erase_if(known, [](const auto &it) { return it.second.expired(); });
	known[++lastId] = ship;
	return lastId;
}



shared_ptr<Ship> Helm::Find(int id)
{
	const auto it = known.find(id);
	return it == known.end() ? nullptr : it->second.lock();
}



void Helm::Note(char kind, const Point &from, const Point &to, double fromHeight, double toHeight)
{
	if(!isOn || notes.size() >= 40)
		return;
	ostringstream out;
	out << "[\"" << kind << "\"," << llround(from.X()) << ',' << llround(from.Y()) << ',' << llround(fromHeight)
		<< ',' << llround(to.X()) << ',' << llround(to.Y()) << ',' << llround(toHeight) << ']';
	notes.push_back(out.str());
}



string Helm::TakeNotes()
{
	string result;
	for(const string &note : notes)
		result += (result.empty() ? "" : ",") + note;
	notes.clear();
	return result;
}



void Helm::StepHeights(const list<shared_ptr<Ship>> &ships, const Ship *flagship, int step)
{
	if(!HasHeight() || !flagship)
		return;
	for(const shared_ptr<Ship> &it : ships)
	{
		Ship &ship = *it;
		if(ship.GetSystem() != flagship->GetSystem())
		{
			ship.SetAltitude(0., 0.);
			continue;
		}
		const double most = max(.6, ship.MaxVelocity() * .45);
		if(ship.IsDestroyed() || ship.IsDisabled())
		{
			// It drifts on.
			const double rise = ship.Climb() * .98;
			ship.SetAltitude(clamp(ship.Altitude() + rise, -LIMIT, LIMIT), rise);
			continue;
		}
		if(&ship == flagship)
		{
			if(IsOnAutopilot(ship))
			{
				GoTo(ship, 0., max(most * 1.5, fabs(ship.Altitude()) * .02));
				continue;
			}
			if(isLeveling)
			{
				GoTo(ship, 0., max(most, 1.5));
				continue;
			}
			// It climbs in the direction of its nose. Near the end of the layer it levels out.
			const double speed = max(0., ship.Velocity().Dot(ship.Facing().Unit()));
			double rise = speed * sin(wantedPitch * TO_RADIANS);
			const double room = rise > 0. ? LIMIT - ship.Altitude() : LIMIT + ship.Altitude();
			rise *= clamp(room / 90., 0., 1.);
			rise = ship.Climb() + clamp(rise - ship.Climb(), -.12, .12);
			ship.SetAltitude(clamp(ship.Altitude() + rise, -LIMIT, LIMIT), rise);
			continue;
		}
		// Every ship has its own way of weaving up and down.
		const double phase = (reinterpret_cast<uintptr_t>(&ship) >> 6) % 628 * .01;
		const double weave = sin(step * .012 + phase);
		const shared_ptr<Ship> target = ship.GetTargetShip();
		const shared_ptr<Ship> parent = ship.GetParent();
		double height = 45. * sin(step * .002 + phase) + 25. * sin(phase * 7.);
		if(IsOnAutopilot(ship))
			height = ship.Commands().Has(Command::BOARD) && target ? target->Altitude() : 0.;
		else if(target && target->GetSystem() == ship.GetSystem() && ship.GetGovernment()->IsEnemy(target->GetGovernment()))
		{
			// Fast ships dive at their enemies and pull away, and large ones only go to the same height.
			const double agility = clamp(ship.MaxVelocity() / 12., .1, 1.);
			height = target->Altitude() + weave * 120. * agility;
		}
		else if(parent && parent->GetSystem() == ship.GetSystem())
			height = parent->Altitude() + 40. * sin(phase * 3.) + 10. * weave;
		GoTo(ship, height, most);
	}
}



void Helm::Aim(Projectile &projectile, const list<shared_ptr<Ship>> &ships, const Ship *flagship)
{
	if(!HasHeight() || !flagship)
		return;
	const shared_ptr<const Ship> parent = projectile.ParentShip().lock();
	if(!parent || parent->GetSystem() != flagship->GetSystem())
		return;
	const Weapon &weapon = projectile.GetWeapon();
	const double speed = max(1., projectile.Velocity().Length());
	const Point direction = projectile.Velocity().Unit();
	const double range = max(100., weapon.TotalLifetime() * speed);
	// How far away and how high is whatever this shot is going to meet?
	double distance = 0.;
	double height = 0.;
	for(const shared_ptr<Ship> &ship : ships)
	{
		if(ship == parent || ship->GetSystem() != parent->GetSystem() || ship->IsDestroyed()
				|| (!ship->GetGovernment()->IsEnemy(parent->GetGovernment()) && parent->GetTargetShip() != ship))
			continue;
		const Point offset = ship->Position() - projectile.Position();
		const double ahead = offset.Dot(direction);
		if(ahead <= 0. || ahead > range + ship->Radius() || (distance && ahead > distance))
			continue;
		if(fabs(offset.Cross(direction)) < ship->Radius() * 1.3 + ahead * .06)
		{
			distance = ahead;
			height = ship->Altitude() + ship->Climb() * ahead / speed;
		}
	}
	const double wanted = distance ? (height - parent->Altitude()) / max(20., distance) : 0.;
	double slope = wanted;
	if(parent.get() == flagship && !weapon.TurretTurn() && !weapon.Homing())
	{
		// The fixed guns shoot where the nose points. The player steers left and right, and the guns make up for a small difference in height.
		const double nose = tan(wantedPitch * TO_RADIANS);
		slope = distance && fabs(wanted - nose) < .36 ? wanted : nose;
	}
	else if(parent.get() == flagship && isShooting && !ownGuns.empty() && weapon.TurretTurn()
			&& gunAngle.Unit().Dot(direction) > .97)
	{
		// The player aims this one, so it goes where he looks. He does not have to be perfect.
		if(!distance || fabs(wanted - gunSlope) > .12)
			slope = gunSlope;
	}
	else if(!weapon.TurretTurn())
		slope = clamp(slope, -.7, .7);
	slope = clamp(slope, -1.4, 1.4);
	projectile.SetAltitude(parent->Altitude(), slope * speed);
}



void Helm::Rise(Projectile &projectile)
{
	if(!HasHeight())
		return;
	double rise = projectile.Climb();
	const Weapon &weapon = projectile.GetWeapon();
	if(weapon.Homing())
	{
		const shared_ptr<Entity> target = projectile.TargetPtr();
		if(target && target->EntityType() == Entity::Type::SHIP)
		{
			const double speed = max(1., projectile.Velocity().Length());
			const double steps = max(1., projectile.Position().Distance(target->Position()) / speed);
			const double most = speed * max(.02, weapon.Turn() * TO_RADIANS);
			rise += clamp((target->Altitude() - projectile.Altitude()) / steps - rise, -most, most);
		}
	}
	projectile.SetAltitude(projectile.Altitude() + rise, rise);
}



bool Helm::Reaches(const Ship &ship, double height, double margin)
{
	// Ships are about a third as thick as they are wide. Be generous, or nobody hits small ones.
	return !HasHeight() || fabs(ship.Altitude() - height) <= max(16., min(ship.Width(), ship.Height()) * .3) + margin;
}
