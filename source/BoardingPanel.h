/* BoardingPanel.h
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

#pragma once

#include "Panel.h"

#include "BoardingBattle.h"
#include "CaptureOdds.h"
#include "ScrollBar.h"
#include "Tooltip.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Outfit;
class Engine;
class Government;
class PlayerInfo;
class Ship;
class TextArea;



// This panel is displayed whenever your flagship boards another ship, to give
// you a choice of what to plunder or whether to attempt to capture it. The
// items you can plunder are shown in a list sorted by value per ton. Ship
// capture is "turn-based" combat where each "turn" one or both ships lose crew.
class BoardingPanel : public Panel {
public:
	BoardingPanel(PlayerInfo &player, const std::shared_ptr<Ship> &victim, bool isCounterattack = false);
	// Get everything that the battle must know about the other ship.
	BoardingBattle::Setup Describe() const;
	// The fight on the other ship is already over, and this is how it ended.
	void Finish(const std::string &text);
	virtual ~BoardingPanel() override;

	virtual void Step() override;
	virtual void Draw() override;


protected:
	// Overrides from Panel.
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;
	virtual bool Click(int x, int y, MouseButton button, int clicks) override;
	virtual bool Hover(int x, int y) override;
	virtual bool Drag(double dx, double dy) override;
	virtual bool Scroll(double dx, double dy) override;


private:
	enum class CanTakeResult {
		OTHER,
		TARGET_YOURS,
		NO_SELECTION,
		NO_CARGO_SPACE,
		CAN_TAKE
	};

	// This class represents one item in the list of outfits you can plunder.
	class Plunder {
	public:
		// Plunder can be either outfits or commodities.
		Plunder(const std::string &commodity, int count, int unitValue);
		Plunder(const Outfit *outfit, int count, bool inCargo);

		// Sort by value per ton of mass.
		bool operator<(const Plunder &other) const;

		// Check how many of this item are left un-plundered. Once this is zero,
		// the item can be removed from the list.
		int Count() const;
		// Get the value of each unit of this plunder item.
		int64_t UnitValue() const;

		// Whether this item is in the ship's cargo hold.
		bool InCargo() const;
		// Get the name of this item. If it is a commodity, this is its name.
		const std::string &Name() const;
		// Get the mass, in the format "<count> x <unit mass>". If this is a
		// commodity, no unit mass is given (because it is 1). If the count is
		// 1, only the unit mass is reported.
		const std::string &Size() const;
		// Get the total value (unit value times count) as a string.
		const std::string &Value() const;

		// If this is an outfit, get the outfit. Otherwise, this returns null.
		const Outfit *GetOutfit() const;
		// Find out how many of these I can take if I have this amount of cargo
		// space free.
		bool CanTake(const Ship &ship) const;
		// Take some or all of this plunder item.
		void Take(int count);

	private:
		void UpdateStrings();
		double UnitMass() const;

	private:
		bool inCargo = false;
		std::string name;
		const Outfit *outfit;
		int count;
		int64_t unitValue;
		std::string size;
		std::string value;
	};


private:
	// You can't exit this dialog if you are in the middle of combat.
	bool CanExit() const;
	// Check if you can take the outfit at the given position in the list.
	CanTakeResult CanTake() const;
	// Check if you can initiate hand to hand combat.
	bool CanCapture() const;
	// Check if you are in the midst of hand to hand combat.
	bool CanAttack() const;

	// Handle the keyboard scrolling and selection in the panel list.
	void DoKeyboardNavigation(SDL_Keycode key);

	void AddMessage(const std::string &message);

	// Check if there is anything in your cargo hold that can be jettisoned.
	bool CanJettison() const;
	// Show a list of your cargo to choose what to jettison.
	void ShowCargo();
	bool SelectCargo(const std::string &item);
	void Jettison(int count);

	// Show how the battle inside the ship ended.
	void EndBattle(const std::string &text);
	void StartBattle();
	// Take some of an item in the list of plunder. The item stays in the list.
	int TakePlunder(Plunder &item, int count);
	// The ship is yours, and nobody aboard fights anymore.
	void FinishCapture();
	// Capture a ship whose crew was beaten, and share the people between the ships.
	void TakeOver(int joined);
	// Capture the ship and go on in it, with the cargo that the player chose.
	void SwitchOver(const BoardingBattle::Result &result);
	// The player's ship is gone. Continue in the captured one.
	void MoveOver(int aboard, int joined);
	// Whoever refused to join comes along to the next port, if there is a bunk.
	void TakeGuests(int refused);
	// Go back to space, and pay what is due.
	void Close();


private:
	PlayerInfo &player;
	std::shared_ptr<Ship> you;
	std::shared_ptr<Ship> victim;
	// The player goes over to a ship that boarded his own.
	bool isCounterattack = false;

	// List of items you can plunder.
	std::vector<Plunder> plunder;
	int selected = 0;
	// Items in the list of your own cargo that can be jettisoned.
	std::vector<Plunder> ownCargo;
	std::vector<std::string> ownCargoNames;
	int selectedCargo = -1;
	ScrollVar<double> scroll;
	ScrollBar scrollBar;
	Tooltip tooltip;

	// The battle inside the ship covers this panel until it is over.
	enum class BattleState : int_fast8_t {
		NONE = 0,
		WAITING,
		RUNNING
	};
	BattleState battle = BattleState::NONE;
	int battleStep = 0;
	std::string ending;

	bool playerDied = false;
	bool isCapturing = false;
	// Where the crew of the other ship comes from.
	std::string guestRace;
	bool isFirstCaptureAction = true;
	bool successfulCapture = false;
	// Calculating the odds of combat success, and the expected casualties, is
	// non-trivial. So, cache the results for all crew amounts up to full.
	CaptureOdds attackOdds;
	CaptureOdds defenseOdds;
	// These messages are shown to report the results of hand to hand combat.
	std::string messages;
	std::shared_ptr<TextArea> messageDisplay;

	// Whether or not the ship can be captured.
	bool canCapture = false;
	std::string whyNoCapture;
	// What the crew of this ship knows about you.
	int boardingState = 0;
	// Messages for the player who is back in space.
	std::vector<std::string> report;

	// If the player boarded this ship multiple times, remember how many casualties
	// occurred on previous boardings.
	int pastCasualties = 0;
	int remainingCrew = 0;
};



// Somebody boards the disabled ship of the player. The fight on its deck covers the game.
class DefensePanel : public Panel {
public:
	// If the player already walked around in his ship, this is where he stands.
	DefensePanel(PlayerInfo &player, const std::shared_ptr<Ship> &attacker, const std::string &standing = "");
	virtual ~DefensePanel() override;

	// What the fight on the player's own ship means for the game. Returns false if he is dead.
	static bool Settle(PlayerInfo &player, const std::shared_ptr<Ship> &you, const std::shared_ptr<Ship> &attacker,
		const BoardingBattle::Result &result);
	// Everything that the page has to know before the attackers come.
	static BoardingBattle::Setup Describe(const PlayerInfo &player, const std::shared_ptr<BoardingPanel> &other);

	virtual void Step() override;
	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;
	virtual bool Click(int x, int y, MouseButton button, int clicks) override;


private:
	void End(const std::string &text);


private:
	PlayerInfo &player;
	std::shared_ptr<Ship> you;
	std::shared_ptr<Ship> attacker;
	std::string standing;
	// The player may go over to the other ship and take it.
	std::shared_ptr<BoardingPanel> other;
	// The fight begins when the player is ready.
	bool isReady = false;
	int step = 0;
};



// The player moves the things inside one of his landed ships.
class ArrangePanel : public Panel {
public:
	ArrangePanel(const PlayerInfo &player, const std::shared_ptr<Ship> &ship);
	virtual ~ArrangePanel() override;

	// Check if this ship has rooms with things in them.
	static bool IsPossible(const Ship *ship);

	virtual void Step() override;
	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;


private:
	// Read what the page says while it is open.
	void Listen();


private:
	const PlayerInfo &player;
	std::shared_ptr<Ship> ship;
	int step = 0;
};



// The player walks around in his own ship, while everything outside goes on slowly.
class WalkPanel : public Panel {
public:
	// If he only stopped to hail somebody, this is where the player stood.
	// If the page is open already after a battle, the deck goes on in it.
	WalkPanel(PlayerInfo &player, Engine &engine, const std::function<void(const Government *)> &bribeCallback,
		const std::string &standing = "", bool isOpen = false);
	virtual ~WalkPanel() override;

	// Check if the player can leave his seat now.
	static bool IsPossible(const PlayerInfo &player);
	// Another ship docked while the player is on his deck: they board him, or he boards them.
	// He fights without leaving the deck. Returns false if that is not possible.
	static bool Fight(const std::shared_ptr<Ship> &ship, bool isRaid);
	// After a battle the player stays on his deck. The page may still be open.
	enum class Stay {NO, OPEN, CLOSED};
	static void Keep(Stay stay);
	static Stay Kept();
	// If the player landed while he was on the deck, get the place where he stood, once.
	static std::string TakeLanded();
	// Check if he landed here today from the seat of his ship.
	static bool HasLanded(const PlayerInfo &player);

	virtual void Step() override;
	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;


private:
	// Talk to the deck. The player may sit down there and fly the ship.
	void Talk();
	void SitDown(const std::string &text);
	void ShowAll();
	void GetUp();
	// Ask the deck to close, because the player has to look at something else.
	void Close(const std::string &reason);
	void End(const std::string &text);
	// What the player did with his cargo, his ammunition and his prisoners.
	void SettleWalk(const BoardingBattle::Result &result);
	// The ship stands in the hall of a station now, and the page stays open. Returns false if that is not possible.
	bool Port(const std::string &text);
	// The deck knows where the walls of the station are, and where the ship comes out of its gate.
	bool HandleStation(const std::string &line);
	// Two ships are docked, and people fight in one of them.
	void Knock(const std::shared_ptr<Ship> &ship, bool isRaid);
	void Attack();
	// The fight is over. Returns false if this panel is gone.
	bool EndFight(const std::string &text, std::shared_ptr<Panel> &next);
	BoardingBattle::Setup DescribeDeck() const;


private:
	PlayerInfo &player;
	Engine &engine;
	std::shared_ptr<Ship> you;
	std::function<void(const Government *)> bribeCallback;
	std::string standing;
	int step = 0;
	// Everything that belongs to the message that is being received.
	std::string reading;
	std::string message;
	// The deck closes for a moment, and opens again when the other panel is gone.
	int closing = 0;
	bool willReturn = false;
	bool isAway = false;
	bool hasLanded = false;
	bool isOpen = false;
	// The last step of the game that the deck knows.
	int liveStep = 0;
	// The ship that is docked, and whether its crew came aboard or the player goes over.
	std::shared_ptr<Ship> foe;
	bool isRaid = false;
	double foeHull = 0.;
	double yourHull = 0.;
	Point foeOffset;
	std::shared_ptr<BoardingPanel> other;
	// Since the player fixed the main power, the shields come back slowly, unless something hits them.
	void ChargeShields();
	// The coolant takes the heat out of the reactor for a minute.
	void CoolReactor();
	bool isCharging = false;
	bool isCooling = false;
	std::chrono::steady_clock::time_point cooled;
	std::chrono::steady_clock::time_point coolEnd;
	std::chrono::steady_clock::time_point charged;
	std::chrono::steady_clock::time_point lastHit;
	double lastShields = 0.;
	// How long the game has been working on the result of the last fight.
	int settling = 0;
};
