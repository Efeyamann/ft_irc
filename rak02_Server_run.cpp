#include "rak01_Server.hpp"
#include <iostream>
#include <unistd.h>

// single-point cleanup: a closing client is only closed and deleted once its outbuf is fully sent
// so error replies like 464 or ERROR reach the peer before the socket disappears
void Server::removeClosedClients(void)
{
	std::map<int, Client*>::iterator iter;

	iter = this->_clients.begin();
	while (iter != this->_clients.end())
	{
		if (iter->second->closing && iter->second->outbuf.empty())
		{
			std::cout << "Client " << iter->first << " disconnected" << std::endl;
			close(iter->first);
			delete iter->second;
			this->_clients.erase(iter++);
		}
		else
			iter++;
	}
}

void Server::buildPollFdQueue(std::vector<pollfd>& fds_queue)
{
	pollfd current;
	std::map<int, Client*>::iterator iter;

	fds_queue.clear();
	current.fd = this->_listenFd;
	current.events = POLLIN; //we will prepairing the POLLIN note 
							 //that we will give kernel before sleeping, this is for if someone in accept queue, wake us
	current.revents = 0;     //kernel will be answer our call in our revents slot
	fds_queue.push_back(current); //what the heck of a function name is this

	iter = this->_clients.begin();
	while (iter != this->_clients.end())
	{
		current.fd = iter->first;
		current.revents = 0;
		if (iter->second->outbuf.empty())
			current.events = POLLIN; //this is for kernel receive buffer ring 
		else
			current.events = POLLIN | POLLOUT; //we can send our buffer's content only when
											  //kernels send buffer is not full, this is POLLOUT
		fds_queue.push_back(current);
		iter++;
	}
}

void Server::run(void)
{
	std::vector<pollfd> fds_queue;

	while (g_stop == 0)
	{
		this->buildPollFdQueue(fds_queue);					//iter all the queue
		if (poll(&fds_queue[0], fds_queue.size(), -1) < 0) //=0(timetorespond (-1)
														   //>0 anykind	of client event
														   //<0 anykind of signal event ->errno stted
			continue;
		this->handlePollEvents(fds_queue);
		this->removeClosedClients();
	}
}
