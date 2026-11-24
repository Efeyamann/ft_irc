#include "rak01_Server.hpp"
#include <set>
#include <sys/socket.h>

#define READ_SIZE 512
#define MAX_LINE 512

// marks the client for removal, leaves all channels, and notifies shared peers once each
// actual close(fd) + delete happens in removeClosedClients() after pending outbuf is flushed
void Server::disconnectClient(Client& c, const std::string& reason)
{
	std::set<Client*> peers;
	std::map<std::string, Channel*>::iterator chIt;
	std::set<Client*>::iterator peerIt;
	Channel* ch;

	if (c.closing == true)
		return;
	c.closing = true;

	chIt = this->_channels.begin();
	while (chIt != this->_channels.end())
	{
		ch = chIt->second;
		// advance iterator before deleteIfEmpty, because erasing invalidates the current node
		chIt++;
		if (ch->has(&c))
			peers.insert(ch->members.begin(), ch->members.end());
		ch->remove(&c);
		this->deleteIfEmpty(ch);
	}
	peers.erase(&c);

	peerIt = peers.begin();
	while (peerIt != peers.end())
	{
		(*peerIt)->queue(":" + c.prefix() + " QUIT :" + reason);
		peerIt++;
	}
}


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
		this->disconnectClient(c, "Connection closed");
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
		this->disconnectClient(c, "Connection closed");
		return;
	}
	c.outbuf.erase(0, n);
}
