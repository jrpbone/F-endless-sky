/* BuilderPanel.cpp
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

#include "BuilderPanel.h"

#include "BoardingBattle.h"
#include "Color.h"
#include "DialogPanel.h"
#include "GameData.h"
#include "Point.h"
#include "Screen.h"
#include "ShipDecks.h"
#include "UI.h"
#include "shader/FillShader.h"
#include "text/Font.h"
#include "text/FontSet.h"

#include <algorithm>

using namespace std;



BuilderPanel::BuilderPanel()
{
	SetIsFullScreen(true);
	BoardingBattle::OpenBuilder();
}



void BuilderPanel::Step()
{
	if(!GetUI().IsTop(this))
		return;
	const string text = BoardingBattle::Receive();
	for(size_t start = 0; start < text.size(); )
	{
		const size_t end = min(text.find('\n', start), text.size());
		const string answer = ShipDecks::Receive(text.substr(start, end - start));
		if(!answer.empty())
			BoardingBattle::Send(answer);
		start = end + 1;
	}
	const string result = BoardingBattle::Poll();
	if(result.empty())
		return;
	// This panel is gone when the player answers.
	UI *ui = &GetUI();
	ui->Pop(this);
	if(result.find("installed 1") != string::npos)
		ui->Push(DialogPanel::CallFunctionIfOk([ui]() { ui->Quit(); },
			"Your new ship appears when the game starts the next time. Close the game now?", 1));
	else if(result.starts_with("result error"))
		ui->Push(DialogPanel::Info("The ship builder could not be opened on this device."));
}



void BuilderPanel::Draw()
{
	FillShader::Fill(Point(), Screen::Dimensions(), Color(0.f, 1.f));
	const Font &font = FontSet::Get(18);
	const string text = "The ship builder is open...";
	font.Draw(text, Point(-.5 * font.Width(text), -9.), *GameData::Colors().Get("medium"));
}



bool BuilderPanel::IsAvailable()
{
	static const bool isAvailable = BoardingBattle::HasPage();
	return isAvailable;
}



bool BuilderPanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(key == SDLK_ESCAPE || key == SDLK_AC_BACK)
	{
		Close();
		return true;
	}
	return false;
}



void BuilderPanel::Close()
{
	BoardingBattle::Cancel();
	GetUI().Pop(this);
}
