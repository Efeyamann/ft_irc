#include "../include/rak01_Server.hpp"
#include <set>
#include <sys/socket.h>

#define READ_SIZE 512
#define MAX_LINE 510

// marks the client for removal, leaves all channels, and notifies shared peers once each
// actual close(fd) + delete happens in removeClosedClients() after pending outbuf is flushed
void Server::disconnectClient(Client& clienttodrop, const std::string& reason)
{
	
	if (clienttodrop.closing == true) //need to send error message before dropping
		return ;                //if , we need to clean, and closing mechanisms	handled wider scope
	else
		clienttodrop.closing = true;

	Channel* channel;
	ClientSet client;
	ClientSetIterator clientIterator;
	ChannelMapIterator channelIterator;

	channelIterator = this->_channels.begin();
	while (channelIterator != this->_channels.end())
	{
		channel = channelIterator->second;
		channelIterator++;
		if (channel->has(&clienttodrop))
			client.insert(channel->members.begin(), channel->members.end());
		channel->remove(&clienttodrop);
		this->deleteIfEmpty(channel);
	}
	client.erase(&clienttodrop);

	clientIterator = client.begin();
	while (clientIterator != client.end())
	{
		(*clientIterator)->queue(":" + clienttodrop.hostmask() + " QUIT :" + reason);
		clientIterator++;
	}
}

//kernel's answer to send call is writing to (3.argument) bytes to kernelsendbuff in (2.argument) address from our memory
void Server::sendCallSendBuffer(Client& client)
{
	ssize_t n;

	n = send(client.fd, client.outbuf.data(), client.outbuf.size(), 0);
	if (n < 0) ///cannot inspect errno
	{
		client.outbuf.clear(); 
		this->disconnectClient(client, "Connection closed");
		return;
	}
	client.outbuf.erase(0, n);
}

void Server::processIncomingLines(Client& client)
{
	size_t offset;
	size_t newlinePos;
	std::string line;

	offset = 0;
	newlinePos = client.inbuf.find('\n', offset);
	while (newlinePos != std::string::npos)
	{
		line = client.inbuf.substr(offset, newlinePos - offset);
		offset = newlinePos + 1;
		if (line.empty() == false && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (client.discardingLine == true)
		{
			client.discardingLine = false;
			this->replyToUser(client, "417", ":Input line was too long");
		}
		else if (line.size() > MAX_LINE)
			this->replyToUser(client, "417", ":Input line was too long");
		else if (line.empty() == false)
			this->execute(client, line);
		if (client.closing == true)
		{
			client.inbuf.clear();
			return;
		}
		newlinePos = client.inbuf.find('\n', offset);
	}
	if (offset > 0)
		client.inbuf.erase(0, offset);
	if (client.discardingLine == true || client.inbuf.size() > MAX_LINE + 1)
	{
		client.inbuf.clear();
		client.discardingLine = true;
	}
}

//kernel's answer to receive call is writing to (3.argument) bytes to our memory area in (2.argument) address from kernelrecievebuff
void Server::recvCallReceiveBuffer(Client& client)
{
	char buffer[READ_SIZE];
	ssize_t bytesRead;

	bytesRead = recv(client.fd, buffer, sizeof(buffer), 0);
	if (bytesRead <= 0)
	{
		client.outbuf.clear();
		this->disconnectClient(client, "Connection closed");
		return;
	}
	if (client.closing == true)
		return;
	client.inbuf.append(buffer, bytesRead);
	this->processIncomingLines(client);
}


