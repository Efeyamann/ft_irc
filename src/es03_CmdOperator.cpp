#include "../include/rak01_Server.hpp"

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
	while (index < targetNicks.size() && channel->isOperator(&client) == true)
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
	if (targetClient == NULL || targetClient->registered == false)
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

	if (params.empty() || params[0].empty())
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
