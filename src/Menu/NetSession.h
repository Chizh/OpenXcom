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
#include <string>
#include <vector>
#include "../Engine/NetClient.h"

namespace OpenXcom
{

class Game;
class SavedGame;
struct PointBuyAlien;

/**
 * The online two-player battle this game is taking part in, if any.
 * The host plays X-COM, the guest plays the aliens; the two games talk
 * through an openxcom-server relay and swap the battle at the end of
 * each turn. A lost connection is picked up again with the room code.
 */
class NetSession
{
private:
	NetClient _client;
	bool _active, _inRoom, _peerHere;
	int _localPlayer;
	std::string _server, _code, _error;
	std::vector<std::string> _outbox;
	unsigned int _lastAttempt;
	NetSession();
	/// Sends a game message now, or keeps it for after reconnecting.
	void deliver(const std::string &message);
	/// Connects and introduces this game to the server.
	bool connect(std::string &error);
public:
	/// Game message types.
	static const char *SETUP, *ARMY, *TURN, *ABORT;
	/// Gets the session of this game.
	static NetSession &get();
	/// Is an online battle going on?
	bool isActive() const { return _active; }
	/// Gets the player at this computer: 0 for X-COM (host), 1 for the aliens (guest).
	int getLocalPlayer() const { return _localPlayer; }
	/// Gets the room code.
	const std::string &getCode() const { return _code; }
	/// Gets the server address.
	const std::string &getServer() const { return _server; }
	/// Is the other player connected?
	bool isPeerHere() const { return _peerHere; }
	/// Is this game connected and in its room?
	bool isOnline() const { return _inRoom && _client.isConnected(); }
	/// Gets the last error the server reported.
	const std::string &getError() const { return _error; }
	/// Opens a room (host) or joins one (guest); waits for the server's answer.
	bool start(const std::string &server, bool host, const std::string &code, std::string &error);
	/// Leaves the online battle.
	void close();
	/// Sends a game message to the other player.
	void send(const std::string &type, const std::string &payload);
	/// Handles what the server sent; returns the next game message, if any.
	bool update(std::string &type, std::string &payload);

	/// Sends the battle to the other player at the end of a turn.
	void sendTurn(Game *game);
	/// Takes over the battle the other player sent, and starts this player's turn.
	bool enterTurn(Game *game, const std::string &payload, std::string &error);
	/// Encodes the alien force.
	static std::string encodeAliens(const std::vector<PointBuyAlien> &aliens);
	/// Decodes the alien force.
	static std::vector<PointBuyAlien> decodeAliens(const std::string &payload);

	/// Loads the last server address and room code used.
	static void loadSettings(std::string &server, std::string &code);
	/// Remembers the server address and room code.
	static void saveSettings(const std::string &server, const std::string &code);
};

}
