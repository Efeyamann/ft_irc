#ifndef RAK_SERVER_HPP
#define RAK_SERVER_HPP

#include <csignal>
#include <map>
#include <poll.h>
#include <string>
#include <vector>
#include "rak_Client.hpp"
#include "es_Channel.hpp"

#define SERVER_NAME "ircserv"

// defined in rak_main.cpp and flipped inside the signal handler
// volatile stops the compiler from caching it in a register; sig_atomic_t makes read/write atomic
extern volatile sig_atomic_t g_stop;

typedef std::vector<std::string> Params;

// single-threaded, non-blocking TCP/IRC server driven by one poll() event loop
// _listenFd accepts completed TCP handshakes from the kernel accept queue;
// each accepted client gets its own socket fd tracked in _clients
class Server
{
	private:
		
		int								_listenFd;
		std::string						_password;
		std::map<int, Client*>			_clients;	// key: socket fd
		std::map<std::string, Channel*>	_channels;	// key: lowercase channel name

		// Server owns a listening socket and heap-allocated Client/Channel objects
		// disabling copy prevents two Server instances from double-closing fds or double-freeing memory
		Server(const Server& other);
		Server& operator=(const Server& other);

		// network layer (rak_Server.cpp)
		void		buildPollList(std::vector<pollfd>& fds);
		void		handlePollEvents(const std::vector<pollfd>& fds);
		void		handleClientEvent(const pollfd& pfd);
		void		acceptClient(void);
		void		readClient(Client& c);
		void		writeClient(Client& c);
		void		removeClosedClients(void);

		// command parsing & routing (rak_Execute.cpp)
		bool		dispatchRegistrationCommand(Client& c, const std::string& cmd, const Params& p);
		void		dispatchChannelCommand(Client& c, const std::string& cmd, const Params& p);
		void		execute(Client& c, const std::string& line);

		// session lifecycle (rak_Session.cpp)
		void		reply(Client& c, const std::string& code, const std::string& text);
		Client*		findClient(const std::string& nick);
		void		tryRegister(Client& c);
		void		quit(Client& c, const std::string& reason);

		// registration & connection commands (es_CmdAuth.cpp)
		void		broadcastNickChange(Client& c, const std::string& newNick);
		void		cmdPass(Client& c, const Params& p);
		void		cmdNick(Client& c, const Params& p);
		void		cmdUser(Client& c, const Params& p);
		void		cmdCap(Client& c, const Params& p);
		void		cmdPing(Client& c, const Params& p);
		void		cmdPong(Client& c, const Params& p);
		void		cmdQuit(Client& c, const Params& p);

		// channel helpers & operator commands (es_Commands.cpp)
		Channel*	findChannel(const std::string& name);
		void		deleteIfEmpty(Channel* ch);
		void		sendMessage(Client& c, const Params& p, const std::string& cmd);
		void		cmdJoin(Client& c, const Params& p);
		void		cmdPart(Client& c, const Params& p);
		void		cmdPrivmsg(Client& c, const Params& p);
		void		cmdNotice(Client& c, const Params& p);
		void		cmdKick(Client& c, const Params& p);
		void		cmdInvite(Client& c, const Params& p);
		void		cmdTopic(Client& c, const Params& p);
		void		cmdMode(Client& c, const Params& p);
		void		cmdWho(Client& c, const Params& p);

	public:

		Server(int port, const std::string& password);
		~Server(void);

		void		run(void);
};

#endif

//
// class Base
// {
// 	public:
//
// 		virtual ~Base();
// };
//
// Base*	generate(void);
// void	identify(Base* p);
// void	identify(Base& p);
//

