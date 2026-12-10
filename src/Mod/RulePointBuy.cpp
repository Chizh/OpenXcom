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
#include "RulePointBuy.h"

namespace OpenXcom
{

RulePointBuy::RulePointBuy() : _defaultBudget(0), _maxAliens(30), _soldierCost(0)
{
}

/**
 * Loads a list of "- type: cost" entries. A price for a type that is
 * already listed replaces the old one, so mods can rebalance single entries;
 * a negative cost removes the type from sale.
 * @param node YAML sequence of single-key maps.
 * @param prices Price list to update.
 */
void RulePointBuy::loadPrices(const YAML::Node &node, PointBuyPrices &prices)
{
	for (YAML::const_iterator i = node.begin(); i != node.end(); ++i)
	{
		for (YAML::const_iterator j = i->begin(); j != i->end(); ++j)
		{
			std::string type = j->first.as<std::string>();
			int cost = j->second.as<int>();
			PointBuyPrices::iterator k = prices.begin();
			while (k != prices.end() && k->first != type) ++k;
			if (cost < 0)
			{
				if (k != prices.end()) prices.erase(k);
			}
			else if (k != prices.end())
			{
				k->second = cost;
			}
			else
			{
				prices.push_back(std::make_pair(type, cost));
			}
		}
	}
}

/**
 * Loads the point-buy rules from a YAML file.
 * @param node YAML node.
 */
void RulePointBuy::load(const YAML::Node &node)
{
	_budgets = node["budgets"].as< std::vector<int> >(_budgets);
	_defaultBudget = node["defaultBudget"].as<int>(_defaultBudget);
	_maxAliens = node["maxAliens"].as<int>(_maxAliens);
	_soldierCost = node["soldierCost"].as<int>(_soldierCost);
	_statCosts = node["statCosts"].as<UnitStats>(_statCosts);
	loadPrices(node["armors"], _armors);
	loadPrices(node["xcomItems"], _xcomItems);
	loadPrices(node["alienUnits"], _alienUnits);
	loadPrices(node["alienItems"], _alienItems);
	if (_defaultBudget < 0 || _defaultBudget >= (int)_budgets.size())
	{
		_defaultBudget = 0;
	}
}

/**
 * Gets the price of the stats bought for a soldier.
 * @param added Points added to each stat.
 * @return Price.
 */
int RulePointBuy::getStatsCost(const UnitStats &added) const
{
	const UnitStats &c = _statCosts;
	return added.tu * c.tu + added.stamina * c.stamina + added.health * c.health + added.bravery * c.bravery +
		added.reactions * c.reactions + added.firing * c.firing + added.throwing * c.throwing + added.strength * c.strength +
		added.psiStrength * c.psiStrength + added.psiSkill * c.psiSkill + added.melee * c.melee;
}

/**
 * Gets the price of an armor.
 * @param type Armor type.
 * @return Price, 0 if the armor is not for sale.
 */
int RulePointBuy::getArmorCost(const std::string &type) const
{
	for (PointBuyPrices::const_iterator i = _armors.begin(); i != _armors.end(); ++i)
	{
		if (i->first == type) return i->second;
	}
	return 0;
}

namespace
{
int findPrice(const PointBuyPrices &prices, const std::string &type)
{
	for (PointBuyPrices::const_iterator i = prices.begin(); i != prices.end(); ++i)
	{
		if (i->first == type) return i->second;
	}
	return 0;
}
}

/**
 * Gets the price of an alien unit.
 * @param type Unit type.
 * @return Price, 0 if it is not for sale.
 */
int RulePointBuy::getAlienUnitCost(const std::string &type) const
{
	return findPrice(_alienUnits, type);
}

/**
 * Gets the price of an alien item.
 * @param type Item type.
 * @return Price, 0 if it is not for sale.
 */
int RulePointBuy::getAlienItemCost(const std::string &type) const
{
	return findPrice(_alienItems, type);
}

/**
 * Gets the price of an alien with everything it carries.
 * @param alien Bought alien.
 * @return Price.
 */
int RulePointBuy::getAlienCost(const PointBuyAlien &alien) const
{
	int cost = getAlienUnitCost(alien.type);
	for (PointBuyPrices::const_iterator i = alien.gear.begin(); i != alien.gear.end(); ++i)
	{
		cost += getAlienItemCost(i->first) * i->second;
	}
	return cost;
}

}
