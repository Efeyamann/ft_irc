#include "../include/rak01_Server.hpp"
#include <cctype>
#include <set>

// ---------------------------------------------------------------- nick & cap helpers

static bool isSpecialNickChar(char character)
{
	std::string specialChars;

	specialChars = "[]\\`_^{|}";
	if (specialChars.find(character) != std::string::npos)
		return (true);
	return (false);
}

// RFC 1459 nick rules: starts with a letter or special char, rest can also include digits or '-'
static bool isValidNick(const std::string& nickname)
{
	size_t index;
	unsigned char firstChar;
	unsigned char currentChar;

	if (nickname.empty() || nickname.size() > 30)
		return (false);

	firstChar = static_cast<unsigned char>(nickname[0]);
	if (std::isalpha(firstChar) == 0 && isSpecialNickChar(nickname[0]) == false)
		return (false);

	index = 1;
	while (index < nickname.size())
	{
		currentChar = static_cast<unsigned char>(nickname[index]);
		if (std::isalnum(currentChar) == 0 && isSpecialNickChar(nickname[index]) == false && nickname[index] != '-')
			return (false);
		index++;
	}
	return (true);
}

static bool isValidUser(const std::string& username)
{
	size_t index;
	unsigned char currentChar;

	if (username.empty())
		return (false);
	index = 0;
	while (index < username.size())
	{
		currentChar = static_cast<unsigned char>(username[index]);
		if (currentChar <= 0x20 || currentChar == 0x7f || username[index] == '!' || username[index] == '@')
			return (false);
		index++;
	}
	return (true);
}

// IRC nicknames are case-insensitive, so lookups compare lowercased strings
Client* Server::findClient(const std::string& nickname)
{
	std::string normalizedNick;
	ClientMapIterator clientIter;

	if (nickname.empty())
		return (NULL);
	normalizedNick = toLower(nickname);
	clientIter = this->_clients.begin();
	while (clientIter != this->_clients.end())
	{
		if (clientIter->second->closing == false && toLower(clientIter->second->nick) == normalizedNick)
			return (clientIter->second);
		clientIter++;
	}
	return (NULL);
}

// called after NICK and USER; completes the IRC registration state machine once PASS, NICK, and USER are set
// all replies are queued into user-space outbuf and flushed asynchronously via poll() + POLLOUT
void Server::tryRegister(Client& client)
{
	if (client.registered == true || client.nick.empty() || client.user.empty())
		return;
	if (client.passOk == false)
	{
		this->replyToUser(client, "464", ":Password incorrect");
		client.queue("ERROR :Closing link (password required)");
		this->disconnectClient(client, "Bad password");
		return;
	}
	client.registered = true;
	this->replyToUser(client, "001", ":Welcome to the ft_irc network " + client.hostmask());
	this->replyToUser(client, "002", ":Your host is " SERVER_NAME ", running version 1.0");
	this->replyToUser(client, "003", ":This server was created for the 42 ft_irc project");
	this->replyToUser(client, "004", SERVER_NAME " 1.0 o itkol");
	this->replyToUser(client, "422", ":MOTD File is missing");
}

// tells the user and everyone sharing a channel with them about a nick change, once each
void Server::broadcastNickChange(Client& client, const std::string& newNick)
{
	std::string nickNotice;
	ClientSet peers;
	ChannelMapIterator channelIter;
	ClientSetIterator peerIter;

	nickNotice = ":" + client.hostmask() + " NICK :" + newNick;
	peers.insert(&client);

	channelIter = this->_channels.begin();
	while (channelIter != this->_channels.end())
	{
		if (channelIter->second->has(&client))
			peers.insert(channelIter->second->members.begin(), channelIter->second->members.end());
		channelIter++;
	}

	peerIter = peers.begin();
	while (peerIter != peers.end())
	{
		(*peerIter)->queue(nickNotice);
		peerIter++;
	}
}

// ---------------------------------------------------------------- registration & connection commands

void Server::cmdPass(Client& client, const CommandParams& params)
{
	if (client.registered == true)
	{
		this->replyToUser(client, "462", ":You may not reregister");
		return;
	}
	if (params.empty() || params[0].empty())
	{
		this->replyToUser(client, "461", "PASS :Not enough parameters");
		return;
	}
	if (params[0] == this->_password)
	{
		client.passOk = true;
		return;
	}
	this->replyToUser(client, "464", ":Password incorrect");
	client.queue("ERROR :Closing link (password incorrect)");
	this->disconnectClient(client, "Bad password");
}

void Server::cmdNick(Client& client, const CommandParams& params)
{
	Client* existingClient;

	if (params.empty() || params[0].empty())
	{
		this->replyToUser(client, "431", ":No nickname given");
		return;
	}
	if (isValidNick(params[0]) == false)
	{
		this->replyToUser(client, "432", params[0] + " :Erroneous nickname");
		return;
	}
	existingClient = this->findClient(params[0]);
	if (existingClient != NULL && existingClient != &client)
	{
		this->replyToUser(client, "433", params[0] + " :Nickname is already in use");
		return;
	}
	if (client.registered == false)
	{
		client.nick = params[0];
		this->tryRegister(client);
		return;
	}
	if (client.nick == params[0])
		return;
	this->broadcastNickChange(client, params[0]);
	client.nick = params[0];
}

void Server::cmdUser(Client& client, const CommandParams& params)
{
	if (client.registered == true)
	{
		this->replyToUser(client, "462", ":You may not reregister");
		return;
	}
	if (params.size() < 4 || isValidUser(params[0]) == false)
	{
		this->replyToUser(client, "461", "USER :Not enough parameters");
		return;
	}
	client.user = params[0];
	client.realname = params[3];
	this->tryRegister(client);
}

void Server::cmdCap(Client& client, const CommandParams& params)
{
	// we do not advertise IRCv3 capabilities; answering CAP LS keeps clients like irssi moving
	if (params.empty() == false && toUpper(params[0]) == "LS")
		client.queue(":" SERVER_NAME " CAP * LS :");
}

void Server::cmdPing(Client& client, const CommandParams& params)
{
	if (params.empty())
	{
		this->replyToUser(client, "409", ":No origin specified");
		return;
	}
	client.queue(":" SERVER_NAME " PONG " SERVER_NAME " :" + params[0]);
}

void Server::cmdPong(Client& client, const CommandParams& params)
{
	(void)client;
	(void)params;
}

void Server::cmdQuit(Client& client, const CommandParams& params)
{
	std::string reason;

	if (params.empty())
		reason = "Client quit";
	else
		reason = params[0];
	client.queue("ERROR :Closing link (" + reason + ")");
	this->disconnectClient(client, "Quit: " + reason);
}
