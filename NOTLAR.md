# ft_irc — çalışma notları

Savunmada her satırı açıklayabilmen için. Subject'e göre AI kodunu anlamadan teslim etmek = kalma sebebi; bu notu kodla yan yana oku.

## 1. Dosyalar ve sorumluluklar

| Dosya | Ne yapar |
|---|---|
| `main.cpp` | Argüman kontrolü (port 1–65535, boşluksuz parola), sinyaller, `Server` oluşturup `run()` |
| `Server.hpp/.cpp` | Dinleme soketi, **tek poll() döngüsü**, accept / recv / send, kapanan istemcileri silme |
| `Commands.cpp` | Satır ayrıştırma, komut tablosu, her IRC komutunun işleyicisi |
| `Client.hpp/.cpp` | Bir bağlantının durumu: fd, nick, user, `inbuf`, `outbuf`, bayraklar |
| `Channel.hpp/.cpp` | Kanal: üyeler, operatörler, davetliler, topic, `i t k l` modları, yayın |

Bağımlılık yönü: `Server` → `Channel` → `Client`. Client hiçbir şeyi bilmez.

## 2. Ağ döngüsü (Server::run)

```
while (!g_stop)
    pollfd listesi kur: listen soketi POLLIN, her istemci POLLIN (+ outbuf doluysa POLLOUT)
    poll(..., -1)                      // tek poll, sonsuz bekler
    her olay için:
        listen fd     -> acceptClient()
        POLLIN/HUP/ERR -> readClient()
        POLLOUT        -> writeClient()
    removeClosedClients()
```

- **Neden liste her turda yeniden kuruluyor?** POLLOUT'u yalnız gönderilecek veri varken istemek gerekir; yoksa poll sürekli "yazılabilir" der ve CPU %100 olur. bircd örneğindeki `init_fd` ile aynı fikir.
- **Neden doğrudan send yok?** Subject: poll'dan geçmeden recv/send = 0 puan. Bu yüzden her cevap `Client::queue()` ile `outbuf`'a eklenir, gönderim yalnız `POLLOUT` gelince `writeClient`'ta olur. `send` yazabildiği kadarını döndürür; o kadar bayt `outbuf`'tan silinir, kalan sonraki tura kalır (yavaş istemci / düşük bant genişliği).
- **errno kuralı:** recv/send sonrasında errno'ya bakmak = 0 puan. Kodda `recv <= 0` → bağlantı kapandı/hata, `send < 0` → hata; ikisinde de istemci düşürülür. EAGAIN beklemeye gerek yok çünkü zaten poll "hazır" dediğinde okuyoruz/yazıyoruz.
- **fcntl:** yalnız `fcntl(fd, F_SETFL, O_NONBLOCK)` biçimi kullanıldı (subject başka bayrağı yasaklıyor).
- **poll'un -1 dönmesi:** Ctrl+C gelince poll EINTR ile döner; `continue` sonra `while (!g_stop)` döngüyü bitirir. Bu errno yasağına girmez (o kural recv/send için) ve zaten errno okunmuyor.

## 3. Parçalı veri (nc + Ctrl+D testi)

`readClient`: recv ile gelen bayt `inbuf`'a eklenir. `\n` bulundukça satır kesilir, sondaki `\r` atılır, `execute` çağrılır. `\n` gelmeyen kısım bir sonraki recv'i bekler. Böylece `com` + `man` + `d\n` → tek `command` satırı.
Satırsız tampon 512 baytı (IRC satır sınırı) geçerse silinir: kötü niyetli istemci belleği dolduramaz.

## 4. İstemci silme neden ertelenir?

Bir komut başka istemcileri etkileyebilir (KICK, QUIT yayını) ve döngü o anda `fds` listesinde geziniyor. İstemciyi hemen silmek dangling pointer'a yol açar. Bunun yerine `quit()`:
1. `closing = true`,
2. kanaldaşlara `QUIT` mesajı kuyruklar,
3. istemciyi tüm kanallardan (davetli listeleri dahil) çıkarır, boşalan kanalı siler.

Tur sonunda `removeClosedClients()` → `closing && outbuf boş` olanlar için `close(fd)` + `delete`. Yanlış parola / QUIT'te önce `ERROR` mesajı gider, sonra bağlantı kapanır.

## 5. Çökmeme garantileri

- `SIGPIPE` yok sayılır: karşı taraf kapanmışken send, süreci öldürmez.
- Her istemci olayı `try/catch(std::exception&)` içinde (ör. `bad_alloc`): o istemci düşer, sunucu yaşar.
- `new Client` başarısız olursa fd kapatılır.
- Çıkışta destructor tüm fd'leri kapatır, tüm Client/Channel'ları siler → valgrind temiz olmalı.

## 6. Satır ayrıştırma (parseLine)

`[:prefix] KOMUT p1 p2 :son parametre boşluk içerebilir`
- Baştaki `:prefix` atlanır (istemciden gelince anlamsız).
- Komut büyük harfe çevrilir (`join` = `JOIN`).
- `:` ile başlayan parametre satırın sonuna kadar tek parametredir.

Komutlar `std::map<string, üye fonksiyon pointer'ı>` tablosunda (`_commands`); `(this->*handler)(c, params)` ile çağrılır. Yeni komut eklemek = bir fonksiyon + tabloya bir satır.

## 7. Kayıt (registration)

`PASS` → `NICK` → `USER` (irssi önce `CAP LS` yollar; boş liste döneriz `CAP * LS :`).
- Kayıt olmadan yalnız `PASS NICK USER CAP PING PONG QUIT` çalışır, diğerleri `451`.
- `NICK` ve `USER` ikisi de gelince `tryRegister`: parola doğru değilse `464` + kapat, doğruysa `001–004` + `422` (MOTD yok).
- Nick: harf veya `[]\`_^{|}` ile başlar, en çok 30 karakter; çakışma `433`, geçersiz `432`. Karşılaştırma büyük/küçük harf duyarsız.

## 8. Komutlar ve numeric'ler

| Komut | Davranış | Hatalar |
|---|---|---|
| `JOIN #a,#b k1,k2` | Kanal yoksa oluşur, ilk giren **operatör**. JOIN herkese yayılır, katılana topic (332) + NAMES (353/366) | 403 geçersiz ad, 473 +i, 475 +k, 471 +l |
| `PART #a [:neden]` | PART yayılır, boşalan kanal silinir | 403, 442 |
| `PRIVMSG/NOTICE hedef :metin` | Kanala → gönderen hariç tüm üyeler; nick'e → doğrudan. NOTICE hiç hata döndürmez | 411, 412, 401, 403, 404 |
| `KICK #a nick [:neden]` | yalnız op; KICK yayılır, hedef çıkarılır | 461, 403, 442, 482, 441 |
| `INVITE nick #a` | üye davet eder (+i ise yalnız op); hedef davetli listesine girer, +i'yi aşar | 461, 401, 403, 442, 482, 443 |
| `TOPIC #a [:yeni]` | parametresiz: göster (331/332); +t ise yalnız op değiştirir | 461, 403, 442, 482 |
| `MODE #a` | 324 ile mevcut modlar | 403 |
| `MODE #a +i/-i, +t/-t` | davetle giriş / topic kısıtı | 482, 472 |
| `MODE #a +k anahtar / -k` | kanal parolası | 461 |
| `MODE #a +o nick / -o nick` | operatörlük ver/al | 461, 441 |
| `MODE #a +l 10 / -l` | kullanıcı sınırı (pozitif sayı) | 461 |

- MODE tek komutta birden çok bayrak alır: `MODE #a +itk-l anahtar`. Parametre alanlar: `+k`, `+l`, `±o` (ve `-k` varsa eski anahtarı yutar). Uygulananlar tek satırda kanala yayılır.
- irssi'nin otomatik yolladıkları: `MODE nick +i` (sessizce kabul), `MODE #a b` (368 ban listesi sonu), `WHO #a` (315). Bilinmeyen komut → 421.
- "Operatörler ve normal kullanıcılar" = kanal operatörü (`@`) ve diğer üyeler. Sunucu operatörü (`OPER`) istenmedi.

## 9. Olası savunma soruları

1. **Neden poll ve neden tek tane?** Non-blocking fd'leri boşuna dönmek CPU yakar; poll hangi fd'nin hazır olduğunu söyler. Subject tek poll'u şart koşuyor; listen soketi de aynı listede.
2. **recv 0 dönerse?** Karşı taraf bağlantıyı kapattı → `quit`.
3. **send yalnız bir kısmını yazarsa?** Yazılan kadar `outbuf`'tan silinir, kalanı sonraki POLLOUT'ta.
4. **Neden errno'ya bakmıyorsun?** Subject yasaklıyor; poll zaten hazır olduğunu söylediği için EAGAIN beklenmez.
5. **İstemci aniden düşerse (kill -9 nc)?** recv 0/-1 → kanallara QUIT, kaynaklar temizlenir.
6. **Kanal ne zaman silinir?** Son üye çıkınca (PART, KICK, QUIT).
7. **Bir istemci yavaş okursa diğerleri bekler mi?** Hayır, her istemcinin kendi `outbuf`'u var; poll yalnız hazır olana yazar.
8. **Neden `std::set<Client*>`?** Üyelik kontrolü O(log n), tekrar yok; Client nesnesi silinene kadar adresi sabit (map'te pointer tutuluyor).
9. **Nick/kanal büyük-küçük harf?** `toLower` ile karşılaştırılıyor; kanal map anahtarı küçük harf, görünen ad ilk oluşturanın yazdığı.
10. **C++98'e uygunluk?** `nullptr`, `auto`, `to_string` yok; sayı → string için `ostringstream`, string → sayı için `atoi` (önce yalnız rakam kontrolü).

## 10. Savunmada istenebilecek küçük değişiklikler (nerede?)

- Yeni komut (ör. `NAMES`, `LIST`): `Commands.cpp`'ye `cmdX` + `Server.hpp`'ye bildirim + constructor'da `_commands["X"] = &Server::cmdX;`.
- Yeni kanal modu (ör. `+m` moderated): `Channel`'a bool alan, `cmdMode`'daki zincire bir `else if`, `modeString()`'e harf, `sendMessage`'ta kontrol.
- Nick uzunluğu: `isValidNick`'teki `30`.
- Hoş geldin mesajı: `tryRegister`'daki `001` metni.
- Satır sınırı: `Server.cpp`'deki `MAX_LINE`.

## 11. Okulda test listesi (Linux)

```bash
make && make            # ikinci make "Nothing to be done" demeli (relink yok)
./ircserv 6667 pass42
```

1. irssi: `/connect localhost 6667 pass42` → hata yok, hoş geldin mesajı.
2. İkinci istemci (irssi veya `nc -C 127.0.0.1 6667` + `PASS/NICK/USER`).
3. `/join #test` ikisiyle; mesajlar karşıya gidiyor, gönderene geri gelmiyor.
4. `/msg nick selam` özel mesaj.
5. Op olmayanla `/kick`, `/mode #test +i`, (+t iken) `/topic` → 482.
6. `/mode #test +i`, davetsiz join 473, `/invite` sonrası join olur.
7. `/mode #test +k gizli` → yanlış anahtar 475; `/mode #test +l 2` → üçüncü kişi 471.
8. `/mode #test +o nick`, `-o nick`; `/kick #test nick sebep`.
9. nc'de `com` Ctrl+D `man` Ctrl+D `d` Enter → `421 command` (kayıtlıysan) — parçalar birleşti.
10. nc'yi Ctrl+C ile öldür → diğerleri QUIT görür, sunucu ayakta.
11. Yanlış parola → 464 ve bağlantı kapanır.
12. `valgrind --leak-check=full ./ircserv 6667 pass42`, birkaç istemci, Ctrl+C → sızıntı yok.

Not: Bu kod Windows'ta Winsock köprüsüyle derlenip 55 maddelik bir Python testinden geçti; gerçek Linux derlemesi ve irssi denemesi okulda yapılmalı.
