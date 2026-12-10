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
class Window;
class Text;
class NewBattleState;

/**
 * Shown while the other player of an online battle is busy: picking the
 * budget, buying the alien force, or playing a turn. Keeps the connection
 * alive and moves on when his message arrives.
 */
class NetWaitState : public State
{
public:
	enum Mode
	{
		WAIT_SETUP, ///< Alien player: waiting for the budget.
		WAIT_ARMY,  ///< X-COM player: waiting for the alien force.
		WAIT_TURN   ///< Either player: waiting for the opponent's turn.
	};
private:
	Mode _mode;
	NewBattleState *_parent;
	Window *_window;
	Text *_txtTitle, *_txtMessage, *_txtCode, *_txtStatus;
	TextButton *_btnLeave;
	/// Handles a message from the other player.
	void handle(const std::string &type, const std::string &payload);
	/// Shows why the battle is over and returns to the main menu.
	void finish(const std::string &message);
public:
	/// Creates the waiting screen.
	NetWaitState(Mode mode, NewBattleState *parent = 0);
	/// Cleans up the waiting screen.
	~NetWaitState();
	/// Checks for messages.
	void think() override;
	/// Handler for clicking the Leave button.
	void btnLeaveClick(Action *action);
};

}
