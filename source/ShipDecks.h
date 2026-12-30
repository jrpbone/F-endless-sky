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
// know, and the plugins that the ship builder writes.
class ShipDecks {
public:
	// The folder where the page of the battle finds the decks of all plugins.
	static std::filesystem::path Folder();
	// Check if a plugin has a deck for this ship.
	static bool Has(const std::string &model);
	// Check if there is any deck.
	static bool HasAny();

	// Handle one message of the ship builder. The answer goes back to it, if there is one.
	static std::string Receive(const std::string &line);
};
