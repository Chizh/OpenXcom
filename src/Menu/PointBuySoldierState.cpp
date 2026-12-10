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
#include "PointBuySoldierState.h"
#include <sstream>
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
#include "../Mod/Armor.h"
#include "../Mod/RulePointBuy.h"
#include "../Mod/RuleSoldier.h"
#include "../Savegame/Soldier.h"

namespace OpenXcom
{

namespace
{

/// A stat that can be trained on the card, and how much one click adds.
struct StatDef
{
	const char *name;
	int UnitStats::*field;
	int step;
};

const StatDef STATS[] =
{
	{ "STR_TIME_UNITS", &UnitStats::tu, 1 },
	{ "STR_STAMINA", &UnitStats::stamina, 1 },
	{ "STR_HEALTH", &UnitStats::health, 1 },
	{ "STR_BRAVERY", &UnitStats::bravery, 10 },
	{ "STR_REACTIONS", &UnitStats::reactions, 1 },
	{ "STR_FIRING_ACCURACY", &UnitStats::firing, 1 },
	{ "STR_THROWING_ACCURACY", &UnitStats::throwing, 1 },
	{ "STR_MELEE_ACCURACY", &UnitStats::melee, 1 },
	{ "STR_STRENGTH", &UnitStats::strength, 1 },
	{ "STR_PSIONIC_STRENGTH", &UnitStats::psiStrength, 1 },
	{ "STR_PSIONIC_SKILL", &UnitStats::psiSkill, 1 },
};
const size_t STAT_COUNT = sizeof(STATS) / sizeof(STATS[0]);
/// The row after the stats picks the armor.
const size_t ARMOR_ROW = STAT_COUNT;

}

/**
 * Initializes all the elements in the soldier card.
 * @param builder The X-COM army builder.
 * @param soldier Index of the bought soldier.
 */
PointBuySoldierState::PointBuySoldierState(ArmyBuilderState *builder, size_t soldier) : _builder(builder), _soldier(soldier)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtPoints = new Text(150, 9, 10, 28);
	_txtSoldierCost = new Text(150, 9, 160, 28);
	_txtStat = new Text(130, 9, 10, 44);
	_txtValue = new Text(80, 9, 142, 44);
	_txtCost = new Text(40, 9, 222, 44);
	_lstStats = new TextList(287, 120, 8, 54);
	_btnPrev = new TextButton(60, 16, 8, 176);
	_btnOk = new TextButton(176, 16, 72, 176);
	_btnNext = new TextButton(60, 16, 252, 176);

	setInterface("buyMenu");

	add(_window, "window", "buyMenu");
	add(_txtTitle, "text", "buyMenu");
	add(_txtPoints, "text", "buyMenu");
	add(_txtSoldierCost, "text", "buyMenu");
	add(_txtStat, "text", "buyMenu");
	add(_txtValue, "text", "buyMenu");
	add(_txtCost, "text", "buyMenu");
	add(_lstStats, "list", "buyMenu");
	add(_btnPrev, "button", "buyMenu");
	add(_btnOk, "button", "buyMenu");
	add(_btnNext, "button", "buyMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK13.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);

	_txtStat->setText(tr("STR_POINT_BUY_STAT"));
	_txtValue->setText(tr("STR_POINT_BUY_VALUE"));
	_txtCost->setText(tr("STR_POINT_BUY_PER_STEP"));

	_lstStats->setArrowColumn(260, ARROW_VERTICAL);
	_lstStats->setColumns(3, 134, 80, 40);
	_lstStats->setSelectable(true);
	_lstStats->setBackground(_window);
	_lstStats->setMargin(2);
	_lstStats->onLeftArrowClick((ActionHandler)&PointBuySoldierState::lstStatsLeftArrowClick);
	_lstStats->onRightArrowClick((ActionHandler)&PointBuySoldierState::lstStatsRightArrowClick);
	_lstStats->onMousePress((ActionHandler)&PointBuySoldierState::lstStatsMousePress);

	_btnPrev->setText("<<");
	_btnPrev->onMouseClick((ActionHandler)&PointBuySoldierState::btnPrevClick);
	_btnNext->setText(">>");
	_btnNext->onMouseClick((ActionHandler)&PointBuySoldierState::btnNextClick);
	_btnOk->setText(tr("STR_OK"));
	_btnOk->onMouseClick((ActionHandler)&PointBuySoldierState::btnOkClick);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuySoldierState::btnOkClick, Options::keyOk);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuySoldierState::btnOkClick, Options::keyCancel);

	// the default armor first, then the ones for sale
	_armors.push_back("");
	const PointBuyPrices &armors = _builder->getRules()->getArmors();
	for (PointBuyPrices::const_iterator i = armors.begin(); i != armors.end(); ++i)
	{
		if (_game->getMod()->getArmor(i->first))
		{
			_armors.push_back(i->first);
		}
	}

	for (size_t i = 0; i < STAT_COUNT; ++i)
	{
		_lstStats->addRow(3, tr(STATS[i].name).c_str(), "", "");
	}
	_lstStats->addRow(3, tr("STR_ARMOR").c_str(), "", "");
	_lstStats->setRowColor(ARMOR_ROW, _lstStats->getSecondaryColor());

	updateCard();
}

/**
 *
 */
PointBuySoldierState::~PointBuySoldierState()
{
}

/**
 * Shows the stats, armor and costs of the current soldier.
 */
void PointBuySoldierState::updateCard()
{
	PointBuySoldier &bought = _builder->getArmy().soldiers.at(_soldier);
	const UnitStats &costs = _builder->getRules()->getStatCosts();
	UnitStats *base = bought.soldier->getCurrentStats();

	_txtTitle->setText(bought.soldier->getName(false, 25));

	for (size_t i = 0; i < STAT_COUNT; ++i)
	{
		int added = bought.added.*STATS[i].field;
		std::ostringstream value, cost;
		value << (base->*STATS[i].field + added);
		if (added > 0)
		{
			value << " (+" << added << ")";
		}
		cost << costs.*STATS[i].field * STATS[i].step;
		_lstStats->setCellText(i, 1, value.str());
		_lstStats->setCellText(i, 2, cost.str());
	}
	std::string armor = bought.armor.empty() ? bought.soldier->getArmor()->getType() : bought.armor;
	std::ostringstream armorCost;
	armorCost << _builder->getRules()->getArmorCost(bought.armor);
	_lstStats->setCellText(ARMOR_ROW, 1, tr(armor));
	_lstStats->setCellText(ARMOR_ROW, 2, armorCost.str());

	std::ostringstream points, soldierCost;
	points << _builder->getPointsLeft();
	soldierCost << _builder->getSoldierCost(bought);
	_txtPoints->setText(tr("STR_POINT_BUY_POINTS_LEFT").arg(points.str()));
	_txtSoldierCost->setText(tr("STR_POINT_BUY_SOLDIER_COST").arg(soldierCost.str()));
}

/**
 * Trains a stat up or down by some clicks, or steps through the armors,
 * as far as the budget and the soldier's stat caps allow.
 * @param row Row index.
 * @param steps Clicks up (positive) or down (negative).
 */
void PointBuySoldierState::changeRow(size_t row, int steps)
{
	PointBuySoldier &bought = _builder->getArmy().soldiers.at(_soldier);
	const RulePointBuy *rules = _builder->getRules();

	if (row == ARMOR_ROW)
	{
		size_t current = 0;
		for (size_t i = 0; i < _armors.size(); ++i)
		{
			if (_armors[i] == bought.armor) current = i;
		}
		// walk the armor list, skipping the ones we can't afford
		int direction = steps > 0 ? 1 : -1;
		for (size_t tries = 1; tries < _armors.size(); ++tries)
		{
			size_t next = (current + _armors.size() + direction * (int)tries) % _armors.size();
			int extra = rules->getArmorCost(_armors[next]) - rules->getArmorCost(bought.armor);
			if (extra <= _builder->getPointsLeft())
			{
				bought.armor = _armors[next];
				break;
			}
		}
	}
	else if (row < STAT_COUNT)
	{
		const StatDef &stat = STATS[row];
		int cost = rules->getStatCosts().*stat.field * stat.step;
		int base = bought.soldier->getCurrentStats()->*stat.field;
		int cap = bought.soldier->getRules()->getStatCaps().*stat.field;
		if (cap <= 0) cap = 255;
		int &added = bought.added.*stat.field;
		while (steps > 0 && base + added + stat.step <= cap && cost <= _builder->getPointsLeft())
		{
			added += stat.step;
			steps--;
		}
		while (steps < 0 && added >= stat.step)
		{
			added -= stat.step;
			steps++;
		}
	}
	updateCard();
}

/**
 * Returns to the squad.
 * @param action Pointer to an action.
 */
void PointBuySoldierState::btnOkClick(Action *)
{
	_game->popState();
}

/**
 * Shows the previous soldier.
 * @param action Pointer to an action.
 */
void PointBuySoldierState::btnPrevClick(Action *)
{
	size_t count = _builder->getArmy().soldiers.size();
	_soldier = (_soldier + count - 1) % count;
	updateCard();
}

/**
 * Shows the next soldier.
 * @param action Pointer to an action.
 */
void PointBuySoldierState::btnNextClick(Action *)
{
	_soldier = (_soldier + 1) % _builder->getArmy().soldiers.size();
	updateCard();
}

/**
 * Raises the stat by one click (left) or five (right).
 * @param action Pointer to an action.
 */
void PointBuySoldierState::lstStatsLeftArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeRow(_lstStats->getSelectedRow(), 1);
	else if (button == SDL_BUTTON_RIGHT) changeRow(_lstStats->getSelectedRow(), 5);
}

/**
 * Lowers the stat by one click (left) or five (right).
 * @param action Pointer to an action.
 */
void PointBuySoldierState::lstStatsRightArrowClick(Action *action)
{
	int button = action->getDetails()->button.button;
	if (button == SDL_BUTTON_LEFT) changeRow(_lstStats->getSelectedRow(), -1);
	else if (button == SDL_BUTTON_RIGHT) changeRow(_lstStats->getSelectedRow(), -5);
}

/**
 * Changes the stat with the mouse wheel over the arrows.
 * @param action Pointer to an action.
 */
void PointBuySoldierState::lstStatsMousePress(Action *action)
{
	if (action->getAbsoluteXMouse() < _lstStats->getArrowsLeftEdge() ||
		action->getAbsoluteXMouse() > _lstStats->getArrowsRightEdge())
	{
		return;
	}
	if (action->getDetails()->button.button == SDL_BUTTON_WHEELUP)
	{
		changeRow(_lstStats->getSelectedRow(), Options::changeValueByMouseWheel);
	}
	else if (action->getDetails()->button.button == SDL_BUTTON_WHEELDOWN)
	{
		changeRow(_lstStats->getSelectedRow(), -Options::changeValueByMouseWheel);
	}
}

}
