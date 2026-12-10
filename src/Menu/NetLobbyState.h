#pragma once
/*
 * Copyright 2010-2016 OpenXcom Developers.
 *
 * This file is part of OpenXcom.
 *
 * OpenXcom is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * OpenXcom is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with OpenXcom.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "../Engine/State.h"

namespace OpenXcom
{

class TextButton;
class TextEdit;
class Window;
class Text;
class NewBattleState;

/**
 * Where an online battle starts: the X-COM player opens a room on a
 * server and passes its code on, the alien player joins with the code.
 */
class NetLobbyState : public State
{
private:
	NewBattleState *_parent;
	Window *_window;
	Text *_txtTitle, *_txtServer, *_txtCode, *_txtHelp, *_txtStatus;
	TextEdit *_edtServer, *_edtCode;
	TextButton *_btnHost, *_btnJoin, *_btnCancel;
public:
	/// Creates the lobby.
	NetLobbyState(NewBattleState *parent);
	/// Cleans up the lobby.
	~NetLobbyState();
	/// Handler for clicking the Host button.
	void btnHostClick(Action *action);
	/// Handler for clicking the Join button.
	void btnJoinClick(Action *action);
	/// Handler for clicking the Cancel button.
	void btnCancelClick(Action *action);
};

}
