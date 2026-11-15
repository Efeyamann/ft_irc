#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

class Client
{
public:
	Client(int fd, const std::string &host);

	int					fd;
	std::string			host;
	std::string			nick;
	std::string			user;
	std::string			realname;
	std::string			inbuf;		// received bytes not yet ending in '\n'
	std::string			outbuf;		// replies waiting for POLLOUT
	bool				passOk;
	bool				registered;
	bool				closing;	// disconnect once outbuf is flushed

	std::string	prefix() const;
	void		queue(const std::string &msg);
};

#endif
