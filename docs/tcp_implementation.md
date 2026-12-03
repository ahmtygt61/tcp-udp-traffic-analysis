# TCP Sender ve Receiver Uygulamaları Dokümantasyonu

Bu doküman, `src/tcp/sender.c` ve `src/tcp/receiver.c` uygulamalarının derleme, çalıştırma, çalışma mantığı, ölçüm kuralları ve CSV çıktı formatını açıklar.

## 1. Dosya Yapısı

- `src/tcp/sender.c`: Belirtilen binary dosyayı TCP üzerinden hedef IP/port adresine hız sınırlamalı (pacing) olarak gönderen Sender uygulaması.
- `src/tcp/receiver.c`: Belirtilen porttan gelen TCP bağlantısını kabul edip binary veriyi dosyaya yazan ve goodput ölçümü yapan Receiver uygulaması.
- `docs/tcp_implementation.md`: Uygulama dokümantasyonu.

## 2. Derleme Komutları

Uygulamalar Linux ortamında GCC ile C11 standardında (`_POSIX_C_SOURCE 200809L`) derlenir:

```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror src/tcp/receiver.c -o tcp_receiver
gcc -std=c11 -O2 -Wall -Wextra -Werror src/tcp/sender.c -o tcp_sender
```

## 3. Test Verisi Oluşturma (Localhost)

Varsayılan 10.000.000 byte (1000 byte × 10000 blok) test dosyasını oluşturmak için:

```bash
mkdir -p test_data
dd if=/dev/urandom of=test_data/payload.bin bs=1000 count=10000
```

## 4. Çalıştırma Komutları

Önce Receiver, ardından Sender çalıştırılır:

**Receiver:**
```bash
./tcp_receiver 5000 received_tcp.bin --expected-bytes 10000000
```

**Sender:**
```bash
./tcp_sender 127.0.0.1 5000 test_data/payload.bin 5
```

### Varsayılan Parametreler ve Opsiyonlar

- **Sender:** `./tcp_sender [ip] [port] [file_path] [target_mbps] [--csv <path>]`
  - Varsayılanlar: `ip=127.0.0.1`, `port=5000`, `file_path=test_data/payload.bin`, `target_mbps=5.00`
  - `target_mbps` değeri hedef gönderim hızını **Mbps** ($10^6\text{ bit/sn}$) cinsinden belirtir.
- **Receiver:** `./tcp_receiver [port] [output_file] [--expected-bytes <count>] [--csv <path>]`
  - Varsayılanlar: `port=5000`, `output_file=received_tcp.bin`
  - `--expected-bytes <count>` verilirse Receiver, bağlantı sonunda alınan byte sayısını bu değerle karşılaştırır; uyuşmazlık transferi başarısız sayar. Parametre verilmezse byte sayısı doğrulaması yapılmaz.

### Dosya Bütünlüğü Doğrulaması (Localhost Testi)

Transfer tamamlandıktan sonra gönderilen ve alınan binary dosyaların birebir aynı olduğu aşağıdaki komutlarla doğrulanabilir:

```bash
cmp -s test_data/payload.bin received_tcp.bin && echo "DOSYALAR AYNI" || echo "FARK VAR"
sha256sum test_data/payload.bin received_tcp.bin
```

## 5. Çalışma Mantığı

### 5.1. Bağlantı Yönetimi ve Hata Kontrolü
- **Receiver (`receiver.c`):** Çıktı dosyasını ikili yazma (`"wb"`) modunda açar, `SO_REUSEADDR` ayarlı bir TCP soketi oluşturur, `INADDR_ANY` üzerinde belirtilen portu dinler ve `accept()` ile bağlantıyı kabul eder.
- **Sender (`sender.c`):** `SIGPIPE` sinyalini yoksayar (`SIG_IGN`) ki alıcı bağlantıyı beklenmedik şekilde kapatırsa süreç sonlanmadan `send()` hatası yakalanabilsin. Girdi dosyasını ikili okuma (`"rb"`) modunda açar ve `getaddrinfo()` üzerinden hedef sunucuya `connect()` ile bağlanır.
- **Kısmi `send` / `recv` Yönetimi:** TCP akış tabanlı (byte-stream) bir protokol olduğundan `send()` tek çağrıda istenen tüm byte'ları göndermeyebilir. `send_all()` yardımcı fonksiyonu, her 1000 byte'lık uygulama veri parçasının tamamı gönderilene kadar döngüde kalır ve `EINTR` kesintilerini yeniden dener. Receiver tarafında `recv()` ile gelen tüm byte'lar `write_all()` üzerinden eksiksiz diske yazılır.
- **Transfer Bitiş Yönetimi:** Sender tüm dosyayı gönderdikten sonra `shutdown(sock, SHUT_WR)` ile yazma yönünü kapatır (FIN gönderir) ve Receiver'dan gelen kapanışı (`recv() == 0`) bekleyerek TCP bağlantısının temiz şekilde sonlandığını doğrular.

### 5.2. Hız Sınırlama (Rate Pacing)
- Sender, veriyi `APP_CHUNK_SIZE = 1000` byte boyutunda uygulama parçaları halinde okur.
- Hedef hız **faydalı uygulama verisi** üzerinden hesaplanır:
  $$\text{Hedef Süre (ns)} = \frac{\text{sent\_bytes} \times 8 \times 1000}{\text{target\_mbps}}$$
- İlk parça gönderildikten sonraki her parça öncesinde, `clock_gettime(CLOCK_MONOTONIC, ...)` ile geçen gerçek süre hesaplanır. Gerçek süre hedef süreden küçükse aradaki fark kadar `nanosleep()` ile beklenir. Başlangıç zamanına göre mutlak hedef hesaplandığı için kümülatif uyku sapması (drift) birikmez.

### 5.3. Ölçüm Kuralları
- Tüm süre ölçümleri `clock_gettime(CLOCK_MONOTONIC, ...)` ile yapılır.
- **TCP bağlantı kurulum süresi (`connect` / `accept`) ölçüme dahil edilmez.**
- **Sender süresi (`duration_s`):** İlk `send()` çağrısının hemen öncesinden son `send()` işleminin tamamlanmasına kadar ölçülür.
- **Receiver süresi (`duration_s`):** İlk faydalı verinin (`recv() > 0`) alınmasından son faydalı verinin alınmasına kadar ölçülür; EOF (`recv() == 0`) beklemesi dahil edilmez.
- **Hız / Goodput Formülü:**
  $$\text{Goodput (Mbps)} = \frac{\text{received\_bytes} \times 8}{\text{duration\_s} \times 1000000}$$
- Süre `0` veya geçersizse (`duration_s <= 0.0`) sıfıra bölme hatasını önlemek için hız hesabı yapılmaz (`0.000000` raporlanır).

## 6. CSV Çıktı Formatı ve Kaydetme Yöntemi

Bilgi ve hata mesajları `stderr` kanalına, ölçüm CSV çıktısı ise yalnızca `stdout` kanalına yazılır. Böylece çıktı doğrudan dosyaya yönlendirilebilir veya `--csv <dosya>` parametresiyle kaydedilebilir.

### CSV Kaydetme Yöntemleri

**Yöntem 1 — Standart çıktı yönlendirmesi (`>`):**
```bash
./tcp_receiver 5000 received_tcp.bin --expected-bytes 10000000 > receiver_result.csv
./tcp_sender 127.0.0.1 5000 test_data/payload.bin 5 > sender_result.csv
```

**Yöntem 2 — `--csv` parametresi ile:**
```bash
./tcp_receiver 5000 received_tcp.bin --expected-bytes 10000000 --csv receiver_result.csv
./tcp_sender 127.0.0.1 5000 test_data/payload.bin 5 --csv sender_result.csv
```

### Örnek Çıktılar

TCP güvenilir akış protokolü olduğu için UDP'ye özgü paket sayısı ve paket kaybı sütunları boş bırakılır:

- **Sender CSV (`sent_bytes,duration_s,send_rate_mbps,sent_packets,status`):**
```csv
sent_bytes,duration_s,send_rate_mbps,sent_packets,status
10000000,16.000512,4.999840,,OK
```

- **Receiver CSV (`received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status`):**
```csv
received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status
10000000,16.001200,4.999625,,,,OK
```

### `status` Değerleri
- `OK`: Transfer hatasız tamamlandı.
- `INCOMPLETE`: Kısmi veri aktarıldı ancak bağlantı/okuma/yazma hatası nedeniyle transfer yarım kaldı.
- `FAILED`: Bağlantı kurulamadı, dosya açılamadı veya hiç veri aktarılamadan transfer başarısız oldu.
- CSV çıktısının stdout'a veya `--csv` dosyasına yazılamaması ve bağlantı kapatma hataları da süreç çıkış kodunu başarısız yapar.

## 7. Kullanılan Harici Kaynaklar ve Araçlar

- **Derleyici:** GCC (C11 standardı, `-std=c11`)
- **Sistem API'leri:** Linux POSIX Sockets (`sys/socket.h`, `netinet/in.h`, `arpa/inet.h`, `netdb.h`), POSIX Clocks (`time.h` — `clock_gettime`, `CLOCK_MONOTONIC`, `nanosleep`)
- **Test ve Doğrulama Araçları:** `dd`, `cmp`, `sha256sum`
