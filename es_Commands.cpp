#include "rak_Server.hpp"
#include <cctype>
#include <cstdlib>

// ---------------------------------------------------------------- utilities

static std::string toLower(std::string s)
{
	for (size_t i = 0; i < s.size(); ++i)
		s[i] = std::tolower(static_cast<unsigned char>(s[i]));
	return s;
}

static Params split(const std::string &s, char sep)
{
	Params out;
	size_t start = 0;
	size_t pos;
	while ((pos = s.find(sep, start)) != std::string::npos)
	{
		out.push_back(s.substr(start, pos - start));
		start = pos + 1;
	}
	out.push_back(s.substr(start));
	return out;
}

static bool isChannelName(const std::string &s)
{
	if (s.size() < 2 || s.size() > 50 || (s[0] != '#' && s[0] != '&'))
		return false;
	return s.find_first_of(" ,\a") == std::string::npos;
}

// ---------------------------------------------------------------- channel helpers

Channel *Server::findChannel(const std::string &name)
{
	std::map<std::string, Channel *>::iterator it = _channels.find(toLower(name));
	return it == _channels.end() ? NULL : it->second;
}

void Server::deleteIfEmpty(Channel *ch)
{
	if (!ch->members.empty())
		return;
	_channels.erase(toLower(ch->name));
	delete ch;
}

// ---------------------------------------------------------------- channels

void Server::cmdJoin(Client &c, const Params &p)
{
	if (p.empty())
		return reply(c, "461", "JOIN :Not enough parameters");
	Params names = split(p[0], ',');
	Params keys = p.size() > 1 ? split(p[1], ',') : Params();
	for (size_t i = 0; i < names.size(); ++i)
	{
		const std::string &name = names[i];
		std::string key = i < keys.size() ? keys[i] : "";
		if (!isChannelName(name))
		{
			reply(c, "403", name + " :No such channel");
			continue;
		}
		Channel *ch = findChannel(name);
		if (!ch)
		{
			ch = new Channel(name);
			_channels[toLower(name)] = ch;
			ch->operators.insert(&c);	// creator is the first operator
		}
		else if (ch->has(&c))
			continue;
		else if (ch->inviteOnly && !ch->invited.count(&c))
		{
			reply(c, "473", ch->name + " :Cannot join channel (+i)");
			continue;
		}
		else if (!ch->key.empty() && key != ch->key)
		{
			reply(c, "475", ch->name + " :Cannot join channel (+k)");
			continue;
		}
		else if (ch->limit && ch->members.size() >= ch->limit)
		{
			reply(c, "471", ch->name + " :Cannot join channel (+l)");
			continue;
		}
		ch->members.insert(&c);
		ch->invited.erase(&c);
		ch->broadcast(":" + c.prefix() + " JOIN " + ch->name);
		if (!ch->topic.empty())
			reply(c, "332", ch->name + " :" + ch->topic);
		reply(c, "353", "= " + ch->name + " :" + ch->namesList());
		reply(c, "366", ch->name + " :End of /NAMES list");
	}
}

void Server::cmdPart(Client &c, const Params &p)
{
	if (p.empty())
		return reply(c, "461", "PART :Not enough parameters");
	Params names = split(p[0], ',');
	for (size_t i = 0; i < names.size(); ++i)
	{
		Channel *ch = findChannel(names[i]);
		if (!ch)
		{
			reply(c, "403", names[i] + " :No such channel");
			continue;
		}
		if (!ch->has(&c))
		{
			reply(c, "442", ch->name + " :You're not on that channel");
			continue;
		}
		ch->broadcast(":" + c.prefix() + " PART " + ch->name + (p.size() > 1 ? " :" + p[1] : ""));
		ch->remove(&c);
		deleteIfEmpty(ch);
	}
}

void Server::sendMessage(Client &c, const Params &p, const std::string &cmd)
{
	bool notice = (cmd == "NOTICE");	// NOTICE never generates error replies
	if (p.empty())
	{
		if (!notice)
			reply(c, "411", ":No recipient given (" + cmd + ")");
		return;
	}
	if (p.size() < 2 || p[1].empty())
	{
		if (!notice)
			reply(c, "412", ":No text to send");
		return;
	}
	Params targets = split(p[0], ',');
	for (size_t i = 0; i < targets.size(); ++i)
	{
		const std::string &t = targets[i];
		if (!t.empty() && (t[0] == '#' || t[0] == '&'))
		{
			Channel *ch = findChannel(t);
			if (!ch)
			{
				if (!notice)
					reply(c, "403", t + " :No such channel");
			}
			else if (!ch->has(&c))
			{
				if (!notice)
					reply(c, "404", ch->name + " :Cannot send to channel");
			}
			else
				ch->broadcast(":" + c.prefix() + " " + cmd + " " + ch->name + " :" + p[1], &c);
			continue;
		}
		Client *target = findClient(t);
		if (target)
			target->queue(":" + c.prefix() + " " + cmd + " " + target->nick + " :" + p[1]);
		else if (!notice)
			reply(c, "401", t + " :No such nick/channel");
	}
}

void Server::cmdPrivmsg(Client &c, const Params &p)
{
	sendMessage(c, p, "PRIVMSG");
}

void Server::cmdNotice(Client &c, const Params &p)
{
	sendMessage(c, p, "NOTICE");
}

// ---------------------------------------------------------------- operator commands

void Server::cmdKick(Client &c, const Params &p)
{
	if (p.size() < 2)
		return reply(c, "461", "KICK :Not enough parameters");
	Channel *ch = findChannel(p[0]);
	if (!ch)
		return reply(c, "403", p[0] + " :No such channel");
	if (!ch->has(&c))
		return reply(c, "442", ch->name + " :You're not on that channel");
	if (!ch->isOp(&c))
		return reply(c, "482", ch->name + " :You're not channel operator");
	std::string reason = p.size() > 2 && !p[2].empty() ? p[2] : c.nick;
	Params nicks = split(p[1], ',');
	for (size_t i = 0; i < nicks.size(); ++i)
	{
		Client *target = findClient(nicks[i]);
		if (!target || !ch->has(target))
		{
			reply(c, "441", nicks[i] + " " + ch->name + " :They aren't on that channel");
			continue;
		}
		ch->broadcast(":" + c.prefix() + " KICK " + ch->name + " " + target->nick + " :" + reason);
		ch->remove(target);
		if (ch->members.empty())
			return deleteIfEmpty(ch);	// operator kicked themselves out of an otherwise empty channel
	}
}

void Server::cmdInvite(Client &c, const Params &p)
{
	if (p.size() < 2)
		return reply(c, "461", "INVITE :Not enough parameters");
	Client *target = findClient(p[0]);
	if (!target)
		return reply(c, "401", p[0] + " :No such nick/channel");
	Channel *ch = findChannel(p[1]);
	if (!ch)
		return reply(c, "403", p[1] + " :No such channel");
	if (!ch->has(&c))
		return reply(c, "442", ch->name + " :You're not on that channel");
	if (ch->inviteOnly && !ch->isOp(&c))
		return reply(c, "482", ch->name + " :You're not channel operator");
	if (ch->has(target))
		return reply(c, "443", target->nick + " " + ch->name + " :is already on channel");
	ch->invited.insert(target);
	reply(c, "341", target->nick + " " + ch->name);
	target->queue(":" + c.prefix() + " INVITE " + target->nick + " :" + ch->name);
}

void Server::cmdTopic(Client &c, const Params &p)
{
	if (p.empty())
		return reply(c, "461", "TOPIC :Not enough parameters");
	Channel *ch = findChannel(p[0]);
	if (!ch)
		return reply(c, "403", p[0] + " :No such channel");
	if (!ch->has(&c))
		return reply(c, "442", ch->name + " :You're not on that channel");
	if (p.size() == 1)
	{
		if (ch->topic.empty())
			return reply(c, "331", ch->name + " :No topic is set");
		return reply(c, "332", ch->name + " :" + ch->topic);
	}
	if (ch->topicRestricted && !ch->isOp(&c))
		return reply(c, "482", ch->name + " :You're not channel operator");
	ch->topic = p[1];
	ch->broadcast(":" + c.prefix() + " TOPIC " + ch->name + " :" + ch->topic);
}

static bool parseLimit(const std::string &s, size_t &out)
{
	if (s.empty() || s.size() > 6 || s.find_first_not_of("0123456789") != std::string::npos)
		return false;
	out = std::atoi(s.c_str());
	return out > 0;
}

void Server::cmdMode(Client &c, const Params &p)
{
	if (p.empty() || p[0].empty())
		return reply(c, "461", "MODE :Not enough parameters");

	// user modes: none are supported, just answer clients that set or ask for their own
	if (p[0][0] != '#' && p[0][0] != '&')
	{
		Client *target = findClient(p[0]);
		if (!target)
			return reply(c, "401", p[0] + " :No such nick/channel");
		if (target != &c)
			return reply(c, "502", ":Cannot change mode for other users");
		if (p.size() == 1)
			reply(c, "221", "+");
		return;
	}

	Channel *ch = findChannel(p[0]);
	if (!ch)
		return reply(c, "403", p[0] + " :No such channel");
	if (p.size() == 1)
		return reply(c, "324", ch->name + " " + ch->modeString());
	if (p[1] == "b" || p[1] == "+b")	// ban list query sent by clients on join
		return reply(c, "368", ch->name + " :End of channel ban list");
	if (!ch->isOp(&c))
		return reply(c, "482", ch->name + " :You're not channel operator");

	bool adding = true;
	char lastSign = 0;
	std::string applied;
	std::string appliedArgs;
	size_t arg = 2;
	const std::string &modes = p[1];
	for (size_t i = 0; i < modes.size(); ++i)
	{
		char m = modes[i];
		if (m == '+' || m == '-')
		{
			adding = (m == '+');
			continue;
		}
		std::string param;
		if (m == 'i')
			ch->inviteOnly = adding;
		else if (m == 't')
			ch->topicRestricted = adding;
		else if (m == 'k')
		{
			if (adding)
			{
				if (arg >= p.size() || p[arg].empty())
				{
					reply(c, "461", "MODE :Not enough parameters");
					continue;
				}
				ch->key = p[arg++];
				param = ch->key;
			}
			else
			{
				if (arg < p.size())
					++arg;	// -k carries the old key as parameter
				ch->key.clear();
			}
		}
		else if (m == 'l')
		{
			if (adding)
			{
				size_t limit;
				if (arg >= p.size())
				{
					reply(c, "461", "MODE :Not enough parameters");
					continue;
				}
				if (!parseLimit(p[arg++], limit))
					continue;
				ch->limit = limit;
				param = p[arg - 1];
			}
			else
				ch->limit = 0;
		}
		else if (m == 'o')
		{
			if (arg >= p.size())
			{
				reply(c, "461", "MODE :Not enough parameters");
				continue;
			}
			Client *target = findClient(p[arg]);
			if (!target || !ch->has(target))
			{
				reply(c, "441", p[arg++] + " " + ch->name + " :They aren't on that channel");
				continue;
			}
			++arg;
			if (adding)
				ch->operators.insert(target);
			else
				ch->operators.erase(target);
			param = target->nick;
		}
		else
		{
			reply(c, "472", std::string(1, m) + " :is unknown mode char to me");
			continue;
		}
		char sign = adding ? '+' : '-';
		if (sign != lastSign)
			applied += sign;
		lastSign = sign;
		applied += m;
		if (!param.empty())
			appliedArgs += " " + param;
	}
	if (!applied.empty())
		ch->broadcast(":" + c.prefix() + " MODE " + ch->name + " " + applied + appliedArgs);
}

void Server::cmdWho(Client &c, const Params &p)
{
	reply(c, "315", (p.empty() ? "*" : p[0]) + " :End of WHO list");
}
