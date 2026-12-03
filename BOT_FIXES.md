# Bot düzeltmeleri

Bonus bot pull'landıktan sonra proje baştan test edildi (sunucu 81/81, bot 24/24, valgrind temiz).
Testte bulunan üç küçük sorun düzeltildi:

## 1. Yasak fonksiyon: `inet_pton` → `inet_addr`
- **Dosya:** `src/BotConnection.cpp`
- **Sorun:** Subject'in izin verdiği fonksiyon listesinde `inet_pton` yok (`inet_addr` ve `inet_ntop` var).
  Değerlendirici `nm` ile bakarsa bonus kaybedilebilirdi.
- **Çözüm:** Adres artık `inet_addr` ile çevriliyor; geçersiz adreste (`INADDR_NONE`) aynı hata mesajıyla çıkılıyor.

## 2. "Hello" mesajında ANSI kodları
- **Dosya:** `src/Bot.cpp` (bot kanala girince attığı mesaj)
- **Sorun:** IRC renk kodu yerine terminal (ANSI) kodu kullanılmıştı (`ORANGE`, `YELLOW`), boşluklar da eksikti.
  İstemcide şöyle görünüyordu: `Hello! Type[38;5;208m!help[33mto see my commands.`
- **Çözüm:** `IRC_ORANGE` / `IRC_YELLOW` kullanıldı, boşluklar eklendi → `Hello! Type !help to see my commands.`

## 3. Dosya sonunda newline eksik
- **Dosya:** `src/BotParser.cpp`
- **Sorun:** `-pedantic` ile derlenince `no newline at end of file` hatası veriyordu.
- **Çözüm:** Dosya sonuna newline eklendi.
