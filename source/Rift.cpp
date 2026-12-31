/* Rift.cpp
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

#include "Rift.h"

#include "audio/Audio.h"
#include "Body.h"
#include "ConditionsStore.h"
#include "Engine.h"
#include "GameData.h"
#include "Government.h"
#include "opengl.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Preferences.h"
#include "Screen.h"
#include "shader/Shader.h"
#include "Ship.h"
#include "audio/SoundCategory.h"
#include "StellarObject.h"
#include "System.h"
#include "UI.h"
#include "Visual.h"

#include <algorithm>
#include <cmath>

using namespace std;

namespace {
	// Where the player came from is kept in the conditions, so it is in the saved game.
	const string ORIGIN = "rift origin: ";
	const string ORIGIN_X = "rift origin x";
	const string ORIGIN_Y = "rift origin y";
	// As far as the radar shows ships.
	constexpr double NEAR = 5000.;

	// The times of the animation, in seconds.
	constexpr double FREEZE = .9;
	constexpr double OPEN = 1.5;
	constexpr double DIVE = 1.5;
	constexpr double SHUT = .45;
	constexpr double DARKNESS = 2.4;
	constexpr double EMERGE = 3.4;
	constexpr double CLOSING = 1.1;

	double Smooth(double value)
	{
		value = clamp(value, 0., 1.);
		return value * value * (3. - 2. * value);
	}

	// Many ships have to hurry, or it takes forever.
	double Gap(size_t count)
	{
		return count < 2 ? 0. : min(.4, 3.2 / (count - 1));
	}

	const StellarObject *Beacon()
	{
		static const StellarObject *beacon = []() -> const StellarObject *
		{
			for(const auto &[name, system] : GameData::Systems())
				if(system.IsValid())
					for(const StellarObject &object : system.Objects())
						if(object.HasValidPlanet() && object.GetPlanet()->Attributes().contains("rift"))
							return &object;
			return nullptr;
		}();
		return beacon;
	}

	const System *Home()
	{
		static const System *home = []() -> const System *
		{
			const StellarObject *beacon = Beacon();
			return beacon ? beacon->GetPlanet()->GetSystem() : nullptr;
		}();
		return home;
	}

	// Find the system that the player left through a rift.
	const System *Origin(PlayerInfo &player)
	{
		const System *first = nullptr;
		for(const auto &[name, system] : GameData::Systems())
		{
			if(!system.IsValid() || system.Inaccessible() || &system == Home())
				continue;
			if(player.Conditions().Get(ORIGIN + system.TrueName()))
				return &system;
			if(player.HasVisited(system) && (!first || system.IsInhabited(player.Flagship())))
				first = &system;
		}
		return first;
	}

	const Shader *shader = nullptr;
	GLint vertI;
	GLint scaleI;
	GLint riftI;
	GLint forwardI;
	GLint sizeI;
	GLint openI;
	GLint grayI;
	GLint darkI;
	GLint partI;
	GLint timeI;
	GLint sceneI;
	GLint flashI;

	GLuint vao = 0;
	GLuint vbo = 0;
	GLuint sceneTexture = 0;

	void Attach(GLint attribute)
	{
		if(OpenGL::HasVaoSupport())
			glBindVertexArray(vao);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glEnableVertexAttribArray(attribute);
		glVertexAttribPointer(attribute, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), nullptr);
	}

	void Detach(GLint attribute)
	{
		glDisableVertexAttribArray(attribute);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		if(OpenGL::HasVaoSupport())
			glBindVertexArray(0);
		glUseProgram(0);
	}
}



bool Rift::IsAvailable(PlayerInfo &player)
{
	return Home() && player.GetSystem() && (!IsThere(player) || Origin(player));
}



bool Rift::IsThere(PlayerInfo &player)
{
	return Home() && player.GetSystem() == Home();
}



string Rift::WhyNot(PlayerInfo &player, const Engine &engine)
{
	const shared_ptr<Ship> flagship = player.FlagshipPtr();
	if(!flagship || player.GetPlanet() || flagship->GetSystem() != player.GetSystem())
		return "Not now.";
	if(flagship->IsDisabled() || flagship->IsDestroyed())
		return "Your ship is disabled.";
	if(flagship->IsHyperspacing() || flagship->IsEnteringHyperspace() || flagship->Zoom() < 1.)
		return "Not now.";
	for(const shared_ptr<Ship> &ship : engine.Ships())
		if(ship->GetSystem() == flagship->GetSystem() && !ship->IsYours() && !ship->IsDisabled() && !ship->IsDestroyed()
				&& ship->GetGovernment()->IsEnemy() && ship->Position().Distance(flagship->Position()) < NEAR)
			return "Enemies are too close.";
	return {};
}



vector<shared_ptr<Ship>> Rift::Fleet(PlayerInfo &player)
{
	vector<shared_ptr<Ship>> fleet;
	const shared_ptr<Ship> flagship = player.FlagshipPtr();
	if(!flagship)
		return fleet;
	fleet.push_back(flagship);
	for(const shared_ptr<Ship> &ship : player.Ships())
		if(ship != flagship && !ship->IsParked() && !ship->IsDisabled() && !ship->IsDestroyed()
				&& ship->GetSystem() == flagship->GetSystem() && !ship->GetPlanet() && !ship->IsHyperspacing())
			fleet.push_back(ship);
	return fleet;
}



vector<Point> Rift::Formation(const vector<shared_ptr<Ship>> &fleet, const Point &center, const Point &forward)
{
	// The flagship is in front, and the others are behind it to both sides, in rows.
	vector<Point> places;
	const Point side(-forward.Y(), forward.X());
	double gap = 90.;
	for(const shared_ptr<Ship> &ship : fleet)
		gap = max(gap, 1.5 * ship->Radius());
	gap = min(gap, 420.);
	for(size_t i = 0; i < fleet.size(); ++i)
	{
		const int row = (i + 1) / 2;
		const double out = !i ? 0. : (i % 2 ? 1. : -1.) * (1 + (row - 1) % 5);
		places.push_back(center + side * (out * gap) - forward * (!i ? 0. : gap * (.6 + .5 * ((row - 1) % 5) + (row - 1) / 5 * 1.2)));
	}
	return places;
}



void Rift::Travel(PlayerInfo &player, Engine &engine, double distance)
{
	const vector<shared_ptr<Ship>> fleet = Fleet(player);
	if(fleet.empty() || !IsAvailable(player))
		return;

	const System *system = nullptr;
	Point center;
	Point forward = fleet.front()->Facing().Unit();
	const bool isBack = IsThere(player);
	if(isBack)
	{
		system = Origin(player);
		if(player.Conditions().Get(ORIGIN + system->TrueName()))
			center = Point(player.Conditions().Get(ORIGIN_X), player.Conditions().Get(ORIGIN_Y));
	}
	else
	{
		system = Home();
		for(const auto &it : GameData::Systems())
			if(player.Conditions().Get(ORIGIN + it.second.TrueName()))
				player.Conditions().Set(ORIGIN + it.second.TrueName(), 0);
		player.Conditions().Set(ORIGIN + player.GetSystem()->TrueName(), 1);
		player.Conditions().Set(ORIGIN_X, llround(fleet.front()->Position().X()));
		player.Conditions().Set(ORIGIN_Y, llround(fleet.front()->Position().Y()));
		// They come out below the station, on the way to it.
		forward = Point(.42, -.91).Unit();
		center = Beacon()->Position() - forward * (distance * Beacon()->Radius());
	}

	player.TravelPlan().clear();
	const vector<Point> places = Formation(fleet, center, forward);
	for(size_t i = 0; i < fleet.size(); ++i)
	{
		Ship &ship = *fleet[i];
		ship.SetTargetShip(nullptr);
		ship.SetTargetSystem(nullptr);
		ship.SetTargetStellar(nullptr);
		ship.SetTargetAsteroid(nullptr);
		ship.SetTargetFlotsam(nullptr);
		ship.SetSystem(system);
		ship.SetPosition(places[i]);
		ship.SetVelocity(Point());
		ship.SetFacing(Angle(forward));
	}
	if(!isBack)
		fleet.front()->SetTargetStellar(Beacon());
	engine.Arrive(*system, isBack);
}



void RiftPanel::Init()
{
	shader = GameData::Shaders().Get("rift");
	if(!shader->Object())
	{
		shader = nullptr;
		return;
	}
	vertI = shader->Attrib("vert");
	scaleI = shader->Uniform("scale");
	riftI = shader->Uniform("rift");
	forwardI = shader->Uniform("forward");
	sizeI = shader->Uniform("size");
	openI = shader->Uniform("open");
	grayI = shader->Uniform("gray");
	darkI = shader->Uniform("dark");
	partI = shader->Uniform("part");
	timeI = shader->Uniform("time");
	sceneI = shader->Uniform("scene");
	flashI = shader->Uniform("flash");

	if(OpenGL::HasVaoSupport())
		glGenVertexArrays(1, &vao);
	glGenBuffers(1, &vbo);
	glBindBuffer(GL_ARRAY_BUFFER, vbo);
	const GLfloat vertices[] = {-1.f, -1.f, -1.f, 1.f, 1.f, -1.f, 1.f, 1.f};
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	glGenTextures(1, &sceneTexture);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
}



RiftPanel::RiftPanel(PlayerInfo &player, Engine &engine)
	: player(player), engine(engine)
{
	SetInterruptible(false);
}



RiftPanel::~RiftPanel()
{
	engine.Wait();
	engine.SetStopped(false);
}



// Prepare the next part of the journey. The ships are where they should be before it.
void RiftPanel::Begin(Stage next)
{
	stage = next;
	begin = chrono::steady_clock::now();
	time = 0.;
	sounds = 0;
	if(stage == Stage::DARK)
	{
		engine.Wait();
		Rift::Travel(player, engine);
		Audio::Play(Audio::Get("rift/dark"), SoundCategory::JUMP);
		return;
	}
	fleet = Rift::Fleet(player);
	starts.clear();
	ends.clear();
	facings.clear();
	if(fleet.empty())
		return;
	zoom = engine.ViewZoom();
	center = fleet.front()->Position();
	forward = fleet.front()->Facing().Unit();
	size = 0.;
	for(const shared_ptr<Ship> &ship : fleet)
	{
		starts.push_back(ship->Position());
		facings.push_back(ship->Facing().Unit());
		size = max(size, ship->Radius());
	}
	ends = starts;
	const double view = .5 * min(Screen::Width(), Screen::Height()) / zoom;
	// The rift is as large as the largest ship needs. A ship is hardly ever wider than its radius to both sides.
	size = max(90., size * 1.5);
	// It opens in front of the ship, or behind it, and still on the screen.
	const double reach = min(max(view * (stage == Stage::LEAVE ? .62 : .72), fleet.front()->Radius() + .4 * size), view * .95);
	rift = center + forward * (stage == Stage::LEAVE ? reach : -reach);
}



double RiftPanel::StageLength() const
{
	const double all = Gap(fleet.size()) * (fleet.size() - 1.);
	if(stage == Stage::LEAVE)
		return FREEZE + OPEN + all + DIVE + SHUT + 1.7;
	if(stage == Stage::DARK)
		return DARKNESS;
	return max(OPEN + all + EMERGE + .3, OPEN + all + EMERGE * .45 + CLOSING * .72 + 2.);
}



double RiftPanel::Openness() const
{
	const double all = Gap(fleet.size()) * (fleet.size() - 1.);
	if(stage == Stage::LEAVE)
	{
		const double end = FREEZE + OPEN + all + DIVE;
		return Smooth((time - FREEZE) / OPEN) * (1. - Smooth((time - end) / SHUT));
	}
	return Smooth(time / OPEN) * (1. - Smooth((time - OPEN - all - EMERGE * .45) / CLOSING));
}



RiftPanel::Pose RiftPanel::PoseOf(size_t index) const
{
	Pose pose;
	const double begins = (stage == Stage::LEAVE ? FREEZE + OPEN * .8 : OPEN * .85) + Gap(fleet.size()) * index;
	const double length = max(size, fleet[index]->Radius()) + 40.;
	if(stage == Stage::LEAVE)
	{
		// Turn to the rift, and fly into it faster and faster.
		const double part = clamp((time - begins) / DIVE, 0., 1.);
		const double way = part * part * part;
		const Point end = rift + forward * length;
		const Point turn = rift - forward * (length * 1.1);
		const Point from = starts[index];
		// A curve that ends in the direction of the rift.
		pose.position = from * ((1. - way) * (1. - way)) + turn * (2. * way * (1. - way)) + end * (way * way);
		if(!index)
			pose.position = from + (end - from) * way;
		Point heading = (turn - from) * (1. - way) + (end - turn) * way;
		const double facing = Smooth(part * 2.2);
		pose.forward = (facings[index] * (1. - facing) + (heading ? heading.Unit() : forward) * facing);
		pose.forward = pose.forward ? pose.forward.Unit() : forward;
		pose.isVisible = part < 1.;
		return pose;
	}
	// Shoot out of the rift, and slow down.
	const double part = (time - begins) / EMERGE;
	pose.isVisible = part > 0.;
	const double left = pow(1. - clamp(part, 0., 1.), 3.2);
	const Point from = rift - forward * length;
	// All of them leave the rift in its middle.
	const double spread = Smooth((part - .08) * 2.2);
	const Point line = from + forward * ((ends[index] - from).Dot(forward) * (1. - left));
	const Point side(-forward.Y(), forward.X());
	pose.position = line + side * ((ends[index] - from).Dot(side) * spread);
	pose.forward = forward;
	// Only the ships that arrive at the station burn like this. On the way back they just fly out.
	pose.flame = part <= 0. || !Rift::IsThere(player) ? 0. : pow(max(0., 1. - part), .8);
	return pose;
}



Point RiftPanel::ToScreen(const Point &position) const
{
	return (position - center) * zoom;
}



void RiftPanel::Step()
{
	if(!step++)
	{
		// From now on this panel draws the fleet, so the engine does not.
		engine.Wait();
		engine.SetStopped(true);
		Begin(Stage::LEAVE);
		Audio::Play(Audio::Get("rift/stop"), SoundCategory::JUMP);
	}
	time = chrono::duration<double>(chrono::steady_clock::now() - begin).count();
	// A slow frame does not make anything jump.
	const auto once = [this](int index, double when, const string &name) -> void {
		if(time >= when && !(sounds & (1 << index)))
		{
			sounds |= 1 << index;
			Audio::Play(Audio::Get(name), SoundCategory::JUMP);
		}
	};
	const double all = Gap(fleet.size()) * (fleet.size() - 1.);
	if(stage == Stage::LEAVE)
	{
		once(0, FREEZE, "rift/open");
		once(1, FREEZE + OPEN * .8 + DIVE * .7, "rift/dive");
		once(2, FREEZE + OPEN + all + DIVE, "rift/shut");
	}
	else if(stage == Stage::ARRIVE)
	{
		once(0, 0., "rift/open");
		once(1, OPEN * .85, "rift/burst");
		once(2, OPEN + all + EMERGE * .45, "rift/shut");
	}
	if(time < StageLength())
		return;
	if(stage == Stage::LEAVE)
		Begin(Stage::DARK);
	else if(stage == Stage::DARK)
		Begin(Stage::ARRIVE);
	else
		GetUI().Pop(this);
}



void RiftPanel::Draw()
{
	if(!shader || fleet.empty())
		return;
	if(stage == Stage::DARK)
	{
		glClearColor(0.f, 0.f, 0.f, 1.f);
		glClear(GL_COLOR_BUFFER_BIT);
		return;
	}
	// The game has drawn everything that stands still. Take that picture, and draw it in another way.
	GLint view[4];
	glGetIntegerv(GL_VIEWPORT, view);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, view[0], view[1], view[2], view[3], 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	DrawScene(0.f);
	DrawShips();
	// What is on the other side of the rift is not here.
	DrawScene(stage == Stage::LEAVE ? 1.f : -1.f);
	// The golden light of the rift falls on everything.
	if(Flash() > 0.)
		DrawScene(2.f);
}



void RiftPanel::DrawScene(float part)
{
	const bool isLeaving = stage == Stage::LEAVE;
	const double length = StageLength();
	double gray = isLeaving ? Smooth(time / FREEZE) : Rift::IsThere(player) ? 0. : 1. - Smooth((time - length + .7) / .6);
	double dark = isLeaving ? Smooth((time - length + 1.5) / 1.4) : 1. - Smooth(time / .7);
	const Point at = ToScreen(rift);

	glUseProgram(shader->Object());
	Attach(vertI);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glUniform1i(sceneI, 0);
	glUniform2f(scaleI, .5f * Screen::Width(), .5f * Screen::Height());
	glUniform2f(riftI, at.X(), at.Y());
	glUniform2f(forwardI, forward.X(), forward.Y());
	glUniform1f(sizeI, size * zoom);
	glUniform1f(openI, Openness());
	glUniform1f(grayI, gray);
	glUniform1f(darkI, dark);
	glUniform1f(partI, part);
	glUniform1f(flashI, Flash());
	glUniform1f(timeI, fmod(time, 1000.));
	if(part)
		glEnable(GL_BLEND);
	else
		glDisable(GL_BLEND);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glEnable(GL_BLEND);
	glBindTexture(GL_TEXTURE_2D, 0);
	Detach(vertI);
}



void RiftPanel::DrawShips()
{
	const double dark = stage == Stage::LEAVE ? Smooth((time - StageLength() + 1.5) / 1.4) : 0.;
	if(dark >= 1.)
		return;
	DrawList list;
	list.Clear(step, zoom);
	list.SetCenter(center);
	vector<Visual> visuals;
	for(size_t i = fleet.size(); i--; )
	{
		const Pose pose = PoseOf(i);
		if(!pose.isVisible)
			continue;
		fleet[i]->SetPosition(pose.position);
		fleet[i]->SetFacing(Angle(pose.forward));
		if(pose.flame > .01)
			AddFlames(*fleet[i], pose.flame, list);
		fleet[i]->Draw(list, visuals);
	}
	list.Draw();
	for(size_t i = 0; i < fleet.size(); ++i)
	{
		// Afterwards every ship is where it was, or where it belongs.
		fleet[i]->SetPosition(ends[i]);
		fleet[i]->SetFacing(Angle(facings[i]));
	}
}



// The engines burn with everything they have, in their own colors.
void RiftPanel::AddFlames(const Ship &ship, double flame, DrawList &list) const
{
	const double flicker = .94 + .06 * sin(step * 1.9 + ship.Radius());
	const Point scale(.75 + .75 * flame, (1. + 8.5 * pow(flame, .85)) * flicker);
	for(const Ship::EnginePoint &point : ship.EnginePoints())
		for(const auto &[flare, count] : ship.Attributes().FlareSprites())
			for(int i = 0; i < min(count, 3); ++i)
			{
				const Body body(flare, ship.Position() + ship.Facing().Rotate(point), Point(),
					ship.Facing() + point.facing, point.zoom, scale);
				list.Add(body);
			}
}



// How bright the golden light is: it flares up when the rift opens, and when it closes.
double RiftPanel::Flash() const
{
	const double all = Gap(fleet.size()) * (fleet.size() - 1.);
	const double opens = stage == Stage::LEAVE ? FREEZE + .30 : .30;
	const double shuts = stage == Stage::LEAVE ? FREEZE + OPEN + all + DIVE + SHUT * .55
		: OPEN + all + EMERGE * .45 + CLOSING * .72;
	const auto burst = [this](double when, double length) -> double {
		if(time < when)
			return Smooth((time - when + .16) / .16) * (time > when - .16);
		return pow(max(0., 1. - (time - when) / length), 1.35);
	};
	return max(burst(opens, 1.5), burst(shuts, 1.9));
}



void RiftPanel::Skip()
{
	// Whoever has seen it often enough does not have to wait.
	if(time < .5)
		return;
	if(stage == Stage::LEAVE)
		Begin(Stage::DARK);
	else if(stage == Stage::DARK)
		Begin(Stage::ARRIVE);
	else
		GetUI().Pop(this);
}



bool RiftPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(isNewPress && (key == SDLK_SPACE || key == SDLK_RETURN || key == SDLK_ESCAPE || key == SDLK_AC_BACK))
		Skip();
	return true;
}



bool RiftPanel::Click(int x, int y, MouseButton button, int clicks)
{
	Skip();
	return true;
}



bool RiftPanel::FingerDown(int x, int y, int fid)
{
	Skip();
	return true;
}
