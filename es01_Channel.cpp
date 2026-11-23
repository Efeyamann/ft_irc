#include "es01_Channel.hpp"
#include <sstream>

Channel::Channel(const std::string& channelName)
	: name(channelName), limit(0), inviteOnly(false), topicRestricted(false)
{
}

Channel::~Channel(void)
{
}

bool Channel::has(Client* c) const
{
	return (this->members.count(c) != 0);
}

bool Channel::isOp(Client* c) const
{
	return (this->operators.count(c) != 0);
}

bool Channel::isInvited(Client* c) const
{
	return (this->invited.count(c) != 0);
}

bool Channel::isEmpty(void) const
{
	return (this->members.empty());
}

void Channel::addMember(Client* c)
{
	this->members.insert(c);
	// an invitation grants a single entry; consume it once the client joins
	this->invited.erase(c);
}

void Channel::remove(Client* c)
{
	this->members.erase(c);
	this->operators.erase(c);
	this->invited.erase(c);
}

void Channel::invite(Client* c)
{
	this->invited.insert(c);
}

void Channel::grantOp(Client* c)
{
	this->operators.insert(c);
}

void Channel::revokeOp(Client* c)
{
	this->operators.erase(c);
}

// queues a message to every channel member except the optional excluded client
void Channel::broadcast(const std::string& msg, Client* except)
{
	std::set<Client*>::iterator it;

	it = this->members.begin();
	while (it != this->members.end())
	{
		if (*it != except)
			(*it)->queue(msg);
		it++;
	}
}

// formats the space-separated member list for RPL_NAMREPLY (353), prefixing operators with '@'
std::string Channel::namesList(void) const
{
	std::string list;
	std::set<Client*>::const_iterator it;

	it = this->members.begin();
	while (it != this->members.end())
	{
		if (list.empty() == false)
			list += " ";
		if (this->isOp(*it) == true)
			list += "@";
		list += (*it)->nick;
		it++;
	}
	return (list);
}

// formats active channel modes and their parameters for RPL_CHANNELMODEIS (324)
std::string Channel::modeString(void) const
{
	std::string modes;
	std::string params;
	std::ostringstream oss;

	modes = "+";
	if (this->inviteOnly == true)
		modes += "i";
	if (this->topicRestricted == true)
		modes += "t";
	if (this->key.empty() == false)
	{
		modes += "k";
		params += " " + this->key;
	}
	if (this->limit > 0)
	{
		oss << this->limit;
		modes += "l";
		params += " " + oss.str();
	}
	return (modes + params);
}
