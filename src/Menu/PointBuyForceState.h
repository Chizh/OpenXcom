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
class TextList;
class ArmyBuilderState;

/**
 * Lists the aliens the alien player bought, with their
 * weapon and the points spent on them. Click one to arm it.
 */
class PointBuyForceState : public State
{
private:
	ArmyBuilderState *_builder;
	Window *_window;
	Text *_txtTitle, *_txtPoints, *_txtName, *_txtWeapon, *_txtCost;
	TextList *_lstAliens;
	TextButton *_btnOk;
public:
	/// Creates the force screen.
	PointBuyForceState(ArmyBuilderState *builder);
	/// Cleans up the force screen.
	~PointBuyForceState();
	/// Refreshes the list.
	void init();
	/// Handler for clicking the OK button.
	void btnOkClick(Action *action);
	/// Handler for clicking an alien.
	void lstAliensClick(Action *action);
};

}
