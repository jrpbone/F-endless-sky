/* Rift.h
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

#pragma once

#include "MapPanel.h"
#include "Panel.h"

#include "Point.h"
#include "shader/DrawList.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

class Engine;
class Planet;
class PlayerInfo;
class Ship;
class System;



// A way to a system that is on no map. A plugin decides where it leads: to the system of a planet
// that has the attribute "rift". Without such a plugin, there are no rifts.
class Rift {
public:
	// Check if a rift leads anywhere from here.
	static bool IsAvailable(PlayerInfo &player);
	// Check if the player is on the other side already.
	static bool IsThere(PlayerInfo &player);
	// The place where all rifts lead.
	static const Planet *Station();
	// The reason why there can not be a rift right now, or an empty string. The engine must be waiting.
	static std::string WhyNot(PlayerInfo &player, const Engine &engine);
	// The ships that go through the rift, beginning with the flagship.
	static std::vector<std::shared_ptr<Ship>> Fleet(PlayerInfo &player);
	// Bring the fleet to the other side. No time passes. The engine must be waiting.
	// From the station, it leads to any system that he has visited: to the one that he came from if he
	// does not choose another one.
	static void Travel(PlayerInfo &player, Engine &engine, const System *to = nullptr, bool isSeenFromDeck = false);
	static bool CanReach(const PlayerInfo &player, const System *system);
	static const System *CameFrom(PlayerInfo &player);
	// The ships fly to these places while they come out of the rift.
	static std::vector<Point> Formation(const std::vector<std::shared_ptr<Ship>> &fleet, const Point &center,
		const Point &forward, bool isAhead = false);
};



// The star map, on which he chooses where the rift leads.
class RiftMapPanel : public MapPanel {
public:
	RiftMapPanel(PlayerInfo &player, Engine &engine);

	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;
	virtual bool Click(int x, int y, MouseButton button, int clicks) override;


private:
	void Go();
	void Choose(const System *system);


private:
	Engine &engine;
	bool isWrong = false;
};



// Time stops, and the fleet flies through a rift. This covers the game until it has arrived.
class RiftPanel : public Panel {
public:
	RiftPanel(PlayerInfo &player, Engine &engine, const System *to = nullptr);
	virtual ~RiftPanel() override;

	static void Init();

	virtual void Step() override;
	virtual void Draw() override;


protected:
	virtual bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;
	virtual bool Click(int x, int y, MouseButton button, int clicks) override;
	virtual bool FingerDown(int x, int y, int fid) override;


private:
	enum class Stage {LEAVE, DARK, ARRIVE};

	// Where a ship is, and how it looks, at this time of the current stage.
	class Pose {
	public:
		Point position;
		Point forward;
		double flame = 0.;
		bool isVisible = true;
	};


private:
	void Begin(Stage next);
	Pose PoseOf(size_t index) const;
	double StageLength() const;
	// When the rift of this ship opens, when the ship starts, and when all rifts close.
	double OpensAt(size_t index) const;
	double StartsAt(size_t index) const;
	double ShutsAt() const;
	double Openness(size_t index) const;
	Point ToScreen(const Point &position) const;
	double Flash() const;
	double Burst(size_t index) const;
	void DrawShips();
	void AddFlames(const Ship &ship, double flame, DrawList &list) const;
	void DrawScene();
	void DrawFlash();
	void DrawRifts();
	void Bind(float part) const;
	void Skip();


private:
	PlayerInfo &player;
	Engine &engine;
	const System *to = nullptr;
	std::vector<std::shared_ptr<Ship>> fleet;
	std::vector<Point> starts;
	std::vector<Point> ends;
	std::vector<Point> facings;
	Stage stage = Stage::LEAVE;
	std::chrono::steady_clock::time_point begin;
	// Seconds since the stage began.
	double time = 0.;
	int step = 0;
	// Every ship has a rift of its own that is just large enough.
	std::vector<Point> rifts;
	std::vector<double> sizes;
	std::vector<Point> headings;
	Point center;
	double zoom = 1.;
	int sounds = 0;
};
