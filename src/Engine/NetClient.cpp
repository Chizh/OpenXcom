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
#include "NetClient.h"
#include <cstring>
#include <chrono>
#include "Logger.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef int socklen_t;
#define CLOSESOCKET closesocket
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#define CLOSESOCKET close
#endif

namespace OpenXcom
{

namespace
{
const int CONNECT_TIMEOUT_SECONDS = 5;
const int PING_SECONDS = 10;
const unsigned int MAX_FRAME = 64u << 20;

#ifdef _WIN32
struct WinsockInit
{
	WinsockInit() { WSADATA data; WSAStartup(MAKEWORD(2, 2), &data); }
	~WinsockInit() { WSACleanup(); }
};
#endif

/// Reads exactly len bytes; false if the connection closes first.
bool readAll(int sock, char *buf, size_t len)
{
	while (len > 0)
	{
		int n = recv(sock, buf, (int)len, 0);
		if (n <= 0) return false;
		buf += n;
		len -= n;
	}
	return true;
}

void setBlocking(int sock, bool blocking)
{
#ifdef _WIN32
	u_long mode = blocking ? 0 : 1;
	ioctlsocket(sock, FIONBIO, &mode);
#else
	int flags = fcntl(sock, F_GETFL, 0);
	fcntl(sock, F_SETFL, blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK));
#endif
}
}

NetClient::NetClient() : _socket(-1), _connected(false), _stopping(false)
{
#ifdef _WIN32
	static WinsockInit winsock;
#endif
}

NetClient::~NetClient()
{
	disconnect();
}

/**
 * Connects to a server and starts reading from it.
 * @param address Server as "host:port"; the port defaults to 7777.
 * @param error Filled with the reason when connecting fails.
 * @return True if connected.
 */
bool NetClient::connect(const std::string &address, std::string &error)
{
	disconnect();
	std::string host = address, port = "7777";
	size_t colon = address.rfind(':');
	if (colon != std::string::npos && address.find(']') == std::string::npos)
	{
		host = address.substr(0, colon);
		port = address.substr(colon + 1);
	}
	if (host.size() > 2 && host[0] == '[')
	{
		host = host.substr(1, host.size() - 2);
	}

	addrinfo hints;
	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	addrinfo *found = 0;
	if (getaddrinfo(host.c_str(), port.c_str(), &hints, &found) != 0 || !found)
	{
		error = "unknown host " + host;
		return false;
	}

	int sock = -1;
	for (addrinfo *a = found; a && sock < 0; a = a->ai_next)
	{
		sock = (int)socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (sock < 0) continue;
		// connect with a timeout, so a wrong address doesn't hang the game
		setBlocking(sock, false);
		int rc = ::connect(sock, a->ai_addr, (socklen_t)a->ai_addrlen);
		bool ok = (rc == 0);
		if (!ok)
		{
			fd_set writable;
			FD_ZERO(&writable);
			FD_SET(sock, &writable);
			timeval tv = { CONNECT_TIMEOUT_SECONDS, 0 };
			if (select(sock + 1, 0, &writable, 0, &tv) == 1)
			{
				int soError = 0;
				socklen_t len = sizeof(soError);
				getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&soError, &len);
				ok = (soError == 0);
			}
		}
		if (!ok)
		{
			CLOSESOCKET(sock);
			sock = -1;
		}
	}
	freeaddrinfo(found);
	if (sock < 0)
	{
		error = "cannot connect to " + address;
		return false;
	}
	setBlocking(sock, true);
	int one = 1;
	setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (char*)&one, sizeof(one));
#ifdef SO_NOSIGPIPE
	setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, (char*)&one, sizeof(one));
#endif

	_socket = sock;
	_stopping = false;
	_connected = true;
	{
		std::lock_guard<std::mutex> lock(_inboxMutex);
		_inbox.clear();
	}
	_reader = std::thread(&NetClient::readLoop, this);
	Log(LOG_INFO) << "Network: connected to " << address;
	return true;
}

/**
 * Closes the connection and waits for the reader to stop.
 */
void NetClient::disconnect()
{
	_stopping = true;
	if (_socket >= 0)
	{
#ifdef _WIN32
		shutdown(_socket, SD_BOTH);
#else
		shutdown(_socket, SHUT_RDWR);
#endif
	}
	if (_reader.joinable())
	{
		_reader.join();
	}
	if (_socket >= 0)
	{
		CLOSESOCKET(_socket);
		_socket = -1;
	}
	_connected = false;
}

/**
 * Reads frames into the inbox, pinging the server while it is quiet.
 */
void NetClient::readLoop()
{
	std::chrono::steady_clock::time_point lastPing = std::chrono::steady_clock::now();
	while (!_stopping)
	{
		fd_set readable;
		FD_ZERO(&readable);
		FD_SET(_socket, &readable);
		timeval tv = { 1, 0 };
		int ready = select(_socket + 1, &readable, 0, 0, &tv);
		if (_stopping) break;
		if (ready < 0)
		{
#ifndef _WIN32
			if (errno == EINTR) continue;
#endif
			break;
		}
		if (std::chrono::steady_clock::now() - lastPing > std::chrono::seconds(PING_SECONDS))
		{
			lastPing = std::chrono::steady_clock::now();
			if (!writeFrame("PING")) break;
		}
		if (ready == 0) continue;

		unsigned char header[4];
		if (!readAll(_socket, (char*)header, 4)) break;
		unsigned int size = (header[0] << 24) | (header[1] << 16) | (header[2] << 8) | header[3];
		if (size > MAX_FRAME) break;
		std::string payload(size, '\0');
		if (size > 0 && !readAll(_socket, &payload[0], size)) break;

		std::string command = payload, body;
		size_t newline = payload.find('\n');
		if (newline != std::string::npos)
		{
			command = payload.substr(0, newline);
			body = payload.substr(newline + 1);
		}
		if (command == "PONG") continue;
		std::lock_guard<std::mutex> lock(_inboxMutex);
		_inbox.push_back(std::make_pair(command, body));
	}
	if (!_stopping)
	{
		Log(LOG_WARNING) << "Network: connection lost";
	}
	_connected = false;
}

/**
 * Writes one frame to the server.
 * @param payload Frame contents.
 * @return True if it was written.
 */
bool NetClient::writeFrame(const std::string &payload)
{
	std::lock_guard<std::mutex> lock(_writeMutex);
	if (_socket < 0) return false;
	unsigned int size = (unsigned int)payload.size();
	std::string frame(4, '\0');
	frame[0] = (char)(size >> 24);
	frame[1] = (char)(size >> 16);
	frame[2] = (char)(size >> 8);
	frame[3] = (char)size;
	frame += payload;
	const char *data = frame.data();
	size_t left = frame.size();
	while (left > 0)
	{
#ifdef MSG_NOSIGNAL
		int n = ::send(_socket, data, (int)left, MSG_NOSIGNAL);
#else
		int n = ::send(_socket, data, (int)left, 0);
#endif
		if (n <= 0) return false;
		data += n;
		left -= n;
	}
	return true;
}

/**
 * Sends a command to the server.
 * @param command Command line.
 * @param body Message body.
 * @param hasBody Whether to send the body.
 * @return True if it was sent.
 */
bool NetClient::send(const std::string &command, const std::string &body, bool hasBody)
{
	if (!_connected) return false;
	if (!writeFrame(hasBody ? command + "\n" + body : command))
	{
		_connected = false;
		return false;
	}
	return true;
}

/**
 * Takes the next message the server sent.
 * @param command Filled with the command line.
 * @param body Filled with the body.
 * @return True if there was a message.
 */
bool NetClient::poll(std::string &command, std::string &body)
{
	std::lock_guard<std::mutex> lock(_inboxMutex);
	if (_inbox.empty()) return false;
	command = _inbox.front().first;
	body = _inbox.front().second;
	_inbox.pop_front();
	return true;
}

}
