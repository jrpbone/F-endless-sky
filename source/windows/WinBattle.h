/* WinBattle.h
Copyright (c) 2026 by John Ralph P. Bone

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

#include <string>



// The battle that is fought when the player boards a ship, on Windows. It is the same web page
// as on Android, and it is shown inside the window of the game by WebView2, a part of Windows.
class WinBattle {
public:
	// Check if this kind of ship has rooms to fight in, and if this computer can show the battle.
	static bool HasShip(const std::string &model);
	// Open the battle. This returns at once.
	static void Start(const std::string &request);
	// Get the result of the battle, or an empty string if it is not over yet.
	static std::string Poll();
	// Talk to the page while it is open. Every message is one line.
	static void Send(const std::string &text);
	static std::string Receive();
	// Check if the page waits behind the game while the player is on a planet, and show it again.
	static bool IsParked();
	static bool Unpark(const std::string &request);
	// Forget the battle.
	static void Cancel();
	// The song that the player chose for loud or stealthy battles, or an empty string.
	static std::string Song(bool isLoud);
	// Let the player choose a song, or remove the one that he has.
	static void SetSong(bool isLoud, bool isRemoved);
};
