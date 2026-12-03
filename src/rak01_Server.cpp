#include "../include/rak01_Server.hpp"
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

Server::Server(int port, const std::string& password)
{
	int willtcptimewait;
	sockaddr_in addr;
	this->_listenFd = -1;
	this->_reserveFd = -1;
	this->_password = password;
	this->_listenFd = socket(AF_INET, SOCK_STREAM, 0); //call kernell to create a default default IPV4, TCP. //it will return fd of it
	if (this->_listenFd < 0)
		throw std::runtime_error("socket failed");

	willtcptimewait = 1;
	if (setsockopt(this->_listenFd, SOL_SOCKET, SO_REUSEADDR, &willtcptimewait, sizeof(willtcptimewait)) < 0) //we want to make this socket's 
	{																											
																											  //SO_REUSEADDR feature (yes) in its every level
		close(this->_listenFd);
		this->_listenFd = -1;
		throw std::runtime_error("setsockopt failed");
	}

	if (fcntl(this->_listenFd, F_SETFL, O_NONBLOCK) < 0) //filecontrol setting flags, making this socket NONBLOCK except poll
														 //poll will sleep
	{
		close(this->_listenFd);
		this->_listenFd = -1;
		throw std::runtime_error("fcntl failed");
	}

	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET; //ipv4, layer 3, network
	addr.sin_addr.s_addr = htonl(INADDR_ANY); //bigendian
	addr.sin_port = htons(port);

	if (bind(this->_listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) //conect this socket to addr.
	{
		close(this->_listenFd);
		this->_listenFd = -1;
		throw std::runtime_error("bind failed");
	}

	if (listen(this->_listenFd, SOMAXCONN) < 0) //this socket will listen. guard yourself
												//create the handshake queue for SYN's 
												//transfer the ones that passed shake, 
												//into accept queue max size of SOMAXCONN
	{
		close(this->_listenFd);
		this->_listenFd = -1;
		throw std::runtime_error("listen failed");
	}
	this->_reserveFd = socket(AF_INET, SOCK_STREAM, 0);
	std::cout << "Listening on port " << port << std::endl;
}

Server::~Server(void)
{
	ClientMapIterator clientIt;
	ChannelMapIterator channelIt;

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
	if (this->_reserveFd >= 0)
		close(this->_reserveFd);
	if (this->_listenFd >= 0)
		close(this->_listenFd);
}
