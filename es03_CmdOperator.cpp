#include "rak01_Server.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>

// ---------------------------------------------------------------- operator utilities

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

static bool parsePositiveLimit(const std::string& rawLimit, size_t& parsedLimit)
{
	size_t index;
	int value;

	if (rawLimit.empty() || rawLimit.size() > 6)
		return (false);

	index = 0;
	while (index < rawLimit.size())
	{
		if (std::isdigit(static_cast<unsigned char>(rawLimit[index])) == 0)
			return (false);
		index++;
	}

	value = std::atoi(rawLimit.c_str());
	if (value <= 0)
		return (false);
	parsedLimit = static_cast<size_t>(value);
	return (true);
}

// ---------------------------------------------------------------- KICK / INVITE / TOPIC

// returns true if the channel became empty and was deleted (caller must stop touching channel)
bool Server::kickSingleTarget(Client& operatorClient, Channel* channel,
	const std::string& targetNick, const std::string& reason)
{
	Client* targetClient;

	targetClient = this->findClient(targetNick);
	if (targetClient == NULL || channel->has(targetClient) == false)
	{
		this->replyToUser(operatorClient, "441", targetNick + " " + channel->name + " :They aren't on that channel");
		return (false);
	}
	channel->broadcast(":" + operatorClient.hostmask() + " KICK " + channel->name + " " + targetClient->nick + " :" + reason);
	channel->remove(targetClient);
	if (channel->isEmpty() == true)
	{
		this->deleteIfEmpty(channel);
		return (true);
	}
	return (false);
}

void Server::cmdKick(Client& client, const CommandParams& params)
{
	Channel* channel;
	std::string reason;
	std::vector<std::string> targetNicks;
	size_t index;

	if (params.size() < 2)
	{
		this->replyToUser(client, "461", "KICK :Not enough parameters");
		return;
	}
	channel = this->findChannel(params[0]);
	if (channel == NULL)
	{
		this->replyToUser(client, "403", params[0] + " :No such channel");
		return;
	}
	if (channel->has(&client) == false)
	{
		this->replyToUser(client, "442", channel->name + " :You're not on that channel");
		return;
	}
	if (channel->isOperator(&client) == false)
	{
		this->replyToUser(client, "482", channel->name + " :You're not channel operator");
		return;
	}

	if (params.size() > 2 && params[2].empty() == false)
		reason = params[2];
	else
		reason = client.nick;

	targetNicks = splitList(params[1], ',');
	index = 0;
	while (index < targetNicks.size())
	{
		if (this->kickSingleTarget(client, channel, targetNicks[index], reason) == true)
			return;
		index++;
	}
}

void Server::cmdInvite(Client& client, const CommandParams& params)
{
	Client* targetClient;
	Channel* channel;

	if (params.size() < 2)
	{
		this->replyToUser(client, "461", "INVITE :Not enough parameters");
		return;
	}
	targetClient = this->findClient(params[0]);
	if (targetClient == NULL)
	{
		this->replyToUser(client, "401", params[0] + " :No such nick/channel");
		return;
	}
	channel = this->findChannel(params[1]);
	if (channel == NULL)
	{
		this->replyToUser(client, "403", params[1] + " :No such channel");
		return;
	}
	if (channel->has(&client) == false)
	{
		this->replyToUser(client, "442", channel->name + " :You're not on that channel");
		return;
	}
	if (channel->inviteOnly == true && channel->isOperator(&client) == false)
	{
		this->replyToUser(client, "482", channel->name + " :You're not channel operator");
		return;
	}
	if (channel->has(targetClient) == true)
	{
		this->replyToUser(client, "443", targetClient->nick + " " + channel->name + " :is already on channel");
		return;
	}
	channel->invite(targetClient);
	this->replyToUser(client, "341", targetClient->nick + " " + channel->name);
	targetClient->queue(":" + client.hostmask() + " INVITE " + targetClient->nick + " :" + channel->name);
}

void Server::cmdTopic(Client& client, const CommandParams& params)
{
	Channel* channel;

	if (params.empty())
	{
		this->replyToUser(client, "461", "TOPIC :Not enough parameters");
		return;
	}
	channel = this->findChannel(params[0]);
	if (channel == NULL)
	{
		this->replyToUser(client, "403", params[0] + " :No such channel");
		return;
	}
	if (channel->has(&client) == false)
	{
		this->replyToUser(client, "442", channel->name + " :You're not on that channel");
		return;
	}
	if (params.size() == 1)
	{
		if (channel->topic.empty())
			this->replyToUser(client, "331", channel->name + " :No topic is set");
		else
			this->replyToUser(client, "332", channel->name + " :" + channel->topic);
		return;
	}
	if (channel->topicRestricted == true && channel->isOperator(&client) == false)
	{
		this->replyToUser(client, "482", channel->name + " :You're not channel operator");
		return;
	}
	channel->topic = params[1];
	channel->broadcast(":" + client.hostmask() + " TOPIC " + channel->name + " :" + channel->topic);
}

// ---------------------------------------------------------------- MODE helpers & command

// user modes are not used; answer self-queries cleanly so IRC clients like irssi stay happy
void Server::handleUserMode(Client& client, const CommandParams& params)
{
	Client* targetClient;

	targetClient = this->findClient(params[0]);
	if (targetClient == NULL)
	{
		this->replyToUser(client, "401", params[0] + " :No such nick/channel");
		return;
	}
	if (targetClient != &client)
	{
		this->replyToUser(client, "502", ":Cannot change mode for other users");
		return;
	}
	if (params.size() == 1)
		this->replyToUser(client, "221", "+");
}

bool Server::applyModeKey(ModeChange& change)
{
	if (change.adding == true)
	{
		if (change.paramIndex >= change.params.size() || change.params[change.paramIndex].empty())
		{
			this->replyToUser(change.client, "461", "MODE :Not enough parameters");
			return (false);
		}
		if (change.params[change.paramIndex].find_first_of(" ,\t\r\n") != std::string::npos)
		{
			change.paramIndex++;
			return (false);
		}
		change.channel->key = change.params[change.paramIndex];
		change.appliedParam = change.channel->key;
		change.paramIndex++;
		return (true);
	}
	// some clients pass the old key alongside -k; consume it if present
	if (change.paramIndex < change.params.size())
		change.paramIndex++;
	change.channel->key.clear();
	return (true);
}

bool Server::applyModeLimit(ModeChange& change)
{
	size_t userLimit;
	std::ostringstream oss;

	if (change.adding == false)
	{
		change.channel->limit = 0;
		return (true);
	}
	if (change.paramIndex >= change.params.size())
	{
		this->replyToUser(change.client, "461", "MODE :Not enough parameters");
		return (false);
	}
	if (parsePositiveLimit(change.params[change.paramIndex], userLimit) == false)
	{
		change.paramIndex++;
		return (false);
	}
	change.channel->limit = userLimit;
	oss << userLimit;
	change.appliedParam = oss.str();
	change.paramIndex++;
	return (true);
}

bool Server::applyModeOperator(ModeChange& change)
{
	Client* targetClient;

	if (change.paramIndex >= change.params.size())
	{
		this->replyToUser(change.client, "461", "MODE :Not enough parameters");
		return (false);
	}
	targetClient = this->findClient(change.params[change.paramIndex]);
	if (targetClient == NULL || change.channel->has(targetClient) == false)
	{
		this->replyToUser(change.client, "441",
			change.params[change.paramIndex] + " " + change.channel->name + " :They aren't on that channel");
		change.paramIndex++;
		return (false);
	}
	change.paramIndex++;
	if (change.adding == true)
		change.channel->grantOperator(targetClient);
	else
		change.channel->revokeOperator(targetClient);
	change.appliedParam = targetClient->nick;
	return (true);
}

bool Server::applyChannelModeChar(ModeChange& change, char modeFlag)
{
	if (modeFlag == 'i')
	{
		change.channel->inviteOnly = change.adding;
		return (true);
	}
	if (modeFlag == 't')
	{
		change.channel->topicRestricted = change.adding;
		return (true);
	}
	if (modeFlag == 'k')
		return (this->applyModeKey(change));
	if (modeFlag == 'l')
		return (this->applyModeLimit(change));
	if (modeFlag == 'o')
		return (this->applyModeOperator(change));

	this->replyToUser(change.client, "472", std::string(1, modeFlag) + " :is unknown mode char to me");
	return (false);
}

static void appendAppliedMode(std::string& appliedFlags, std::string& appliedArgs,
	char& lastSign, bool adding, char modeFlag, const std::string& appliedParam)
{
	char sign;

	if (adding == true)
		sign = '+';
	else
		sign = '-';
	if (sign != lastSign)
		appliedFlags += sign;
	lastSign = sign;
	appliedFlags += modeFlag;
	if (appliedParam.empty() == false)
		appliedArgs += " " + appliedParam;
}

void Server::applyChannelModes(Client& client, Channel* channel, const CommandParams& params)
{
	ModeChange change = { client, channel, params, true, 2, "" };
	char lastSign;
	std::string appliedFlags;
	std::string appliedArgs;
	size_t flagIndex;

	lastSign = 0;
	flagIndex = 0;
	while (flagIndex < params[1].size())
	{
		if (params[1][flagIndex] == '+' || params[1][flagIndex] == '-')
		{
			change.adding = (params[1][flagIndex] == '+');
			flagIndex++;
			continue;
		}
		change.appliedParam.clear();
		if (this->applyChannelModeChar(change, params[1][flagIndex]) == true)
			appendAppliedMode(appliedFlags, appliedArgs, lastSign, change.adding,
				params[1][flagIndex], change.appliedParam);
		flagIndex++;
	}
	if (appliedFlags.empty() == false)
		channel->broadcast(":" + client.hostmask() + " MODE " + channel->name + " " + appliedFlags + appliedArgs);
}

void Server::cmdMode(Client& client, const CommandParams& params)
{
	Channel* channel;

	if (params.empty() || params[0].empty())
	{
		this->replyToUser(client, "461", "MODE :Not enough parameters");
		return;
	}
	if (params[0][0] != '#' && params[0][0] != '&')
	{
		this->handleUserMode(client, params);
		return;
	}
	channel = this->findChannel(params[0]);
	if (channel == NULL)
	{
		this->replyToUser(client, "403", params[0] + " :No such channel");
		return;
	}
	if (params.size() == 1)
	{
		this->replyToUser(client, "324", channel->name + " " + channel->modeString());
		return;
	}
	if (params[1] == "b" || params[1] == "+b")
	{
		this->replyToUser(client, "368", channel->name + " :End of channel ban list");
		return;
	}
	if (channel->isOperator(&client) == false)
	{
		this->replyToUser(client, "482", channel->name + " :You're not channel operator");
		return;
	}
	this->applyChannelModes(client, channel, params);
}
