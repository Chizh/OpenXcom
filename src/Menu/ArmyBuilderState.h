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
#include "../Mod/Unit.h"
#include "../Mod/RulePointBuy.h"
#include <vector>
#include <string>
#include <utility>

namespace OpenXcom
{

class TextButton;
class Window;
class Text;
class TextList;
class ComboBox;
class NewBattleState;
class Soldier;
class RulePointBuy;

/// A recruit bought by the X-COM player, with the training bought for him.
struct PointBuySoldier
{
	/// The recruit, with his stats as generated.
	Soldier *soldier;
	/// Stat points bought on top of the generated stats.
	UnitStats added;
	/// Armor bought for him, empty for the default one.
	std::string armor;
};

/// What one player bought in a point-buy battle. Owns the bought soldiers.
struct PointBuyArmy
{
	/// Soldiers bought (X-COM only).
	std::vector<PointBuySoldier> soldiers;
	/// Aliens bought, each with its gear (aliens only).
	std::vector<PointBuyAlien> aliens;
	/// Equipment bought for the craft, as (type, quantity) (X-COM only).
	std::vector<std::pair<std::string, int> > items;
	PointBuyArmy() { }
	~PointBuyArmy() { clear(); }
	/// Deletes the soldiers and forgets everything bought.
	void clear();
	/// Forgets the soldiers without deleting them, once the base owns them.
	void releaseSoldiers() { soldiers.clear(); }
private:
	PointBuyArmy(const PointBuyArmy &);
	PointBuyArmy &operator=(const PointBuyArmy &);
};

/**
 * Screen where one player of a two-player battle spends a points
 * budget on units and equipment.
 */
class ArmyBuilderState : public State
{
private:
	enum RowKind { ROW_SOLDIER, ROW_ITEM, ROW_ALIEN };
	struct Row
	{
		RowKind kind;
		std::string type;
		int cost, qty;
	};
	NewBattleState *_parent;
	int _side, _budget, _maxUnits;
	Window *_window;
	Text *_txtTitle, *_txtBudget, *_txtPoints, *_txtUnits, *_txtItem, *_txtCost, *_txtQuantity;
	ComboBox *_cbxBudget;
	TextButton *_btnOk, *_btnAuto, *_btnSquad, *_btnCancel;
	TextList *_lstItems;
	std::vector<Row> _rows;
	/// Gets the number of units bought so far.
	int getUnits() const;
	/// Shows how many of each unit are bought.
	void refreshUnitRows();
	/// Sets the quantity of a row and shows it.
	void setQuantity(size_t row, int qty);
	/// Changes the quantity of a row.
	void changeQuantity(size_t row, int change);
	/// Sells everything.
	void clearAll();
public:
	/// Creates the army builder for one side (0 = X-COM, 1 = aliens).
	ArmyBuilderState(NewBattleState *parent, int side);
	/// Cleans up the army builder.
	~ArmyBuilderState();
	/// Refreshes the totals when coming back from the squad screen.
	void init();
	/// Gets what this player bought.
	PointBuyArmy &getArmy();
	/// Gets the point-buy rules.
	const RulePointBuy *getRules() const;
	/// Gets the points spent so far.
	int getSpent() const;
	/// Gets the points left to spend.
	int getPointsLeft() const { return _budget - getSpent(); }
	/// Gets what one soldier costs with his training and armor.
	int getSoldierCost(const PointBuySoldier &soldier) const;
	/// Refreshes the totals.
	void updateTotals();
	/// Handler for clicking the OK button.
	void btnOkClick(Action *action);
	/// Handler for clicking the Auto button.
	void btnAutoClick(Action *action);
	/// Handler for clicking the Squad button.
	void btnSquadClick(Action *action);
	/// Handler for clicking the Cancel button.
	void btnCancelClick(Action *action);
	/// Handler for changing the budget.
	void cbxBudgetChange(Action *action);
	/// Handler for clicking an Increase arrow in the list.
	void lstItemsLeftArrowClick(Action *action);
	/// Handler for clicking a Decrease arrow in the list.
	void lstItemsRightArrowClick(Action *action);
	/// Handler for the mouse wheel over the list.
	void lstItemsMousePress(Action *action);
};

}
