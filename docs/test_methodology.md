# TCP ve UDP Deney Metodolojisi

## Deney ortamı

Deneyler, Windows 11 üzerinde Hyper-V ile çalışan iki Ubuntu Server
24.04 sanal makinesi arasında gerçekleştirildi. Test ağı `eth1`
arayüzlerini kullandı. Sender `192.168.56.10`, Receiver `192.168.56.11`
adresindeydi. TCP için `5000`, UDP için `5001` portu kullanıldı.

Tüm koşularda aynı `test_data/payload.bin` dosyası kullanıldı.
Dosya boyutu 10.000.000 bayt. SHA-256 değeri:

```text
55720ea9a5fdd469cedbe29f0ccd66a585a20a9c3baa2d3133157d0c9e423876
```

## Koşullar ve sonuçlar

Her koşulda TCP ve UDP üçer kez çalıştırıldı. Tablodaki hızlar Receiver
CSV dosyalarındaki goodput değerlerinin üç tekrar üzerinden aritmetik
ortalamasıdır. UDP kaybı da üç tekrarın ortalamasıdır.

| Koşul | Yapay kayıp | Hedef hız (Mbit/s) | TCP goodput (Mbit/s) | UDP goodput (Mbit/s) | UDP kaybı |
|---|---:|---:|---:|---:|---:|
| T01 | %0 | 5 | 5,001 | 5,000 | %0,00 |
| T02 | %1 | 5 | 5,000 | 4,951 | %0,99 |
| T03 | %5 | 5 | 4,998 | 4,758 | %4,84 |
| T04 | %10 | 5 | 4,655 | 4,507 | %9,87 |
| T05 | %0 | 1 | 1,000 | 1,000 | %0,00 |
| T06 | %0 | 10 | 10,001 | 10,001 | %0,00 |
| T07 | %0 | 50 | 50,010 | 50,010 | %0,00 |

## Uygulama adımları

1. Sender'da kayıpsız koşullar için `./scripts/reset_network.sh`,
   kayıplı koşullar için `./scripts/configure_loss.sh 1`, `5` veya `10`
   komutu kullanıldı. `tc -s qdisc show dev eth1` ile ayar kontrol edildi.
   Netem, Sender'ın `eth1` arayüzünden çıkan trafiğe uygulandı.
2. Receiver'da `dumpcap` ile `eth1` üzerinden trafik kaydı başlatıldı.
   Filtre, Sender adresi ve ilgili protokolün portuyla sınırlandırıldı.
   Örneğin TCP için:

   ```bash
   sudo dumpcap -i eth1 -f 'host 192.168.56.10 and tcp port 5000' \
     -w /tmp/T01_run1_tcp_receiver.pcapng
   ```

   UDP için filtre `host 192.168.56.10 and udp port 5001` olarak değiştirildi.
3. Receiver uygulaması başlatıldı. TCP alıcısına beklenen dosya boyutu,
   UDP alıcısına ise beklenen 10.000 datagram bilgisi verildi.

   ```bash
   ./tcp_receiver 5000 /tmp/T01_run1_tcp_received.bin \
     --expected-bytes 10000000 --csv results/tcp/T01_run1_tcp_receiver.csv

   UDP_FIRST_TIMEOUT_S=60 ./udp_receiver 5001 /tmp/T01_run1_udp_received.bin 10000 \
     > results/udp/T01_run1_udp_receiver.csv
   ```

4. Alıcı hazır olduğunda Sender, ortak dosyayı ilgili koşulun hedef
   hızıyla gönderdi. Aşağıdaki komutlar T01'e aittir.

   ```bash
   ./tcp_sender 192.168.56.11 5000 test_data/payload.bin 5 \
     --csv results/tcp/T01_run1_tcp_sender.csv

   ./udp_sender 192.168.56.11 5001 test_data/payload.bin 5 \
     > results/udp/T01_run1_udp_sender.csv
   ```

5. Alıcı tamamlandıktan sonra yakalama durduruldu. CSV ve PCAPNG
   dosyaları koşul, tekrar, protokol ve taraf bilgisiyle adlandırıldı.
   İki tarafın CSV'leri ve Receiver PCAPNG'leri Sender reposunda
   birleştirildi. Toplam 42 koşu için 84 CSV ve 42 PCAPNG doğrulandı.

## Gözlemler ve sınırlamalar

- Kayıpsız koşullarda iki protokol de hedef hızlara yakın goodput
  değerleri verdi. UDP'de datagram kaybı ölçülmedi.
- TCP, kayıplı koşullarda da 10.000.000 baytın tamamını teslim etti.
  %10 yapay kayıpta üçüncü TCP tekrarı yaklaşık 19,95 saniye sürdü.
  İlk iki tekrarın yaklaşık 16 saniye sürmesi, koşular arası farkı gösterir.
- UDP kaybı, ayarlanan kayıp oranıyla birlikte arttı. Kayıplı UDP
  koşularında `incomplete` durumu eksik datagramları gösterdi.
- Trafik Receiver'da yakalandı. UDP kaybı, Sender ve Receiver CSV
  sayaçları üzerinden değerlendirildi. Yakalama sırasında düşen paket
  sayacı ile uygulamanın ölçtüğü UDP kaybı ayrı ölçümlerdir.
- Her iki VM aynı fiziksel bilgisayarda çalıştı. Ölçümler bu sanal
  ağdaki koşulları yansıtır.
- İlk TCP yakalama denemesinde repo klasörüne doğrudan yazarken izin
  hatası alındı. Sonraki yakalamalar `/tmp` altında başlatıldı ve
  tamamlanan kayıtlar repo klasörüne kopyalandı.

## Kayıtlar

- TCP ölçümleri: `results/tcp/`
- UDP ölçümleri: `results/udp/`
- TCP trafik kayıtları: `captures/tcp/`
- UDP trafik kayıtları: `captures/udp/`

## Ekran görüntüsü

![T01 ve T04 ilk tekrar sonuçları](t01-t04-sonuclar.png)
