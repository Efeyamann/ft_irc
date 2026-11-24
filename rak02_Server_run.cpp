#include "rak01_Server.hpp"
#include <iostream>
#include <unistd.h>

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
