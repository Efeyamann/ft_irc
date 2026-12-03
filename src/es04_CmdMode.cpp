#include "../include/rak01_Server.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>

// ---------------------------------------------------------------- MODE helpers & command

struct ModeChange
{
	Client&					client;
	Channel*				channel;
	const CommandParams&	params;
	bool					adding;
	size_t					paramIndex;
	std::string				appliedParam;
};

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

// user modes are not used; answer self-queries cleanly so IRC clients like irssi stay happy
void Server::handleUserMode(Client& client, const CommandParams& params)
{
	Client* targetClient;

	targetClient = this->findClient(params[0]);
	if (targetClient == NULL || targetClient->registered == false)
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
			this->replyToUser(change.client, "696",
				change.channel->name + " k * :Invalid key parameter");
			return (false);
		}
		change.channel->key = change.params[change.paramIndex];
		change.appliedParam = change.channel->key;
		change.paramIndex++;
		return (true);
	}
	// some clients pass the old key alongside -k; consume it if it matches the active key
	if (change.paramIndex < change.params.size()
		&& change.channel->key.empty() == false
		&& change.params[change.paramIndex] == change.channel->key)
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
		this->replyToUser(change.client, "696",
			change.channel->name + " l * :Invalid limit parameter");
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
		this->replyToUser(client, "324", channel->name + " " + channel->modeString(channel->has(&client)));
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
