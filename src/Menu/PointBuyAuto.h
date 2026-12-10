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
#include <map>
#include <string>
#include <vector>
#include "../Mod/RulePointBuy.h"

namespace OpenXcom
{

class Game;
class Mod;
struct PointBuySoldier;

/**
 * Spends a point-buy budget automatically, looking for the strongest army
 * it can afford. Each unit is worth the square root of its firepower times
 * its staying power, and the army is scored by the square of its units'
 * worth (Lanchester's square law), which weighs many cheap units against a
 * few well-equipped ones and gives nothing for units that can't fight.
 */
namespace PointBuyAuto
{
	/// Recruits, trains, arms and armors an X-COM squad.
	void buildXcom(Game *game, int budget, int maxSoldiers, std::vector<PointBuySoldier> &soldiers, std::map<std::string, int> &items);
	/// Picks and arms an alien force.
	void buildAliens(Mod *mod, int budget, int maxAliens, std::vector<PointBuyAlien> &aliens);
}

}
