#include <arpa/inet.h>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <utility>
#include <vector>

#define MAX_LINE 512

static volatile sig_atomic_t g_stop = 0;

static void handleSignal(int sig)
{
	(void)sig;
	g_stop = 1;
}

class Client
{
public:
	int fd;
	std::string host;
	std::string nick;
	std::string user;
	std::string realname;
	std::string inbuf;
	std::string outbuf;
	bool pass_ok;
	bool registered;
	bool closing;

	Client(int client_fd, const std::string &client_host)
		: fd(client_fd), host(client_host), pass_ok(false), registered(false), closing(false)
	{
	}
	~Client() {}

	std::string prefix() const
	{
		return nick + "!" + user + "@" + host;
	}
};

// ---------------------------------------------------------------- string & parser

static std::string toUpper(std::string s)
{
	size_t i = 0;
	while (i < s.size())
	{
		s[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
		++i;
	}
	return s;
}

static std::string toLower(std::string s)
{
	size_t i = 0;
	while (i < s.size())
	{
		s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
		++i;
	}
	return s;
}

static bool isValidNick(const std::string &s)
{
	const std::string special = "[]\\`_^{|}";
	if (s.empty() || s.size() > 30)
		return false;
	if (!std::isalpha(static_cast<unsigned char>(s[0])) && special.find(s[0]) == std::string::npos)
		return false;
	size_t i = 1;
	while (i < s.size())
	{
		if (!std::isalnum(static_cast<unsigned char>(s[i]))
			&& special.find(s[i]) == std::string::npos
			&& s[i] != '-')
			return false;
		++i;
	}
	return true;
}

// "[:prefix] COMMAND param1 param2 :trailing param" formatini ayristirir
static void parseLine(const std::string &line, std::string &cmd, std::vector<std::string> &params)
{
	size_t i = 0;
	if (!line.empty() && line[0] == ':')
	{
		i = line.find(' ');
		if (i == std::string::npos)
			return;
	}

	while (i < line.size())
	{
		while (i < line.size() && line[i] == ' ')
			++i;
		if (i >= line.size())
			break;

		// komuttan sonra ':' ile baslayan parca satirin sonuna kadar tek trailing parametredir
		if (!cmd.empty() && line[i] == ':')
		{
			params.push_back(line.substr(i + 1));
			break;
		}

		size_t end = line.find(' ', i);
		std::string token;
		if (end == std::string::npos)
			token = line.substr(i);
		else
			token = line.substr(i, end - i);

		if (cmd.empty())
			cmd = toUpper(token);
		else
			params.push_back(token);

		if (end == std::string::npos)
			break;
		i = end;
	}
}

// ---------------------------------------------------------------- irc replies & registration

static void queueLine(Client &c, const std::string &line)
{
	c.outbuf += line + "\r\n";
}

static void sendNumeric(Client &c, const std::string &code, const std::string &text)
{
	std::string target = "*";
	if (!c.nick.empty())
		target = c.nick;
	queueLine(c, ":ircserv " + code + " " + target + " " + text);
}

static bool isNickTaken(const std::string &nick, int self_fd, const std::map<int, Client> &clients)
{
	std::string lower = toLower(nick);
	std::map<int, Client>::const_iterator it = clients.begin();
	while (it != clients.end())
	{
		if (it->first != self_fd && toLower(it->second.nick) == lower)
			return true;
		++it;
	}
	return false;
}

static void tryRegister(Client &c)
{
	if (c.registered)
		return;
	if (!c.pass_ok || c.nick.empty() || c.user.empty())
		return;

	c.registered = true;
	sendNumeric(c, "001", ":Welcome to the ft_irc network " + c.prefix());
	std::cout << "client registered: fd=" << c.fd << " as " << c.prefix() << std::endl;
}

static void cmdCap(Client &c, const std::vector<std::string> &params)
{
	if (!params.empty() && toUpper(params[0]) == "LS")
		queueLine(c, ":ircserv CAP * LS :");
}

static void cmdQuit(Client &c)
{
	queueLine(c, "ERROR :Closing Link");
	c.closing = true;
}

static void cmdPass(Client &c, const std::vector<std::string> &params, const std::string &password)
{
	if (c.registered)
	{
		sendNumeric(c, "462", ":You may not reregister");
		return;
	}
	if (params.empty())
	{
		sendNumeric(c, "461", "PASS :Not enough parameters");
		return;
	}
	if (params[0] != password)
	{
		sendNumeric(c, "464", ":Password incorrect");
		c.closing = true;
		return;
	}
	c.pass_ok = true;
	tryRegister(c);
}

static void cmdNick(Client &c, const std::vector<std::string> &params, const std::map<int, Client> &clients)
{
	if (params.empty() || params[0].empty())
	{
		sendNumeric(c, "431", ":No nickname given");
		return;
	}
	if (!isValidNick(params[0]))
	{
		sendNumeric(c, "432", params[0] + " :Erroneus nickname");
		return;
	}
	if (isNickTaken(params[0], c.fd, clients))
	{
		sendNumeric(c, "433", params[0] + " :Nickname is already in use");
		return;
	}
	std::string old_prefix = c.prefix();
	c.nick = params[0];
	if (c.registered)
		queueLine(c, ":" + old_prefix + " NICK :" + c.nick);
	else
		tryRegister(c);
}

static void cmdUser(Client &c, const std::vector<std::string> &params)
{
	if (c.registered)
	{
		sendNumeric(c, "462", ":You may not reregister");
		return;
	}
	if (params.size() < 4 || params[0].empty())
	{
		sendNumeric(c, "461", "USER :Not enough parameters");
		return;
	}
	c.user = params[0];
	c.realname = params[3];
	tryRegister(c);
}

static void cmdPing(Client &c, const std::vector<std::string> &params)
{
	if (params.empty())
		sendNumeric(c, "409", ":No origin specified");
	else
		queueLine(c, ":ircserv PONG ircserv :" + params[0]);
}

static void executeCommand(Client &c, const std::string &line,
	const std::string &password, std::map<int, Client> &clients)
{
	std::string cmd;
	std::vector<std::string> params;
	parseLine(line, cmd, params);
	if (cmd.empty())
		return;

	if (cmd == "CAP")
		cmdCap(c, params);
	else if (cmd == "QUIT")
		cmdQuit(c);
	else if (cmd == "PASS")
		cmdPass(c, params, password);
	else if (cmd == "NICK")
		cmdNick(c, params, clients);
	else if (cmd == "USER")
		cmdUser(c, params);
	else if (!c.registered)
		sendNumeric(c, "451", ":You have not registered");
	else if (cmd == "PING")
		cmdPing(c, params);
	else if (cmd == "PONG")
		return;
	else
	{
		// partner entegrasyon noktasi: JOIN, PART, PRIVMSG, NOTICE, KICK, INVITE, TOPIC, MODE buraya baglanir
		sendNumeric(c, "421", cmd + " :Unknown command");
	}
}

// ---------------------------------------------------------------- socket & poll core

static int createListenSocket(int port)
{
	int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_fd < 0)
		return -1;

	int yes = 1;
	if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0
		|| fcntl(listen_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(listen_fd);
		return -1;
	}

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(port);

	if (bind(listen_fd, (sockaddr *)&addr, sizeof(addr)) < 0
		|| listen(listen_fd, SOMAXCONN) < 0) ///somaxxconnn --> max kuyruk
	{
		close(listen_fd);
		return -1;
	}
	return listen_fd;
}

static void buildPollList(int listen_fd, const std::map<int, Client> &clients, std::vector<pollfd> &fds)
{
	fds.clear();

	pollfd lp;
	lp.fd = listen_fd;
	lp.events = POLLIN;
	lp.revents = 0;
	fds.push_back(lp);

	std::map<int, Client>::const_iterator it = clients.begin();
	while (it != clients.end())
	{
		pollfd cp;
		cp.fd = it->first;
		cp.events = POLLIN;
		if (!it->second.outbuf.empty())
			cp.events |= POLLOUT;
		cp.revents = 0;
		fds.push_back(cp);
		++it;
	}
}

static void acceptNewClient(int listen_fd, std::map<int, Client> &clients)
{
	sockaddr_in addr;
	socklen_t len = sizeof(addr);
	int client_fd = accept(listen_fd, (sockaddr *)&addr, &len);
	if (client_fd < 0)
		return;

	if (fcntl(client_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		close(client_fd);
		return;
	}

	std::string host = inet_ntoa(addr.sin_addr);
	clients.insert(std::make_pair(client_fd, Client(client_fd, host)));
	std::cout << "client connected: fd=" << client_fd << " from " << host << std::endl;
}

static void readFromClient(Client &c, const std::string &password, std::map<int, Client> &clients)
{
	char buf[512];
	ssize_t n = recv(c.fd, buf, sizeof(buf), 0);
	if (n <= 0)
	{
		c.outbuf.clear();
		c.closing = true;
		return;
	}
	if (c.closing)
		return;

	c.inbuf.append(buf, n);
	size_t pos;
	while ((pos = c.inbuf.find('\n')) != std::string::npos)
	{
		std::string line = c.inbuf.substr(0, pos);
		c.inbuf.erase(0, pos + 1);
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		if (!line.empty())
			executeCommand(c, line, password, clients);
		if (c.closing)
			return;
	}
	if (c.inbuf.size() > MAX_LINE)
		c.inbuf.clear();
}

static void writeToClient(Client &c)
{
	ssize_t n = send(c.fd, c.outbuf.data(), c.outbuf.size(), 0);
	if (n <= 0)
	{
		c.outbuf.clear();
		c.closing = true;
		return;
	}
	c.outbuf.erase(0, n);
}

static void removeClosedClients(std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator it = clients.begin();
	while (it != clients.end())
	{
		// outbuf tamamen gonderildikten sonra soketi kapat (orn. 464 veya ERROR mesaji ulassin)
		if (it->second.closing && it->second.outbuf.empty())
		{
			std::cout << "client disconnected: fd=" << it->first << std::endl;
			close(it->first);
			std::map<int, Client>::iterator to_erase = it;
			++it;
			clients.erase(to_erase);
		}
		else
			++it;
	}
}

static bool parseArgs(int argc, char **argv, int &port, std::string &password)
{
	if (argc != 3)
	{
		std::cout << "usage: ./irc_core <port> <password>" << std::endl; //port şifre 
		return false;
	}
	std::string port_str = argv[1];
	if (port_str.empty() || port_str.size() > 5
		|| port_str.find_first_not_of("0123456789") != std::string::npos)
	{
		std::cout << "invalid port" << std::endl;
		return false;
	}
	port = std::atoi(argv[1]);
	password = argv[2];
	if (port < 1 || port > 65535 || password.empty())
	{
		std::cout << "invalid port or empty password" << std::endl;
		return false;
	}
	return true;
}

static void setupSignals()
{
	std::signal(SIGINT, handleSignal); ///to stop  ----> gracefull değil 
	std::signal(SIGTERM, handleSignal); //to stop ---> standart durdurur
	std::signal(SIGQUIT, handleSignal); ///
	std::signal(SIGPIPE, SIG_IGN); //istemci aniden kopar, ardından kernel sahipsiz bir soklete yazılmasına ya da okunmasına izin veermez, be işleme sigpipe atar, //sigpipe gelirse sigignore //
}

static void handleClientEvent(const pollfd &pfd, const std::string &password,
	std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator cit = clients.find(pfd.fd);
	if (cit == clients.end())
		return;

	Client &c = cit->second;
	if (pfd.revents & (POLLIN | POLLHUP | POLLERR | POLLNVAL))
		readFromClient(c, password, clients);
	if ((pfd.revents & POLLOUT) && !c.outbuf.empty())
		writeToClient(c);
}

static void processEvents(int listen_fd, const std::vector<pollfd> &fds,
	const std::string &password, std::map<int, Client> &clients)
{
	size_t i = 0;
	while (i < fds.size())
	{
		if (fds[i].revents != 0)
		{
			if (fds[i].fd == listen_fd)
			{
				if (fds[i].revents & POLLIN)
					acceptNewClient(listen_fd, clients);
			}
			else
				handleClientEvent(fds[i], password, clients);
		}
		++i;
	}
}

static void closeAllClients(std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator it = clients.begin();
	while (it != clients.end())
	{
		close(it->first);
		++it;
	}
	clients.clear();
}

int main(int argc, char **argv)
{
	int port = 0;
	std::string password;
	if (!parseArgs(argc, argv, port, password))
		return 1;

	setupSignals();

	int listen_fd = createListenSocket(port);
	if (listen_fd < 0)
	{
		std::cout << "cannot listen on port " << port << std::endl;
		return 1;
	}
	std::cout << "irc_core listening on port " << port << std::endl;

	std::map<int, Client> clients;
	std::vector<pollfd> fds;

	while (!g_stop)
	{
		buildPollList(listen_fd, clients, fds);
		if (poll(&fds[0], fds.size(), -1) < 0)
			continue;
		processEvents(listen_fd, fds, password, clients);
		removeClosedClients(clients);
	}

	closeAllClients(clients);
	close(listen_fd);
	return 0;
}
