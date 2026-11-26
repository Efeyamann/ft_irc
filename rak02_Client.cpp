#include "rak02_Client.hpp"

Client::Client(int socketFd, const std::string& address)
{
	this->fd = socketFd;
	this->host = address;
	this->passOk = false;
	this->registered = false;
	this->closing = false;
}

Client::~Client(void)
{
}

// formats the standard IRC hostmask used as message prefix (nick!user@host)
std::string Client::hostmask(void) const
{
	return (this->nick + "!" + this->user + "@" + this->host);
}

// appends one IRC line with the RFC 1459 CRLF terminator to the user-space outbuf
// bytes stay here until poll() signals POLLOUT and writeClient() copies them into the kernel send buffer
void Client::queue(const std::string& msg)
{
	this->outbuf += msg + "\r\n";
}
