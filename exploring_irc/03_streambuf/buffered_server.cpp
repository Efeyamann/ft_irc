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

class Client
{
public:
	int fd;
	std::string inbuf;
	std::string outbuf;
	bool is_registered;

	Client(int client_fd) : fd(client_fd), is_registered(false) {}
	~Client() {}
};

// dinleme soketini kurar, non-blocking yapar ve verilen porta baglar
int createListenSocket(int port)
{
	int listen_fd = socket(AF_INET, SOCK_STREAM, 0); //soket fonksiyonu kernele soket isteği atar
	if (listen_fd < 0)
	{
		std::cout << "socket error" << std::endl;
		return -1;
	}

	int yes = 1;
	if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) //normalde eğer soketin sahibi düşerse, kernel o soketi bir süre bekletip ardından kayankalrını siliyor, biz bununla hemen silmesini ve programın restart atabilmesini sağlıyoruz, çünkü aynıu portu kullanamayıoz
	{
		std::cout << "setsockopt error" << std::endl;
		close(listen_fd);
		return -1;
	}

	if (fcntl(listen_fd, F_SETFL, O_NONBLOCK) < 0) //fcntl dosya tanımlayıcı fdyi nonbolock yapır -> -1 error, -> bu ip-socket ikilisininn özelliğinnii değiştirimr, blocking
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

	if (bind(listen_fd, (sockaddr *)&addr, sizeof(addr)) < 0) //sokcete bu adrese sabitliyoruz
	{
		std::cout << "bind error" << std::endl;
		close(listen_fd);
		return -1;
	}

	if (listen(listen_fd, 5) < 0) //pasif dinlemeye alır, 5 isteği listeye al diyoruz. //kernel içindeki tcp protokoline iki liste oluştururur. birisi handshaketen geçenler (handskahei kjernel yapar) diğeri de istek gelenler. listen sırası buradaki başarılı handshakleleri de, accept diye bi sıraya alır. accept ile yaptığınız şey, bu kuyruktan bağlantı çekmek olur. accept nonblocke değildir. aynı anda return gelir. 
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

	pollfd listen_pfd; //compoun veri"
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

void acceptNewClient(int listen_fd, std::map<int, Client> &clients) //buraya gelenler kernelda tcpip handskahei tamamlamış ve buraya kadar serverda sadece ilk açılmış olan server socketinden iletişim kurmuş olanalardır. buradan sonra accept ile biz artık yeni sockete geeçeceğiz.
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

	clients.insert(std::make_pair(client_fd, Client(client_fd))); //client socketi 
	std::cout << "client connected: fd=" << client_fd << std::endl;
}

// soketten gelen parcali veriyi inbuf'ta toplar; tam satir (\n) olusunca outbuf'a atar
bool readFromClient(Client &c)
{
	char buf[8];
	ssize_t n = recv(c.fd, buf, sizeof(buf), 0); //recv -> en fazla tampon sizeı kadar okur, varsayılan //nonblock EGAIN
	// 0 = peer kapatti, < 0 = okuma hatasi (42 subject geregi errno'ya bakilmaz)
	if (n <= 0)
		return false;

	c.inbuf.append(buf, n); //bu client nesnesi, ismi ne kadar çağrıştırsa da cliente ait değildir, yine bu programın sorumluluğu altındaa ve host serverdadır fiziksel olarak client tarafında değildir 
	size_t pos;
	while ((pos = c.inbuf.find('\n')) != std::string::npos) //irc her komutu bufferı \n kadar biriktiriyorum
	{
		std::string line = c.inbuf.substr(0, pos + 1);
		c.inbuf.erase(0, pos + 1);
		std::cout << "[fd " << c.fd << "] " << line << std::flush;
		c.outbuf += line;
	}
	return true;
}

// outbuf'taki veriyi kernel'a yazar; kismi yazimda yalnizca giden n bayti siler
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
	std::map<int, Client>::iterator cit = clients.find(pfd.fd); //logaritmik zamanda çözüm // 
	if (cit == clients.end())
		return;

	Client &c = cit->second; //tamnpon bitene kadar kontrol
	bool alive = true;

	if (pfd.revents & (POLLIN | POLLHUP | POLLERR)) // POLLIN -> ben doldum taşıyorum, // POLLHUP --> client kapandı // POLLERR ---> hata ///POLLLIN read //herhangi bir kombinasyonda unique sayı
		alive = readFromClient(c);

	if (alive && (pfd.revents & POLLOUT) && !c.outbuf.empty())
		alive = writeToClient(c);

	if (!alive)
	{
		std::cout << "client disconnected: fd=" << c.fd << std::endl;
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
				if (fds[i].revents & POLLIN) //bu sokette bir şeyler olmuş ve POLLIN dönüyor. //polline bakıyoruz.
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
	int listen_fd = createListenSocket(6667);   ///server soketi
	if (listen_fd < 0)
		return 1;

	std::cout << "listening on port 6667 (listen_fd=" << listen_fd << ")" << std::endl;

	std::map<int, Client> clients; //birbirleriyle ilişkisi olmayan keyvalue ların serisi
	std::vector<pollfd> fds; //realloc

	while (true)
	{
		buildPollList(listen_fd, clients, fds);
		if (poll(&fds[0], fds.size(), -1) < 0) //dinlemeye alıyoruz ve client ve hostları izliyoruz. //gelen ve handska yapılmamış sıra ve kabul edilmişler.
		{
			std::cout << "poll error" << std::endl;
			break;
		} //burada client socketleri kernel tarafından accept  ile aldığım.
		processEvents(listen_fd, fds, clients);
	}

	closeAllClients(clients);
	close(listen_fd);
	return 0;
}
