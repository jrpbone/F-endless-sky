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
#include "Outfit.h"
#include "PlayerInfo.h"
#include "Projectile.h"
#include "RoutePlan.h"
#include "Ship.h"
#include "System.h"
#include "Weapon.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

using namespace std;

namespace {
	// Nobody leaves this layer, because the rules of the game only know a flat space.
	constexpr double LIMIT = 320.;
	constexpr double TO_RADIANS = 3.14159265358979 / 180.;

	bool isOn = false;
	const Panel *seat = nullptr;
	// How long the deck has been silent. If it is paused, the game waits too.
	int silence = 0;
	// The keys that are held down, and those that were only tapped.
	Command held;
	Command tapped;
	optional<Point> steering;
	bool isBraking = false;
	// The angle at which the player's ship climbs, in degrees.
	double wantedPitch = 0.;
	double pace = 1.;
	double wait = 0.;
	Helm::Order order = Helm::Order::FREE;
	set<int> manned;

	map<int, weak_ptr<Ship>> known;
	int lastId = 0;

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
	seat = panel;
	silence = 0;
	held = Command();
	tapped = Command();
	steering.reset();
	wantedPitch = 0.;
	isBraking = false;
	pace = 1.;
	wait = 0.;
	order = Order::FREE;
	manned.clear();
	known.clear();
}



void Helm::Stop(const list<shared_ptr<Ship>> &ships)
{
	isOn = false;
	manned.clear();
	for(const shared_ptr<Ship> &ship : ships)
		ship->SetAltitude(0., 0.);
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
	else if(key == "pause")
		silence = 1000;
	else if(key == "do")
	{
		string action;
		in >> action;
		if(action == "jump")
			tapped |= Command::JUMP;
		else if(action == "fleet")
			tapped |= Command::JUMP | Command::FLEET_JUMP;
		else if(action == "land")
			tapped |= Command::LAND;
		else if(action == "board")
			tapped |= Command::BOARD;
		else if(action == "stop")
			tapped |= Command::STOP;
		else if(action == "cloak")
			tapped |= Command::CLOAK;
		else if(action == "hostile")
			tapped |= Command::NEXT_HOSTILE;
		else if(action == "friendly")
			tapped |= Command::NEXT_FRIENDLY;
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
	{
		// The deck only counts the places that have a weapon.
		set<int> places;
		for(int place; in >> place; )
			places.insert(place);
		manned.clear();
		int place = 0;
		int index = 0;
		for(const Hardpoint &hardpoint : flagship->Weapons())
		{
			if(hardpoint.GetOutfit() && places.contains(place++))
				manned.insert(index);
			++index;
		}
	}
	else if(key == "heal")
	{
		double hull = 0.;
		in >> hull;
		if(!flagship->IsDestroyed() && hull > 0.)
			flagship->SetCondition(flagship->ShieldLevel(), min(flagship->MaxHull(), flagship->HullLevel() + hull));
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
}



int Helm::Steps()
{
	if(++silence > 45)
		return 0;
	wait += GameData::GetGamerules().DeckSpeed() * pace;
	const int steps = min(3, static_cast<int>(wait));
	wait = min(1., wait - steps);
	return steps;
}



Command Helm::TakeKeys(Command &pressed)
{
	pressed = tapped;
	tapped = Command();
	return held | pressed;
}



void Helm::Brake(Ship &flagship)
{
	if(!isOn || !isBraking || IsOnAutopilot(flagship) || flagship.IsDisabled() || flagship.IsDestroyed())
		return;
	const double speed = flagship.Velocity().Length();
	if(speed > 0.)
		flagship.ApplyForce(flagship.Velocity() * (-min(1., flagship.Acceleration() / speed) * flagship.InertialMass()));
}



optional<Point> Helm::Steering(const Ship &flagship)
{
	return IsOnAutopilot(flagship) ? nullopt : steering;
}



bool Helm::IsManned(int hardpoint)
{
	return isOn && manned.contains(hardpoint);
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
				GoTo(ship, 0., most * 1.5);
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
