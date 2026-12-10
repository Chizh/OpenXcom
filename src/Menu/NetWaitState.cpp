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
#include "NetWaitState.h"
#include <sstream>
#include <yaml-cpp/yaml.h>
#include "NetSession.h"
#include "NewBattleState.h"
#include "ArmyBuilderState.h"
#include "MainMenuState.h"
#include "ErrorMessageState.h"
#include "../Engine/Game.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Engine/Logger.h"
#include "../Engine/Screen.h"
#include "../Interface/TextButton.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleInterface.h"

namespace OpenXcom
{

/**
 * Initializes all the elements in the waiting screen.
 * @param mode What the other player is busy with.
 * @param parent The New Battle screen, while the battle is being set up.
 */
NetWaitState::NetWaitState(Mode mode, NewBattleState *parent) : _mode(mode), _parent(parent)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 30);
	_txtMessage = new Text(288, 40, 16, 70);
	_txtCode = new Text(288, 9, 16, 120);
	_txtStatus = new Text(288, 18, 16, 136);
	_btnLeave = new TextButton(140, 16, 90, 170);

	setInterface("newBattleMenu");

	add(_window, "window", "newBattleMenu");
	add(_txtTitle, "heading", "newBattleMenu");
	add(_txtMessage, "text", "newBattleMenu");
	add(_txtCode, "heading", "newBattleMenu");
	add(_txtStatus, "text", "newBattleMenu");
	add(_btnLeave, "button2", "newBattleMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK01.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);
	_txtTitle->setText(tr("STR_NET_TITLE"));

	const char *messages[] = { "STR_NET_WAIT_SETUP", "STR_NET_WAIT_ARMY", "STR_NET_WAIT_TURN" };
	_txtMessage->setAlign(ALIGN_CENTER);
	_txtMessage->setWordWrap(true);
	_txtMessage->setText(tr(messages[_mode]));

	_txtCode->setAlign(ALIGN_CENTER);
	_txtCode->setText(tr("STR_NET_ROOM_CODE_IS").arg(NetSession::get().getCode()));
	_txtStatus->setAlign(ALIGN_CENTER);
	_txtStatus->setWordWrap(true);

	_btnLeave->setText(tr("STR_NET_LEAVE"));
	_btnLeave->onMouseClick((ActionHandler)&NetWaitState::btnLeaveClick);
}

/**
 *
 */
NetWaitState::~NetWaitState()
{
}

/**
 * Keeps the connection up and handles what the other player sends.
 */
void NetWaitState::think()
{
	State::think();
	NetSession &session = NetSession::get();
	std::string type, payload;
	bool received = session.update(type, payload);

	std::string status;
	if (!session.isOnline())
		status = tr("STR_NET_RECONNECTING");
	else if (session.isPeerHere())
		status = tr("STR_NET_OPPONENT_HERE");
	else
		status = tr("STR_NET_OPPONENT_AWAY");
	if (session.getError() == "no-such-room")
		status = tr("STR_NET_ROOM_GONE");
	_txtStatus->setText(status);

	if (received)
	{
		handle(type, payload);
	}
}

/**
 * Moves on with what the other player sent.
 * @param type Message type.
 * @param payload Message contents.
 */
void NetWaitState::handle(const std::string &type, const std::string &payload)
{
	NetSession &session = NetSession::get();
	if (type == NetSession::ABORT)
	{
		finish(tr("STR_NET_OPPONENT_LEFT").arg(session.getLocalPlayer() + 1));
		return;
	}
	if (_mode == WAIT_SETUP && type == NetSession::SETUP)
	{
		NewBattleState *parent = _parent;
		int budget = 0;
		try
		{
			budget = YAML::Load(payload)["budget"].as<int>(0);
		}
		catch (...)
		{
		}
		parent->setPointBuyBudget(budget);
		_game->popState();
		_game->pushState(new ArmyBuilderState(parent, 1));
	}
	else if (_mode == WAIT_ARMY && type == NetSession::ARMY)
	{
		NewBattleState *parent = _parent;
		try
		{
			parent->getArmy(1).aliens = NetSession::decodeAliens(payload);
		}
		catch (...)
		{
			Log(LOG_ERROR) << "Network: cannot read the alien force";
			return;
		}
		_game->popState();
		parent->startBattle();
	}
	else if (type == NetSession::TURN)
	{
		std::string error;
		if (!session.enterTurn(_game, payload, error))
		{
			Log(LOG_ERROR) << "Network: cannot load the battle: " << error;
			finish(tr("STR_NET_BAD_TURN").arg(error));
		}
	}
	else
	{
		Log(LOG_WARNING) << "Network: unexpected " << type << " message";
	}
}

/**
 * Ends the online battle and goes back to the main menu with a message.
 * @param message What happened.
 */
void NetWaitState::finish(const std::string &message)
{
	NetSession::get().close();
	Options::baseXResolution = Screen::ORIGINAL_WIDTH;
	Options::baseYResolution = Screen::ORIGINAL_HEIGHT;
	_game->getScreen()->resetDisplay(false);
	_game->setState(new MainMenuState);
	RuleInterface *errors = _game->getMod()->getInterface("errorMessages");
	_game->pushState(new ErrorMessageState(message, _palette, errors->getElement("geoscapeColor")->color, "BACK01.SCR", errors->getElement("geoscapePalette")->color));
}

/**
 * Leaves the online battle; the other player is told he won.
 * @param action Pointer to an action.
 */
void NetWaitState::btnLeaveClick(Action *)
{
	NetSession &session = NetSession::get();
	session.send(NetSession::ABORT, "");
	// give the message a moment to go out before hanging up
	for (int i = 0; i < 20 && !session.isOnline(); ++i)
	{
		std::string type, payload;
		session.update(type, payload);
		SDL_Delay(50);
	}
	session.close();
	Options::baseXResolution = Screen::ORIGINAL_WIDTH;
	Options::baseYResolution = Screen::ORIGINAL_HEIGHT;
	_game->getScreen()->resetDisplay(false);
	_game->setState(new MainMenuState);
}

}
