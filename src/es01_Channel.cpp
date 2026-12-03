#include "../include/es01_Channel.hpp"
#include <sstream>

Channel::Channel(const std::string& channelName)
	: name(channelName), limit(0), inviteOnly(false), topicRestricted(false)
{
}

Channel::~Channel(void)
{
}

bool Channel::has(Client* client) const
{
	return (this->members.count(client) != 0);
}

bool Channel::isOperator(Client* client) const
{
	return (this->operators.count(client) != 0);
}

bool Channel::isInvited(Client* client) const
{
	return (this->invited.count(client) != 0);
}

bool Channel::isEmpty(void) const
{
	return (this->members.empty());
}

void Channel::addMember(Client* client)
{
	this->members.insert(client);
	// an invitation grants a single entry; consume it once the client joins
	this->invited.erase(client);
}

void Channel::remove(Client* client)
{
	this->members.erase(client);
	this->operators.erase(client);
	this->invited.erase(client);
}

void Channel::invite(Client* client)
{
	this->invited.insert(client);
}

void Channel::grantOperator(Client* client)
{
	this->operators.insert(client);
}

void Channel::revokeOperator(Client* client)
{
	this->operators.erase(client);
}

// queues a message to every channel member except the optional excluded client
void Channel::broadcast(const std::string& message, Client* excludedClient)
{
	std::set<Client*>::iterator memberIter;

	memberIter = this->members.begin();
	while (memberIter != this->members.end())
	{
		if (*memberIter != excludedClient)
			(*memberIter)->queue(message);
		memberIter++;
	}
}

// formats the space-separated member list for RPL_NAMREPLY (353), prefixing operators with '@'
std::string Channel::namesList(void) const
{
	std::string list;
	std::set<Client*>::const_iterator memberIter;

	memberIter = this->members.begin();
	while (memberIter != this->members.end())
	{
		if (list.empty() == false)
			list += " ";
		if (this->isOperator(*memberIter) == true)
			list += "@";
		list += (*memberIter)->nick;
		memberIter++;
	}
	return (list);
}

// formats active channel modes and their parameters for RPL_CHANNELMODEIS (324)
std::string Channel::modeString(bool showKey) const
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
		if (showKey == true)
			params += " " + this->key;
		else
			params += " *";
	}
	if (this->limit > 0)
	{
		oss << this->limit;
		modes += "l";
		params += " " + oss.str();
	}
	return (modes + params);
}
