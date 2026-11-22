#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

int main()
{
	int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_fd < 0)
	{
		std::cout << "socket error" << std::endl;
		return 1;
	}

	int yes = 1;
	if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0)
	{
		std::cout << "setsockopt error" << std::endl;
		close(listen_fd);
		return 1;
	}

	// dinleme soketini non-blocking yap: bekleyen baglanti yoksa accept() uyumasin
	if (fcntl(listen_fd, F_SETFL, O_NONBLOCK) < 0)
	{
		std::cout << "fcntl error" << std::endl;
		close(listen_fd);
		return 1;
	}

	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(6667);

	if (bind(listen_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
	{
		std::cout << "bind error" << std::endl;
		close(listen_fd);
		return 1;
	}

	if (listen(listen_fd, 5) < 0)
	{
		std::cout << "listen error" << std::endl;
		close(listen_fd);
		return 1;
	}

	std::cout << "listening on port 6667 (listen_fd=" << listen_fd << ")" << std::endl;

	std::vector<pollfd> fds;
	pollfd listen_pfd;
	listen_pfd.fd = listen_fd;
	listen_pfd.events = POLLIN;
	listen_pfd.revents = 0;
	fds.push_back(listen_pfd);

	char buf[512];

	while (true)
	{
		// -1: listedeki fd'lerden en az biri hazir olana kadar kernel bu noktada uyutur
		if (poll(&fds[0], fds.size(), -1) < 0)
		{
			std::cout << "poll error" << std::endl;
			break;
		}

		size_t i = 0;
		while (i < fds.size())
		{
			if (fds[i].revents == 0)
			{
				++i;
				continue;
			}

			if (fds[i].fd == listen_fd)
			{
				if (fds[i].revents & POLLIN)
				{
					int client_fd = accept(listen_fd, NULL, NULL);
					if (client_fd < 0)
					{
						if (errno != EAGAIN && errno != EWOULDBLOCK)
							std::cout << "accept error" << std::endl;
						++i;
						continue;
					}
					if (fcntl(client_fd, F_SETFL, O_NONBLOCK) < 0)
					{
						std::cout << "client fcntl error" << std::endl;
						close(client_fd);
						++i;
						continue;
					}
					pollfd client_pfd;
					client_pfd.fd = client_fd;
					client_pfd.events = POLLIN;
					// ayni turda fds.size() buyudugu icin yeni elemana ulasilirsa cop revents okunmasin
					client_pfd.revents = 0;
					fds.push_back(client_pfd);
					std::cout << "client connected: fd=" << client_fd << std::endl;
				}
				++i;
			}
			else if (fds[i].revents & (POLLIN | POLLHUP | POLLERR))
			{
				ssize_t n = recv(fds[i].fd, buf, sizeof(buf) - 1, 0);
				if (n == 0)
				{
					std::cout << "client disconnected: fd=" << fds[i].fd << std::endl;
					close(fds[i].fd);
					fds.erase(fds.begin() + i);
					// erase sonrasi sonraki eleman i indeksine kaydigi icin i'yi artirmiyoruz
				}
				else if (n < 0)
				{
					if (errno != EAGAIN && errno != EWOULDBLOCK)
					{
						std::cout << "recv error on fd=" << fds[i].fd << std::endl;
						close(fds[i].fd);
						fds.erase(fds.begin() + i);
					}
					else
						++i;
				}
				else
				{
					buf[n] = '\0';
					std::cout << "[fd " << fds[i].fd << "] " << buf << std::flush;
					if (send(fds[i].fd, buf, n, 0) < 0)
						std::cout << "send error on fd=" << fds[i].fd << std::endl;
					++i;
				}
			}
			else
				++i;
		}
	}

	size_t i = 0;
	while (i < fds.size())
	{
		close(fds[i].fd);
		++i;
	}

	return 0;
}
