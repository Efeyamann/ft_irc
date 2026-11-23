#include "rak_Client.hpp"

Client::Client(int socketFd, const std::string& address)
	: fd(socketFd), host(address), passOk(false), registered(false), closing(false)
{
}

Client::~Client(void)
{
}

// formats the standard IRC hostmask used as message prefix (nick!user@host)
std::string Client::prefix(void) const
{
	return (this->nick + "!" + this->user + "@" + this->host);
}

// appends one IRC line with the RFC 1459 CRLF terminator to the pending send buffer
void Client::queue(const std::string& msg)
{
	this->outbuf += msg + "\r\n";
}
