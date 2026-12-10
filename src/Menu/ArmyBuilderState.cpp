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
#include "ArmyBuilderState.h"
#include <sstream>
#include "NewBattleState.h"
#include "PointBuySquadState.h"
#include "PointBuyForceState.h"
#include "NetSession.h"
#include "NetWaitState.h"
#include "PointBuyAuto.h"
#include "../Engine/Game.h"
#include "../Engine/Action.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Engine/RNG.h"
#include "../Interface/TextButton.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Interface/ComboBox.h"
#include "../Interface/TextList.h"
#include "../Mod/Mod.h"
#include "../Mod/RulePointBuy.h"
#include "../Savegame/Soldier.h"

namespace OpenXcom
{

/**
 * Deletes the bought soldiers and forgets everything bought.
 */
void PointBuyArmy::clear()
{
	for (std::vector<PointBuySoldier>::iterator i = soldiers.begin(); i != soldiers.end(); ++i)
	{
		delete i->soldier;
	}
	soldiers.clear();
	aliens.clear();
	items.clear();
}

/**
 * Initializes all the elements in the army builder.
 * @param parent The New Battle screen that started the battle.
 * @param side 0 for the X-COM player, 1 for the alien player.
 */
ArmyBuilderState::ArmyBuilderState(NewBattleState *parent, int side) : _parent(parent), _side(side), _budget(0), _maxUnits(0)
{
	const RulePointBuy *rules = getRules();

	// Create objects
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtBudget = new Text(140, 9, 10, 28);
	_cbxBudget = new ComboBox(this, 80, 16, 70, 24);
	_txtPoints = new Text(150, 9, 160, 24);
	_txtUnits = new Text(150, 9, 160, 34);
	_txtItem = new Text(150, 9, 10, 44);
	_txtCost = new Text(55, 9, 160, 44);
	_txtQuantity = new Text(60, 9, 256, 44);
	_lstItems = new TextList(287, 120, 8, 54);
	_btnOk = new TextButton(74, 16, 8, 176);
	_btnAuto = new TextButton(74, 16, 84, 176);
	_btnSquad = new TextButton(74, 16, 160, 176);
	_btnCancel = new TextButton(74, 16, 236, 176);

	// Set palette
	setInterface("buyMenu");

	add(_window, "window", "buyMenu");
	add(_txtTitle, "text", "buyMenu");
	add(_txtBudget, "text", "buyMenu");
	add(_txtPoints, "text", "buyMenu");
	add(_txtUnits, "text", "buyMenu");
	add(_txtItem, "text", "buyMenu");
	add(_txtCost, "text", "buyMenu");
	add(_txtQuantity, "text", "buyMenu");
	add(_lstItems, "list", "buyMenu");
	add(_btnOk, "button", "buyMenu");
	add(_btnAuto, "button", "buyMenu");
	add(_btnSquad, "button", "buyMenu");
	add(_btnCancel, "button", "buyMenu");
	add(_cbxBudget, "text", "buyMenu");

	centerAllSurfaces();

	// Set up objects
	_window->setBackground(_game->getMod()->getSurface(_side == 0 ? "BACK13.SCR" : "BACK03.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);
	_txtTitle->setText(tr(_side == 0 ? "STR_POINT_BUY_XCOM" : "STR_POINT_BUY_ALIENS"));

	_txtBudget->setText(tr("STR_POINT_BUY_BUDGET"));

	// both players share one budget: the first one picks it, the second one sees it
	std::vector<std::string> budgets;
	for (std::vector<int>::const_iterator i = rules->getBudgets().begin(); i != rules->getBudgets().end(); ++i)
	{
		std::ostringstream ss;
		ss << *i;
		budgets.push_back(ss.str());
	}
	_cbxBudget->setOptions(budgets);
	_cbxBudget->setSelected(_parent->getPointBuyBudget());
	_cbxBudget->onChange((ActionHandler)&ArmyBuilderState::cbxBudgetChange);
	if (_side != 0)
	{
		_cbxBudget->setVisible(false);
		_txtBudget->setText(std::string(tr("STR_POINT_BUY_BUDGET")) + " " + budgets.at(_parent->getPointBuyBudget()));
	}
	_budget = rules->getBudgets().at(_parent->getPointBuyBudget());
	_maxUnits = _side == 0 ? _parent->getMaxSoldiers() : rules->getMaxAliens();

	_txtItem->setText(tr(_side == 0 ? "STR_POINT_BUY_SOLDIERS_AND_EQUIPMENT" : "STR_POINT_BUY_ALIENS_AND_EQUIPMENT"));
	_txtCost->setText(tr("STR_POINT_BUY_COST"));
	_txtQuantity->setText(tr("STR_QUANTITY_UC"));

	_btnOk->setText(tr("STR_OK"));
	_btnOk->onMouseClick((ActionHandler)&ArmyBuilderState::btnOkClick);
	_btnOk->onKeyboardPress((ActionHandler)&ArmyBuilderState::btnOkClick, Options::keyOk);

	_btnAuto->setText(tr("STR_POINT_BUY_AUTO"));
	_btnAuto->onMouseClick((ActionHandler)&ArmyBuilderState::btnAutoClick);

	_btnSquad->setText(tr(_side == 0 ? "STR_POINT_BUY_SQUAD" : "STR_POINT_BUY_FORCE"));
	_btnSquad->onMouseClick((ActionHandler)&ArmyBuilderState::btnSquadClick);

	_btnCancel->setText(tr("STR_CANCEL"));
	_btnCancel->onMouseClick((ActionHandler)&ArmyBuilderState::btnCancelClick);
	_btnCancel->onKeyboardPress((ActionHandler)&ArmyBuilderState::btnCancelClick, Options::keyCancel);

	_lstItems->setArrowColumn(227, ARROW_VERTICAL);
	_lstItems->setColumns(3, 150, 55, 50);
	_lstItems->setSelectable(true);
	_lstItems->setBackground(_window);
	_lstItems->setMargin(2);
	_lstItems->onLeftArrowClick((ActionHandler)&ArmyBuilderState::lstItemsLeftArrowClick);
	_lstItems->onRightArrowClick((ActionHandler)&ArmyBuilderState::lstItemsRightArrowClick);
	_lstItems->onMousePress((ActionHandler)&ArmyBuilderState::lstItemsMousePress);

	// Build the price list, starting from what this player bought last time
	PointBuyArmy &army = getArmy();
	Mod *mod = _game->getMod();
	if (_side == 0)
	{
		Row row = { ROW_SOLDIER, "STR_POINT_BUY_RECRUIT", rules->getSoldierCost(), (int)army.soldiers.size() };
		_rows.push_back(row);
	}
	else
	{
		for (PointBuyPrices::const_iterator i = rules->getAlienUnits().begin(); i != rules->getAlienUnits().end(); ++i)
		{
			if (!mod->getUnit(i->first)) continue;
			Row row = { ROW_ALIEN, i->first, i->second, 0 };
			for (std::vector<PointBuyAlien>::const_iterator j = army.aliens.begin(); j != army.aliens.end(); ++j)
				if (j->type == i->first) row.qty++;
			_rows.push_back(row);
		}
	}
	// aliens get their weapons on their cards, X-COM loads the craft here
	if (_side == 0)
	{
		const PointBuyPrices &items = rules->getXcomItems();
		for (PointBuyPrices::const_iterator i = items.begin(); i != items.end(); ++i)
		{
			if (!mod->getItem(i->first)) continue;
			Row row = { ROW_ITEM, i->first, i->second, 0 };
			for (std::vector<std::pair<std::string, int> >::const_iterator j = army.items.begin(); j != army.items.end(); ++j)
				if (j->first == i->first) row.qty = j->second;
			_rows.push_back(row);
		}
	}

	for (size_t i = 0; i < _rows.size(); ++i)
	{
		std::ostringstream cost, qty;
		cost << _rows[i].cost;
		qty << _rows[i].qty;
		std::string name = tr(_rows[i].type);
		_lstItems->addRow(3, name.c_str(), cost.str().c_str(), qty.str().c_str());
		if (_rows[i].kind == ROW_SOLDIER || _rows[i].kind == ROW_ALIEN)
		{
			_lstItems->setRowColor(i, _lstItems->getSecondaryColor());
		}
	}

	// the budget may have shrunk since last time
	if (getSpent() > _budget || getUnits() > _maxUnits)
	{
		clearAll();
	}
	updateTotals();
}

/**
 *
 */
ArmyBuilderState::~ArmyBuilderState()
{
}

/**
 * Refreshes the totals, which the squad screen may have changed.
 */
void ArmyBuilderState::init()
{
	State::init();
	refreshUnitRows();
	updateTotals();
}

/**
 * Shows how many soldiers, or how many aliens of each type, are bought.
 */
void ArmyBuilderState::refreshUnitRows()
{
	const PointBuyArmy &army = getArmy();
	for (size_t i = 0; i < _rows.size(); ++i)
	{
		if (_rows[i].kind == ROW_SOLDIER)
		{
			setQuantity(i, army.soldiers.size());
		}
		else if (_rows[i].kind == ROW_ALIEN)
		{
			int qty = 0;
			for (std::vector<PointBuyAlien>::const_iterator j = army.aliens.begin(); j != army.aliens.end(); ++j)
				if (j->type == _rows[i].type) qty++;
			setQuantity(i, qty);
		}
	}
}

/**
 * Gets what this player bought.
 * @return The army.
 */
PointBuyArmy &ArmyBuilderState::getArmy()
{
	return _parent->getArmy(_side);
}

/**
 * Gets the point-buy rules.
 * @return Rules.
 */
const RulePointBuy *ArmyBuilderState::getRules() const
{
	return _game->getMod()->getPointBuy();
}

/**
 * Gets what one soldier costs: the recruit, his training and his armor.
 * @param soldier Bought soldier.
 * @return Points.
 */
int ArmyBuilderState::getSoldierCost(const PointBuySoldier &soldier) const
{
	const RulePointBuy *rules = getRules();
	return rules->getSoldierCost() + rules->getStatsCost(soldier.added) + rules->getArmorCost(soldier.armor);
}

/**
 * Gets the points spent so far.
 * @return Points.
 */
int ArmyBuilderState::getSpent() const
{
	int spent = 0;
	for (std::vector<Row>::const_iterator i = _rows.begin(); i != _rows.end(); ++i)
	{
		if (i->kind == ROW_ITEM)
		{
			spent += i->cost * i->qty;
		}
	}
	const PointBuyArmy &army = _parent->getArmy(_side);
	for (std::vector<PointBuySoldier>::const_iterator i = army.soldiers.begin(); i != army.soldiers.end(); ++i)
	{
		spent += getSoldierCost(*i);
	}
	for (std::vector<PointBuyAlien>::const_iterator i = army.aliens.begin(); i != army.aliens.end(); ++i)
	{
		spent += getRules()->getAlienCost(*i);
	}
	return spent;
}

/**
 * Gets the number of soldiers or aliens bought so far.
 * @return Units.
 */
int ArmyBuilderState::getUnits() const
{
	int units = 0;
	for (std::vector<Row>::const_iterator i = _rows.begin(); i != _rows.end(); ++i)
	{
		if (i->kind == ROW_SOLDIER || i->kind == ROW_ALIEN)
		{
			units += i->qty;
		}
	}
	return units;
}

/**
 * Sets the quantity of a row and shows it in the list.
 * @param row Row index.
 * @param qty New quantity.
 */
void ArmyBuilderState::setQuantity(size_t row, int qty)
{
	_rows[row].qty = qty;
	std::ostringstream ss;
	ss << qty;
	_lstItems->setCellText(row, 2, ss.str());
}

/**
 * Sells everything this player bought.
 */
void ArmyBuilderState::clearAll()
{
	PointBuyArmy &army = getArmy();
	for (std::vector<PointBuySoldier>::iterator i = army.soldiers.begin(); i != army.soldiers.end(); ++i)
	{
		delete i->soldier;
	}
	army.soldiers.clear();
	army.aliens.clear();
	for (size_t i = 0; i < _rows.size(); ++i)
	{
		setQuantity(i, 0);
	}
}

/**
 * Buys or sells some of a row, as far as the budget and unit limit allow.
 * A soldier is recruited as soon as he is bought, so his stats can be
 * trained in the squad screen; selling one dismisses the last recruit.
 * @param row Row index.
 * @param change Number to buy (positive) or sell (negative).
 */
void ArmyBuilderState::changeQuantity(size_t row, int change)
{
	if (row >= _rows.size()) return;
	Row &r = _rows[row];
	PointBuyArmy &army = getArmy();
	bool unit = (r.kind == ROW_SOLDIER || r.kind == ROW_ALIEN);
	while (change > 0)
	{
		if (getSpent() + r.cost > _budget) break;
		if (unit && getUnits() >= _maxUnits) break;
		if (r.kind == ROW_SOLDIER)
		{
			Mod *mod = _game->getMod();
			const std::vector<std::string> &types = mod->getSoldiersList();
			PointBuySoldier soldier;
			soldier.soldier = mod->genSoldier(_game->getSavedGame(), types.at(RNG::generate(0, types.size() - 1)));
			army.soldiers.push_back(soldier);
		}
		else if (r.kind == ROW_ALIEN)
		{
			PointBuyAlien alien;
			alien.type = r.type;
			army.aliens.push_back(alien);
		}
		setQuantity(row, r.qty + 1);
		change--;
	}
	while (change < 0 && r.qty > 0)
	{
		if (r.kind == ROW_SOLDIER && !army.soldiers.empty())
		{
			delete army.soldiers.back().soldier;
			army.soldiers.pop_back();
		}
		else if (r.kind == ROW_ALIEN)
		{
			// dismiss the last one of this type, with its gear
			for (size_t i = army.aliens.size(); i-- > 0;)
			{
				if (army.aliens[i].type == r.type)
				{
					army.aliens.erase(army.aliens.begin() + i);
					break;
				}
			}
		}
		setQuantity(row, r.qty - 1);
		change++;
	}
	updateTotals();
}

/**
 * Refreshes the points and unit counters.
 */
void ArmyBuilderState::updateTotals()
{
	std::ostringstream points, units;
	points << getPointsLeft();
	_txtPoints->setText(tr("STR_POINT_BUY_POINTS_LEFT").arg(points.str()));
	units << getUnits() << "/" << _maxUnits;
	_txtUnits->setText(tr(_side == 0 ? "STR_POINT_BUY_SOLDIER_COUNT" : "STR_POINT_BUY_ALIEN_COUNT").arg(units.str()));
}

/**
 * Picks a new budget for both players. Purchases that
 * no longer fit are cleared.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::cbxBudgetChange(Action *)
{
	_parent->setPointBuyBudget(_cbxBudget->getSelected());
	_budget = getRules()->getBudgets().at(_cbxBudget->getSelected());
	if (getSpent() > _budget)
	{
		clearAll();
	}
	updateTotals();
}

/**
 * Saves the purchases and moves on: from the X-COM player
 * to the alien player, and from the alien player to the battle.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::btnOkClick(Action *)
{
	if (getUnits() == 0)
	{
		return;
	}
	PointBuyArmy &army = getArmy();
	army.items.clear();
	for (std::vector<Row>::const_iterator i = _rows.begin(); i != _rows.end(); ++i)
	{
		if (i->qty > 0 && i->kind == ROW_ITEM) army.items.push_back(std::make_pair(i->type, i->qty));
	}

	NewBattleState *parent = _parent;
	NetSession &session = NetSession::get();
	_game->popState();
	if (session.isActive())
	{
		// online: the other player buys his army on his own computer
		if (_side == 0)
		{
			std::ostringstream setup;
			setup << "budget: " << parent->getPointBuyBudget() << "\n";
			session.send(NetSession::SETUP, setup.str());
			_game->pushState(new NetWaitState(NetWaitState::WAIT_ARMY, parent));
		}
		else
		{
			session.send(NetSession::ARMY, NetSession::encodeAliens(getArmy().aliens));
			_game->pushState(new NetWaitState(NetWaitState::WAIT_TURN, parent));
		}
	}
	else if (_side == 0)
	{
		_game->pushState(new ArmyBuilderState(parent, 1));
	}
	else
	{
		parent->startBattle();
	}
}

/**
 * Replaces everything bought with the strongest army the budget buys.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::btnAutoClick(Action *)
{
	clearAll();
	PointBuyArmy &army = getArmy();
	if (_side == 0)
	{
		std::map<std::string, int> items;
		PointBuyAuto::buildXcom(_game, _budget, _maxUnits, army.soldiers, items);
		for (size_t i = 0; i < _rows.size(); ++i)
		{
			if (_rows[i].kind == ROW_ITEM && items.count(_rows[i].type)) setQuantity(i, items[_rows[i].type]);
		}
	}
	else
	{
		PointBuyAuto::buildAliens(_game->getMod(), _budget, _maxUnits, army.aliens);
	}
	refreshUnitRows();
	updateTotals();
}

/**
 * Opens the squad, where each soldier is trained and given armor.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::btnSquadClick(Action *)
{
	if (_side == 0 && !getArmy().soldiers.empty())
	{
		_game->pushState(new PointBuySquadState(this));
	}
	else if (_side == 1 && !getArmy().aliens.empty())
	{
		_game->pushState(new PointBuyForceState(this));
	}
}

/**
 * Returns to the New Battle screen.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::btnCancelClick(Action *)
{
	NetSession &session = NetSession::get();
	if (session.isActive())
	{
		session.send(NetSession::ABORT, "");
		session.close();
	}
	_game->popState();
}

/**
 * Buys one (left click) or five (right click).
 * @param action Pointer to an action.
 */
void ArmyBuilderState::lstItemsLeftArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeQuantity(_lstItems->getSelectedRow(), 1);
	else if (button == SDL_BUTTON_RIGHT) changeQuantity(_lstItems->getSelectedRow(), 5);
}

/**
 * Sells one (left click) or five (right click).
 * @param action Pointer to an action.
 */
void ArmyBuilderState::lstItemsRightArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeQuantity(_lstItems->getSelectedRow(), -1);
	else if (button == SDL_BUTTON_RIGHT) changeQuantity(_lstItems->getSelectedRow(), -5);
}

/**
 * Changes the quantity with the mouse wheel over the arrows.
 * @param action Pointer to an action.
 */
void ArmyBuilderState::lstItemsMousePress(Action *action)
{
	if (action->getAbsoluteXMouse() < _lstItems->getArrowsLeftEdge() ||
		action->getAbsoluteXMouse() > _lstItems->getArrowsRightEdge())
	{
		return;
	}
	if (action->getDetails()->button.button == SDL_BUTTON_WHEELUP)
	{
		changeQuantity(_lstItems->getSelectedRow(), Options::changeValueByMouseWheel);
	}
	else if (action->getDetails()->button.button == SDL_BUTTON_WHEELDOWN)
	{
		changeQuantity(_lstItems->getSelectedRow(), -Options::changeValueByMouseWheel);
	}
}

}
