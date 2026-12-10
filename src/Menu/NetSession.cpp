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
#include "NetSession.h"
#include <fstream>
#include <sstream>
#include <yaml-cpp/yaml.h>
#include <SDL.h>
#include "MainMenuState.h"
#include "../Engine/Game.h"
#include "../Engine/Options.h"
#include "../Engine/Screen.h"
#include "../Engine/Logger.h"
#include "../Engine/Exception.h"
#include "../Mod/Mod.h"
#include "../Mod/RulePointBuy.h"
#include "../Savegame/SavedGame.h"
#include "../Savegame/SavedBattleGame.h"
#include "../Battlescape/BattlescapeState.h"
#include "../Battlescape/NextTurnState.h"

namespace OpenXcom
{

const char *NetSession::SETUP = "SETUP";
const char *NetSession::ARMY = "ARMY";
const char *NetSession::TURN = "TURN";
const char *NetSession::ABORT = "ABORT";

namespace
{
const char *PROTOCOL = "1";
/// Seconds to wait for the server to answer.
const unsigned int ANSWER_TIMEOUT = 5000;
/// Milliseconds between reconnection attempts.
const unsigned int RECONNECT_DELAY = 3000;
/// The battle is passed through these files, away from the player's saves.
const char *OUTGOING_FILE = "network-turn-out.yml";
const char *INCOMING_FILE = "network-turn-in.yml";
const char *SETTINGS_FILE = "network.cfg";
}

NetSession::NetSession() : _active(false), _inRoom(false), _peerHere(false), _localPlayer(0), _lastAttempt(0)
{
}

/**
 * Gets the session of this game.
 * @return The session.
 */
NetSession &NetSession::get()
{
	static NetSession session;
	return session;
}

/**
 * Connects to the server and asks for the room: a new one for a host
 * starting out, or the known one when joining or coming back.
 * @param error Filled with the reason on failure.
 * @return True if the request was sent.
 */
bool NetSession::connect(std::string &error)
{
	_inRoom = false;
	_peerHere = false;
	_lastAttempt = SDL_GetTicks();
	if (!_client.connect(_server, error))
	{
		return false;
	}
	_client.send(std::string("HELLO ") + PROTOCOL);
	if (_code.empty())
	{
		_client.send("HOST");
	}
	else
	{
		_client.send("JOIN " + _code);
	}
	return true;
}

/**
 * Opens a room as host, or joins a room as guest, and waits until the
 * server has seated this game in it.
 * @param server Server address, "host:port".
 * @param host True to open a room, false to join one.
 * @param code Room code to join.
 * @param error Filled with the reason on failure.
 * @return True if this game is in the room.
 */
bool NetSession::start(const std::string &server, bool host, const std::string &code, std::string &error)
{
	close();
	_server = server;
	_code = host ? "" : code;
	_localPlayer = host ? 0 : 1;
	_error.clear();
	if (!connect(error))
	{
		return false;
	}
	unsigned int started = SDL_GetTicks();
	while (SDL_GetTicks() - started < ANSWER_TIMEOUT)
	{
		std::string command, body;
		if (!_client.poll(command, body))
		{
			if (!_client.isConnected())
			{
				break;
			}
			SDL_Delay(10);
			continue;
		}
		std::istringstream words(command);
		std::string word, roomCode, role;
		words >> word;
		if (word == "ROOM")
		{
			words >> roomCode >> role;
			_code = roomCode;
			_inRoom = true;
			_active = true;
			saveSettings(_server, _code);
			Log(LOG_INFO) << "Network: in room " << _code << " as " << role;
			return true;
		}
		if (word == "ERROR")
		{
			words >> _error;
			error = _error;
			_client.disconnect();
			return false;
		}
	}
	error = "the server did not answer";
	_client.disconnect();
	return false;
}

/**
 * Leaves the online battle.
 */
void NetSession::close()
{
	_client.disconnect();
	_active = false;
	_inRoom = false;
	_peerHere = false;
	_outbox.clear();
}

/**
 * Sends a game message now, or keeps it until the connection is back.
 * @param message The message.
 */
void NetSession::deliver(const std::string &message)
{
	if (!isOnline() || !_client.send("SEND", message, true))
	{
		_outbox.push_back(message);
	}
}

/**
 * Sends a game message to the other player. The server keeps it
 * for him if he is not connected right now.
 * @param type Message type.
 * @param payload Message contents.
 */
void NetSession::send(const std::string &type, const std::string &payload)
{
	if (!_active) return;
	deliver(type + "\n" + payload);
}

/**
 * Handles what the server sent and keeps the connection up.
 * Call it often while waiting for the other player.
 * @param type Filled with the type of a game message.
 * @param payload Filled with its contents.
 * @return True if a game message arrived.
 */
bool NetSession::update(std::string &type, std::string &payload)
{
	if (!_active) return false;
	if (!_client.isConnected() && SDL_GetTicks() - _lastAttempt > RECONNECT_DELAY)
	{
		std::string error;
		if (!connect(error))
		{
			Log(LOG_WARNING) << "Network: " << error;
		}
	}
	std::string command, body;
	while (_client.poll(command, body))
	{
		std::istringstream words(command);
		std::string word;
		words >> word;
		if (word == "ROOM")
		{
			_inRoom = true;
			_error.clear();
			std::vector<std::string> waiting;
			waiting.swap(_outbox);
			for (std::vector<std::string>::iterator i = waiting.begin(); i != waiting.end(); ++i)
			{
				deliver(*i);
			}
		}
		else if (word == "PEER_JOINED")
		{
			_peerHere = true;
		}
		else if (word == "PEER_LEFT")
		{
			_peerHere = false;
		}
		else if (word == "ERROR")
		{
			words >> _error;
			Log(LOG_WARNING) << "Network: server error " << _error;
		}
		else if (word == "DATA")
		{
			size_t newline = body.find('\n');
			type = body.substr(0, newline);
			payload = newline == std::string::npos ? "" : body.substr(newline + 1);
			return true;
		}
	}
	return false;
}

/**
 * Sends the battle to the other player. Called at the end of a turn,
 * once the sides have been traded and it is his turn.
 * @param game Pointer to the game.
 */
void NetSession::sendTurn(Game *game)
{
	game->getSavedGame()->save(OUTGOING_FILE);
	std::string path = Options::getMasterUserFolder() + OUTGOING_FILE;
	std::ifstream in(path.c_str(), std::ios::in | std::ios::binary);
	std::ostringstream contents;
	contents << in.rdbuf();
	send(TURN, contents.str());
	Log(LOG_INFO) << "Network: sent turn " << game->getSavedGame()->getSavedBattle()->getTurn() << " (" << contents.str().size() << " bytes)";
}

/**
 * Takes over the battle the other player sent and starts this
 * player's turn, as if the battle had been loaded from a save.
 * @param game Pointer to the game.
 * @param payload The battle.
 * @param error Filled with the reason on failure.
 * @return True if the battle is on.
 */
bool NetSession::enterTurn(Game *game, const std::string &payload, std::string &error)
{
	std::string path = Options::getMasterUserFolder() + INCOMING_FILE;
	{
		std::ofstream out(path.c_str(), std::ios::out | std::ios::binary | std::ios::trunc);
		out << payload;
		if (!out)
		{
			error = "cannot write " + path;
			return false;
		}
	}
	SavedGame *save = new SavedGame();
	try
	{
		save->load(INCOMING_FILE, game->getMod());
	}
	catch (Exception &e)
	{
		error = e.what();
		delete save;
		return false;
	}
	catch (YAML::Exception &e)
	{
		error = e.what();
		delete save;
		return false;
	}
	if (!save->getSavedBattle())
	{
		error = "no battle in the received game";
		delete save;
		return false;
	}

	game->setState(new MainMenuState);
	game->setSavedGame(save);
	save->getSavedBattle()->loadMapResources(game->getMod());
	Options::baseXResolution = Options::baseXBattlescape;
	Options::baseYResolution = Options::baseYBattlescape;
	game->getScreen()->resetDisplay(false);
	BattlescapeState *bs = new BattlescapeState;
	game->pushState(bs);
	save->getSavedBattle()->setBattleState(bs);
	game->pushState(new NextTurnState(save->getSavedBattle(), bs));
	Log(LOG_INFO) << "Network: received turn " << save->getSavedBattle()->getTurn() << " (" << payload.size() << " bytes)";
	return true;
}

/**
 * Encodes the alien force for the host, who generates the battle.
 * @param aliens The aliens with their gear.
 * @return YAML text.
 */
std::string NetSession::encodeAliens(const std::vector<PointBuyAlien> &aliens)
{
	YAML::Node node;
	for (std::vector<PointBuyAlien>::const_iterator i = aliens.begin(); i != aliens.end(); ++i)
	{
		YAML::Node alien;
		alien["type"] = i->type;
		for (PointBuyPrices::const_iterator g = i->gear.begin(); g != i->gear.end(); ++g)
		{
			YAML::Node item;
			item["item"] = g->first;
			item["qty"] = g->second;
			alien["gear"].push_back(item);
		}
		node["aliens"].push_back(alien);
	}
	YAML::Emitter out;
	out << node;
	return out.c_str();
}

/**
 * Decodes the alien force sent by the guest.
 * @param payload YAML text.
 * @return The aliens with their gear.
 */
std::vector<PointBuyAlien> NetSession::decodeAliens(const std::string &payload)
{
	std::vector<PointBuyAlien> aliens;
	YAML::Node node = YAML::Load(payload);
	if (const YAML::Node &list = node["aliens"])
	{
		for (YAML::const_iterator i = list.begin(); i != list.end(); ++i)
		{
			PointBuyAlien alien;
			alien.type = (*i)["type"].as<std::string>();
			if (const YAML::Node &gear = (*i)["gear"])
			{
				for (YAML::const_iterator g = gear.begin(); g != gear.end(); ++g)
				{
					alien.gear.push_back(std::make_pair((*g)["item"].as<std::string>(), (*g)["qty"].as<int>()));
				}
			}
			aliens.push_back(alien);
		}
	}
	return aliens;
}

/**
 * Loads the server address and room code used last time.
 * @param server Filled with the server address.
 * @param code Filled with the room code.
 */
void NetSession::loadSettings(std::string &server, std::string &code)
{
	server = "localhost:7777";
	code = "";
	try
	{
		YAML::Node node = YAML::LoadFile(Options::getUserFolder() + SETTINGS_FILE);
		server = node["server"].as<std::string>(server);
		code = node["code"].as<std::string>(code);
	}
	catch (...)
	{
	}
}

/**
 * Remembers the server address and room code for next time.
 * @param server Server address.
 * @param code Room code.
 */
void NetSession::saveSettings(const std::string &server, const std::string &code)
{
	YAML::Node node;
	node["server"] = server;
	node["code"] = code;
	YAML::Emitter out;
	out << node;
	std::ofstream file((Options::getUserFolder() + SETTINGS_FILE).c_str());
	file << out.c_str() << std::endl;
}

}
