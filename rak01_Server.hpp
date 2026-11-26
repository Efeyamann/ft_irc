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
typedef std::vector<std::string>		CommandParams;

struct ModeChange;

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
		int								_reserveFd;
		std::string						_password;
		ClientMap						_clients; //better than implementing 2d arrays
		ChannelMap						_channels;

		Server(const Server& other);
		Server& operator=(const Server& other);

		// network layer
		void		buildPollFdQueue(PollFdQueue& fds_queue);
		void		handlePollEvents(const PollFdQueue& fds);
		void		handleKnownClientEvent(const pollfd& pfd);
		void		pullFromAcceptQueue(void);
		void		processIncomingLines(Client& client);
		void		recvCallReceiveBuffer(Client& client);
		void		sendCallSendBuffer(Client& client);
		void		removeClosedClients(void);

		// command parsing
		bool		dispatchRegistrationCommand(Client& c, const std::string& cmd, const CommandParams& p);
		bool		dispatchChannelCommand(Client& c, const std::string& cmd, const CommandParams& p);
		void		execute(Client& c, const std::string& line);

		// shared server utilities (rak03_Server_poll_utils.cpp, rak04_Server_execute.cpp)
		void		replyToUser(Client& c, const std::string& code, const std::string& text);
		void		disconnectClient(Client& c, const std::string& reason);

		// registration & connection commands (es00_CmdAuth.cpp)
		Client*		findClient(const std::string& nickname);
		void		tryRegister(Client& client);
		void		broadcastNickChange(Client& client, const std::string& newNick);
		void		cmdPass(Client& client, const CommandParams& params);
		void		cmdNick(Client& client, const CommandParams& params);
		void		cmdUser(Client& client, const CommandParams& params);
		void		cmdCap(Client& client, const CommandParams& params);
		void		cmdPing(Client& client, const CommandParams& params);
		void		cmdPong(Client& client, const CommandParams& params);
		void		cmdQuit(Client& client, const CommandParams& params);

		// channel lifecycle & messaging commands (es02_CmdChannel.cpp)
		Channel*	findChannel(const std::string& channelName);
		Channel*	createChannel(Client& creator, const std::string& channelName);
		void		deleteIfEmpty(Channel* channel);
		bool		canJoinChannel(Client& client, Channel* channel, const std::string& key);
		void		joinSingleChannel(Client& client, const std::string& channelName, const std::string& key);
		void		partSingleChannel(Client& client, const std::string& channelName, const std::string& reason);
		void		sendToChannel(Client& sender, const std::string& channelName, const std::string& command,
						const std::string& text, bool suppressErrors);
		void		sendToUser(Client& sender, const std::string& targetNick, const std::string& command,
						const std::string& text, bool suppressErrors);
		void		sendMessage(Client& sender, const CommandParams& params, const std::string& command);
		void		cmdJoin(Client& client, const CommandParams& params);
		void		cmdPart(Client& client, const CommandParams& params);
		void		cmdPrivmsg(Client& client, const CommandParams& params);
		void		cmdNotice(Client& client, const CommandParams& params);
		void		cmdWho(Client& client, const CommandParams& params);

		// operator moderation commands (es03_CmdOperator.cpp)
		bool		kickSingleTarget(Client& operatorClient, Channel* channel, const std::string& targetNick,
						const std::string& reason);
		void		cmdKick(Client& client, const CommandParams& params);
		void		cmdInvite(Client& client, const CommandParams& params);
		void		cmdTopic(Client& client, const CommandParams& params);

		// channel & user mode commands (es04_CmdMode.cpp)
		void		handleUserMode(Client& client, const CommandParams& params);
		bool		applyModeKey(ModeChange& change);
		bool		applyModeLimit(ModeChange& change);
		bool		applyModeOperator(ModeChange& change);
		bool		applyChannelModeChar(ModeChange& change, char modeFlag);
		void		applyChannelModes(Client& client, Channel* channel, const CommandParams& params);
		void		cmdMode(Client& client, const CommandParams& params);

	public:

		Server(int port, const std::string& password);
		~Server(void);

		void		run(void);
};

struct Message
{
	std::string					prefix;
	std::string					command;
	CommandParams	params;

	bool	isValid(void) const
	{
		return (this->command.empty() == false);
	}
};

std::string		toUpper(std::string text);
std::string		toLower(std::string text);
CommandParams	splitList(const std::string& rawList, char delimiter);
Message			parseLine(const std::string& line);

#endif

