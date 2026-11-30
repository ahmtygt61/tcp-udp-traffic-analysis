# Comparative Analysis of TCP and UDP Traffic

## Computer Networks — Project 13

Bu proje, Computer Networks dersi kapsamında TCP ve UDP
protokollerinin farklı ağ koşulları altındaki davranışlarını
karşılaştırmalı olarak incelemek amacıyla geliştirilmektedir.

TCP ve UDP kullanılarak aynı uygulama verisinin aktarılması,
elde edilen ağ trafiğinin Wireshark ile analiz edilmesi ve
deney sonuçlarının karşılaştırılması hedeflenmektedir.

## 1. Projenin Amacı

Projenin temel amacı, TCP ve UDP protokollerinin çalışma
mantığını teorik bilgilerin yanı sıra gerçek ağ deneyleri
üzerinden incelemektir.

Proje kapsamında aşağıdaki konular değerlendirilecektir:

- TCP bağlantı kurulum mekanizması
- TCP Sequence Number ve ACK mekanizmaları
- TCP retransmission davranışı
- UDP datagram yapısı
- UDP paket kayıpları
- TCP ve UDP header yapıları
- Protokol ek yükleri (Protocol Overhead)
- Veri aktarım süreleri
- Alıcıya ulaşan faydalı veri miktarı
- Efektif veri aktarım hızı (Goodput)
- Artan gönderim hızlarının etkileri
- Yapay paket kaybının protokollere etkileri

Elde edilen sonuçlar, her iki protokolün avantajları,
dezavantajları ve farklı ağ koşullarındaki davranışları
açısından değerlendirilecektir.

## 2. Proje Kapsamı

Proje kapsamında dört temel uygulama geliştirilecektir:

- TCP Sender
- TCP Receiver
- UDP Sender
- UDP Receiver

Tüm uygulamalar C programlama dili ve POSIX Socket API
kullanılarak geliştirilecektir.

TCP ve UDP uygulamalarında aynı test verisi kullanılacaktır.
Böylece protokoller mümkün olduğunca eşit deney koşulları
altında karşılaştırılabilecektir.

UDP uygulamasında paket kayıplarının tespit edilebilmesi
için her datagrama uygulama seviyesinde Sequence Number
eklenecektir.

UDP uygulamasına ACK veya otomatik yeniden gönderim
mekanizması eklenmeyecektir.

## 3. Kullanılacak Teknolojiler

| Teknoloji | Kullanım Amacı |
|---|---|
| C (C11) | Ağ uygulamalarının geliştirilmesi |
| GCC | Kaynak kodların derlenmesi |
| POSIX Socket API | TCP ve UDP iletişimi |
| Linux | Geliştirme ve deney ortamı |
| Makefile | Ortak derleme işlemleri |
| Wireshark | Ağ trafiğinin yakalanması ve analizi |
| tc/netem | Yapay paket kaybı oluşturulması |
| Git | Versiyon kontrolü |
| GitHub | Ekip çalışması ve proje yönetimi |
| CSV | Deney sonuçlarının kaydedilmesi |

## 4. Sistem Mimarisi

Proje, Sender ve Receiver olmak üzere iki temel ağ
bileşeninden oluşmaktadır.

Sender, belirlenen test verisini TCP veya UDP protokolü
üzerinden Receiver uygulamasına gönderecektir.

Receiver, gelen veriyi işleyecek ve ilgili ölçüm
sonuçlarını kaydedecektir.

Planlanan ağ yapısı:

    Sender                         Receiver
    Linux PC / VM                  Linux PC / VM
         |                              |
         +--------- Network ------------+
                       |
                Packet Loss
                  tc/netem

İlk geliştirme testleri localhost üzerinde yapılacaktır.

Nihai deneyler ise iki fiziksel bilgisayar veya iki
Linux sanal makine arasında gerçekleştirilecektir.

Ağ trafiği Wireshark kullanılarak kaydedilecektir.

## 5. Ortak Teknik Standartlar

TCP ve UDP uygulamalarının karşılaştırılabilir olması
için aşağıdaki ortak standartlar belirlenmiştir.

| Parametre | Değer |
|---|---|
| Programlama dili | C |
| C standardı | C11 |
| Compiler | GCC |
| İşletim sistemi | Linux |
| Socket API | POSIX Sockets |
| Varsayılan TCP portu | 5000 |
| Varsayılan UDP portu | 5001 |
| Varsayılan test verisi | 10.000.000 byte |
| Uygulama veri parçası | 1000 byte |
| UDP Sequence Number | 4 byte |
| Sequence Number başlangıcı | 0 |
| UDP payload boyutu | 1004 byte |
| Varsayılan UDP paket sayısı | 10000 |
| Varsayılan hedef gönderim hızı | 5 Mbps |
| Zaman ölçümü | CLOCK_MONOTONIC |
| Veri birimi | Byte |
| Zaman birimi | Saniye |
| Hız birimi | Mbps |
| Ölçüm çıktı formatı | CSV |

IP adresi, port, gönderilecek dosya ve hedef gönderim
hızı terminal üzerinden ayarlanabilir olacaktır.

Gönderim hızı faydalı uygulama verisi üzerinden
hesaplanacaktır.

TCP uygulamasındaki 1000 byte veri parçaları,
TCP segment boyutunu ifade etmemektedir.

## 6. UDP Paket Yapısı

UDP uygulamasında paket kayıplarının tespit edilmesi
için her datagramın payload kısmına Sequence Number
eklenecektir.

    +------------------+-------------------------+
    | Sequence Number  | Application Data        |
    | 4 byte           | 1000 byte               |
    +------------------+-------------------------+

Sequence Number alanı uint32_t veri tipi kullanılarak
oluşturulacaktır.

Sequence Number değerleri network byte order
formatında gönderilecektir.

UDP datagramının uygulama tarafından oluşturulan
payload boyutu tam veri parçaları için 1004 byte
olacaktır.

Sequence Number alanı faydalı uygulama verisine
dahil edilmeyecek, uygulama seviyesindeki ek yük
olarak değerlendirilecektir.

UDP header boyutu ayrıca incelenecektir.

## 7. Planlanan Proje Klasör Yapısı

    tcp-udp-traffic-analysis/
    |
    |-- src/
    |   |-- tcp/
    |   |   |-- sender.c
    |   |   +-- receiver.c
    |   |
    |   +-- udp/
    |       |-- sender.c
    |       +-- receiver.c
    |
    |-- scripts/
    |   |-- setup_network.sh
    |   |-- configure_loss.sh
    |   +-- reset_network.sh
    |
    |-- test_data/
    |
    |-- results/
    |   |-- tcp/
    |   |-- udp/
    |   +-- comparison/
    |
    |-- captures/
    |   |-- tcp/
    |   +-- udp/
    |
    |-- graphs/
    |
    |-- docs/
    |   |-- tcp_implementation.md
    |   |-- udp_implementation.md
    |   |-- network_setup.md
    |   |-- test_methodology.md
    |   |-- tcp_analysis.md
    |   |-- udp_analysis.md
    |   |-- overhead_analysis.md
    |   +-- findings.md
    |
    |-- report/
    |-- presentation/
    |-- Makefile
    |-- README.md
    +-- .gitignore

Klasörler ve dosyalar ilgili ekip üyeleri tarafından
geliştirme sürecinde oluşturulacaktır.

İhtiyaç halinde ilgili klasörlerin içerisinde ek
kaynak ve header dosyaları oluşturulabilir.

## 8. Kurulum

Projenin geliştirme ve test ortamı Linux olacaktır.

Ubuntu veya Debian tabanlı sistemlerde gerekli
araçlar aşağıdaki komutlarla kurulabilir:

```bash
sudo apt update
sudo apt install build-essential git wireshark iproute2
```

Ağ ortamının ön doğrulaması için isteğe bağlı
olarak iperf3 kurulabilir:

```bash
sudo apt install iperf3
```

Repository'nin bilgisayara indirilmesi:

```bash
git clone <repository-url>
cd tcp-udp-traffic-analysis
```

Repository adresi gerçek GitHub adresiyle
değiştirilmelidir.

## 9. Derleme

TCP ve UDP uygulamalarının geliştirilmesi
tamamlandıktan sonra ortak Makefile hazırlanacaktır.

Planlanan derleme komutları:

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

Derlenen dosyaları temizlemek:

```bash
make clean
```

Planlanan executable dosyaları:

- tcp_sender
- tcp_receiver
- udp_sender
- udp_receiver

Bu komutlar entegrasyon aşamasında doğrulanacaktır.

## 10. Ortak Test Verisinin Hazırlanması

TCP ve UDP deneylerinde aynı binary dosya
kullanılacaktır.

10.000.000 byte boyutunda test dosyası oluşturmak için:

```bash
mkdir -p test_data
dd if=/dev/urandom of=test_data/payload.bin bs=1000 count=10000
```

Dosya boyutunu kontrol etmek için:

```bash
wc -c test_data/payload.bin
```

Dosyanın SHA-256 değerini hesaplamak için:

```bash
sha256sum test_data/payload.bin
```

Test dosyası bir kez oluşturulacak ve karşılaştırmalı
deneylerde aynı dosya kullanılacaktır.

## 11. Planlanan Uygulama Kullanımı

Aşağıdaki komutlar ortak uygulama arayüzü olarak
belirlenmiştir.

### TCP Receiver

```bash
./tcp_receiver 5000 received_tcp.bin
```

### TCP Sender

```bash
./tcp_sender 127.0.0.1 5000 test_data/payload.bin 5
```

### UDP Receiver

```bash
./udp_receiver 5001 received_udp.bin 10000
```

### UDP Sender

```bash
./udp_sender 127.0.0.1 5001 test_data/payload.bin 5
```

Sender komutlarındaki son parametre hedef gönderim
hızını Mbps cinsinden ifade etmektedir.

UDP Receiver komutundaki son parametre beklenen
toplam UDP datagram sayısını ifade etmektedir.

127.0.0.1 adresi localhost testleri için kullanılacaktır.

Farklı bilgisayarlar arasında gerçekleştirilecek
deneylerde Receiver makinesinin gerçek IP adresi
kullanılacaktır.

Uygulamalar tamamlandıktan sonra kullanım komutları
doğrulanacaktır.

## 12. Deney Senaryoları

TCP ve UDP uygulamaları üç temel deney kategorisi
altında değerlendirilecektir.

### 12.1 Normal Ağ Koşulları

Yapay paket kaybı uygulanmadan veri aktarımı
gerçekleştirilecektir.

Transfer süresi, alınan veri miktarı ve efektif
veri aktarım hızı ölçülecektir.

### 12.2 Yapay Paket Kaybı

Linux tc/netem kullanılarak farklı paket kaybı
koşulları oluşturulacaktır.

TCP'nin retransmission davranışı ve UDP'nin
paket kaybına karşı davranışı incelenecektir.

### 12.3 Artan Gönderim Hızları

TCP ve UDP uygulamaları farklı hedef gönderim
hızlarında çalıştırılacaktır.

Gönderim hızının transfer süresi, paket kaybı
ve efektif veri aktarım hızına etkileri
değerlendirilecektir.

### 12.4 Planlanan Test Matrisi

| Test ID | Paket Kaybı | Hedef Hız |
|---|---:|---:|
| T01 | %0 | 5 Mbps |
| T02 | %1 | 5 Mbps |
| T03 | %5 | 5 Mbps |
| T04 | %10 | 5 Mbps |
| T05 | %0 | 1 Mbps |
| T06 | %0 | 10 Mbps |
| T07 | %0 | 50 Mbps |

Her deneyin hem TCP hem UDP için gerçekleştirilmesi
planlanmaktadır.

Deneylerin üç kez tekrarlanması hedeflenmektedir.

Gönderim hızları ağ ortamının kapasitesine göre
güncellenebilir.

Belirtilen paket kaybı değerleri yapılandırılan
hedef kayıp oranlarıdır. Gerçekleşen kayıp oranları
deney sonuçlarında ayrıca değerlendirilecektir.

## 13. Ölçüm Kriterleri

Deneylerde aşağıdaki ölçümler gerçekleştirilecektir:

- Gönderilen faydalı veri miktarı
- Alınan faydalı veri miktarı
- Gönderim süresi
- Alım süresi
- Gerçekleşen gönderim hızı
- Efektif veri aktarım hızı (Goodput)
- UDP gönderilen paket sayısı
- UDP benzersiz alınan paket sayısı
- UDP paket kayıp oranı
- TCP retransmission davranışı
- TCP ve UDP protokol ek yükleri

### 13.1 Goodput Hesabı

    Goodput (Mbps) =
    (Alınan faydalı veri miktarı x 8)
    / (Alım süresi x 1.000.000)

Goodput hesabında protokol header alanları ve
UDP Sequence Number alanı faydalı veriye
dahil edilmeyecektir.

### 13.2 UDP Paket Kayıp Oranı

    Paket kayıp oranı (%) =
    ((Gönderilen paket sayısı - Benzersiz alınan paket sayısı)
    / Gönderilen paket sayısı) x 100

Tekrarlanan paketler benzersiz alınan paket
sayısına tekrar eklenmeyecektir.

### 13.3 Zaman Ölçümü

Zaman ölçümleri CLOCK_MONOTONIC kullanılarak
gerçekleştirilecektir.

Gönderim süresi ilk veri gönderme işleminden
son veri gönderme işleminin tamamlanmasına
kadar ölçülecektir.

Alım süresi ilk faydalı verinin alınmasından
son faydalı verinin alınmasına kadar ölçülecektir.

Bağlantı kurulumu ve UDP timeout bekleme süresi
veri aktarım süresine dahil edilmeyecektir.

Başarısız veya eksik transferler ayrıca
belirtilecektir.

Geçersiz veya sıfır süreli ölçümlerden hız
hesaplanmayacaktır.

## 14. Ölçüm Çıktıları

Sender ve Receiver uygulamaları ölçüm sonuçlarını
ayrı CSV çıktıları olarak üretecektir.

Sender CSV formatı:

```csv
sent_bytes,duration_s,send_rate_mbps,sent_packets,status
```

Receiver CSV formatı:

```csv
received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status
```

TCP uygulamasında UDP'ye özgü paket sayısı ve
paket kaybı alanları boş bırakılabilecektir.

Deney numarası, tekrar numarası, hedef gönderim
hızı ve yapılandırılan paket kaybı oranı deney
aşamasında ayrıca kaydedilecektir.

## 15. Wireshark Analizi

### 15.1 TCP Analizi

TCP trafik kayıtlarında aşağıdaki konular
incelenecektir:

- Three-way handshake
- SYN, SYN-ACK ve ACK paketleri
- Sequence Number
- Acknowledgment Number
- TCP header alanları
- Retransmission paketleri
- Normal ve kayıplı ağ koşullarındaki davranış

### 15.2 UDP Analizi

UDP trafik kayıtlarında aşağıdaki konular
incelenecektir:

- UDP header alanları
- Source Port ve Destination Port
- UDP Length
- Uygulama seviyesindeki Sequence Number
- Gönderilen ve alınan paket sayıları
- Kayıp paketler
- Otomatik retransmission bulunmaması

### 15.3 Protocol Overhead Analizi

TCP ve UDP protokollerinin oluşturduğu ek yük
ayrı olarak değerlendirilecektir.

Analiz kapsamında:

- Transport header boyutları
- TCP bağlantı kurulum paketleri
- TCP acknowledgment paketleri
- TCP retransmission trafiği
- UDP Sequence Number ek yükü
- Alıcıya ulaşan faydalı uygulama verisi

incelenecektir.

Trafik kayıtları PCAPNG formatında saklanacaktır.

## 16. Deney Sonuçlarının Değerlendirilmesi

Deney sonuçları tablolar ve grafikler kullanılarak
karşılaştırılacaktır.

Karşılaştırmalar aşağıdaki konuları içerecektir:

- TCP ve UDP transfer süreleri
- Alıcıya ulaşan faydalı veri miktarı
- Paket kaybının veri aktarımına etkisi
- Goodput karşılaştırması
- Artan gönderim hızlarının etkileri
- Protokol ek yüklerinin karşılaştırılması

Sonuçlar gerçek deney verileri üzerinden
değerlendirilecektir.

Herhangi bir protokolün her koşulda daha hızlı
veya daha avantajlı olduğu varsayılmayacaktır.

Deney ortamının ve ölçüm yöntemlerinin
sınırlamaları ayrıca açıklanacaktır.

## 17. Ekip Üyeleri ve Görev Dağılımı

| Ekip Üyesi | Sorumluluk |
|---|---|
| Team Leader | Proje altyapısı, ortak standartlar, README, Makefile, entegrasyon, deney koordinasyonu ve final raporu |
| Hasan | TCP Sender ve Receiver geliştirme |
| Elif | UDP Sender ve Receiver geliştirme |
| Burak | Ağ test ortamı, yapay paket kaybı ve ortak deneyler |
| Ahmet | TCP trafik analizi ve protocol overhead karşılaştırması |
| Utku | UDP trafik analizi, karşılaştırma tabloları ve grafikler |

Her ekip üyesi kendi sorumluluk alanındaki
kaynak kodları, test sonuçlarını ve ilgili
dokümantasyonu hazırlayacaktır.

Görevlerin detayları GitHub Issues üzerinden
takip edilecektir.

## 18. Git ve GitHub Çalışma Düzeni

Proje geliştirme sürecinde Git ve GitHub
kullanılacaktır.

### 18.1 Branch Yapısı

- main
- develop
- feature/project-setup
- feature/tcp-application
- feature/udp-application
- feature/network-environment
- feature/integration
- test/network-environment
- analysis/tcp-traffic
- analysis/protocol-overhead
- analysis/udp-traffic
- analysis/experimental-results

Branch'ler ihtiyaç duyulduğunda oluşturulacaktır.

main branch projenin kararlı sürümünü,
develop branch ise geliştirme sürecinde
birleştirilen çalışmaları içerecektir.

### 18.2 Geliştirme Süreci

Her ekip üyesi develop branch üzerinden
kendi görevine ait branch'i oluşturacaktır.

Örnek:

```bash
git switch develop
git pull origin develop
git switch -c feature/tcp-application
```

Değişikliklerin kaydedilmesi:

```bash
git add .
git commit -m "Implement TCP sender"
git push -u origin feature/tcp-application
```

Görev tamamlandığında develop branch'e
Pull Request açılacaktır.

Pull Request'ler incelendikten sonra
develop branch'e birleştirilecektir.

Doğrudan main branch üzerinde geliştirme
yapılmayacaktır.

### 18.3 Commit Mesajları

Commit mesajları yapılan değişikliği açıkça
ifade etmelidir.

Örnek commit mesajları:

- Initialize project documentation
- Implement TCP sender
- Implement TCP receiver
- Add UDP sequence numbers
- Add packet loss configuration script
- Document network setup
- Analyze TCP retransmissions
- Add experimental comparison graphs
- Create project Makefile

## 19. Proje Geliştirme Aşamaları

1. GitHub altyapısının ve ortak standartların hazırlanması
2. TCP ve UDP uygulamalarının geliştirilmesi
3. Ağ test ortamının kurulması
4. Uygulamaların entegrasyonu ve Makefile hazırlanması
5. Ortak deneylerin gerçekleştirilmesi
6. TCP ve UDP trafik analizlerinin yapılması
7. Karşılaştırma tablolarının ve grafiklerin hazırlanması
8. Final raporunun ve sunumun hazırlanması
9. Canlı demonstrasyon hazırlığı

TCP uygulaması, UDP uygulaması ve ağ ortamı
birbirinden bağımsız olarak geliştirilecektir.

Nihai analizler proje kapsamında geliştirilen
gerçek uygulamaların trafik kayıtları üzerinden
gerçekleştirilecektir.

## 20. Proje Teslim İçeriği

Proje tamamlandığında aşağıdaki içerikler
teslim edilecektir:

- TCP ve UDP kaynak kodları
- Makefile
- Ağ yapılandırma scriptleri
- Kurulum ve çalıştırma talimatları
- Deney sonuçları
- Wireshark trafik kayıtları
- Açıklamalı ekran görüntüleri
- Karşılaştırma tabloları ve grafikler
- Proje raporu
- Ekip üyelerinin katkı açıklamaları
- Kullanılan kaynaklar ve araçlar
- Proje sunumu

## 21. Kaynaklar

Geliştirme sürecinde kullanılan harici kaynaklar,
kütüphaneler, dokümantasyonlar ve yapay zeka
araçları proje raporunda belirtilecektir.

Başlangıç referansları:

- RFC 9293 — Transmission Control Protocol
  https://www.rfc-editor.org/rfc/rfc9293
- RFC 768 — User Datagram Protocol
  https://www.rfc-editor.org/rfc/rfc768
- Linux Manual Pages
  https://man7.org/linux/man-pages/
- Wireshark Documentation
  https://www.wireshark.org/docs/
- Git Documentation
  https://git-scm.com/doc

## 22. Proje Durumu

Proje geliştirme aşamasındadır.

- [ ] Proje altyapısının hazırlanması
- [ ] TCP uygulamalarının geliştirilmesi
- [ ] UDP uygulamalarının geliştirilmesi
- [ ] Ağ ortamının kurulması
- [ ] Makefile hazırlanması
- [ ] Ortak deneylerin tamamlanması
- [ ] TCP trafik analizi
- [ ] UDP trafik analizi
- [ ] Protocol overhead analizi
- [ ] Grafiklerin hazırlanması
- [ ] Final raporunun hazırlanması
- [ ] Sunum ve demonstrasyon hazırlığı

Bu README dosyası geliştirme süreci boyunca
güncellenecektir.
