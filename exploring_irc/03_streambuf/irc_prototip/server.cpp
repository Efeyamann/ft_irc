#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <utility>
#include <vector>

class Client
{
public:
	int fd;
	std::string nick;
	std::string inbuf;
	std::string outbuf;

	Client(int client_fd) : fd(client_fd)
	{
		std::ostringstream oss;
		oss << "fd" << client_fd;
		nick = oss.str();
	}
	~Client() {}
};

int createListenSocket(int port)
{
	int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_fd < 0)
	{
		std::cout << "socket error" << std::endl;
		return -1;
	}

	int yes = 1;
	if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0)
	{
		std::cout << "setsockopt error" << std::endl;
		close(listen_fd);
		return -1;
	}

	if (fcntl(listen_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		std::cout << "fcntl error" << std::endl;
		close(listen_fd);
		return -1;
	}

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(port);

	if (bind(listen_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
	{
		std::cout << "bind error" << std::endl;
		close(listen_fd);
		return -1;
	}

	if (listen(listen_fd, 5) < 0)
	{
		std::cout << "listen error" << std::endl;
		close(listen_fd);
		return -1;
	}

	return listen_fd;
}

// her turda poll() listesini kurar: POLLOUT yalnizca outbuf doluysa istenir
void buildPollList(int listen_fd, const std::map<int, Client> &clients, std::vector<pollfd> &fds)
{
	fds.clear();

	pollfd listen_pfd;
	listen_pfd.fd = listen_fd;
	listen_pfd.events = POLLIN;
	listen_pfd.revents = 0;
	fds.push_back(listen_pfd);

	std::map<int, Client>::const_iterator it = clients.begin();
	while (it != clients.end())
	{
		pollfd client_pfd;
		client_pfd.fd = it->first;
		client_pfd.events = POLLIN;
		if (!it->second.outbuf.empty())
			client_pfd.events |= POLLOUT;
		client_pfd.revents = 0;
		fds.push_back(client_pfd);
		++it;
	}
}

void acceptNewClient(int listen_fd, std::map<int, Client> &clients)
{
	int client_fd = accept(listen_fd, NULL, NULL);
	if (client_fd < 0)
		return;

	if (fcntl(client_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		std::cout << "client fcntl error" << std::endl;
		close(client_fd);
		return;
	}

	clients.insert(std::make_pair(client_fd, Client(client_fd)));
	std::cout << "client connected: fd=" << client_fd << std::endl;
}

// gelen tam satiri diger bagli istemcilerin outbuf kuyruguna ekler
void broadcastMessage(int sender_fd, const std::string &msg, std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator it = clients.begin();
	while (it != clients.end())
	{
		if (it->first != sender_fd)
			it->second.outbuf += msg;
		++it;
	}
}

// basit irc prototip komutlari: NICK, PING ve genel sohbet yayini
void handleLine(Client &c, const std::string &line, std::map<int, Client> &clients)
{
	if (line.empty())
		return;

	if (line.compare(0, 5, "NICK ") == 0 && line.size() > 5)
	{
		std::string old_nick = c.nick;
		c.nick = line.substr(5);
		c.outbuf += "* nick changed to " + c.nick + "\n";
		broadcastMessage(c.fd, "* " + old_nick + " is now " + c.nick + "\n", clients);
		return;
	}

	if (line == "PING" || line.compare(0, 5, "PING ") == 0)
	{
		if (line.size() > 5)
			c.outbuf += "PONG " + line.substr(5) + "\n";
		else
			c.outbuf += "PONG\n";
		return;
	}

	std::string formatted = "[" + c.nick + "] " + line + "\n";
	std::cout << formatted << std::flush;
	broadcastMessage(c.fd, formatted, clients);
}

bool readFromClient(Client &c, std::map<int, Client> &clients)
{
	char buf[512];
	ssize_t n = recv(c.fd, buf, sizeof(buf), 0);
	if (n <= 0)
		return false;

	c.inbuf.append(buf, n);
	size_t pos;
	while ((pos = c.inbuf.find('\n')) != std::string::npos)
	{
		std::string line = c.inbuf.substr(0, pos);
		c.inbuf.erase(0, pos + 1);
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);
		handleLine(c, line, clients);
	}
	return true;
}

bool writeToClient(Client &c)
{
	ssize_t n = send(c.fd, c.outbuf.data(), c.outbuf.size(), 0);
	if (n <= 0)
		return false;

	c.outbuf.erase(0, n);
	return true;
}

void handleClientEvent(const pollfd &pfd, std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator cit = clients.find(pfd.fd);
	if (cit == clients.end())
		return;

	Client &c = cit->second;
	bool alive = true;

	if (pfd.revents & (POLLIN | POLLHUP | POLLERR))
		alive = readFromClient(c, clients);

	if (alive && (pfd.revents & POLLOUT) && !c.outbuf.empty())
		alive = writeToClient(c);

	if (!alive)
	{
		std::cout << "client disconnected: fd=" << c.fd << " (" << c.nick << ")" << std::endl;
		close(c.fd);
		clients.erase(cit);
	}
}

void processEvents(int listen_fd, const std::vector<pollfd> &fds, std::map<int, Client> &clients)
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
				handleClientEvent(fds[i], clients);
		}
		++i;
	}
}

void closeAllClients(std::map<int, Client> &clients)
{
	std::map<int, Client>::iterator it = clients.begin();
	while (it != clients.end())
	{
		close(it->first);
		++it;
	}
	clients.clear();
}

int main()
{
	int listen_fd = createListenSocket(6667); ///listen ile dinliyoruz1
	if (listen_fd < 0)
		return 1;

	std::cout << "irc prototip server listening on port 6667 (listen_fd=" << listen_fd << ")" << std::endl;

	std::map<int, Client> clients;
	std::vector<pollfd> fds;

	while (true)
	{
		buildPollList(listen_fd, clients, fds); //listen_fd başvuru yapılır, // clients clients // fds kernelin tahzsis ettiği yeni iletişim klanalı. //kapı ve istemciyi izler
		if (poll(&fds[0], fds.size(), -1) < 0) ///izleme modu, pollun geri döndürdüğü sayı kaç sokette değişiklik olduğuna bakar.
		{
			std::cout << "poll error" << std::endl;
			break;
		}
		processEvents(listen_fd, fds, clients); //1 - 499 ne varsa bir döngüde onların hepsi işlenir ve döngü devam eder.
	}

	closeAllClients(clients);
	close(listen_fd);
	return 0;
}
