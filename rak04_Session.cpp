#include "rak01_Server.hpp"
#include <cctype>
#include <set>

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

// queues a standard numeric IRC server reply: ":ircserv <code> <nick or *> <text>"
void Server::reply(Client& c, const std::string& code, const std::string& text)
{
	std::string target;

	if (c.nick.empty())
		target = "*";
	else
		target = c.nick;
	c.queue(":" SERVER_NAME " " + code + " " + target + " " + text);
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
		this->reply(c, "464", ":Password incorrect");
		c.queue("ERROR :Closing link (password required)");
		this->quit(c, "Bad password");
		return;
	}
	c.registered = true;
	this->reply(c, "001", ":Welcome to the ft_irc network " + c.prefix());
	this->reply(c, "002", ":Your host is " SERVER_NAME ", running version 1.0");
	this->reply(c, "003", ":This server was created for the 42 ft_irc project");
	this->reply(c, "004", SERVER_NAME " 1.0 o itkol");
	this->reply(c, "422", ":MOTD File is missing");
}

// marks the client for removal, leaves all channels, and notifies shared peers once each
// actual close(fd) + delete happens in removeClosedClients() after pending outbuf is flushed
void Server::quit(Client& c, const std::string& reason)
{
	std::set<Client*> peers;
	std::map<std::string, Channel*>::iterator chIt;
	std::set<Client*>::iterator peerIt;
	Channel* ch;

	if (c.closing == true)
		return;
	c.closing = true;

	chIt = this->_channels.begin();
	while (chIt != this->_channels.end())
	{
		ch = chIt->second;
		// advance iterator before deleteIfEmpty, because erasing invalidates the current node
		chIt++;
		if (ch->has(&c))
			peers.insert(ch->members.begin(), ch->members.end());
		ch->remove(&c);
		this->deleteIfEmpty(ch);
	}
	peers.erase(&c);

	peerIt = peers.begin();
	while (peerIt != peers.end())
	{
		(*peerIt)->queue(":" + c.prefix() + " QUIT :" + reason);
		peerIt++;
	}
}
