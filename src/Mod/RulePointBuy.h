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
#include <yaml-cpp/yaml.h>
#include <vector>
#include <string>
#include <utility>
#include "Unit.h"

namespace OpenXcom
{

/// A list of (rule type, cost) pairs, kept in the order of the ruleset.
typedef std::vector<std::pair<std::string, int> > PointBuyPrices;

/// An alien bought by the alien player, with the gear bought for it.
struct PointBuyAlien
{
	/// Alien unit type.
	std::string type;
	/// Items carried, as (type, quantity): weapons, clips, grenades...
	PointBuyPrices gear;
};

/**
 * Prices for the two-player "New Battle" mode, where each side
 * assembles its army from a points budget instead of getting
 * a random one. Loaded from the "pointBuy" section of a ruleset.
 */
class RulePointBuy
{
private:
	std::vector<int> _budgets;
	int _defaultBudget, _maxAliens;
	int _soldierCost;
	UnitStats _statCosts;
	PointBuyPrices _armors, _xcomItems, _alienUnits, _alienItems;
	/// Loads a "type: cost" map, replacing prices already present.
	static void loadPrices(const YAML::Node &node, PointBuyPrices &prices);
public:
	/// Creates blank point-buy rules.
	RulePointBuy();
	/// Loads the rules from YAML.
	void load(const YAML::Node &node);
	/// Gets the budgets players can pick from.
	const std::vector<int> &getBudgets() const { return _budgets; }
	/// Gets the index of the budget selected by default.
	int getDefaultBudget() const { return _defaultBudget; }
	/// Gets the most aliens one army may have.
	int getMaxAliens() const { return _maxAliens; }
	/// Gets the price of a fresh recruit.
	int getSoldierCost() const { return _soldierCost; }
	/// Gets the price of one point of each soldier stat.
	const UnitStats &getStatCosts() const { return _statCosts; }
	/// Gets the price of the stats added to a soldier.
	int getStatsCost(const UnitStats &added) const;
	/// Gets the price of an alien unit, 0 if it is not for sale.
	int getAlienUnitCost(const std::string &type) const;
	/// Gets the price of an alien item, 0 if it is not for sale.
	int getAlienItemCost(const std::string &type) const;
	/// Gets the price of an alien with its gear.
	int getAlienCost(const PointBuyAlien &alien) const;
	/// Gets the price of an armor, 0 if it is not for sale.
	int getArmorCost(const std::string &type) const;
	/// Gets the armor prices (armor types).
	const PointBuyPrices &getArmors() const { return _armors; }
	/// Gets the X-COM equipment prices (item types).
	const PointBuyPrices &getXcomItems() const { return _xcomItems; }
	/// Gets the alien unit prices (unit types).
	const PointBuyPrices &getAlienUnits() const { return _alienUnits; }
	/// Gets the alien equipment prices (item types).
	const PointBuyPrices &getAlienItems() const { return _alienItems; }
};

}
