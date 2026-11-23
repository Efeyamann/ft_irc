#ifndef RAK_CLIENT_HPP
#define RAK_CLIENT_HPP

#include <string>

// represents one connected TCP client and its IRC session state
// commands never call send() directly; they push replies into outbuf via queue()
// and let Server's poll() loop flush them when POLLOUT is ready
class Client
{
	private:
		// each Client represents a unique socket fd; copying it would duplicate fd ownership
		Client(const Client& other);
		Client& operator=(const Client& other);

	public:
		int			fd;
		std::string	host;
		std::string	nick;
		std::string	user;
		std::string	realname;
		std::string	inbuf;		// received bytes not yet ending in '\n'
		std::string	outbuf;		// replies waiting for POLLOUT
		bool		passOk;
		bool		registered;
		bool		closing;	// disconnect once outbuf is flushed

		Client(int socketFd, const std::string& address);
		~Client(void);

		std::string	prefix(void) const;
		void		queue(const std::string& msg);
};

#endif
