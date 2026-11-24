#include "rak01_Server.hpp"
#include <cctype>

// ---------------------------------------------------------------- line parsing

static std::string toUpper(std::string s)
{
	size_t i;

	i = 0;
	while (i < s.size())
	{
		s[i] = std::toupper(static_cast<unsigned char>(s[i]));
		i++;
	}
	return (s);
}

static size_t skipSpaces(const std::string& line, size_t i)
{
	while (i < line.size() && line[i] == ' ')
		i++;
	return (i);
}

// parses one complete IRC line extracted from client.inbuf (after '\r\n' framing in readClient)
// RFC 1459 format: "[:prefix] COMMAND param param :trailing param with spaces"
// once a ':' appears after the command, the rest of the line is kept as a single parameter
static void parseLine(const std::string& line, std::string& cmd, std::vector<std::string>& params)
{
	size_t i;
	size_t end;
	std::string token;

	if (line.empty())
		return;

	i = 0;
	if (line[0] == ':')
		i = line.find(' ');

	while (i != std::string::npos && i < line.size())
	{
		i = skipSpaces(line, i);
		if (i >= line.size())
			break;
		if (cmd.empty() == false && line[i] == ':')
		{
			params.push_back(line.substr(i + 1));
			break;
		}
		end = line.find(' ', i);
		if (end == std::string::npos)
			token = line.substr(i);
		else
			token = line.substr(i, end - i);
		if (cmd.empty())
			cmd = toUpper(token);
		else
			params.push_back(token);
		i = end;
	}
}

static bool isChannelCommand(const std::string& cmd)
{
	if (cmd == "JOIN" || cmd == "PART" || cmd == "PRIVMSG" || cmd == "NOTICE")
		return (true);
	if (cmd == "KICK" || cmd == "INVITE" || cmd == "TOPIC" || cmd == "MODE" || cmd == "WHO")
		return (true);
	return (false);
}

// ---------------------------------------------------------------- command routing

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

void Server::execute(Client& c, const std::string& line)
{
	std::string cmd;
	std::vector<std::string> params;

	parseLine(line, cmd, params);
	if (cmd.empty())
		return;
	if (this->dispatchRegistrationCommand(c, cmd, params) == true)
		return;
	if (isChannelCommand(cmd) == false)
	{
		if (c.registered == true)
			this->reply(c, "421", cmd + " :Unknown command");
		return;
	}
	if (c.registered == false)
	{
		// block channel/message commands until PASS + NICK + USER handshake finishes
		this->reply(c, "451", ":You have not registered");
		return;
	}
	this->dispatchChannelCommand(c, cmd, params);
}
