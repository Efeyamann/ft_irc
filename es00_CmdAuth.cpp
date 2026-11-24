#include "rak01_Server.hpp"
#include <cctype>
#include <set>

// ---------------------------------------------------------------- nick & cap helpers

static std::string toUpper(std::string s)
{
	size_t i;

	i = 0;
	while (i < s.size())
	{
		s[i] = std::toupper(static_cast<unsigned char>(s[i]));
		i++;
	}
	return (s);
}

static std::string toLower(std::string s)
{
	size_t i;

	i = 0;
	while (i < s.size())
	{
		s[i] = std::tolower(static_cast<unsigned char>(s[i]));
		i++;
	}
	return (s);
}

static bool isSpecialNickChar(char ch)
{
	std::string special;

	special = "[]\\`_^{|}";
	if (special.find(ch) != std::string::npos)
		return (true);
	return (false);
}

// RFC 1459 nick rules: starts with a letter or special char, rest can also include digits or '-'
static bool isValidNick(const std::string& s)
{
	size_t i;
	unsigned char first;
	unsigned char cur;

	if (s.empty() || s.size() > 30)
		return (false);

	first = static_cast<unsigned char>(s[0]);
	if (std::isalpha(first) == 0 && isSpecialNickChar(s[0]) == false)
		return (false);

	i = 1;
	while (i < s.size())
	{
		cur = static_cast<unsigned char>(s[i]);
		if (std::isalnum(cur) == 0 && isSpecialNickChar(s[i]) == false && s[i] != '-')
			return (false);
		i++;
	}
	return (true);
}

// IRC nicknames are case-insensitive, so lookups compare lowercased strings
Client* Server::findClient(const std::string& nick)
{
	std::string key;
	std::map<int, Client*>::iterator it;

	key = toLower(nick);
	it = this->_clients.begin();
	while (it != this->_clients.end())
	{
		if (it->second->closing == false && toLower(it->second->nick) == key)
			return (it->second);
		it++;
	}
	return (NULL);
}

// called after NICK and USER; completes the IRC registration state machine once PASS, NICK, and USER are set
// all replies are queued into user-space outbuf and flushed asynchronously via poll() + POLLOUT
void Server::tryRegister(Client& c)
{
	if (c.registered == true || c.nick.empty() || c.user.empty())
		return;
	if (c.passOk == false)
	{
		this->replyToUser(c, "464", ":Password incorrect");
		c.queue("ERROR :Closing link (password required)");
		this->disconnectClient(c, "Bad password");
		return;
	}
	c.registered = true;
	this->replyToUser(c, "001", ":Welcome to the ft_irc network " + c.prefix());
	this->replyToUser(c, "002", ":Your host is " SERVER_NAME ", running version 1.0");
	this->replyToUser(c, "003", ":This server was created for the 42 ft_irc project");
	this->replyToUser(c, "004", SERVER_NAME " 1.0 o itkol");
	this->replyToUser(c, "422", ":MOTD File is missing");
}

// tells the user and everyone sharing a channel with them about a nick change, once each
void Server::broadcastNickChange(Client& c, const std::string& newNick)
{
	std::string msg;
	std::set<Client*> peers;
	std::map<std::string, Channel*>::iterator chIt;
	std::set<Client*>::iterator peerIt;

	msg = ":" + c.prefix() + " NICK :" + newNick;
	peers.insert(&c);

	chIt = this->_channels.begin();
	while (chIt != this->_channels.end())
	{
		if (chIt->second->has(&c))
			peers.insert(chIt->second->members.begin(), chIt->second->members.end());
		chIt++;
	}

	peerIt = peers.begin();
	while (peerIt != peers.end())
	{
		(*peerIt)->queue(msg);
		peerIt++;
	}
}

// ---------------------------------------------------------------- registration & connection commands

void Server::cmdPass(Client& c, const std::vector<std::string>& p)
{
	if (c.registered == true)
	{
		this->replyToUser(c, "462", ":You may not reregister");
		return;
	}
	if (p.empty())
	{
		this->replyToUser(c, "461", "PASS :Not enough parameters");
		return;
	}
	if (p[0] == this->_password)
	{
		c.passOk = true;
		return;
	}
	this->replyToUser(c, "464", ":Password incorrect");
	c.queue("ERROR :Closing link (password incorrect)");
	this->disconnectClient(c, "Bad password");
}

void Server::cmdNick(Client& c, const std::vector<std::string>& p)
{
	Client* other;

	if (p.empty() || p[0].empty())
	{
		this->replyToUser(c, "431", ":No nickname given");
		return;
	}
	if (isValidNick(p[0]) == false)
	{
		this->replyToUser(c, "432", p[0] + " :Erroneous nickname");
		return;
	}
	other = this->findClient(p[0]);
	if (other != NULL && other != &c)
	{
		this->replyToUser(c, "433", p[0] + " :Nickname is already in use");
		return;
	}
	if (c.registered == false)
	{
		c.nick = p[0];
		this->tryRegister(c);
		return;
	}
	if (c.nick == p[0])
		return;
	this->broadcastNickChange(c, p[0]);
	c.nick = p[0];
}

void Server::cmdUser(Client& c, const std::vector<std::string>& p)
{
	if (c.registered == true)
	{
		this->replyToUser(c, "462", ":You may not reregister");
		return;
	}
	if (p.size() < 4 || p[0].empty())
	{
		this->replyToUser(c, "461", "USER :Not enough parameters");
		return;
	}
	c.user = p[0];
	c.realname = p[3];
	this->tryRegister(c);
}

void Server::cmdCap(Client& c, const std::vector<std::string>& p)
{
	// we do not advertise IRCv3 capabilities; answering CAP LS keeps clients like irssi moving
	if (p.empty() == false && toUpper(p[0]) == "LS")
		c.queue(":" SERVER_NAME " CAP * LS :");
}

void Server::cmdPing(Client& c, const std::vector<std::string>& p)
{
	if (p.empty())
	{
		this->replyToUser(c, "409", ":No origin specified");
		return;
	}
	c.queue(":" SERVER_NAME " PONG " SERVER_NAME " :" + p[0]);
}

void Server::cmdPong(Client& c, const std::vector<std::string>& p)
{
	(void)c;
	(void)p;
}

void Server::cmdQuit(Client& c, const std::vector<std::string>& p)
{
	std::string reason;

	if (p.empty())
		reason = "Client quit";
	else
		reason = p[0];
	c.queue("ERROR :Closing link (" + reason + ")");
	this->disconnectClient(c, "Quit: " + reason);
}
