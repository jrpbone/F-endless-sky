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

	string Decode(const string &text)
	{
		string result;
		result.reserve(text.size() * 3 / 4);
		unsigned bits = 0;
		int count = 0;
		for(const char c : text)
		{
			int value;
			if(c >= 'A' && c <= 'Z')
				value = c - 'A';
			else if(c >= 'a' && c <= 'z')
				value = c - 'a' + 26;
			else if(c >= '0' && c <= '9')
				value = c - '0' + 52;
			else if(c == '+')
				value = 62;
			else if(c == '/')
				value = 63;
			else
				continue;
			bits = (bits << 6) | value;
			count += 6;
			if(count >= 8)
			{
				count -= 8;
				result += static_cast<char>((bits >> count) & 0xFF);
			}
		}
		return result;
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



string ShipDecks::Receive(const string &line)
{
	static bool isGood = true;
	const vector<string> parts = Split(line, '\t');
	if(parts.size() < 2 || !parts[1].starts_with("ship_") || !IsSafe(parts[1]) || parts[1].find('/') != string::npos)
		return {};
	// The new files wait in a folder of their own, so that a ship is never only half there.
	const filesystem::path folder = Files::UserPlugins() / parts[1];
	const filesystem::path fresh = Files::Config() / "new ship";
	error_code error;
	if(parts[0] == "begin")
	{
		filesystem::remove_all(fresh, error);
		filesystem::create_directories(fresh, error);
		isGood = !error;
	}
	else if(parts[0] == "file" && parts.size() >= 5)
	{
		if(!IsSafe(parts[2]))
		{
			isGood = false;
			return {};
		}
		const filesystem::path path = fresh / parts[2];
		filesystem::create_directories(path.parent_path(), error);
		const string data = Decode(parts[4]);
		if(parts[3] == "1")
			Files::Write(path, Files::Read(path) + data);
		else
			Files::Write(path, data);
		if(!Files::Exists(path))
			isGood = false;
	}
	else if(parts[0] == "end")
	{
		if(!isGood || !Files::Exists(fresh / "plugin.txt"))
			return "failed\tthe files could not be written";
		filesystem::remove_all(folder, error);
		if(error)
			return "failed\tthe old version is still in use. Close the game, open it again, and try once more";
		filesystem::rename(fresh, folder, error);
		if(error)
			return "failed\tthe folder could not be made";
		Logger::Log("The ship builder installed " + parts[1] + ".", Logger::Level::INFO);
		return "saved\t" + parts[1];
	}
	return {};
}
