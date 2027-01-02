/* BoardingBattle.cpp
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

#include "BoardingBattle.h"

#include "AI.h"
#include "Color.h"
#include "Command.h"
#include "DataFile.h"
#include "DataNode.h"
#include "Effect.h"
#include "Fleet.h"
#include "Flotsam.h"
#include "GameData.h"
#include "Gamerules.h"
#include "Government.h"
#include "Helm.h"
#include "Messages.h"
#include "Mission.h"
#include "Outfit.h"
#include "Personality.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Projectile.h"
#include "Random.h"
#include "Ship.h"
#include "ShipDecks.h"
#include "ShipJumpNavigation.h"
#include "audio/Sound.h"
#include "image/Sprite.h"
#include "StellarObject.h"
#include "Swizzle.h"
#include "System.h"
#include "Weapon.h"

#ifdef __ANDROID__
#include "AndroidBattle.h"
#define ES_BATTLES AndroidBattle()
#elif defined(_WIN64)
#include "windows/WinBattle.h"
#define ES_BATTLES WinBattle()
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <sstream>

using namespace std;

namespace {
	// The ship that is docked to the one where the fight takes place, if it is not the player's.
	const Ship *docked = nullptr;
	// Whether the player only walks around in his own ship.
	bool isWalking = false;
	// The part of a result that has arrived.
	// The ship whose deck waits while the player is on a planet.
	string parkedShip;
	string fight;
	// Since when the battle is open.
	optional<chrono::steady_clock::time_point> opened;
	// He only stopped to talk to somebody or to look at the map.
	bool isResuming = false;
	// The player's cargo in the order in which the battle got it.
	vector<pair<string, const Outfit *>> carried;

	// Write a string so that the battle can read it as JSON.
	string Quote(const string &text)
	{
		string result = "\"";
		for(char c : text)
		{
			if(c == '"' || c == '\\')
				result += '\\';
			if(static_cast<unsigned char>(c) >= ' ')
				result += c;
		}
		return result + '"';
	}

	string Number(double value)
	{
		ostringstream out;
		out.precision(12);
		out << value;
		return out.str();
	}

	string HexColor(const Color &color)
	{
		char text[8];
		const auto part = [&color](int i) -> int { return clamp(static_cast<int>(color.Get()[i] * 255.f), 0, 255); };
		snprintf(text, sizeof(text), "#%02x%02x%02x", part(0), part(1), part(2));
		return text;
	}

	// Check if this is a weapon that somebody can carry. A mug is not one.
	bool IsWeapon(const Outfit &outfit)
	{
		return outfit.Get("capture attack") >= .5
			&& (outfit.Category() == "Hand to Hand" || outfit.Category() == "Unique");
	}

	// Check if this is a turret, a barricade, or another machine that is built into the ship
	// and only defends it.
	bool IsStation(const Outfit &outfit)
	{
		return outfit.Get("capture defense") > 0. && outfit.Get("capture attack") <= 0.;
	}

	// Count the hand to hand weapons of a ship, and get the most common one.
	int CountWeapons(const Ship &ship, string &name)
	{
		int total = 0;
		int most = 0;
		for(const auto &[outfit, count] : ship.Outfits())
			if(count > 0 && IsWeapon(*outfit))
			{
				total += count;
				if(count > most)
				{
					most = count;
					name = outfit->DisplayName();
				}
			}
		return total;
	}

	// List the outfits of a ship that pass the given check.
	string ListOutfits(const Ship &ship, bool (*check)(const Outfit &))
	{
		string result = "[";
		for(const auto &[outfit, count] : ship.Outfits())
			if(count > 0 && check(*outfit))
				result += (result.size() > 1 ? ",[" : "[") + Quote(outfit->TrueName()) + ',' + to_string(count) + ']';
		return result + ']';
	}

	// The captains of these governments rather blow up their ship than lose it.
	bool IsFanatic(const Government *government)
	{
		if(!government)
			return false;
		const string &name = government->TrueName();
		return name.starts_with("Pirate") || name.starts_with("Korath") || name.starts_with("Marauder")
			|| name == "Hai (Unfettered)" || name.starts_with("Bounty");
	}

	// Describe what can be seen from this ship: the closest planet, moon or station,
	// how far away and how big it is, and the star that lights it.
	string Surroundings(const Ship &ship)
	{
		if(!ship.GetSystem())
			return "null";
		const StellarObject *closest = nullptr;
		const StellarObject *star = nullptr;
		double distance = 0.;
		for(const StellarObject &object : ship.GetSystem()->Objects())
		{
			if(!object.HasSprite())
				continue;
			if(object.GetSprite()->Name().starts_with("star/"))
			{
				if(!star || object.Radius() > star->Radius())
					star = &object;
				continue;
			}
			if(!object.GetSprite()->Name().starts_with("planet/"))
				continue;
			const double d = max(0., ship.Position().Distance(object.Position()) - object.Radius());
			if(!closest || d < distance)
			{
				closest = &object;
				distance = d;
			}
		}
		ostringstream out;
		out << "{\"planet\":" << Quote(closest ? closest->GetSprite()->Name() : "")
			<< ",\"star\":" << Quote(star ? star->GetSprite()->Name() : "")
			<< ",\"d\":" << Number(round(distance))
			<< ",\"r\":" << Number(closest ? round(closest->Radius()) : 0.);
		if(closest)
			out << ",\"px\":" << Number(round(closest->Position().X() - ship.Position().X()))
				<< ",\"py\":" << Number(round(closest->Position().Y() - ship.Position().Y()));
		// Whether there are lights at night, and whether this is a place where people get robbed.
		out << ",\"pop\":" << (closest && closest->HasValidPlanet() && closest->GetPlanet()->IsInhabited() ? 1 : 0)
			<< ",\"danger\":" << Number(ship.GetSystem()->Danger());
		if(star)
			out << ",\"sx\":" << Number(round(star->Position().X() - ship.Position().X()))
				<< ",\"sy\":" << Number(round(star->Position().Y() - ship.Position().Y()));
		out << '}';
		return out.str();
	}

	// The ships that were around when the player boarded.
	vector<weak_ptr<Ship>> scene;
	// The ships that the battle knows about, in order. Those that only arrive later belong to
	// nobody else yet, so they are kept here.
	vector<weak_ptr<Ship>> known;
	vector<shared_ptr<Ship>> pending;
	list<shared_ptr<Ship>> arrivals;

	// Choose which fleets show up while the player is busy, and after how many seconds of the battle.
	vector<pair<double, shared_ptr<Ship>>> LaterShips(const Ship &victim)
	{
		// Nobody boards a ship for longer than this.
		static constexpr double LONGEST = 1500.;
		static constexpr size_t FLEETS = 2;
		static constexpr size_t MOST = 8;
		vector<pair<double, shared_ptr<Ship>>> result;
		const Gamerules &rules = GameData::GetGamerules();
		const double speed = rules.BoardingBattleSpeed();
		const double multiplier = rules.FleetMultiplier();
		if(speed <= 0. || multiplier <= 0. || !victim.GetSystem())
			return result;
		vector<pair<double, const Fleet *>> next;
		for(const auto &fleet : victim.GetSystem()->Fleets())
		{
			if(!fleet.Get()->GetGovernment() || !fleet.CanTrigger())
				continue;
			// The game rolls the dice for this in each frame.
			const double frames = -log(1. - Random::Real()) * fleet.Period() / multiplier;
			const double seconds = 10. + frames / (60. * speed);
			if(seconds < LONGEST)
				next.emplace_back(seconds, fleet.Get());
		}
		sort(next.begin(), next.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
		if(next.size() > FLEETS)
			next.resize(FLEETS);
		for(const auto &[seconds, fleet] : next)
		{
			list<shared_ptr<Ship>> ships;
			fleet->Enter(*victim.GetSystem(), ships);
			int count = 0;
			for(const shared_ptr<Ship> &ship : ships)
				if(!ship->CanBeCarried() && ship->HasSprite() && result.size() < MOST)
					result.emplace_back(seconds + 2.5 * count++, ship);
		}
		return result;
	}

	// Some of the ships that usually fly around here. They only pass by in the distance.
	vector<shared_ptr<Ship>> Traffic(const Ship &victim)
	{
		static constexpr size_t MOST = 6;
		vector<shared_ptr<Ship>> result;
		if(!victim.GetSystem() || victim.GetSystem()->Fleets().empty())
			return result;
		const auto &fleets = victim.GetSystem()->Fleets();
		for(int i = 0; i < 4; ++i)
		{
			const Fleet *fleet = fleets[Random::Int(fleets.size())].Get();
			if(!fleet->GetGovernment() || fleet->GetGovernment()->IsEnemy())
				continue;
			list<shared_ptr<Ship>> ships;
			fleet->Enter(*victim.GetSystem(), ships);
			for(const shared_ptr<Ship> &ship : ships)
				if(result.size() < MOST && ship->HasSprite() && ranges::none_of(result,
						[&ship](const shared_ptr<Ship> &it) { return it->TrueModelName() == ship->TrueModelName(); }))
					result.push_back(ship);
		}
		return result;
	}

	// The direction in which this ship leaves the system, or a negative number if it stays.
	double WayOut(const Ship &ship)
	{
		const System *system = ship.GetSystem();
		if(!system || ship.IsYours() || ship.IsSpecial() || !ship.JumpsRemaining())
			return -1.;
		const System *target = ship.GetTargetSystem();
		if(!target && !system->Links().empty())
			target = *next(system->Links().begin(), Random::Int(system->Links().size()));
		if(!target)
			return -1.;
		return Angle(target->Position() - system->Position()).AbsDegrees();
	}

	// Get the picture of the first of these effects that has one.
	string FirstSprite(const map<const Effect *, int> &effects)
	{
		for(const auto &[effect, count] : effects)
			if(effect->HasSprite())
				return effect->GetSprite()->Name();
		return "";
	}

	// Describe a weapon: how it flies, what it does, and how it looks and sounds.
	string Describe(const Weapon &weapon, const string &name)
	{
		// Some weapons only carry the projectiles that do the damage.
		const Weapon *part = &weapon;
		while(!part->ProjectileSprite().HasSprite() && !part->Submunitions().empty())
			part = part->Submunitions().front().weapon.get();
		const Drawable &shot = part->ProjectileSprite();
		ostringstream out;
		out << "{\"n\":" << Quote(name)
			<< ",\"v\":" << Number(weapon.WeightedVelocity())
			<< ",\"life\":" << Number(weapon.TotalLifetime())
			<< ",\"range\":" << Number(weapon.Range())
			<< ",\"re\":" << Number(weapon.Reload())
			<< ",\"bc\":" << weapon.BurstCount()
			<< ",\"br\":" << Number(weapon.BurstReload())
			<< ",\"sd\":" << Number(weapon.ShieldDamage())
			<< ",\"hd\":" << Number(weapon.HullDamage())
			<< ",\"ion\":" << Number(weapon.IonDamage())
			<< ",\"slow\":" << Number(weapon.SlowingDamage())
			<< ",\"fe\":" << Number(weapon.FiringEnergy())
			<< ",\"am\":" << weapon.AntiMissile()
			<< ",\"ms\":" << weapon.MissileStrength()
			<< ",\"turn\":" << Number(weapon.Turn())
			<< ",\"tt\":" << Number(weapon.TurretTurn())
			<< ",\"inacc\":" << Number(weapon.Inaccuracy())
			<< ",\"blast\":" << Number(weapon.BlastRadius())
			<< ",\"sp\":" << Quote(shot.HasSprite() ? shot.GetSprite()->Name() : "")
			<< ",\"w\":" << Number(shot.Width())
			<< ",\"h\":" << Number(shot.Height())
			<< ",\"hit\":" << Quote(part->HitEffects().empty() ? FirstSprite(weapon.HitEffects())
				: FirstSprite(part->HitEffects()))
			<< ",\"fire\":" << Quote(FirstSprite(weapon.FireEffects()))
			<< ",\"snd\":" << Quote(weapon.WeaponSound() ? weapon.WeaponSound()->Name() : "");
		if(weapon.Ammo())
			out << ",\"ao\":" << Quote(weapon.Ammo()->TrueName()) << ",\"an\":" << max(1, weapon.AmmoUsage());
		out << '}';
		return out.str();
	}

	// Get the place of something in a list, and add it if it is new.
	template<class Item>
	size_t Index(vector<const Item *> &list, const Item *item)
	{
		const auto it = find(list.begin(), list.end(), item);
		if(it != list.end())
			return it - list.begin();
		list.push_back(item);
		return list.size() - 1;
	}

	// Describe one ship. Its place is relative to the one from which it is seen.
	void Describe(ostream &out, const Ship &ship, const Point &offset, bool isDock, int aim, const string &extra,
		vector<const Government *> &sides, vector<const Outfit *> &arms)
	{
		out << "{\"m\":" << Quote(ship.TrueModelName())
			<< ",\"n\":" << Quote(ship.GivenName())
			<< ",\"sp\":" << Quote(ship.GetSprite()->Name())
			<< ",\"w\":" << Number(ship.Width()) << ",\"h\":" << Number(ship.Height())
			<< ",\"x\":" << Number(offset.X()) << ",\"y\":" << Number(offset.Y())
			<< ",\"vx\":" << Number(ship.Velocity().X()) << ",\"vy\":" << Number(ship.Velocity().Y())
			<< ",\"a\":" << Number(ship.Facing().Degrees())
			<< ",\"g\":" << Index(sides, ship.GetGovernment())
			<< ",\"mine\":" << (ship.IsYours() ? 1 : 0)
			<< ",\"dock\":" << (isDock ? 1 : 0)
			<< ",\"off\":" << (ship.IsDisabled() ? 1 : 0)
			<< ",\"aim\":" << aim
			<< ",\"s\":" << Number(ship.ShieldLevel()) << ",\"ms\":" << Number(ship.MaxShields())
			<< ",\"hu\":" << Number(ship.HullLevel()) << ",\"mh\":" << Number(ship.MaxHull())
			<< ",\"reg\":" << Number(ship.Attributes().Get("shield generation"))
			<< ",\"v\":" << Number(ship.MaxVelocity()) << ",\"acc\":" << Number(ship.Acceleration())
			<< ",\"turn\":" << Number(ship.TurnRate());
		// When it gives up, how it behaves then, and where it jumps to.
		const Personality &personality = ship.GetPersonality();
		const bool mayLeave = !ship.IsYours() && !ship.IsSpecial();
		out << ",\"dh\":" << Number(ship.HullLevel() - ship.HullLevelUntilDisabled())
			<< ",\"run\":" << (!mayLeave || personality.IsStaying() ? 0. : personality.IsFleeing() ? 2.
				: personality.IsDaring() ? 0. : personality.IsCoward() ? .5 : .25)
			<< ",\"calm\":" << (personality.IsUninterested() || personality.IsPacifist() ? 1 : 0)
			<< ",\"dsb\":" << (personality.Disables() ? 1 : 0)
			<< ",\"stay\":" << (!mayLeave || personality.IsStaying() || personality.IsLingering() ? 1 : 0)
			<< ",\"way\":" << Number(WayOut(ship))
			<< ",\"pl\":" << (personality.Plunders() && !ship.CanBeCarried() && ship.Crew() ? 1 : 0);
		out << extra;
		const Swizzle *swizzle = ship.GetSwizzle();
		if(swizzle && !swizzle->IsIdentity())
		{
			out << ",\"swz\":[";
			for(int k = 0; k < 16; ++k)
				out << (k ? "," : "") << Number(swizzle->MatrixPtr()[k]);
			out << ']';
		}
		// The engines, and the picture of their flames.
		const auto &flares = ship.Attributes().FlareSprites();
		out << ",\"fl\":" << Quote(flares.empty() || !flares.front().first.HasSprite() ? ""
			: flares.front().first.GetSprite()->Name()) << ",\"eng\":[";
		for(size_t k = 0; k < ship.EnginePoints().size(); ++k)
		{
			const Ship::EnginePoint &point = ship.EnginePoints()[k];
			out << (k ? ",[" : "[") << Number(point.X()) << ',' << Number(point.Y()) << ',' << Number(point.zoom) << ']';
		}
		out << ']';
		// The guns: which one, where it sits, where it points, and whether it is a turret.
		out << ",\"guns\":[";
		bool isFirst = true;
		for(const Hardpoint &hardpoint : ship.Weapons())
		{
			if(!hardpoint.GetOutfit())
				continue;
			const Point &point = hardpoint.GetPoint();
			out << (isFirst ? "[" : ",[") << Index(arms, hardpoint.GetOutfit())
				<< ',' << Number(point.X()) << ',' << Number(point.Y())
				<< ',' << Number(hardpoint.GetAngle().Degrees())
				<< ',' << (hardpoint.IsTurret() ? 1 : 0) << ']';
			isFirst = false;
		}
		out << "]}";
	}

	// Describe all ships that can be seen from the given one, so that the fight around it
	// can go on. Positions are relative to it, and angles are in degrees.
	string Neighbors(const Ship &victim)
	{
		// Farther away, a ship is only a dot.
		static constexpr double RANGE = 4000.;
		static constexpr size_t MOST = 40;
		vector<pair<double, shared_ptr<Ship>>> near;
		for(const weak_ptr<Ship> &pointer : scene)
		{
			const shared_ptr<Ship> ship = pointer.lock();
			if(!ship || (ship.get() == &victim && !isWalking) || ship->IsDestroyed() || ship->GetSystem() != victim.GetSystem()
					|| !ship->HasSprite() || ship->Zoom() < 1. || ship->Cloaking() >= 1.)
				continue;
			const double distance = ship->Position().Distance(victim.Position());
			if(distance < RANGE)
				near.emplace_back(distance, ship);
		}
		sort(near.begin(), near.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
		if(near.size() > MOST)
			near.resize(MOST);
		const size_t here = near.size();
		pending.clear();
		// The game has not taken over the ships that arrived while the player walked around.
		if(!isResuming)
			arrivals.clear();
		isResuming = false;
		for(auto &it : LaterShips(victim))
		{
			pending.push_back(it.second);
			near.push_back(std::move(it));
		}
		known.clear();
		for(const auto &it : near)
			known.push_back(it.second);
		const size_t real = near.size();
		for(const shared_ptr<Ship> &ship : Traffic(victim))
			near.emplace_back(0., ship);

		vector<const Government *> sides{victim.GetGovernment()};
		vector<const Outfit *> arms;
		ostringstream out;
		out << "{\"a\":" << Number(victim.Facing().Degrees()) << ",\"ships\":[";
		for(size_t i = 0; i < near.size(); ++i)
		{
			const Ship &ship = *near[i].second;
			const Point offset = ship.Position() - victim.Position();
			const shared_ptr<Ship> target = ship.GetTargetShip();
			int aim = -1;
			for(size_t j = 0; target && j < here; ++j)
				if(near[j].second == target)
					aim = j;
			ostringstream extra;
			if(i >= real)
				extra << ",\"tr\":1";
			else if(i >= here)
				extra << ",\"late\":" << Number(near[i].first);
			else if(ship.IsHyperspacing())
				extra << ",\"hyp\":" << Number(ship.GetHyperspaceFraction())
					<< ",\"out\":" << (ship.IsEnteringHyperspace() ? 1 : 0);
			out << (i ? "," : "");
			Describe(out, ship, offset, (ship.IsYours() && ship.GetParent() == nullptr && near[i].first < 200.)
				|| &ship == docked, aim, extra.str(), sides, arms);
		}
		out << "],\"arms\":[";
		for(size_t i = 0; i < arms.size(); ++i)
			out << (i ? "," : "") << Describe(*arms[i]->GetWeapon(), arms[i]->TrueName());
		// Which side fights which.
		out << "],\"foes\":[";
		bool isFirst = true;
		for(size_t i = 0; i < sides.size(); ++i)
			for(size_t j = i + 1; j < sides.size(); ++j)
				if(sides[i]->IsEnemy(sides[j]))
				{
					out << (isFirst ? "[" : ",[") << i << ',' << j << ']';
					isFirst = false;
				}
		out << "]}";
		return out.str();
	}

	// While the player flies from the deck: what the deck already knows.
	vector<const Government *> liveSides;
	vector<const Outfit *> liveArms;
	vector<const Weapon *> liveShots;
	set<int> liveShips;
	const System *liveSystem = nullptr;
	string liveMessage;

	// Planets, moons, stations and stars, for the map and for the windows.
	void DescribeSystem(ostream &out, const PlayerInfo &player, const Ship &flagship)
	{
		const System &system = *flagship.GetSystem();
		out << "{\"n\":" << Quote(system.DisplayName()) << ",\"t\":" << Quote(system.TrueName())
			<< ",\"place\":" << Surroundings(flagship) << ",\"o\":[";
		bool isFirst = true;
		for(const StellarObject &object : system.Objects())
		{
			if(!object.HasSprite())
				continue;
			const bool isPlanet = object.HasValidPlanet() && object.GetPlanet()->IsAccessible(&flagship);
			out << (isFirst ? "[" : ",[") << Quote(object.GetSprite()->Name())
				<< ',' << Number(round(object.Position().X())) << ',' << Number(round(object.Position().Y()))
				<< ',' << Number(round(object.Radius()))
				<< ',' << Quote(isPlanet ? object.DisplayName() : "")
				<< ',' << (!isPlanet ? 0 : object.GetPlanet()->IsWormhole() ? 3 : object.GetPlanet()->CanLand(flagship) ? 1 : 2)
				<< ',' << (object.IsStar() ? 1 : 0) << ']';
			isFirst = false;
		}
		// The systems that can be reached in one jump, to show where they are.
		out << "],\"links\":[";
		isFirst = true;
		for(const System *link : system.Links())
			if(player.HasSeen(*link))
			{
				out << (isFirst ? "[" : ",[") << Quote(player.KnowsName(*link) ? link->DisplayName() : "?") << ','
					<< Number(round(Angle(link->Position() - system.Position()).AbsDegrees())) << ']';
				isFirst = false;
			}
		out << "]}";
	}
}



BoardingBattle::Result::Result(const string &text)
{
	// Everything after this line is the result of a second fight, on the other ship.
	static const string SECOND = "\nsecond\n";
	const size_t split = text.find(SECOND);
	if(split != string::npos)
		second = text.substr(split + SECOND.size());
	istringstream in(text.substr(0, split == string::npos ? split : split + 1));
	const DataFile file(in);
	for(const DataNode &node : file)
	{
		const string &key = node.Token(0);
		const bool hasValue = node.Size() >= 2;
		if(key == "won")
			won = true;
		else if(key == "beaten")
			beaten = true;
		else if(key == "repaired")
			repaired = true;
		else if(key == "sabotage")
			sabotage = true;
		else if(key == "damage")
			damaged = true;
		else if(key == "map")
			showMap = true;
		else if(!hasValue)
			continue;
		else if(key == "result")
			outcome = node.Token(1);
		else if(key == "why")
			why = node.Token(1);
		else if(key == "lost")
			lost = node.Value(1);
		else if(key == "fallen")
			fallen = node.Value(1);
		else if(key == "time")
			seconds = node.Value(1);
		else if(key == "join")
			joined = max<int>(0, node.Value(1));
		else if(key == "refused")
			refused = max<int>(0, node.Value(1));
		else if(key == "gave")
			gave = max<int>(0, node.Value(1));
		else if(key == "stolen")
			stolen = clamp<int>(node.Value(1), 0, 100);
		else if(key == "shot")
			shot = max<int>(0, node.Value(1));
		else if(key == "vets")
		{
			hasVeterans = true;
			veterans = node.Token(1);
		}
		else if(key == "lostship")
		{
			lostShip = true;
			aboard = max<int>(1, node.Value(1));
		}
		else if(key == "victim")
			victimHull = node.Value(1);
		else if(key == "ship" && node.Size() >= 10)
		{
			Neighbor &it = neighbors.emplace_back();
			it.index = node.Value(1);
			it.state = static_cast<Neighbor::State>(clamp<int>(node.Value(2), 0, 2));
			it.shields = node.Value(3);
			it.hull = node.Value(4);
			it.position = Point(node.Value(5), node.Value(6));
			it.velocity = Point(node.Value(7), node.Value(8));
			it.angle = node.Value(9);
		}
		else if(key == "weapon" && node.Size() >= 3)
			weaponsLost.emplace_back(node.Token(1), max<int>(0, node.Value(2)));
		else if(key == "by")
			boarder = node.Value(1);
		else if(key == "at")
			standing = node.Token(1);
		else if(key == "hail")
			hail = node.Value(1);
		else if(key == "enlist")
			enlisted = max<int>(0, node.Value(1));
		else if(key == "jettison" && node.Size() >= 3)
			jettisoned.emplace_back(node.Value(1), node.Value(2));
		else if(key == "ammo" && node.Size() >= 3)
			ammoUsed.emplace_back(node.Token(1), max<int>(0, node.Value(2)));
		else if(key == "haul" && node.Size() >= 3)
			haul.emplace_back(node.Value(1), node.Value(2));
		else if(key == "take" && node.Size() >= 3)
			taken.emplace_back(node.Value(1), node.Value(2));
	}
}



bool BoardingBattle::IsAvailable(const Ship &victim)
{
	// There must be somebody to fight.
	return victim.Crew() && !victim.IsYours() && !GameData::GetGamerules().QuickBoarding() && HasRooms(victim);
}



bool BoardingBattle::HasRooms(const Ship &ship)
{
#ifdef ES_BATTLES
	return ES_BATTLES.HasShip(ship.TrueModelName())
		|| (ShipDecks::Has(ship.TrueModelName()) && HasPage());
#else
	return false;
#endif
}



bool BoardingBattle::HasPage()
{
#ifdef ES_BATTLES
	// This ship is always there, so it only fails if there is no page.
	return ES_BATTLES.HasShip("Shuttle");
#else
	return false;
#endif
}



bool BoardingBattle::IsDefended(const Ship &you, const Ship &attacker)
{
#ifdef ES_BATTLES
	const Gamerules &rules = GameData::GetGamerules();
	// The player can fight alone, and so can a pirate.
	return rules.BoardingDefense() && !rules.QuickBoarding() && you.Crew() && attacker.Crew();
#else
	return false;
#endif
}



void BoardingBattle::SetScene(const list<shared_ptr<Ship>> &ships)
{
	scene.assign(ships.begin(), ships.end());
}



void BoardingBattle::Settle(const Result &result, Ship &victim)
{
	const size_t here = known.size() - min(known.size(), pending.size());
	for(const Result::Neighbor &it : result.neighbors)
	{
		if(it.index < 0 || static_cast<size_t>(it.index) >= known.size())
			continue;
		const shared_ptr<Ship> ship = known[it.index].lock();
		if(ship && isWalking && ship.get() == &victim)
		{
			victim.SetCondition(it.shields, it.hull);
			continue;
		}
		if(!ship || ship.get() == &victim || ship->IsDestroyed()
				|| ship.get() == docked)
			continue;
		const bool isNew = static_cast<size_t>(it.index) >= here;
		if(it.state == Result::Neighbor::State::GONE)
		{
			// The ships of the player and of missions never leave on their own.
			if(!isNew && !ship->IsYours() && !ship->IsSpecial())
				ship->Leave();
			continue;
		}
		if(isNew)
		{
			ship->SetSystem(victim.GetSystem());
			ship->SetPlanet(nullptr);
			ship->SetTargetSystem(nullptr);
			arrivals.push_back(ship);
		}
		// The ship that is docked to the other one stays where it is.
		if(isNew || !ship->IsYours() || ship->GetParent())
			ship->Place(victim.Position() + it.position, it.velocity, Angle(it.angle), false);
		if(it.state == Result::Neighbor::State::DESTROYED)
		{
			if(!ship->IsYours() || ship->GetParent())
				ship->Destroy();
		}
		else
			ship->SetCondition(it.shields, it.hull);
	}
	if(result.victimHull >= 0. && !victim.IsDestroyed())
		victim.SetCondition(victim.ShieldLevel(), min(victim.HullLevel(), result.victimHull));
	known.clear();
	pending.clear();
	// After defending his ship, the player may go over to the other one right away.
	if(!docked && !isWalking)
		scene.clear();
	isWalking = false;
}



shared_ptr<Ship> BoardingBattle::Known(int index)
{
	return index >= 0 && static_cast<size_t>(index) < known.size() ? known[index].lock() : nullptr;
}



void BoardingBattle::KeepScene()
{
	for(const shared_ptr<Ship> &ship : arrivals)
		if(none_of(scene.begin(), scene.end(), [&ship](const weak_ptr<Ship> &it) { return it.lock() == ship; }))
			scene.emplace_back(ship);
	isResuming = true;
}



void BoardingBattle::Jettison(const Result &result, Ship &ship)
{
	for(const auto &[index, count] : result.jettisoned)
	{
		if(index < 0 || static_cast<size_t>(index) >= carried.size() || count <= 0)
			continue;
		const auto &[commodity, outfit] = carried[index];
		if(outfit)
			ship.Jettison(outfit, min(count, ship.Cargo().Get(outfit)));
		else
			ship.Jettison(commodity, min(count, ship.Cargo().Get(commodity)));
	}
}



void BoardingBattle::Haul(const Result &result, Ship &from, Ship &to)
{
	for(const auto &[index, count] : result.haul)
	{
		if(index < 0 || static_cast<size_t>(index) >= carried.size() || count <= 0)
			continue;
		const auto &[commodity, outfit] = carried[index];
		if(outfit)
			from.Cargo().Transfer(outfit, count, to.Cargo());
		else
			from.Cargo().Transfer(commodity, count, to.Cargo());
	}
	carried.clear();
}



list<shared_ptr<Ship>> BoardingBattle::TakeArrivals()
{
	return std::move(arrivals);
}



void BoardingBattle::Start(const Ship &you, const Ship &victim, const Setup &setup)
{
	fight.clear();
	const string request = Request(you, victim, setup);
#ifdef ES_BATTLES
	opened = chrono::steady_clock::now();
	ES_BATTLES.Start(request);
#endif
}



void BoardingBattle::Open(const string &request)
{
	fight.clear();
	isWalking = false;
#ifdef ES_BATTLES
	opened = chrono::steady_clock::now();
	ES_BATTLES.Start(request);
#endif
}



void BoardingBattle::Enter(const string &request)
{
	fight.clear();
	isWalking = false;
	Send(request);
}



string BoardingBattle::Request(const Ship &you, const Ship &victim, const Setup &setup)
{
	const Gamerules &rules = GameData::GetGamerules();
	// The ship in which the fight takes place, and the one that is docked to it.
	const Ship &deck = setup.isDefense ? you : victim;
	isWalking = setup.isWalk;
	docked = setup.isDefense ? &victim : nullptr;
	string yourWeapon;
	string theirWeapon;
	const int yourWeapons = CountWeapons(you, yourWeapon);
	const int theirWeapons = CountWeapons(victim, theirWeapon);
	// Everybody can come along who gets a weapon. The player is warned about those who fly the ship.
	const int men = max(0, min(you.Crew() - 1, yourWeapons));
	// Heavier reactors take longer until they blow up.
	double reactor = 0.;
	for(const auto &[outfit, count] : deck.Outfits())
		if(count > 0 && outfit->Get("energy generation") > 0.)
			reactor += outfit->Mass() * count;

	static const string LEVEL[] = {"easy", "normal", "hard"};
	ostringstream out;
	const string arrangement = ShipDecks::Arrangement(you.UUID().ToString());
	out << "{\"me\":" << Quote(you.TrueModelName())
		<< (arrangement.empty() ? "" : ",\"arr\":" + Quote(arrangement))
		<< (setup.isArranging ? ",\"arrange\":1" : "")
		<< (setup.hasRift ? ",\"rft\":1" : "")
		<< (setup.station.empty() ? "" : ",\"stn\":" + Quote(setup.station))
		<< (setup.isAtStation ? ",\"ins\":1" : "")
		<< (ShipDecks::HasAny() ? ",\"decks\":1" : "")
		<< ",\"need\":" << max(1, you.RequiredCrew())
		<< ",\"crew\":" << you.Crew()
		<< (setup.people.empty() ? "" : ",\"people\":{" + setup.people + "}")
		<< ",\"bunks\":" << max<int>(1, you.Attributes().Get("bunks") - setup.guests)
		<< ",\"men\":" << men
		<< ",\"hand\":" << ListOutfits(you, IsWeapon)
		<< ",\"cargo\":" << you.Cargo().Free()
		<< ",\"target\":" << Quote(deck.TrueModelName())
		<< ",\"name\":" << Quote(victim.GivenName())
		<< ",\"tcrew\":" << victim.Crew()
		<< ",\"tneed\":" << victim.RequiredCrew()
		<< ",\"tbunks\":" << static_cast<int>(victim.Attributes().Get("bunks"))
		<< ",\"tguns\":" << theirWeapons
		<< ",\"tgun\":" << Quote(theirWeapon)
		<< ",\"tst\":" << ListOutfits(deck, IsStation)
		<< ",\"worth\":" << victim.Cost()
		<< ",\"reactor\":" << Number(reactor)
		<< ",\"sd\":" << (IsFanatic(victim.GetGovernment()) ? 1 : 0)
		<< ",\"cap\":" << (setup.noCapture.empty() ? 1 : 0)
		<< ",\"capwhy\":" << Quote(setup.noCapture)
		<< ",\"alert\":" << (setup.isAlert ? 1 : 0)
		<< ",\"level\":" << Quote(LEVEL[clamp(static_cast<int>(rules.GetBoardingDifficulty()), 0, 2)])
		<< ",\"lock\":" << Number(rules.BoardingLockedDoor())
		<< ",\"subs\":" << (rules.BoardingSubtitles() ? 1 : 0)
		<< ",\"vets\":" << Quote(setup.veterans)
		<< ",\"place\":" << Surroundings(deck)
		<< ",\"speed\":" << Number(rules.BoardingBattleSpeed())
		// The other ship must be able to take the player home.
		<< ",\"lose\":" << (rules.BoardingLoseShip() && setup.noCapture.empty() && !setup.isDefense ? 1 : 0)
		<< ",\"vh\":" << Number(deck.HullLevel()) << ",\"vmh\":" << Number(deck.MaxHull())
		<< ",\"graze\":" << Number(rules.ProtectDisabledShips() ? rules.ProtectDisabledHitChance(false) : 1.)
		<< ",\"near\":" << Neighbors(deck);
	// The player's own ship: how damaged it is, and what is in its hold.
	out << ",\"oname\":" << Quote(you.GivenName())
		<< ",\"oh\":" << Number(you.HullLevel()) << ",\"omh\":" << Number(you.MaxHull())
		<< ",\"odh\":" << Number(max(0., you.HullLevel() - you.HullLevelUntilDisabled()))
		<< ",\"off\":" << (you.IsDisabled() ? 1 : 0)
		<< ",\"mcar\":" << you.Cargo().MissionCargoSize()
		<< ",\"tfree\":" << victim.Cargo().Free() << ",\"mine\":[";
	carried.clear();
	const auto carry = [&out](const string &name, const Outfit *outfit, int count, double mass, int64_t value) -> void {
		out << (carried.empty() ? "[" : ",[") << Quote(name) << ',' << count << ',' << Number(mass) << ',' << value << ']';
		carried.emplace_back(name, outfit);
	};
	for(const auto &[commodity, count] : you.Cargo().Commodities())
		if(count > 0)
			carry(commodity, nullptr, count, 1., you.GetSystem() ? you.GetSystem()->Trade(commodity) : 0);
	for(const auto &[outfit, count] : you.Cargo().Outfits())
		if(count > 0)
			carry(outfit->DisplayName(), outfit, count, outfit->Mass(), outfit->Cost());
	out << ']';
	out << ",\"day\":" << setup.day << ",\"guests\":" << setup.guests;
	if(setup.canStay)
		out << ",\"soft\":1";
	if(setup.isWalk)
	{
		out << ",\"walk\":1,\"dh\":" << (rules.DeckHeight() ? 1 : 0) << ",\"dfx\":" << (rules.DeckEffects() ? 1 : 0)
			<< ",\"emg\":" << rules.DeckEmergencies() << ",\"fire\":" << (setup.isBurning ? 1 : 0)
			<< ",\"fresh\":" << (setup.hasTakenOff ? 1 : 0)
			<< ",\"hold\":" << you.Cargo().Used()
			<< ",\"pay\":" << setup.salaries << ",\"owed\":" << setup.owed
			<< ",\"pax\":" << you.Cargo().Passengers()
			<< ",\"jumps\":" << max(0, you.JumpsRemaining(false))
			<< ",\"sys\":" << Quote(you.GetSystem() ? you.GetSystem()->DisplayName() : "")
			<< ",\"en\":" << Number(you.EnergyLevel()) << ",\"enm\":" << Number(you.MaxEnergy())
			<< ",\"eng\":" << Number(you.Attributes().Get("energy generation") + you.Attributes().Get("solar collection"));
		// The ammunition for the guns that the player can use himself.
		map<string, int> ammo;
		for(const Hardpoint &hardpoint : you.Weapons())
			if(hardpoint.GetOutfit() && hardpoint.GetOutfit()->GetWeapon()->Ammo())
			{
				const Outfit *outfit = hardpoint.GetOutfit()->GetWeapon()->Ammo();
				ammo[outfit->TrueName()] = you.OutfitCount(outfit);
			}
		out << ",\"ammo\":{";
		bool isFirst = true;
		for(const auto &[name, count] : ammo)
		{
			out << (isFirst ? "" : ",") << Quote(name) << ':' << count;
			isFirst = false;
		}
		out << '}';
		if(!setup.standing.empty())
			out << ",\"at\":" << Quote(setup.standing);
	}
	if(setup.isDefense)
	{
		// Most of them stay behind to fly their own ship. Only those who get a weapon come
		// along, but if the ship has none at all, they fight with their bare hands.
		int party = clamp(static_cast<int>(lround(victim.Crew() * .4)), 1, max(1, min(48, victim.Crew() - 1)));
		if(theirWeapons > 0)
			party = min(party, theirWeapons);
		double theirReactor = 0.;
		for(const auto &[outfit, count] : victim.Outfits())
			if(count > 0 && outfit->Get("energy generation") > 0.)
				theirReactor += outfit->Mass() * count;
		out << ",\"def\":1,\"foe\":" << Quote(victim.TrueModelName()) << ",\"party\":" << party
			<< ",\"hold\":" << (you.Cargo().CommoditiesSize() + (you.Cargo().HasOutfits() ? 1 : 0))
			<< ",\"nogo\":" << Quote(setup.noReturn)
			<< ",\"ftst\":" << ListOutfits(victim, IsStation)
			<< ",\"freactor\":" << Number(theirReactor);
		if(!setup.standing.empty())
			out << ",\"at\":" << Quote(setup.standing);
	}
	out << ",\"parts\":[";
	bool isFirst = true;
	for(const Item &item : setup.items)
	{
		if(!isFirst)
			out << ',';
		isFirst = false;
		out << '[' << Quote(item.name) << ',' << item.count << ',' << Number(item.mass) << ',' << item.value
			<< ',' << Quote(item.category) << ',' << (item.isEssential ? 1 : 0) << ',' << (item.inCargo ? 1 : 0) << ']';
	}
	out << "]}";
	return out.str();
}



BoardingBattle::Split BoardingBattle::ShareCrew(const Ship &you, const Ship &victim, int yourCrew, int joined, int guests)
{
	const int yourNeed = max(1, you.RequiredCrew());
	const int theirNeed = victim.RequiredCrew();
	const int yourBunks = you.Attributes().Get("bunks") - guests;
	const int theirBunks = victim.Attributes().Get("bunks");

	const int everybody = yourCrew + joined;

	Split split;
	// The same steps as in the battle, where the player sees the result in advance.
	split.yours = min(yourCrew, yourNeed);
	int extra = yourCrew - split.yours;
	int moved = min(joined, yourNeed - split.yours);
	split.yours += moved;
	joined -= moved;

	split.captured = min(joined, theirNeed);
	joined -= split.captured;
	moved = min(extra, theirNeed - split.captured);
	split.captured += moved;
	extra -= moved;
	split.isEnough = split.yours >= yourNeed && split.captured >= theirNeed;
	if(!split.isEnough)
	{
		// The player can take it anyway if somebody is there to steer it. It is only hard to fly.
		split.captured = everybody < 2 ? 0 : clamp(everybody - yourNeed, 1, max(1, theirBunks));
		split.yours = min(everybody - split.captured, max(yourBunks, yourNeed));
		split.left = everybody - split.captured - split.yours;
		split.isEnough = everybody > 1;
		return split;
	}

	moved = min(joined, max(0, theirBunks - split.captured));
	split.captured += moved;
	joined -= moved;
	split.yours += extra;
	moved = min(joined, max(0, yourBunks - split.yours));
	split.yours += moved;
	split.left = joined - moved;
	return split;
}



BoardingBattle::Split BoardingBattle::ShareCrewSwitch(const Ship &you, const Ship &victim, int people)
{
	const int need = max(1, victim.RequiredCrew());
	const int bunks = max<int>(need, victim.Attributes().Get("bunks"));
	const int oldNeed = max(1, you.RequiredCrew());
	Split split;
	split.captured = min(people, need);
	int rest = people - split.captured;
	split.isEnough = split.captured >= need;
	// If there are not enough people to fly the old ship too, it waits without a crew.
	if(rest >= oldNeed)
	{
		split.yours = oldNeed;
		rest -= oldNeed;
	}
	int moved = min(rest, bunks - split.captured);
	split.captured += moved;
	rest -= moved;
	moved = min(rest, max(0, static_cast<int>(you.Attributes().Get("bunks")) - split.yours));
	split.yours += moved;
	split.left = rest - moved;
	return split;
}



void BoardingBattle::Send(const string &text)
{
#ifdef ES_BATTLES
	ES_BATTLES.Send(text);
#endif
}



string BoardingBattle::Receive()
{
#ifdef ES_BATTLES
	return ES_BATTLES.Receive();
#else
	return {};
#endif
}



string BoardingBattle::TakeFight()
{
	istringstream in(Receive());
	for(string line; getline(in, line); )
	{
		if(line == "fight")
			fight = "\n";
		else if(!fight.empty() && line == "end")
			return exchange(fight, "").substr(1);
		else if(!fight.empty())
			fight += line + '\n';
	}
	return {};
}



void BoardingBattle::StartLive()
{
	liveSides.clear();
	liveArms.clear();
	liveShots.clear();
	liveShips.clear();
	liveSystem = nullptr;
	liveMessage.clear();
}



string BoardingBattle::Nearby(const Ship &ship)
{
	isWalking = true;
	return "{\"near\":" + Neighbors(ship) + ",\"place\":" + Surroundings(ship) + '}';
}



string BoardingBattle::Snapshot(PlayerInfo &player, const list<shared_ptr<Ship>> &ships,
	const vector<Projectile> &projectiles, int step, const list<shared_ptr<Flotsam>> &flotsam)
{
	const shared_ptr<Ship> you = player.FlagshipPtr();
	if(!you || !you->GetSystem())
		return {};
	if(liveSystem != you->GetSystem())
	{
		// Everything around is new after a jump.
		liveSystem = you->GetSystem();
		liveShips.clear();
	}
	const size_t knownSides = liveSides.size();
	const size_t knownArms = liveArms.size();
	const size_t knownShots = liveShots.size();
	const bool isNew = liveShips.empty();
	const auto number = [](double value) -> string { return Number(round(value * 100.) / 100.); };

	ostringstream out;
	out << "{\"t\":" << step;
	if(isNew)
	{
		out << ",\"sys\":";
		DescribeSystem(out, player, *you);
	}
	const Command &commands = you->Commands();
	const int autopilot = commands.Has(Command::LAND) ? 2 : commands.Has(Command::BOARD) ? 3
		: commands.Has(Command::JUMP) ? 1 : 0;
	const shared_ptr<Ship> target = you->GetTargetShip();
	const System *next = player.HasTravelPlan() ? player.TravelPlan().back() : you->GetTargetSystem();
	const StellarObject *stellar = you->GetTargetStellar();
	out << ",\"me\":[" << number(you->EnergyLevel()) << ',' << number(you->MaxEnergy())
		<< ',' << number(you->FuelLevel()) << ',' << number(you->MaxFuel())
		<< ',' << number(you->HeatFraction()) << ',' << max(0, you->JumpsRemaining(false))
		<< ',' << autopilot << ',' << number(you->GetHyperspaceFraction()) << ','
		<< (you->IsHyperspacing() ? you->IsEnteringHyperspace() ? 1 : 2 : 0) << ',' << number(you->Zoom()) << ','
		<< (you->IsOverheated() ? 1 : 0) << ',' << (target ? Helm::Id(target) : -1)
		<< ',' << (target && AI::CanBoard(*you, *target) ? 1 : 0) << ',' << you->JumpNavigation().HasAnyDrive()
		<< ',' << number(you->MaxVelocity()) << ',' << (you->Attributes().Get("afterburner thrust") > 0. ? 1 : 0)
		<< ',' << (you->CloakingSpeed() > 0. ? 1 : 0) << ',' << (player.IsCloaking() ? 1 : 0)
		<< ',' << number(you->Cloaking()) << ',' << Number(round(you->Acceleration() * 1000.) / 1000.) << ']'
		<< ",\"next\":[" << Quote(!next ? "" : player.KnowsName(*next) ? next->DisplayName() : "unexplored system")
		<< ',' << (next ? Number(round(Angle(next->Position() - you->GetSystem()->Position()).AbsDegrees())) : "0")
		<< ',' << player.TravelPlan().size() << "],\"land\":"
		<< Quote(stellar && stellar->HasValidPlanet() ? stellar->DisplayName() : "");
	if(const optional<double> gun = Helm::GunPoints(*you))
		out << ",\"gun\":" << Number(round(*gun * 10.) / 10.);

	// The ships: those that are new are also described.
	string fresh;
	out << ",\"s\":[";
	bool isFirst = true;
	set<int> here;
	for(const shared_ptr<Ship> &ship : ships)
	{
		if(ship->GetSystem() != you->GetSystem() || !ship->HasSprite() || ship->IsParked()
				|| (ship != you && (ship->Cloaking() >= 1. || (ship->Zoom() <= 0. && ship->GetPlanet()))))
			continue;
		const int id = Helm::Id(ship);
		here.insert(id);
		if(!liveShips.contains(id))
		{
			ostringstream one;
			Describe(one, *ship, ship->Position(), ship == you, -1, ",\"id\":" + to_string(id), liveSides, liveArms);
			fresh += (fresh.empty() ? "" : ",") + one.str();
		}
		const shared_ptr<Ship> aim = ship->GetTargetShip();
		const int flags = (ship->IsDisabled() ? 1 : 0) | (ship->IsDestroyed() ? 2 : 0)
			| (ship->IsThrusting() ? 4 : 0) | (ship->IsHyperspacing() ? ship->IsEnteringHyperspace() ? 8 : 16 : 0)
			| (ship->GetGovernment()->IsEnemy() ? 32 : 0) | (aim == you ? 64 : 0) | (ship->IsReversing() ? 128 : 0)
			| (ship->IsCloaked() ? 256 : 0);
		out << (isFirst ? "[" : ",[") << id << ',' << number(ship->Position().X()) << ',' << number(ship->Position().Y())
			<< ',' << number(ship->Altitude()) << ',' << number(ship->Facing().Degrees())
			<< ',' << number(ship->Velocity().X()) << ',' << number(ship->Velocity().Y())
			<< ',' << number(ship->Climb()) << ',' << number(ship->ShieldLevel()) << ',' << number(ship->HullLevel())
			<< ',' << flags << ',' << number(ship->Zoom());
		if(ship->IsHyperspacing())
			out << ',' << number(ship->GetHyperspaceFraction());
		out << ']';
		isFirst = false;
	}
	liveShips = std::move(here);
	out << "],\"p\":[";
	isFirst = true;
	for(const Projectile &shot : projectiles)
	{
		const shared_ptr<const Ship> parent = shot.ParentShip().lock();
		if(!shot.HasSprite() || !parent)
			continue;
		const auto it = find_if(ships.begin(), ships.end(), [&parent](const shared_ptr<Ship> &ship) { return ship == parent; });
		out << (isFirst ? "[" : ",[") << shot.Id() << ',' << Index(liveShots, &shot.GetWeapon())
			<< ',' << (it == ships.end() ? -1 : Helm::Id(*it))
			<< ',' << number(shot.Position().X()) << ',' << number(shot.Position().Y()) << ',' << number(shot.Altitude())
			<< ',' << number(shot.Velocity().X()) << ',' << number(shot.Velocity().Y()) << ',' << number(shot.Climb())
			<< ',' << number(shot.Clip());
		// This one is meant for the player, but its target got lost in the noise.
		if(shot.GetWeapon().Homing() && !shot.HasLock() && shot.Target() == you.get())
			out << ",1";
		out << ']';
		isFirst = false;
	}
	out << ']';
	// What is wrong with the ships, if anything.
	out << ",\"x\":[";
	isFirst = true;
	for(const shared_ptr<Ship> &ship : ships)
	{
		if(ship->GetSystem() != you->GetSystem() || !liveShips.contains(Helm::Id(ship)))
			continue;
		const array<int, 9> ailments = ship->Ailments();
		const int cloak = round(100. * ship->Cloaking());
		bool isWell = !cloak && ailments[4] < 60;
		for(size_t i = 0; i < ailments.size(); ++i)
			isWell &= (i == 4 || !ailments[i]);
		if(isWell)
			continue;
		out << (isFirst ? "[" : ",[") << Helm::Id(ship);
		for(int value : ailments)
			out << ',' << value;
		out << ',' << cloak << ']';
		isFirst = false;
	}
	out << ']';
	const string notes = Helm::TakeNotes();
	if(!notes.empty())
		out << ",\"e\":[" << notes << ']';
	// The cargo that floats around.
	isFirst = true;
	int crates = 0;
	for(const shared_ptr<Flotsam> &it : flotsam)
	{
		if(it->Position().Distance(you->Position()) > 2000. || ++crates > 60)
			continue;
		out << (isFirst ? ",\"f\":[[" : ",[") << number(it->Position().X()) << ',' << number(it->Position().Y()) << ']';
		isFirst = false;
	}
	if(!isFirst)
		out << ']';
	if(!fresh.empty())
		out << ",\"new\":[" << fresh << ']';
	if(liveArms.size() > knownArms || isNew)
	{
		out << ",\"arms\":[";
		for(size_t i = 0; i < liveArms.size(); ++i)
			out << (i ? "," : "") << Describe(*liveArms[i]->GetWeapon(), liveArms[i]->TrueName());
		out << ']';
	}
	if(liveShots.size() > knownShots || isNew)
	{
		out << ",\"shots\":[";
		for(size_t i = 0; i < liveShots.size(); ++i)
			out << (i ? "," : "") << Describe(*liveShots[i], "");
		out << ']';
	}
	if(liveSides.size() > knownSides || isNew || !(step % 60))
	{
		out << ",\"foes\":[";
		isFirst = true;
		for(size_t i = 0; i < liveSides.size(); ++i)
			for(size_t j = i + 1; j < liveSides.size(); ++j)
				if(liveSides[i]->IsEnemy(liveSides[j]))
				{
					out << (isFirst ? "[" : ",[") << i << ',' << j << ']';
					isFirst = false;
				}
		out << ']';
	}
	// What the player may load into his launchers, and how much is left.
	if(isNew || !(step % 15))
	{
		map<const Outfit *, int> launchers;
		for(const Hardpoint &hardpoint : you->Weapons())
			if(hardpoint.GetOutfit() && hardpoint.GetOutfit()->GetWeapon()->Icon())
				++launchers[hardpoint.GetOutfit()];
		out << ",\"ammo\":[";
		isFirst = true;
		for(const auto &[outfit, count] : launchers)
		{
			const Outfit *ammo = outfit->GetWeapon()->Ammo();
			out << (isFirst ? "[" : ",[") << Quote(outfit->TrueName()) << ',' << Quote(outfit->DisplayName())
				<< ',' << (ammo ? you->OutfitCount(ammo) : -1)
				<< ',' << (player.SelectedSecondaryWeapons().contains(outfit) ? 1 : 0) << ']';
			isFirst = false;
		}
		out << ']';
	}
	// What the game says.
	const auto &log = Messages::GetLog();
	if(!log.empty() && log.front().first != liveMessage)
	{
		if(!liveMessage.empty() || !isNew)
			out << ",\"say\":" << Quote(log.front().first);
		liveMessage = log.front().first;
	}
	out << '}';
	return out.str();
}



string BoardingBattle::StarMap(const PlayerInfo &player)
{
	ostringstream out;
	out << "{\"map\":[";
	const Ship *flagship = player.Flagship();
	vector<const System *> systems;
	for(const auto &[name, system] : GameData::Systems())
		if(system.IsValid() && !system.Inaccessible() && player.HasSeen(system))
			systems.push_back(&system);
	for(size_t i = 0; i < systems.size(); ++i)
	{
		const System &system = *systems[i];
		const Government *government = system.GetGovernment();
		const bool isKnown = player.KnowsName(system);
		const Color &color = government ? government->GetColor() : *GameData::Colors().Get("medium");
		bool isPort = false;
		if(player.HasVisited(system))
			for(const StellarObject &object : system.Objects())
				isPort |= object.HasValidPlanet() && object.GetPlanet()->IsInhabited();
		out << (i ? ",[" : "[") << Quote(system.TrueName()) << ',' << Quote(isKnown ? system.DisplayName() : "")
			<< ',' << Number(round(system.Position().X())) << ',' << Number(round(system.Position().Y()))
			<< ",\"" << HexColor(color) << "\"," << (player.HasVisited(system) ? 1 : 0) << ',' << (isPort ? 1 : 0)
			<< ',' << Quote(isKnown && government ? government->DisplayName() : "") << ",[";
		bool isFirst = true;
		if(player.HasVisited(system))
			for(const System *link : system.Links())
			{
				const auto it = find(systems.begin(), systems.end(), link);
				if(it == systems.end())
					continue;
				out << (isFirst ? "" : ",") << it - systems.begin();
				isFirst = false;
			}
		out << "]]";
	}
	const auto place = [&systems](const System *system) -> int {
		const auto it = find(systems.begin(), systems.end(), system);
		return it == systems.end() ? -1 : it - systems.begin();
	};
	out << "],\"here\":" << place(player.GetSystem()) << ",\"plan\":[";
	const vector<const System *> &plan = player.TravelPlan();
	for(size_t i = plan.size(); i-- > 0; )
		out << (i + 1 < plan.size() ? "," : "") << place(plan[i]);
	out << "],\"jumps\":" << (flagship ? max(0, flagship->JumpsRemaining(false)) : 0) << ",\"goals\":[";
	// Where the missions of the player lead.
	bool isFirst = true;
	for(const Mission &mission : player.Missions())
		if(mission.IsVisible() && mission.Destination() && mission.Destination()->GetSystem())
		{
			const int goal = place(mission.Destination()->GetSystem());
			if(goal >= 0)
				out << (isFirst ? "" : ",") << goal;
			isFirst &= goal < 0;
		}
	out << "]}";
	return out.str();
}



string BoardingBattle::NextSystems(const PlayerInfo &player)
{
	// Everywhere that one jump can take him. Each one: the name, how to show it, how dangerous it is from 0 to 4,
	// whether there is somewhere to land, and whether the fuel is enough.
	ostringstream out;
	out << "{\"hops\":[";
	const Ship *flagship = player.Flagship();
	const System *here = flagship ? flagship->GetSystem() : nullptr;
	if(here)
	{
		const ShipJumpNavigation &drive = flagship->JumpNavigation();
		set<const System *> near;
		if(drive.HasHyperdrive() || drive.HasJumpDrive())
			near.insert(here->Links().begin(), here->Links().end());
		if(drive.HasJumpDrive())
		{
			const set<const System *> &more = here->JumpNeighbors(drive.JumpRange());
			near.insert(more.begin(), more.end());
		}
		vector<const System *> systems;
		for(const System *system : near)
			if(system->IsValid() && !system->Inaccessible() && player.HasSeen(*system))
				systems.push_back(system);
		sort(systems.begin(), systems.end(), [&here](const System *a, const System *b) -> bool {
			return a->Position().Distance(here->Position()) < b->Position().Distance(here->Position());
		});
		if(systems.size() > 12)
			systems.resize(12);
		// The same scale as the danger map.
		double safest = numeric_limits<double>::max();
		double worst = 0.;
		for(const auto &[name, system] : GameData::Systems())
			if(system.IsValid() && !system.Inaccessible() && player.HasVisited(system) && system.Danger() > 0.)
			{
				safest = min(safest, system.Danger());
				worst = max(worst, system.Danger());
			}
		bool isFirst = true;
		for(const System *system : systems)
		{
			const bool isKnown = player.KnowsName(*system);
			const double danger = player.HasVisited(*system) ? system->Danger() : 0.;
			const int level = !player.HasVisited(*system) ? -1 : danger <= 0. ? 0 : safest >= worst ? 1
				: 1 + static_cast<int>(round(3. * log(danger / safest) / log(worst / safest)));
			bool isPort = false;
			if(player.HasVisited(*system))
				for(const StellarObject &object : system->Objects())
					isPort |= object.HasValidPlanet() && object.GetPlanet()->IsInhabited();
			const double cost = drive.GetCheapestJump(here, system).fuelCost;
			out << (isFirst ? "[" : ",[") << Quote(system->TrueName()) << ',' << Quote(isKnown ? system->DisplayName() : "")
				<< ',' << level << ',' << (isPort ? 1 : 0) << ',' << (cost > 0. && flagship->FuelLevel() >= cost ? 1 : 0) << ']';
			isFirst = false;
		}
	}
	out << "]}";
	return out.str();
}



string BoardingBattle::Poll()
{
#ifdef ES_BATTLES
	string result = ES_BATTLES.Poll();
	if(!result.empty())
		opened.reset();
	return result;
#else
	return {};
#endif
}



bool BoardingBattle::IsCovering()
{
	return opened && chrono::steady_clock::now() - *opened > chrono::seconds(8);
}



void BoardingBattle::Cancel()
{
	opened.reset();
#ifdef ES_BATTLES
	ES_BATTLES.Cancel();
#endif
}



bool BoardingBattle::IsParked()
{
#ifdef ES_BATTLES
	return ES_BATTLES.IsParked();
#else
	return false;
#endif
}



void BoardingBattle::KeepParked(const Ship &you)
{
	parkedShip = you.TrueModelName() + ' ' + you.UUID().ToString() + ' ' + ShipDecks::Arrangement(you.UUID().ToString());
}



bool BoardingBattle::CanUnpark(const Ship &you)
{
	return IsParked() && parkedShip == you.TrueModelName() + ' ' + you.UUID().ToString() + ' '
		+ ShipDecks::Arrangement(you.UUID().ToString());
}



void BoardingBattle::Unpark(const Ship &you, const Setup &setup)
{
	fight.clear();
	const string request = Request(you, you, setup);
#ifdef ES_BATTLES
	opened = chrono::steady_clock::now();
	if(ES_BATTLES.Unpark(request))
		ES_BATTLES.Send("{\"deck\":" + request + "}");
	else
		ES_BATTLES.Start(request);
#endif
}



const string &BoardingBattle::Song(bool isLoud)
{
	static string names[2];
#ifdef ES_BATTLES
	// This is drawn in every frame, but it seldom changes.
	static int wait[2] = {};
	if(--wait[isLoud] < 0)
	{
		wait[isLoud] = 20;
		names[isLoud] = ES_BATTLES.Song(isLoud);
	}
#endif
	return names[isLoud];
}



void BoardingBattle::ChooseSong(bool isLoud)
{
#ifdef ES_BATTLES
	ES_BATTLES.SetSong(isLoud, false);
#endif
}



void BoardingBattle::RemoveSong(bool isLoud)
{
#ifdef ES_BATTLES
	ES_BATTLES.SetSong(isLoud, true);
#endif
}
