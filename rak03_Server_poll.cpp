#include "rak01_Server.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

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
		this->disconnectClient(*client, "Server error");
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
