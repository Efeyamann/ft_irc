#include "rak01_Server.hpp"
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>

// single-point cleanup: a closing client is only closed and deleted once its outbuf is fully sent
// so error replies like 464 or ERROR reach the peer before the socket disappears
void Server::removeClosedClients(void)
{
	ClientMapIterator iter;

	iter = this->_clients.begin();
	while (iter != this->_clients.end())
	{
		if (iter->second->sendOverflow == true)
		{
			std::string().swap(iter->second->outbuf);
			this->disconnectClient(*iter->second, "SendQ exceeded");
		}
		if (iter->second->closing && iter->second->outbuf.empty())
		{
			std::cout << "Client " << iter->first << " disconnected" << std::endl;
			close(iter->first);
			delete iter->second;
			this->_clients.erase(iter++);
			if (this->_reserveFd < 0)
				this->_reserveFd = socket(AF_INET, SOCK_STREAM, 0);
		}
		else
			iter++;
	}
}

void Server::buildPollFdQueue(PollFdQueue& fds_queue) 
{
	pollfd current;
	ClientMapIterator currentClient;
	fds_queue.clear();
	current.fd = this->_listenFd;
	current.events = POLLIN; //we will prepairing the POLLIN note 
							 //that we will give kernel before sleeping, this is for if someone in accept queue, wake us
	current.revents = 0;     //kernel will be answer our call in our revents slot
	fds_queue.push_back(current); //what the heck of a function name is this

	currentClient = this->_clients.begin();
	while (currentClient != this->_clients.end())
	{
		current.fd = currentClient->first;
		current.revents = 0;
		current.events = POLLIN; // always watch kernel receive buffer for incoming data into inbuf
		if (currentClient->second->outbuf.empty() == false)
			current.events = POLLIN | POLLOUT; // also watch kernel send buffer only when outbuf has data to send
		fds_queue.push_back(current);
		currentClient++;
	}
}// events -> what we ask the kernel to watch for, revents -> what the kernel reports back to us

void Server::run(void)
{
	PollFdQueue fds_queue;

	while (g_stop == 0)
	{
		this->buildPollFdQueue(fds_queue);					//iter all the queue
		if (poll(&fds_queue[0], fds_queue.size(), 1000) <= 0) //=0(timeout 1000ms -> recheck g_stop)
														   //>0 anykind	of client event
														   //<0 anykind of signal event ->errno stted
			continue;
		this->handlePollEvents(fds_queue);
		this->removeClosedClients();
	}
}
// poll flag summary:
// listening socket (_listenFd): only POLLIN is used, POLLOUT is never set (we never send() on a listening socket)
//   - our events = POLLIN  -> wake us when kernel accept queue gets a completed 3-way handshake
//   - kernel revents = POLLIN -> accept queue is not empty, call accept() to get a new client fd
// client sockets:
//   - our events = POLLIN  -> wake us when kernel receive buffer gets data or EOF
//   - our events = POLLOUT -> only added when client.outbuf is not empty; wake us when kernel send buffer has space
//   - kernel revents = POLLIN -> kernel receive buffer has data/EOF, call recv() into client.inbuf
//   - kernel revents = POLLOUT -> kernel send buffer has space, call send() from client.outbuf
// POLLERR / POLLHUP / POLLNVAL are output-only (revents): kernel ignores them in events and sets them automatically on error/hangup/invalid fd
