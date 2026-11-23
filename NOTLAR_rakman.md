# ft_irc — Rakman Bölüm Notları (`rak00_` – `rak04_`)

Bu belge, `ft_irc` projesinin **çekirdek sunucu, TCP/soket katmanı, tek `poll()` olay döngüsü, istemci buffer yönetimi, IRC satır ayrıştırma/yönlendirme ve oturum yaşam döngüsü** bölümünü (`rak00_*` – `rak04_*`) uçtan uca anlatır.

---

## 1. Dosya Haritası (Çalışma Akışı Sırasıyla)

| Sıra | Dosya | Sorumluluk |
| :---: | :--- | :--- |
| `00` | `rak00_main.cpp` | Program giriş noktası, CLI argüman doğrulaması, sinyal kurulumu, `Server` RAII ömrü |
| `01` | `rak01_Server.hpp` / `rak01_Server.cpp` | Dinleme soketi (`socket`/`bind`/`listen`), tek `poll()` döngüsü, `accept`/`recv`/`send`, güvenli kapanış temizliği |
| `02` | `rak02_Client.hpp` / `rak02_Client.cpp` | Bağlı her TCP istemcisinin user-space durumu (`fd`, `inbuf`, `outbuf`, `prefix()`, `queue()`) |
| `03` | `rak03_Execute.cpp` | Tamamlanmış IRC satırının parse edilmesi (`parseLine`), kayıt kapısı (`421`/`451`) ve komut yönlendirme |
| `04` | `rak04_Session.cpp` | Oturum yaşam döngüsü yardımcıları: `reply`, `findClient`, `tryRegister` (`001`–`004`), `quit` |

---

## 2. Uçtan Uca Çalışma Akışı (End-to-End Flow)

```mermaid
flowchart TD
    A["rak00_main.cpp: main()"] --> B["validateArgs() -> isValidPort(), isValidPassword()"]
    B --> C["setupSignals() (SIGINT/SIGQUIT/SIGTERM/SIGPIPE)"]
    C --> D["rak01_Server.cpp: Server::Server(port, password)"]
    D --> E["socket() -> setsockopt(SO_REUSEADDR) -> fcntl(O_NONBLOCK) -> bind() -> listen()"]
    E --> F["Server::run() — while (g_stop == 0)"]
    F --> G["buildPollList(fds): _listenFd (POLLIN) + her Client (POLLIN, outbuf doluysa POLLOUT)"]
    G --> H["poll(&fds[0], fds.size(), -1) — Tek poll() çağrısı"]
    H --> I["handlePollEvents(fds)"]
    I -->|"_listenFd üzerinde POLLIN"| J["acceptClient() -> new Client (rak02_Client)"]
    I -->|"client fd üzerinde event"| K["handleClientEvent(pfd)"]
    K -->|"POLLIN / POLLHUP / POLLERR"| L["readClient(c) -> recv() -> c.inbuf -> '\n' bölme"]
    L --> M["rak03_Execute.cpp: Server::execute(c, line)"]
    M --> N["parseLine(line, cmd, params)"]
    N --> O{"dispatchRegistrationCommand?"}
    O -->|"PASS/NICK/USER/CAP/PING/PONG/QUIT"| P["es00_CmdAuth.cpp + rak04_Session.cpp (tryRegister / quit)"]
    O -->|"Hayır"| Q{"isChannelCommand + c.registered?"}
    Q -->|"Bilinmeyen + kayıtlı"| R["reply 421 Unknown command"]
    Q -->|"Kanal komutu + kayıtsız"| S["reply 451 You have not registered"]
    Q -->|"Kayıtlı kanal komutu"| T["dispatchChannelCommand -> es02_CmdChannel / es03_CmdOperator"]
    K -->|"POLLOUT ve outbuf dolu"| U["writeClient(c) -> send() -> outbuf.erase(0, n)"]
    I --> V["removeClosedClients() -> closing && outbuf.empty() ise close(fd) + delete"]
    V --> F
```

---

## 3. Kernel Space — User Space ve Soket Yaşam Döngüsü

1. **Dinleme Soketi (`Server::Server` — `rak01_Server.cpp`):**
   - `socket(AF_INET, SOCK_STREAM, 0)` kernel RAM üzerinde VFS soyutlaması altında bir TCP soketi açar ve `fd` döner.
   - `setsockopt(..., SO_REUSEADDR)` sunucu kapatılıp hemen yeniden açıldığında eski bağlantının TCP `TIME_WAIT` beklemesine takılmadan aynı porta `bind()` yapılmasını sağlar.
   - `fcntl(_listenFd, F_SETFL, O_NONBLOCK)` soketi non-blocking yapar (42 subject'in izin verdiği tek `fcntl` kullanımı).
   - `bind()` portu Big-Endian ağ bayt sırasıyla (`htons(port)`, `htonl(INADDR_ANY)`) bağlar.
   - `listen(_listenFd, SOMAXCONN)` ile kernel iki kuyruk oluşturur:
     - **SYN Kuyruğu:** İlk gelen TCP 3-way handshake isteklerinin beklediği kuyruk.
     - **Accept Kuyruğu:** 3-way handshake'i başarıyla tamamlanmış bağlantıların `accept()` çağrısını beklediği kuyruk. Handshake'i geçemeyen/geçersiz paketler kernel tarafından elenir ve programımıza hiç ulaşmaz.

2. **Yeni İstemci Kabulü (`Server::acceptClient` — `rak01_Server.cpp`):**
   - `_listenFd` üzerinde `POLLIN` tetiklendiğinde `accept()` çağrılır ve accept kuyruğundan tamamlanmış bir bağlantı çekilir.
   - `accept()`, `_listenFd`'den tamamen ayrı, sadece o istemciye özel **yeni bir client soketi (`fd`)** döner. Bu noktadan sonra kernel gelen paketleri **TCP 4-tuple** (`src_ip, src_port, dst_ip, dst_port`) eşleşmesiyle doğrudan o client soketinin kernel receive buffer'ına yazar.
   - Yeni `fd` de `fcntl(fd, F_SETFL, O_NONBLOCK)` ile non-blocking yapılır ve `new Client(fd, ip)` oluşturularak `_clients[fd]` haritasına eklenir (OOM durumunda `catch` içinde `delete client`, `_clients.erase(fd)` ve `close(fd)` ile sızıntı engellenir).

3. **Tek `poll()` Döngüsü ve Koşullu `POLLOUT` (`buildPollList`, `run`, `handlePollEvents`):**
   - Her turda `buildPollList(fds)` ile `std::vector<pollfd>` yeniden kurulur:
     - İlk eleman daima `_listenFd` (`POLLIN`).
     - Her istemci için `POLLIN` istenir; **yalnızca `outbuf.empty() == false` ise `POLLOUT` bit'i eklenir**. Aksi hâlde kernel send buffer neredeyse her zaman boş olduğu için `poll()` sürekli uyanıp CPU'yu %100'e çıkarırdı (busy loop).
   - `poll(&fds[0], fds.size(), -1)` process'i kernel space'te uyutur ve yalnızca yeni veri/bağlantı (`POLLIN`), send buffer'da yer açılması (`POLLOUT`), karşı kopması (`POLLHUP`) veya hata (`POLLERR`/`POLLNVAL`) olduğunda uyandırır.

4. **Buffer'dan Buffer'a Veri Akışı (`readClient`, `writeClient`):**
   - **Okuma (`readClient`):** `recv(c.fd, buf, sizeof(buf), 0)` kernel receive buffer'daki hazır baytları user-space stack dizisine (`char buf[512]`) çeker; biz bunu `c.inbuf.append(buf, n)` ile istemcinin user-space buffer'ına ekleriz.
     - `n <= 0` ise (`0` = karşı kapattı, `-1` = hata; subject kuralı gereği `errno`'ya kesinlikle bakılmaz!) `c.outbuf.clear()` ve `quit(c, "Connection closed")` çağrılır.
     - TCP bir bayt akışı olduğu için (`nc` Ctrl+D parçalı paket testi) `c.inbuf.find('\n')` bulunana kadar beklenir. Her tam satırda sondaki `\r` temizlenir ve `this->execute(c, line)` çağrılır.
     - Bir satır işlenirken `c.closing` `true` olduysa (örn. yanlış `PASS` sonrası aynı pakette gelen ek komutlar) döngü hemen `return` ile durur.
     - Satır sonu gelmeden `c.inbuf.size() > MAX_LINE` (512 byte) olursa bellek şişmesini önlemek için `c.inbuf.clear()` ile atılır.
   - **Yazma (`writeClient`):** `send(c.fd, c.outbuf.data(), c.outbuf.size(), 0)` user-space `c.outbuf` içeriğini kernel send buffer'ına kopyalar.
     - `n < 0` ise (`errno` bakılmadan) `c.outbuf.clear()` + `quit(c, "Connection closed")`.
     - Kısmi gönderime karşı yalnızca kernel'ın kabul ettiği `n` bayt silinir: `c.outbuf.erase(0, n)`.

5. **İki Aşamalı Güvenli Kapanış (`quit` → `removeClosedClients`):**
   - Yanlış şifre (`464`) veya `QUIT` anında soket hemen `close()` edilmez; önce hata/kapanış mesajı `c.outbuf`'a kuyruklanır ve `c.closing = true` yapılır (`rak04_Session.cpp: Server::quit`).
   - `poll()` bir sonraki turda `POLLOUT` ile `c.outbuf`'ı kernel'a boşaltır.
   - Her `poll()` turunun sonunda `removeClosedClients()` çağrılır; `closing == true && outbuf.empty() == true` olan istemciler için **tek noktadan** `close(fd)`, `delete client` ve `this->_clients.erase(it++)` yapılır (`it++` ile iterator invalidation engellenir).

---

## 4. Temel Veri Yapıları

- **`volatile sig_atomic_t g_stop` (`rak00_main.cpp`, `extern` in `rak01_Server.hpp`):**
  - `SIGINT` / `SIGQUIT` / `SIGTERM` geldiğinde `handleSignal()` içinde `1` yapılır. `volatile` derleyicinin değeri register'da önbelleklemesini engeller, `sig_atomic_t` sinyal kesintisinde atomik okuma/yazma garantiler.
- **`Server` (`rak01_Server.hpp`):**
  - `_listenFd`: dinleme soket fd'si.
  - `_password`: sunucu bağlantı parolası.
  - `_clients` (`std::map<int, Client*>`): anahtar = socket `fd`, değer = heap'teki `Client*`.
  - `_channels` (`std::map<std::string, Channel*>`): anahtar = küçük harfe çevrilmiş kanal adı, değer = heap'teki `Channel*`.
  - Copy constructor ve `operator=` `private` yapılarak kopyalama yasaklanır (double-close / double-free koruması).
- **`Client` (`rak02_Client.hpp`):**
  - `fd`, `host`, `nick`, `user`, `realname`, `inbuf`, `outbuf`, `passOk`, `registered`, `closing`.
  - `prefix()`: `nick!user@host` formatlı IRC hostmask üretir.
  - `queue(msg)`: mesajın sonuna RFC 1459 gereği `\r\n` ekleyip `outbuf`'a yazar; hiçbir komut doğrudan `send()` çağırmaz.

---

## 5. Dosya ve Fonksiyon Geçişleri Özeti

### `rak00_main.cpp`
- `isValidPort(raw)` → 16-bit TCP port aralığı (`1..65535`, yalnızca rakam; `0` OS ephemeral port olduğu için hariç).
- `isValidPassword(password)` → boş değil ve whitespace (`std::isspace`) içermez (IRC boşluk ve `\r\n` ile satır/parametre böldüğü için).
- `validateArgs(argc, argv)` → 3 argüman kontrolünü simetrik yapar.
- `setupSignals()` → `SIGINT`/`SIGQUIT`/`SIGTERM` için `handleSignal`, `SIGPIPE` için `SIG_IGN`.
- `main()` → `try { Server server(port, password); server.run(); } catch (const std::exception& e)` ile RAII temizliği ve OOM/hata anında `std::terminate` çökme koruması sağlar.

### `rak03_Execute.cpp`
- `parseLine(line, cmd, params)`:
  - İsteğe bağlı baştaki `:prefix` atlanır.
  - İlk token `toUpper()` ile `cmd` olur.
  - Komuttan sonra `:` ile başlayan ilk token, satırın geri kalanının tamamını tek parametre (`trailing`) olarak alır (`PRIVMSG #ch :merhaba dunya` veya `TOPIC #ch :`).
- `execute(c, line)`:
  1. `parseLine` ile komutu çıkarır; boşsa döner.
  2. `dispatchRegistrationCommand` → `PASS`, `NICK`, `USER`, `CAP`, `PING`, `PONG`, `QUIT` (`es00_CmdAuth.cpp`). Bunlar kayıt tamamlanmadan da çalışır.
  3. `isChannelCommand(cmd) == false` → kayıtlıysa `421 <cmd> :Unknown command` döner.
  4. `c.registered == false` → `451 :You have not registered` ile kanal komutlarını engeller.
  5. `dispatchChannelCommand` → `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO` (`es02_CmdChannel.cpp`) ve `KICK`, `INVITE`, `TOPIC`, `MODE` (`es03_CmdOperator.cpp`).

### `rak04_Session.cpp`
- `reply(c, code, text)` → `:ircserv <code> <nick veya *> <text>` formatında kuyruğa yazar.
- `findClient(nick)` → kapanmakta olmayan (`closing == false`) istemciler arasında case-insensitive (`toLower`) arama yapar.
- `tryRegister(c)` → `PASS` + `NICK` + `USER` tamamlandığında:
  - `passOk == false` ise `464` + `ERROR` + `quit()` ile bağlantıyı kapatır.
  - `passOk == true` ise `registered = true` yapıp `001`–`004` Welcome ve `422` (MOTD yok) mesajlarını kuyruğa atar.
- `quit(c, reason)` → `c.closing = true` yapar; üyenin bulunduğu tüm kanalları dolaşırken önce `chIt++` ilerletir (çünkü `deleteIfEmpty` map düğümünü silebilir), ortak kanallardaki diğer üyeleri tekil tutmak için `std::set<Client*> peers` içinde toplar, kendini çıkarır ve her eşe yalnızca **bir kez** `:nick!user@host QUIT :<reason>` mesajı kuyruklar.

---

## 6. 42 Evo Savunma Hızlı Kontrol Listesi

- **Neden tek `poll()`?** Subject zorunluluğu; `poll()` olmadan `recv`/`send` yapmak veya birden fazla `poll()` kullanmak 0 puandır.
- **Neden `errno` kontrol etmiyoruz?** Subject'te `read`/`recv`/`write`/`send` sonrası `errno`'ya (örn. `EAGAIN`) göre karar vermek doğrudan 0 puan kuralıdır.
- **Neden `SIGPIPE` ignore ediliyor?** Karşı taraf soketi aniden kapattıktan sonra `send()` çağrılırsa kernel process'e `SIGPIPE` atar; `SIG_IGN` olmazsa tüm sunucu çöker.
- **Bir istemci yavaşsa / hiç okumuyorsa diğerleri donar mı?** Hayır: tüm fd'ler `O_NONBLOCK` ve yanıtlar per-client `outbuf` içinde tutulur; yavaş istemci yalnızca kendi `outbuf`'ında bekler, diğer istemcilerin `poll()` turları akmaya devam eder.
- **Parçalı paket (`nc -C` + `Ctrl+D`) nasıl çözülüyor?** `readClient` gelen parçaları `c.inbuf`'ta biriktirir ve yalnızca `\n` geldiğinde komutu `execute()` fonksiyonuna gönderir.
