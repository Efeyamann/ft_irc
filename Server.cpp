#include "Server.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>

#define READ_SIZE 512
#define MAX_LINE 512

Server::Server(int port, const std::string &password)
	: _listenFd(-1), _password(password)
{
	_commands["PASS"] = &Server::cmdPass;
	_commands["NICK"] = &Server::cmdNick;
	_commands["USER"] = &Server::cmdUser;
	_commands["CAP"] = &Server::cmdCap;
	_commands["PING"] = &Server::cmdPing;
	_commands["PONG"] = &Server::cmdPong;
	_commands["QUIT"] = &Server::cmdQuit;
	_commands["JOIN"] = &Server::cmdJoin;
	_commands["PART"] = &Server::cmdPart;
	_commands["PRIVMSG"] = &Server::cmdPrivmsg;
	_commands["NOTICE"] = &Server::cmdNotice;
	_commands["KICK"] = &Server::cmdKick;
	_commands["INVITE"] = &Server::cmdInvite;
	_commands["TOPIC"] = &Server::cmdTopic;
	_commands["MODE"] = &Server::cmdMode;
	_commands["WHO"] = &Server::cmdWho;

	_listenFd = socket(AF_INET, SOCK_STREAM, 0);
	if (_listenFd < 0)
		throw std::runtime_error("socket failed");
	int yes = 1;
	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(port);
	if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0
		|| fcntl(_listenFd, F_SETFL, O_NONBLOCK) < 0
		|| bind(_listenFd, (sockaddr *)&addr, sizeof(addr)) < 0
		|| listen(_listenFd, SOMAXCONN) < 0)
	{
		close(_listenFd);
		throw std::runtime_error("cannot listen on this port");
	}
	std::cout << "Listening on port " << port << std::endl;
}

Server::~Server()
{
	for (std::map<int, Client *>::iterator it = _clients.begin(); it != _clients.end(); ++it)
	{
		close(it->first);
		delete it->second;
	}
	for (std::map<std::string, Channel *>::iterator it = _channels.begin(); it != _channels.end(); ++it)
		delete it->second;
	if (_listenFd >= 0)
		close(_listenFd);
}

void Server::run()
{
	while (!g_stop)
	{
		// rebuilt every turn: POLLOUT is only asked for clients with pending output
		std::vector<pollfd> fds;
		pollfd p;
		p.fd = _listenFd;
		p.events = POLLIN;
		p.revents = 0;
		fds.push_back(p);
		for (std::map<int, Client *>::iterator it = _clients.begin(); it != _clients.end(); ++it)
		{
			p.fd = it->first;
			p.events = POLLIN;
			if (!it->second->outbuf.empty())
				p.events |= POLLOUT;
			fds.push_back(p);
		}

		// the only poll() of the program; a signal interrupts it and g_stop ends the loop
		if (poll(&fds[0], fds.size(), -1) < 0)
			continue;

		for (size_t i = 0; i < fds.size(); ++i)
		{
			if (!fds[i].revents)
				continue;
			if (fds[i].fd == _listenFd)
			{
				acceptClient();
				continue;
			}
			std::map<int, Client *>::iterator it = _clients.find(fds[i].fd);
			if (it == _clients.end())
				continue;
			Client &c = *it->second;
			try
			{
				if (fds[i].revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL))
					readClient(c);
				if ((fds[i].revents & POLLOUT) && !c.outbuf.empty())
					writeClient(c);
			}
			catch (const std::exception &)
			{
				c.outbuf.clear();
				quit(c, "Server error");
			}
		}
		removeClosedClients();
	}
}

void Server::acceptClient()
{
	sockaddr_in addr;
	socklen_t len = sizeof(addr);
	int fd = accept(_listenFd, (sockaddr *)&addr, &len);
	if (fd < 0)
		return;
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		return;
	}
	try
	{
		_clients[fd] = new Client(fd, inet_ntoa(addr.sin_addr));
	}
	catch (const std::exception &)
	{
		_clients.erase(fd);
		close(fd);
		return;
	}
	std::cout << "Client " << fd << " connected from " << inet_ntoa(addr.sin_addr) << std::endl;
}

void Server::readClient(Client &c)
{
	char buf[READ_SIZE];
	ssize_t n = recv(c.fd, buf, sizeof(buf), 0);
	if (n <= 0)
	{
		// 0 = peer closed, -1 = error; errno is not inspected (subject rule)
		c.outbuf.clear();
		quit(c, "Connection closed");
		return;
	}
	if (c.closing)
		return;
	c.inbuf.append(buf, n);

	// packets are aggregated until a full line arrives (nc ctrl+D test)
	size_t pos;
	while ((pos = c.inbuf.find('\n')) != std::string::npos)
	{
		std::string line = c.inbuf.substr(0, pos);
		c.inbuf.erase(0, pos + 1);
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (!line.empty())
			execute(c, line);
		if (c.closing)
			return;
	}
	if (c.inbuf.size() > MAX_LINE)
		c.inbuf.clear();	// line longer than the IRC limit: drop it
}

void Server::writeClient(Client &c)
{
	ssize_t n = send(c.fd, c.outbuf.data(), c.outbuf.size(), 0);
	if (n < 0)
	{
		c.outbuf.clear();
		quit(c, "Connection closed");
		return;
	}
	c.outbuf.erase(0, n);
}

void Server::removeClosedClients()
{
	std::map<int, Client *>::iterator it = _clients.begin();
	while (it != _clients.end())
	{
		if (it->second->closing && it->second->outbuf.empty())
		{
			std::cout << "Client " << it->first << " disconnected" << std::endl;
			close(it->first);
			delete it->second;
			_clients.erase(it++);
		}
		else
			++it;
	}
}
