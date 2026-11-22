#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

int main()
{
	// kernel tarafinda ipv4 (AF_INET) + tcp byte akisi (SOCK_STREAM) + varsayilan protokol (0 -> tcp) ile bos bir soket acar.
	// donen sayi pointer degil, bu process'in fd tablosundaki index (genelde 3). henuz ip'si ve portu yok.
	// soket donanima bagli degil, kernel ram'inde duran bir soyutlama (lo ile ethernet karti olmadan da calisir).
	int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (listen_fd < 0)
	{
		std::cout << "socket error" << std::endl;
		return 1;
	}
	std::cout << "listen_fd: " << listen_fd << std::endl;

	int yes = 1;
	if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0)
	{
		std::cout << "setsockopt error" << std::endl;
		close(listen_fd);
		return 1;
	}

	// sadece adres (ip + port) tutan gecici struct, stack'te duruyor. alanlari doldururken syscall yok.
	sockaddr_in addr;
	std::memset(&addr, 0, sizeof(addr));

	// bind() genel sockaddr* aldigi icin kernel'a byte'lari ipv4 struct duzeninde oku demek icin tekrar yazilir.
	addr.sin_family = AF_INET;
	// cpu little-endian, ag big-endian. htonl (32-bit ip) ve htons (16-bit port) byte sirasini cevirir.
	addr.sin_addr.s_addr = htonl(INADDR_ANY);
	addr.sin_port = htons(6667);

	// syscall: addr icindeki yerel ip:port'u (0.0.0.0:6667) listen_fd soketine baglar.
	// bind dondukten sonra addr silinse de kernel'daki soket bu portu tutmaya devam eder.
	if (bind(listen_fd, (sockaddr *)&addr, sizeof(addr)) < 0)
	{
		std::cout << "bind error" << std::endl;
		close(listen_fd);
		return 1;
	}

	// bloklamaz, hemen 0 (hata varsa -1) doner. kernel'a "bu soketi pasif dinleyici yap, 5 kisilik kuyruk ac" emri verir.
	// bu andan sonra tcp 3-way handshake'i kernel arka planda kendi tamamlar ve bitenleri kuyruga dizer.
	if (listen(listen_fd, 5) < 0)
	{
		std::cout << "listen error" << std::endl;
		close(listen_fd);
		return 1;
	}

	// asil bekleyen (bloklanan) yer: kuyrukta handshake'i bitmis baglanti varsa alir, yoksa uyur.
	// handshake'i accept yapmaz; zaten bitmis baglantiyi kuyruktan ceker ve sadece o istemciyle konusacak yeni bir fd (4) uretir.
	// listen_fd (3) yeni baglantilari almaya devam eder, client_fd (4) sadece bu istemciyle veri tasir.
	int client_fd = accept(listen_fd, NULL, NULL);
	if (client_fd < 0)
	{
		std::cout << "accept error" << std::endl;
		close(listen_fd);
		return 1;
	}

	std::cout << "client_fd: " << client_fd << std::endl;
	// hata kontrolu degil; program hemen kapanip fd'leri silmesin diye stdin'den (fd 0) enter bekliyor.
	
	char buf[8];

	while(true)
	{
		ssize_t n = recv(client_fd, buf, sizeof(buf) - 1,  0);
		if (n == 0)
		{
			std::cout << "peer closed" << std::endl;
			break ;
		}
		if (n < 0)
		{
			std::cout << "recv erro" << std::endl;
			break ;
		}
		buf[n] = '\0';
		std::cout << n << buf << std::endl;

		send(client_fd, buf, n, 0);
	}

	close(client_fd);
	close(listen_fd);
	return 0;
}
