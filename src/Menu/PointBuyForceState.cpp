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
#include "PointBuyForceState.h"
#include <sstream>
#include "ArmyBuilderState.h"
#include "PointBuyAlienState.h"
#include "../Engine/Game.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Interface/TextButton.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Interface/TextList.h"
#include "../Mod/Mod.h"
#include "../Mod/Unit.h"
#include "../Mod/RuleItem.h"
#include "../Mod/RulePointBuy.h"

namespace OpenXcom
{

/**
 * Initializes all the elements in the squad screen.
 * @param builder The X-COM army builder.
 */
PointBuyForceState::PointBuyForceState(ArmyBuilderState *builder) : _builder(builder)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtPoints = new Text(150, 9, 160, 28);
	_txtName = new Text(150, 9, 10, 44);
	_txtWeapon = new Text(90, 9, 160, 44);
	_txtCost = new Text(50, 9, 256, 44);
	_lstAliens = new TextList(288, 120, 8, 54);
	_btnOk = new TextButton(304, 16, 8, 176);

	setInterface("buyMenu");

	add(_window, "window", "buyMenu");
	add(_txtTitle, "text", "buyMenu");
	add(_txtPoints, "text", "buyMenu");
	add(_txtName, "text", "buyMenu");
	add(_txtWeapon, "text", "buyMenu");
	add(_txtCost, "text", "buyMenu");
	add(_lstAliens, "list", "buyMenu");
	add(_btnOk, "button", "buyMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK03.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);
	_txtTitle->setText(tr("STR_POINT_BUY_FORCE_TITLE"));

	_txtName->setText(tr("STR_POINT_BUY_UNIT"));
	_txtWeapon->setText(tr("STR_POINT_BUY_WEAPON"));
	_txtCost->setText(tr("STR_POINT_BUY_COST"));

	_lstAliens->setColumns(3, 150, 96, 40);
	_lstAliens->setSelectable(true);
	_lstAliens->setBackground(_window);
	_lstAliens->setMargin(2);
	_lstAliens->onMouseClick((ActionHandler)&PointBuyForceState::lstAliensClick);

	_btnOk->setText(tr("STR_OK"));
	_btnOk->onMouseClick((ActionHandler)&PointBuyForceState::btnOkClick);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuyForceState::btnOkClick, Options::keyOk);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuyForceState::btnOkClick, Options::keyCancel);
}

/**
 *
 */
PointBuyForceState::~PointBuyForceState()
{
}

/**
 * Lists the aliens with their weapon and cost.
 */
void PointBuyForceState::init()
{
	State::init();
	_lstAliens->clearList();
	const std::vector<PointBuyAlien> &aliens = _builder->getArmy().aliens;
	for (std::vector<PointBuyAlien>::const_iterator i = aliens.begin(); i != aliens.end(); ++i)
	{
		std::string best;
		int bestCost = -1;
		for (PointBuyPrices::const_iterator g = i->gear.begin(); g != i->gear.end(); ++g)
		{
			RuleItem *item = _game->getMod()->getItem(g->first);
			if (item && (item->getBattleType() == BT_FIREARM || item->getBattleType() == BT_MELEE) && _builder->getRules()->getAlienItemCost(g->first) > bestCost)
			{
				best = g->first;
				bestCost = _builder->getRules()->getAlienItemCost(g->first);
			}
		}
		std::string weapon = best.empty() ? tr("STR_NONE_UC") : tr(best);
		Unit *unit = _game->getMod()->getUnit(i->type);
		if (unit && unit->isLivingWeapon()) weapon = tr("STR_POINT_BUY_BUILT_IN_WEAPON");
		std::ostringstream cost;
		cost << _builder->getRules()->getAlienCost(*i);
		_lstAliens->addRow(3, tr(i->type).c_str(), weapon.c_str(), cost.str().c_str());
	}
	std::ostringstream points;
	points << _builder->getPointsLeft();
	_txtPoints->setText(tr("STR_POINT_BUY_POINTS_LEFT").arg(points.str()));
}

/**
 * Returns to the army builder.
 * @param action Pointer to an action.
 */
void PointBuyForceState::btnOkClick(Action *)
{
	_game->popState();
}

/**
 * Opens the card of the clicked alien.
 * @param action Pointer to an action.
 */
void PointBuyForceState::lstAliensClick(Action *)
{
	size_t row = _lstAliens->getSelectedRow();
	if (row < _builder->getArmy().aliens.size())
	{
		_game->pushState(new PointBuyAlienState(_builder, row));
	}
}

}
