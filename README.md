# Comparative Analysis of TCP and UDP Traffic

## Computer Networks — Project 13

Bu proje, TCP ve UDP protokollerinin farklı ağ koşulları altındaki davranışlarını gerçek ağ deneyleri üzerinden karşılaştırmak amacıyla geliştirilmiştir.

C11 ve POSIX Socket API kullanılarak geliştirilen TCP ve UDP uygulamalarıyla aynı binary dosya aktarılmış; aktarım süreleri, paket kayıpları, goodput, protokol ek yükleri ve ağ trafiği karşılaştırmalı olarak incelenmiştir.

## 1. Projenin Özellikleri

- TCP Sender ve Receiver uygulamaları
- UDP Sender ve Receiver uygulamaları
- Hedef gönderim hızına göre pacing mekanizması
- UDP Sequence Number ile paket kaybı tespiti
- CSV formatında ölçüm çıktıları
- tc/netem ile yapay paket kaybı
- Wireshark ile TCP ve UDP trafik analizi
- Protocol overhead karşılaştırması
- 42 gerçek ağ deneyi
- 84 ham CSV ölçüm dosyası
- 42 PCAPNG trafik kaydı
- 15 Wireshark ekran görüntüsü
- 5 karşılaştırma grafiği

## 2. Kullanılan Teknolojiler

| Teknoloji | Kullanım amacı |
|---|---|
| C11 | Ağ uygulamalarının geliştirilmesi |
| GCC | Kaynak kodların derlenmesi |
| POSIX Socket API | TCP ve UDP iletişimi |
| Linux / Ubuntu | Geliştirme ve test ortamı |
| Hyper-V | Sanal ağ ortamı |
| Makefile | Ortak derleme işlemleri |
| Wireshark / tshark / dumpcap | Trafik yakalama ve analiz |
| tc/netem | Yapay paket kaybı |
| Python | Test otomasyonu ve veri analizi |
| PowerShell / .NET | Grafik üretimi |
| Git / GitHub | Versiyon kontrolü ve ekip yönetimi |

## 3. Sistem Mimarisi

Proje, Sender ve Receiver olmak üzere iki temel bileşenden oluşmaktadır.

```text
Sender VM                              Receiver VM
192.168.56.10                          192.168.56.11
     |                                      |
     |------ Hyper-V Private Switch --------|
     |                                      |
  tc/netem                            Traffic Capture
  Packet Loss                         Wireshark
```

Gerçek ağ deneyleri, Hyper-V üzerinde çalışan iki Ubuntu Server 24.04 sanal makinesi arasında gerçekleştirilmiştir. Yapay paket kaybı Sender makinesinin çıkış arayüzüne uygulanmış, trafik kayıtları Receiver makinesinde alınmıştır.

TCP güvenilir ve bağlantı yönelimli veri aktarımı sağlar. UDP uygulamasında otomatik yeniden gönderim veya ACK mekanizması bulunmaz.

## 4. Ortak Teknik Standartlar

| Parametre | Değer |
|---|---|
| TCP portu | 5000 |
| UDP portu | 5001 |
| Ortak test verisi | 10.000.000 byte |
| Uygulama veri parçası | 1000 byte |
| UDP Sequence Number | 4 byte |
| Sequence Number başlangıcı | 0 |
| Tam UDP payload boyutu | 1004 byte |
| Ortak testte UDP paket sayısı | 10000 |
| Temel hedef gönderim hızı | 5 Mbps |
| Zaman ölçümü | CLOCK_MONOTONIC |
| Ölçüm çıktı formatı | CSV |

TCP uygulamasındaki 1000 byte veri parçaları, TCP segment boyutunu ifade etmez.

### UDP Datagram Yapısı

```text
+------------------+----------------------+
| Sequence Number  | Application Data     |
| 4 byte           | 1000 byte            |
+------------------+----------------------+
```

Sequence Number alanı `uint32_t` veri tipiyle ve network byte order formatında gönderilir. Bu alan faydalı uygulama verisine dahil edilmez.

## 5. Proje Klasör Yapısı

```text
tcp-udp-traffic-analysis/
├── src/
│   ├── tcp/
│   └── udp/
├── scripts/
├── test_data/
│   └── payload.bin
├── results/
│   ├── tcp/
│   ├── udp/
│   └── comparison/
├── captures/
│   ├── tcp/
│   └── udp/
├── graphs/
├── docs/
├── tests/
├── Makefile
├── README.md
└── .gitignore
```

## 6. Kurulum

Ubuntu veya Debian tabanlı Linux sistemlerinde gerekli araçlar:

```bash
sudo apt update
sudo apt install build-essential git python3 wireshark tshark iproute2 iperf3
```

Repository'nin indirilmesi:

```bash
git clone -b develop https://github.com/ahmtygt61/tcp-udp-traffic-analysis.git
cd tcp-udp-traffic-analysis
```

Windows kullanıcıları projeyi WSL üzerinde çalıştırabilir. Performans testlerinde veri dosyalarının Linux dosya sistemi üzerinde tutulması önerilir.

## 7. Derleme

Tüm uygulamaları derlemek:

```bash
make
```

Yalnızca TCP uygulamalarını derlemek:

```bash
make tcp
```

Yalnızca UDP uygulamalarını derlemek:

```bash
make udp
```

Derleme çıktılarını temizlemek:

```bash
make clean
```

Oluşturulan uygulamalar:

- `tcp_sender`
- `tcp_receiver`
- `udp_sender`
- `udp_receiver`

Uygulamalar C11 standardında `-O2 -Wall -Wextra -Wpedantic -Werror` seçenekleriyle derlenmektedir.

## 8. Ortak Test Verisi

Karşılaştırmalı deneylerde kullanılan `test_data/payload.bin` dosyası repository içerisinde bulunmaktadır. Aynı deneyleri tekrarlamak için bu dosya değiştirilmeden kullanılmalıdır.

```bash
wc -c test_data/payload.bin
sha256sum test_data/payload.bin
```

Dosya boyutu:

```text
10000000 byte
```

SHA-256:

```text
55720ea9a5fdd469cedbe29f0ccd66a585a20a9c3baa2d3133157d0c9e423876
```

Localhost testleri için Linux dosya sistemi üzerinde bir çalışma dizini hazırlamak önerilir:

```bash
mkdir -p /tmp/tcpudp-demo
cp test_data/payload.bin /tmp/tcpudp-demo/payload.bin
```

## 9. Uygulamaların Çalıştırılması

Sender ve Receiver ayrı terminallerde çalıştırılır. Her iki terminal de repository kök dizininde olmalıdır. Önce Receiver, ardından Sender başlatılır.

### 9.1 TCP Receiver

```bash
./tcp_receiver 5000 /tmp/tcpudp-demo/received_tcp.bin --expected-bytes 10000000
```

### 9.2 TCP Sender

```bash
./tcp_sender 127.0.0.1 5000 /tmp/tcpudp-demo/payload.bin 5
```

### 9.3 UDP Receiver

```bash
UDP_FIRST_TIMEOUT_S=120 ./udp_receiver 5001 /tmp/tcpudp-demo/received_udp.bin 10000
```

### 9.4 UDP Sender

```bash
./udp_sender 127.0.0.1 5001 /tmp/tcpudp-demo/payload.bin 5
```

Sender komutlarındaki son parametre hedef gönderim hızını Mbps cinsinden belirtir. UDP Receiver komutundaki son parametre beklenen datagram sayısıdır.

UDP Receiver mevcut çıktı dosyasının üzerine yazmaz. Tekrarlanan deneylerde farklı bir çıktı dosyası adı kullanılmalıdır.

İki farklı makine arasında aktarım yapılırken `127.0.0.1` yerine Receiver makinesinin test ağı IP adresi kullanılmalıdır.

### 9.5 Dosya Bütünlüğü Kontrolü

Kayıpsız aktarım tamamlandıktan sonra:

```bash
cmp test_data/payload.bin /tmp/tcpudp-demo/received_tcp.bin && echo "TCP PASS"
cmp test_data/payload.bin /tmp/tcpudp-demo/received_udp.bin && echo "UDP PASS"
```

```bash
sha256sum test_data/payload.bin /tmp/tcpudp-demo/received_tcp.bin /tmp/tcpudp-demo/received_udp.bin
```

## 10. Deney Senaryoları

| Test ID | Yapılandırılan paket kaybı | Hedef hız |
|---|---:|---:|
| T01 | %0 | 5 Mbps |
| T02 | %1 | 5 Mbps |
| T03 | %5 | 5 Mbps |
| T04 | %10 | 5 Mbps |
| T05 | %0 | 1 Mbps |
| T06 | %0 | 10 Mbps |
| T07 | %0 | 50 Mbps |

Her senaryo TCP ve UDP için üç kez tekrarlanmıştır.

Toplam deney sayısı: 7 × 2 × 3 = 42.

Ağ ortamının kurulması, yapay paket kaybının uygulanması ve deneylerin tekrarlanması için [Ağ Kurulumu](docs/network_setup.md) ve [Test Metodolojisi](docs/test_methodology.md) dokümanları kullanılabilir.

## 11. Ölçüm Yöntemleri

### Goodput

```text
Goodput (Mbps) = (Alınan faydalı byte × 8)
                 / (Alım süresi × 1.000.000)
```

TCP/UDP başlıkları ve UDP Sequence Number alanı faydalı veri hesabına dahil edilmez.

### UDP Paket Kaybı

```text
Kayıp (%) = (Gönderilen paket - Benzersiz alınan paket)
            / Gönderilen paket × 100
```

UDP Receiver kayıp hesabını beklenen paket sayısına göre yapar. Nihai deney analizinde gerçek Sender paket sayısı kullanılarak sonuçlar doğrulanmıştır.

TCP retransmission sayısı ile UDP uygulama verisi kaybı aynı ölçüm değildir.

### Süre Ölçümü

Gönderim ve alım süreleri `CLOCK_MONOTONIC` ile ölçülür. TCP bağlantı kurulumu ve UDP timeout bekleme süreleri veri aktarım süresine dahil edilmez.

## 12. CSV Çıktıları

Sender:

```csv
sent_bytes,duration_s,send_rate_mbps,sent_packets,status
```

Receiver:

```csv
received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status
```

TCP uygulamasında UDP'ye özgü paket sayısı ve kayıp sütunları boş bırakılır.

CSV çıktıları standart çıktı yönlendirmesiyle kaydedilebilir:

```bash
./tcp_sender 127.0.0.1 5000 /tmp/tcpudp-demo/payload.bin 5 > /tmp/tcp_sender.csv
```

TCP uygulamaları ayrıca `--csv` parametresini destekler.

TCP durum değerleri: `OK`, `INCOMPLETE`, `FAILED`.

UDP durum değerleri: `complete`, `incomplete`, `no_data`, `error`.

Sender'ın başarılı sonucu tek başına dosyanın alıcıya eksiksiz teslim edildiğini kanıtlamaz.

## 13. Temel Deney Bulguları

Aşağıdaki değerler 5 Mbps hedef hızındaki üç tekrarın ortalamasıdır.

| Paket kaybı | TCP Goodput (Mbps) | UDP Goodput (Mbps) | UDP gerçek kayıp |
|---|---:|---:|---:|
| %0 | 5,0009 | 5,0000 | %0 |
| %1 | 5,0004 | 4,9511 | %0,987 |
| %5 | 4,9985 | 4,7584 | %4,843 |
| %10 | 4,6548 | 4,5071 | %9,873 |

- TCP bütün ortak deneylerde beklenen 10.000.000 byte veri miktarını teslim etmiştir.
- UDP'de yapay paket kaybı arttıkça alınan faydalı veri miktarı azalmıştır.
- Kayıpsız koşullarda her iki protokolün goodput değerleri hedef gönderim hızına yakın gerçekleşmiştir.
- TCP, %10 kayıp koşulunda daha değişken aktarım süreleri göstermiştir.
- UDP'nin başlık ve kontrol trafiği yükü Receiver kayıtlarında TCP'den daha düşük ölçülmüştür.

Sonuçlar kullanılan düşük gecikmeli sanal ağ ortamına özgüdür. Herhangi bir protokolün bütün ağ koşullarında üstün olduğu sonucuna varılmamıştır.

## 14. Grafikler

- [Transfer Süresi Karşılaştırması](graphs/transfer_duration_comparison.png)
- [Paket Kaybı ve Alınan Faydalı Veri](graphs/loss_vs_received_data.png)
- [Paket Kaybı ve Goodput](graphs/loss_vs_goodput.png)
- [Hedef Hız ve Goodput](graphs/target_rate_vs_goodput.png)
- [Protocol Overhead Karşılaştırması](graphs/protocol_overhead_comparison.png)

![Protocol Overhead Comparison](graphs/protocol_overhead_comparison.png)

## 15. Genel Testler

UDP otomatik testleri:

```bash
python3 tests/test_udp.py
```

12 test grubunun tamamı başarılı şekilde doğrulanmıştır.

Final entegrasyon testleri 12 Aralık 2026 tarihinde temiz repository kopyasında gerçekleştirilmiştir.

| Test | Sonuç |
|---|---|
| Makefile derleme komutları | PASS |
| Derleyici uyarısı kontrolü | PASS |
| Ortak test verisi boyutu ve SHA-256 | PASS |
| UDP otomatik testleri | 12/12 PASS |
| TCP normal aktarım | PASS |
| UDP normal aktarım — Linux dosya sistemi | PASS |
| TCP dosya bütünlüğü | PASS |
| UDP dosya bütünlüğü | PASS |
| TCP eksik veri tespiti | PASS |

TCP eksik veri testinde 10.000 byte bekleyen Receiver'a 5.000 byte gönderilmiş ve Receiver doğru şekilde `INCOMPLETE` sonucu üretmiştir.

### WSL Ortam Notu

Windows dosya sistemi (`/mnt/c`) üzerinde gerçekleştirilen ilk UDP final testinde %14,77 paket kaybı gözlemlenmiştir. Veri dosyaları Linux dosya sistemine (`/tmp`) taşındığında tekrarlanan test %0 paket kaybıyla tamamlanmış ve SHA-256 doğrulaması başarılı olmuştur.

Dosya sistemi performansı olası bir etken olmakla birlikte paket kaybının kesin nedeni bağımsız olarak doğrulanmamıştır.

## 16. Ölçüm Sınırlamaları

- Gerçek ağ deneyleri aynı fiziksel bilgisayardaki iki sanal makine arasında gerçekleştirilmiştir.
- Yapay paket kaybı yalnızca Sender çıkış yönüne uygulanmıştır.
- Trafik kayıtları Receiver tarafında alınmıştır. Sender tarafında düşürülen paketler bu kayıtlarda görünmez.
- GRO mekanizması yakalanan TCP çerçevelerinin sayısını ve başlık ölçümlerini etkileyebilir.
- Overhead grafiklerinde Receiver kayıtlarına dayalı ölçümler kullanılmıştır. Gönderici tarafındaki tahmini maliyetler ayrı değerlendirilmiştir.
- Deneyler her koşul için üç tekrarla sınırlıdır.

## 17. Ekip Üyeleri ve Görev Dağılımı

| Ekip üyesi | Sorumluluk |
|---|---|
| Ahmet Yiğit | Takım liderliği, proje altyapısı, teknik standartlar, Makefile, entegrasyon ve final teslimat |
| Hasan | TCP Sender ve Receiver |
| Elif | UDP Sender ve Receiver |
| Burak | Ağ ortamı ve ortak deneyler |
| Ahmet Öztürk | TCP trafik analizi ve protocol overhead |
| Utku | UDP trafik analizi, deney tabloları ve grafikler |

Görev dağılımı, geliştirme süreci ve kod incelemeleri GitHub Issues, commit geçmişi ve Pull Request'ler üzerinden takip edilmiştir.