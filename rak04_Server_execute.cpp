#include "rak01_Server.hpp"
#include <cctype>

// ---------------------------------------------------------------- line parsing


// queues a standard numeric IRC server reply: ":ircserv <code> <nick or *> <text>"
void Server::replyToUser(Client& c, const std::string& code, const std::string& text)
{
	std::string target;

	if (c.nick.empty())
		target = "*";
	else
		target = c.nick;
	c.queue(":" SERVER_NAME " " + code + " " + target + " " + text);
}


// forwards post-registration commands to the channel/operator handlers in es02_CmdChannel.cpp and es03_CmdOperator.cpp
void Server::dispatchChannelCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p)
{
	if (cmd == "JOIN")
		this->cmdJoin(c, p);
	else if (cmd == "PART")
		this->cmdPart(c, p);
	else if (cmd == "PRIVMSG")
		this->cmdPrivmsg(c, p);
	else if (cmd == "NOTICE")
		this->cmdNotice(c, p);
	else if (cmd == "KICK")
		this->cmdKick(c, p);
	else if (cmd == "INVITE")
		this->cmdInvite(c, p);
	else if (cmd == "TOPIC")
		this->cmdTopic(c, p);
	else if (cmd == "MODE")
		this->cmdMode(c, p);
	else if (cmd == "WHO")
		this->cmdWho(c, p);
}


// handles handshake and connection commands that are allowed before registration finishes
bool Server::dispatchRegistrationCommand(Client& c, const std::string& cmd, const std::vector<std::string>& p)
{
	if (cmd == "PASS")
		this->cmdPass(c, p);
	else if (cmd == "NICK")
		this->cmdNick(c, p);
	else if (cmd == "USER")
		this->cmdUser(c, p);
	else if (cmd == "CAP")
		this->cmdCap(c, p);
	else if (cmd == "PING")
		this->cmdPing(c, p);
	else if (cmd == "PONG")
		this->cmdPong(c, p);
	else if (cmd == "QUIT")
		this->cmdQuit(c, p);
	else
		return (false);
	return (true);
}

void Server::execute(Client& c, const std::string& line) //all one lines end up here
{
	Message msg;

	msg = parseLine(line);
	if (msg.isValid() == false)
		return;
	if (this->dispatchRegistrationCommand(c, msg.command, msg.params) == true)
		return;
	if (isChannelCommand(msg.command) == false)
	{
		if (c.registered == true)
			this->replyToUser(c, "421", msg.command + " :Unknown command");
		return;
	}
	if (c.registered == false)
	{
		// block channel/message commands until PASS + NICK + USER handshake finishes
		this->replyToUser(c, "451", ":You have not registered");
		return;
	}
	this->dispatchChannelCommand(c, msg.command, msg.params);
}
