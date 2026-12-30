/* ShipDecks.h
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

#include <filesystem>
#include <string>



// Decks that come with plugins, so that people can walk through ships that this game does not
// know. The ship builder makes such plugins.
class ShipDecks {
public:
	// The folder where the page of the battle finds the decks of all plugins.
	static std::filesystem::path Folder();
	// Check if a plugin has a deck for this ship.
	static bool Has(const std::string &model);
	// Check if there is any deck.
	static bool HasAny();

	// Where the player put the things inside one of his ships. The page writes it, and only
	// the page can read it. It is empty if everything is where it always was.
	static std::string Arrangement(const std::string &uuid);
	// Read a line from the page. Returns false if it is about something else.
	static bool TakeArrangement(const std::string &uuid, const std::string &line);
};
