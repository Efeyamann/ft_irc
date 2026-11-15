#ifndef SERVER_HPP
#define SERVER_HPP

#include <csignal>
#include <map>
#include <string>
#include <vector>
#include "Client.hpp"
#include "Channel.hpp"

#define SERVER_NAME "ircserv"

extern volatile sig_atomic_t g_stop;

typedef std::vector<std::string> Params;

class Server
{
public:
	Server(int port, const std::string &password);
	~Server();

	void run();

private:
	typedef void (Server::*Handler)(Client &, const Params &);

	int								_listenFd;
	std::string						_password;
	std::map<int, Client *>			_clients;	// key: fd
	std::map<std::string, Channel *>	_channels;	// key: lowercase name
	std::map<std::string, Handler>	_commands;

	Server(const Server &);
	Server &operator=(const Server &);

	// network (Server.cpp)
	void		acceptClient();
	void		readClient(Client &c);
	void		writeClient(Client &c);
	void		removeClosedClients();

	// helpers (Commands.cpp)
	void		execute(Client &c, const std::string &line);
	void		reply(Client &c, const std::string &code, const std::string &text);
	void		quit(Client &c, const std::string &reason);
	void		tryRegister(Client &c);
	Client		*findClient(const std::string &nick);
	Channel		*findChannel(const std::string &name);
	void		deleteIfEmpty(Channel *ch);
	void		sendMessage(Client &c, const Params &p, const std::string &cmd);

	// commands (Commands.cpp)
	void		cmdPass(Client &c, const Params &p);
	void		cmdNick(Client &c, const Params &p);
	void		cmdUser(Client &c, const Params &p);
	void		cmdCap(Client &c, const Params &p);
	void		cmdPing(Client &c, const Params &p);
	void		cmdPong(Client &c, const Params &p);
	void		cmdQuit(Client &c, const Params &p);
	void		cmdJoin(Client &c, const Params &p);
	void		cmdPart(Client &c, const Params &p);
	void		cmdPrivmsg(Client &c, const Params &p);
	void		cmdNotice(Client &c, const Params &p);
	void		cmdKick(Client &c, const Params &p);
	void		cmdInvite(Client &c, const Params &p);
	void		cmdTopic(Client &c, const Params &p);
	void		cmdMode(Client &c, const Params &p);
	void		cmdWho(Client &c, const Params &p);
};

#endif
