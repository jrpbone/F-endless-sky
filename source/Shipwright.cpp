/* Shipwright.cpp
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

#include "Shipwright.h"

#include "text/Format.h"
#include "GameData.h"
#include "Outfit.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Ship.h"
#include "Shop.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace std;

namespace {
	const string MET = "ship met: ";
	const string MODEL = "ship order: ";
	const string PRICE = "ship order price";
	const string REST = "ship order rest";
	const string START = "ship order start";
	const string READY = "ship order ready";

	const Ship *Model(const string &name)
	{
		const Ship *model = GameData::Ships().Find(name);
		return model && model->IsValid() && model->Cost() > 0 ? model : nullptr;
	}

	void Clear(PlayerInfo &player, const Ship &model)
	{
		player.Conditions().Set(MODEL + model.TrueModelName(), 0);
		for(const string &key : {PRICE, REST, START, READY})
			player.Conditions().Set(key, 0);
	}
}



void Shipwright::Note(PlayerInfo &player, const Ship &ship)
{
	const string key = MET + ship.TrueModelName();
	if(!player.Conditions().Get(key))
		player.Conditions().Set(key, 1);
}



vector<const Ship *> Shipwright::Models(PlayerInfo &player)
{
	// What he owns, and what the ports sell that he has been to, he has seen too.
	for(const shared_ptr<Ship> &ship : player.Ships())
		Note(player, *ship);
	for(const auto &[name, planet] : GameData::Planets())
		if(planet.IsValid() && player.HasVisited(planet))
			for(const Shop<Ship> *shop : planet.Shipyards())
				for(const Ship *ship : shop->Stock())
					Note(player, *ship);

	vector<const Ship *> models;
	for(const auto &[name, ship] : GameData::Ships())
		if(ship.TrueModelName() == name && Model(name) && player.Conditions().Get(MET + name))
			models.push_back(&ship);
	return models;
}



bool Shipwright::IsSold(const Ship &model)
{
	static const set<string> sold = []() -> set<string>
	{
		set<string> sold;
		for(const auto &[name, shop] : GameData::Shipyards())
			for(const Ship *ship : shop.Stock())
				sold.insert(ship->TrueModelName());
		return sold;
	}();
	return sold.contains(model.TrueModelName());
}



int64_t Shipwright::Price(const Ship &model)
{
	return IsSold(model) ? model.Cost() : model.Cost() * 8 / 5;
}



int Shipwright::Days(const Ship &model)
{
	// A small one takes a month, and the largest ones take five.
	const double days = 30. + min(120., max(0., model.Attributes().Get("hull") + model.Attributes().Get("shields")) / 300.);
	return ceil(IsSold(model) ? days : days * 1.5);
}



string Shipwright::Missing(const PlayerInfo &player, const Ship &model)
{
	string missing;
	for(const string &license : model.Attributes().Licenses())
		if(!player.HasLicense(license))
			missing += (missing.empty() ? "" : ", ") + license;
	return missing;
}



Shipwright::Order Shipwright::Current(PlayerInfo &player)
{
	Order order;
	if(!player.Conditions().Get(READY))
		return order;
	for(const auto &[name, ship] : GameData::Ships())
		if(player.Conditions().Get(MODEL + name) && Model(name))
			order.model = &ship;
	order.price = player.Conditions().Get(PRICE);
	order.rest = player.Conditions().Get(REST);
	order.start = player.Conditions().Get(START);
	order.ready = player.Conditions().Get(READY);
	return order;
}



string Shipwright::Begin(PlayerInfo &player, const Ship &model, bool &isDone)
{
	isDone = false;
	if(Current(player).model)
		return "One ship at a time, captain. First we finish the one in the hangar.";
	const string missing = Missing(player, model);
	if(!missing.empty())
		return "For that one you need a license: " + missing + ".";
	const int64_t price = Price(model);
	const int64_t down = price / 2;
	if(player.Accounts().Credits() < down)
		return "Half is due now, and that is " + Format::CreditString(down) + ". You don't have it.";
	const int today = player.GetDate().DaysSinceEpoch();
	player.Accounts().AddCredits(-down);
	player.Conditions().Set(MODEL + model.TrueModelName(), 1);
	player.Conditions().Set(PRICE, price);
	player.Conditions().Set(REST, price - down);
	player.Conditions().Set(START, today);
	player.Conditions().Set(READY, today + Days(model));
	isDone = true;
	return "We start today. Come back in " + to_string(Days(model)) + " days, and bring the other half.";
}



string Shipwright::PickUp(PlayerInfo &player, const string &name, bool &isDone)
{
	isDone = false;
	const Order order = Current(player);
	if(!order.model)
		return "There is nothing in the hangar.";
	const int left = order.ready - player.GetDate().DaysSinceEpoch();
	if(left > 0)
		return "She needs " + to_string(left) + (left == 1 ? " more day." : " more days.");
	if(player.Accounts().Credits() < order.rest)
		return "The other half is " + Format::CreditString(order.rest) + ". You don't have it.";
	player.Accounts().AddCredits(-order.rest);
	Clear(player, *order.model);
	const shared_ptr<Ship> ship = player.TakeDelivery(order.model, name);
	isDone = true;
	return "She is yours. The " + ship->GivenName() + " waits beside your ship.";
}



string Shipwright::Cancel(PlayerInfo &player, bool &isDone)
{
	isDone = false;
	const Order order = Current(player);
	if(!order.model)
		return "There is nothing in the hangar.";
	// The steel is cut already, so he gets back only half of what he has paid.
	const int64_t back = (order.price - order.rest) / 2;
	player.Accounts().AddCredits(back);
	Clear(player, *order.model);
	isDone = true;
	return "Then we take her apart. You get " + Format::CreditString(back) + " back.";
}
