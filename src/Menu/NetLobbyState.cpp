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
#include "NetLobbyState.h"
#include <algorithm>
#include "NetSession.h"
#include "NetWaitState.h"
#include "NewBattleState.h"
#include "ArmyBuilderState.h"
#include "../Engine/Game.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Interface/TextButton.h"
#include "../Interface/TextEdit.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Mod/Mod.h"

namespace OpenXcom
{

/**
 * Initializes all the elements in the lobby.
 * @param parent The New Battle screen with the battle settings.
 */
NetLobbyState::NetLobbyState(NewBattleState *parent) : _parent(parent)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtServer = new Text(80, 9, 16, 40);
	_edtServer = new TextEdit(this, 200, 9, 100, 40);
	_txtCode = new Text(80, 9, 16, 56);
	_edtCode = new TextEdit(this, 200, 9, 100, 56);
	_txtHelp = new Text(288, 50, 16, 76);
	_txtStatus = new Text(288, 30, 16, 130);
	_btnHost = new TextButton(96, 16, 8, 176);
	_btnJoin = new TextButton(96, 16, 112, 176);
	_btnCancel = new TextButton(96, 16, 216, 176);

	setInterface("newBattleMenu");

	add(_window, "window", "newBattleMenu");
	add(_txtTitle, "heading", "newBattleMenu");
	add(_txtServer, "text", "newBattleMenu");
	add(_edtServer, "heading", "newBattleMenu");
	add(_txtCode, "text", "newBattleMenu");
	add(_edtCode, "heading", "newBattleMenu");
	add(_txtHelp, "text", "newBattleMenu");
	add(_txtStatus, "heading", "newBattleMenu");
	add(_btnHost, "button2", "newBattleMenu");
	add(_btnJoin, "button2", "newBattleMenu");
	add(_btnCancel, "button2", "newBattleMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK01.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);
	_txtTitle->setText(tr("STR_NET_TITLE"));

	std::string server, code;
	NetSession::loadSettings(server, code);
	_txtServer->setText(tr("STR_NET_SERVER"));
	_edtServer->setText(server);
	_txtCode->setText(tr("STR_NET_ROOM_CODE"));
	_edtCode->setText(code);

	_txtHelp->setWordWrap(true);
	_txtHelp->setText(tr("STR_NET_HELP"));
	_txtStatus->setWordWrap(true);

	_btnHost->setText(tr("STR_NET_HOST"));
	_btnHost->onMouseClick((ActionHandler)&NetLobbyState::btnHostClick);
	_btnJoin->setText(tr("STR_NET_JOIN"));
	_btnJoin->onMouseClick((ActionHandler)&NetLobbyState::btnJoinClick);
	_btnCancel->setText(tr("STR_CANCEL"));
	_btnCancel->onMouseClick((ActionHandler)&NetLobbyState::btnCancelClick);
	_btnCancel->onKeyboardPress((ActionHandler)&NetLobbyState::btnCancelClick, Options::keyCancel);
}

/**
 *
 */
NetLobbyState::~NetLobbyState()
{
}

/**
 * Opens a room and moves on to buying the X-COM squad.
 * @param action Pointer to an action.
 */
void NetLobbyState::btnHostClick(Action *)
{
	_txtStatus->setText(tr("STR_NET_CONNECTING"));
	std::string error;
	if (!NetSession::get().start(_edtServer->getText(), true, "", error))
	{
		_txtStatus->setText(tr("STR_NET_FAILED").arg(error));
		return;
	}
	NewBattleState *parent = _parent;
	_game->popState();
	_game->pushState(new ArmyBuilderState(parent, 0));
}

/**
 * Joins the room and waits for the X-COM player to pick the budget.
 * @param action Pointer to an action.
 */
void NetLobbyState::btnJoinClick(Action *)
{
	std::string code = _edtCode->getText();
	code.erase(std::remove(code.begin(), code.end(), ' '), code.end());
	std::transform(code.begin(), code.end(), code.begin(), ::toupper);
	if (code.empty())
	{
		_txtStatus->setText(tr("STR_NET_ENTER_CODE"));
		return;
	}
	_txtStatus->setText(tr("STR_NET_CONNECTING"));
	std::string error;
	if (!NetSession::get().start(_edtServer->getText(), false, code, error))
	{
		_txtStatus->setText(tr("STR_NET_FAILED").arg(error));
		return;
	}
	NewBattleState *parent = _parent;
	_game->popState();
	_game->pushState(new NetWaitState(NetWaitState::WAIT_SETUP, parent));
}

/**
 * Returns to the New Battle screen.
 * @param action Pointer to an action.
 */
void NetLobbyState::btnCancelClick(Action *)
{
	_game->popState();
}

}
