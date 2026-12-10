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
#include "PointBuyAlienState.h"
#include <sstream>
#include <algorithm>
#include "ArmyBuilderState.h"
#include "../Engine/Game.h"
#include "../Engine/Action.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Interface/TextButton.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Interface/TextList.h"
#include "../Mod/Mod.h"
#include "../Mod/RuleItem.h"
#include "../Mod/RulePointBuy.h"
#include "../Mod/Unit.h"

namespace OpenXcom
{

namespace
{
/// Most of one item an alien can carry.
const int MAX_PER_ITEM = 4;

bool isWeapon(RuleItem *item)
{
	return item && (item->getBattleType() == BT_FIREARM || item->getBattleType() == BT_MELEE);
}

}

/**
 * Initializes all the elements in the alien card.
 * @param builder The alien army builder.
 * @param alien Index of the bought alien.
 */
PointBuyAlienState::PointBuyAlienState(ArmyBuilderState *builder, size_t alien) : _builder(builder), _alien(alien)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtPoints = new Text(150, 9, 10, 28);
	_txtAlienCost = new Text(150, 9, 160, 28);
	_txtBuiltIn = new Text(300, 9, 10, 64);
	_txtItem = new Text(130, 9, 10, 44);
	_txtValue = new Text(80, 9, 142, 44);
	_txtCost = new Text(40, 9, 222, 44);
	_lstGear = new TextList(287, 120, 8, 54);
	_btnPrev = new TextButton(60, 16, 8, 176);
	_btnOk = new TextButton(176, 16, 72, 176);
	_btnNext = new TextButton(60, 16, 252, 176);

	setInterface("buyMenu");

	add(_window, "window", "buyMenu");
	add(_txtTitle, "text", "buyMenu");
	add(_txtPoints, "text", "buyMenu");
	add(_txtAlienCost, "text", "buyMenu");
	add(_txtItem, "text", "buyMenu");
	add(_txtValue, "text", "buyMenu");
	add(_txtCost, "text", "buyMenu");
	add(_lstGear, "list", "buyMenu");
	add(_btnPrev, "button", "buyMenu");
	add(_btnOk, "button", "buyMenu");
	add(_btnNext, "button", "buyMenu");
	add(_txtBuiltIn, "text", "buyMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK03.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);

	_txtBuiltIn->setAlign(ALIGN_CENTER);
	_txtBuiltIn->setText(tr("STR_POINT_BUY_BUILT_IN_WEAPON"));
	_txtItem->setText(tr("STR_POINT_BUY_ITEM"));
	_txtValue->setText(tr("STR_QUANTITY_UC"));
	_txtCost->setText(tr("STR_POINT_BUY_COST"));

	_lstGear->setArrowColumn(260, ARROW_VERTICAL);
	_lstGear->setColumns(3, 134, 80, 40);
	_lstGear->setSelectable(true);
	_lstGear->setBackground(_window);
	_lstGear->setMargin(2);
	_lstGear->onLeftArrowClick((ActionHandler)&PointBuyAlienState::lstGearLeftArrowClick);
	_lstGear->onRightArrowClick((ActionHandler)&PointBuyAlienState::lstGearRightArrowClick);
	_lstGear->onMousePress((ActionHandler)&PointBuyAlienState::lstGearMousePress);

	_btnPrev->setText("<<");
	_btnPrev->onMouseClick((ActionHandler)&PointBuyAlienState::btnPrevClick);
	_btnNext->setText(">>");
	_btnNext->onMouseClick((ActionHandler)&PointBuyAlienState::btnNextClick);
	_btnOk->setText(tr("STR_OK"));
	_btnOk->onMouseClick((ActionHandler)&PointBuyAlienState::btnOkClick);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuyAlienState::btnOkClick, Options::keyOk);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuyAlienState::btnOkClick, Options::keyCancel);

	updateCard();
}

/**
 *
 */
PointBuyAlienState::~PointBuyAlienState()
{
}

/**
 * Lists every item for sale with how many the current alien carries.
 */
void PointBuyAlienState::updateCard()
{
	Mod *mod = _game->getMod();
	const RulePointBuy *rules = _builder->getRules();
	PointBuyAlien &alien = _builder->getArmy().aliens.at(_alien);
	Unit *unit = mod->getUnit(alien.type);

	// which alien of its kind this is, to tell them apart
	int number = 0;
	for (size_t i = 0; i <= _alien; ++i)
	{
		if (_builder->getArmy().aliens[i].type == alien.type) number++;
	}
	std::ostringstream title;
	title << tr(alien.type) << " #" << number;
	_txtTitle->setText(title.str());

	_lstGear->clearList();
	_rowItems.clear();
	bool builtIn = unit && unit->isLivingWeapon();
	_txtBuiltIn->setVisible(builtIn);
	_txtItem->setVisible(!builtIn);
	_txtValue->setVisible(!builtIn);
	_txtCost->setVisible(!builtIn);
	if (!builtIn)
	{
		// every item for sale, weapons highlighted
		const PointBuyPrices &items = rules->getAlienItems();
		for (PointBuyPrices::const_iterator i = items.begin(); i != items.end(); ++i)
		{
			RuleItem *item = mod->getItem(i->first);
			if (!item) continue;
			int qty = 0;
			for (PointBuyPrices::const_iterator g = alien.gear.begin(); g != alien.gear.end(); ++g)
			{
				if (g->first == i->first) qty = g->second;
			}
			std::ostringstream q, cost;
			q << qty;
			cost << i->second;
			_lstGear->addRow(3, tr(i->first).c_str(), q.str().c_str(), cost.str().c_str());
			if (isWeapon(item))
			{
				_lstGear->setRowColor(_rowItems.size(), _lstGear->getSecondaryColor());
			}
			_rowItems.push_back(i->first);
		}
	}

	std::ostringstream points, alienCost;
	points << _builder->getPointsLeft();
	alienCost << rules->getAlienCost(alien);
	_txtPoints->setText(tr("STR_POINT_BUY_POINTS_LEFT").arg(points.str()));
	_txtAlienCost->setText(tr("STR_POINT_BUY_ALIEN_COST").arg(alienCost.str()));
}

/**
 * Buys or sells some of an item, as far as the budget allows.
 * @param row Row index.
 * @param steps Clicks up (positive) or down (negative).
 */
void PointBuyAlienState::changeRow(size_t row, int steps)
{
	if (row >= _rowItems.size()) return;
	Mod *mod = _game->getMod();
	const RulePointBuy *rules = _builder->getRules();
	PointBuyAlien &alien = _builder->getArmy().aliens.at(_alien);
	Unit *unit = mod->getUnit(alien.type);
	if (unit && unit->isLivingWeapon()) return;

	{
		const std::string &type = _rowItems[row];
		int cost = rules->getAlienItemCost(type);
		PointBuyPrices::iterator entry = alien.gear.end();
		for (PointBuyPrices::iterator g = alien.gear.begin(); g != alien.gear.end(); ++g)
		{
			if (g->first == type) entry = g;
		}
		if (entry == alien.gear.end())
		{
			if (steps <= 0) return;
			alien.gear.push_back(std::make_pair(type, 0));
			entry = alien.gear.end() - 1;
		}
		while (steps > 0 && entry->second < MAX_PER_ITEM && cost <= _builder->getPointsLeft())
		{
			entry->second++;
			steps--;
		}
		while (steps < 0 && entry->second > 0)
		{
			entry->second--;
			steps++;
		}
		if (entry->second == 0)
		{
			alien.gear.erase(entry);
		}
	}
	updateCard();
}

/**
 * Returns to the force list.
 * @param action Pointer to an action.
 */
void PointBuyAlienState::btnOkClick(Action *)
{
	_game->popState();
}

/**
 * Shows the previous alien.
 * @param action Pointer to an action.
 */
void PointBuyAlienState::btnPrevClick(Action *)
{
	size_t count = _builder->getArmy().aliens.size();
	_alien = (_alien + count - 1) % count;
	updateCard();
}

/**
 * Shows the next alien.
 * @param action Pointer to an action.
 */
void PointBuyAlienState::btnNextClick(Action *)
{
	_alien = (_alien + 1) % _builder->getArmy().aliens.size();
	updateCard();
}

/**
 * Buys one (left click) or four (right click).
 * @param action Pointer to an action.
 */
void PointBuyAlienState::lstGearLeftArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeRow(_lstGear->getSelectedRow(), 1);
	else if (button == SDL_BUTTON_RIGHT) changeRow(_lstGear->getSelectedRow(), MAX_PER_ITEM);
}

/**
 * Sells one (left click) or all (right click).
 * @param action Pointer to an action.
 */
void PointBuyAlienState::lstGearRightArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeRow(_lstGear->getSelectedRow(), -1);
	else if (button == SDL_BUTTON_RIGHT) changeRow(_lstGear->getSelectedRow(), -MAX_PER_ITEM);
}

/**
 * Changes a row with the mouse wheel over the arrows.
 * @param action Pointer to an action.
 */
void PointBuyAlienState::lstGearMousePress(Action *action)
{
	if (action->getAbsoluteXMouse() < _lstGear->getArrowsLeftEdge() ||
		action->getAbsoluteXMouse() > _lstGear->getArrowsRightEdge())
	{
		return;
	}
	if (action->getDetails()->button.button == SDL_BUTTON_WHEELUP)
	{
		changeRow(_lstGear->getSelectedRow(), 1);
	}
	else if (action->getDetails()->button.button == SDL_BUTTON_WHEELDOWN)
	{
		changeRow(_lstGear->getSelectedRow(), -1);
	}
}

}
