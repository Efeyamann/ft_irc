# ft_irc Görsel Öğrenme Uygulaması

Bu klasör `ft_irc` kaynak koduna dokunmadan, doğrudan tarayıcıda çalışan bağımlılıksız bir görsel anlatım sağlar.

## Açma

```bash
cd /home/rakman/Codes/ft_irc/visualizer
python3 -m http.server 8000
```

Tarayıcıda `http://localhost:8000` adresini açın.

Dosyayı çift tıklayarak açmak da mümkündür; tarayıcı dosya politikaları istemediği sürece `data.js` doğrudan yüklenir.

## Veri kontrolü

Yerel sunucu başlatıldıktan sonra `http://localhost:8000/tests.html` adresini açın. Sayfa, tüm beklenen fonksiyon kartlarını ve zorunlu alanları kontrol eder.
