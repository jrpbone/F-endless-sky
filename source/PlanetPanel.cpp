/* PlanetPanel.cpp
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

#include "PlanetPanel.h"

#include "audio/Audio.h"
#include "BankPanel.h"
#include "BoardingBattle.h"
#include "Command.h"
#include "Conversation.h"
#include "ConversationPanel.h"
#include "DialogPanel.h"
#include "text/FontSet.h"
#include "text/Format.h"
#include "GameData.h"
#include "Gamerules.h"
#include "HiringPanel.h"
#include "Information.h"
#include "Interface.h"
#include "MapDetailPanel.h"
#include "MessageLogPanel.h"
#include "MissionPanel.h"
#include "OutfitterPanel.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "PlayerInfoPanel.h"
#include "Port.h"
#include "Preferences.h"
#include "Screen.h"
#include "Ship.h"
#include "ShipyardPanel.h"
#include "Shop.h"
#include "SpaceportPanel.h"
#include "image/SpriteLoadManager.h"
#include "StationPanel.h"
#include "System.h"
#include "TaskQueue.h"
#include "TextArea.h"
#include "TradingPanel.h"
#include "UI.h"

#include <memory>
#include <sstream>
#include <utility>

using namespace std;



PlanetPanel::PlanetPanel(PlayerInfo &player, function<void()> callback)
	: player(player), callback(std::move(callback)),
	planet(*player.GetPlanet()), system(*player.GetSystem())
{
	trading = make_shared<TradingPanel>(player);
	bank = make_shared<BankPanel>(player);
	spaceport = make_shared<SpaceportPanel>(player);
	hiring = make_shared<HiringPanel>(player);

	description = make_shared<TextArea>();
	description->SetFont(FontSet::Get(Preferences::GetFontSize()));
	description->SetColor(*GameData::Colors().Get("bright"));
	description->SetAlignment(Preferences::GetTextAlignment());
	AddChild(description);

	// Since the loading of landscape images is deferred, make sure that the
	// landscapes for this system are loaded before showing the planet panel.
	TaskQueue queue;
	SpriteLoadManager::LoadDeferred(queue, planet.Landscape());
	queue.Wait();
	queue.ProcessSyncTasks();

	Audio::Pause();
}



PlanetPanel::~PlanetPanel()
{
	Audio::Resume();
}



void PlanetPanel::Step()
{
	// If the player is dead, pop the planet panel.
	if(player.IsDead())
	{
		player.SetPlanet(nullptr);
		if(callback)
			callback();
		if(selectedPanel)
			GetUI().Pop(selectedPanel.get());
		GetUI().Pop(this);
		return;
	}

	// He flies out of the station and still looks out of the window of his ship. If there is something
	// to decide before the ship can take off, he has to see it.
	if(StationPanel::Kept() == StationPanel::Page::LEAVING && !requestedLaunch)
	{
		StationPanel::Keep(StationPanel::Page::NONE);
		BoardingBattle::Cancel();
	}
	// The same is true when he comes in.
	if(StationPanel::Kept() == StationPanel::Page::ARRIVING && !GetUI().IsTop(this))
	{
		StationPanel::Keep(StationPanel::Page::NONE);
		BoardingBattle::Cancel();
	}

	// If the previous mission callback resulted in a "launch", take off now.
	const Ship *flagship = player.Flagship();
	if(flagship && flagship->CanBeFlagship() && (player.ShouldLaunch() || requestedLaunch))
	{
		TakeOffIfReady();
		return;
	}

	// Whoever lost his ship goes on board of the next one.
	player.BoardAshore();

	// Determine which shops are conditionally available.
	// This needs to wait until the first Step call instead of being
	// done in the constructor because the constructor is created
	// before all of the player's landing logic is completed, which
	// can cause certain conditions to return unexpected results.
	// TODO: Determine stock on the fly after condition entries can be subscribed to.
	if(!initializedShops)
	{
		initializedShops = true;
		for(const Shop<Ship> *shop : planet.Shipyards())
		{
			hasShipyard = true;
			shipyardStock.Add(shop->Stock());
		}
		for(const Shop<Outfit> *shop : planet.Outfitters())
		{
			hasOutfitter = true;
			outfitterStock.Add(shop->Stock());
		}
	}
	// The rooms of a station take the place of these screens.
	if(!isInStation && !hasNoStation && !selectedPanel && GetUI().IsTop(this) && flagship && StationPanel::IsPossible(planet)
			&& planet.CanUseServices())
	{
		OpenStation();
		return;
	}
	// The page waits for a station that he can not enter.
	if(!isInStation && StationPanel::Kept() == StationPanel::Page::ARRIVING)
	{
		StationPanel::Keep(StationPanel::Page::NONE);
		BoardingBattle::Cancel();
	}
	// Load the thumbnails of all outfits and ships that the player could see while landed here
	// if they haven't been loaded before or a mission action has just completed and we should
	// re-check what's available in case the mission added something to the planet or player's
	// inventory.
	if(!hasLoadedThumbnails || SpriteLoadManager::RecheckThumbnails())
	{
		hasLoadedThumbnails = true;
		TaskQueue &queue = GetUI().AsyncQueue();
		// Load the thumbnails for any ships and outfits sold in the shop.
		for(const Ship *ship : shipyardStock)
			SpriteLoadManager::LoadDeferred(queue, ship->Thumbnail());
		for(const Outfit *outfit : outfitterStock)
			SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
		// Also load the thumbnails of anything in storage on this planet or from the player's fleet.
		if(hasShipyard || hasOutfitter)
		{
			for(const auto &ship : player.Ships())
			{
				// Ships in the same system but on a different planet can still appear in the shops,
				// so only skip over ships in a different system.
				if(!ship || !ship->GetPlanet() || ship->GetSystem() != &system)
					continue;
				// Ship thumbnails are visible in both the outfitter and the shipyard, but outfit
				// thumbnails are only visible in the outfitter.
				SpriteLoadManager::LoadDeferred(queue, ship->Thumbnail());
				if(hasOutfitter)
					for(const auto &outfit : ship->Outfits() | views::keys)
						SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
			}
		}
		if(hasOutfitter)
		{
			for(const auto &outfit : player.Storage().Outfits() | views::keys)
				SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
			for(const auto &outfit : player.Cargo().Outfits() | views::keys)
				SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
			for(const auto &[outfit, count] : player.GetStock())
				if(count > 0)
					SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
			for(const auto &license : player.Licenses())
			{
				const Outfit *outfit = GameData::Outfits().Find(license + " License");
				if(outfit)
					SpriteLoadManager::LoadDeferred(queue, outfit->Thumbnail());
			}
		}
	}

	// Handle missions for locations that aren't handled separately,
	// treating them all as the landing location. This is mainly to
	// handle the intro mission in the event the player moves away
	// from the landing before buying a ship.
	const Panel *activePanel = selectedPanel ? selectedPanel.get() : this;
	if(activePanel != spaceport.get() && GetUI().IsTop(activePanel))
	{
		Mission *mission = player.MissionToOffer(Mission::LANDING);
		if(mission)
			mission->Do(Mission::OFFER, player, &GetUI());
		else
			player.HandleBlockedMissions(Mission::LANDING, GetUI());
	}
}



void PlanetPanel::OpenStation()
{
	isInStation = true;
	GetUI().Push(new StationPanel(player, [this](bool isLeaving) {
		isInStation = false;
		// If the rooms can not be shown, the usual screens are still there.
		if(isLeaving)
			requestedLaunch = true;
		else
			hasNoStation = true;
	}));
}



void PlanetPanel::Draw()
{
	Information info;
	info.SetSprite("land", planet.Landscape());

	const Ship *flagship = player.Flagship();
	if(flagship && flagship->CanBeFlagship())
		info.SetCondition("has ship");

	if(planet.CanUseServices())
	{
		const Port &port = planet.GetPort();

		if(port.HasService(Port::ServicesType::Bank))
			info.SetCondition("has bank");
		if(port.HasService(Port::ServicesType::JobBoard))
			info.SetCondition("has job board");
		if(port.HasService(Port::ServicesType::HireCrew))
			info.SetCondition("can manage crew");
		if(port.HasService(Port::ServicesType::Trading) && system.HasTrade())
			info.SetCondition("has trade");
		if(planet.HasNamedPort())
		{
			info.SetCondition("has port");
			info.SetString("port name", port.DisplayName());
		}

		if(hasShipyard)
			info.SetCondition("has shipyard");

		if(hasOutfitter)
			info.SetCondition("has outfitter");
	}

	// Somebody has to go, but the player decides who.
	if(flagship && !CrewProblem().empty())
	{
		info.SetCondition("can manage crew");
		info.SetCondition("too many crew");
	}

	const Interface *ui = GameData::Interfaces().Get("planet");
	ui->Draw(info, this);

	// The description text needs to be updated because player conditions can be changed
	// after the panel's creation, such as the player accepting a mission on the Job Board.
	if(!selectedPanel)
		description->SetText(planet.Description().ToString());
}



void PlanetPanel::UpdateTextDisplay()
{
	description->SetAlignment(Preferences::GetTextAlignment());
	description->SetFont(FontSet::Get(Preferences::GetFontSize()));
}



// Only override the ones you need; the default action is to return false.
bool PlanetPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(player.IsDead())
		return true;

	Panel *oldPanel = selectedPanel.get();
	const Ship *flagship = player.Flagship();

	UI::UISound sound = UI::UISound::NORMAL;
	bool hasAccess = planet.CanUseServices();
	if(command.Has(Command::MAP))
	{
		GetUI().Push(new MapDetailPanel(player));
		return true;
	}
	else if(command.Has(Command::MESSAGE_LOG))
	{
		UI::PlaySound(UI::UISound::NORMAL);
		GetUI().Push(new MessageLogPanel());
		return true;
	}
	else if(command.Has(Command::INFO) || key == 'i')
	{
		UI::PlaySound(UI::UISound::NORMAL);
		GetUI().Push(new PlayerInfoPanel(player));
		return true;
	}
	else if(key == 'd' && flagship && flagship->CanBeFlagship())
	{
		const string problem = CrewProblem();
		if(!problem.empty())
		{
			GetUI().Push(DialogPanel::Info(problem));
			return true;
		}
		requestedLaunch = true;
		return true;
	}
	else if(key == 'l')
	{
		sound = UI::UISound::NONE;
		selectedPanel = nullptr;
	}
	else if(key == 't' && hasAccess
			&& planet.GetPort().HasService(Port::ServicesType::Trading) && system.HasTrade())
		selectedPanel = trading;
	else if(key == 'b' && hasAccess && planet.GetPort().HasService(Port::ServicesType::Bank))
		selectedPanel = bank;
	else if(key == 'p' && hasAccess && planet.HasNamedPort())
	{
		selectedPanel = spaceport;
		if(isNewPress)
			spaceport->UpdateNews();
	}
	else if(key == 's' && hasAccess && hasShipyard)
	{
		UI::PlaySound(UI::UISound::NORMAL);
		GetUI().Push(new ShipyardPanel(player, shipyardStock));
		return true;
	}
	else if(key == 'o' && hasAccess && hasOutfitter)
	{
		UI::PlaySound(UI::UISound::NORMAL);
		GetUI().Push(new OutfitterPanel(player, outfitterStock));
		return true;
	}
	else if(key == 'j' && hasAccess && planet.GetPort().HasService(Port::ServicesType::JobBoard))
	{
		GetUI().Push(new MissionPanel(player));
		return true;
	}
	else if(key == 'h' && ((hasAccess && planet.GetPort().HasService(Port::ServicesType::HireCrew))
			|| !CrewProblem().empty()))
		selectedPanel = hiring;
	else
		return false;

	// If we are here, it is because something happened to change the selected
	// planet UI panel. So, we need to push the new and pop the old selected panel:
	if(oldPanel != selectedPanel.get())
	{
		if(oldPanel)
			GetUI().Pop(oldPanel);
		if(selectedPanel)
			GetUI().Push(selectedPanel);
	}

	UI::PlaySound(sound);

	if(selectedPanel)
		RemoveChild(description.get());
	else if(oldPanel)
		AddChild(description);

	return true;
}



void PlanetPanel::Resize()
{
	const Interface &planetInterface = *GameData::Interfaces().Get("planet");
	description->SetRect(planetInterface.GetBox("content"));
}



string PlanetPanel::CrewProblem() const
{
	const Ship *flagship = player.Flagship();
	if(!flagship)
		return "";
	const int waiting = player.AshoreCount();
	if(waiting)
	{
		string who;
		for(const auto &[race, count] : player.Ashore())
			who += (who.empty() ? "" : ", ") + to_string(count) + " " + race;
		return Format::Number(waiting) + (waiting == 1 ? " member" : " members") + " of your crew (" + who
			+ ") can not come along, because the " + flagship->GivenName() + " has no free bunk for "
			+ (waiting == 1 ? "him" : "them") + ".\n\nGet a ship with more bunks, or let somebody go under Hire Crew.";
	}
	// The passengers of missions need bunks too. Until now, the crew was sent away for them without a question.
	int bunks = 0;
	for(const shared_ptr<Ship> &ship : player.Ships())
		if(!ship->IsParked() && !ship->IsDisabled() && ship->GetSystem() == player.GetSystem())
			bunks += static_cast<int>(ship->Attributes().Get("bunks"))
				- (ship.get() == flagship ? max(ship->Crew(), ship->RequiredCrew()) : ship->RequiredCrew());
	const int missing = player.Cargo().Passengers() - max(0, bunks);
	const int extra = flagship->Crew() - flagship->RequiredCrew();
	if(missing > 0 && extra >= missing)
		return "Your passengers need " + Format::Number(missing) + (missing == 1 ? " more bunk" : " more bunks")
			+ ", and your crew sleeps in all of them.\n\nLet " + (missing == 1 ? "somebody" : Format::Number(missing) + " people")
			+ " go under Hire Crew, or get a ship with more bunks.";
	return "";
}



void PlanetPanel::TakeOffIfReady()
{
	// If we're currently showing a conversation or dialog, wait for it to close.
	if(!GetUI().IsTop(this) && !GetUI().IsTop(trading.get()) && !GetUI().IsTop(bank.get())
			&& !GetUI().IsTop(spaceport.get()) && !GetUI().IsTop(hiring.get()))
		return;

	// If something happens here that cancels the order to take off, don't try
	// to take off until the button is clicked again.
	requestedLaunch = false;

	absentCannotFly.clear();

	// Check for any landing missions that have not been offered.
	Mission *mission = player.MissionToOffer(Mission::LANDING);
	if(mission)
	{
		mission->Do(Mission::OFFER, player, &GetUI());
		return;
	}

	// Check whether the player can be warned before takeoff.
	if(player.ShouldLaunch())
	{
		TakeOff(true);
		return;
	}

	// Check if any of the player's ships are configured in such a way that they
	// will be impossible to fly. If so, let the player choose whether to park them.
	ostringstream out;
	flightChecks = player.FlightCheck();
	if(!flightChecks.empty())
	{
		for(const auto &[ship, checks] : flightChecks)
		{
			// If there is a flight check error, it will be the first (and only) entry.
			auto &check = checks.front();
			if(check.back() == '!')
			{
				// If the ship with a flight check error is in another system, then the only thing the player
				// can do is park it. But if the ship is with the player, then they may be able to make changes
				// to rectify the error. As such, provide a conversation for any single present ship, but
				// record and report all absent ships later.
				if(ship->GetSystem() != &system)
				{
					out << ship->GivenName() << ", ";
					absentCannotFly.push_back(ship);
				}
				else
				{
					GetUI().Push(new ConversationPanel(player,
						*GameData::Conversations().Get("flight check: " + check), nullptr, nullptr, ship));
					return;
				}
			}
		}
		if(!absentCannotFly.empty())
		{
			string shipNames = out.str();
			// Pop back the last ", " in the string.
			shipNames.pop_back();
			shipNames.pop_back();
			GetUI().Push(DialogPanel::CallFunctionIfOk(this, &PlanetPanel::CheckWarningsAndTakeOff,
				"Some of your ships in other systems are not able to fly:\n" + shipNames +
				"\nDo you want to park those ships and depart?", Truncate::MIDDLE));
			return;
		}
	}
	if(player.FleetCost() > player.FleetCapacity())
	{
		bool shipCap = GameData::GetGamerules().GetFleetSizeLimitation() == Gamerules::FleetSizeLimitation::SHIP_CAP;
		GetUI().Push(DialogPanel::Info("The escorts that you currently have active put you over your fleet capacity. "
			"Park or sell your escorts to make room"s + (shipCap ? "." : ", or change your flagship to a ship with a "
			"higher cost toward your limit, as your flagship does not count toward the fleet capacity.")));
		return;
	}

	CheckWarningsAndTakeOff();
}



void PlanetPanel::CheckWarningsAndTakeOff()
{
	// Park out of system ships that cannot fly.
	for(const auto &ship : absentCannotFly)
		ship->SetIsParked(true);
	absentCannotFly.clear();

	// Check for items that would be sold, or mission passengers that would be abandoned on-planet.
	// Before distributing cargo to the player's fleet, determine if their pooled cargo hold is overflowing.
	// If it isn't and later on we can't fit certain cargo, that's because the player has an item that's
	// bigger than any one ship can store in their free space.
	bool hasCargoOverflow = player.Cargo().FreePrecise() < 0.;
	const Ship *flagship = player.Flagship();
	const CargoHold &cargo = player.DistributeCargo();
	// Are you overbooked? Don't count fireable flagship crew.
	// (If your ship can't support its required crew, it is counted as having no fireable crew.)
	const int overbooked = cargo.Passengers() - max(0, flagship->Crew() - flagship->RequiredCrew());
	const int missionCargoToSell = cargo.MissionCargoSize();
	// Will you have to sell something other than regular cargo?
	const int commoditiesToSell = cargo.CommoditiesSize();
	int outfitsToSell = 0;
	map<const Outfit *, int> uniquesToSell;
	for(const auto &[outfit, count] : cargo.Outfits())
	{
		outfitsToSell += count;
		if(outfit->GetPrecise("unique"))
			uniquesToSell[outfit] = count;
	}
	// Have you left any unique items at the outfitter?
	map<const Outfit *, int> leftUniques;
	for(const auto &[outfit, count] : player.GetStock())
		if(count > 0 && outfit->GetPrecise("unique") && !outfitterStock.contains(outfit))
			leftUniques[outfit] = count;
	// Count how many active ships we have that cannot make the jump (e.g. due to lack of fuel,
	// drive, or carrier). All such ships will have been logged in the player's flight check.
	size_t nonJumpCount = 0;
	if(!flightChecks.empty())
	{
		// There may be multiple warnings reported, but only 3 result in a ship which cannot jump.
		const auto jumpWarnings = set<string>{
			"no bays?", "no fuel?", "no hyperdrive?"
		};
		for(const auto &checks : flightChecks | views::values)
			for(const auto &warning : checks)
				if(jumpWarnings.contains(warning))
				{
					++nonJumpCount;
					break;
				}
	}

	if(nonJumpCount > 0 || missionCargoToSell > 0 || outfitsToSell > 0 || commoditiesToSell > 0 || overbooked > 0
		|| !leftUniques.empty())
	{
		ostringstream out;
		auto ListUniques = [&out] (const map<const Outfit *, int> &uniques)
		{
			const int detailedSize = (uniques.size() > 5 ? 4 : uniques.size());
			auto it = uniques.begin();
			for(int i = 0; i < detailedSize; ++i)
			{
				out << "\n" + to_string(it->second) + " "
					+ (it->second == 1 ? it->first->DisplayName() : it->first->PluralName());
				++it;
			}
			int otherUniquesCount = 0;
			if(it != uniques.end())
			{
				for( ; it != uniques.end(); ++it)
					otherUniquesCount += it->second;
				out << "\nand " + to_string(otherUniquesCount) + " other unique outfits.";
			}
			else
				out << ".";
		};
		if(missionCargoToSell > 0 || outfitsToSell > 0 || commoditiesToSell > 0)
		{
			if(hasCargoOverflow)
				out << "Your fleet's cargo is overbooked.\n";
			else
			{
				out << "Some cargo could not be distributed to your escorts due to their individual cargo hold sizes. "
					"(For example, two ships with 20 ton cargo holds can't carry three 12 ton outfits.)\n";
			}
		}
		out << "If you take off now, you will:";

		// Warn about missions that will fail on takeoff.
		if(missionCargoToSell > 0 || overbooked > 0)
		{
			out << "\n- abort a mission due to not having enough ";

			if(overbooked > 0)
			{
				out << "bunks available for " << overbooked;
				out << (overbooked > 1 ? " of the passengers" : " passenger");
				out << (missionCargoToSell > 0 ? " and not having enough " : ".");
			}

			if(missionCargoToSell > 0)
				out << "cargo space to hold " << Format::CargoString(missionCargoToSell, "mission cargo.");
		}
		// Warn about outfits that can't be carried.
		if(outfitsToSell > 0)
		{
			out << "\n- ";
			out << (hasOutfitter ? "store " : "sell ") << outfitsToSell << " outfit";
			out << (outfitsToSell > 1 ? "s" : "");
			out << " that none of your ships can hold.";
			if(!uniquesToSell.empty())
			{
				out << " Some of the outfits are unique:";
				ListUniques(uniquesToSell);
			}
		}
		// Warn about unique items you sold.
		if(!leftUniques.empty())
		{
			out << "\n- not be able to re-purchase unique outfits you sold at the outfitter:";
			ListUniques(leftUniques);
		}
		// Warn about ships that won't travel with you.
		if(nonJumpCount > 0)
		{
			out << "\n- launch with ";
			if(nonJumpCount == 1)
				out << "a ship";
			else
				out << nonJumpCount << " ships";
			out << " that will not be able to leave the system.";
		}
		// Warn about commodities you will have to sell.
		if(commoditiesToSell > 0)
		{
			out << "\n- sell " << Format::CargoString(commoditiesToSell, "cargo");
			out << " that you do not have space for.";
		}
		out << "\nAre you sure you want to continue?";
		// Pool cargo together, so that the cargo number on the trading panel
		// is still accurate while the popup is active.
		player.PoolCargo();
		GetUI().Push(DialogPanel::CallFunctionOnExit(this, &PlanetPanel::WarningsDialogCallback, out.str()));
		return;
	}

	// There was no need to ask the player whether we can get rid of anything,
	// so go ahead and take off.
	TakeOff(false);
}



void PlanetPanel::WarningsDialogCallback(const bool isOk)
{
	if(isOk)
		TakeOff(true);
}



void PlanetPanel::TakeOff(const bool distributeCargo)
{
	flightChecks.clear();
	player.Save();
	player.ApplyPermadeath();
	if(player.TakeOff(GetUI(), distributeCargo))
	{
		if(callback)
			callback();
		if(selectedPanel)
			GetUI().Pop(selectedPanel.get());
		GetUI().Pop(this);
	}
}
