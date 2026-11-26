#ifndef RAK01_SERVER_HPP
#define RAK01_SERVER_HPP

#include <csignal>
#include <map>
#include <poll.h>
#include <set>
#include <string>
#include <vector>
#include "rak02_Client.hpp"
#include "es01_Channel.hpp"

#define SERVER_NAME "ircserv"

typedef std::map<int, Client*>			ClientMap;
typedef ClientMap::iterator				ClientMapIterator;
typedef std::map<std::string, Channel*>	ChannelMap;
typedef ChannelMap::iterator			ChannelMapIterator;
typedef std::set<Client*>				ClientSet;
typedef ClientSet::iterator				ClientSetIterator;
typedef std::vector<pollfd>				PollFdQueue;

//extern, there is a g_stop named variable in another translation unit 
//volatile, tells the compiler dont cache g_stop in registers or optimize it any formof read write, just use memory
//sig_atomic_t is an integer type that its read write cannot be interrupted, its usefull for signals
extern volatile sig_atomic_t g_stop;

//threading is forbidden, we must use single poll call for every socket
//poll is not enough, need to use NONBLOCK sockets
class Server
{
	private:
		
		int								_listenFd;
		std::string						_password;
		ClientMap						_clients; //better than implementing 2d arrays
		ChannelMap						_channels;

		Server(const Server& other); //orthodox antitheft
		Server& operator=(const Server& other);

		// network layer
		void		buildPollFdQueue(PollFdQueue& fds_queue);
		void		handlePollEvents(const PollFdQueue& fds);
		void		handleKnownClientEvent(const pollfd& pfd);
		void		pullFromAcceptQueue(void);
		void		recvCallReceiveBuffer(Client& c);
		void		sendCallSendBuffer(Client& c);
		void		removeClosedClients(void);

		// command parsing
		bool		dispatchRegistrationCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p);
		void		dispatchChannelCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p);
		void		execute(Client& c, const std::string& line);

		// shared server utilities (rak05_utils.cpp)
		void		replyToUser(Client& c, const std::string& code, const std::string& text);
		void		disconnectClient(Client& c, const std::string& reason);

		// registration & connection commands (es00_CmdAuth.cpp)
		Client*		findClient(const std::string& nick);
		void		tryRegister(Client& c);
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

struct Message
{
	std::string					prefix;
	std::string					command;
	std::vector<std::string>	params;

	bool	isValid(void) const
	{
		return (this->command.empty() == false);
	}
};

bool	isChannelCommand(const std::string& cmd);
Message	parseLine(const std::string& line);

#endif

