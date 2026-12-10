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
#include "PointBuySquadState.h"
#include <sstream>
#include "ArmyBuilderState.h"
#include "PointBuySoldierState.h"
#include "../Engine/Game.h"
#include "../Engine/LocalizedText.h"
#include "../Engine/Options.h"
#include "../Interface/TextButton.h"
#include "../Interface/Window.h"
#include "../Interface/Text.h"
#include "../Interface/TextList.h"
#include "../Mod/Mod.h"
#include "../Mod/Armor.h"
#include "../Savegame/Soldier.h"

namespace OpenXcom
{

/**
 * Initializes all the elements in the squad screen.
 * @param builder The X-COM army builder.
 */
PointBuySquadState::PointBuySquadState(ArmyBuilderState *builder) : _builder(builder)
{
	_window = new Window(this, 320, 200, 0, 0);
	_txtTitle = new Text(310, 17, 5, 8);
	_txtPoints = new Text(150, 9, 160, 28);
	_txtName = new Text(150, 9, 10, 44);
	_txtArmor = new Text(90, 9, 160, 44);
	_txtCost = new Text(50, 9, 256, 44);
	_lstSoldiers = new TextList(288, 120, 8, 54);
	_btnOk = new TextButton(304, 16, 8, 176);

	setInterface("buyMenu");

	add(_window, "window", "buyMenu");
	add(_txtTitle, "text", "buyMenu");
	add(_txtPoints, "text", "buyMenu");
	add(_txtName, "text", "buyMenu");
	add(_txtArmor, "text", "buyMenu");
	add(_txtCost, "text", "buyMenu");
	add(_lstSoldiers, "list", "buyMenu");
	add(_btnOk, "button", "buyMenu");

	centerAllSurfaces();

	_window->setBackground(_game->getMod()->getSurface("BACK13.SCR"));

	_txtTitle->setBig();
	_txtTitle->setAlign(ALIGN_CENTER);
	_txtTitle->setText(tr("STR_POINT_BUY_SQUAD_TITLE"));

	_txtName->setText(tr("STR_POINT_BUY_NAME"));
	_txtArmor->setText(tr("STR_ARMOR"));
	_txtCost->setText(tr("STR_POINT_BUY_COST"));

	_lstSoldiers->setColumns(3, 150, 96, 40);
	_lstSoldiers->setSelectable(true);
	_lstSoldiers->setBackground(_window);
	_lstSoldiers->setMargin(2);
	_lstSoldiers->onMouseClick((ActionHandler)&PointBuySquadState::lstSoldiersClick);

	_btnOk->setText(tr("STR_OK"));
	_btnOk->onMouseClick((ActionHandler)&PointBuySquadState::btnOkClick);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuySquadState::btnOkClick, Options::keyOk);
	_btnOk->onKeyboardPress((ActionHandler)&PointBuySquadState::btnOkClick, Options::keyCancel);
}

/**
 *
 */
PointBuySquadState::~PointBuySquadState()
{
}

/**
 * Lists the soldiers with their armor and cost.
 */
void PointBuySquadState::init()
{
	State::init();
	_lstSoldiers->clearList();
	const std::vector<PointBuySoldier> &soldiers = _builder->getArmy().soldiers;
	for (std::vector<PointBuySoldier>::const_iterator i = soldiers.begin(); i != soldiers.end(); ++i)
	{
		std::string armor = i->armor.empty() ? i->soldier->getArmor()->getType() : i->armor;
		std::ostringstream cost;
		cost << _builder->getSoldierCost(*i);
		_lstSoldiers->addRow(3, i->soldier->getName(false, 20).c_str(), tr(armor).c_str(), cost.str().c_str());
	}
	std::ostringstream points;
	points << _builder->getPointsLeft();
	_txtPoints->setText(tr("STR_POINT_BUY_POINTS_LEFT").arg(points.str()));
}

/**
 * Returns to the army builder.
 * @param action Pointer to an action.
 */
void PointBuySquadState::btnOkClick(Action *)
{
	_game->popState();
}

/**
 * Opens the card of the clicked soldier.
 * @param action Pointer to an action.
 */
void PointBuySquadState::lstSoldiersClick(Action *)
{
	size_t row = _lstSoldiers->getSelectedRow();
	if (row < _builder->getArmy().soldiers.size())
	{
		_game->pushState(new PointBuySoldierState(_builder, row));
	}
}

}
