# 04 — IRC Internals (Sunucu Çekirdeği & Kayıt Katmanı)

Bu aşama, `ft_irc` projesinde **1. Kişinin (Sunucu Çekirdeği + Parser + Kayıt)** sorumluluk alanını kapsar: referans bir IRC istemcisi (ör. `irssi`, `weechat`, `HexChat`) veya `nc` bağlanıp `001 Welcome` alana kadarki tüm mekanizma.

---

## 1. IRC Mesaj Formatı (Wire Format — RFC 1459 / 2812)

Her IRC mesajı tek satırdır, en fazla **512 bayt** (`\r\n` dahil) uzunluğundadır:

```text
[:prefix] <COMMAND> [param1] [param2] [:trailing parameter]\r\n
```

- **Prefix (opsiyonel):** Satır `:` ile başlıyorsa ilk boşluğa kadar olan parça gönderici bilgisidir (`:nick!user@host` veya `:ircserv`). İstemciden gelen satırlarda genelde olmaz, varsa atlanır.
- **Command:** Büyük/küçük harf duyarsızdır (`nick` == `NICK`); parser bunu büyük harfe çevirir.
- **Params:** Boşlukla ayrılan argümanlar.
- **Trailing (`:` ile başlayan parametre):** Komuttan sonra `:` karakteriyle başlayan ilk parça, **satırın geri kalanının tamamını** (içindeki boşluklar dahil) tek bir parametre olarak alır.
  - Örnek: `USER ali 0 * :Ali Veli` → `cmd = "USER"`, `params = ["ali", "0", "*", "Ali Veli"]`
  - Örnek: `PRIVMSG #genel :selam millet` → `cmd = "PRIVMSG"`, `params = ["#genel", "selam millet"]`
- **Satır Sonu:** IRC standardı `\r\n` (CRLF) kullanır. `nc` sadece `\n` gönderebileceği için okurken `\n` ile bölüp sondaki `\r` varsa sileriz; sunucudan çıkarken her yanıtı mutlaka `\r\n` ile bitiririz.

---

## 2. Sunucu Yanıt Formatı (Numeric Replies)

Sunucu hata veya durum yanıtlarını 3 haneli RFC kodlarıyla döner:

```text
:ircserv <KOD> <target> <mesaj>\r\n
```

`<target>` istemcinin mevcut nick'idir; henüz nick belirlenmediyse `*` yazılır.

| Kod | İsim | Ne Zaman Gönderilir? |
| :--- | :--- | :--- |
| `001` | `RPL_WELCOME` | `PASS` + `NICK` + `USER` tamamlandığında (kayıt bitti) |
| `421` | `ERR_UNKNOWNCOMMAND` | Kayıtlı istemci tanınmayan komut gönderdiğinde |
| `431` | `ERR_NONICKNAMEGIVEN` | `NICK` parametresiz geldiğinde |
| `432` | `ERR_ERRONEUSNICKNAME` | Nick geçersiz karakter içerdiğinde |
| `433` | `ERR_NICKNAMEINUSE` | Aynı nick başka bir istemcide kullanılıyorsa |
| `451` | `ERR_NOTREGISTERED` | Kayıt tamamlanmadan başka komut (örn. `JOIN`, `PRIVMSG`) denenirse |
| `461` | `ERR_NEEDMOREPARAMS` | Komutta zorunlu parametre eksikse (`PASS`, `USER`, `PING`) |
| `462` | `ERR_ALREADYREGISTRED` | Zaten kayıtlı istemci tekrar `PASS` veya `USER` atarsa |
| `464` | `ERR_PASSWDMISMATCH` | `PASS` sunucu şifresiyle eşleşmezse |

---

## 3. Bağlantı ve Kayıt Akışı (Registration State Machine)

Gerçek bir IRC istemcisi bağlandığında tipik olarak şu sırayı yollar:

```text
Client                                 Server (irc_core)
  | --- CAP LS 302\r\n --------------> |  (desteklenmeyen cap'ler icin bos veya CAP * LS :)
  | --- PASS secret\r\n -------------> |  passOk = true (yanlissa 464 + kapat)
  | --- NICK rakman\r\n -------------> |  gecerli & benzersizse nick = "rakman"
  | --- USER rak 0 * :Rakman\r\n ----> |  user = "rak", realname = "Rakman"
  | --- CAP END\r\n -----------------> |
  | <--- :ircserv 001 rakman :Welcome  |  passOk && nick && user -> registered = true
  |                                    |
  | --- PING :12345\r\n -------------> |
  | <--- :ircserv PONG ircserv :12345  |
  |                                    |
  | --- QUIT :bye\r\n ---------------> |  closing = true -> outbuf bitince close()
```

### Kritik Noktalar
1. **Sıra esnekliği:** Bazı istemciler `NICK` ve `USER` sırasını ters yollayabilir. Önemli olan `PASS` doğrulaması yapıldıktan sonra üç alanın da (`passOk`, `nick`, `user`) dolmuş olmasıdır; kayıt o anda tamamlanır.
2. **`CAP` komutu:** `irssi` / `weechat` / `HexChat` bağlanırken otomatik `CAP LS` yollar. Buna `CAP * LS :\r\n` dönüp `CAP END` gelince normal akışa devam etmek (veya `CAP` sırasında kaydı kilitlememek) istemcinin bağlantıda takılmasını önler.
3. **Partner entegrasyon noktası:** `executeCommand()` içinde kayıtlı istemciden gelen `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `KICK`, `INVITE`, `TOPIC`, `MODE` komutları doğrudan partnerinin kanal/komut katmanına aktarılır; o katman da asla doğrudan `send()` çağırmaz, sadece `c.outbuf` içine yazar.
