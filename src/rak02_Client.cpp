#include "../include/rak02_Client.hpp"
#include <exception>

#define MAX_OUTBUF 65536

Client::Client(int socketFd, const std::string& address)
{
	this->fd = socketFd;
	this->host = address;
	this->passOk = false;
	this->registered = false;
	this->closing = false;
	this->sendOverflow = false;
	this->discardingLine = false;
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
// bytes stay here until poll() signals POLLOUT and sendCallSendBuffer() copies them into the kernel send buffer
void Client::queue(const std::string& msg)
{
	if (this->sendOverflow == true)
		return;
	if (msg.size() + 2 > MAX_OUTBUF || this->outbuf.size() > MAX_OUTBUF - msg.size() - 2)
	{
		this->sendOverflow = true;
		return;
	}
	try
	{
		this->outbuf += msg + "\r\n";
	}
	catch (const std::exception&)
	{
		this->sendOverflow = true;
	}
}
