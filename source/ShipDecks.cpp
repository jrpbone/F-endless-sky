/* ShipDecks.cpp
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

#include "ShipDecks.h"

#include "Files.h"
#include "GameData.h"
#include "Logger.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <system_error>
#include <vector>

using namespace std;

namespace {
	// Names of files come from plugins and from the page, so they must stay in their folder.
	bool IsSafe(const string &name)
	{
		if(name.empty() || name.size() > 200 || name.front() == '/' || name.find("..") != string::npos)
			return false;
		return ranges::all_of(name, [](unsigned char c) { return isalnum(c) || c == '_' || c == '-' || c == '.'
			|| c == '/' || c == '@'; });
	}

	vector<string> Split(const string &text, char separator)
	{
		vector<string> parts;
		size_t start = 0;
		while(true)
		{
			const size_t end = text.find(separator, start);
			parts.push_back(text.substr(start, end == string::npos ? end : end - start));
			if(end == string::npos)
				return parts;
			start = end + 1;
		}
	}

	// Copy the decks out of the plugins, because the page can not look into a zip file.
	const set<string> &Ships()
	{
		static const set<string> ships = []()
		{
			set<string> names;
			map<string, string> entries;
			const filesystem::path folder = ShipDecks::Folder();
			error_code error;
			filesystem::remove_all(folder, error);
			// The first source is the game itself.
			const vector<filesystem::path> &sources = GameData::Sources();
			for(size_t i = 1; i < sources.size(); ++i)
			{
				const filesystem::path decks = sources[i] / "decks";
				if(!Files::Exists(decks / "ships.txt"))
					continue;
				for(string line : Split(Files::Read(decks / "ships.txt"), '\n'))
				{
					if(!line.empty() && line.back() == '\r')
						line.pop_back();
					const vector<string> parts = Split(line, '\t');
					if(parts.size() < 2 || !IsSafe(parts[0]) || parts[0].find('/') != string::npos)
						continue;
					const string &id = parts[0];
					const string entry = Files::Read(decks / (id + ".json"));
					const string deck = Files::Read(decks / ("ship_" + id + ".bin"));
					if(entry.empty() || deck.empty())
						continue;
					filesystem::create_directories(folder, error);
					Files::Write(folder / ("ship_" + id + ".bin"), deck);
					Files::Write(folder / ("ui_cu_" + id + ".png"), Files::Read(decks / ("ui_cu_" + id + ".png")));
					entries[id] = entry;
					names.insert(parts[1]);
				}
			}
			if(!entries.empty())
			{
				string all = "{";
				for(const auto &[id, entry] : entries)
					all += (all.size() > 1 ? ",\"" : "\"") + id + "\":" + entry;
				Files::Write(folder / "decks.json", all + "}");
				Logger::Log("Found " + to_string(entries.size()) + " deck(s) in plugins.", Logger::Level::INFO);
			}
			return names;
		}();
		return ships;
	}

	filesystem::path ArrangementsPath()
	{
		return Files::Config() / "deck arrangements.txt";
	}

	map<string, string> &Arrangements()
	{
		static map<string, string> all = []()
		{
			map<string, string> all;
			if(Files::Exists(ArrangementsPath()))
				for(const string &line : Split(Files::Read(ArrangementsPath()), '\n'))
				{
					const vector<string> parts = Split(line, '\t');
					if(parts.size() == 2 && !parts[0].empty() && !parts[1].empty())
						all[parts[0]] = parts[1];
				}
			return all;
		}();
		return all;
	}
}



filesystem::path ShipDecks::Folder()
{
	return Files::Config() / "decks";
}



bool ShipDecks::Has(const string &model)
{
	return Ships().contains(model);
}



bool ShipDecks::HasAny()
{
	return !Ships().empty();
}



string ShipDecks::Arrangement(const string &uuid)
{
	const auto it = Arrangements().find(uuid);
	return it == Arrangements().end() ? "" : it->second;
}



bool ShipDecks::TakeArrangement(const string &uuid, const string &line)
{
	static const string KEY = "arrange ";
	if(!line.starts_with(KEY))
		return false;
	string text = line.substr(KEY.size());
	while(!text.empty() && (text.back() == '\r' || text.back() == '\n'))
		text.pop_back();
	if(text == "-")
		text.clear();
	if(uuid.empty() || text.size() > 60000 || !ranges::all_of(text,
			[](unsigned char c) { return isdigit(c) || c == ',' || c == ';' || c == '.' || c == '-' || c == 'k'; }))
		return true;

	map<string, string> &all = Arrangements();
	if(text.empty())
		all.erase(uuid);
	else
		all[uuid] = text;
	string file;
	for(const auto &[ship, places] : all)
		file += ship + '\t' + places + '\n';
	Files::Write(ArrangementsPath(), file);
	return true;
}
