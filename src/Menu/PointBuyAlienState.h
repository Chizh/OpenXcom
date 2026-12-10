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
#include <vector>
#include <string>

namespace OpenXcom
{

class TextButton;
class Window;
class Text;
class TextList;
class ArmyBuilderState;

/**
 * The card of one bought alien: how many of each weapon,
 * clip, grenade and other item it carries.
 */
class PointBuyAlienState : public State
{
private:
	ArmyBuilderState *_builder;
	size_t _alien;
	/// The item shown in each row.
	std::vector<std::string> _rowItems;
	Window *_window;
	Text *_txtTitle, *_txtPoints, *_txtAlienCost, *_txtBuiltIn, *_txtItem, *_txtValue, *_txtCost;
	TextList *_lstGear;
	TextButton *_btnOk, *_btnPrev, *_btnNext;
	/// Shows the current alien.
	void updateCard();
	/// Buys (positive) or sells (negative) some of a row.
	void changeRow(size_t row, int steps);
public:
	/// Creates the card of an alien.
	PointBuyAlienState(ArmyBuilderState *builder, size_t alien);
	/// Cleans up the card.
	~PointBuyAlienState();
	/// Handler for clicking the OK button.
	void btnOkClick(Action *action);
	/// Handler for clicking the previous alien button.
	void btnPrevClick(Action *action);
	/// Handler for clicking the next alien button.
	void btnNextClick(Action *action);
	/// Handler for clicking an Increase arrow.
	void lstGearLeftArrowClick(Action *action);
	/// Handler for clicking a Decrease arrow.
	void lstGearRightArrowClick(Action *action);
	/// Handler for the mouse wheel over the arrows.
	void lstGearMousePress(Action *action);
};

}
