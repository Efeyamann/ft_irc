#ifndef RAK02_CLIENT_HPP
#define RAK02_CLIENT_HPP

#include <string>

class Client
{
	private:

		Client(const Client& other); 
		Client& operator=(const Client& other);//this drops the probability of ownership transfer to zero in orthodox ways

	public:

		Client(int socketFd, const std::string& address);
		~Client(void);

		std::string	hostmask(void) const;
		void		queue(const std::string& msg);

		int			fd;
		std::string	host; //everyuser is a client in the end
		std::string	nick;
		std::string	user;
		std::string	realname;
		std::string	inbuf;		// fills from kernelrecievebuffer when kernelrecievebuffer is not empty
		std::string	outbuf;		// fills the kernelsendbuffer when kernelsendbuffer not full and itself is not empty
		bool		passOk;
		bool		registered;
		bool		closing;	// disconnect once outbuf is flushed
		bool		sendOverflow;
		bool		discardingLine;

};

#endif
