#include "rak01_Server.hpp"
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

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
