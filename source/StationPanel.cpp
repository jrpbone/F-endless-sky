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
#include "CargoHold.h"
#include "CategoryList.h"
#include "CategoryType.h"
#include "text/Font.h"
#include "text/FontSet.h"
#include "text/Format.h"
#include "GameData.h"
#include "shader/FillShader.h"
#include "Outfit.h"
#include "OutfitInfoDisplay.h"
#include "OutfitterPanel.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Sale.h"
#include "Screen.h"
#include "Ship.h"
#include "ShipDecks.h"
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
	: player(player), callback(std::move(callback))
{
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



void StationPanel::Step()
{
	// Let the empty screen be drawn first.
	if(++step < 3)
		return;
	if(step == 3)
	{
		BoardingBattle::Open(Request());
		return;
	}
	istringstream in(BoardingBattle::Receive());
	for(string line; getline(in, line); )
	{
		if(!line.empty() && line.back() == '\r')
			line.pop_back();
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

	ships.clear();
	for(const shared_ptr<Ship> &it : player.Ships())
		if(!it->IsParked() && !it->IsDisabled() && it->GetPlanet() == &planet)
		{
			if(it == player.FlagshipPtr())
				ships.insert(ships.begin(), it);
			else
				ships.push_back(it);
		}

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
		<< ",\"captain\":" << Quote(player.FirstName() + ' ' + player.LastName())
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
		<< ",\"ship\":" << ship << ",\"ships\":[";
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
	out << "]}}";
	return out.str();
}



void StationPanel::Handle(const string &line)
{
	istringstream in(line);
	string key;
	in >> key;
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
		|| key == "keep")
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
			: key == "unload" || key == "keep" ? " stored here." : " sold.";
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
