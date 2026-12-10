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
#include <deque>
#include <mutex>
#include <thread>
#include <atomic>

namespace OpenXcom
{

/**
 * A connection to an openxcom-server relay. Messages are frames: a 4-byte
 * big-endian length, then a command line and an optional body. A background
 * thread reads incoming frames into a queue and keeps the connection alive
 * with pings; the game takes the frames from the queue when it is ready.
 */
class NetClient
{
private:
	int _socket;
	std::thread _reader;
	std::mutex _inboxMutex, _writeMutex;
	std::deque<std::pair<std::string, std::string> > _inbox;
	std::atomic<bool> _connected, _stopping;
	/// Reads frames until the connection closes.
	void readLoop();
	/// Writes one frame.
	bool writeFrame(const std::string &payload);
public:
	/// Creates a client that is not connected.
	NetClient();
	/// Closes the connection.
	~NetClient();
	/// Connects to a server, "host:port"; fills error on failure.
	bool connect(const std::string &address, std::string &error);
	/// Closes the connection.
	void disconnect();
	/// Is the connection open?
	bool isConnected() const { return _connected; }
	/// Sends a command, with a body if hasBody is set.
	bool send(const std::string &command, const std::string &body = "", bool hasBody = false);
	/// Takes the next received message, if there is one.
	bool poll(std::string &command, std::string &body);
};

}
