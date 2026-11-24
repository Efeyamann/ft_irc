#include "rak01_Server.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>

// ---------------------------------------------------------------- operator utilities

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

static bool parsePositiveLimit(const std::string& s, size_t& out)
{
	size_t i;
	int value;

	if (s.empty() || s.size() > 6)
		return (false);

	i = 0;
	while (i < s.size())
	{
		if (std::isdigit(static_cast<unsigned char>(s[i])) == 0)
			return (false);
		i++;
	}

	value = std::atoi(s.c_str());
	if (value <= 0)
		return (false);
	out = static_cast<size_t>(value);
	return (true);
}

// ---------------------------------------------------------------- KICK / INVITE / TOPIC

// returns true if the channel became empty and was deleted (caller must stop touching ch)
bool Server::kickSingleTarget(Client& op, Channel* ch, const std::string& nick,
	const std::string& reason)
{
	Client* target;

	target = this->findClient(nick);
	if (target == NULL || ch->has(target) == false)
	{
		this->replyToUser(op, "441", nick + " " + ch->name + " :They aren't on that channel");
		return (false);
	}
	ch->broadcast(":" + op.prefix() + " KICK " + ch->name + " " + target->nick + " :" + reason);
	ch->remove(target);
	if (ch->isEmpty() == true)
	{
		this->deleteIfEmpty(ch);
		return (true);
	}
	return (false);
}

void Server::cmdKick(Client& c, const std::vector<std::string>& p)
{
	Channel* ch;
	std::string reason;
	std::vector<std::string> nicks;
	size_t i;

	if (p.size() < 2)
	{
		this->replyToUser(c, "461", "KICK :Not enough parameters");
		return;
	}
	ch = this->findChannel(p[0]);
	if (ch == NULL)
	{
		this->replyToUser(c, "403", p[0] + " :No such channel");
		return;
	}
	if (ch->has(&c) == false)
	{
		this->replyToUser(c, "442", ch->name + " :You're not on that channel");
		return;
	}
	if (ch->isOp(&c) == false)
	{
		this->replyToUser(c, "482", ch->name + " :You're not channel operator");
		return;
	}

	if (p.size() > 2 && p[2].empty() == false)
		reason = p[2];
	else
		reason = c.nick;

	nicks = splitList(p[1], ',');
	i = 0;
	while (i < nicks.size())
	{
		if (this->kickSingleTarget(c, ch, nicks[i], reason) == true)
			return;
		i++;
	}
}

void Server::cmdInvite(Client& c, const std::vector<std::string>& p)
{
	Client* target;
	Channel* ch;

	if (p.size() < 2)
	{
		this->replyToUser(c, "461", "INVITE :Not enough parameters");
		return;
	}
	target = this->findClient(p[0]);
	if (target == NULL)
	{
		this->replyToUser(c, "401", p[0] + " :No such nick/channel");
		return;
	}
	ch = this->findChannel(p[1]);
	if (ch == NULL)
	{
		this->replyToUser(c, "403", p[1] + " :No such channel");
		return;
	}
	if (ch->has(&c) == false)
	{
		this->replyToUser(c, "442", ch->name + " :You're not on that channel");
		return;
	}
	if (ch->inviteOnly == true && ch->isOp(&c) == false)
	{
		this->replyToUser(c, "482", ch->name + " :You're not channel operator");
		return;
	}
	if (ch->has(target) == true)
	{
		this->replyToUser(c, "443", target->nick + " " + ch->name + " :is already on channel");
		return;
	}
	ch->invite(target);
	this->replyToUser(c, "341", target->nick + " " + ch->name);
	target->queue(":" + c.prefix() + " INVITE " + target->nick + " :" + ch->name);
}

void Server::cmdTopic(Client& c, const std::vector<std::string>& p)
{
	Channel* ch;

	if (p.empty())
	{
		this->replyToUser(c, "461", "TOPIC :Not enough parameters");
		return;
	}
	ch = this->findChannel(p[0]);
	if (ch == NULL)
	{
		this->replyToUser(c, "403", p[0] + " :No such channel");
		return;
	}
	if (ch->has(&c) == false)
	{
		this->replyToUser(c, "442", ch->name + " :You're not on that channel");
		return;
	}
	if (p.size() == 1)
	{
		if (ch->topic.empty())
			this->replyToUser(c, "331", ch->name + " :No topic is set");
		else
			this->replyToUser(c, "332", ch->name + " :" + ch->topic);
		return;
	}
	if (ch->topicRestricted == true && ch->isOp(&c) == false)
	{
		this->replyToUser(c, "482", ch->name + " :You're not channel operator");
		return;
	}
	ch->topic = p[1];
	ch->broadcast(":" + c.prefix() + " TOPIC " + ch->name + " :" + ch->topic);
}

// ---------------------------------------------------------------- MODE helpers & command

// user modes are not used; answer self-queries cleanly so IRC clients like irssi stay happy
void Server::handleUserMode(Client& c, const std::vector<std::string>& p)
{
	Client* target;

	target = this->findClient(p[0]);
	if (target == NULL)
	{
		this->replyToUser(c, "401", p[0] + " :No such nick/channel");
		return;
	}
	if (target != &c)
	{
		this->replyToUser(c, "502", ":Cannot change mode for other users");
		return;
	}
	if (p.size() == 1)
		this->replyToUser(c, "221", "+");
}

bool Server::applyModeKey(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
	size_t& arg, std::string& outParam)
{
	if (adding == true)
	{
		if (arg >= p.size() || p[arg].empty())
		{
			this->replyToUser(c, "461", "MODE :Not enough parameters");
			return (false);
		}
		if (p[arg].find_first_of(" ,\t\r\n") != std::string::npos)
		{
			arg++;
			return (false);
		}
		ch->key = p[arg];
		outParam = ch->key;
		arg++;
		return (true);
	}
	// some clients pass the old key alongside -k; consume it if present
	if (arg < p.size())
		arg++;
	ch->key.clear();
	return (true);
}

bool Server::applyModeLimit(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
	size_t& arg, std::string& outParam)
{
	size_t limit;
	std::ostringstream oss;

	if (adding == false)
	{
		ch->limit = 0;
		return (true);
	}
	if (arg >= p.size())
	{
		this->replyToUser(c, "461", "MODE :Not enough parameters");
		return (false);
	}
	if (parsePositiveLimit(p[arg], limit) == false)
	{
		arg++;
		return (false);
	}
	ch->limit = limit;
	oss << limit;
	outParam = oss.str();
	arg++;
	return (true);
}

bool Server::applyModeOperator(Client& c, Channel* ch, bool adding, const std::vector<std::string>& p,
	size_t& arg, std::string& outParam)
{
	Client* target;

	if (arg >= p.size())
	{
		this->replyToUser(c, "461", "MODE :Not enough parameters");
		return (false);
	}
	target = this->findClient(p[arg]);
	if (target == NULL || ch->has(target) == false)
	{
		this->replyToUser(c, "441", p[arg] + " " + ch->name + " :They aren't on that channel");
		arg++;
		return (false);
	}
	arg++;
	if (adding == true)
		ch->grantOp(target);
	else
		ch->revokeOp(target);
	outParam = target->nick;
	return (true);
}

bool Server::applyChannelModeChar(Client& c, Channel* ch, char mode, bool adding,
	const std::vector<std::string>& p, size_t& arg, std::string& outParam)
{
	if (mode == 'i')
	{
		ch->inviteOnly = adding;
		return (true);
	}
	if (mode == 't')
	{
		ch->topicRestricted = adding;
		return (true);
	}
	if (mode == 'k')
		return (this->applyModeKey(c, ch, adding, p, arg, outParam));
	if (mode == 'l')
		return (this->applyModeLimit(c, ch, adding, p, arg, outParam));
	if (mode == 'o')
		return (this->applyModeOperator(c, ch, adding, p, arg, outParam));

	this->replyToUser(c, "472", std::string(1, mode) + " :is unknown mode char to me");
	return (false);
}

void Server::cmdMode(Client& c, const std::vector<std::string>& p)
{
	Channel* ch;
	bool adding;
	char lastSign;
	char sign;
	std::string applied;
	std::string appliedArgs;
	std::string param;
	size_t arg;
	size_t i;

	if (p.empty() || p[0].empty())
	{
		this->replyToUser(c, "461", "MODE :Not enough parameters");
		return;
	}
	if (p[0][0] != '#' && p[0][0] != '&')
	{
		this->handleUserMode(c, p);
		return;
	}
	ch = this->findChannel(p[0]);
	if (ch == NULL)
	{
		this->replyToUser(c, "403", p[0] + " :No such channel");
		return;
	}
	if (p.size() == 1)
	{
		this->replyToUser(c, "324", ch->name + " " + ch->modeString());
		return;
	}
	if (p[1] == "b" || p[1] == "+b")
	{
		// ban list query sent automatically by IRC clients on channel join
		this->replyToUser(c, "368", ch->name + " :End of channel ban list");
		return;
	}
	if (ch->isOp(&c) == false)
	{
		this->replyToUser(c, "482", ch->name + " :You're not channel operator");
		return;
	}

	adding = true;
	lastSign = 0;
	arg = 2;
	i = 0;
	while (i < p[1].size())
	{
		if (p[1][i] == '+' || p[1][i] == '-')
		{
			adding = (p[1][i] == '+');
			i++;
			continue;
		}
		param.clear();
		if (this->applyChannelModeChar(c, ch, p[1][i], adding, p, arg, param) == true)
		{
			if (adding == true)
				sign = '+';
			else
				sign = '-';
			if (sign != lastSign)
				applied += sign;
			lastSign = sign;
			applied += p[1][i];
			if (param.empty() == false)
				appliedArgs += " " + param;
		}
		i++;
	}
	if (applied.empty() == false)
		ch->broadcast(":" + c.prefix() + " MODE " + ch->name + " " + applied + appliedArgs);
}
