/* EscortDisplay.cpp
Copyright (c) 2015 by Michael Zahniser

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#include "EscortDisplay.h"

#include "Color.h"
#include "GameData.h"
#include "Government.h"
#include "Information.h"
#include "Interface.h"
#include "Point.h"
#include "Rectangle.h"
#include "Ship.h"
#include "shader/FillShader.h"
#include "image/Sprite.h"
#include "System.h"

#include <algorithm>
#include <set>

using namespace std;



void EscortDisplay::Clear()
{
	icons.clear();

	element = GameData::Interfaces().Get("escort element");
	basicHeight = element->GetValue("basic height");
	systemLabelHeight = element->GetValue("system label height");
}



void EscortDisplay::Add(const shared_ptr<Ship> &ship, bool isHere, bool systemNameKnown, bool fleetIsJumping,
	bool isSelected)
{
	icons.emplace_back(ship, isHere, systemNameKnown, fleetIsJumping, isSelected, basicHeight, systemLabelHeight);
}



// Draw the escorts in a single column. The list grows upward from the bottom of
// the given box. If it is taller than the box, it can be scrolled.
void EscortDisplay::Draw(const Rectangle &bounds) const
{
	const double width = element->GetValue("width");

	MergeStacks();
	icons.sort();
	stacks.clear();
	zones.clear();
	area = Rectangle();
	if(icons.empty())
	{
		scroll = maxScroll = 0.;
		return;
	}

	double total = 0.;
	for(const Icon &escort : icons)
		if(escort.sprite)
			total += escort.Height();
	const double visible = min(total, bounds.Height());
	maxScroll = max(0., total - visible);
	scroll = max(0., min(maxScroll, scroll));
	const double top = bounds.Bottom() - visible;
	area = Rectangle::WithCorners(Point(bounds.Left(), top), bounds.BottomRight());
	static const Set<Color> &colors = GameData::Colors();

	const Color &disabledColor = *colors.Get("escort disabled");
	const Color &elsewhereColor = *colors.Get("escort elsewhere");
	const Color &cannotJumpColor = *colors.Get("escort blocked");
	const Color &notReadyToJumpColor = *colors.Get("escort not ready");
	const Color &hereColor = *colors.Get("escort present");
	const Color &hostileColor = *colors.Get("escort hostile");

	// Only whole icons are drawn, so the list always moves by complete rows.
	double position = -scroll;
	// Top left corner of the current escort icon.
	Point corner(bounds.Left(), top);
	bool isFirst = true;
	for(const Icon &escort : icons)
	{
		if(!escort.sprite)
			continue;

		const double y = position;
		position += escort.Height();
		if(y < -.5 * escort.Height())
			continue;
		// Show only as many escorts as there is room for on screen.
		if(!isFirst && corner.Y() + escort.Height() > bounds.Bottom() + .5)
			break;
		isFirst = false;

		Information info;

		// Draw the system name for any escort not in the current system.
		if(!escort.system.empty())
		{
			info.SetCondition("other system");
			info.SetString("system", escort.system);
		}

		Color color;
		if(escort.isDisabled)
			color = disabledColor;
		else if(escort.isHostile)
			color = hostileColor;
		else if(!escort.isHere)
			color = elsewhereColor;
		else if(escort.cannotJump)
			color = cannotJumpColor;
		else if(escort.notReadyToJump)
			color = notReadyToJumpColor;
		else
			color = hereColor;

		// Draw the selection pointer
		if(escort.isSelected)
			info.SetCondition("selected");

		// Figure out what scale should be applied to the ship sprite.
		info.SetSprite("icon", escort.sprite);
		info.SetOutlineColor(color);
		zones.push_back(Rectangle::FromCorner(corner, Point(bounds.Width(), escort.Height())));
		stacks.push_back(escort.ships);
		// Draw the number of ships in this stack.
		if(escort.ships.size() > 1)
		{
			info.SetCondition("multiple");
			info.SetString("count", to_string(escort.ships.size()));
		}

		// Draw the status bars.
		for(int i = 0; i < 5; ++i)
		{
			static const string levels[5][2] = {
				{"shields high", "shields low"},
				{"hull high", "hull low"},
				{"energy high", "energy low"},
				{"heat high", "heat low"},
				{"fuel high", "fuel low"}
			};
			info.SetBar(levels[i][0], escort.high[i]);
			info.SetBar(levels[i][1], escort.low[i]);
		}

		const Point dimensions(width, escort.Height());
		const Point center(corner + dimensions / 2.);

		info.SetRegion(Rectangle(center, dimensions));

		element->Draw(info);

		corner.Y() += escort.Height();
	}

	// Show which part of the list this is.
	if(maxScroll > 0.)
	{
		const Color &dim = *colors.Get("dim");
		const Color &bright = *colors.Get("medium");
		const double x = bounds.Left() + 2.;
		const double length = max(24., visible * visible / total);
		const double offset = (visible - length) * scroll / maxScroll;
		FillShader::Fill(Rectangle::WithCorners(Point(x, top), Point(x + 2., top + visible)), dim);
		FillShader::Fill(Rectangle::WithCorners(Point(x, top + offset), Point(x + 2., top + offset + length)), bright);
	}
}



// Check if the given point is a click on an escort icon. If so, return the
// stack of ships represented by the icon. Otherwise, return an empty stack.
const vector<weak_ptr<Ship>> &EscortDisplay::Click(const Point &point) const
{
	for(unsigned i = 0; i < zones.size(); ++i)
		if(zones[i].Contains(point))
			return stacks[i];

	static const vector<weak_ptr<Ship>> EMPTY;
	return EMPTY;
}



// Check if the given point is anywhere on the list.
bool EscortDisplay::Contains(const Point &point) const
{
	return !zones.empty() && area.Contains(point);
}



bool EscortDisplay::CanScroll() const
{
	return maxScroll > 0.;
}



// Move the list. A positive number shows what is further down.
void EscortDisplay::Scroll(double distance)
{
	scroll = max(0., min(maxScroll, scroll + distance));
}



EscortDisplay::Icon::Icon(const shared_ptr<Ship> &ship, bool isHere, bool systemNameKnown, bool fleetIsJumping,
		bool isSelected, int basicHeight, int systemLabelHeight)
	: sprite(ship->GetSprite()),
	isDisabled(ship->IsDisabled()),
	isHere(isHere),
	isHostile(ship->GetGovernment() && ship->GetGovernment()->IsEnemy()),
	notReadyToJump(fleetIsJumping && !ship->IsHyperspacing() && !ship->IsReadyToJump(true)),
	cannotJump(fleetIsJumping && !ship->IsHyperspacing() && !ship->JumpsRemaining()),
	isSelected(isSelected),
	cost(ship->Cost()),
	system((!isHere && ship->GetSystem()) ? (systemNameKnown ? ship->GetSystem()->DisplayName() : "???") : ""),
	low({ship->ShieldFraction(), ship->HullFraction(), ship->EnergyFraction(), min(ship->HeatFraction(), 1.),
		ship->FuelFraction()}),
	high(low),
	ships(1, ship)
{
	height = basicHeight;
	if(!system.empty())
		height += systemLabelHeight;
}



// Sorting operator. It comes sooner if it costs more.
bool EscortDisplay::Icon::operator<(const Icon &other) const
{
	return (cost > other.cost);
}



int EscortDisplay::Icon::Height() const
{
	return height;
}



void EscortDisplay::Icon::Merge(const Icon &other)
{
	isDisabled &= other.isDisabled;
	isHere &= other.isHere;
	isHostile |= other.isHostile;
	notReadyToJump |= other.notReadyToJump;
	cannotJump |= other.cannotJump;
	isSelected |= other.isSelected;
	if(system.empty() && !other.system.empty())
		system = other.system;

	for(unsigned i = 0; i < low.size(); ++i)
	{
		low[i] = min(low[i], other.low[i]);
		high[i] = max(high[i], other.high[i]);
	}
	ships.insert(ships.end(), other.ships.begin(), other.ships.end());
}



// Place all ships of the same kind in a group. Nothing else needs to be merged,
// because a list that is too long can be scrolled.
void EscortDisplay::MergeStacks() const
{
	for(auto it = icons.begin(); it != icons.end(); ++it)
	{
		auto it2 = it;
		for(++it2; it2 != icons.end();)
		{
			if(it->sprite == it2->sprite &&
			   it->isHostile == it2->isHostile &&
			   it->isHere == it2->isHere)
			{
				it->Merge(*it2);
				it2 = icons.erase(it2);
			}
			else
				++it2;
		}
	}
}
