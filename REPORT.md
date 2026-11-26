# ft_irc Kod Denetim Raporu

## 1. Özet

Çağrı akışı: `recv -> inbuf -> processIncomingLines -> execute -> parseLine -> dispatch* -> cmd* -> queue -> outbuf -> send`.
Sunucu C++98 bayraklarıyla uyarısız derleniyor, tek `poll()` / `O_NONBLOCK` / `errno` kısıtlarına uyuyor ve normal akışta Valgrind altında `0` leak ile kapanıyor.
**Eval'de patlayabilecek ilk 5 madde:**
1. **[B-01 / P0]** Askıya alınmış (`^Z`) istemciye mesaj yağdığında `outbuf` sınırsız şişiyor; OOM (`std::bad_alloc`) anında `catch` içindeki ikinci `queue()` tüm sunucuyu kapatıyor (`exit 1`).
2. **[B-02 / P1]** Kanalda olmayan herhangi bir kullanıcı `MODE #kanal` göndererek `+k` kanal şifresini düz metin (`324 ... +k <key>`) okuyabiliyor.
3. **[B-03 / P1]** `MODE -k` kendisinden sonraki bayrağın parametresini yutuyor (`MODE #m -k+o bob` ve `MODE #m -k+k yeni` `461` dönüp kanalı şifresiz bırakıyor).
4. **[B-04 / P1]** `findClient` şifresiz/kayıtsız ve boş nick'li (`""`) soketleri eşleştirip onlara özel `PRIVMSG` ve `+i` kanal `INVITE` mesajları iletiyor.
5. **[B-10 / P1]** Repo kökünde zorunlu `README.md` yok (`xREADME.md` var) ve teslim edilmemesi gereken PDF dosyaları (`xapdf*.pdf`) git tarafından takip ediliyor.

---

## 2. Bulgu Tablosu

| ID | Önem | Sahip | Dosya:satır | Başlık | Durum |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **B-01** | **P0** (çökme / beklenmedik kapanış) | `rak` | `rak02_Client.cpp:24-27`, `rak03_Server_handlePoll.cpp:34-38`, `rak03_Server_poll_utils.cpp:38` | Limitsiz `outbuf` büyümesi ve OOM (`std::bad_alloc`) anında yakalanmamış exception ile sunucunun kapanması | kanıtlandı |
| **B-02** | **P1** (yanlış davranış / güvenlik) | `es` | `es03_CmdOperator.cpp:385-389`, `es01_Channel.cpp:107-111` | `MODE #kanal` sorgusunun kanal üyesi olmayanlara `+k` şifresini düz metin sızdırması | kanıtlandı |
| **B-03** | **P1** (yanlış davranış) | `es` | `es03_CmdOperator.cpp:237-241` | `MODE -k` bayrağının sonraki modların (`+o`, `+k`, `+l`) parametresini yutması | kanıtlandı |
| **B-04** | **P1** (yanlış davranış / güvenlik) | `es` | `es00_CmdAuth.cpp:69-83`, `es02_CmdChannel.cpp:238-251`, `es03_CmdOperator.cpp:127-156` | `findClient` fonksiyonunun kayıtsız (`registered == false`) ve boş nick'li (`""`) soketlere `PRIVMSG`/`INVITE` yönlendirmesi | kanıtlandı |
| **B-05** | **P1** (yanlış davranış) | `rak` | `rak03_Server_poll_utils.cpp:58-90` | 512 bayt satır sınırının 514 bayta esnemesi ve TCP paket bölünmesine göre farklı davranış (`417` vs disconnect) | kanıtlandı |
| **B-06** | **P1** (yanlış davranış / performans) | `rak` | `rak03_Server_handlePoll.cpp:51-53`, `rak02_Server_run.cpp:54-63` | `fd` tükendiğinde (`accept < 0` / `EMFILE`) `%98` CPU tüketen busy-spin döngüsü | kanıtlandı |
| **B-07** | **P1** (yanlış davranış) | `es` | `es03_CmdOperator.cpp:107-115` | `KICK #kanal op,hedef` komutunda operatör kendini attıktan sonra diğer hedefleri de atmaya devam etmesi | kanıtlandı |
| **B-08** | **P1** (yanlış davranış) | `rak` | `rak04_Server_execute.cpp:75-86` | Kayıt öncesi gönderilen bilinmeyen komutlara `451 ERR_NOTREGISTERED` yerine sessiz kalınması | kanıtlandı |
| **B-09** | **P1** (yanlış davranış) | `es` | `es00_CmdAuth.cpp:142-155, 196-203`, `es02_CmdChannel.cpp:147-152, 198-203` | Boş `:` parametresinde yanlış hata kodu (`PASS :` -> `464`+koparma, `JOIN :`/`PART :` -> `403`) ve `USER` hostmask bozulması | kanıtlandı |
| **B-10** | **P1** (subject teslim ihlali) | `rak` / `es` | `xREADME.md:1-125`, `xapdfen_subject.pdf`, `xapdfft_irc_diagram.pdf` | Kök dizinde `README.md` eksikliği ve PDF dosyalarının git'te takip edilmesi | kanıtlandı |
| **B-11** | **P2** (iyileştirme) | `es` | `es03_CmdOperator.cpp:227-231, 259-263, 356, 390-399` | `MODE` ikincil pürüzleri: üye olmayana `442` yerine `482`, geçersiz `+l`/`+k`'da sessizlik, tekrarlı `+iiii` yayını, `+b mask` -> `368` | kanıtlandı |
| **B-12** | **P2** (iyileştirme) | `es` | `es02_CmdChannel.cpp:140-166, 296-305` | `WHO` komutunun `352` satırları üretmeden yalnız `315` dönmesi ve `JOIN 0` desteğinin bulunmaması | kanıtlandı |
| **B-13** | **P2** (iyileştirme / DRY) | `rak` / `es` | `rak04_Server_execute.cpp:21-41`, `rak04_Server_execute_utils.cpp:4-24`, `es00_CmdAuth.cpp:7-31`, `es02_CmdChannel.cpp:6-35`, `es03_CmdOperator.cpp:8-24` | Çift yerde tutulan kanal komut listesi ve kopyalanmış `toUpper` / `toLower` / `splitList` yardımcıları | kanıtlandı |
| **B-14** | **P2** (iyileştirme / algoritma) | `rak` / `es` | `rak03_Server_poll_utils.cpp:64-83`, `es00_CmdAuth.cpp:69-83` | `processIncomingLines` içinde tekrar eden kopyalama/`erase` ve `findClient` içinde `O(N*L)` doğrusal arama + `toLower` tahsisi | kanıtlandı |
| **B-15** | **P2** (iyileştirme / hijyen) | `rak` | `rak01_Server.hpp:50,68`, `rak02_Client.cpp:23`, `rak00_main.cpp:21,71`, `rak02_Server_run.cpp:35`, `rak03_Server_handlePoll.cpp:41`, `rak01_Server.cpp:12`, `rak03_Server_poll_utils.cpp:19` | Var olmayan dosya/fonksiyon yorumları, hatalı TCP yorumu, şaka yorumları ve yanıltıcı isimlendirmeler | kanıtlandı |

---

## 3. P0 ve P1 Bulgularının Detayları

### [B-01] (P0 | Sahip: `rak`) Limitsiz `outbuf` ve OOM Durumunda Sunucunun Çökmesi

- **Ne oluyor:** Askıya alınmış (`^Z` / `SIGSTOP`) bir istemci kanala katıldığında `Client::outbuf` sınırsız büyür. Bellek sınırına ulaşıldığında (`std::bad_alloc`), sunucu şişen alıcı yerine mesajı gönderen istemciyi düşürmeye çalışır ve `catch` bloğu içinden fırlayan ikinci `std::bad_alloc` nedeniyle tüm `ircserv` süreci `Error: std::bad_alloc` (`exit 1`) ile kapanır (Subject Bölüm II s. 4: *"Your program should not crash in any circumstances (even when it runs out of memory), and should not quit unexpectedly"*).
- **Nasıl yeniden üretilir:**
  ```bash
  python3 -c '
  import os, resource, signal, socket, subprocess, time
  proc = subprocess.Popen(["./ircserv", "16671", "secpass"], stderr=subprocess.PIPE, text=True,
      preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_AS, (36*1024*1024, 36*1024*1024)))
  time.sleep(0.2)
  sl = subprocess.Popen(["python3", "-c", "import socket,time; s=socket.create_connection((\"127.0.0.1\",16671)); s.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4096); s.sendall(b\"PASS secpass\\r\\nNICK f\\r\\nUSER f 0 * :f\\r\\nJOIN #oom\\r\\n\"); time.sleep(60)"])
  time.sleep(0.2); os.kill(sl.pid, signal.SIGSTOP)
  tx = socket.create_connection(("127.0.0.1", 16671))
  tx.sendall(b"PASS secpass\r\nNICK flooderlong\r\nUSER fl 0 * :fl\r\nJOIN #oom\r\n")
  try:
      for _ in range(35000): tx.sendall(b"PRIVMSG #oom :" + b"Z"*400 + b"\r\n")
      for _ in range(500000): tx.sendall(b"PRIVMSG #oom :x\r\n")
  except OSError: pass
  time.sleep(0.3); print("exit:", proc.poll(), "stderr:", proc.stderr.read().strip())
  os.kill(sl.pid, signal.SIGKILL)
  '
  # Çıktı: exit: 1 stderr: Error: std::bad_alloc
  ```
- **Neden oluyor:** `Client::queue()` (`rak02_Client.cpp:24-27`) üzerinde `MAX_OUTBUF` sınırı yoktur. `frozen->outbuf += ...` `std::bad_alloc` fırlattığında `handleKnownClientEvent` (`rak03_Server_handlePoll.cpp:34-38`) içindeki `catch`, o an işlenen göndericiyi (`*client`) `disconnectClient` ile kapatmaya çalışır; `disconnectClient` (`rak03_Server_poll_utils.cpp:38`) ise `try/catch` dışında tekrar `frozen->queue(... QUIT ...)` çağırarak yakalanmamış ikinci `std::bad_alloc` üretir.
- **Düzeltme önerisi:** `Client` içine `bool sendOverflow` eklenip `queue()` içinde hem boyut sınırı hem `try/catch` uygulanmalı, taşan istemci `removeClosedClients()` başında `disconnectClient` ile temizlenmelidir:
  ```diff
  --- a/rak02_Client.cpp
  +++ b/rak02_Client.cpp
  @@ -23,5 +23,11 @@
   void Client::queue(const std::string& msg)
   {
  -	this->outbuf += msg + "\r\n";
  +	if (this->sendOverflow == true || this->outbuf.size() + msg.size() + 2 > 65536)
  +	{ this->sendOverflow = true; return; }
  +	try { this->outbuf += msg + "\r\n"; }
  +	catch (const std::exception&) { this->sendOverflow = true; }
   }
  --- a/rak02_Server_run.cpp
  +++ b/rak02_Server_run.cpp
  @@ -13,2 +13,5 @@
  +		if (iter->second->sendOverflow == true)
  +		{ iter->second->outbuf.clear(); this->disconnectClient(*iter->second, "SendQ exceeded"); }
   		if (iter->second->closing && iter->second->outbuf.empty())
  ```

---

### [B-02] (P1 | Sahip: `es`) `MODE #kanal` Sorgusunun Üye Olmayanlara `+k` Kanal Şifresini Sızdırması

- **Ne oluyor:** `+k` ile şifrelenmiş bir kanala giremeyen (`475`) dış kullanıcı, `MODE #kanal` gönderdiğinde `324` yanıtıyla kanal şifresini düz metin olarak alır.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  (printf "PASS secpass\r\nNICK alice\r\nUSER a 0 * :a\r\nJOIN #vault\r\nMODE #vault +k hunter2\r\n"; sleep 1) | nc -C 127.0.0.1 16675 >/dev/null &
  sleep 0.2
  printf "PASS secpass\r\nNICK bob\r\nUSER b 0 * :b\r\nJOIN #vault\r\nMODE #vault\r\nQUIT\r\n" | nc -C -w 1 127.0.0.1 16675
  kill -INT $SRV
  # Çıktı:
  # :ircserv 475 bob #vault :Cannot join channel (+k)
  # :ircserv 324 bob #vault +k hunter2
  ```
- **Neden oluyor:** `Server::cmdMode` (`es03_CmdOperator.cpp:385-389`) `params.size() == 1` durumunda istemcinin kanalda olup olmadığını kontrol etmeden `channel->modeString()` çağırır; `Channel::modeString()` (`es01_Channel.cpp:107-111`) ise her zaman `this->key` değerini ekler.
- **Düzeltme önerisi:** `modeString(bool showKey)` parametresiyle üye olmayanlar için anahtar gizlenmelidir (`es01_Channel.hpp:41` imzası da güncellenerek):
  ```diff
  --- a/es01_Channel.cpp
  +++ b/es01_Channel.cpp
  @@ -95,3 +95,3 @@
  -std::string Channel::modeString(void) const
  +std::string Channel::modeString(bool showKey) const
   {
  @@ -108,4 +108,7 @@
   	{
   		modes += "k";
  -		params += " " + this->key;
  +		if (showKey == true)
  +			params += " " + this->key;
  +		else
  +			params += " *";
   	}
  --- a/es03_CmdOperator.cpp
  +++ b/es03_CmdOperator.cpp
  @@ -387,1 +387,1 @@
  -		this->replyToUser(client, "324", channel->name + " " + channel->modeString());
  +		this->replyToUser(client, "324", channel->name + " " + channel->modeString(channel->has(&client)));
  ```

---

### [B-03] (P1 | Sahip: `es`) `MODE -k` Bayrağının Sonraki Modların Parametresini Yutması

- **Ne oluyor:** `MODE #m -k+o bob` veya `MODE #m -k+k newpw` gibi birleşik komutlarda `-k`, kendisinden sonraki bayrağa ait olan parametreyi tüketir; sonraki bayrak `461 MODE :Not enough parameters` hatası verir ve `-k+k` durumunda kanal tamamen şifresiz kalır.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  printf "PASS secpass\r\nNICK op1\r\nUSER o 0 * :o\r\nJOIN #m\r\nMODE #m +k oldpw\r\nMODE #m -k+k newpw\r\nMODE #m\r\nQUIT\r\n" | nc -C -w 1 127.0.0.1 16675
  kill -INT $SRV
  # Çıktı:
  # :ircserv 461 op1 MODE :Not enough parameters
  # :op1!o@127.0.0.1 MODE #m -k
  # :ircserv 324 op1 #m +
  ```
- **Neden oluyor:** `Server::applyModeKey` (`es03_CmdOperator.cpp:237-241`), `change.adding == false` iken kalan bayrakların kaç parametreye ihtiyaç duyduğuna bakmaksızın `if (change.paramIndex < change.params.size()) change.paramIndex++;` çalıştırır.
- **Düzeltme önerisi:** `-k` yalnızca mevcut anahtarla eşleşen fazladan argüman varsa (veya kalan zorunlu parametre sayısından fazla argüman varsa) parametre tüketmeli ya da `-k` parametresiz çalışmalıdır; en sade çözüm kalan zorunlu parametreleri korumaktır:
  ```diff
  --- a/es03_CmdOperator.cpp
  +++ b/es03_CmdOperator.cpp
  @@ -237,5 +237,6 @@
  -	// some clients pass the old key alongside -k; consume it if present
  -	if (change.paramIndex < change.params.size())
  +	// only consume an optional -k key argument when it matches the active key
  +	if (change.paramIndex < change.params.size()
  +		&& change.channel->key.empty() == false
  +		&& change.params[change.paramIndex] == change.channel->key)
   		change.paramIndex++;
   	change.channel->key.clear();
   	return (true);
  ```

---

### [B-04] (P1 | Sahip: `es`) `findClient` Üzerinden Kayıtsız ve Boş Nick'li Soketlere `PRIVMSG` / `INVITE` Sızması

- **Ne oluyor:** Sunucu şifresini girmemiş iki tip soket mesaj/davet alabiliyor: (1) Hiç `NICK` göndermemiş soket (`nick == ""`), başka birinin `PRIVMSG bob, :gizli` gibi sondaki virgüllü mesajını alıyor; (2) Yalnızca `NICK ghost` gönderip `PASS`/`USER` tamamlamamış soket, `PRIVMSG ghost :...` ve `+i` kanallardan `INVITE ghost #vault` alıyor.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  (sleep 1) | nc -C 127.0.0.1 16675 > /tmp/unauth_empty.out &
  (printf "NICK ghost\r\n"; sleep 1) | nc -C 127.0.0.1 16675 > /tmp/unauth_ghost.out &
  sleep 0.2
  printf "PASS secpass\r\nNICK alice\r\nUSER a 0 * :a\r\nJOIN #v\r\nMODE #v +i\r\nPRIVMSG alice, :secret1\r\nPRIVMSG ghost :secret2\r\nINVITE ghost #v\r\nQUIT\r\n" | nc -C -w 1 127.0.0.1 16675 >/dev/null
  sleep 0.3; cat /tmp/unauth_empty.out; cat /tmp/unauth_ghost.out; rm -f /tmp/unauth_*.out; kill -INT $SRV
  # Çıktı (/tmp/unauth_empty.out): :alice!a@127.0.0.1 PRIVMSG  :secret1
  # Çıktı (/tmp/unauth_ghost.out): :alice!a@127.0.0.1 PRIVMSG ghost :secret2  ve  :alice!a@127.0.0.1 INVITE ghost :#v
  ```
- **Neden oluyor:** `Server::findClient` (`es00_CmdAuth.cpp:69-83`) boş `nickname` kontrolü yapmadığı için `"" == ""` eşleşir; `sendToUser` (`es02_CmdChannel.cpp:243`), `cmdInvite` (`es03_CmdOperator.cpp:127`) ve `handleUserMode` (`es03_CmdOperator.cpp:203`) ise dönen istemcinin `registered == true` olduğunu doğrulamaz.
- **Düzeltme önerisi:**
  ```diff
  --- a/es00_CmdAuth.cpp
  +++ b/es00_CmdAuth.cpp
  @@ -73,2 +73,4 @@
  +	if (nickname.empty())
  +		return (NULL);
   	normalizedNick = toLower(nickname);
  --- a/es02_CmdChannel.cpp
  +++ b/es02_CmdChannel.cpp
  @@ -243,2 +243,2 @@
   	recipient = this->findClient(targetNick);
  -	if (recipient == NULL)
  +	if (recipient == NULL || recipient->registered == false)
  --- a/es03_CmdOperator.cpp
  +++ b/es03_CmdOperator.cpp
  @@ -127,2 +127,2 @@
   	targetClient = this->findClient(params[0]);
  -	if (targetClient == NULL)
  +	if (targetClient == NULL || targetClient->registered == false)
  ```

---

### [B-05] (P1 | Sahip: `rak`) 512 Bayt Satır Sınırının 514 Bayta Esnemesi ve TCP Parçalanma Tutarsızlığı

- **Ne oluyor:** (1) `MAX_LINE` (`512`), `\r\n` silindikten sonra kontrol edildiği için 514 baytlık (`512 + \r\n`) mesajlar iki parçada gönderildiğinde kabul edilir (RFC 1459 §2.3'te 512 bayt `\r\n` dahildir). (2) 600 baytlık bir satır tek `write` ile gönderildiğinde istemci `417` alıp bağlı kalırken, aynı satır `300 + 300` bayt şeklinde iki TCP paketine bölünürse `disconnectClient` ile sunucudan atılır.
- **Nasıl yeniden üretilir:**
  ```bash
  python3 -c '
  import socket, subprocess, time
  p = subprocess.Popen(["./ircserv", "16675", "secpass"]); time.sleep(0.2)
  s = socket.create_connection(("127.0.0.1", 16675))
  s.sendall(b"PASS secpass\r\nNICK a\r\nUSER a 0 * :a\r\n"); time.sleep(0.1); s.recv(4096)
  s.sendall(b"PRIVMSG a :" + b"B"*589 + b"\r\n"); time.sleep(0.1)
  s.sendall(b"PING alive\r\n"); time.sleep(0.1); print("Tek parca:", repr(s.recv(4096)))
  s.sendall(b"PRIVMSG a :" + b"B"*289); time.sleep(0.1); s.sendall(b"B"*300); time.sleep(0.1)
  print("Iki parca:", repr(s.recv(4096)), "EOF:", repr(s.recv(1024)))
  p.terminate()
  '
  # Tek parca: ':ircserv 417 a :Input line was too long\r\n:ircserv PONG ircserv :alive\r\n'
  # Iki parca: ':ircserv 417 a :Input line was too long\r\n' EOF: b'' (baglanti koparildi)
  ```
- **Neden oluyor:** `processIncomingLines` (`rak03_Server_poll_utils.cpp:75, 84-89`) `\n` gördüğünde sadece `417` gönderip devam ederken, `\n` henüz gelmeden `inbuf.size() > 512` olduğunda `disconnectClient` çağırır.
- **Düzeltme önerisi:** `#define MAX_LINE 510` kullanılmalı ve `Client` üzerinde `bool discardingLine` bayrağı tutularak `\n` gelene kadar taşan baytlar bağlantı koparılmadan yutulmalıdır:
  ```diff
  --- a/rak03_Server_poll_utils.cpp
  +++ b/rak03_Server_poll_utils.cpp
  @@ -6,1 +6,1 @@
  -#define MAX_LINE 512
  +#define MAX_LINE 510
  @@ -75,4 +75,6 @@
  -		if (line.size() > MAX_LINE)
  +		if (client.discardingLine == true || line.size() > MAX_LINE)
   			this->replyToUser(client, "417", ":Input line was too long");
   		else if (line.empty() == false)
   			this->execute(client, line);
  +		client.discardingLine = false;
  @@ -85,5 +87,4 @@
   	if (client.inbuf.size() > MAX_LINE)
   	{
   		client.inbuf.clear();
  -		this->replyToUser(client, "417", ":Input line was too long");
  -		this->disconnectClient(client, "Input line too long");
  +		client.discardingLine = true;
   	}
  ```

---

### [B-06] (P1 | Sahip: `rak`) Dosya Tanıtıcısı (`fd`) Tükendiğinde `%98` CPU Busy-Spin Döngüsü

- **Ne oluyor:** Süreç `RLIMIT_NOFILE` sınırına ulaştığında yeni gelen bağlantı kernel accept kuyruğunda asılı kalır ve `ircserv` tek çekirdekte `%98-100` CPU tüketerek sonsuz `poll() -> accept() == -1` döngüsüne girer.
- **Nasıl yeniden üretilir:**
  ```bash
  python3 -c '
  import os, resource, socket, subprocess, time
  p = subprocess.Popen(["./ircserv", "16675", "secpass"],
      preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_NOFILE, (8, 8)))
  time.sleep(0.2)
  socks = [socket.create_connection(("127.0.0.1", 16675)) for _ in range(6)]
  t0 = sum(map(int, open(f"/proc/{p.pid}/stat").read().split()[13:15]))
  time.sleep(0.5)
  t1 = sum(map(int, open(f"/proc/{p.pid}/stat").read().split()[13:15]))
  print("CPU %:", (t1 - t0) / os.sysconf("SC_CLK_TCK") / 0.5 * 100)
  for s in socks: s.close()
  p.terminate()
  '
  # Çıktı: CPU %: 98.0
  ```
- **Neden oluyor:** `pullFromAcceptQueue` (`rak03_Server_handlePoll.cpp:51-53`) `accept < 0` olduğunda bağlantıyı accept kuyruğundan düşüremeden döner; kuyruk dolu kaldığı için `poll()` (`rak02_Server_run.cpp:57`) her turda `0 ms` içinde `_listenFd` üzerinde tekrar `POLLIN` bildirir.
- **Düzeltme önerisi:** Yalnızca izinli fonksiyonlar (`socket`, `accept`, `close`) kullanılarak `Server` içinde yedek bir `_reserveFd` tutulmalı; `accept < 0` olduğunda yedek fd kapatılıp bekleyen bağlantı `accept` + `close` ile kuyruktan düşürülmelidir:
  ```diff
  --- a/rak03_Server_handlePoll.cpp
  +++ b/rak03_Server_handlePoll.cpp
  @@ -52,2 +52,11 @@
   	if (fd < 0)
  +	{
  +		if (this->_reserveFd >= 0)
  +		{
  +			close(this->_reserveFd);
  +			this->_reserveFd = -1;
  +			fd = accept(this->_listenFd, NULL, NULL);
  +			if (fd >= 0)
  +				close(fd);
  +		}
   		return;
  +	}
  ```
  *(Bir istemci kapandığında `_reserveFd < 0` ise `socket(AF_INET, SOCK_STREAM, 0)` ile yeniden ayrılır, `~Server()` içinde kapatılır.)*

---

### [B-07] (P1 | Sahip: `es`) Çoklu `KICK` Komutunda Operatör Kendini Attıktan Sonra Diğerlerini de Atabilmesi

- **Ne oluyor:** `KICK #kanal op,kurban` gönderildiğinde operatör ilk adımda kanaldan çıkarılmasına rağmen döngü durmaz ve artık kanal üyesi/operatörü olmayan kullanıcı `kurban`'ı da kanaldan atar.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  (printf "PASS secpass\r\nNICK victim\r\nUSER v 0 * :v\r\n"; sleep 0.2; printf "JOIN #k\r\n"; sleep 0.5) | nc -C 127.0.0.1 16675 > /tmp/victim.out &
  (printf "PASS secpass\r\nNICK op\r\nUSER o 0 * :o\r\nJOIN #k\r\n"; sleep 0.4; printf "KICK #k op,victim :bye\r\nQUIT\r\n") | nc -C -w 1 127.0.0.1 16675 >/dev/null
  sleep 0.3; grep KICK /tmp/victim.out; rm -f /tmp/victim.out; kill -INT $SRV
  # Çıktı:
  # :op!o@127.0.0.1 KICK #k op :bye
  # :op!o@127.0.0.1 KICK #k victim :bye
  ```
- **Neden oluyor:** `Server::cmdKick` (`es03_CmdOperator.cpp:91-114`) `isOperator(&client)` kontrolünü döngüden önce bir kez yapar; `kickSingleTarget` operatörün kendisini `channel->remove` ile sildikten sonra kanal boşalmadıysa `false` döner ve döngü devam eder.
- **Düzeltme önerisi:**
  ```diff
  --- a/es03_CmdOperator.cpp
  +++ b/es03_CmdOperator.cpp
  @@ -109,5 +109,5 @@
  -	while (index < targetNicks.size())
  +	while (index < targetNicks.size() && channel->isOperator(&client) == true)
   	{
   		if (this->kickSingleTarget(client, channel, targetNicks[index], reason) == true)
   			return;
   		index++;
   	}
  ```

---

### [B-08] (P1 | Sahip: `rak`) Kayıt Öncesi Bilinmeyen Komutlara `451` Dönülmemesi

- **Ne oluyor:** Henüz `PASS`+`NICK`+`USER` kaydını tamamlamamış bir istemci `JOIN` gönderdiğinde `451 :You have not registered` alırken, `LIST`, `NAMES`, `WHOIS` veya `FOOBAR` gönderdiğinde hiçbir yanıt alamaz.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  printf "FOOBAR\r\nLIST\r\nJOIN #a\r\n" | nc -C -w 1 127.0.0.1 16675
  kill -INT $SRV
  # Çıktı: Yalnızca ":ircserv 451 * :You have not registered" (FOOBAR ve LIST için 0 yanıt)
  ```
- **Neden oluyor:** `Server::execute` (`rak04_Server_execute.cpp:75-86`), `c.registered == false` kontrolünü `isChannelCommand` kontrolünden **sonra** yapar ve `isChannelCommand == false` dalında kayıtlı olmayan istemcileri sessizce düşürür.
- **Düzeltme önerisi:**
  ```diff
  --- a/rak04_Server_execute.cpp
  +++ b/rak04_Server_execute.cpp
  @@ -75,11 +75,10 @@
  +	if (c.registered == false)
  +	{
  +		this->replyToUser(c, "451", ":You have not registered");
  +		return;
  +	}
   	if (isChannelCommand(msg.command) == false)
   	{
  -		if (c.registered == true)
  -			this->replyToUser(c, "421", msg.command + " :Unknown command");
  +		this->replyToUser(c, "421", msg.command + " :Unknown command");
   		return;
   	}
  -	if (c.registered == false)
  -	{
  -		this->replyToUser(c, "451", ":You have not registered");
  -		return;
  -	}
  ```

---

### [B-09] (P1 | Sahip: `es`) Boş `:` Parametresi Hataları ve `USER` Hostmask Enjeksiyonu

- **Ne oluyor:** `PASS :` komutu `461` yerine `464` dönüp bağlantıyı koparır; `JOIN :` ve `PART :` komutları `461` yerine çift boşluklu `403 <nick>  :No such channel` döner; `USER fake!admin@root.org 0 * :r` ise `hostmask()` çıktısını `:nick!fake!admin@root.org@127.0.0.1` şeklinde bozar.
- **Nasıl yeniden üretilir:**
  ```bash
  ./ircserv 16675 secpass &
  SRV=$!; sleep 0.2
  printf "PASS :\r\n" | nc -C -w 1 127.0.0.1 16675
  printf "PASS secpass\r\nNICK u1\r\nUSER fake!adm@evil 0 * :r\r\nJOIN :\r\nPRIVMSG u1 :hi\r\nQUIT\r\n" | nc -C -w 1 127.0.0.1 16675 | grep -E "403|PRIVMSG"
  kill -INT $SRV
  # Çıktı 1: :ircserv 464 * :Password incorrect / ERROR :Closing link (password incorrect)
  # Çıktı 2: :ircserv 403 u1  :No such channel
  # Çıktı 3: :u1!fake!adm@evil@127.0.0.1 PRIVMSG u1 :hi
  ```
- **Neden oluyor:** `parseLine` tek başına `:` geldiğinde `params` içine `""` iter; `cmdPass`, `cmdJoin` ve `cmdPart` `params[0].empty()` kontrolü yapmaz; `cmdUser` ise `params[0]` içindeki `!` ve `@` ayırıcılarını süzmez.
- **Düzeltme önerisi:**
  ```diff
  --- a/es00_CmdAuth.cpp
  +++ b/es00_CmdAuth.cpp
  @@ -142,1 +142,1 @@
  -	if (params.empty())
  +	if (params.empty() || params[0].empty())
  @@ -196,1 +196,2 @@
  -	if (params.size() < 4 || params[0].empty())
  +	if (params.size() < 4 || params[0].empty()
  +		|| params[0].find_first_of("!@\r\n") != std::string::npos)
  --- a/es02_CmdChannel.cpp
  +++ b/es02_CmdChannel.cpp
  @@ -147,1 +147,1 @@
  -	if (params.empty())
  +	if (params.empty() || params[0].empty())
  @@ -198,1 +198,1 @@
  -	if (params.empty())
  +	if (params.empty() || params[0].empty())
  ```

---

### [B-10] (P1 | Sahip: `rak` / `es`) Repo Kökünde `README.md` Eksikliği ve Takip Edilen PDF Dosyaları

- **Ne oluyor:** Subject Bölüm V (s. 11) repo kökünde `README.md` bulunmasını zorunlu kılar; Bölüm IV (s. 7) ise yalnızca `Makefile`, kaynak/başlık dosyaları ve opsiyonel yapılandırma dosyasına izin verir. Repo kökünde `README.md` yerine `xREADME.md` vardır ve iki PDF dosyası git indeksindedir.
- **Nasıl yeniden üretilir:**
  ```bash
  git ls-files | grep -E 'README|\.pdf$'
  # Çıktı:
  # xREADME.md
  # xapdfen_subject.pdf
  # xapdfft_irc_diagram.pdf
  ```
- **Neden oluyor:** `README.md` dosyası `xREADME.md` adıyla bırakılmış (ayrıca 19-20. satırlarında artık var olmayan `rak03_Execute.cpp` ve `rak04_Session.cpp` geçiyor) ve `.gitignore` yalnız `*.tar.gz` dışladığı için PDF'ler commit'lenmiş.
- **Düzeltme önerisi:**
  ```bash
  git mv xREADME.md README.md
  git rm --cached xapdfen_subject.pdf xapdfft_irc_diagram.pdf
  ```
  Ardından `.gitignore` dosyasına `*.pdf` eklenmeli ve `README.md` satır 19-20'deki dosya isimleri güncellenmelidir.

---

## 4. Doğru Çalıştığı Doğrulanan Özellikler

- **Derleme ve C++98 uyumu:** `g++ 16.2.1` ve `clang++ 23.1.5` ile `-Wall -Wextra -Werror -std=c++98 -pedantic` altında sıfır uyarı/hata ile derlendi ve ikinci `make` çağrısında `Nothing to be done for 'all'` döndü (relink yok).
- **Subject sistem çağrısı kısıtları:** Yalnızca tek bir `poll()` (`rak02_Server_run.cpp:57`), yalnızca `fcntl(fd, F_SETFL, O_NONBLOCK)` (`rak01_Server.cpp:29`, `rak03_Server_handlePoll.cpp:55`) kullanıldığı ve hiçbir dosyada `<cerrno>` / `errno` bulunmadığı doğrulandı.
- **Bellek, FD temizliği ve `kill -9` dayanıklılığı:** Tüm komutlar, çoklu `KICK` ile kanal silme ve `kill -9 nc` senaryosu Valgrind (`--leak-check=full --show-leak-kinds=all --track-fds=yes`) altında koşuldu; `0 bytes in 0 blocks`, `3 open fds (3 inherited)`, `0 errors` ve `SIGINT` ile `32.2 ms`'de temiz kapanış doğrulandı.
- **Parçalı paket (`Ctrl+D`) ve satır sonu (`\n` / `\r\n`) birleştirme:** `PA` + `SS ` + `<pass>\nNI` + `CK ...` parçalı akışında komutların `Client::inbuf` içinde birleşip `001`–`004` + `422` hoş geldin dizisini ürettiği doğrulandı.
- **0 ve 20 parametreli komut sınır kontrolleri:** Kayıt öncesi ve sonrası 16 komutun tamamı `0` ve `20` parametreyle denendi; hiçbir komutta dizi sınır aşımı (`out-of-bounds` / segfault) oluşmadığı kanıtlandı.
- **`MODE +l` sayısal ayrıştırma güvenliği:** `"abc"`, `"-5"`, `"0"` ve `"99999999999999999999"` değerlerinde 6 hane sınırı sayesinde `atoi` taşması/UB oluşmadığı, `"2"` değerinde `MODE #vault +l 2` yayınlandığı doğrulandı.
- **Büyük/küçük harf duyarsızlığı ve sahte prefix koruması:** `EchoA` -> `NICK echoa` kendi nick dönüşümünün çalıştığı, başka istemcinin `NICK ECHOA` denemesinin `433` aldığı, `#EchoChan`/`#echochan` eşleşmesinin çalıştığı ve istemciden gelen `:spoofed` önekinin yok sayılıp gerçek `hostmask()` kullanıldığı doğrulandı.
- **Kanal yansıma (echo) kuralları:** Kanalda `JOIN` ve `PART` mesajlarının gönderici dahil herkese, `PRIVMSG` ve `NOTICE` mesajlarının gönderici hariç üyelere, `QUIT` mesajının ise ortak kanal paylaşan akranlara tekil olarak iletildiği doğrulandı.
- **Askıdaki (`^Z`) istemcinin diğer istemcileri bloklamaması:** Bir istemci `SIGSTOP` ile dondurulup 15.000 mesajla doldurulurken üçüncü bir istemcinin `PING` -> `PONG` yanıtını bloklanmadan aldığı doğrulandı.

---

## 5. Çalıştırılan Komutlar ve Derleme Çıktısı (Özet)

```text
$ make && make
c++ -Wall -Wextra -Werror -std=c++98 -c rak00_main.cpp -o rak00_main.o
... (12 nesne dosyası hatasız derlendi ve ircserv bağlandı)
make: Nothing to be done for 'all'.

$ c++ -Wall -Wextra -Werror -std=c++98 -pedantic -fsyntax-only rak*.cpp es*.cpp
$ clang++ -Wall -Wextra -Werror -std=c++98 -pedantic -fsyntax-only rak*.cpp es*.cpp
(Her iki derleyicide de 0 hata, 0 uyarı)

$ ./ircserv 0 pw          -> exit 1: "Error: port must be a number between 1 and 65535"
$ ./ircserv 65536 pw      -> exit 1: "Error: port must be a number between 1 and 65535"
$ ./ircserv 6667 "bad pw" -> exit 1: "Error: password must be non-empty and contain no whitespace"

$ valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes --errors-for-leak-kinds=all ./ircserv 16667 secpass
  (parçalı veri, 0/20 argümanlı tüm komutlar, MODE i/t/k/o/l, KICK kanal silme, QUIT, kill -9 nc, SIGINT)
==68183== FILE DESCRIPTORS: 3 open (3 inherited) at exit.
==68183== HEAP SUMMARY:
==68183==     in use at exit: 0 bytes in 0 blocks
==68183==   total heap usage: 1,666 allocs, 1,666 frees, 213,187 bytes allocated
==68183== All heap blocks were freed -- no leaks are possible
==68183== ERROR SUMMARY: 0 errors from 0 contexts

$ Stres testleri (SIGSTOP flood, RLIMIT_AS=36MB OOM, RLIMIT_NOFILE=8 accept spin):
- SIGSTOP flood (15.000 mesaj): VmRSS 4176 KB -> 11124 KB, diğer istemciler yanıt veriyor.
- RLIMIT_AS=36MB OOM flood: exit code 1 ("Error: std::bad_alloc") -> B-01 doğrulandı.
- RLIMIT_NOFILE=8 + 6 bağlantı: 0.5 sn'de 49 clock tick (%98.0 CPU spin) -> B-06 doğrulandı.
```

---

## 6. Kod Kalitesi, Mantık, Akış ve Algoritmalar (Somut Bulgular)

### Kontrol Akışı ve Mantık Hataları
- **`cmdKick` döngüsünde bayat yetki varsayımı (`es` — `es03_CmdOperator.cpp:96-114`):** Operatör yetkisi döngüye girmeden bir kez kontrol ediliyor; operatör ilk hedefte kendini attığında sonraki iterasyonlar yetkisiz çalışmaya devam ediyor (**B-07**).
- **`execute` içinde ters sıralanmış kayıt kapısı (`rak` — `rak04_Server_execute.cpp:75-86`):** `isChannelCommand` kontrolünün `c.registered == false` kontrolünden önce gelmesi, kayıt öncesi bilinmeyen komutların hata üretmeden yutulmasına yol açıyor (**B-08**).
- **`handleKnownClientEvent` içinde yanlış hedefi cezalandıran `catch` (`rak` — `rak03_Server_handlePoll.cpp:34-38`):** Kanal yayını sırasında başka bir alıcının `outbuf`'u `std::bad_alloc` fırlattığında `catch` bloğu alıcıyı değil o an komutu gönderen `*client` nesnesini düşürüyor ve `catch` içinden korumasız `queue()` çağırıyor (**B-01**).
- **`applyModeKey` içinde koşulsuz parametre tüketimi (`es` — `es03_CmdOperator.cpp:237-241`):** `-k` bayrağı kendisinden sonraki bayrakların parametre gereksinimini hesaba katmadan `paramIndex` artırıyor (**B-03**).

### Algoritma ve Veri Yapısı Seçimi
- **Parçalı satır okumada tekrarlı kopyalama ve kaydırma (`rak` — `rak03_Server_poll_utils.cpp:64-83`):** `processIncomingLines`, `\n` henüz gelmemiş her parçalı pakette `inbuf` içeriğini karakter karakter `line` içine kopyalayıp döngü sonunda çöpe atıyor; çok satırlı tek `recv()` paketlerinde ise her satırda `client.inbuf.erase(0, index + 1)` çağırarak kalan tamponu bellekte baştan kaydırıyor (`std::string::find('\n')` ve tek seferlik `erase` ile `O(B)` yapılabilir).
- **Her mesajda `O(N * L)` istemci araması ve geçici `std::string` tahsisi (`es` — `es00_CmdAuth.cpp:69-83`):** `_clients` yalnızca `fd` anahtarıyla tutulduğu için her `PRIVMSG`, `INVITE`, `KICK`, `MODE +/-o` ve `NICK` çağrısında tüm istemciler doğrusal taranıyor ve her istemci için `toLower(clientIter->second->nick)` ile yeni bir `std::string` kopyalanıyor.

### Kontrol Akışı (Flow) ve Katman Kopuklukları
- **Şişkin `Server` sınıfı ve sızan iç türler (`rak` / `es` — `rak01_Server.hpp:24-122`):** Ağ katmanı, satır çerçeveleme, komut yönlendirme, kimlik doğrulama, kanal yaşam döngüsü ve operatör modlarını kapsayan ~35 metot tek bir `Server` sınıfında toplanmış; yalnızca `es03_CmdOperator.cpp` içinde kullanılan `ModeChange` yapısı ise genel `rak01_Server.hpp` başlığına açılmış.
- **`Channel` kapsüllemesinin delinmesi (`es` — `es01_Channel.hpp:17-25`):** Tüm veri üyeleri (`members`, `operators`, `invited`, `key`, `limit`, `inviteOnly`, `topicRestricted`) `public` bırakılmış; çağıran kodlar bir yandan `channel->has()` / `channel->remove()` metotlarını kullanırken diğer yandan `channel->members.size()`, `channel->key.clear()`, `channel->limit = 0` ile doğrudan alanlara müdahale ediyor.

### Tekrarlayan Kod (DRY İhlalleri) ve Senkronizasyon Riskleri
- **İki ayrı yerde tutulan kanal komut listesi (`rak` — `rak04_Server_execute_utils.cpp:17-24` ve `rak04_Server_execute.cpp:21-41`):** 9 kanal komutu hem `isChannelCommand()` hem `dispatchChannelCommand()` içinde ayrı ayrı yazılmış. Oysa hemen altındaki `dispatchRegistrationCommand()` `bool` dönerek tek listede hem kontrol hem çalıştırma yapıyor; eval sırasında yeni bir komut eklenirse iki listenin senkronunun bozulma riski yüksek.
- **Kopyala-yapıştır yardımcı fonksiyonlar (`rak` / `es`):**
  - `toUpper`: `rak04_Server_execute_utils.cpp:4-15` (`rak`) ve `es00_CmdAuth.cpp:7-18` (`es`) içinde birebir kopya.
  - `toLower`: `es00_CmdAuth.cpp:20-31` (`es`) ve `es02_CmdChannel.cpp:6-17` (`es`) içinde birebir kopya.
  - `splitList`: `es02_CmdChannel.cpp:19-35` (`es`) ve `es03_CmdOperator.cpp:8-24` (`es`) içinde birebir kopya.

### Okunabilirlik ve Hijyen
- **Var olmayan dosya ve fonksiyonlara atıf yapan bayat yorumlar (`rak`):**
  - `rak01_Server.hpp:68`: `// shared server utilities (rak05_utils.cpp)` — böyle bir dosya yok.
  - `rak02_Client.cpp:23`: `writeClient()` fonksiyonuna atıf yapıyor — gerçek fonksiyon `sendCallSendBuffer()`.
  - `xREADME.md:19-20`: Artık mevcut olmayan `rak03_Execute.cpp`, `rak04_Session.cpp`, `reply` ve `quit` isimlerini anlatıyor.
- **Teknik olarak hatalı yorum (`rak` — `rak00_main.cpp:71`):** `//tcp stores ip data in 16 bit` — 16 bit olan IP verisi değil TCP port numarasıdır (savunmada gereksiz soru çeker).
- **Şaka / gayriciddi yorumlar (`rak`):**
  - `rak01_Server.hpp:50`: `//orthodox antitheft`
  - `rak02_Server_run.cpp:35`: `//what the heck of a function name is this`
  - `rak03_Server_handlePoll.cpp:41`: `///server socket  understanding and accepting ourselves in a IRC way #lovewins`
  - `rak00_main.cpp:21`: `} //9 is inevitable death`
- **Yanıltıcı değişken ve fonksiyon isimleri (`rak`):**
  - `rak01_Server.cpp:12,21`: `int willtcptimewait = 1;` (`SO_REUSEADDR` `TIME_WAIT` başlatmaz, `TIME_WAIT`'teki portun yeniden bağlanmasına izin verir; `reuseAddr` olmalı).
  - `rak03_Server_poll_utils.cpp:19`: `disconnectClient` içinde bildirim gidecek akran kümesi `ClientSet client;` (tekil `client`) olarak adlandırılmış (`peers` olmalı).
  - `rak01_Server.hpp:21` ve `rak03_Server_poll_utils.cpp:44,93`: FIFO kuyruğu olmayan vektör için `PollFdQueue`, okuma/yazma sarmalayıcıları için `recvCallReceiveBuffer` / `sendCallSendBuffer` isimleri kafa karıştırıyor.
