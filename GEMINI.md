# GEMINI.md — `ft_irc` Teknik Değişiklik, Test ve Savunma Raporu (`dev..ft_gemini`)

Bu rapor, `dev` dalından oluşturulan `ft_gemini` dalı boyunca yapılan tüm mimari düzenlemeleri, dosya yeniden adlandırmalarını, testlerde yakalanıp düzeltilen hataları ve 42 değerlendirmesi (evaluation) öncesi dikkat edilmesi gereken noktaları özetler.

---

## 1. Adım Adım Değişiklik Özeti

| Adım | Commit | Yapılan İş |
| :---: | :--- | :--- |
| **Step 0** | *(hazırlık)* | `dev` dalından `ft_gemini` dalı açıldı; `en_subject.pdf` (v11.0), konseptler PDF'i, `Makefile` ve tüm kaynak/başlık dosyaları okundu. |
| **Step 1** | `step1: rak_* teorik yorumlar eklendi` | Yalnızca `rak_*` (`.cpp`/`.hpp`) dosyalarına kod mantığına dokunmadan konseptler PDF'indeki teorik notlar (Kernel/User Space, VFS receive/send buffer'ları, SYN/Accept kuyruğu, 4-tuple demux, `poll()` uyanma koşulları, `SIGPIPE`, `O_NONBLOCK`) yazarın küçük harfli `//` İngilizce yorum stiliyle eklendi. |
| **Step 2** | `step2: es_* moduler refactor tamamlandi` | Monolitik `es_Commands.cpp` (384 satır) ve `es_Channel` refactor edildi: 120 satırlık `cmdMode` 6 tek-sorumluluklu fonksiyona (`handleUserMode`, `applyModeKey`, `applyModeLimit`, `applyModeOperator`, `applyChannelModeChar`, `cmdMode`), `cmdJoin` / `cmdPart` / `sendMessage` / `cmdKick` temiz parçalara bölündü; `es_Channel` kopyalamaya kapatıldı ve `addMember`, `isInvited`, `isEmpty`, `grantOp`, `revokeOp` yardımcıları eklendi; `es_CmdChannel.cpp` ve `es_CmdOperator.cpp` olarak ayrıldı. |
| **Step 3** | `step3: dosyalar akis sirasina gore yeniden adlandirildi` | Tüm `rak_*` ve `es_*` dosyaları mantıksal çalışma akışına göre `rak00_`–`rak04_` ve `es00_`–`es03_` olarak `git mv` ile yeniden adlandırıldı; tüm `#include` satırları, header guard'lar, yorumlar ve `Makefile` güncellendi. `make fclean && make` sıfır uyarıyla geçti, ikinci `make` relink yapmadı. |
| **Step 4** | `step4: NOTLAR_rakman.md olusturuldu` | Rakman'ın katmanını (`rak00_`–`rak04_`), soket/`poll()` yaşam döngüsünü, veri yapılarını ve fonksiyon geçişlerini anlatan Türkçe savunma notu oluşturuldu. |
| **Step 5** | `step5: NOTLAR_esir.md olusturuldu` | Esir'in katmanını (`es00_`–`es03_`), komut yürütme hattını, `Channel` yapısını ve modüler operatör/mod tasarımını anlatan Türkçe savunma notu oluşturuldu. |
| **Step 6** | `step6: kapsamli testler ve hata duzeltmeleri` | Geçici `/tmp/test_ft_irc.py` betiğiyle 85 senaryoluk protokol/ağ stres testi + Valgrind (bellek & fd leak) testi çalıştırıldı; tespit edilen 3 kenar durum/temizlik hatası düzeltilip tüm testler **85/85 PASS** olarak doğrulandı ve geçici test betiği silindi. |
| **Step 7** | `step7: GEMINI.md raporu hazirlandi` | Bu teknik rapor oluşturuldu. |
| **Step 8** | `step8: README.md olusturuldu` | `en_subject.pdf` v11.0 Chapter V isterlerine (ilk satır italik, Description, Instructions, Resources + AI kullanım açıklaması) tam uyumlu İngilizce `README.md` güncellendi ve son temiz derleme alındı. |

---

## 2. Eski → Yeni Dosya İsim Eşleşmesi

### Rakman Katmanı (Çekirdek Sunucu, Ağ, Parser ve Oturum)
| Eski Dosya | Yeni Dosya | Akıştaki Rolü |
| :--- | :--- | :--- |
| `rak_main.cpp` | `rak00_main.cpp` | Giriş noktası, CLI doğrulama, sinyal kurulumu |
| `rak_Server.hpp` | `rak01_Server.hpp` | `Server` sınıfı tanımı ve tüm metod arayüzü |
| `rak_Server.cpp` | `rak01_Server.cpp` | Dinleme soketi, tek `poll()` döngüsü, `accept`/`recv`/`send`, kapanış temizliği |
| `rak_Client.hpp` | `rak02_Client.hpp` | `Client` sınıfı tanımı (`inbuf`/`outbuf`, oturum bayrakları) |
| `rak_Client.cpp` | `rak02_Client.cpp` | `prefix()` ve `queue()` implementasyonu |
| `rak_Execute.cpp` | `rak03_Execute.cpp` | `parseLine` ve komut yönlendirme (`421`/`451` kapısı) |
| `rak_Session.cpp` | `rak04_Session.cpp` | `reply`, `findClient`, `tryRegister`, `quit` |

### Esir Katmanı (IRC Komutları ve Kanal Yönetimi)
| Eski Dosya | Yeni Dosya | Akıştaki Rolü |
| :--- | :--- | :--- |
| `es_CmdAuth.cpp` | `es00_CmdAuth.cpp` | `PASS`, `NICK`, `USER`, `CAP`, `PING`, `PONG`, `QUIT` |
| `es_Channel.hpp` | `es01_Channel.hpp` | `Channel` sınıfı tanımı (üyeler, operatörler, davetler, modlar) |
| `es_Channel.cpp` | `es01_Channel.cpp` | Kanal üyelik/mod/yayın metodları |
| `es_Commands.cpp` *(bölündü)* | `es02_CmdChannel.cpp` | Kanal ömrü (`findChannel`/`createChannel`/`deleteIfEmpty`), `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `WHO` |
| `es_Commands.cpp` *(bölündü)* | `es03_CmdOperator.cpp` | `KICK`, `INVITE`, `TOPIC`, modüler `MODE` (`i/t/k/o/l`) |

---

## 3. Test Kapsamı, Bulunan Hatalar ve Kök Nedenleri

### Çalıştırılan Testler (`85 / 85 PASS`, `0 FAIL`)
1. **CLI & Sinyaller:** Eksik/fazla argüman, geçersiz port (`0`, `-5`, `65536`, harf), boş/boşluklu şifre, çakışan port `bind()` reddi, `SIGINT` ve `SIGTERM` ile `exit 0` temiz kapanış.
2. **Kimlik Doğrulama & Kayıt:** `CAP LS`, kayıt öncesi `451` bloklaması, yanlış/eksik `PASS` (`464` + `ERROR` + kapanış), `461`/`462`/`431`/`432`/`433`/`421`/`409`, `PASS`→`USER`→`NICK` sırası, case-insensitive nick çakışması, `PING`/`PONG`.
3. **Kanal & Mesajlaşma:** Çoklu `JOIN`/`PART`, case-insensitive kanal eşleşmesi, göndericiye geri yansıtmayan `PRIVMSG`, hata üretmeyen `NOTICE`, 2 ortak kanalda tekil `NICK` ve `QUIT` yayını, `WHO`.
4. **Operatör & Modlar:** `TOPIC` (`331`/`332`/temizleme/`+t`/`-t`), `INVITE` (`+i` tek kullanımlık davet, `341`/`473`/`482`), `MODE` (`+i/-i`, `+t/-t`, `+k/-k`, `+o/-o`, `+l/-l`, birleşik `-i+kl`, parametre eksikleri `461`, üye dışı `+o` `441`, bilinmeyen mod `472`, `324`, `368`, kullanıcı modu `221`/`502`), `KICK` (çoklu hedef ve son üyenin kendini atmasında boş kanal silinmesi).
5. **Ağ Sınır Durumları:** Bayt bayt parçalı TCP paketleri (`Ctrl+D` simülasyonu), tek pakette çoklu komut, hatalı `PASS` sonrası aynı pakette gelen komutların kesilmesi, yarım `inbuf` ile ani EOF, >512 byte `\n`'siz çöp satır, okumayan yavaş istemci varken diğerlerinin akması ve ani kopmada `SIGPIPE` olmaması, 25 eşzamanlı istemci yayını.
6. **Valgrind (`--leak-check=full --show-leak-kinds=all --track-fds=yes`):** Çıkış kodu `0`, `All heap blocks were freed -- no leaks are possible`, **0 bellek hatası**, **0 sızan soket/fd**.

### Tespit Edilip Düzeltilen Sorunlar
1. **`es03_CmdOperator.cpp` (`applyModeKey`) — Virgül veya boşluk içeren `+k` anahtarı:**
   - *Kök neden:* `MODE #kanal +k :gizli sifre` veya `MODE #kanal +k a,b` komutunda `p[arg]` boşluk/virgül içerebiliyordu. `JOIN #kanal <key>` virgül ve boşlukla ayrıştığı için böyle bir anahtar kanalı kalıcı olarak girilemez hâle getiriyordu.
   - *Çözüm:* `p[arg].find_first_of(" ,\t\r\n") != std::string::npos` kontrolü eklendi; geçersiz anahtar argümanı tüketilip reddedildi.
2. **`es03_CmdOperator.cpp` (`applyModeLimit`) — Baştaki sıfırlı `+l` yayını (`MODE #ch +l 005`):**
   - *Kök neden:* Limit `std::atoi` ile `5` olarak saklanmasına rağmen `outParam` ham string (`"005"`) olarak yayınlanıyordu.
   - *Çözüm:* `std::ostringstream` ile normalize edilmiş tam sayı değeri (`"5"`) yayınlanacak şekilde düzeltildi.
3. **`es00_CmdAuth.cpp` (`cmdNick`) — Aynı nick'e gereksiz `NICK` yayını:**
   - *Kök neden:* Kayıtlı kullanıcı mevcut nick'inin birebir aynısını (`NICK Bobby`) tekrar gönderdiğinde `findClient` kendi pointer'ını döndürdüğü için hata vermeyip tüm kanallara gereksiz `NICK` yayını yapıyordu.
   - *Çözüm:* `if (c.nick == p[0]) return;` eklendi (büyük/küçük harf değişikliği olan `Bobby` → `BOBBY` hâlâ normal yayınlanır).
4. **`rak01_Server.hpp` — Alakasız CPP06 yorum kalıntısı:**
   - *Kök neden:* Dosya sonundaki `88–100` satırları arasında eski bir `class Base` / `generate` / `identify` yorum bloğu kalmıştı.
   - *Çözüm:* Savunma sırasında kafa karışıklığı yaratmaması için temizlendi.
5. **Step 2 sırasında önlenen potansiyel OOM sızıntısı (`es02_CmdChannel.cpp: createChannel`):**
   - *Kök neden:* `new Channel(name)` başarılı olup `_channels[key] = ch` map eklemesi `std::bad_alloc` fırlatsaydı `Channel*` sızabilirdi.
   - *Çözüm:* `try / catch` içinde `delete ch; this->_channels.erase(key); throw;` eklendi.

---

## 4. Dikkat Edilmesi Gerekenler ve 42 Savunma (Evaluation) Notları

- **Gerçek referans istemci (`irssi`) testi (IPv4 vs `localhost`):**
  - Sunucu `AF_INET` (IPv4) üzerinde `INADDR_ANY` dinler. `irssi` ile bağlanırken bazı Linux sistemlerde `localhost` önce IPv6 `::1` çözebilir; test ve savunmada `/connect 127.0.0.1 <port> <password>` (veya `irssi -c 127.0.0.1 -p <port> -w <password>`) kullanmak en temizidir.
- **Teslim edilecek ekstra `.md` dosyaları:**
  - `NOTLAR_rakman.md`, `NOTLAR_esir.md` ve `GEMINI.md` çalışma ve savunma hazırlığı için kök dizindedir. 42 intra reposuna final push yapmadan önce bunları tutmak mı yoksa ayrı bir çalışma dalında bırakıp `main`'de sadece kaynak kod + `Makefile` + `README.md` bırakmak mı istediğinize birlikte karar verin.
- **`rak00_` / `es00_` dosya önekleri:**
  - Subject dosya adlandırmasına bir kısıt koymuyor (`Makefile, *.{h, hpp}, *.cpp`), derleme ve `Makefile` tamamen uyumlu. Yine de savunmadan önce `esir` ile bu isimlendirme üzerinde mutabık olduğunuzdan emin olun.
- **Manuel gözden geçirmeniz iyi olacak 2 yer:**
  1. `es03_CmdOperator.cpp: applyModeKey` (`-k` komutu): Bazı istemciler `-k <eski_anahtar>`, bazıları sadece `-k` yollar. Şu an argüman varsa tüketiliyor; tek komut içinde `-ko nick` (eski anahtarsız `-k` + hemen ardından `-o nick`) gibi alışılmadık bir kombinasyon denenirse `-k` bir argüman tüketeceği için `nick`'i yutabilir (RFC 2812 `-k <key>` beklediği için standart davranış budur, ancak savunmada sorulursa bilinmesi iyidir).
  2. `rak01_Server.cpp: readClient` (`MAX_LINE = 512`): `\n` içermeyen 512 byte üzeri taşmalarda `inbuf.clear()` ile satır düşürülür. 42 `nc` Ctrl+D parçalı paket testi normal uzunluktaki komutları sorunsuz birleştirir.
- **Kırmızı çizgi doğrulaması (0 puan tuzakları):**
  - Tek `poll()` çağrısı (`rak01_Server.cpp:150`).
  - `read`/`recv`/`write`/`send` sonrası **sıfır `errno` kontrolü**.
  - Yalnızca `fcntl(fd, F_SETFL, O_NONBLOCK)` kullanımı.
  - Sıfır `fork`, sıfır thread, sıfır C++11 özelliği, `-Wall -Wextra -Werror -std=c++98` temiz derleme.
