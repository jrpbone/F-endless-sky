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

#include "DataFile.h"
#include "DataNode.h"
#include "GameData.h"
#include "Gamerules.h"
#include "Government.h"
#include "Outfit.h"
#include "Ship.h"
#include "image/Sprite.h"
#include "StellarObject.h"
#include "System.h"

#ifdef __ANDROID__
#include "AndroidBattle.h"
#define ES_BATTLES AndroidBattle()
#elif defined(_WIN64)
#include "windows/WinBattle.h"
#define ES_BATTLES WinBattle()
#endif

#include <algorithm>
#include <cmath>
#include <sstream>

using namespace std;

namespace {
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
			<< ",\"r\":" << Number(closest ? round(closest->Radius()) : 0.) << '}';
		return out.str();
	}
}



BoardingBattle::Result::Result(const string &text)
{
	istringstream in(text);
	const DataFile file(in);
	for(const DataNode &node : file)
	{
		const string &key = node.Token(0);
		const bool hasValue = node.Size() >= 2;
		if(key == "won")
			won = true;
		else if(key == "beaten")
			beaten = true;
		else if(key == "sabotage")
			sabotage = true;
		else if(key == "damage")
			damaged = true;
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
		else if(key == "shot")
			shot = max<int>(0, node.Value(1));
		else if(key == "vets")
		{
			hasVeterans = true;
			veterans = node.Token(1);
		}
		else if(key == "weapon" && node.Size() >= 3)
			weaponsLost.emplace_back(node.Token(1), max<int>(0, node.Value(2)));
		else if(key == "take" && node.Size() >= 3)
			taken.emplace_back(node.Value(1), node.Value(2));
	}
}



bool BoardingBattle::IsAvailable(const Ship &victim)
{
	// There must be somebody to fight.
	if(!victim.Crew() || victim.IsYours() || GameData::GetGamerules().QuickBoarding())
		return false;
#ifdef ES_BATTLES
	return ES_BATTLES.HasShip(victim.TrueModelName());
#else
	return false;
#endif
}



void BoardingBattle::Start(const Ship &you, const Ship &victim, const Setup &setup)
{
	const Gamerules &rules = GameData::GetGamerules();
	string yourWeapon;
	string theirWeapon;
	const int yourWeapons = CountWeapons(you, yourWeapon);
	const int theirWeapons = CountWeapons(victim, theirWeapon);
	// Everybody can come along who gets a weapon. The player is warned about those who fly the ship.
	const int men = max(0, min(you.Crew() - 1, yourWeapons));
	// Heavier reactors take longer until they blow up.
	double reactor = 0.;
	for(const auto &[outfit, count] : victim.Outfits())
		if(count > 0 && outfit->Get("energy generation") > 0.)
			reactor += outfit->Mass() * count;

	static const string LEVEL[] = {"easy", "normal", "hard"};
	ostringstream out;
	out << "{\"me\":" << Quote(you.TrueModelName())
		<< ",\"need\":" << max(1, you.RequiredCrew())
		<< ",\"crew\":" << you.Crew()
		<< ",\"bunks\":" << static_cast<int>(you.Attributes().Get("bunks"))
		<< ",\"men\":" << men
		<< ",\"hand\":" << ListOutfits(you, IsWeapon)
		<< ",\"cargo\":" << you.Cargo().Free()
		<< ",\"target\":" << Quote(victim.TrueModelName())
		<< ",\"name\":" << Quote(victim.GivenName())
		<< ",\"tcrew\":" << victim.Crew()
		<< ",\"tneed\":" << victim.RequiredCrew()
		<< ",\"tbunks\":" << static_cast<int>(victim.Attributes().Get("bunks"))
		<< ",\"tguns\":" << theirWeapons
		<< ",\"tgun\":" << Quote(theirWeapon)
		<< ",\"tst\":" << ListOutfits(victim, IsStation)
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
		<< ",\"place\":" << Surroundings(victim)
		<< ",\"parts\":[";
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
#ifdef ES_BATTLES
	ES_BATTLES.Start(out.str());
#endif
}



BoardingBattle::Split BoardingBattle::ShareCrew(const Ship &you, const Ship &victim, int yourCrew, int joined)
{
	const int yourNeed = max(1, you.RequiredCrew());
	const int theirNeed = victim.RequiredCrew();
	const int yourBunks = you.Attributes().Get("bunks");
	const int theirBunks = victim.Attributes().Get("bunks");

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

	moved = min(joined, max(0, theirBunks - split.captured));
	split.captured += moved;
	joined -= moved;
	split.yours += extra;
	moved = min(joined, max(0, yourBunks - split.yours));
	split.yours += moved;
	split.left = joined - moved;
	return split;
}



string BoardingBattle::Poll()
{
#ifdef ES_BATTLES
	return ES_BATTLES.Poll();
#else
	return {};
#endif
}



void BoardingBattle::Cancel()
{
#ifdef ES_BATTLES
	ES_BATTLES.Cancel();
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
