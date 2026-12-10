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
 * The card of one bought soldier: his stats, raised point by point
 * from the shared budget, and his armor.
 */
class PointBuySoldierState : public State
{
private:
	ArmyBuilderState *_builder;
	size_t _soldier;
	std::vector<std::string> _armors;
	Window *_window;
	Text *_txtTitle, *_txtPoints, *_txtSoldierCost, *_txtStat, *_txtValue, *_txtCost;
	TextList *_lstStats;
	TextButton *_btnOk, *_btnPrev, *_btnNext;
	/// Fills the card with the current soldier.
	void updateCard();
	/// Raises (positive) or lowers (negative) a row by some steps.
	void changeRow(size_t row, int steps);
public:
	/// Creates the card of a soldier.
	PointBuySoldierState(ArmyBuilderState *builder, size_t soldier);
	/// Cleans up the card.
	~PointBuySoldierState();
	/// Handler for clicking the OK button.
	void btnOkClick(Action *action);
	/// Handler for clicking the previous soldier button.
	void btnPrevClick(Action *action);
	/// Handler for clicking the next soldier button.
	void btnNextClick(Action *action);
	/// Handler for clicking an Increase arrow.
	void lstStatsLeftArrowClick(Action *action);
	/// Handler for clicking a Decrease arrow.
	void lstStatsRightArrowClick(Action *action);
	/// Handler for the mouse wheel over the arrows.
	void lstStatsMousePress(Action *action);
};

}
