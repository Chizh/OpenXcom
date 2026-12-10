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
#include "PointBuyAuto.h"
#include <algorithm>
#include <cmath>
#include "ArmyBuilderState.h"
#include "../Engine/Game.h"
#include "../Engine/RNG.h"
#include "../Engine/Logger.h"
#include "../Mod/Mod.h"
#include "../Mod/Armor.h"
#include "../Mod/RuleItem.h"
#include "../Mod/RuleSoldier.h"
#include "../Mod/Unit.h"
#include "../Savegame/Soldier.h"
#include "../Savegame/EquipmentLayoutItem.h"

namespace OpenXcom
{
namespace PointBuyAuto
{
namespace
{

/// Turns a battle lasts, for counting how much ammo is enough.
const double TURNS = 6.0;
/// Armor of a typical alien, for X-COM weapons.
const double ALIEN_ARMOR = 20.0;
/// Armor of a typical X-COM soldier, for alien weapons.
const double XCOM_ARMOR = 30.0;
/// Power of a typical alien gun, for X-COM armor.
const double ALIEN_GUN = 70.0;
/// Power of a typical X-COM gun, for alien armor.
const double XCOM_GUN = 55.0;
/// How far a psi attack usually reaches across the map.
const double PSI_RANGE = 10.0;
/// Psi defense of a typical alien (psi strength plus 10).
const double ALIEN_PSI_DEFENSE = 50.0;
/// Psi defense of a typical recruit.
const double XCOM_PSI_DEFENSE = 60.0;
/// Psi attack of the aliens' psionic units, and how likely the enemy has some.
const double ALIEN_PSI_ATTACK = 50.0, ALIEN_PSI_ODDS = 0.5;
/// Psi attack of a trained X-COM psionic, and how likely the enemy has one.
const double XCOM_PSI_ATTACK = 50.0, XCOM_PSI_ODDS = 0.3;
/// A unit taken over counts as a kill plus a unit gained: twice the health
/// of a typical enemy (aliens are tougher than recruits). A panicked one
/// loses a turn or two.
const double ALIEN_CONTROL_WORTH = 150.0, XCOM_CONTROL_WORTH = 80.0;
const double PANIC_SHARE = 0.3;
/// Time units an alien psionic spends on one try.
const int ALIEN_PSI_TU = 25;
/// Psi attacks tried in a turn at most.
const int MAX_PSI_TRIES = 3;
/// Stat points trained in one go.
const int STAT_STEP = 5;
/// Spare clips go in the backpack, so a weapon has at most this many clips.
const int MAX_CLIPS = 4;

/// A weapon with the clips bought for it.
struct Kit
{
	const RuleItem *weapon, *ammo;
	int clips, cost;
};

/**
 * Average damage of one hit: damage rolls 0-200% of the power and the
 * armor is taken off.
 */
double hitDamage(double power, double armor)
{
	if (power <= 0) return 0;
	double top = 2 * power - armor;
	if (top <= 0) return 0;
	return top * top / (4 * power);
}

/**
 * How much punishment a unit takes before going down.
 */
double stayingPower(double health, double armor, double gun)
{
	double share = hitDamage(gun, armor) / gun;
	return health / std::max(share, 0.2);
}

/**
 * Average damage a unit deals in a turn with a weapon.
 * @param unlimited The weapon never runs dry (built into the unit).
 */
double firepower(const Kit &kit, const UnitStats &stats, double targetArmor, bool unlimited)
{
	const RuleItem *weapon = kit.weapon;
	if (!weapon) return 0;
	const RuleItem *round = kit.ammo ? kit.ammo : weapon;
	double power = round->getPower();
	if (weapon->getBattleType() == BT_MELEE && weapon->isStrengthApplied()) power += stats.strength;
	double damage = hitDamage(power, targetArmor);
	if (round->getExplosionRadius() > 0)
	{
		// hits a group and ignores cover
		damage *= 1.6;
	}
	double rate = 0;
	if (weapon->getBattleType() == BT_MELEE)
	{
		if (weapon->getTUMelee() > 0)
		{
			double percent = weapon->getFlatRate() ? weapon->getTUMelee() * 100.0 / std::max(1, stats.tu) : weapon->getTUMelee();
			double hits = std::floor(100.0 / percent);
			double skill = stats.melee > 0 ? stats.melee : 100;
			// has to walk up first, under fire, and gets fewer blows in
			rate = std::min(hits, 2.0) * std::min(1.0, weapon->getAccuracyMelee() * skill / 10000.0) * 0.4;
		}
	}
	else
	{
		int accuracy[3] = { weapon->getAccuracySnap(), weapon->getAccuracyAimed(), weapon->getAccuracyAuto() };
		int cost[3] = { weapon->getTUSnap(), weapon->getTUAimed(), weapon->getTUAuto() };
		int burst[3] = { 1, 1, std::max(1, weapon->getAutoShots()) };
		double ammo = 1e9;
		if (!unlimited && kit.ammo && kit.ammo->getClipSize() > 0)
		{
			ammo = kit.ammo->getClipSize() * kit.clips / TURNS;
		}
		for (int m = 0; m < 3; ++m)
		{
			if (accuracy[m] <= 0 || cost[m] <= 0) continue;
			double percent = weapon->getFlatRate() ? cost[m] * 100.0 / std::max(1, stats.tu) : cost[m];
			double shots = std::min(std::floor(100.0 / percent) * burst[m], ammo);
			rate = std::max(rate, shots * std::min(1.0, stats.firing * accuracy[m] / 10000.0));
		}
	}
	// quick units get into position, alert ones shoot back
	double agility = (0.6 + 0.4 * std::min(stats.tu, 80) / 80.0) * (1 + 0.3 * std::min(stats.reactions, 100) / 100.0);
	return rate * damage * agility;
}

/**
 * Chance that a psi attack works: attack minus distance plus 0-55
 * has to beat the defense.
 */
double psiChance(double attack, double defense)
{
	return std::max(0.0, std::min(1.0, (attack - PSI_RANGE + 55 - defense) / 55.0));
}

/**
 * Psi attack strength of a unit.
 */
double psiAttack(const UnitStats &stats)
{
	return stats.psiStrength * stats.psiSkill / 50.0;
}

/**
 * Psi defense of a unit.
 */
double psiDefense(const UnitStats &stats)
{
	return stats.psiStrength + (stats.psiSkill > 0 ? 10.0 + stats.psiSkill / 5.0 : 10.0);
}

/**
 * Average harm a psionic does in a turn, in hit points: units taken
 * over or panicked.
 * @param tuCost Time units for one try (flat).
 * @param controlWorth What taking over one enemy is worth.
 */
double psiPower(const UnitStats &stats, double enemyDefense, int tuCost, double controlWorth)
{
	if (stats.psiSkill <= 0 || tuCost <= 0) return 0;
	double tries = std::min(MAX_PSI_TRIES, stats.tu / tuCost);
	double control = psiChance(psiAttack(stats), enemyDefense + 20) * controlWorth;
	double panic = psiChance(psiAttack(stats), enemyDefense) * controlWorth * PANIC_SHARE;
	return tries * std::max(control, panic);
}

/**
 * A unit that can both shoot and use psi does one of them each turn,
 * mostly the stronger one.
 */
double combinedPower(double gun, double psi)
{
	return std::max(gun, psi) + 0.3 * std::min(gun, psi);
}

/**
 * Staying power lost to enemy psionics taking the unit over.
 */
double psiShield(const UnitStats &stats, double enemyAttack, double odds)
{
	double risk = psiChance(enemyAttack, psiDefense(stats) + 20);
	return 1.0 / (1.0 + odds * 2 * risk);
}

/**
 * What a unit adds to its army's strength.
 */
double worth(double fire, double stay)
{
	return std::sqrt(fire * stay);
}

/**
 * Lists every firearm for sale with every number of clips for it.
 */
std::vector<Kit> makeKits(Mod *mod, const PointBuyPrices &prices)
{
	std::vector<Kit> kits;
	for (PointBuyPrices::const_iterator i = prices.begin(); i != prices.end(); ++i)
	{
		RuleItem *weapon = mod->getItem(i->first);
		if (!weapon || i->second <= 0 || weapon->getBattleType() != BT_FIREARM) continue;
		std::vector<std::string> *compatible = weapon->getCompatibleAmmo();
		if (compatible->empty())
		{
			Kit kit = { weapon, 0, 0, i->second };
			kits.push_back(kit);
			continue;
		}
		for (PointBuyPrices::const_iterator j = prices.begin(); j != prices.end(); ++j)
		{
			RuleItem *ammo = mod->getItem(j->first);
			if (!ammo || j->second < 0 || std::find(compatible->begin(), compatible->end(), j->first) == compatible->end()) continue;
			for (int clips = 1; clips <= MAX_CLIPS; ++clips)
			{
				Kit kit = { weapon, ammo, clips, i->second + clips * j->second };
				kits.push_back(kit);
			}
		}
	}
	return kits;
}

/// The stats worth training, best first.
int UnitStats::* const TRAINED[] = { &UnitStats::firing, &UnitStats::health, &UnitStats::tu, &UnitStats::reactions, &UnitStats::psiStrength, &UnitStats::psiSkill };

/// An X-COM soldier being fitted out.
struct Trooper
{
	Soldier *soldier;
	int kit, armor;
	bool amp;
	UnitStats added;
	double fire, stay;
};

/// Everything the X-COM search needs.
struct XcomShop
{
	Mod *mod;
	const RulePointBuy *rules;
	std::vector<Kit> kits;
	std::vector<std::string> armors;
	/// The psi amp for sale, if any, with its price.
	RuleItem *amp;
	int ampCost;

	int cost(const Trooper &t) const
	{
		return rules->getSoldierCost() + rules->getStatsCost(t.added) + rules->getArmorCost(armors[t.armor]) + kits[t.kit].cost + (t.amp ? ampCost : 0);
	}

	void rate(Trooper &t) const
	{
		UnitStats stats = *t.soldier->getCurrentStats() + t.added;
		Armor *armor = t.armor == 0 ? t.soldier->getArmor() : mod->getArmor(armors[t.armor]);
		double psi = t.amp ? psiPower(stats, ALIEN_PSI_DEFENSE, amp->getTUUse(), ALIEN_CONTROL_WORTH) : 0;
		t.fire = combinedPower(firepower(kits[t.kit], stats, ALIEN_ARMOR, false), psi);
		t.stay = stayingPower(stats.health, armor ? armor->getFrontArmor() : 0, ALIEN_GUN) * psiShield(stats, ALIEN_PSI_ATTACK, ALIEN_PSI_ODDS);
	}

	/**
	 * Keeps making the change that adds the most strength per point, or
	 * just the most strength (big steps), or saves points without losing
	 * any, until nothing more helps. Small steps are cheap upgrades;
	 * big steps find the costly ones, like taking up psionics.
	 */
	void improve(std::vector<Trooper> &squad, int &spent, int budget, bool bigSteps) const
	{
		for (;;)
		{
			double bestKey = 0;
			size_t bestIndex = 0;
			int bestChange = 0;
			Trooper best = squad[0];
			for (size_t i = 0; i < squad.size(); ++i)
			{
				const Trooper &t = squad[i];
				int base = cost(t);
				double now = worth(t.fire, t.stay);
				std::vector<Trooper> candidates;
				for (size_t k = 0; k < kits.size(); ++k)
				{
					if ((int)k == t.kit) continue;
					Trooper c = t;
					c.kit = k;
					candidates.push_back(c);
				}
				for (size_t a = 0; a < armors.size(); ++a)
				{
					if ((int)a == t.armor) continue;
					Trooper c = t;
					c.armor = a;
					candidates.push_back(c);
				}
				UnitStats caps = t.soldier->getRules()->getStatCaps();
				// psi only pays with an amp and some skill, so they're bought together
				if (amp)
				{
					Trooper c = t;
					c.amp = !t.amp;
					candidates.push_back(c);
					for (int skill = 20; !t.amp && skill <= 80; skill += 20)
					{
						Trooper d = c;
						d.added.psiSkill = skill;
						if (t.soldier->getCurrentStats()->psiSkill + skill <= caps.psiSkill) candidates.push_back(d);
					}
				}
				for (size_t s = 0; s < sizeof(TRAINED) / sizeof(TRAINED[0]); ++s)
				{
					Trooper c = t;
					c.added.*TRAINED[s] += STAT_STEP;
					if (t.soldier->getCurrentStats()->*TRAINED[s] + c.added.*TRAINED[s] > caps.*TRAINED[s]) continue;
					candidates.push_back(c);
				}
				for (std::vector<Trooper>::iterator c = candidates.begin(); c != candidates.end(); ++c)
				{
					int change = cost(*c) - base;
					if (spent + change > budget) continue;
					rate(*c);
					double gain = worth(c->fire, c->stay) - now;
					if (gain <= 1e-9) continue;
					double key = change <= 0 ? 1e30 + gain : (bigSteps ? gain : gain / change);
					if (key > bestKey)
					{
						bestKey = key;
						bestIndex = i;
						bestChange = change;
						best = *c;
					}
				}
			}
			if (bestKey <= 0) return;
			squad[bestIndex] = best;
			spent += bestChange;
		}
	}
};

/// An alien unit with one way of arming it.
struct AlienOption
{
	std::string type;
	Kit kit;
	bool builtIn;
	int cost;
	double fire, stay;
};

/**
 * Lists every alien for sale with every way of arming it.
 */
std::vector<AlienOption> makeAlienOptions(Mod *mod, const RulePointBuy *rules)
{
	std::vector<Kit> kits = makeKits(mod, rules->getAlienItems());
	std::vector<AlienOption> options;
	const PointBuyPrices &units = rules->getAlienUnits();
	for (PointBuyPrices::const_iterator i = units.begin(); i != units.end(); ++i)
	{
		Unit *unit = mod->getUnit(i->first);
		if (!unit || i->second <= 0) continue;
		const UnitStats &stats = *unit->getStats();
		Armor *armor = mod->getArmor(unit->getArmor());
		double stay = stayingPower(stats.health, armor ? armor->getFrontArmor() : 0, XCOM_GUN) * psiShield(stats, XCOM_PSI_ATTACK, XCOM_PSI_ODDS);
		// leaders and ethereals are born psionics
		double psi = psiPower(stats, XCOM_PSI_DEFENSE, ALIEN_PSI_TU, XCOM_CONTROL_WORTH);

		// terror units fight with what they're born with
		RuleItem *own = 0;
		if (!unit->getBuiltInWeapons().empty())
		{
			const std::vector<std::string> &builtIn = unit->getBuiltInWeapons().back();
			for (std::vector<std::string>::const_iterator j = builtIn.begin(); j != builtIn.end() && !own; ++j)
			{
				RuleItem *item = mod->getItem(*j);
				if (item && (item->getBattleType() == BT_FIREARM || item->getBattleType() == BT_MELEE)) own = item;
			}
		}
		if (!own && unit->isLivingWeapon() && unit->getRace().size() > 4)
		{
			own = mod->getItem(unit->getRace().substr(4) + "_WEAPON");
		}
		if (own || unit->isLivingWeapon())
		{
			Kit kit = { own, 0, 0, 0 };
			if (own && !own->getCompatibleAmmo()->empty())
			{
				kit.ammo = mod->getItem(own->getCompatibleAmmo()->front());
			}
			double fire = combinedPower(firepower(kit, stats, XCOM_ARMOR, true), psi);
			AlienOption option = { i->first, kit, true, i->second, fire, fire > 0 ? stay : stay * 0.3 };
			options.push_back(option);
			continue;
		}
		// an unarmed alien is not much more than a decoy
		Kit none = { 0, 0, 0, 0 };
		AlienOption unarmed = { i->first, none, false, i->second, psi, psi > 0 ? stay : stay * 0.3 };
		options.push_back(unarmed);
		for (std::vector<Kit>::const_iterator k = kits.begin(); k != kits.end(); ++k)
		{
			AlienOption option = { i->first, *k, false, i->second + k->cost, combinedPower(firepower(*k, stats, XCOM_ARMOR, false), psi), stay };
			options.push_back(option);
		}
	}
	return options;
}

}

/**
 * Recruits, trains, arms and armors the strongest X-COM squad the budget
 * buys. Squads of every size are tried; each is fitted out greedily.
 * Each soldier gets an equipment layout so he picks up his own kit.
 * @param game Game, for recruiting.
 * @param budget Points to spend.
 * @param maxSoldiers Most soldiers the craft carries.
 * @param soldiers Receives the squad.
 * @param items Receives the equipment for the craft.
 */
void buildXcom(Game *game, int budget, int maxSoldiers, std::vector<PointBuySoldier> &soldiers, std::map<std::string, int> &items)
{
	XcomShop shop;
	shop.mod = game->getMod();
	shop.rules = shop.mod->getPointBuy();
	shop.kits = makeKits(shop.mod, shop.rules->getXcomItems());
	if (shop.kits.empty()) return;
	shop.armors.push_back("");
	const PointBuyPrices &armors = shop.rules->getArmors();
	for (PointBuyPrices::const_iterator i = armors.begin(); i != armors.end(); ++i)
	{
		if (i->second > 0 && shop.mod->getArmor(i->first)) shop.armors.push_back(i->first);
	}
	shop.amp = 0;
	shop.ampCost = 0;
	const PointBuyPrices &gear = shop.rules->getXcomItems();
	for (PointBuyPrices::const_iterator i = gear.begin(); i != gear.end(); ++i)
	{
		RuleItem *item = shop.mod->getItem(i->first);
		if (item && i->second > 0 && item->getBattleType() == BT_PSIAMP && item->getFlatRate())
		{
			shop.amp = item;
			shop.ampCost = i->second;
			break;
		}
	}
	int cheapest = 0;
	for (size_t k = 1; k < shop.kits.size(); ++k)
	{
		if (shop.kits[k].cost < shop.kits[cheapest].cost) cheapest = k;
	}
	int most = std::min(maxSoldiers, budget / (shop.rules->getSoldierCost() + shop.kits[cheapest].cost));
	if (most <= 0) return;

	// recruits for the biggest squad; the best shots are kept in smaller ones
	const std::vector<std::string> &types = shop.mod->getSoldiersList();
	std::vector<Soldier*> recruits;
	for (int i = 0; i < most; ++i)
	{
		recruits.push_back(shop.mod->genSoldier(game->getSavedGame(), types.at(RNG::generate(0, types.size() - 1))));
	}
	struct BetterShot
	{
		bool operator()(Soldier *a, Soldier *b) const { return a->getCurrentStats()->firing > b->getCurrentStats()->firing; }
	};
	std::sort(recruits.begin(), recruits.end(), BetterShot());

	std::vector<Trooper> best;
	int bestSpent = 0;
	double bestScore = -1;
	for (int n = 1; n <= most; ++n)
	{
		for (int pass = 0; pass < 2; ++pass)
		{
			std::vector<Trooper> squad;
			int spent = 0;
			for (int i = 0; i < n; ++i)
			{
				Trooper t = { recruits[i], cheapest, 0, false, UnitStats(), 0, 0 };
				shop.rate(t);
				spent += shop.cost(t);
				squad.push_back(t);
			}
			if (spent > budget) break;
			shop.improve(squad, spent, budget, pass == 1);
			double score = 0;
			for (size_t i = 0; i < squad.size(); ++i)
			{
				score += worth(squad[i].fire, squad[i].stay);
			}
			if (score > bestScore)
			{
				bestScore = score;
				best = squad;
				bestSpent = spent;
			}
		}
	}

	// grenades with what's left
	std::string grenade = "STR_GRENADE";
	int grenadeCost = 0;
	const PointBuyPrices &prices = shop.rules->getXcomItems();
	for (PointBuyPrices::const_iterator i = prices.begin(); i != prices.end(); ++i)
	{
		if (i->first == grenade && shop.mod->getItem(grenade)) grenadeCost = i->second;
	}

	for (size_t i = 0; i < best.size(); ++i)
	{
		const Trooper &t = best[i];
		const Kit &kit = shop.kits[t.kit];
		PointBuySoldier bought;
		bought.soldier = t.soldier;
		bought.added = t.added;
		bought.armor = shop.armors[t.armor];
		soldiers.push_back(bought);

		std::vector<EquipmentLayoutItem*> *layout = t.soldier->getEquipmentLayout();
		for (std::vector<EquipmentLayoutItem*>::iterator j = layout->begin(); j != layout->end(); ++j) delete *j;
		layout->clear();
		std::string weapon = kit.weapon->getType();
		std::string ammo = kit.ammo ? kit.ammo->getType() : "NONE";
		layout->push_back(new EquipmentLayoutItem(weapon, "STR_RIGHT_HAND", 0, 0, ammo, -1));
		items[weapon] += 1;
		if (kit.ammo)
		{
			items[ammo] += kit.clips;
			for (int c = 1; c < kit.clips; ++c)
			{
				layout->push_back(new EquipmentLayoutItem(ammo, "STR_BACK_PACK", c - 1, 0, "NONE", -1));
			}
		}
		if (t.amp)
		{
			items[shop.amp->getType()] += 1;
			layout->push_back(new EquipmentLayoutItem(shop.amp->getType(), "STR_LEFT_HAND", 0, 0, "NONE", -1));
		}
		if (grenadeCost > 0 && bestSpent + grenadeCost <= budget)
		{
			bestSpent += grenadeCost;
			items[grenade] += 1;
			layout->push_back(new EquipmentLayoutItem(grenade, "STR_BELT", 0, 0, "NONE", -1));
		}
	}
	for (size_t i = best.size(); i < recruits.size(); ++i)
	{
		delete recruits[i];
	}
	for (size_t i = 0; i < best.size(); ++i)
	{
		const Kit &kit = shop.kits[best[i].kit];
		Log(LOG_INFO) << "Auto squad: " << shop.armors[best[i].armor] << " " << kit.weapon->getType()
			<< (kit.ammo ? " + " + kit.ammo->getType() : std::string()) << " x" << kit.clips
			<< " firing+" << best[i].added.firing << " health+" << best[i].added.health
			<< " tu+" << best[i].added.tu << " reactions+" << best[i].added.reactions
			<< (best[i].amp ? " psi amp" : "") << " psiSkill+" << best[i].added.psiSkill << " psiStrength+" << best[i].added.psiStrength;
	}
	Log(LOG_INFO) << "Auto squad: " << best.size() << " soldiers, " << bestSpent << "/" << budget << " points";
}

/**
 * Picks and arms the strongest alien force the budget buys. Forces of every
 * size are tried: the units are added one by one, then swapped and re-armed
 * while that makes the force stronger.
 * @param mod Mod with the units and items.
 * @param budget Points to spend.
 * @param maxAliens Most aliens allowed.
 * @param aliens Receives the force.
 */
void buildAliens(Mod *mod, int budget, int maxAliens, std::vector<PointBuyAlien> &aliens)
{
	const RulePointBuy *rules = mod->getPointBuy();
	std::vector<AlienOption> options = makeAlienOptions(mod, rules);
	if (options.empty()) return;
	int cheapest = options[0].cost;
	for (size_t o = 1; o < options.size(); ++o) cheapest = std::min(cheapest, options[o].cost);

	std::vector<int> best;
	int bestSpent = 0;
	double bestScore = -1;
	for (int pass = 0; pass < 2; ++pass)
	for (int n = 1; n <= maxAliens && n * cheapest <= budget; ++n)
	{
		std::vector<int> force;
		int spent = 0;
		double score = 0;
		// add the units one by one, leaving room for the rest
		for (int i = 0; i < n; ++i)
		{
			double bestKey = -1;
			int pick = -1;
			int room = budget - spent - (n - i - 1) * cheapest;
			for (size_t o = 0; o < options.size(); ++o)
			{
				const AlienOption &opt = options[o];
				if (opt.cost > room) continue;
				double key = (worth(opt.fire, opt.stay) + 1e-6 * opt.stay) / opt.cost;
				if (key > bestKey)
				{
					bestKey = key;
					pick = o;
				}
			}
			if (pick < 0) break;
			force.push_back(pick);
			spent += options[pick].cost;
			score += worth(options[pick].fire, options[pick].stay);
		}
		if ((int)force.size() < n) break;
		// then swap units for better ones while it pays
		for (;;)
		{
			double bestKey = 0;
			size_t bestIndex = 0;
			int bestPick = -1;
			for (size_t i = 0; i < force.size(); ++i)
			{
				const AlienOption &now = options[force[i]];
				double nowWorth = worth(now.fire, now.stay);
				for (size_t o = 0; o < options.size(); ++o)
				{
					const AlienOption &opt = options[o];
					int change = opt.cost - now.cost;
					if ((int)o == force[i] || spent + change > budget) continue;
					double gain = worth(opt.fire, opt.stay) - nowWorth;
					if (gain <= 1e-9) continue;
					double key = change <= 0 ? 1e30 + gain : (pass == 1 ? gain : gain / change);
					if (key > bestKey)
					{
						bestKey = key;
						bestIndex = i;
						bestPick = o;
					}
				}
			}
			if (bestPick < 0) break;
			const AlienOption &now = options[force[bestIndex]];
			const AlienOption &opt = options[bestPick];
			spent += opt.cost - now.cost;
			score += worth(opt.fire, opt.stay) - worth(now.fire, now.stay);
			force[bestIndex] = bestPick;
		}
		if (score > bestScore)
		{
			bestScore = score;
			best = force;
			bestSpent = spent;
		}
	}

	// alien grenades with what's left, for the armed ones
	int grenadeCost = rules->getAlienItemCost("STR_ALIEN_GRENADE");
	if (!mod->getItem("STR_ALIEN_GRENADE")) grenadeCost = 0;
	for (size_t i = 0; i < best.size(); ++i)
	{
		const AlienOption &opt = options[best[i]];
		PointBuyAlien alien;
		alien.type = opt.type;
		if (!opt.builtIn && opt.kit.weapon)
		{
			alien.gear.push_back(std::make_pair(opt.kit.weapon->getType(), 1));
			if (opt.kit.ammo) alien.gear.push_back(std::make_pair(opt.kit.ammo->getType(), opt.kit.clips));
			if (grenadeCost > 0 && bestSpent + grenadeCost <= budget)
			{
				bestSpent += grenadeCost;
				alien.gear.push_back(std::make_pair(std::string("STR_ALIEN_GRENADE"), 1));
			}
		}
		aliens.push_back(alien);
		Log(LOG_INFO) << "Auto force: " << opt.type << (opt.kit.weapon && !opt.builtIn ? " " + opt.kit.weapon->getType() : std::string())
			<< (opt.kit.ammo && !opt.builtIn ? " + " + opt.kit.ammo->getType() : std::string()) << (opt.builtIn ? "" : " x") << (opt.builtIn ? 0 : opt.kit.clips);
	}
	Log(LOG_INFO) << "Auto force: " << best.size() << " aliens, " << bestSpent << "/" << budget << " points";
}

}
}
