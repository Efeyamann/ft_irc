#include "es_Channel.hpp"
#include <sstream>

Channel::Channel(const std::string &channelName)
	: name(channelName), limit(0), inviteOnly(false), topicRestricted(false)
{
}

bool Channel::has(Client *c) const
{
	return members.count(c) != 0;
}

bool Channel::isOp(Client *c) const
{
	return operators.count(c) != 0;
}

void Channel::remove(Client *c)
{
	members.erase(c);
	operators.erase(c);
	invited.erase(c);
}

void Channel::broadcast(const std::string &msg, Client *except)
{
	for (std::set<Client *>::iterator it = members.begin(); it != members.end(); ++it)
		if (*it != except)
			(*it)->queue(msg);
}

std::string Channel::namesList() const
{
	std::string list;
	for (std::set<Client *>::const_iterator it = members.begin(); it != members.end(); ++it)
	{
		if (!list.empty())
			list += " ";
		if (isOp(*it))
			list += "@";
		list += (*it)->nick;
	}
	return list;
}

std::string Channel::modeString() const
{
	std::string modes = "+";
	std::string params;
	if (inviteOnly)
		modes += "i";
	if (topicRestricted)
		modes += "t";
	if (!key.empty())
	{
		modes += "k";
		params += " " + key;
	}
	if (limit)
	{
		std::ostringstream oss;
		oss << limit;
		modes += "l";
		params += " " + oss.str();
	}
	return modes + params;
}
