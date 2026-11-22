#include <arpa/inet.h>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

// aktif soket acar ve connect() ile sunucuya tcp 3-way handshake baslatir
int connectToServer(const char *ip, int port)
{
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0)
	{
		std::cout << "socket error" << std::endl;
		return -1;
	}

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(port);
	addr.sin_addr.s_addr = inet_addr(ip);

	if (connect(server_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
	{
		std::cout << "connect error" << std::endl;
		close(server_fd);
		return -1;
	}

	// baglanti kurulduktan sonra okuma/yazma bloklamasin diye non-blocking yap
	if (fcntl(server_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		std::cout << "fcntl error" << std::endl;
		close(server_fd);
		return -1;
	}

	return server_fd;
}

// klavyeden (fd 0) gelen baytlari sunucuya gidecek outbuf kuyruguna ekler
bool readFromStdin(std::string &outbuf)
{
	char buf[512];
	ssize_t n = read(STDIN_FILENO, buf, sizeof(buf));
	if (n <= 0)
		return false;

	outbuf.append(buf, n);
	return true;
}

// sunucudan gelen baytlari okuyup dogrudan ekrana yazar
bool readFromServer(int server_fd)
{
	char buf[512];
	ssize_t n = recv(server_fd, buf, sizeof(buf) - 1, 0);
	if (n <= 0)
		return false;

	buf[n] = '\0';
	std::cout << buf << std::flush;
	return true;
}

bool writeToServer(int server_fd, std::string &outbuf)
{
	ssize_t n = send(server_fd, outbuf.data(), outbuf.size(), 0);
	if (n <= 0)
		return false;

	outbuf.erase(0, n);
	return true;
}

int main()
{
	int server_fd = connectToServer("127.0.0.1", 6667);
	if (server_fd < 0)
		return 1;

	std::cout << "connected to 127.0.0.1:6667 (server_fd=" << server_fd << ")" << std::endl;
	std::cout << "commands: NICK <name>, PING, or type any message" << std::endl;

	std::string outbuf;
	bool running = true;

	while (running)
	{
		// poll ayni anda iki fd izler: 0 (klavye) ve server_fd (sunucu)
		pollfd fds[2];

		fds[0].fd = STDIN_FILENO;
		fds[0].events = POLLIN;
		fds[0].revents = 0;

		fds[1].fd = server_fd;
		fds[1].events = POLLIN;
		if (!outbuf.empty())
			fds[1].events |= POLLOUT;
		fds[1].revents = 0;

		if (poll(fds, 2, -1) < 0)
		{
			std::cout << "poll error" << std::endl;
			break;
		}

		if (fds[0].revents & (POLLIN | POLLHUP | POLLERR))
		{
			if (!readFromStdin(outbuf))
				running = false;
		}

		if (running && (fds[1].revents & (POLLIN | POLLHUP | POLLERR)))
		{
			if (!readFromServer(server_fd))
			{
				std::cout << "server closed connection" << std::endl;
				running = false;
			}
		}

		if (running && (fds[1].revents & POLLOUT) && !outbuf.empty())
		{
			if (!writeToServer(server_fd, outbuf))
				running = false;
		}
	}

	close(server_fd);
	return 0;
}
