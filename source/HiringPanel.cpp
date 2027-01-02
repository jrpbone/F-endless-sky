/* HiringPanel.cpp
Copyright (c) 2014 by Michael Zahniser

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#include "HiringPanel.h"

#include "Color.h"
#include "Command.h"
#include "shader/FillShader.h"
#include "text/Font.h"
#include "text/FontSet.h"
#include "text/Format.h"
#include "GameData.h"
#include "Gamerules.h"
#include "Information.h"
#include "Interface.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Port.h"
#include "Rectangle.h"
#include "Screen.h"
#include "Ship.h"
#include "UI.h"

#include <algorithm>

using namespace std;



HiringPanel::HiringPanel(PlayerInfo &player)
	: player(player), maxHire(0), maxFire(0)
{
	SetTrapAllEvents(false);
}



void HiringPanel::Step()
{
	DoHelp("hiring");
	// Somebody may have found a bunk in the meantime.
	player.BoardAshore();
}



void HiringPanel::Draw()
{
	const Ship *flagship = player.Flagship();
	const Interface *hiring = GameData::Interfaces().Get("hiring");
	Information info;

	int flagshipBunks = 0;
	int flagshipRequired = 0;
	int flagshipExtra = 0;
	int flagshipUnused = 0;

	if(flagship)
	{
		flagshipBunks = flagship->Attributes().Get("bunks");
		flagshipRequired = flagship->RequiredCrew();
		flagshipExtra = flagship->Crew() - flagshipRequired;
		flagshipUnused = flagshipBunks - flagship->Crew();
	}

	info.SetString("flagship bunks", to_string(flagshipBunks));
	info.SetString("flagship required", to_string(flagshipRequired));
	info.SetString("flagship extra", to_string(flagshipExtra));
	info.SetString("flagship unused", to_string(flagshipUnused));

	// Sum up the statistics for all your ships. You still pay the crew of
	// disabled or out-of-system ships, but any parked ships have no crew costs.
	int fleetBunks = 0;
	int fleetRequired = 0;
	for(const shared_ptr<Ship> &ship : player.Ships())
		if(!ship->IsParked() && !ship->IsLocked())
		{
			fleetBunks += static_cast<int>(ship->Attributes().Get("bunks"));
			fleetRequired += ship->RequiredCrew();
		}
	int passengers = player.Cargo().Passengers();
	int fleetUnused = fleetBunks - fleetRequired - flagshipExtra;
	info.SetString("fleet bunks", to_string(fleetBunks));
	info.SetString("fleet required", to_string(fleetRequired));
	info.SetString("fleet unused", to_string(fleetUnused));
	info.SetString("passengers", to_string(passengers));

	const Gamerules &rules = GameData::GetGamerules();
	if(rules.MonthlyCrewPay())
		info.SetCondition("monthly pay");
	const int64_t salary = rules.MonthlyCrewPay() ? rules.MonthlyCrewPayAmount() : 100;
	info.SetString("salary required", Format::Number(salary * (fleetRequired - (flagship ? 1 : 0))));
	info.SetString("salary extra", Format::Number(salary * flagshipExtra));

	int modifier = Modifier();
	if(modifier > 1)
		info.SetString("modifier", "x " + to_string(modifier));

	const Planet *planet = player.GetPlanet();
	const bool canHire = planet && planet->CanUseServices() && planet->GetPort().HasService(Port::ServicesType::HireCrew);
	maxFire = 0;
	maxHire = canHire ? max(min(flagshipUnused, fleetUnused - passengers), 0) : 0;
	if(flagship)
	{
		const map<string, int> people = player.PeopleOf(*flagship);
		if(race.empty() || (!people.contains(race) && !player.Ashore().contains(race)))
			race = !player.Ashore().empty() ? player.Ashore().begin()->first : people.empty() ? "" : people.begin()->first;
		if(!race.empty() && !player.IsKept(race))
		{
			const auto it = people.find(race);
			const auto ait = player.Ashore().find(race);
			maxFire = (it == people.end() ? 0 : min(it->second, max(flagshipExtra, 0)))
				+ (ait == player.Ashore().end() ? 0 : ait->second);
		}
	}

	if(maxHire)
		info.SetCondition("can hire");
	if(maxFire)
		info.SetCondition("can fire");

	hiring->Draw(info, this);
	if(flagship)
		DrawPeople(*flagship, flagshipExtra);
}



// The people of the crew: where they come from, and who waits for a bunk. A tap chooses them for the Fire button,
// and a tap on the right side protects them from it.
void HiringPanel::DrawPeople(const Ship &flagship, int extra)
{
	static constexpr double LEFT = -240.;
	static constexpr double TOP = 222.;
	static constexpr double ROW = 30.;
	static constexpr double WIDTH = 480.;
	static constexpr double KEEP = 130.;

	map<string, pair<int, int>> rows;
	for(const auto &[name, count] : player.PeopleOf(flagship))
		rows[name].first = count;
	for(const auto &[name, count] : player.Ashore())
		rows[name].second = count;

	const Font &font = FontSet::Get(14);
	const Color &dim = *GameData::Colors().Get("dim");
	const Color &medium = *GameData::Colors().Get("medium");
	const Color &bright = *GameData::Colors().Get("bright");
	const Color &back = *GameData::Colors().Get("faint");
	const double text = .5 * (ROW - font.Height());
	const auto draw = [&font](const string &what, double x, double y, const Color &color, bool isRight) -> void {
		font.Draw(what, Point(x - (isRight ? font.Width(what) : 0), y), color);
	};

	double y = TOP;
	int shown = 0;
	for(const auto &[name, counts] : rows)
	{
		if(++shown > 4)
			break;
		const bool isKept = player.IsKept(name);
		if(name == race)
			FillShader::Fill(Point(LEFT + .5 * (WIDTH - KEEP), y + .5 * ROW), Point(WIDTH - KEEP - 4., ROW - 2.), back);
		draw(name, LEFT + 10., y + text, name == race ? bright : medium, false);
		draw(to_string(counts.first) + " on board", LEFT + 190., y + text, medium, true);
		if(counts.second)
			draw(to_string(counts.second) + " without a bunk", LEFT + 338., y + text, *GameData::Colors().Get("hostile"), true);
		FillShader::Fill(Point(LEFT + WIDTH - .5 * KEEP, y + .5 * ROW), Point(KEEP, ROW - 4.), back);
		draw(isKept ? "Protected" : "Protect", LEFT + WIDTH - .5 * (KEEP - font.Width(isKept ? "Protected" : "Protect")),
			y + text, isKept ? bright : dim, true);
		AddZone(Rectangle::FromCorner(Point(LEFT, y), Point(WIDTH - KEEP, ROW)), [this, name] { race = name; });
		AddZone(Rectangle::FromCorner(Point(LEFT + WIDTH - KEEP, y), Point(KEEP, ROW)), [this, name] {
			player.SetKept(name, !player.IsKept(name));
		});
		y += ROW;
	}
	if(!rows.empty() && !race.empty())
		draw("Fire: " + race + (player.IsKept(race) ? " (protected)" : ""), LEFT + 10., 348., dim, false);
}



void HiringPanel::Hire(int count)
{
	const Planet *planet = player.GetPlanet();
	player.HirePeople(*player.Flagship(), PlayerInfo::RaceOf(planet ? planet->GetGovernment() : nullptr), count);
}



void HiringPanel::Fire(int count)
{
	// Those who have no bunk go first.
	const auto it = player.Ashore().find(race);
	const int waiting = it == player.Ashore().end() ? 0 : min(count, it->second);
	player.DismissAshore(race, waiting);
	if(count > waiting)
		player.HirePeople(*player.Flagship(), race, waiting - count);
}



bool HiringPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(command.Has(Command::HELP))
	{
		DoHelp("hiring", true);
		return true;
	}

	if(!player.Flagship())
		return false;

	if(key == 'h' || key == SDLK_EQUALS || key == SDLK_KP_PLUS || key == SDLK_PLUS
		|| key == SDLK_RETURN || key == SDLK_SPACE)
	{
		Hire(min(maxHire, Modifier()));
		player.UpdateCargoCapacities();
	}
	else if(key == 'f' || key == SDLK_MINUS || key == SDLK_KP_MINUS || key == SDLK_BACKSPACE || key == SDLK_DELETE)
	{
		Fire(min(maxFire, Modifier()));
		player.UpdateCargoCapacities();
	}
	else if(key == 'z') // picked random unused character here for "hire all"
	{
		Hire(maxHire);
		player.UpdateCargoCapacities();
	}
	else if(key == 'x') // picked random unused character here for "fire all"
	{
		Fire(maxFire);
		player.UpdateCargoCapacities();
	}
	else
		return false;

	UI::PlaySound(UI::UISound::NORMAL);
	return true;
}
