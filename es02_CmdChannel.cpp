#include "rak01_Server.hpp"
#include <cctype>

// ---------------------------------------------------------------- channel utilities

static std::string toLower(std::string s)
{
	size_t i;

	i = 0;
	while (i < s.size())
	{
		s[i] = std::tolower(static_cast<unsigned char>(s[i]));
		i++;
	}
	return (s);
}

static std::vector<std::string> splitList(const std::string& s, char sep)
{
	std::vector<std::string> out;
	size_t start;
	size_t pos;

	start = 0;
	pos = s.find(sep, start);
	while (pos != std::string::npos)
	{
		out.push_back(s.substr(start, pos - start));
		start = pos + 1;
		pos = s.find(sep, start);
	}
	out.push_back(s.substr(start));
	return (out);
}

// RFC 1459 channel names start with '#' or '&', length 2..50, and contain no space, comma, or BEL
static bool isValidChannelName(const std::string& s)
{
	if (s.size() < 2 || s.size() > 50)
		return (false);
	if (s[0] != '#' && s[0] != '&')
		return (false);
	if (s.find_first_of(" ,\a") != std::string::npos)
		return (false);
	return (true);
}

// ---------------------------------------------------------------- channel lifecycle helpers

Channel* Server::findChannel(const std::string& name)
{
	std::map<std::string, Channel*>::iterator it;

	it = this->_channels.find(toLower(name));
	if (it == this->_channels.end())
		return (NULL);
	return (it->second);
}

Channel* Server::createChannel(Client& creator, const std::string& name)
{
	Channel* ch;
	std::string key;

	key = toLower(name);
	ch = NULL;
	try
	{
		ch = new Channel(name);
		this->_channels[key] = ch;
		ch->grantOp(&creator);
	}
	catch (const std::exception&)
	{
		delete ch;
		this->_channels.erase(key);
		throw;
	}
	return (ch);
}

void Server::deleteIfEmpty(Channel* ch)
{
	if (ch->isEmpty() == false)
		return;
	this->_channels.erase(toLower(ch->name));
	delete ch;
}

// ---------------------------------------------------------------- JOIN / PART helpers & commands

bool Server::canJoinChannel(Client& c, Channel* ch, const std::string& key)
{
	if (ch->inviteOnly == true && ch->isInvited(&c) == false)
	{
		this->replyToUser(c, "473", ch->name + " :Cannot join channel (+i)");
		return (false);
	}
	if (ch->key.empty() == false && key != ch->key)
	{
		this->replyToUser(c, "475", ch->name + " :Cannot join channel (+k)");
		return (false);
	}
	if (ch->limit > 0 && ch->members.size() >= ch->limit)
	{
		this->replyToUser(c, "471", ch->name + " :Cannot join channel (+l)");
		return (false);
	}
	return (true);
}

void Server::joinSingleChannel(Client& c, const std::string& name, const std::string& key)
{
	Channel* ch;

	if (isValidChannelName(name) == false)
	{
		this->replyToUser(c, "403", name + " :No such channel");
		return;
	}
	ch = this->findChannel(name);
	if (ch == NULL)
		ch = this->createChannel(c, name);
	else
	{
		if (ch->has(&c) == true)
			return;
		if (this->canJoinChannel(c, ch, key) == false)
			return;
	}
	ch->addMember(&c);
	ch->broadcast(":" + c.prefix() + " JOIN " + ch->name);
	if (ch->topic.empty() == false)
		this->replyToUser(c, "332", ch->name + " :" + ch->topic);
	this->replyToUser(c, "353", "= " + ch->name + " :" + ch->namesList());
	this->replyToUser(c, "366", ch->name + " :End of /NAMES list");
}

void Server::cmdJoin(Client& c, const std::vector<std::string>& p)
{
	std::vector<std::string> names;
	std::vector<std::string> keys;
	std::string key;
	size_t i;

	if (p.empty())
	{
		this->replyToUser(c, "461", "JOIN :Not enough parameters");
		return;
	}
	names = splitList(p[0], ',');
	if (p.size() > 1)
		keys = splitList(p[1], ',');

	i = 0;
	while (i < names.size())
	{
		if (i < keys.size())
			key = keys[i];
		else
			key = "";
		this->joinSingleChannel(c, names[i], key);
		i++;
	}
}

void Server::partSingleChannel(Client& c, const std::string& name, const std::string& reason)
{
	Channel* ch;
	std::string msg;

	ch = this->findChannel(name);
	if (ch == NULL)
	{
		this->replyToUser(c, "403", name + " :No such channel");
		return;
	}
	if (ch->has(&c) == false)
	{
		this->replyToUser(c, "442", ch->name + " :You're not on that channel");
		return;
	}
	msg = ":" + c.prefix() + " PART " + ch->name;
	if (reason.empty() == false)
		msg += " :" + reason;
	ch->broadcast(msg);
	ch->remove(&c);
	this->deleteIfEmpty(ch);
}

void Server::cmdPart(Client& c, const std::vector<std::string>& p)
{
	std::vector<std::string> names;
	std::string reason;
	size_t i;

	if (p.empty())
	{
		this->replyToUser(c, "461", "PART :Not enough parameters");
		return;
	}
	names = splitList(p[0], ',');
	if (p.size() > 1)
		reason = p[1];

	i = 0;
	while (i < names.size())
	{
		this->partSingleChannel(c, names[i], reason);
		i++;
	}
}

// ---------------------------------------------------------------- messaging & WHO commands

void Server::sendToChannel(Client& c, const std::string& target, const std::string& cmd,
	const std::string& text, bool silent)
{
	Channel* ch;

	ch = this->findChannel(target);
	if (ch == NULL)
	{
		if (silent == false)
			this->replyToUser(c, "403", target + " :No such channel");
		return;
	}
	if (ch->has(&c) == false)
	{
		if (silent == false)
			this->replyToUser(c, "404", ch->name + " :Cannot send to channel");
		return;
	}
	ch->broadcast(":" + c.prefix() + " " + cmd + " " + ch->name + " :" + text, &c);
}

void Server::sendToUser(Client& c, const std::string& target, const std::string& cmd,
	const std::string& text, bool silent)
{
	Client* dest;

	dest = this->findClient(target);
	if (dest == NULL)
	{
		if (silent == false)
			this->replyToUser(c, "401", target + " :No such nick/channel");
		return;
	}
	dest->queue(":" + c.prefix() + " " + cmd + " " + dest->nick + " :" + text);
}

// shared implementation for PRIVMSG and NOTICE; NOTICE suppresses all numeric error replies
void Server::sendMessage(Client& c, const std::vector<std::string>& p, const std::string& cmd)
{
	bool silent;
	std::vector<std::string> targets;
	size_t i;

	silent = (cmd == "NOTICE");
	if (p.empty())
	{
		if (silent == false)
			this->replyToUser(c, "411", ":No recipient given (" + cmd + ")");
		return;
	}
	if (p.size() < 2 || p[1].empty())
	{
		if (silent == false)
			this->replyToUser(c, "412", ":No text to send");
		return;
	}

	targets = splitList(p[0], ',');
	i = 0;
	while (i < targets.size())
	{
		if (targets[i].empty() == false && (targets[i][0] == '#' || targets[i][0] == '&'))
			this->sendToChannel(c, targets[i], cmd, p[1], silent);
		else
			this->sendToUser(c, targets[i], cmd, p[1], silent);
		i++;
	}
}

void Server::cmdPrivmsg(Client& c, const std::vector<std::string>& p)
{
	this->sendMessage(c, p, "PRIVMSG");
}

void Server::cmdNotice(Client& c, const std::vector<std::string>& p)
{
	this->sendMessage(c, p, "NOTICE");
}

void Server::cmdWho(Client& c, const std::vector<std::string>& p)
{
	std::string mask;

	if (p.empty())
		mask = "*";
	else
		mask = p[0];
	this->replyToUser(c, "315", mask + " :End of WHO list");
}
