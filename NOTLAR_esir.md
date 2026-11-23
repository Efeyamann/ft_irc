# ft_irc — Esir Bölüm Notları (`es00_` – `es03_`)

Bu belge, `ft_irc` projesinin **IRC komut işleyicileri (kayıt, kanal, mesajlaşma, operatör komutları ve kanal modları) ile `Channel` veri modelini** kapsayan Esir bölümünü (`es00_*` – `es03_*`) uçtan uca ve modüler yapısıyla anlatır.

---

## 1. Dosya Haritası (Çalışma Akışı Sırasıyla)

| Sıra | Dosya | Sorumluluk |
| :---: | :--- | :--- |
| `00` | `es00_CmdAuth.cpp` | Bağlantı & kimlik doğrulama komutları: `PASS`, `NICK`, `USER`, `CAP`, `PING`, `PONG`, `QUIT` |
| `01` | `es01_Channel.hpp` / `es01_Channel.cpp` | `Channel` sınıfı: üye/operatör/davetli kümeleri, mod bayrakları (`i/t/k/l`), `broadcast`, `namesList`, `modeString` |
| `02` | `es02_CmdChannel.cpp` | Kanal yaşam döngüsü ve mesajlaşma: `findChannel`, `createChannel`, `deleteIfEmpty`, `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO` |
| `03` | `es03_CmdOperator.cpp` | Operatör moderasyon ve mod komutları: `KICK`, `INVITE`, `TOPIC`, `MODE` (`+i/-i`, `+t/-t`, `+k/-k`, `+o/-o`, `+l/-l`) |

---

## 2. Komut Yürütme Hattı (Execution Pipeline)

`rak03_Execute.cpp` içindeki `Server::execute(c, line)` gelen satırı `parseLine` ile `(cmd, params)` ikilisine ayırdıktan sonra kontrol Esir'in komut işleyicilerine geçer:

```mermaid
flowchart TD
    A["rak03_Execute.cpp: Server::execute(c, line)"] --> B{"Kayıt/Bağlantı komutu mu?"}
    B -->|"PASS / NICK / USER / CAP / PING / PONG / QUIT"| C["es00_CmdAuth.cpp"]
    C -->|"PASS + NICK + USER"| D["rak04_Session.cpp: tryRegister(c) -> 001..004"]
    C -->|"Hatalı PASS / QUIT"| E["rak04_Session.cpp: quit(c, reason)"]
    B -->|"Hayır: Kayıtlı + Kanal Komutu"| F["dispatchChannelCommand(c, cmd, params)"]
    F -->|"JOIN / PART / PRIVMSG / NOTICE / WHO"| G["es02_CmdChannel.cpp"]
    F -->|"KICK / INVITE / TOPIC / MODE"| H["es03_CmdOperator.cpp"]
    G <--> I["es01_Channel.hpp/.cpp (Channel nesneleri)"]
    H <--> I
    G --> J["rak02_Client: c.queue() / rak04_Session: reply()"]
    H --> J
```

**Ortak Mimari Sözleşme (`rak_*` ile arayüz):**
- Hiçbir komut doğrudan `send()` çağırmaz; bütün yanıtlar `c.queue(...)`, `this->reply(...)` veya `ch->broadcast(...)` üzerinden ilgili istemcinin `outbuf` kuyruğuna eklenir.
- İstemci soketinin kapatılması ve `delete` edilmesi hiçbir komutta doğrudan yapılmaz; yalnızca `this->quit(c, reason)` ile `c.closing = true` işaretlenir, asıl temizlik `rak01_Server.cpp: removeClosedClients()` içinde yapılır.

---

## 3. Modül Modül Detaylı Akış ve Fonksiyonlar

### `es00_CmdAuth.cpp` — Kimlik Doğrulama ve Bağlantı Komutları
İstemci sunucuya bağlandığında ilk çalıştırdığı komutlar buradadır:
- **Nick doğrulama (`isSpecialNickChar`, `isValidNick`):** RFC 1459 kuralı — 1..30 karakter, ilk karakter harf veya `[]\`_^{|}`, sonraki karakterler harf/rakam/özel karakter veya `-` olabilir.
- **`Server::cmdPass(c, p)`:** Zaten kayıtlıysa `462`, parametre yoksa `461`. Şifre doğruysa `c.passOk = true`; yanlışsa `464` + `ERROR` kuyruklayıp `this->quit(c, "Bad password")` çağırır.
- **`Server::cmdNick(c, p)`:** Eksikse `431`, geçersizse `432`, başka aktif istemcide kullanılıyorsa (case-insensitive `findClient`) `433`.
  - Kayıt öncesi: `c.nick = p[0]` yapıp `this->tryRegister(c)` çağırır.
  - Kayıt sonrası: `this->broadcastNickChange(c, p[0])` ile istemcinin kendisine ve ortak kanal paylaştığı her üyeye `std::set<Client*>` sayesinde **yalnızca bir kez** `:eski!user@host NICK :yeni` mesajı kuyruklar, ardından `c.nick` güncellenir.
- **`Server::cmdUser(c, p)`:** Zaten kayıtlıysa `462`, `p.size() < 4` veya `p[0]` boşsa `461`. `c.user = p[0]`, `c.realname = p[3]` atayıp `this->tryRegister(c)` çağırır.
- **`Server::cmdCap(c, p)`:** `CAP LS` geldiğinde `:ircserv CAP * LS :` döner; `irssi` gibi modern IRC istemcilerinin capabilities müzakeresinde takılmadan kayda devam etmesini sağlar.
- **`Server::cmdPing(c, p)` / `cmdPong`:** Boş `PING` → `409`; token varsa `:ircserv PONG ircserv :<token>` döner. `PONG` sessizce kabul edilir.
- **`Server::cmdQuit(c, p)`:** Varsayılan veya verilen sebeple `ERROR :Closing link (...)` kuyruklayıp `this->quit(c, "Quit: ...")` başlatır.

---

### `es01_Channel.hpp` & `es01_Channel.cpp` — Kanal Veri Modeli
Her kanal `Server::_channels` içinde **küçük harfli kanal adı** anahtarıyla tutulan bir `Channel*` nesnesidir (kopyalanamaz: `private` copy constructor / `operator=`).

- **Alanlar:** `name` (orijinal büyük/küçük harfli ad), `topic`, `key` (`+k`), `limit` (`+l`, `0` = limitsiz), `inviteOnly` (`+i`), `topicRestricted` (`+t`), `members`, `operators`, `invited`.
- **Neden `std::set<Client*>`?**
  - Bir kullanıcı adını (`NICK`) değiştirdiğinde pointer değişmediği için kanal üyeliği, `@` operatörlüğü ve bekleyen davetleri hiçbir ek işlem gerekmeden otomatik korunur.
  - `count()` / `insert()` / `erase()` işlemleri $O(\log N)$ ve tekildir (aynı kullanıcı iki kez eklenemez).
- **Tek Sorumluluklu Metodlar:**
  - Sorgular: `has(c)`, `isOp(c)`, `isInvited(c)`, `isEmpty()`.
  - Durum güncellemeleri: `addMember(c)` (üye ekler ve tek kullanımlık `invited` kaydını tüketir), `remove(c)` (`members`, `operators`, `invited` kümelerinin üçünden de temizler), `invite(c)`, `grantOp(c)`, `revokeOp(c)`.
  - Çıktı üreticiler: `broadcast(msg, except)` (opsiyonel olarak göndericiyi hariç tutarak tüm üyelere `queue()` yapar), `namesList()` (`353` için `@op user1 user2` listesi), `modeString()` (`324` için `+itkl key 10` özeti).

---

### `es02_CmdChannel.cpp` — Kanal Yaşam Döngüsü ve Mesajlaşma
Büyük komutlar tek iş yapan yardımcı fonksiyonlara ayrılmıştır:
- **Yardımcılar:** `toLower`, `splitList` (virgülle ayrılmış çoklu kanal/hedef parçalama), `isValidChannelName` (`#` veya `&` ile başlar, 2..50 karakter, boşluk/virgül/`\a` içermez).
- **Kanal ömrü:**
  - `findChannel(name)` → küçük harfle `_channels` içinde arar.
  - `createChannel(creator, name)` → OOM-safe şekilde `new Channel(name)` oluşturur, `_channels[toLower(name)]` içine kaydeder ve oluşturan kullanıcıya `grantOp` ile ilk operatör yetkisini verir.
  - `deleteIfEmpty(ch)` → son üye ayrıldığında/atıldığında kanalı `_channels` haritasından silip `delete ch` ile belleği iade eder.
- **`JOIN` hattı (`cmdJoin` → `joinSingleChannel` → `canJoinChannel`):**
  - `cmdJoin`: virgüllü kanal ve anahtar listelerini (`JOIN #a,#b k1,k2`) eşleştirip her biri için `joinSingleChannel` çağırır.
  - `canJoinChannel`: sırasıyla `+i` (`473`), `+k` (`475`) ve `+l` (`471`) kurallarını denetler.
  - `joinSingleChannel`: kanal adını doğrular (`403`), yoksa `createChannel`, varsa üyelik/mod kontrolü yapar; `ch->addMember(&c)` sonrası `JOIN` yayını yapar ve yeni üyeye `332` (varsa topic), `353` (`NAMES`) ve `366` (`End of /NAMES`) gönderir.
- **`PART` hattı (`cmdPart` → `partSingleChannel`):**
  - Virgüllü kanal listesini gezer; kanal yoksa `403`, üye değilse `442`; varsa `PART` yayınını yapar, `ch->remove(&c)` ve `this->deleteIfEmpty(ch)` ile boşalan kanalı temizler.
- **Mesajlaşma hattı (`cmdPrivmsg` / `cmdNotice` → `sendMessage` → `sendToChannel` / `sendToUser`):**
  - `PRIVMSG` ve `NOTICE` aynı `sendMessage` çekirdeğini paylaşır; tek fark `silent = (cmd == "NOTICE")` bayrağıdır. RFC 1459 gereği `NOTICE` hiçbir durumda otomatik hata kodu (`401`/`403`/`404`/`411`/`412`) üretmez (bot/istemci sonsuz hata döngüsünü önlemek için).
  - `#` veya `&` ile başlayan hedefler `sendToChannel` üzerinden gönderici hariç (`except = &c`) yayınlanır; diğer hedefler `sendToUser` üzerinden doğrudan hedef istemcinin `outbuf`'ına yazılır.
- **`WHO` (`cmdWho`):** İstemcilerin join sonrası gönderdiği `WHO` sorgusuna `315 <mask> :End of WHO list` döner.

---

### `es03_CmdOperator.cpp` — Operatör Moderasyonu ve `MODE` Hattı
- **`KICK` hattı (`cmdKick` → `kickSingleTarget`):**
  - `cmdKick` parametre (`461`), kanal (`403`), üyelik (`442`) ve operatör (`482`) kontrollerini yaptıktan sonra virgüllü hedef listesini `kickSingleTarget` ile işler.
  - **Kritik güvenlik detayı:** Operatör kanaldaki son üyeyken kendini kick'lerse (`ch->isEmpty() == true`), `kickSingleTarget` `deleteIfEmpty(ch)` çağırıp `true` döner; `cmdKick` hemen `return` ederek silinmiş `Channel*` üzerinde use-after-free oluşmasını engeller.
- **`INVITE` (`cmdInvite`):** Hedef kullanıcı (`401`), kanal (`403`), davet edenin üyeliği (`442`), `+i` aktifken operatör şartı (`482`) ve hedefin zaten kanalda olmaması (`443`) kontrolleri geçerse `ch->invite(target)` çağrılır; davet edene `341`, davet edilene `:op!u@h INVITE target :#kanal` gönderilir.
- **`TOPIC` (`cmdTopic`):**
  - Tek parametre (`TOPIC #ch`): topic boşsa `331`, doluysa `332`.
  - İki parametre (`TOPIC #ch :yeni` veya temizlemek için `TOPIC #ch :`): `+t` aktifse operatör değilse `482`, aksi hâlde `ch->topic` güncellenip tüm kanala yayınlanır.
- **`MODE` hattı (6 modüler fonksiyona bölünmüş yapı):**
  1. `handleUserMode(c, p)`: Kanal olmayan (`#`/`&` ile başlamayan) hedeflerde kullanıcı mod sorgusunu karşılar (`401`, başka kullanıcıysa `502`, kendisiyse `221 +`).
  2. `cmdMode(c, p)`: Kanal varlık (`403`), sorgu (`324`), `irssi` join sırasındaki ban listesi sorgusu (`b`/`+b` → `368`) ve operatörlük (`482`) kontrollerini yapar; ardından `+`/`-` işaretleriyle birleşik mod dizgisini (örn. `MODE #ch +itkl sifre 10`) karakter karakter gezer ve yalnızca gerçekten uygulanan modları tek bir `MODE` yayınında birleştirir.
  3. `applyChannelModeChar`: `'i'` ve `'t'` bayraklarını doğrudan günceller; `'k'`, `'l'`, `'o'` için özel işleyicileri çağırır; tanınmayan harflerde `472` döner.
  4. `applyModeKey`: `+k` için anahtar ister (`461`), `-k` anahtarı temizler (varsa eski anahtar argümanını tüketir).
  5. `applyModeLimit`: `+l` için `parsePositiveLimit` ile pozitif sayı doğrular (`461` eksik parametrede), `-l` limiti `0` yapar.
  6. `applyModeOperator`: Hedefin kanalda olduğunu doğrular (`461` / `441`), `+o` ile `grantOp`, `-o` ile `revokeOp` uygular.

---

## 4. 42 Evo Savunma Hızlı Kontrol Listesi

- **`NOTICE` neden hata dönmüyor?** RFC 1459 kuralı: otomatik yanıt veren istemciler veya botlar arasında sonsuz hata döngüsü oluşmasını önlemek için `NOTICE` komutuna asla `4xx` hata cevabı verilmez.
- **`NICK` ve `QUIT` yayınlarında neden `std::set<Client*>` kullanılıyor?** İki kullanıcı aynı anda 3 ortak kanaldaysa, `QUIT` veya `NICK` mesajının her kanal için ayrı ayrı 3 kez değil, o kullanıcıya yalnızca **1 kez** gitmesi gerekir.
- **Bir kullanıcı `INVITE` alıp girdikten sonra çıkarsa `+i` kanala tekrar girebilir mi?** Hayır; `Channel::addMember()` içinde `this->invited.erase(c)` çağrıldığı için davet tek kullanımlıktır.
- **Büyük/küçük harf duyarlılığı nasıl yönetiliyor?** IRC standardına uygun olarak hem nick'ler (`findClient`) hem kanal adları (`_channels` haritası) `toLower()` ile karşılaştırılır; `#Room` ve `#room` aynı kanaldır.
- **Operatör kendi kendini kick'lerse ne olur?** `kickSingleTarget` kanalın boşaldığını tespit edip `deleteIfEmpty(ch)` sonrası `true` döner, `cmdKick` döngüyü anında keser; bellek sızıntısı veya dangling pointer oluşmaz.
