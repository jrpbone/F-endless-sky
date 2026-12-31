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
#include "Rectangle.h"
#include "Command.h"
#include "Color.h"
#include "shader/FillShader.h"
#include "text/FontSet.h"
#include "text/Font.h"
#include "Government.h"
#include "Helm.h"
#include "opengl.h"
#include "Planet.h"
#include "PlayerInfo.h"
#include "Preferences.h"
#include "Screen.h"
#include "shader/Shader.h"
#include "shader/SpriteShader.h"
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
	constexpr double DIVE = 1.35;
	constexpr double SHUT = .45;
	constexpr double DARKNESS = 2.4;
	constexpr double EMERGE = 3.4;
	constexpr double CLOSING = 1.1;

	double Smooth(double value)
	{
		value = clamp(value, 0., 1.);
		return value * value * (3. - 2. * value);
	}

	// The rifts open one after the other. Many ships have to hurry, or it takes forever.
	double Wave(size_t count, double each, double most)
	{
		return count < 2 ? 0. : min(each * (count - 1), most);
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

	// It is there at once, and fades slowly.
	double Flare(double since, double length)
	{
		if(since < 0.)
			return since > -.16 ? Smooth((since + .16) / .16) : 0.;
		return pow(max(0., 1. - since / length), 1.35);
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
	GLint seedI;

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



const Planet *Rift::Station()
{
	return Beacon() ? Beacon()->GetPlanet() : nullptr;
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



vector<Point> Rift::Formation(const vector<shared_ptr<Ship>> &fleet, const Point &center, const Point &forward, bool isAhead)
{
	// The flagship is in front, and the others are beside it, a little behind, so that every rift has its room.
	vector<Point> places;
	const Point side(-forward.Y(), forward.X());
	double gap = 120.;
	for(const shared_ptr<Ship> &ship : fleet)
		gap = max(gap, 2.7 * ship->Radius());
	gap = min(gap, 460.);
	for(size_t i = 0; i < fleet.size(); ++i)
	{
		const int number = (i + 1) / 2 - 1;
		const int place = number % 5;
		const int row = number / 5;
		const double out = !i ? 0. : (i % 2 ? 1. : -1.) * (place + 1);
		// Whoever looks out of the windows of the flagship wants to see them come.
		if(isAhead && i)
			places.push_back(center + side * (out * gap * 1.15) + forward * (520. + gap * (.9 + .55 * place + 1.6 * row)));
		else
			places.push_back(center + side * (out * gap) - forward * (!i ? 0. : gap * (.30 + .20 * place + 1.25 * row)));
	}
	return places;
}



bool Rift::CanReach(const PlayerInfo &player, const System *system)
{
	return system && system->IsValid() && !system->Inaccessible() && system != Home()
		&& (player.HasVisited(*system) || player.Conditions().Get(ORIGIN + system->TrueName()));
}



const System *Rift::CameFrom(PlayerInfo &player)
{
	return Origin(player);
}



void Rift::Travel(PlayerInfo &player, Engine &engine, const System *to, bool isSeenFromDeck)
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
		system = CanReach(player, to) ? to : Origin(player);
		// Somewhere else, they come out near a place where he can land.
		center = Point(700., 500.);
		for(const StellarObject &object : system->Objects())
			if(object.HasValidPlanet() && object.GetPlanet()->IsInhabited() && !object.GetPlanet()->IsWormhole())
			{
				const Point out = object.Position() ? object.Position().Unit() : Point(1., 0.);
				center = object.Position() + out * (object.Radius() + 500.);
				break;
			}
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
		center = Beacon()->Position() - forward * ((isSeenFromDeck ? 3.4 : .92) * Beacon()->Radius());
		// From the deck, the station is as large as it really is.
		if(isSeenFromDeck && Helm::WallRadius() > 0.)
			center = Beacon()->Position() - forward * max(3.4 * Beacon()->Radius(), Helm::WallRadius() * 1.5 + 900.);
	}

	player.TravelPlan().clear();
	const vector<Point> places = Formation(fleet, center, forward, isSeenFromDeck);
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



RiftMapPanel::RiftMapPanel(PlayerInfo &player, Engine &engine)
	: MapPanel(player, SHOW_REPUTATION, Rift::CameFrom(player)), engine(engine)
{
	isSimplified = true;
	if(Rift::CameFrom(player))
	{
		Select(Rift::CameFrom(player));
		CenterOnSystem(selectedSystem, true);
	}
}



void RiftMapPanel::Draw()
{
	MapPanel::Draw();
	const Font &title = FontSet::Get(18);
	const Font &font = FontSet::Get(14);
	const Color &bright = *GameData::Colors().Get("bright");
	const Color &medium = *GameData::Colors().Get("medium");
	const double width = min(560., Screen::Width() - 20.);
	const Point middle(0., Screen::Bottom() - 62.);
	FillShader::Fill(middle, Point(width, 104.), Color(.02f, .04f, .09f, .92f));
	FillShader::Fill(middle - Point(0., 52.), Point(width, 1.), Color(.42f, .30f, .85f, 1.f));

	const bool isPossible = Rift::CanReach(player, selectedSystem);
	const string name = isPossible ? selectedSystem->DisplayName() : "Where to?";
	title.Draw(name, middle - Point(.5 * title.Width(name), 44.), bright);
	const string text = isWrong ? "You have not been there yet." : !isPossible ? "Choose a system that you have visited."
		: selectedSystem == Rift::CameFrom(player) ? "This is where you came from." : "The rift can take you there.";
	font.Draw(text, middle - Point(.5 * font.Width(text), 20.), medium);

	const Point size(.5 * width - 18., 44.);
	const auto button = [&](const Point &at, const string &label, bool isMain, bool isActive, function<void()> press) -> void {
		const Color back = isMain && isActive ? Color(.36f, .16f, .78f, 1.f) : Color(.12f, .16f, .24f, 1.f);
		FillShader::Fill(at, size, back);
		title.Draw(label, at - Point(.5 * title.Width(label), .5 * title.Height()), isActive ? bright : *GameData::Colors().Get("dim"));
		if(isActive)
			AddZone(Rectangle(at, size), std::move(press));
	};
	button(middle + Point(-.25 * width, 25.), "Stay here", false, true, [this]() { GetUI().Pop(this); });
	button(middle + Point(.25 * width, 25.), "Open the rift", true, isPossible, [this]() { Go(); });
}



bool RiftMapPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(key == SDLK_RETURN || key == SDLK_KP_ENTER)
		Go();
	else if(key == SDLK_ESCAPE || key == SDLK_AC_BACK || key == 'd' || command.Has(Command::MAP))
		GetUI().Pop(this);
	else if(key == SDLK_PLUS || key == SDLK_KP_PLUS || key == SDLK_EQUALS || key == SDLK_MINUS || key == SDLK_KP_MINUS)
		return MapPanel::KeyDown(key, mod, command, isNewPress);
	// Nothing here opens the other maps.
	return true;
}



bool RiftMapPanel::Click(int x, int y, MouseButton button, int clicks)
{
	if(button != MouseButton::LEFT)
		return false;
	Choose(ClickedSystem(x, y));
	return true;
}



void RiftMapPanel::Choose(const System *system)
{
	if(!system || system == &playerSystem)
		return;
	isWrong = !Rift::CanReach(player, system);
	if(!isWrong)
		Select(system);
}



void RiftMapPanel::Go()
{
	if(!Rift::CanReach(player, selectedSystem))
		return;
	const System *system = selectedSystem;
	engine.Wait();
	if(Rift::WhyNot(player, engine).empty())
		GetUI().Push(new RiftPanel(player, engine, system));
	GetUI().Pop(this);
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
	seedI = shader->Uniform("seed");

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



RiftPanel::RiftPanel(PlayerInfo &player, Engine &engine, const System *to)
	: player(player), engine(engine), to(to)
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
		Rift::Travel(player, engine, to);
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
	rifts.clear();
	sizes.clear();
	headings.clear();
	const double view = .5 * min(Screen::Width(), Screen::Height()) / zoom;
	for(const shared_ptr<Ship> &ship : fleet)
	{
		const double radius = ship->Radius();
		starts.push_back(ship->Position());
		facings.push_back(ship->Facing().Unit());
		// A ship is hardly ever wider than its radius to both sides.
		sizes.push_back(max(55., radius * 1.35));
		// It opens in front of the ship, or behind it.
		const double reach = stage == Stage::LEAVE ? radius + .4 * sizes.back() + 25.
			: min(max(radius * 1.6 + .5 * sizes.back() + 40., view * .5), radius * 3.5 + 60.);
		rifts.push_back(starts.back() + facings.back() * (stage == Stage::LEAVE ? reach : -reach));
	}
	ends = starts;
	if(stage != Stage::LEAVE)
	{
		headings = facings;
		// Look from far enough away to see all of them come. The game goes back to its own view afterwards.
		double fit = 1.;
		for(size_t i = 0; i < fleet.size(); ++i)
			for(const Point &point : {rifts[i] - center, ends[i] - center})
				fit = min({fit, .47 * Screen::Width() / (zoom * (fabs(point.X()) + sizes[i])),
					.47 * Screen::Height() / (zoom * (fabs(point.Y()) + sizes[i]))});
		zoom *= max(fit, .3);
		engine.Wait();
		// This also draws what has been loaded meanwhile.
		engine.SetViewZoom(zoom);
		return;
	}
	// Ships that are close together get rifts that are not: push them apart, and fly there.
	for(int round = 0; round < 40; ++round)
	{
		bool isDone = true;
		for(size_t i = 0; i < rifts.size(); ++i)
			for(size_t j = i + 1; j < rifts.size(); ++j)
			{
				Point away = rifts[j] - rifts[i];
				const double wanted = 1.02 * (sizes[i] + sizes[j]);
				const double length = away.Length();
				if(length >= wanted)
					continue;
				isDone = false;
				away = length > 1. ? away / length : Angle(i * 77. + j * 31.).Unit();
				// His own stays where he sees it.
				const double push = (wanted - length) * .55;
				if(i)
					rifts[i] -= away * push * .5;
				rifts[j] += away * push * (i ? .5 : 1.);
			}
		if(isDone)
			break;
	}
	for(size_t i = 0; i < rifts.size(); ++i)
	{
		// Too close to fly through it: a little farther.
		const Point way = rifts[i] - starts[i];
		const double least = fleet[i]->Radius() * .9 + .35 * sizes[i];
		headings.push_back(way.Length() > 1. ? way.Unit() : facings[i]);
		if(way.Length() < least)
			rifts[i] = starts[i] + headings[i] * least;
	}
}



double RiftPanel::StageLength() const
{
	if(stage == Stage::DARK)
		return DARKNESS;
	return ShutsAt() + (stage == Stage::LEAVE ? SHUT + 1.7 : CLOSING * .72 + 2.);
}



double RiftPanel::OpensAt(size_t index) const
{
	const double begins = stage == Stage::LEAVE ? FREEZE : 0.;
	if(!index)
		return begins;
	// First his own, then all the others in a quick wave.
	const double part = fleet.size() < 3 ? 0. : (index - 1.) / (fleet.size() - 2.);
	return stage == Stage::LEAVE ? begins + .45 + Wave(fleet.size(), .16, 1.1) * part
		: OPEN * .85 + .75 + Wave(fleet.size(), .22, 1.7) * part;
}



double RiftPanel::StartsAt(size_t index) const
{
	// They fly in together, and they come out as soon as they can.
	if(stage == Stage::LEAVE)
		return OpensAt(fleet.size() - 1) + OPEN * .75 + (index % 5) * .05;
	return OpensAt(index) + OPEN * (index ? .5 : .85);
}



double RiftPanel::ShutsAt() const
{
	double last = 0.;
	for(size_t i = 0; i < fleet.size(); ++i)
		last = max(last, StartsAt(i));
	return last + (stage == Stage::LEAVE ? DIVE : EMERGE * .45);
}



double RiftPanel::Openness(size_t index) const
{
	const double speed = index ? .7 : 1.;
	return Smooth((time - OpensAt(index)) / (OPEN * speed))
		* (1. - Smooth((time - ShutsAt()) / (stage == Stage::LEAVE ? SHUT : CLOSING)));
}



RiftPanel::Pose RiftPanel::PoseOf(size_t index) const
{
	Pose pose;
	const Point &forward = headings[index];
	const double length = fleet[index]->Radius() * 1.2 + 20.;
	pose.forward = forward;
	if(stage == Stage::LEAVE)
	{
		// Straight ahead into the rift, faster and faster.
		const double part = clamp((time - StartsAt(index)) / DIVE, 0., 1.);
		const Point way = rifts[index] + forward * length - starts[index];
		pose.position = starts[index] + way * (part * part * part);
		// He turns to it while it opens.
		const double turn = Smooth((time - OpensAt(index)) / (StartsAt(index) + .35 * DIVE - OpensAt(index)));
		const double angle = Angle(facings[index]).Degrees();
		pose.forward = Angle(angle + turn * (Angle(forward) - Angle(facings[index])).Degrees()).Unit();
		pose.isVisible = part < 1.;
		return pose;
	}
	// Shoot out of the rift, and slow down.
	const double part = (time - StartsAt(index)) / EMERGE;
	pose.isVisible = part > 0.;
	const double left = pow(1. - clamp(part, 0., 1.), 3.2);
	const Point from = rifts[index] - forward * length;
	pose.position = from + (ends[index] - from) * (1. - left);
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
	if(stage == Stage::LEAVE)
	{
		once(0, FREEZE, "rift/open");
		once(1, StartsAt(0) + DIVE * .55, "rift/dive");
		once(2, ShutsAt(), "rift/shut");
	}
	else if(stage == Stage::ARRIVE)
	{
		once(0, 0., "rift/open");
		once(1, StartsAt(0), "rift/burst");
		if(fleet.size() > 1)
		{
			once(3, OpensAt(1), "rift/open");
			once(4, StartsAt(1), "rift/burst");
		}
		once(2, ShutsAt(), "rift/shut");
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
	DrawScene();
	DrawRifts();
	DrawShips();
	// The golden light of the rifts falls on everything.
	if(Flash() > 0.)
		DrawFlash();
}



// What is the same for everything that this shader draws.
void RiftPanel::Bind(float part) const
{
	const double length = StageLength();
	const bool isLeaving = stage == Stage::LEAVE;
	const double gray = isLeaving ? Smooth(time / FREEZE)
		: Rift::IsThere(player) ? 0. : 1. - Smooth((time - length + .7) / .6);
	const double dark = isLeaving ? Smooth((time - length + 1.5) / 1.4) : 1. - Smooth(time / .7);
	glUseProgram(shader->Object());
	Attach(vertI);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, sceneTexture);
	glUniform1i(sceneI, 0);
	glUniform2f(scaleI, .5f * Screen::Width(), .5f * Screen::Height());
	glUniform1f(grayI, gray);
	glUniform1f(darkI, dark);
	glUniform1f(partI, part);
	glUniform1f(timeI, fmod(time, 1000.));
}



void RiftPanel::DrawScene()
{
	Bind(0.f);
	glUniform2f(riftI, 0.f, 0.f);
	glUniform1f(sizeI, 140.f);
	glDisable(GL_BLEND);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glEnable(GL_BLEND);
	glBindTexture(GL_TEXTURE_2D, 0);
	Detach(vertI);
}



void RiftPanel::DrawRifts()
{
	Bind(1.f);
	const Point half(.5 * Screen::Width(), .5 * Screen::Height());
	for(size_t i = fleet.size(); i--; )
	{
		const double open = Openness(i);
		const Point at = ToScreen(rifts[i]);
		const double around = sizes[i] * zoom * 2.;
		// Do not waste time on what nobody sees.
		if(open <= 0. || fabs(at.X()) > half.X() + around || fabs(at.Y()) > half.Y() + around)
			continue;
		glUniform2f(riftI, at.X(), at.Y());
		glUniform2f(forwardI, headings[i].X(), headings[i].Y());
		glUniform1f(sizeI, sizes[i] * zoom);
		glUniform1f(openI, open);
		glUniform1f(flashI, Burst(i));
		glUniform1f(seedI, i * 7.31f);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	}
	glBindTexture(GL_TEXTURE_2D, 0);
	Detach(vertI);
}



void RiftPanel::DrawFlash()
{
	Bind(2.f);
	const Point at = ToScreen(rifts.front());
	glUniform2f(riftI, at.X(), at.Y());
	glUniform1f(sizeI, max(90., sizes.front() * zoom * 1.1));
	glUniform1f(flashI, Flash());
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glBindTexture(GL_TEXTURE_2D, 0);
	Detach(vertI);
}



void RiftPanel::DrawShips()
{
	const double dark = stage == Stage::LEAVE ? Smooth((time - StageLength() + 1.5) / 1.4) : 0.;
	if(dark >= 1.)
		return;
	vector<Visual> visuals;
	for(size_t i = fleet.size(); i--; )
	{
		const Pose pose = PoseOf(i);
		if(!pose.isVisible)
			continue;
		fleet[i]->SetPosition(pose.position);
		fleet[i]->SetFacing(Angle(pose.forward));
		DrawList list;
		list.Clear(step, zoom);
		list.SetCenter(center);
		if(pose.flame > .01)
			AddFlames(*fleet[i], pose.flame, list);
		fleet[i]->Draw(list, visuals);
		// The part of the ship that is on the other side of its rift is not here.
		SpriteShader::SetEdge(ToScreen(rifts[i]), headings[i] * (stage == Stage::LEAVE ? 1. : -1.));
		list.Draw();
	}
	SpriteShader::SetEdge();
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



// How bright the golden light is: it flares up over everything when the first rift opens, and when they close.
double RiftPanel::Flash() const
{
	return max(Flare(time - OpensAt(0) - .30, 1.5), Flare(time - ShutsAt() - (stage == Stage::LEAVE ? SHUT * .55 : CLOSING * .72), 1.9));
}



// Every other rift only lights up what is around it.
double RiftPanel::Burst(size_t index) const
{
	return Flare(time - OpensAt(index) - .22, 1.1);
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
