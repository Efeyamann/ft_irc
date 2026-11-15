#include "Client.hpp"

Client::Client(int socketFd, const std::string &address)
	: fd(socketFd), host(address), passOk(false), registered(false), closing(false)
{
}

std::string Client::prefix() const
{
	return nick + "!" + user + "@" + host;
}

void Client::queue(const std::string &msg)
{
	outbuf += msg + "\r\n";
}
