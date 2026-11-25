#include "rak01_Server.hpp"
#include <set>
#include <sys/socket.h>

#define READ_SIZE 512
#define MAX_LINE 512

// marks the client for removal, leaves all channels, and notifies shared peers once each
// actual close(fd) + delete happens in removeClosedClients() after pending outbuf is flushed
void Server::disconnectClient(Client& client, const std::string& reason)
{
	std::set<Client*> peers;
	std::map<std::string, Channel*>::iterator chIt;
	std::set<Client*>::iterator peerIt;
	Channel* ch;

	if (client.closing == true)
		return;
	client.closing = true;

	chIt = this->_channels.begin();
	while (chIt != this->_channels.end())
	{
		ch = chIt->second;
		// advance iterator before deleteIfEmpty, because erasing invalidates the current node
		chIt++;
		if (ch->has(&client))
			peers.insert(ch->members.begin(), ch->members.end());
		ch->remove(&client);
		this->deleteIfEmpty(ch);
	}
	peers.erase(&client);

	peerIt = peers.begin();
	while (peerIt != peers.end())
	{
		(*peerIt)->queue(":" + client.prefix() + " QUIT :" + reason);
		peerIt++;
	}
}

// copies pending bytes from user-space client.outbuf into the socket's kernel send buffer
// the kernel then handles TCP segmentation and transmission; we erase only the n bytes accepted
void Server::writeToClientSendBuffer(Client& client)
{
	ssize_t n;

	n = send(client.fd, client.outbuf.data(), client.outbuf.size(), 0);
	if (n < 0)
	{
		// never inspect errno after send (subject rule)
		client.outbuf.clear();
		this->disconnectClient(client, "Connection closed");
		return;
	}
	client.outbuf.erase(0, n);
}



// pulls up to READ_SIZE (512) bytes from kernel receive buffer into user-space client.inbuf
// TCP is a raw byte stream (no message boundaries), so we split complete IRC lines on '\n',
// strip optional '\r' (CRLF framing), execute each full line, and keep any unfinished tail in inbuf
// RFC 1459 caps one IRC message at 512 bytes (including \r\n); if inbuf exceeds MAX_LINE with no '\n', drop it
void Server::readFromClientReceiveBuffer(Client& client)
{
	char buf[READ_SIZE];
	ssize_t n;
	size_t pos;
	std::string line;

	n = recv(client.fd, buf, sizeof(buf), 0); 
	if (n <= 0)
	{
		// 0 means peer closed connection, -1 means error; we never check errno after recv (subject rule)
		client.outbuf.clear();
		this->disconnectClient(client, "Connection closed");
		return;
	}
	if (client.closing)
		return;
	client.inbuf.append(buf, n);

	// TCP is a byte stream, so partial packets are buffered in inbuf until '\n' arrives (nc ctrl+D test)
	pos = client.inbuf.find('\n');
	while (pos != std::string::npos)
	{
		line = client.inbuf.substr(0, pos);
		client.inbuf.erase(0, pos + 1);
		if (line.empty() == false && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (line.empty() == false)
			this->execute(client, line);
		if (client.closing)
			return;
		pos = client.inbuf.find('\n');
	}
	if (client.inbuf.size() > MAX_LINE)
		client.inbuf.clear();	// line longer than the IRC limit: drop it
}


