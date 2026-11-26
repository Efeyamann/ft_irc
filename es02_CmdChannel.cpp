#include "rak01_Server.hpp"
#include <cctype>

// ---------------------------------------------------------------- channel utilities

static std::string toLower(std::string text)
{
	size_t index;

	index = 0;
	while (index < text.size())
	{
		text[index] = std::tolower(static_cast<unsigned char>(text[index]));
		index++;
	}
	return (text);
}

static std::vector<std::string> splitList(const std::string& rawList, char delimiter)
{
	std::vector<std::string> items;
	size_t start;
	size_t delimiterPos;

	start = 0;
	delimiterPos = rawList.find(delimiter, start);
	while (delimiterPos != std::string::npos)
	{
		items.push_back(rawList.substr(start, delimiterPos - start));
		start = delimiterPos + 1;
		delimiterPos = rawList.find(delimiter, start);
	}
	items.push_back(rawList.substr(start));
	return (items);
}

// RFC 1459 channel names start with '#' or '&', length 2..50, and contain no space, comma, or BEL
static bool isValidChannelName(const std::string& channelName)
{
	if (channelName.size() < 2 || channelName.size() > 50)
		return (false);
	if (channelName[0] != '#' && channelName[0] != '&')
		return (false);
	if (channelName.find_first_of(" ,\a") != std::string::npos)
		return (false);
	return (true);
}

// ---------------------------------------------------------------- channel lifecycle helpers

Channel* Server::findChannel(const std::string& channelName)
{
	ChannelMapIterator channelIter;

	channelIter = this->_channels.find(toLower(channelName));
	if (channelIter == this->_channels.end())
		return (NULL);
	return (channelIter->second);
}

Channel* Server::createChannel(Client& creator, const std::string& channelName)
{
	Channel* channel;
	std::string normalizedName;

	normalizedName = toLower(channelName);
	channel = NULL;
	try
	{
		channel = new Channel(channelName);
		this->_channels[normalizedName] = channel;
		channel->grantOperator(&creator);
	}
	catch (const std::exception&)
	{
		delete channel;
		this->_channels.erase(normalizedName);
		throw;
	}
	return (channel);
}

void Server::deleteIfEmpty(Channel* channel)
{
	if (channel->isEmpty() == false)
		return;
	this->_channels.erase(toLower(channel->name));
	delete channel;
}

// ---------------------------------------------------------------- JOIN / PART helpers & commands

bool Server::canJoinChannel(Client& client, Channel* channel, const std::string& key)
{
	if (channel->inviteOnly == true && channel->isInvited(&client) == false)
	{
		this->replyToUser(client, "473", channel->name + " :Cannot join channel (+i)");
		return (false);
	}
	if (channel->key.empty() == false && key != channel->key)
	{
		this->replyToUser(client, "475", channel->name + " :Cannot join channel (+k)");
		return (false);
	}
	if (channel->limit > 0 && channel->members.size() >= channel->limit)
	{
		this->replyToUser(client, "471", channel->name + " :Cannot join channel (+l)");
		return (false);
	}
	return (true);
}

void Server::joinSingleChannel(Client& client, const std::string& channelName, const std::string& key)
{
	Channel* channel;

	if (isValidChannelName(channelName) == false)
	{
		this->replyToUser(client, "403", channelName + " :No such channel");
		return;
	}
	channel = this->findChannel(channelName);
	if (channel == NULL)
		channel = this->createChannel(client, channelName);
	else
	{
		if (channel->has(&client) == true)
			return;
		if (this->canJoinChannel(client, channel, key) == false)
			return;
	}
	channel->addMember(&client);
	channel->broadcast(":" + client.hostmask() + " JOIN " + channel->name);
	if (channel->topic.empty() == false)
		this->replyToUser(client, "332", channel->name + " :" + channel->topic);
	this->replyToUser(client, "353", "= " + channel->name + " :" + channel->namesList());
	this->replyToUser(client, "366", channel->name + " :End of /NAMES list");
}

void Server::cmdJoin(Client& client, const CommandParams& params)
{
	std::vector<std::string> channelNames;
	std::vector<std::string> channelKeys;
	std::string key;
	size_t index;

	if (params.empty())
	{
		this->replyToUser(client, "461", "JOIN :Not enough parameters");
		return;
	}
	channelNames = splitList(params[0], ',');
	if (params.size() > 1)
		channelKeys = splitList(params[1], ',');

	index = 0;
	while (index < channelNames.size())
	{
		if (index < channelKeys.size())
			key = channelKeys[index];
		else
			key = "";
		this->joinSingleChannel(client, channelNames[index], key);
		index++;
	}
}

void Server::partSingleChannel(Client& client, const std::string& channelName, const std::string& reason)
{
	Channel* channel;
	std::string partMessage;

	channel = this->findChannel(channelName);
	if (channel == NULL)
	{
		this->replyToUser(client, "403", channelName + " :No such channel");
		return;
	}
	if (channel->has(&client) == false)
	{
		this->replyToUser(client, "442", channel->name + " :You're not on that channel");
		return;
	}
	partMessage = ":" + client.hostmask() + " PART " + channel->name;
	if (reason.empty() == false)
		partMessage += " :" + reason;
	channel->broadcast(partMessage);
	channel->remove(&client);
	this->deleteIfEmpty(channel);
}

void Server::cmdPart(Client& client, const CommandParams& params)
{
	std::vector<std::string> channelNames;
	std::string reason;
	size_t index;

	if (params.empty())
	{
		this->replyToUser(client, "461", "PART :Not enough parameters");
		return;
	}
	channelNames = splitList(params[0], ',');
	if (params.size() > 1)
		reason = params[1];

	index = 0;
	while (index < channelNames.size())
	{
		this->partSingleChannel(client, channelNames[index], reason);
		index++;
	}
}

// ---------------------------------------------------------------- messaging & WHO commands

void Server::sendToChannel(Client& sender, const std::string& channelName, const std::string& command,
	const std::string& text, bool suppressErrors)
{
	Channel* channel;

	channel = this->findChannel(channelName);
	if (channel == NULL)
	{
		if (suppressErrors == false)
			this->replyToUser(sender, "403", channelName + " :No such channel");
		return;
	}
	if (channel->has(&sender) == false)
	{
		if (suppressErrors == false)
			this->replyToUser(sender, "404", channel->name + " :Cannot send to channel");
		return;
	}
	channel->broadcast(":" + sender.hostmask() + " " + command + " " + channel->name + " :" + text, &sender);
}

void Server::sendToUser(Client& sender, const std::string& targetNick, const std::string& command,
	const std::string& text, bool suppressErrors)
{
	Client* recipient;

	recipient = this->findClient(targetNick);
	if (recipient == NULL)
	{
		if (suppressErrors == false)
			this->replyToUser(sender, "401", targetNick + " :No such nick/channel");
		return;
	}
	recipient->queue(":" + sender.hostmask() + " " + command + " " + recipient->nick + " :" + text);
}

// shared implementation for PRIVMSG and NOTICE; NOTICE suppresses all numeric error replies
void Server::sendMessage(Client& sender, const CommandParams& params, const std::string& command)
{
	bool suppressErrors;
	std::vector<std::string> targets;
	size_t index;

	suppressErrors = (command == "NOTICE");
	if (params.empty())
	{
		if (suppressErrors == false)
			this->replyToUser(sender, "411", ":No recipient given (" + command + ")");
		return;
	}
	if (params.size() < 2 || params[1].empty())
	{
		if (suppressErrors == false)
			this->replyToUser(sender, "412", ":No text to send");
		return;
	}

	targets = splitList(params[0], ',');
	index = 0;
	while (index < targets.size())
	{
		if (targets[index].empty() == false && (targets[index][0] == '#' || targets[index][0] == '&'))
			this->sendToChannel(sender, targets[index], command, params[1], suppressErrors);
		else
			this->sendToUser(sender, targets[index], command, params[1], suppressErrors);
		index++;
	}
}

void Server::cmdPrivmsg(Client& client, const CommandParams& params)
{
	this->sendMessage(client, params, "PRIVMSG");
}

void Server::cmdNotice(Client& client, const CommandParams& params)
{
	this->sendMessage(client, params, "NOTICE");
}

void Server::cmdWho(Client& client, const CommandParams& params)
{
	std::string mask;

	if (params.empty())
		mask = "*";
	else
		mask = params[0];
	this->replyToUser(client, "315", mask + " :End of WHO list");
}
