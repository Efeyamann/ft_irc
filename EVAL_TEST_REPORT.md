# `ft_irc` Değerlendirme (Evalsheet & Subject) Test Raporu

**Test Tarihi:** 2026-12-03  
**Test Edilen Proje:** `/home/rakman/Codes/ft_irc` (`ircserv`)  
**Referanslar:** `en.subject.pdf`, `evalsheet.txt`, RFC 1459 / RFC 2812  
**Genel Değerlendirme:** Proje tüm zorunlu **42 Subject** ve **Evalsheet** kriterlerini **0 kritik hata (FAIL)**, **0 bellek sızıntısı** ve **0 açık FD** ile geçmektedir. Dikkate alınması gereken 4 adet düşük/orta öncelikli gözlem (**WARN**) aşağıda detaylandırılmıştır.

---

## 1. Genel Özet Tablosu

| Aşama | Açıklama | Toplam Test | PASS | FAIL | WARN |
| :--- | :--- | :---: | :---: | :---: | :---: |
| **Aşama 1** | Derleme, Makefile ve Statik Kod Kontrolü | 6 | 5 | 0 | 1 |
| **Aşama 2** | Argüman ve Başlatma Testleri | 5 | 5 | 0 | 0 |
| **Aşama 3** | Kayıt (Registration) ve Kimlik Doğrulama | 8 | 7 | 0 | 1 |
| **Aşama 4** | Ağ, Non-Blocking I/O ve Parçalı Veri | 6 | 6 | 0 | 0 |
| **Aşama 5** | Kanal İşlemleri ve Mesajlaşma | 8 | 7 | 0 | 1 |
| **Aşama 6** | Operatör Komutları ve Kanal Modları (`MODE`) | 9 | 8 | 0 | 1 |
| **Aşama 7** | Bellek ve File Descriptor Sızıntısı (Valgrind) | 4 | 4 | 0 | 0 |
| **TOPLAM** | **Tüm Aşamalar** | **46** | **42** | **0** | **4** |

---

## 2. Kritik Hatalar (Eval'den Bırakabilecek Sorunlar)

**Kritik (FAIL) hata tespit edilmedi.** Sunucu hiçbir senaryoda çökmedi (`segfault`, `SIGPIPE`, unhandled exception yok), bellek veya FD sızdırmadı ve tüm temel/operatör komutlarını RFC'ye uygun şekilde çalıştırdı.

Bununla birlikte **savunma (defense) sırasında değerlendiricinin sorabileceği 4 uyarı (WARN)** noktası öncelik sırasıyla şunlardır:

1. **[WARN — Evalsheet Basic Checks] `EMFILE` yedek FD mekanizmasında ikinci `accept()` çağrısı (`src/Server_handlePoll.cpp:52-63`)**
   - `pullFromAcceptQueue()` içinde ilk `accept()` `< 0` dönerse `_reserveFd` kapatılıp `poll()`'a dönmeden hemen ikinci bir `accept()` çağrısı yapılmaktadır (`line 59`). Ayrıca `handleKnownClientEvent()` (`src/Server_handlePoll.cpp:23-30`) `POLLHUP | POLLERR | POLLNVAL` revents geldiğinde `POLLIN` olmasa da `recv()` çağırıp `<= 0` sonucuyla bağlantıyı kapatmaktadır.
   - *Etki:* Normal çalışma altında ikinci `accept()` yalnızca FD limiti (`EMFILE`) dolduğunda tetiklenir ve sunucunun `POLLIN` busy-loop'a girmesini önlemek için tasarlanmıştır. Ancak evalsheet maddesi (*"poll() is called every time before each accept, read/recv, write/send"*) çok katı yorumlanırsa savunmada bu tasarımın amacı açıklanmalıdır.
2. **[WARN — Aşama 3] `USER -> NICK -> PASS` ve `NICK -> USER -> PASS` kayıt sırası (`src/CmdAuth.cpp:81-91`)**
   - `PASS` komutu `NICK` ve `USER`'ın her ikisinden sonra gönderilirse, `tryRegister()` ikinci komut (`NICK` veya `USER`) geldiği anda `passOk == false` görerek `464 :Password incorrect` + `ERROR :Closing link (password required)` ile bağlantıyı kapatır.
   - *Etki:* RFC 1459 / 2812 `PASS`'ın `NICK`/`USER` kombinasyonundan önce gönderilmesini şart koştuğu için bu davranış RFC uyumludur (`PASS->NICK->USER`, `PASS->USER->NICK`, `NICK->PASS->USER`, `USER->PASS->NICK` sıralarının tamamı çalışmaktadır).
3. **[WARN — Aşama 6] Geçersiz `MODE +l` / `+k` parametrelerinin sessizce yok sayılması (`src/CmdMode.cpp:70-74, 104-108`)**
   - `MODE #ch +l abc`, `MODE #ch +l -5`, `MODE #ch +l 0` gibi geçersiz limitlerde sunucu çökmüyor ve mevcut limiti bozmuyor, ancak istemciye herhangi bir numeric hata kodu göndermeden sessiz kalıyor.
4. **[WARN — Aşama 5] Yalnızca boşluk içeren `PRIVMSG` (`PRIVMSG #kanal :   `) (`src/CmdChannel.cpp:235`)**
   - Boş mesaj (`PRIVMSG #kanal :`) `412 ERR_NOTEXTTOSEND` ile reddedilirken, yalnızca boşluk karakterlerinden oluşan trailing mesajlar kanala iletilmektedir.

*(Bilgi notu — Aşama 4.3 `SIGSTOP` flood):* `Client.cpp:4` içinde `MAX_OUTBUF = 65536` (64 KB) sınırı vardır. Orta ve büyük flood'larda (100 mesaj ve 5000 mesaj / ~1.5 MB) çekirdek soket tamponu + kullanıcı tamponu sayesinde tüm mesajlar kayıpsız birikip `SIGCONT` sonrası teslim edilmektedir. Ancak çok aşırı flood (~13.5 MB) ile hem çekirdek tamponu hem 64 KB `outbuf` dolduğunda sunucu OOM/bloklanma yerine yavaş istemciyi `QUIT :SendQ exceeded` ile düşürmektedir.

---

## 3. Detaylı Test Sonuçları

### Aşama 1: Derleme, Makefile ve Statik Kod Kontrolü

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 1.1 | `make`, `make clean`, `make fclean`, `make re` | **PASS** | Tüm kurallar hatasız çalışmalı, `clean` yalnızca `.o`/`obj` silmeli, `fclean` binary'yi de silmeli, `re` sıfırdan derlemeli. | Tüm kurallar `rc=0` ile tamamlandı. `clean` sonrası `obj` silindi ve `ircserv` kaldı; `fclean` sonrası her ikisi de silindi; `re` temiz şekilde `ircserv` üretti. |
| 1.2 | İkinci `make` çalıştırmasında relink olmaması | **PASS** | Değişiklik yokken `make` tekrar çalıştırıldığında `ircserv` yeniden linklenmemeli. | 1. ve 2. `make` sonrası `stat -c '%Y %n' ircserv` zaman damgası değişmedi (`1796300103`), çıktı: `make: Nothing to be done for 'all'.` |
| 1.3 | Derleme bayrakları (`-Wall -Wextra -Werror -std=c++98`) | **PASS** | Tüm `.cpp` dosyaları `-Wall -Wextra -Werror -std=c++98` ile derlenmeli. | `make -n` doğrulandı: `c++ -c -Wall -Wextra -Werror -std=c++98 -I./include -MMD -MP src/<file>.cpp -o obj/<file>.o`. |
| 1.4 | Binary adı | **PASS** | Zorunlu çalıştırılabilir dosyanın adı `ircserv` olmalı. | `./ircserv` oluşturuldu (bonus hedefi ayrı `ircbot` binary'si üretmektedir). |
| 1.5 | Yasaklı/riskli API ve I/O mimarisi (`fork`, `poll`, `fcntl`, `errno`) | **WARN** | `fork()` olmamalı; tek `poll()` döngüsü; yalnızca `fcntl(fd, F_SETFL, O_NONBLOCK)`; `accept`/`recv`/`send` sonrası `errno` ile aksiyon alınmamalı. | `fork`/`vfork`/`pthread`/`std::thread` yok. `ircserv` içinde tek `poll()` (`src/Server_run.cpp:65`). `fcntl` yalnızca `fcntl(fd, F_SETFL, O_NONBLOCK)` (`src/Server.cpp:30`, `src/Server_handlePoll.cpp:66`). `ircserv`'de `errno` kullanımı yok. **Uyarı:** `src/Server_handlePoll.cpp:59`'da `EMFILE` yedek FD boşaltması için ikinci bir `accept()` çağrısı mevcuttur. |
| 1.6 | `SIGPIPE` koruması | **PASS** | `SIGPIPE` sunucuyu çökertmemeli (`SIG_IGN` veya `MSG_NOSIGNAL`). | `src/main.cpp:26`: `std::signal(SIGPIPE, SIG_IGN);` (bonus bot için de `src/BotStarter.cpp:104`). |

---

### Aşama 2: Argüman ve Başlatma Testleri

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 2.1 | Argümansız, eksik veya fazla argüman | **PASS** | Hata mesajı yazıp çökmeden sıfırdan farklı kodla çıkmalı. | `./ircserv`, `./ircserv 6667`, `./ircserv 6667 pass extra` -> hepsi `rc=1`, `stderr='Usage: ./ircserv <port> <password>'`. |
| 2.2 | Geçersiz portlar (`0`, `-1`, `65536`, `abc`, `99999`, `6667a`, `+6667`) | **PASS** | Geçersiz portlar reddedilmeli (`1..65535`). | Tümü `rc=1`, `stderr='Error: port must be a number between 1 and 65535'`. |
| 2.3 | Boş veya boşluk içeren şifre (`""`, `"my pass"`, `"   "`) | **PASS** | Boş/geçersiz şifre reddedilmeli. | Tümü `rc=1`, `stderr='Error: password must be non-empty and contain no whitespace'`. |
| 2.4 | Halihazırda kullanımda olan portla ikinci `ircserv` | **PASS** | `bind` hatası verip düzgün kapanmalı, ilk sunucu etkilenmemeli. | 2. sunucu: `rc=1`, `stderr='Error: bind failed'`. 1. sunucu çalışmaya devam etti ve `SIGINT` ile `rc=0` kapandı. |
| 2.5 | Tüm ağ arayüzlerinde dinleme (`INADDR_ANY`) ve `SIGINT` | **PASS** | Sunucu `0.0.0.0:<port>` üzerinde dinlemeli ve `SIGINT` ile temiz çıkmalı. | `ss -tlnp`: `LISTEN 0 4096 0.0.0.0:16675 0.0.0.0:*`; `SIGINT` sonrası `stdout='Listening on port ...\nServer stopped'`, `rc=0`. |

---

### Aşama 3: Kayıt (Registration) ve Kimlik Doğrulama

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 3.1 | Yanlış `PASS` ile giriş denemesi | **PASS** | `464 ERR_PASSWDMISMATCH` dönüp bağlantı reddedilmeli. | `:ircserv 464 * :Password incorrect\r\nERROR :Closing link (password incorrect)\r\n` ve soket kapandı (`closed=True`). |
| 3.2 | Kayıt olmadan `JOIN` / `PRIVMSG` (ve sadece `NICK` sonrası `JOIN`) | **PASS** | `451 ERR_NOTREGISTERED` dönmeli. | `:ircserv 451 * :You have not registered\r\n` (iki kez) ve `NICK tempuser` sonrası `:ircserv 451 tempuser :You have not registered\r\n`. |
| 3.3 | `PASS` olmadan `NICK` + `USER` gönderme | **PASS** | Şifre doğrulaması olmadan kayıt olmamalı, reddedilmeli. | `:ircserv 464 nopass :Password incorrect\r\nERROR :Closing link (password required)\r\n` ve soket kapandı (`closed=True`). |
| 3.4 | Farklı sıralarla kayıt (`PASS`, `NICK`, `USER` permütasyonları) | **WARN** | Geçerli `PASS`/`NICK`/`USER` kombinasyonları kayıt olabilmeli. | `PASS->NICK->USER`, `PASS->USER->NICK`, `NICK->PASS->USER`, `USER->PASS->NICK` -> **PASS** (`001` döndü). Ancak `USER->NICK->PASS` ve `NICK->USER->PASS` -> `464 :Password incorrect` ile bağlantı kapandı. |
| 3.5 | Kayıt tamamlanınca `001 RPL_WELCOME` ve tekrar kayıt engeli | **PASS** | `001` numeric dönmeli; kayıtlıyken tekrar `PASS`/`USER` `462` dönmeli. | `001`, `002`, `003`, `004`, `422` döndü. Tekrar `PASS` ve `USER` gönderiminde `:ircserv 462 Bob :You may not reregister\r\n` döndü. |
| 3.6 | Aynı `NICK` ile ikinci istemci (birebir ve büyük/küçük harf duyarsız) | **PASS** | `433 ERR_NICKNAMEINUSE` dönmeli; kayıtlı kullanıcı da alınmış nick'e geçememeli. | `Alice` kayıtlıyken `NICK Alice` -> `433 * Alice`, `NICK alice` -> `433 * alice`; kayıtlı `Bob` -> `NICK Alice` -> `433 Bob Alice`. |
| 3.7 | Geçersiz karakterli veya boş `NICK` | **PASS** | Boş nick için `431`, geçersiz karakter/uzunluk için `432` dönmeli. | `NICK` ve `NICK :` -> `431`; `123abc`, `#chan`, `bad!nick`, 31 karakterli nick -> `432`. |
| 3.8 | Kayıtlı istemcinin `NICK` değiştirmesi ve kanal duyurusu | **PASS** | Kendine ve ortak kanal üyelerine `NICK` bildirimi (birden çok ortak kanalda tekil) gitmeli, eski nick boşa çıkmalı. | `#c1,#c2` ortak kanallarında `Alice` -> `NICK AliceNew`: hem `Alice` hem `Bob` tam 1 kez `:Alice!alice@127.0.0.1 NICK :AliceNew\r\n` aldı. 3. istemci eski `Alice` nick'i ile `001` alarak kayıt olabildi. |

**3.4 (`WARN`) Yeniden Üretim Adımları:**
```bash
./ircserv 16670 secret123 &
printf 'USER ord5 0 * :Ord Five\r\nNICK ord5\r\nPASS secret123\r\n' | nc -w 1 127.0.0.1 16670
# Gözlemlenen: :ircserv 464 ord5 :Password incorrect / ERROR :Closing link (password required)
# Neden: src/CmdAuth.cpp:81 tryRegister(), nick ve user dolu olur olmaz passOk kontrolü yapıp bağlantıyı kesiyor.
```

---

### Aşama 4: Ağ, Non-Blocking I/O ve Parçalı Veri (Evalsheet Kritik Maddeleri)

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 4.1 | Parçalı komutlar (Partial Data) ve eşzamanlı bloklanmama | **PASS** | `PA`/`SS `, `NI`/`CK`, `PRIVMSG #part :hel` + gecikme + `lo world\r\n` tamponlanıp doğru işlenmeli; bu sırada diğer istemci bloklanmamalı. | Parçalı kayıt `001` döndü. Yarım `PRIVMSG` beklerken 2. istemci `PING` -> `PONG` yanıtını gecikmesiz aldı; kalan parça tamamlanınca `:partuser!p@127.0.0.1 PRIVMSG #part :hello world` iletildi. |
| 4.2 | Yarım komut gönderip aniden bağlantıyı kesen istemci | **PASS** | Sunucu bozuk duruma düşmemeli veya bloklanmamalı. | `PASS secret123\r\nNI` gönderip hemen soketi kapatan istemciden sonra sunucu sağlıklı çalışmaya devam etti. |
| 4.3 | Tek pakette çoklu komut ve `nc` (`\n`-only) uyumluluğu | **PASS** | Tek `send()` içindeki `PASS`/`NICK`/`USER`/`JOIN` sırayla işlenmeli; `nc` ile bağlantı ve komutlar çalışmalı. | Tek pakette `001`, `JOIN #test`, `353`, `366` tamamı alındı. `nc -w 1 127.0.0.1 <port>` (yalnızca `\n`) ile `001` ve `PONG` alındı. |
| 4.4 | Askıda kalan istemci (`SIGSTOP`) + flood testi | **PASS** | Askıdaki istemciye mesaj yağdırılırken diğer istemci bloklanmamalı; `SIGCONT` sonrası biriken mesajlar normal işlenmeli. | **Test A (100 mesaj):** `SIGSTOP` sırasında `obs` `PING` yanıtı aldı, `SIGCONT` sonrası 100/100 mesaj sıralı alındı (`MSG_000`..`MSG_099`). **Test B (5000 mesaj / ~1.5 MB):** `SIGCONT` sonrası 5000/5000 mesaj alındı (`EOF=False`). **Test C (Aşırı 13.5 MB flood):** Flood ortasında `obs` gerçek `PING` RTT `0.09ms`; çekirdek + 64 KB `MAX_OUTBUF` dolunca sunucu bloklanmadan `:stopslow!... QUIT :SendQ exceeded` ile yavaş istemciyi temizledi. |
| 4.5 | Ani kopma (`FIN` ve `SO_LINGER` `TCP RST` / `SIGPIPE`) | **PASS** | Sunucu çökmemeli (`SIGPIPE` yok), istemci kanallardan silinmeli ve diğer üyelere `QUIT` bildirilmeli. | Hem `FIN` hem yazma anında `RST` için watcher `:finuser!... QUIT :Connection closed` ve `:rstuser!... QUIT :Connection closed` aldı; sunucu `PING`->`PONG` yanıtıyla ayakta kaldı. |
| 4.6 | Çoklu eşzamanlı istemci (20 istemci) | **PASS** | 20 istemci aynı anda bağlanıp `#crowd` kanalında mesajlaşabilmeli ve temiz çıkabilmeli. | 20/20 istemci kayıt oldu, her biri diğer 19 istemciden 19 mesaj aldı (`min=19, max=19, all_19=True`), temiz `QUIT` sonrası sunucu ayakta kaldı. |

---

### Aşama 5: Kanal İşlemleri ve Mesajlaşma

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 5.1 | `JOIN #kanal` (ilk kullanıcı `@` op, `353`, `366`, geçersiz adlar) | **PASS** | İlk katılan `@` operatör olmalı; `JOIN`, `353`, `366` dönmeli; geçersiz ad `403`, parametresiz `461`, kanal adları büyük/küçük harf duyarsız olmalı. | `u1` `JOIN #kanal` -> `JOIN`, `353 u1 = #kanal :@u1`, `366`. `u2` `JOIN #KaNaL` -> `#kanal`'a katıldı (`353`: `@u1 u2`). `JOIN invalid` / `JOIN #` -> `403`, `JOIN` -> `461`. |
| 5.2 | `PRIVMSG #kanal :mesaj` | **PASS** | Diğer kanal üyelerine gitmeli, gönderene geri dönmemeli, kanal dışındakilere gitmemeli. | `u1` echo: `''`, `u2` (üye): `:u1!u1@127.0.0.1 PRIVMSG #kanal :hello channel`, `u3` (üye değil): `''`. |
| 5.3 | `PRIVMSG <nick> :mesaj` | **PASS** | Hedef kullanıcıya gitmeli; olmayan nick için `401 ERR_NOSUCHNICK` dönmeli. | `PRIVMSG u3 :secret pm` -> yalnızca `u3` aldı (`u2` almadı). `PRIVMSG ghostnick :hello?` -> `:ircserv 401 u1 ghostnick :No such nick/channel`. |
| 5.4 | Kanalda olmayan kullanıcının `PRIVMSG` / `PART` denemesi | **PASS** | Kanalda değilse `PRIVMSG` -> `404`, `PART` -> `442`; olmayan kanal -> `403`. | `PRIVMSG #kanal` -> `404`; `PART #kanal` -> `442`; `#noexist` için her ikisi de `403`. |
| 5.5 | `PART #kanal :sebep` | **PASS** | Ayrılma bildirimi tüm üyelere gitmeli, ayrılan kişi yeni mesajları almamalı. | Hem `u2` hem `u1` `:u2!u2@127.0.0.1 PART #kanal :going home` aldı; sonraki kanal mesajı `u2`'ye gitmedi. |
| 5.6 | `QUIT :sebep` | **PASS** | Bağlı olduğu tüm kanallardaki üyelere (ortak üyelere tekil) bildirilmeli. | `u1` (`#chA`, `#chB`) `QUIT :see you later` -> `u1`'e `ERROR :Closing link (see you later)`; hem `#chA` hem `#chB`'de olan `u2` tam 1 kez, `#chB`'deki `u3` 1 kez `:u1!u1@127.0.0.1 QUIT :Quit: see you later` aldı. |
| 5.7 | `PING` / `PONG` yanıtı | **PASS** | `PING :<token>` -> `PONG`, parametresiz `PING` -> `409`, `PONG` sessiz kabul. | `PING :my_token_42` -> `:ircserv PONG ircserv :my_token_42`; `PING` -> `409 u2 :No origin specified`; `PONG` -> sessiz. |
| 5.8 | Uzun mesajlar (>512 byte) ve boş/yalnızca boşluk mesajlar | **WARN** | >512 byte güvenle reddedilmeli (crash yok); boş mesajlar `411`/`412` dönmeli; boş satırlar yok sayılmalı. | 600 byte satır -> `:ircserv 417 u2 :Input line was too long` (sonrasında `PING` çalıştı). Tam 510 byte + `\r\n` (512 byte) kabul edilip iletildi. `PRIVMSG` -> `411`, `PRIVMSG #chB` / `PRIVMSG #chB :` -> `412`. Boş ve `   ` satırları yok sayıldı. **Uyarı:** `PRIVMSG #chB :   ` kanala iletildi. |

**5.8 (`WARN`) Yeniden Üretim Adımları:**
```text
# Kayıtlı ve #chB kanalında olan iki istemciyle:
> PRIVMSG #chB :   \r\n
# Diğer istemcinin aldığı:
< :u2!u2@127.0.0.1 PRIVMSG #chB :   \r\n
```

---

### Aşama 6: Operatör Komutları ve Kanal Modları (`MODE`)

| # | Test Maddesi | Durum | Beklenen Davranış | Gözlemlenen Çıktı |
| :---: | :--- | :---: | :--- | :--- |
| 6.1 | `KICK` | **PASS** | Op atabilmeli, normal kullanıcı `482`, kanal dışı `442`, kanalda olmayan hedef `441`, eksik param `461`. | Normal->Op: `482`; Non-member: `442`; Op->outsider: `441`; eksik param: `461`; Op->norm: her ikisine `KICK #optest normuser :behave` gitti ve `normuser`'ın sonraki `PRIVMSG`'ı `404` döndü. |
| 6.2 | `INVITE` | **PASS** | Op davet -> `341` + hedefe `INVITE`; `+i` kanalda normal -> `482`; zaten kanalda -> `443`; olmayan nick -> `401`. | `+i` normal `INVITE` -> `482`; zaten üye -> `443`; olmayan nick -> `401`; Op daveti -> Op'a `341 opuser outsider #optest`, hedefe `:opuser!... INVITE outsider :#optest`. |
| 6.3 | `TOPIC` | **PASS** | Boşken `331`, doluyken `332`, değiştirme/silme tüm üyelere yayın, üye olmayana `442`. | Boş sorgu -> `331`; topic ayarlama -> tüm üyelere `TOPIC` yayını + sorguda `332` + yeni katılana `332`; `TOPIC #optest :` ile silindi ve sonraki sorgu `331` döndü; üye olmayan -> `442`. |
| 6.4 | `MODE +i / -i` | **PASS** | `+i` açıkken davetsiz giriş `473`, davetli giriş OK (tek kullanımlık), `-i` sonrası davetsiz giriş OK. | `+i` davetsiz `JOIN` -> `473`; `INVITE` sonrası `JOIN` -> OK; `PART` edip tekrar `JOIN` (davetsiz) -> `473` (davet tüketildi); `-i` sonrası `JOIN` -> OK. |
| 6.5 | `MODE +t / -t` | **PASS** | `+t` açıkken sadece Op topic değiştirebilmeli (normal -> `482`), `-t` iken normal kullanıcı da değiştirebilmeli. | Varsayılan (`-t`) normal topic -> OK; `+t` sonrası normal -> `482`, Op -> OK; `-t` sonrası normal -> OK. |
| 6.6 | `MODE +k <key> / -k` | **PASS** | Şifresiz/yanlış şifre `475`, doğru şifre OK, `-k` sonrası şifresiz OK. | `MODE +k pass42` sonrası şifresiz ve yanlış şifre -> `475`; `JOIN #optest pass42` -> OK; `MODE -k` sonrası şifresiz `JOIN` -> OK. |
| 6.7 | `MODE +o <nick> / -o <nick>` | **PASS** | Operatörlük verme ve geri alma anında etkili olmalı; kanalda olmayan hedef `441`. | `+o` öncesi normal `MODE +i` -> `482`; `+o` sonrası normal `MODE +t` -> OK; `-o` sonrası normal `MODE -t` -> `482`; `+o outsider` -> `441`. |
| 6.8 | `MODE +l <limit> / -l` | **PASS** | Limit doluyken `471`, biri çıkınca veya `-l` sonrası giriş OK. | `MODE +l 2` (2 üye varken) 3. kullanıcı `JOIN` -> `471`; 2. kullanıcı `PART` sonrası 3. kullanıcı `JOIN` -> OK; `MODE -l` sonrası tekrar giriş -> OK. |
| 6.9 | Bilinmeyen mode, eksik/geçersiz parametre, birleşik mode | **WARN** | Crash olmamalı; `+z` -> `472`, parametresiz `+k`/`+l`/`+o` -> `461`, geçersiz parametrelerde kararlı kalmalı. | `+z` -> `472`; parametresiz `+k`/`+l`/`+o` -> `461`; birleşik `MODE #optest +iktl key99 10` -> `+iktl key99 10` uygulandı; `MODE #optest` sorgusunda üye `+itkl key99 10`, üye olmayan `+itkl * 10` gördü. **Uyarı:** `+l abc`, `+l -5`, `+l 0` crash yapmadı fakat sessizce yok sayıldı (hata yanıtı yok). |

**6.9 (`WARN`) Yeniden Üretim Adımları:**
```text
# Kanal operatörü olarak:
> MODE #optest +l abc\r\n
> MODE #optest +l -5\r\n
> MODE #optest +l 0\r\n
# Gözlemlenen: Sunucu yanıt döndürmüyor (boş yanıt), mevcut limit değişmiyor ve crash olmuyor.
# Kaynak: src/CmdMode.cpp:104-108 (parsePositiveLimit false döndüğünde replyToUser çağrılmadan return false).
```

---

## 4. Valgrind & FD Özeti

**Çalıştırılan Komut:**
```bash
valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./ircserv 16674 valpass
```

**Uygulanan Senaryo:**
- Yanlış şifre ile reddedilen bağlantı
- Yarım komut gönderip aniden kapanan istemci
- Çoklu kayıtlı istemci, kanal oluşturma, `TOPIC`, `MODE +itkl` / `-itkl`, `INVITE`, `PRIVMSG` (kanal + özel), `MODE +o`/`-o`, `KICK`
- `SIGSTOP` ile dondurulmuş istemciye 50 mesajlık flood ve `SIGCONT` ile geri alma
- `SO_LINGER` ile `TCP RST` ani kopma + normal `QUIT`
- Aktif bir istemci ve aktif bir kanal hâlâ açıkken sunucuya `SIGINT` gönderilerek `Server::~Server()` temizliğinin doğrulanması

**Ham Valgrind Çıktısı:**
```text
==837606== Memcheck, a memory error detector
==837606== Using Valgrind-3.18.1 and LibVEX; rerun with -h for copyright info
==837606== Command: ./ircserv 16674 valpass
==837606==
==837606== FILE DESCRIPTORS: 3 open (3 std) at exit.
==837606==
==837606== HEAP SUMMARY:
==837606==     in use at exit: 0 bytes in 0 blocks
==837606==   total heap usage: 1,885 allocs, 1,885 frees, 182,408 bytes allocated
==837606==
==837606== All heap blocks were freed -- no leaks are possible
==837606==
==837606== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)
```

| Metrik | Sonuç | Durum |
| :--- | :--- | :---: |
| **Definitely lost** | `0 bytes in 0 blocks` | **PASS** |
| **Indirectly lost** | `0 bytes in 0 blocks` | **PASS** |
| **Possibly lost** | `0 bytes in 0 blocks` | **PASS** |
| **Still reachable** | `0 bytes in 0 blocks` | **PASS** |
| **Memory Errors** | `0 errors from 0 contexts` | **PASS** |
| **Açık File Descriptor** | `3 open (3 std)` (stdin/stdout/stderr dışında **0 sızıntı**) | **PASS** |
| **Çıkış Kodu (`SIGINT`)** | `0` | **PASS** |
