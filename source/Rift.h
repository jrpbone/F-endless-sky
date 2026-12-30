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

#include "Panel.h"

#include "Point.h"
#include "shader/DrawList.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

class Engine;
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
	// The reason why there can not be a rift right now, or an empty string. The engine must be waiting.
	static std::string WhyNot(PlayerInfo &player, const Engine &engine);
	// The ships that go through the rift, beginning with the flagship.
	static std::vector<std::shared_ptr<Ship>> Fleet(PlayerInfo &player);
	// Bring the fleet to the other side, this many times the radius of the station away from it. No time passes. The engine must be waiting.
	static void Travel(PlayerInfo &player, Engine &engine, double distance = .92);
	// The ships fly to these places while they come out of the rift.
	static std::vector<Point> Formation(const std::vector<std::shared_ptr<Ship>> &fleet, const Point &center,
		const Point &forward);
};



// Time stops, and the fleet flies through a rift. This covers the game until it has arrived.
class RiftPanel : public Panel {
public:
	RiftPanel(PlayerInfo &player, Engine &engine);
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
	double Openness() const;
	Point ToScreen(const Point &position) const;
	double Flash() const;
	void DrawShips();
	void AddFlames(const Ship &ship, double flame, DrawList &list) const;
	void DrawScene(float part);
	void Skip();


private:
	PlayerInfo &player;
	Engine &engine;
	std::vector<std::shared_ptr<Ship>> fleet;
	std::vector<Point> starts;
	std::vector<Point> ends;
	std::vector<Point> facings;
	Stage stage = Stage::LEAVE;
	std::chrono::steady_clock::time_point begin;
	// Seconds since the stage began.
	double time = 0.;
	int step = 0;
	// The middle of the view and of the rift, and the direction in which the ships fly.
	Point center;
	Point rift;
	Point forward;
	double zoom = 1.;
	double size = 100.;
	int sounds = 0;
};
