#ifndef RAK01_SERVER_HPP
#define RAK01_SERVER_HPP

#include <csignal>
#include <map>
#include <poll.h>
#include <string>
#include <vector>
#include "rak02_Client.hpp"
#include "es01_Channel.hpp"

#define SERVER_NAME "ircserv"

//extern, there is a g_stop named variable in another translation unit 
//volatile, tells the compiler dont cache g_stop in registers or optimize it any formof read write, just use memory
//sig_atomic_t is an integer type that its read write cannot be interrupted, its usefull for signals
extern volatile sig_atomic_t g_stop;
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

		// network layer (rak01_Server.cpp)
		void		buildPollList(std::vector<pollfd>& fds);
		void		handlePollEvents(const std::vector<pollfd>& fds);
		void		handleClientEvent(const pollfd& pfd);
		void		acceptClient(void);
		void		readClient(Client& c);
		void		writeClient(Client& c);
		void		removeClosedClients(void);

		// command parsing & routing (rak03_Execute.cpp)
		bool		dispatchRegistrationCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p);
		void		dispatchChannelCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p);
		void		execute(Client& c, const std::string& line);

		// session lifecycle (rak04_Session.cpp)
		void		reply(Client& c, const std::string& code, const std::string& text);
		Client*		findClient(const std::string& nick);
		void		tryRegister(Client& c);
		void		quit(Client& c, const std::string& reason);

		// registration & connection commands (es00_CmdAuth.cpp)
		void		broadcastNickChange(Client& c, const std::string& newNick);
		void		cmdPass(Client& c, const std::vector<std::string>& p);
		void		cmdNick(Client& c, const std::vector<std::string>& p);
		void		cmdUser(Client& c, const std::vector<std::string>& p);
		void		cmdCap(Client& c, const std::vector<std::string>& p);
		void		cmdPing(Client& c, const std::vector<std::string>& p);
		void		cmdPong(Client& c, const std::vector<std::string>& p);
		void		cmdQuit(Client& c, const std::vector<std::string>& p);

		// channel lifecycle & messaging commands (es02_CmdChannel.cpp)
		Channel*	findChannel(const std::string& name);
		Channel*	createChannel(Client& creator, const std::string& name);
		void		deleteIfEmpty(Channel* ch);
		bool		canJoinChannel(Client& c, Channel* ch, const std::string& key);
		void		joinSingleChannel(Client& c, const std::string& name, const std::string& key);
		void		partSingleChannel(Client& c, const std::string& name, const std::string& reason);
		void		sendToChannel(Client& c, const std::string& target, const std::string& cmd,
						const std::string& text, bool silent);
		void		sendToUser(Client& c, const std::string& target, const std::string& cmd,
						const std::string& text, bool silent);
		void		sendMessage(Client& c, const std::vector<std::string>& p, const std::string& cmd);
		void		cmdJoin(Client& c, const std::vector<std::string>& p);
		void		cmdPart(Client& c, const std::vector<std::string>& p);
		void		cmdPrivmsg(Client& c, const std::vector<std::string>& p);
		void		cmdNotice(Client& c, const std::vector<std::string>& p);
		void		cmdWho(Client& c, const std::vector<std::string>& p);

		// operator moderation & mode commands (es03_CmdOperator.cpp)
		bool		kickSingleTarget(Client& op, Channel* ch, const std::string& nick,
						const std::string& reason);
		void		handleUserMode(Client& c, const std::vector<std::string>& p);
		bool		applyModeKey(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
						size_t& arg, std::string& outParam);
		bool		applyModeLimit(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
						size_t& arg, std::string& outParam);
		bool		applyModeOperator(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
						size_t& arg, std::string& outParam);
		bool		applyChannelModeChar(Client& c, Channel* ch, char mode, bool adding,
						const std::vector<std::string>& p, size_t& arg, std::string& outParam);
		void		cmdKick(Client& c, const std::vector<std::string>& p);
		void		cmdInvite(Client& c, const std::vector<std::string>& p);
		void		cmdTopic(Client& c, const std::vector<std::string>& p);
		void		cmdMode(Client& c, const std::vector<std::string>& p);

	public:

		Server(int port, const std::string& password);
		~Server(void);

		void		run(void);
};

#endif

