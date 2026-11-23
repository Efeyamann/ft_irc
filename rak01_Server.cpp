#include "rak01_Server.hpp"
#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

#define READ_SIZE 512
#define MAX_LINE 512

// creates the listening server socket in kernel space (VFS fd) and binds it to the requested TCP port
// once listen() succeeds, the kernel maintains a SYN queue (half-open handshakes) and an accept queue
// (completed 3-way handshakes) for incoming client connections
Server::Server(int port, const std::string& password)
	: _listenFd(-1), _password(password)
{
	int yes;
	sockaddr_in addr;

	this->_listenFd = socket(AF_INET, SOCK_STREAM, 0);
	if (this->_listenFd < 0)
		throw std::runtime_error("socket failed");

	yes = 1;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	// network byte order (big-endian) is required by the TCP/IP stack
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(port);

	// SO_REUSEADDR lets us restart immediately without waiting for TCP TIME_WAIT to expire
	// F_SETFL + O_NONBLOCK is the only fcntl usage allowed by the 42 ft_irc subject
	// SOMAXCONN lets the kernel size the completed-handshake accept queue up to its system limit
	if (setsockopt(this->_listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0
		|| fcntl(this->_listenFd, F_SETFL, O_NONBLOCK) < 0
		|| bind(this->_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0
		|| listen(this->_listenFd, SOMAXCONN) < 0)
	{
		close(this->_listenFd);
		this->_listenFd = -1;
		throw std::runtime_error("cannot listen on this port");
	}
	std::cout << "Listening on port " << port << std::endl;
}

Server::~Server(void)
{
	std::map<int, Client*>::iterator clientIt;
	std::map<std::string, Channel*>::iterator channelIt;

	clientIt = this->_clients.begin();
	while (clientIt != this->_clients.end())
	{
		close(clientIt->first);
		delete clientIt->second;
		clientIt++;
	}
	channelIt = this->_channels.begin();
	while (channelIt != this->_channels.end())
	{
		delete channelIt->second;
		channelIt++;
	}
	if (this->_listenFd >= 0)
		close(this->_listenFd);
}

// rebuilt every loop turn so POLLOUT is only requested for clients that actually have data queued
// requesting POLLOUT when outbuf is empty would make poll() wake up constantly (busy loop)
// poll() sleeps in kernel space and wakes our process on new data/connections (POLLIN),
// send buffer space available (POLLOUT), peer hangup (POLLHUP), or socket error (POLLERR)
void Server::buildPollList(std::vector<pollfd>& fds)
{
	pollfd p;
	std::map<int, Client*>::iterator it;

	fds.clear();
	p.fd = this->_listenFd;
	p.events = POLLIN;
	p.revents = 0;
	fds.push_back(p);

	it = this->_clients.begin();
	while (it != this->_clients.end())
	{
		p.fd = it->first;
		p.events = POLLIN;
		p.revents = 0;
		if (it->second->outbuf.empty() == false)
			p.events |= POLLOUT;
		fds.push_back(p);
		it++;
	}
}

void Server::handleClientEvent(const pollfd& pfd)
{
	std::map<int, Client*>::iterator it;
	Client* client;

	it = this->_clients.find(pfd.fd);
	if (it == this->_clients.end())
		return;

	client = it->second;
	// isolate per-client exceptions so one bad allocation cannot kill the whole server
	try
	{
		if ((pfd.revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) != 0)
			this->readClient(*client);
		if ((pfd.revents & POLLOUT) != 0 && client->outbuf.empty() == false)
			this->writeClient(*client);
	}
	catch (const std::exception&)
	{
		client->outbuf.clear();
		this->quit(*client, "Server error");
	}
}

void Server::handlePollEvents(const std::vector<pollfd>& fds)
{
	size_t i;

	i = 0;
	while (i < fds.size())
	{
		if (fds[i].revents != 0)
		{
			if (fds[i].fd == this->_listenFd)
				this->acceptClient();
			else
				this->handleClientEvent(fds[i]);
		}
		i++;
	}
}

void Server::run(void)
{
	std::vector<pollfd> fds;

	while (g_stop == 0)
	{
		this->buildPollList(fds);
		// the only poll() of the program; a signal interrupts it and g_stop ends the loop
		if (poll(&fds[0], fds.size(), -1) < 0)
			continue;
		this->handlePollEvents(fds);
		this->removeClosedClients();
	}
}

// pops one fully established TCP connection from the kernel accept queue
// packets that fail the TCP 3-way handshake are rejected by the kernel and never reach accept()
// the returned fd is a new client socket (separate from _listenFd) whose traffic the kernel routes
// by matching the established 4-tuple (src_ip, src_port, dst_ip, dst_port)
void Server::acceptClient(void)
{
	sockaddr_in addr;
	socklen_t len;
	int fd;
	Client* client;

	len = sizeof(addr);
	fd = accept(this->_listenFd, reinterpret_cast<sockaddr*>(&addr), &len);
	if (fd < 0)
		return;
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		return;
	}
	client = NULL;
	try
	{
		client = new Client(fd, inet_ntoa(addr.sin_addr));
		this->_clients[fd] = client;
	}
	catch (const std::exception&)
	{
		delete client;
		this->_clients.erase(fd);
		close(fd);
		return;
	}
	std::cout << "Client " << fd << " connected from " << inet_ntoa(addr.sin_addr) << std::endl;
}

// reads bytes from the client's kernel receive buffer into user space (buf -> client.inbuf)
// the kernel fills the socket's receive buffer after verifying the established TCP 4-tuple
void Server::readClient(Client& c)
{
	char buf[READ_SIZE];
	ssize_t n;
	size_t pos;
	std::string line;

	n = recv(c.fd, buf, sizeof(buf), 0);
	if (n <= 0)
	{
		// 0 means peer closed connection, -1 means error; we never check errno after recv (subject rule)
		c.outbuf.clear();
		this->quit(c, "Connection closed");
		return;
	}
	if (c.closing)
		return;
	c.inbuf.append(buf, n);

	// TCP is a byte stream, so partial packets are buffered in inbuf until '\n' arrives (nc ctrl+D test)
	pos = c.inbuf.find('\n');
	while (pos != std::string::npos)
	{
		line = c.inbuf.substr(0, pos);
		c.inbuf.erase(0, pos + 1);
		if (line.empty() == false && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (line.empty() == false)
			this->execute(c, line);
		if (c.closing)
			return;
		pos = c.inbuf.find('\n');
	}
	if (c.inbuf.size() > MAX_LINE)
		c.inbuf.clear();	// line longer than the IRC limit: drop it
}

// copies pending bytes from user-space client.outbuf into the socket's kernel send buffer
// the kernel then handles TCP segmentation and transmission; we erase only the n bytes accepted
void Server::writeClient(Client& c)
{
	ssize_t n;

	n = send(c.fd, c.outbuf.data(), c.outbuf.size(), 0);
	if (n < 0)
	{
		// never inspect errno after send (subject rule)
		c.outbuf.clear();
		this->quit(c, "Connection closed");
		return;
	}
	c.outbuf.erase(0, n);
}

// single-point cleanup: a closing client is only closed and deleted once its outbuf is fully sent
// so error replies like 464 or ERROR reach the peer before the socket disappears
void Server::removeClosedClients(void)
{
	std::map<int, Client*>::iterator it;

	it = this->_clients.begin();
	while (it != this->_clients.end())
	{
		if (it->second->closing && it->second->outbuf.empty())
		{
			std::cout << "Client " << it->first << " disconnected" << std::endl;
			close(it->first);
			delete it->second;
			this->_clients.erase(it++);
		}
		else
			it++;
	}
}
