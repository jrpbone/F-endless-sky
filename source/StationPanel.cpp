/* StationPanel.cpp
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

#include "StationPanel.h"

#include "audio/Audio.h"
#include "BoardingBattle.h"
#include "BoardingPanel.h"
#include "CargoHold.h"
#include "CategoryList.h"
#include "CategoryType.h"
#include "text/Font.h"
#include "text/FontSet.h"
#include "text/Format.h"
#include "GameData.h"
#include "shader/FillShader.h"
#include "Mission.h"
#include "Mortgage.h"
#include "Outfit.h"
#include "OutfitInfoDisplay.h"
#include "OutfitterPanel.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Sale.h"
#include "Screen.h"
#include "Ship.h"
#include "ShipDecks.h"
#include "StellarObject.h"
#include "Shipwright.h"
#include "Shop.h"
#include "System.h"
#include "UI.h"

#include <algorithm>
#include <cmath>
#include <sstream>

using namespace std;

namespace {
	string Quote(const string &text)
	{
		string result = "\"";
		for(const char c : text)
		{
			if(c == '"' || c == '\\')
				result += '\\';
			if(c == '\n')
				result += "\\n";
			else if(c == '\t')
				result += ' ';
			else if(static_cast<unsigned char>(c) >= 32)
				result += c;
		}
		return result + '"';
	}

	string Number(double value)
	{
		if(!isfinite(value))
			return "0";
		ostringstream out;
		out.precision(12);
		out << round(value * 100.) / 100.;
		return out.str();
	}

	StationPanel::Page kept = StationPanel::Page::NONE;

	// Get the text that the outfitter shows, without drawing it.
	class Label : public OutfitInfoDisplay {
	public:
		Label(const Outfit &outfit, const PlayerInfo &player) { Update(outfit, player, false, false); }

		string Lines() const
		{
			string text = "[";
			for(size_t i = 0; i < attributeLabels.size() && i < attributeValues.size(); ++i)
				if(!attributeLabels[i].empty())
					text += (text.size() > 1 ? ",[" : "[") + Quote(attributeLabels[i]) + ',' + Quote(attributeValues[i]) + ']';
			return text + ']';
		}
	};

	// The station sells what the player has seen in the outfitters of the places that he visited.
	Sale<Outfit> Seen(const PlayerInfo &player)
	{
		Sale<Outfit> stock;
		for(const auto &[name, planet] : GameData::Planets())
			if(planet.IsValid() && (player.HasVisited(planet) || &planet == player.GetPlanet()))
				for(const Shop<Outfit> *shop : planet.Outfitters())
					stock.Add(shop->Stock());
		return stock;
	}
}



class StationPanel::Counter : public OutfitterPanel {
public:
	Counter(PlayerInfo &player, const Sale<Outfit> &stock) : OutfitterPanel(player, stock) {}

	void Choose(Ship *ship, const Outfit *outfit)
	{
		playerShip = ship;
		playerShips.clear();
		if(ship)
			playerShips.insert(ship);
		selectedOutfit = outfit;
	}

	// Returns why it is not possible, or an empty string.
	string Move(OutfitLocation from, OutfitLocation to, const string &verb)
	{
		const TransactionResult result = MoveOutfit(from, to, verb);
		return result ? "" : result.HasMessage() ? result.Message() : "That is not possible.";
	}
};



StationPanel::StationPanel(PlayerInfo &player, function<void(bool)> callback)
	: player(player), callback(std::move(callback)), isOpen(kept == Page::ARRIVING)
{
	kept = Page::NONE;
	Audio::Pause();
	SetInterruptible(false);
	SetIsFullScreen(true);
}



StationPanel::~StationPanel()
{
	Audio::Resume();
}



bool StationPanel::IsPossible(const Planet &planet)
{
	return BoardingBattle::HasPage() && ShipDecks::Has(planet.TrueName());
}



const StellarObject *StationPanel::Find(const System &system)
{
	for(const StellarObject &object : system.Objects())
		if(object.HasSprite() && object.HasValidPlanet() && !object.GetPlanet()->IsWormhole() && IsPossible(*object.GetPlanet()))
			return &object;
	return nullptr;
}



void StationPanel::Keep(Page page)
{
	kept = page;
}



StationPanel::Page StationPanel::Kept()
{
	return kept;
}



void StationPanel::Step()
{
	// Let the empty screen be drawn first.
	if(++step < 3)
		return;
	if(step == 3)
	{
		if(isOpen)
			BoardingBattle::Enter("{\"port\":" + Request() + "}");
		else
			BoardingBattle::Open(Request());
		return;
	}
	istringstream in(BoardingBattle::Receive());
	for(string line; getline(in, line); )
	{
		if(!line.empty() && line.back() == '\r')
			line.pop_back();
		if(line == "undock")
		{
			// The ship lifts off, and the page stays open.
			kept = Page::LEAVING;
			End(true);
			return;
		}
		Handle(line);
	}
	const string text = BoardingBattle::Poll();
	if(!text.empty())
		End(BoardingBattle::Result(text).outcome != "error");
}



string StationPanel::Request()
{
	const Planet &planet = *player.GetPlanet();
	const Sale<Outfit> stock = Seen(player);
	counter = make_shared<Counter>(player, stock);

	FindShips();

	// What is for sale, and what the player has already.
	set<const Outfit *> all;
	for(const Outfit *outfit : stock)
		all.insert(outfit);
	for(const shared_ptr<Ship> &it : ships)
		for(const auto &[outfit, count] : it->Outfits())
			all.insert(outfit);
	for(const auto &[outfit, count] : player.Cargo().Outfits())
		all.insert(outfit);
	for(const auto &[outfit, count] : player.Storage().Outfits())
		all.insert(outfit);
	outfits.clear();
	for(const Outfit *outfit : all)
		if(outfit->IsDefined() && !outfit->DisplayName().empty() && !outfit->Category().empty())
			outfits.push_back(outfit);
	ranges::sort(outfits, [](const Outfit *a, const Outfit *b) { return a->TrueName() < b->TrueName(); });

	ostringstream out;
	out << "{\"station\":" << Quote(planet.TrueName()) << ",\"decks\":1,\"target\":" << Quote(planet.TrueName())
		<< ",\"name\":" << Quote(planet.DisplayName())
		<< ",\"captain\":" << Quote(player.FirstName() + ' ' + player.LastName());
	// His own ship stands in the docks, and he can walk through it.
	if(const Ship *you = player.Flagship())
	{
		const string arrangement = ShipDecks::Arrangement(you->UUID().ToString());
		out << ",\"me\":" << Quote(you->TrueModelName()) << ",\"oname\":" << Quote(you->GivenName())
			<< ",\"men\":" << you->Crew() << ",\"need\":" << max(1, you->RequiredCrew())
			<< ",\"flew\":" << (WalkPanel::HasLanded(player) ? 1 : 0);
		if(!arrangement.empty())
			out << ",\"arr\":" << Quote(arrangement);
	}
	out
		<< ",\"cats\":[";
	bool isFirst = true;
	for(const auto &category : GameData::GetCategory(CategoryType::OUTFIT))
	{
		out << (isFirst ? "" : ",") << Quote(category.Name());
		isFirst = false;
	}
	out << "],\"items\":[";
	isFirst = true;
	for(const Outfit *outfit : outfits)
	{
		string description = outfit->Description();
		if(description.size() > 700)
			description = description.substr(0, description.rfind(' ', 700)) + "...";
		out << (isFirst ? "[" : ",[") << Quote(outfit->DisplayName()) << ',' << Quote(outfit->TrueName())
			<< ',' << Quote(outfit->Category()) << ',' << outfit->Cost() << ',' << (stock.Has(outfit) ? 1 : 0)
			<< ',' << Number(outfit->Mass()) << ',' << Number(-outfit->Get("outfit space"))
			<< ',' << Quote(description) << ',' << Label(*outfit, player).Lines() << ']';
		isFirst = false;
	}
	out << "],\"goods\":[";
	isFirst = true;
	for(const Trade::Commodity &commodity : GameData::Commodities())
	{
		out << (isFirst ? "[" : ",[") << Quote(commodity.name) << ',' << commodity.low << ',' << commodity.high << ']';
		isFirst = false;
	}
	// The ships that he can order, and what they can do.
	models = Shipwright::Models(player);
	ranges::sort(models, [](const Ship *a, const Ship *b) { return a->Cost() < b->Cost(); });
	out << "],\"models\":[";
	isFirst = true;
	for(const Ship *model : models)
	{
		const Outfit &has = model->Attributes();
		string description = model->Description();
		if(description.size() > 420)
			description = description.substr(0, description.rfind(' ', 420)) + "...";
		out << (isFirst ? "[" : ",[") << Quote(model->DisplayModelName()) << ',' << Quote(model->TrueModelName())
			<< ',' << Quote(has.Category()) << ',' << Shipwright::Price(*model) << ',' << Shipwright::Days(*model)
			<< ',' << (Shipwright::IsSold(*model) ? 1 : 0) << ',' << Quote(Shipwright::Missing(player, *model))
			<< ',' << Quote(description) << ",[";
		bool isFirstValue = true;
		for(const char *name : {"shields", "hull", "required crew", "bunks", "cargo space", "outfit space",
				"weapon capacity", "engine capacity", "gun ports", "turret mounts"})
		{
			out << (isFirstValue ? "" : ",") << Number(model->BaseAttributes().Get(name));
			isFirstValue = false;
		}
		out << "]]";
		isFirst = false;
	}
	string state = State("", true);
	// The state is a part of the first message.
	out << "]," << state.substr(1);
	return out.str();
}



string StationPanel::State(const string &message, bool isGood)
{
	const System &system = *player.GetSystem();
	const int day = player.GetDate().DaysSinceEpoch();
	ostringstream out;
	out << "{\"st\":{\"money\":" << player.Accounts().Credits() << ",\"say\":" << Quote(message)
		<< ",\"ok\":" << (isGood ? 1 : 0) << ",\"free\":" << player.Cargo().Free() << ",\"used\":" << player.Cargo().Used()
		<< ",\"ship\":" << ship
		<< ",\"me\":" << Quote(player.Flagship() ? player.Flagship()->TrueModelName() : "") << ",\"ships\":[";
	bool isFirst = true;
	for(const shared_ptr<Ship> &it : ships)
	{
		const Outfit &has = it->Attributes();
		const Outfit &base = it->BaseAttributes();
		out << (isFirst ? "[" : ",[") << Quote(it->GivenName()) << ',' << Quote(it->DisplayModelName())
			<< ',' << Quote(it->TrueModelName());
		for(const char *name : {"outfit space", "weapon capacity", "engine capacity", "gun ports", "turret mounts"})
			out << ',' << Number(has.Get(name)) << ',' << Number(base.Get(name));
		out << ']';
		isFirst = false;
	}
	// How many of each are on this ship, in the cargo hold and in the storage of the station, and what one costs now.
	out << "],\"n\":[";
	const Ship *current = ship < ships.size() ? ships[ship].get() : nullptr;
	isFirst = true;
	for(const Outfit *outfit : outfits)
	{
		out << (isFirst ? "[" : ",[") << (current ? current->OutfitCount(outfit) : 0) << ',' << player.Cargo().Get(outfit)
			<< ',' << player.Storage().Get(outfit) << ',' << player.StockDepreciation().Value(outfit, day)
			<< ',' << player.FleetDepreciation().Value(outfit, day) << ',' << player.Stock(outfit) << ']';
		isFirst = false;
	}
	out << "],\"g\":[";
	isFirst = true;
	for(const Trade::Commodity &commodity : GameData::Commodities())
	{
		const int count = player.Cargo().Get(commodity.name);
		out << (isFirst ? "[" : ",[") << system.Trade(commodity.name) << ',' << count
			<< ',' << (count ? player.GetBasis(commodity.name, count) / count : 0) << ']';
		isFirst = false;
	}
	out << "],";
	Rooms(out);
	out << "}}";
	return out.str();
}



// What the shipyard, the crew bar, the job office and the bank show.
void StationPanel::Rooms(ostringstream &out)
{
	const int today = player.GetDate().DaysSinceEpoch();
	const Shipwright::Order order = Shipwright::Current(player);
	out << "\"order\":";
	if(order.model)
		out << '[' << Quote(order.model->DisplayModelName()) << ',' << Quote(order.model->TrueModelName())
			<< ',' << max(0, order.ready - today) << ',' << order.ready - order.start << ',' << order.rest << ']';
	else
		out << "null";

	// The ships that wait here with their crew.
	stored.clear();
	out << ",\"stored\":[";
	bool isFirst = true;
	for(const shared_ptr<Ship> &it : player.Ships())
		if(it->IsParked() && it->GetPlanet() == player.GetPlanet())
		{
			stored.push_back(it);
			out << (isFirst ? "[" : ",[") << Quote(it->GivenName()) << ',' << Quote(it->DisplayModelName())
				<< ',' << Quote(it->TrueModelName()) << ',' << it->Crew() << ']';
			isFirst = false;
		}

	const Ship *flagship = player.Flagship();
	const int extra = flagship ? max(0, flagship->Crew() - flagship->RequiredCrew()) : 0;
	out << "],\"crew\":[" << (flagship ? flagship->Crew() : 0) << ',' << extra << ',' << Bunks()
		<< ',' << player.Conditions().Get("station crew") << ',' << player.WaitingCrew() << ',' << player.PaidCrew()
		<< ',' << player.Salaries() << ']';

	out << ",\"jobs\":[";
	isFirst = true;
	int index = -1;
	for(const Mission &mission : player.AvailableJobs())
	{
		++index;
		if(!mission.IsVisible())
			continue;
		WriteJob(out, mission, index, isFirst);
	}
	out << "],\"mine\":[";
	isFirst = true;
	index = -1;
	for(const Mission &mission : player.Missions())
	{
		++index;
		if(mission.IsVisible())
			WriteJob(out, mission, index, isFirst);
	}

	const Account &account = player.Accounts();
	out << "],\"bank\":[" << account.Prequalify() << ',' << account.CreditScore() << ',' << account.NetWorth()
		<< ',' << account.CrewPayAccrued() << ',' << account.CrewSalariesOwed() + account.MaintenanceDue() << "],\"loans\":[";
	isFirst = true;
	for(const Mortgage &mortgage : account.Mortgages())
	{
		out << (isFirst ? "[" : ",[") << Quote(mortgage.GetTypeString()) << ',' << mortgage.Principal()
			<< ',' << Quote(mortgage.Interest()) << ',' << mortgage.Term() << ',' << mortgage.Payment() << ']';
		isFirst = false;
	}
	out << ']';
}



void StationPanel::WriteJob(ostringstream &out, const Mission &mission, int index, bool &isFirst) const
{
	const Planet *to = mission.Destination();
	out << (isFirst ? "[" : ",[") << index << ',' << Quote(mission.DisplayName()) << ',' << Quote(mission.Description())
		<< ',' << Quote(to ? to->DisplayName() + (to->GetSystem() ? ", " + to->GetSystem()->DisplayName() : "") : "")
		<< ',' << mission.DisplayedPayment() << ',' << (mission.CanAccept(player) ? 1 : 0)
		<< ',' << (mission.Deadline() ? mission.Deadline().DaysSinceEpoch() - player.GetDate().DaysSinceEpoch() : -1)
		<< ',' << mission.CargoSize() << ',' << mission.Passengers() << ']';
	isFirst = false;
}



// How many people still fit on his ships.
int StationPanel::Bunks() const
{
	const Ship *flagship = player.Flagship();
	return flagship ? max(0, min<int>(flagship->Attributes().Get("bunks") - flagship->Crew(), player.Cargo().BunksFree())) : 0;
}



// Everything that does not happen in the outfitter or in the trading hall.
bool StationPanel::HandleRooms(const string &key, istringstream &in)
{
	string say;
	bool isDone = false;
	int64_t index = 0;
	Ship *flagship = player.Flagship();
	if(key == "order")
	{
		if(in >> index && index >= 0 && index < static_cast<int64_t>(models.size()))
			say = Shipwright::Begin(player, *models[index], isDone);
	}
	else if(key == "pickup")
	{
		string name;
		getline(in >> ws, name);
		say = Shipwright::PickUp(player, name, isDone);
		FindShips();
	}
	else if(key == "cancel")
		say = Shipwright::Cancel(player, isDone);
	else if(key == "store")
	{
		if(!(in >> index) || index < 0 || index >= static_cast<int64_t>(ships.size()))
			return true;
		const shared_ptr<Ship> it = ships[index];
		// The cargo of all ships is in one place now, and it has to fit without this one.
		const int space = it->Attributes().Get("cargo space");
		const int bunks = it->Attributes().Get("bunks") - it->RequiredCrew();
		if(it.get() == flagship)
			say = "You need that one to leave, captain.";
		else if(player.Cargo().Free() < space)
			say = "First sell some cargo. It does not fit without the hold of the " + it->GivenName() + ".";
		else if(player.Cargo().Passengers() && player.Cargo().BunksFree() < bunks)
			say = "Your passengers need the bunks of the " + it->GivenName() + ".";
		else
		{
			player.ParkShip(it.get(), true);
			isDone = it->IsParked();
			say = isDone ? "The " + it->GivenName() + " and her crew stay here, for half of their pay." : "She can not stay like this.";
			FindShips();
		}
	}
	else if(key == "fetch")
	{
		if(!(in >> index) || index < 0 || index >= static_cast<int64_t>(stored.size()))
			return true;
		const shared_ptr<Ship> it = stored[index];
		player.ParkShip(it.get(), false);
		isDone = true;
		say = "The " + it->GivenName() + " flies with you again.";
		FindShips();
	}
	else if(key == "hire" || key == "fire" || key == "crewout" || key == "crewin")
	{
		in >> index;
		if(!flagship)
			return true;
		const int64_t waiting = player.Conditions().Get("station crew");
		const bool isMore = key == "hire" || key == "crewin";
		int64_t count = min<int64_t>(index, isMore ? Bunks() : max(0, flagship->Crew() - flagship->RequiredCrew()));
		if(key == "crewin")
			count = min(count, waiting);
		if(count > 0)
		{
			flagship->AddCrew(isMore ? count : -count);
			if(key == "crewout" || key == "crewin")
				player.Conditions().Set("station crew", waiting + (isMore ? -count : count));
			player.UpdateCargoCapacities();
			isDone = true;
			const string people = count == 1 ? "One" : Format::Number(count);
			say = people + (key == "hire" ? " more on board." : key == "fire" ? " left your crew." : key == "crewout"
				? (count == 1 ? " stays here for half of the pay." : " stay here for half of the pay.")
				: (count == 1 ? " comes with you again." : " come with you again."));
		}
		else
			say = isMore ? (key == "crewin" && !waiting ? "Nobody of yours waits here." : "You have no free bunks.")
				: "Your ship needs everybody who is on board.";
	}
	else if(key == "borrow")
	{
		in >> index;
		const int64_t amount = min(index, player.Accounts().Prequalify());
		isDone = amount > 0;
		if(isDone)
			player.Accounts().AddMortgage(amount);
		say = isDone ? "You borrowed " + Format::CreditString(amount) + "." : "We can not lend you anything right now.";
	}
	else if(key == "pay")
	{
		int64_t amount = 0;
		in >> index >> amount;
		const auto &loans = player.Accounts().Mortgages();
		if(index < 0 || index >= static_cast<int64_t>(loans.size()))
			return true;
		amount = min({amount, player.Accounts().Credits(), loans[index].Principal()});
		isDone = amount > 0;
		if(isDone)
			player.Accounts().PayExtra(index, amount);
		say = isDone ? "You paid back " + Format::CreditString(amount) + "." : "You have no money for that.";
	}
	else if(key == "payowed")
	{
		const int64_t before = player.Accounts().Credits();
		player.Accounts().PaySalaries(player.Accounts().CrewSalariesOwed());
		player.Accounts().PayMaintenance(player.Accounts().MaintenanceDue());
		isDone = player.Accounts().Credits() < before;
		say = isDone ? "You paid " + Format::CreditString(before - player.Accounts().Credits()) + "." : "You have no money for that.";
	}
	else if(key == "job")
	{
		in >> index;
		const auto &jobs = player.AvailableJobs();
		if(index < 0 || index >= static_cast<int64_t>(jobs.size()))
			return true;
		const Mission &mission = *next(jobs.begin(), index);
		if(!mission.CanAccept(player))
			say = mission.CargoSize() > player.Cargo().Free() ? "You have no room for that cargo."
				: mission.Passengers() > player.Cargo().BunksFree() ? "You have no bunks for them." : "You can not take this job right now.";
		else if(mission.CargoSize() > player.Cargo().Free())
			say = "You have no room for that cargo. Sell something first.";
		else if(mission.Passengers() > player.Cargo().BunksFree())
			say = "You have no bunks for them.";
		else
		{
			say = "The job is yours: " + mission.DisplayName() + ".";
			player.AcceptJob(mission, GetUI());
			isDone = true;
		}
	}
	else if(key == "abort")
	{
		in >> index;
		const auto &missions = player.Missions();
		if(index < 0 || index >= static_cast<int64_t>(missions.size()))
			return true;
		const Mission &mission = *next(missions.begin(), index);
		say = "You gave up the job: " + mission.DisplayName() + ".";
		player.RemoveMission(Mission::ABORT, mission, GetUI());
		isDone = true;
	}
	else
		return false;
	BoardingBattle::Send(State(say, isDone));
	return true;
}



void StationPanel::FindShips()
{
	const shared_ptr<Ship> current = ship < ships.size() ? ships[ship] : nullptr;
	ships.clear();
	for(const shared_ptr<Ship> &it : player.Ships())
		if(!it->IsParked() && !it->IsDisabled() && it->GetPlanet() == player.GetPlanet())
		{
			if(it == player.FlagshipPtr())
				ships.insert(ships.begin(), it);
			else
				ships.push_back(it);
		}
	const auto it = ranges::find(ships, current);
	ship = it == ships.end() ? 0 : it - ships.begin();
}



void StationPanel::Handle(const string &line)
{
	istringstream in(line);
	string key;
	in >> key;
	if(HandleRooms(key, in))
		return;
	if(key == "ship")
	{
		size_t index = 0;
		if(in >> index && index < ships.size())
			ship = index;
		BoardingBattle::Send(State("", true));
	}
	else if(key == "trade")
	{
		int64_t amount = 0;
		string commodity;
		in >> amount;
		getline(in >> ws, commodity);
		Trade(commodity, amount);
	}
	else if(key == "fit" || key == "hold" || key == "sell" || key == "sellhold" || key == "unload" || key == "load"
		|| key == "keep" || key == "buystore")
	{
		using Place = OutfitterPanel::OutfitLocation;
		size_t index = 0;
		int count = 1;
		if(!(in >> index) || index >= outfits.size() || !counter)
			return;
		in >> count;
		const Outfit *outfit = outfits[index];
		Ship *current = ship < ships.size() ? ships[ship].get() : nullptr;
		int done = 0;
		string problem;
		for(int i = 0; i < clamp(count, 1, 1000) && problem.empty(); ++i)
		{
			counter->Choose(current, outfit);
			if(key == "fit")
			{
				// Take what he has already before he pays for another one.
				if(player.Storage().Get(outfit))
					problem = counter->Move(Place::Storage, Place::Ship, "install");
				else if(player.Cargo().Get(outfit))
					problem = counter->Move(Place::Cargo, Place::Ship, "install");
				else
					problem = counter->Move(Place::Shop, Place::Ship, "install");
			}
			else if(key == "hold")
				problem = counter->Move(Place::Shop, Place::Cargo, "load");
			else if(key == "buystore")
				problem = counter->Move(Place::Shop, Place::Storage, "store");
			else if(key == "sell")
				problem = counter->Move(Place::Ship, Place::Shop, "sell");
			else if(key == "sellhold")
				problem = counter->Move(player.Cargo().Get(outfit) ? Place::Cargo : Place::Storage, Place::Shop, "sell");
			else if(key == "unload")
				problem = counter->Move(Place::Ship, Place::Storage, "uninstall");
			else if(key == "load")
				problem = counter->Move(Place::Storage, Place::Cargo, "load");
			else
				problem = counter->Move(Place::Cargo, Place::Storage, "store");
			done += problem.empty();
		}
		player.UpdateCargoCapacities();
		const string name = done == 1 ? outfit->DisplayName() : Format::Number(done) + ' ' + outfit->PluralName();
		const string verb = key == "fit" ? " installed." : key == "hold" || key == "load" ? " loaded into your cargo hold."
			: key == "unload" || key == "keep" || key == "buystore" ? " stored here." : " sold.";
		BoardingBattle::Send(State(done ? name + verb : problem, done));
	}
}



void StationPanel::Trade(const string &commodity, int64_t amount)
{
	const System &system = *player.GetSystem();
	const auto &all = GameData::Commodities();
	const int64_t price = system.Trade(commodity);
	if(!price || ranges::none_of(all, [&commodity](const auto &it) { return it.name == commodity; }))
		return;
	int64_t profit = 0;
	if(amount > 0)
	{
		amount = min(amount, min<int64_t>(player.Cargo().Free(), player.Accounts().Credits() / price));
		player.AdjustBasis(commodity, amount * price);
	}
	else
	{
		amount = max<int64_t>(amount, -player.Cargo().Get(commodity));
		const int64_t basis = player.GetBasis(commodity, amount);
		player.AdjustBasis(commodity, basis);
		profit = -amount * price + basis;
	}
	amount = player.Cargo().Add(commodity, amount);
	player.Accounts().AddCredits(-amount * price);
	GameData::AddPurchase(system, commodity, amount);

	string message;
	if(amount > 0)
		message = "Bought " + Format::CargoString(amount, commodity) + ".";
	else if(amount < 0)
		message = "Sold " + Format::CargoString(-amount, commodity) + (profit > 0 ? ", " + Format::CreditString(profit) + " profit."
			: profit < 0 ? ", " + Format::CreditString(-profit) + " loss." : ".");
	else
		message = player.Cargo().Free() ? "You can not afford that." : "Your cargo hold is full.";
	BoardingBattle::Send(State(message, amount));
}



void StationPanel::End(bool isLeaving)
{
	const function<void(bool)> done = std::move(callback);
	GetUI().Pop(this);
	if(done)
		done(isLeaving);
}



void StationPanel::Draw()
{
	FillShader::Fill(Point(), Screen::Dimensions(), Color(0.f, 1.f));
	const Font &font = FontSet::Get(18);
	const string text = "Docking...";
	font.Draw(text, Point(-.5 * font.Width(text), -.5 * font.Height()), *GameData::Colors().Get("medium"));
}



bool StationPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	// The page covers the game, so this only happens if it did not open.
	if(step > 3 && (key == SDLK_ESCAPE || key == SDLK_AC_BACK))
	{
		BoardingBattle::Cancel();
		End(false);
	}
	return true;
}
