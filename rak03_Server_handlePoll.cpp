#include "rak01_Server.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

void Server::handleKnownClientEvent(const pollfd& pfd)
{
	ClientMapIterator foundClient;
	Client* client;
	bool canReadOrClosed;
	bool canWrite;

	foundClient = this->_clients.find(pfd.fd);
	if (foundClient == this->_clients.end())
		return;
	client = foundClient->second;

	// revents is a bitmask filled by kernel:
	// POLLIN -> kernel receive buffer is not empty (or EOF); POLLHUP/ERR/NVAL -> hangup, error, or invalid fd
	canReadOrClosed = ((pfd.revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) != 0);
	// POLLOUT -> kernel send buffer is not full, write from client->outbuf into it
	canWrite = ((pfd.revents & POLLOUT) != 0);

	try
	{
		if (canReadOrClosed == true)
			this->recvCallReceiveBuffer(*client);
		if (canWrite == true && client->outbuf.empty() == false)
			this->sendCallSendBuffer(*client);
	}
	catch (const std::exception&)
	{
		client->outbuf.clear();
		this->disconnectClient(*client, "Server error");
	}
}

void Server::pullFromAcceptQueue(void)  ///server socket  understanding and accepting ourselves in a IRC way #lovewins 
{

	Client* newClientForAcceptedCon;

	sockaddr_in addr = {};
	socklen_t len;
	int fd;

	len = sizeof(addr);
	// if accept succeeds, kernel returns a new client socket fd (>= 0) and fills addr with peer ip/port
	fd = accept(this->_listenFd, reinterpret_cast<sockaddr*>(&addr), &len);
	if (fd < 0)
	{
		if (this->_reserveFd >= 0)
		{
			close(this->_reserveFd);
			this->_reserveFd = -1;
			fd = accept(this->_listenFd, NULL, NULL);
			if (fd >= 0)
				close(fd);
			this->_reserveFd = socket(AF_INET, SOCK_STREAM, 0);
		}
		return;
	}
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(fd);
		return;
	}
	newClientForAcceptedCon = NULL;
	try
	{
		// inet_ntoa converts the 32-bit binary IPv4 integer (network byte order) into a C-string like "127.0.0.1"
		newClientForAcceptedCon = new Client(fd, inet_ntoa(addr.sin_addr));
		this->_clients[fd] = newClientForAcceptedCon;
	}
	catch (const std::exception&)
	{
		delete newClientForAcceptedCon;
		this->_clients.erase(fd);
		close(fd);
		return;
	}
	std::cout << "Client " << fd << " connected from " << inet_ntoa(addr.sin_addr) << std::endl;
}

void Server::handlePollEvents(const PollFdQueue& fds)
{
	size_t i;

	i = 0;
	while (i < fds.size())
	{
		if (fds[i].revents != 0)
		{
			// on listening socket: POLLIN means kernel accept queue is not empty (completed 3-way handshakes waiting)
			if (fds[i].fd == this->_listenFd)
				this->pullFromAcceptQueue();
			// on client socket: POLLIN = kernel recv buffer has data, POLLOUT = kernel send buffer has space
			else
				this->handleKnownClientEvent(fds[i]);
		}
		i++;
	}
}
