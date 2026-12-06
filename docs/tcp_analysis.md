# Wireshark ile TCP Trafiğinin Analizi

Bu doküman, proje kapsamında C11 / POSIX Socket API ile geliştirilen `tcp_sender` ve `tcp_receiver` uygulamalarının gerçek ağ deneylerinden elde edilen 21 adet TCP `.pcapng` trafik kaydının (`captures/tcp/`) Wireshark / `tshark` ile incelenmesini, elde edilen sayısal bulguları ve TCP'nin güvenilir veri aktarım mekanizmalarının gerçek paketler üzerinden değerlendirilmesini içerir.

---

## 1. Analiz Kapsamı ve Ortam Özeti

Tüm analizler, `docs/test_methodology.md` kapsamında Hyper-V üzerindeki iki Ubuntu Server 24.04 sanal makinesi arasında gerçekleştirilen deneylerin gerçek trafik kayıtlarına dayanmaktadır:

| Parametre | Değer |
|---|---|
| Sender IP / Port | `192.168.56.10` / Dinamik kaynak portu (ephemeral) |
| Receiver IP / Port | `192.168.56.11` / TCP `5000` |
| Test Arayüzü | `eth1` |
| Yakalama Noktası | Receiver VM (`dumpcap -i eth1 -f 'host 192.168.56.10 and tcp port 5000'`) |
| Yapay Paket Kaybı | Sender `eth1` çıkışında (egress) `tc netem` (%0, %1, %5, %10) |
| Aktarılan Dosya | `test_data/payload.bin` (10.000.000 byte, 1000 byte uygulama parçaları) |
| İncelenen Kayıt Sayısı | 7 test koşulu (T01–T07) × 3 tekrar = **21 adet `.pcapng`**, 42 `.csv`, 18 `_qdisc.txt` |

> **Ölçüm Gözlemi — Yakalama Konumu ve Port 5000 Çözümlemesi:**
> 1. Trafik kayıtları **Receiver** tarafında alındığı ve `tc netem` **Sender** çıkışında paket düşürdüğü için, düşürülen orijinal segmentler Receiver PCAPNG dosyasında yer almaz. Kayıp izleri Receiver'da `[TCP Previous segment not captured]`, `[TCP Dup ACK]`, SACK seçenekleri, `[TCP Fast Retransmission]`, `[TCP Retransmission]` ve Sender tarafındaki `_qdisc.txt` drop sayaçları üzerinden birlikte değerlendirilmiştir.
> 2. TCP port `5000` Wireshark'ta varsayılan olarak GSM `IPA` / `RSL` çözümleyicileriyle (dissector) eşleştirilebildiğinden, rastgele binary veri taşıyan bazı paketler Wireshark'ta `IPA` veya `RSL` (hatta *Malformed Packet*) etiketiyle görünebilir. Bu durum TCP katmanında bir bozulma değildir; *Analyze → Decode As → TCP port 5000 → Data* seçilerek tüm trafik saf TCP olarak görüntülenebilir.

---

## 2. Kullanılan Wireshark Filtreleri

Analiz sırasında Wireshark ve `tshark` üzerinde kullanılan temel ve yardımcı görüntüleme (display) filtreleri aşağıdaki tabloda belgelenmiştir:

| Wireshark Filtresi | Kullanım Amacı |
|---|---|
| `tcp.port == 5000` | Deney uygulamasına ait tüm TCP paketlerini (Sender ↔ Receiver) süzmek |
| `tcp.flags.syn == 1` | Three-way handshake aşamasındaki `SYN` ve `SYN, ACK` paketlerini listelemek |
| `tcp.flags.fin == 1` | Bağlantı sonlandırma (`FIN`) paketlerini tespit etmek |
| `tcp.flags.reset == 1` | Beklenmedik bağlantı sıfırlaması (`RST`) olup olmadığını doğrulamak (tüm 21 koşuda `0`) |
| `tcp.analysis.retransmission` | Wireshark'ın yeniden iletim olarak işaretlediği tüm TCP segmentlerini listelemek (Fast Retransmission dahil) |
| `tcp.analysis.fast_retransmission` | Yalnızca hızlı yeniden iletim (Fast Retransmission) paketlerini süzmek |
| `tcp.analysis.retransmission && !tcp.analysis.fast_retransmission` | Fast Retransmission dışındaki (RTO / zaman aşımı kaynaklı) yeniden iletimleri ayırmak |
| `tcp.analysis.duplicate_ack` | Kayıp/boşluk nedeniyle alıcının ürettiği yinelenen ACK (Duplicate ACK) paketlerini görmek |
| `tcp.analysis.lost_segment` | Alıcı yakalamasında arada atlanan (`Previous segment not captured`) boşlukları tespit etmek |
| `tcp.analysis.out_of_order` | Kısa sürede boşluğu dolduran ve Wireshark'ın Out-of-Order olarak sınıflandırdığı paketleri incelemek |
| `tcp.options.sack_le` | Selective Acknowledgment (SACK) bloğu taşıyan alıcı ACK paketlerini listelemek |
| `tcp.hdr_len > 32` | Standart Timestamps (32 byte) dışında ek seçenek (SYN seçenekleri veya SACK) içeren paketleri görmek |

---

## 3. Three-Way Handshake (Üç Yönlü El Sıkışma) Analizi

TCP bağlantı yönelimli (connection-oriented) bir protokol olduğundan uygulama verisi aktarılmadan önce Sender (`connect()`) ve Receiver (`accept()`) arasında RFC 9293 uyumlu üç yönlü el sıkışma gerçekleşir. `T01_run1_tcp_receiver.pcapng` kaydındaki ilk üç çerçeve bu mekanizmayı açıkça göstermektedir:

| Frame | Zaman (s) | Δt (µs) | Yön | Bayraklar | Rel. Seq | Raw Seq | Rel. Ack | Raw Ack | Len | Header (B) | Window (Hesap.) | Seçenekler (Options) |
|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| **1** | 0.000000 | — | `192.168.56.10:36338 → 192.168.56.11:5000` | `[SYN]` | `0` | `2937158031` | `0` | `0` | 0 | 40 | 64.240 | `MSS=1460, SACK_PERM, TSval=216180887, TSecr=0, WS=128 (shift=7)` |
| **2** | 0.000054 | 53,8 | `192.168.56.11:5000 → 192.168.56.10:36338` | `[SYN, ACK]` | `0` | `2482246149` | `1` | `2937158032` | 0 | 40 | 65.160 | `MSS=1460, SACK_PERM, TSval=2385794918, TSecr=216180887, WS=128 (shift=7)` |
| **3** | 0.000469 | 414,9 | `192.168.56.10:36338 → 192.168.56.11:5000` | `[ACK]` | `1` | `2937158032` | `1` | `2482246150` | 0 | 32 | 64.256 (`502×128`) | `NOP, NOP, TSval=216180888, TSecr=2385794918` |

### Paketlerin Adım Adım Açıklaması
1. **SYN (Frame #1):** Sender (`192.168.56.10:36338`), Receiver'ın dinlediği `5000` portuna `SYN` bayrağı (`0x002`) set edilmiş ilk paketi gönderir. Rastgele bir başlangıç sıra numarası (ISN = `2937158031`, göreli `0`) seçer ve desteklediği yetenekleri ilan eder: maksimum segment boyutu `MSS = 1460` byte, seçici onaylama (`SACK_PERM`), zaman damgaları (`Timestamps`) ve pencere ölçekleme faktörü `2^7 = 128` (`WS = 7`).
2. **SYN, ACK (Frame #2):** Receiver, 53,8 µs sonra `SYN` ve `ACK` bayrakları (`0x012`) birlikte set edilmiş yanıtı döner. Kendi başlangıç sıra numarasını (`ISN = 2482246149`, göreli `0`) bildirir ve `Acknowledgment Number = 2937158032` (`ISN_sender + 1`, göreli `1`) göndererek istemcinin `SYN` paketini onaylar. `SYN` bayrağı uygulama verisi taşımasa da (`Len = 0`) güvenilir iletim için 1 mantıksal sıra numarası tüketir.
3. **ACK (Frame #3):** Sender, 414,9 µs sonra `ACK` bayrağı (`0x010`) ile sunucunun `SYN` paketini onaylar (`Ack = 2482246150 = ISN_receiver + 1`, göreli `1`). Bu andan itibaren her iki uç `ESTABLISHED` durumuna geçer; ilk gidiş-dönüş süresi (`iRTT`) **468,8 µs (0,47 ms)** olarak ölçülmüştür. Window Scale (`×128`) bu paketten itibaren devreye girer (header'daki `502` değeri `502 × 128 = 64.256` byte olarak yorumlanır).

> **Not:** `src/tcp/sender.c` ve `src/tcp/receiver.c` tasarımına uygun olarak bağlantı kurulumu (`connect`/`accept`) veri aktarım süresi ölçümüne dahil edilmemiştir; ilk veri segmenti el sıkışmadan 59 µs sonra Frame #4 ile başlar.

![Three-way handshake: SYN, SYN-ACK ve ACK paketleri](../captures/tcp/screenshots/01_three_way_handshake.png)
*Şekil 1: `T01_run1_tcp_receiver.pcapng` kaydında Three-Way Handshake (Frame #1 SYN, #2 SYN-ACK, #3 ACK) ve Frame #1'in TCP seçenekleri (MSS, SACK_PERM, Timestamps, Window Scale).*

---

## 4. TCP Header Alanlarının İncelenmesi

`T01_run1_tcp_receiver.pcapng` kaydındaki **Frame #4** (ilk uygulama veri segmenti: `Seq=1, Ack=1, Len=1000`) ve **Frame #1** (`SYN`) incelendiğinde gözlemlenen gerçek TCP başlık alanları şöyledir:

| TCP Header Alanı | Boyut | Frame #4 Gerçek Değeri | Görevi ve Gözlem |
|---|---:|---|---|
| **Source Port** | 16 bit (2 B) | `36338` | Gönderici uygulamanın geçici (ephemeral) portu |
| **Destination Port** | 16 bit (2 B) | `5000` | `tcp_receiver` dinleme portu |
| **Sequence Number** | 32 bit (4 B) | `2937158032` (Rel: `1`) | Bu segmentteki ilk uygulama veri byte'ının akış içindeki konumu |
| **Acknowledgment Number** | 32 bit (4 B) | `2482246150` (Rel: `1`) | Karşı taraftan beklenen bir sonraki sıra numarası |
| **Data Offset (Header Length)** | 4 bit | `8` → **32 byte** | 32-bitlik sözcük cinsinden TCP başlık uzunluğu (minimum `5` = 20 B) |
| **Reserved + Control Flags** | 12 bit | `0x018` (`PSH, ACK`) | Kontrol bayrakları (`CWR, ECE, URG, ACK, PSH, RST, SYN, FIN`). `PSH`, çekirdeğe verinin üst uygulamaya bekletilmeden iletilmesini işaret eder |
| **Window Size** | 16 bit (2 B) | `502` (Hesap: `64.256` B) | Akış kontrolü (flow control) için reklam edilen alım penceresi (`502 × 128`) |
| **Checksum** | 16 bit (2 B) | `0x5c6e` | TCP başlığı + payload + IPv4 pseudo-header bütünlük doğrulaması |
| **Urgent Pointer** | 16 bit (2 B) | `0` | `URG` bayrağı set edilmediğinden kullanılmıyor |
| **Options (Değişken)** | 0–40 B | **12 byte** (`NOP, NOP, Timestamps`) | Sabit 20 B başlığa eklenen opsiyonel alanlar |

### Tüm Kayıtlarda Gözlemlenen TCP Başlık Boyutu Değişimi
Minimum TCP başlığı 20 byte olmasına karşın, Linux TCP yığını tüm bağlantılarda TCP seçeneklerini etkinleştirdiği için 21 kaydın tamamında dört farklı başlık uzunluğu gözlemlenmiştir:

| TCP Header Boyutu | Data Offset | Hangi Paketlerde Görülür? | İçerdiği Seçenekler |
|---:|---:|---|---|
| **40 byte** | 10 | Her koşudaki 2 adet `SYN` ve `SYN, ACK` paketi | `MSS` (4 B) + `SACK_PERM` (2 B) + `Timestamps` (10 B) + `NOP` (1 B) + `WScale` (3 B) = 20 B |
| **32 byte** | 8 | Tüm normal veri, saf ACK ve FIN paketleri | `NOP` (1 B) + `NOP` (1 B) + `Timestamps` (10 B) = 12 B |
| **44 byte** | 11 | Kayıplı koşullarda (T02–T04) 1 SACK bloğu taşıyan Receiver ACK'leri | 12 B Timestamps + `NOP` (1 B) + `NOP` (1 B) + `SACK` (10 B: 1 adet `SLE–SRE` çifti) = 24 B |
| **52 byte** | 13 | Kayıplı koşullarda 2 ayrı SACK bloğu taşıyan Receiver ACK'leri | 12 B Timestamps + `NOP` + `NOP` + `SACK` (18 B: 2 adet `SLE–SRE` çifti) = 32 B |

> **MSS ve Efektif Segment Boyutu İlişkisi:** Handshake'te ilan edilen `MSS = 1460` byte (`1500 B Ethernet MTU - 20 B IPv4 - 20 B temel TCP`), her veri paketinde **12 byte Timestamps** seçeneği bulunduğu için veri aşamasında efektif olarak **`1460 - 12 = 1448` byte** olmuştur. Bu değer tüm kayıtlarda tam dolu segment uzunluğu olarak (`Len = 1448` veya birleşik katları `2896`, `4344`, ...) doğrudan doğrulanmıştır.

![Frame #4 TCP header alanları ve seçenekleri](../captures/tcp/screenshots/02_tcp_header_details.png)
*Şekil 2: `T01_run1_tcp_receiver.pcapng` Frame #4 üzerinde TCP header alanları (`Header Length: 32 bytes`, `Flags: PSH, ACK`, `Window`, `Options: Timestamps`).*

---

## 5. Sequence Number ve Acknowledgment Number Mekanizması

TCP paketleri değil, **byte akışını (byte stream)** numaralandırır. Gönderilen her veri segmentindeki `Sequence Number`, o segmentin taşıdığı ilk byte'ın akıştaki indeksini; alıcının döndüğü `Acknowledgment Number` ise alıcının eksiksiz teslim aldığı son byte'tan **bir sonraki beklenen byte'ı** (`Ack = Seq + Len`) belirtir.

`T01_run1_tcp_receiver.pcapng` kaydındaki ilk veri segmentleri ve karşılık gelen ACK'ler bu mekanizmayı birebir kanıtlamaktadır:

| Frame | Zaman (s) | Yön | Bayraklar | Rel. Seq | Len (B) | Rel. Ack | Hesaplanan İlişki |
|---:|---:|---|---|---:|---:|---:|---|
| **4** | 0.000528 | Sender → Receiver | `[PSH, ACK]` | `1` | 1000 | `1` | 1..1000 arası ilk 1000 byte gönderildi (`Next Seq = 1001`) |
| **5** | 0.000537 | Receiver → Sender | `[ACK]` | `1` | 0 | `1001` | `1 + 1000 = 1001` → İlk 1000 byte onaylandı |
| **6** | 0.002375 | Sender → Receiver | `[PSH, ACK]` | `1001` | 1000 | `1` | 1001..2000 arası ikinci 1000 byte gönderildi |
| **7** | 0.002409 | Receiver → Sender | `[ACK]` | `1` | 0 | `2001` | `1001 + 1000 = 2001` → 2000 byte kümülatif onaylandı |
| **8** | 0.003899 | Sender → Receiver | `[PSH, ACK]` | `2001` | 1000 | `1` | 2001..3000 arası üçüncü 1000 byte gönderildi |
| **9** | 0.003942 | Receiver → Sender | `[ACK]` | `1` | 0 | `3001` | `2001 + 1000 = 3001` → 3000 byte kümülatif onaylandı |
| **10** | 0.005587 | Sender → Receiver | `[PSH, ACK]` | `3001` | 1000 | `1` | 3001..4000 arası dördüncü 1000 byte gönderildi |
| **11** | 0.005612 | Receiver → Sender | `[ACK]` | `1` | 0 | `4001` | `3001 + 1000 = 4001` → 4000 byte kümülatif onaylandı |

### Temel Gözlemler
- **Tek yönlü veri akışında Receiver Seq sabitliği:** Uygulama yalnızca Sender → Receiver yönünde veri aktardığından, Receiver'ın gönderdiği binlerce `ACK` paketinde `Seq` değeri bağlantının sonundaki `FIN` paketine kadar sabit `1` olarak kalır.
- **Alım penceresinin (Receive Window) büyümesi:** Receiver tarafı veriyi hızla okuyup boşalttıkça Linux TCP auto-tuning mekanizması alım penceresini Frame #5'te `67.072` B'dan Frame #7'de `69.888` B'a, Frame #9'da `72.832` B'a ve kararlı durumda `~86.272` B'a (kayıplı yoğun tamponlamada `~890 KB`'a) kadar genişletmiştir. Hiçbir koşuda `Zero Window` (`0`) oluşmamıştır.
- **Toplam byte tutarlılığı:** 21 koşunun tamamında `SYN` (`Seq=0 → 1`) + 10.000.000 byte veri (`1 → 10.000.001`) + Sender `FIN` (`10.000.001 → 10.000.002`) olmak üzere son kümülatif ACK değeri kesin olarak **`10.000.002`**'dir.

![Sequence Number ve Acknowledgment Number ilerlemesi](../captures/tcp/screenshots/03_seq_ack_progression.png)
*Şekil 3: `T01_run2_tcp_receiver.pcapng` kaydında 1000 byte'lık segmentler üzerinden `Seq` ve kümülatif `Ack` artışı.*

---

## 6. Tüm Deney Koşullarında (T01–T07) TCP Trafik Özeti

Aşağıdaki tablo, 21 adet TCP PCAPNG dosyasının, Receiver CSV çıktılarının ve Sender `qdisc` sayaçlarının 3 tekrar üzerinden aritmetik ortalamalarını özetlemektedir:

| Koşul | Yapay Kayıp | Hedef Hız (Mbps) | Ort. Süre (s) | Ort. Goodput (Mbps) | Ort. Toplam Çerçeve | Ort. Veri Çerçevesi | Ort. Saf ACK | Ort. Retr. (Toplam) | Ort. Fast Retr. | Ort. RTO / Diğer Retr. | Ort. Dup ACK | Ort. OOO | Ort. Lost Seg. | Ort. SACK Paketi | Ort. Netem Drop (`qdisc`) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | %0 | 5 | 15,997 | 5,001 | 19.394,0 | 9.999,3 | 9.391,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0 *(netem yok)* |
| **T02** | %1 | 5 | 15,999 | 5,000 | 17.565,7 | 9.926,7 | 7.635,7 | 31,7 | 24,7 | 7,0 | 122,3 | 67,3 | 98,3 | 123,7 | 99,7 |
| **T03** | %5 | 5 | 16,005 | 4,998 | 14.455,7 | 8.007,7 | 6.444,3 | 141,3 | 114,7 | 26,7 | 523,0 | 288,7 | 405,0 | 551,0 | 456,0 |
| **T04** | %10 | 5 | 17,366 | 4,655 | 7.958,7 | 4.244,0 | 3.711,7 | 352,7 | 268,3 | 84,3 | 747,0 | 183,0 | 465,0 | 822,0 | 608,0 |
| **T05** | %0 | 1 | 79,991 | 1,000 | 20.006,0 | 10.000,0 | 10.002,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 |
| **T06** | %0 | 10 | 7,999 | 10,001 | 18.024,0 | 9.997,3 | 8.022,7 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 |
| **T07** | %0 | 50 | 1,600 | 50,010 | 15.573,0 | 9.350,3 | 6.219,7 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 | 0,0 |

> **Önemli Teyit:** Tüm 21 koşuda `received_bytes = 10.000.000`, `unique_payload_bytes = 10.000.000`, `status = OK`, `SYN = 1`, `SYN-ACK = 1`, `FIN = 2` ve `RST = 0` olarak doğrulanmıştır. Wireshark'ta `tcp.analysis.fast_retransmission` işaretli her paket aynı zamanda `tcp.analysis.retransmission` filtresi içinde de yer almaktadır (`FastR ⊆ Retr`).

---

## 7. Normal Ağ Koşullarında TCP Davranışı (T01 — %0 Kayıp, 5 Mbps)

Normal ağ koşullarında (`T01_run1`, `T01_run2`, `T01_run3`):
- **Sıfır kayıp ve sıfır yeniden iletim:** Üç tekrarın hiçbirinde `retransmission`, `duplicate_ack`, `out_of_order` veya `lost_segment` görülmemiştir.
- **Kararlı süre ve goodput:** 10.000.000 byte (80 Mbit) veri, 5 Mbps hedef pacing hızına uygun olarak ortalama **15,997 saniyede** ve **5,001 Mbps** goodput ile teslim edilmiştir (teorik süre `80 / 5 = 16,000 s`).
- **Tekrarlar arası segmentasyon ve Delayed ACK farkı:**
  - `T01_run2` ve `T01_run3`'te her 1000 byte'lık `send()` çağrısı yaklaşık 1,6 ms aralıkla ayrı bir 1000 byte'lık TCP segmenti olarak iletilmiş (`10.000` veri paketi, `10.002` saf ACK → 1:1 ACK oranı).
  - `T01_run1`'de ise zamanlama örtüşmesi nedeniyle art arda iki 1000 byte'lık parça çekirdek tamponunda birleşerek `1448 B + 552 B = 2000 B` segment çiftleri (`1831` adet 1448 B, `1787` adet 552 B) oluşturmuş; alıcı taraf bu çiftleri tek bir kümülatif ACK ile onayladığı için saf ACK sayısı `8.169`'a düşmüştür.

---

## 8. Yapay Paket Kaybı Koşullarında TCP Davranışı ve Retransmission Analizi (T02–T04)

Yapay paket kaybının %1 (T02), %5 (T03) ve %10 (T04) düzeylerine çıkarılmasıyla TCP'nin hata tespit ve kurtarma mekanizmaları yoğun biçimde devreye girmiştir.

### 8.1. Koşu Bazlı Detaylı Kayıp ve Retransmission Tablosu

| Koşu | Kayıp | Süre (s) | Goodput (Mbps) | Veri Çerçevesi | Retr. (Toplam) | Fast Retr. | RTO / Diğer Retr. | Dup ACK | OOO | Lost Seg. | SACK | Retr. Payload (B) | Netem Drop (`qdisc`) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `T02_run1` | %1 | 15,999 | 5,000 | 9.888 | 32 | 25 | 7 | 123 | 67 | 99 | 124 | 45.304 | 100 |
| `T02_run2` | %1 | 15,998 | 5,001 | 9.998 | 27 | 27 | 0 | 122 | 69 | 96 | 123 | 37.752 | 96 |
| `T02_run3` | %1 | 15,999 | 5,000 | 9.894 | 36 | 22 | 14 | 122 | 66 | 100 | 124 | 46.064 | 103 |
| `T03_run1` | %5 | 15,997 | 5,001 | 8.315 | 132 | 112 | 20 | 539 | 307 | 418 | 561 | 215.824 | 462 |
| `T03_run2` | %5 | 15,998 | 5,001 | 7.292 | 146 | 120 | 26 | 508 | 268 | 390 | 537 | 236.200 | 450 |
| `T03_run3` | %5 | 16,019 | 4,994 | 8.416 | 146 | 112 | 34 | 522 | 291 | 407 | 555 | 211.072 | 456 |
| `T04_run1` | %10 | 16,108 | 4,966 | 4.309 | 408 | 293 | 115 | 794 | 152 | 488 | 875 | 730.144 | 633 |
| `T04_run2` | %10 | 16,037 | 4,988 | 4.873 | 325 | 261 | 64 | 791 | 258 | 509 | 869 | 573.160 | 640 |
| `T04_run3` | %10 | **19,952** | **4,010** | 3.550 | 325 | 251 | 74 | 656 | 139 | 398 | 722 | 665.736 | 551 |

### 8.2. Alıcı Yakalamasında `Retransmission` vs. `Out-Of-Order` İlişkisi
Tabloda dikkat çeken en önemli Wireshark bulgusu, özellikle `T02` ve `T03` koşularında `Retr + OOO ≈ Lost Seg ≈ Netem Drop` eşitliğinin sağlanmasıdır (ör. `T02_run1`: `32 + 67 = 99 = Lost Seg`, `qdisc drop = 100`). Bunun nedeni şudur:
- `tc netem` paketi Sender çıkışında düşürdüğü için Receiver bu paketin ilk gönderimini hiç görmez.
- Sonraki paket geldiğinde Receiver bir sequence boşluğu görür (`[TCP Previous segment not captured]`) ve `Dup ACK + SACK` döner.
- Sender eksik paketi Linux'un RACK/TLP + SACK tabanlı hızlı kurtarma mekanizmasıyla milisaniyenin altında yeniden gönderdiğinde, bu paket Receiver yakalamasında **ilk kez** görünür. Wireshark, daha önce hiç görmediği bir boşluğu dolduran paket 2+ Dup ACK sonrası geldiyse `[TCP Fast Retransmission]`, zaman aşımı sonrası geldiyse `[TCP Retransmission]`, çok kısa sürede (`< 3 ms`) ve tek Dup ACK ardından geldiyse varsayılan sezgisel kuralı gereği `[TCP Out-Of-Order]` olarak etiketler. Oysa sanal ağda gerçek bir yeniden sıralama değil, **Sender çıkışındaki kayıp sonrası hızlı yeniden iletim** söz konusudur.

### 8.3. Gözlemlenen Mekanizma 1: Duplicate ACK + SACK ile Fast Retransmission
`T02_run1_tcp_receiver.pcapng` kaydındaki **Frame #167–173** aralığı hızlı yeniden iletimin tipik bir örneğidir:

| Frame | Zaman (s) | Δt (ms) | Yön | Paket Bilgisi |
|---:|---:|---:|---|---|
| **167** | 0.142949 | 1,40 | Sender → Receiver | `[PSH, ACK] Seq=89001 Len=1000` (89001..90000 teslim alındı) |
| **168** | 0.147788 | 4,84 | Sender → Receiver | **`[TCP Previous segment not captured]`** `Seq=91449 Len=1448` (`90001..91448` aralığı `netem` tarafından düşürüldü) |
| **169** | 0.147823 | 0,03 | Receiver → Sender | **`[TCP Dup ACK 169#1]`** `Ack=90001`, Header=44 B, **`SLE=91449 SRE=92897`** (Alıcı 90001'i beklediğini, 91449..92896'yı SACK ile aldığını bildirir) |
| **170** | 0.148043 | 0,22 | Sender → Receiver | `[PSH, ACK] Seq=92897 Len=104` |
| **171** | 0.148053 | 0,01 | Receiver → Sender | **`[TCP Dup ACK 169#2]`** `Ack=90001`, Header=44 B, **`SLE=91449 SRE=93001`** |
| **172** | 0.148208 | **0,15** | Sender → Receiver | **`[TCP Fast Retransmission]`** `Seq=90001 Len=1448` (Kayıp segment RTO beklenmeden 0,15 ms içinde yeniden iletildi) |
| **173** | 0.148226 | 0,02 | Receiver → Sender | `[ACK]` **`Ack=93001`** (Eksik boşluk dolduğu için Receiver tüm birikmiş veriyi tek hamlede kümülatif onayladı) |

Bu mekanizma sayesinde kayıp **0,5 ms'nin altında** telafi edilmiş; 5 Mbps pacing hızında (%1 ve %5 kayıpta dahi) sanal ağın yüksek ham bant genişliği ve düşük RTT'si (~0,5 ms) sebebiyle ortalama goodput `~5,00 Mbps` düzeyinde korunabilmiştir.

![Fast Retransmission, Duplicate ACK ve SACK mekanizması](../captures/tcp/screenshots/04_fast_retransmission_dupack_sack.png)
*Şekil 4: `T02_run1_tcp_receiver.pcapng` Frame #166–175 aralığında kayıp tespiti, Dup ACK + SACK (`SLE/SRE`) ve Fast Retransmission (#172).*

### 8.4. Gözlemlenen Mekanizma 2: RTO (Retransmission Timeout) ve Üstel Geri Çekilme
Fast Retransmission paketinin kendisi de düşürüldüğünde veya yeterli Dup ACK dönemediğinde TCP'nin **Retransmission Timeout (RTO)** zamanlayıcısı devreye girer. Linux çekirdeğinde minimum RTO (`TCP_RTO_MIN`) yaklaşık **200 ms**'dir.

- **`T03_run1_tcp_receiver.pcapng` (Frame #992–998):** `Seq=550001` (1448 B) düştükten sonra Receiver #994 ve #996'da Dup ACK + SACK (`SLE=551449 SRE=553001`) göndermiştir. Ancak takip eden kurtarma paketi de kaybolduğundan, **Frame #997** tam **205,26 ms** sonra (`1.089452 s`) `[TCP Retransmission] Seq=550001 Len=1448` olarak gelmiş ve #998'de `Ack=553001` ile akış devam etmiştir.
- **`T04_run3_tcp_receiver.pcapng` (19,952 s / 4,010 Mbps anomalisinin analizi):** %10 kayıpta ilk iki tekrar (~16,11 s ve ~16,04 s) pacing süresine yakın biterken, üçüncü tekrarın **19,952 saniye** sürmesinin nedeni kayıt içinde **`≥ 0,15 s` büyüklüğünde 69 adet RTO duraksaması** (toplam 17,525 s) yaşanmasıdır:
  - Tekil zaman aşımları `~201–210 ms` (ör. Frame #10: `201,4 ms`, Frame #476: `206,2 ms`, Frame #486: `202,0 ms`).
  - Yeniden iletilen paketin de art arda düşmesiyle **üstel geri çekilme (exponential backoff)** tetiklenmiştir: Frame #576 (`615,2 ms` ≈ 200+400 ms), Frame #1696 (`614,3 ms`) ve en uzun duraksama olan **Frame #5261 (`1,459 s` ≈ 200+400+800 ms)**!
- **Tıkanıklık Kontrolü ve Segment Birleşmesi (T04):** %10 kayıpta sıklaşan tıkanıklık penceresi (`cwnd`) daralmaları ve RTO beklemeleri sırasında, `tcp_sender` 1000 byte'lık parçaları soket tamponuna yazmaya devam ettiğinden çekirdek bu verileri tam MSS (`1448` B) segmentlerinde birleştirmiş ve Receiver NIC üzerindeki GRO (Generic Receive Offload) etkisiyle `2896 B`, `4344 B` hatta `13.032 B` büyüklüğünde birleşik çerçeveler yakalanmıştır. Bu yüzden T04'te toplam veri çerçevesi sayısı `~10.000`'den `3.550–4.873` aralığına gerilemiştir.

![RTO kaynaklı TCP Retransmission (205 ms bekleme)](../captures/tcp/screenshots/05_rto_retransmission_loss.png)
*Şekil 5: `T03_run1_tcp_receiver.pcapng` Frame #991–1000 aralığında 205,26 ms RTO sonrası gerçekleşen `[TCP Retransmission]` (#997).*

![%10 kayıp koşulunda yoğun retransmission filtresi](../captures/tcp/screenshots/06_high_loss_retransmission_filter.png)
*Şekil 6: `T04_run3_tcp_receiver.pcapng` üzerinde `tcp.analysis.retransmission` filtresi (325 yeniden iletim paketi) ve Frame #576'da gözlemlenen 615,44 ms üstel geri çekilme (RTO backoff) değeri.*

### 8.5. Retransmission Mekanizmasının Güvenilir Veri Aktarımına Etkisi
- **Tam veri bütünlüğü:** %10 paket kaybı altında UDP alıcısı ortalama %9,87 veri kaybederken (`incomplete`), TCP tüm 9 kayıplı koşuda (`T02`–`T04`) 10.000.000 byte'ın **tamamını eksiksiz** (`status = OK`) teslim etmiştir.
- **Maliyet (Gecikme ve Ek Trafik):** Güvenilirliğin bedeli, kayıp oranı arttıkça artan yeniden iletim yükü (T02'de ort. 43 KB, T03'te 221 KB, T04'te 656 KB yeniden iletilen payload — yalnızca Receiver'a ulaşan kısmı), SACK/Dup ACK kontrol trafiği ve özellikle yüksek kayıpta (`T04_run3`) RTO backoff kaynaklı aktarım süresi uzaması (~%25 gecikme artışı, goodput'un 5,00 Mbps'den 4,01 Mbps'ye düşmesi) olarak gözlemlenmiştir.

---

## 9. Artan Gönderim Hızlarının TCP Davranışına Etkisi (T05, T01, T06, T07 — %0 Kayıp)

Kayıpsız ağda hedef gönderim hızı 1 Mbps'den 50 Mbps'ye çıkarıldığında TCP'nin segmentasyon ve ACK dinamiklerinin değişimi aşağıda karşılaştırılmıştır:

| Koşul | Hedef Hız (Mbps) | 1000 B Pacing Aralığı | Ort. Süre (s) | Ort. Goodput (Mbps) | Ort. Veri Çerçevesi | Ort. Saf ACK | Veri / ACK Oranı | En Sık Segment Boyutları (B) | Maks. Yakalanan Segment (B) |
|---|---:|---:|---:|---:|---:|---:|---:|---|---:|
| **T05** | 1 | 8,00 ms | 79,991 | 1,000 | 10.000,0 | 10.002,0 | 1,00 : 1 | `1000` (%100) | 1.000 |
| **T01** | 5 | 1,60 ms | 15,997 | 5,001 | 9.999,3 | 9.391,0 | 1,06 : 1 | `1000`, `1448`, `552` | 2.000 |
| **T06** | 10 | 0,80 ms | 7,999 | 10,001 | 9.997,3 | 8.022,7 | 1,25 : 1 | `1000`, `1448`, `552`, `104` | 2.896 |
| **T07** | 50 | 0,16 ms | 1,600 | 50,010 | 9.350,3 | 6.219,7 | 1,50 : 1 | `1000`, `1448`, `552`, `104`, `2896+` | 5.792 |

### Bulguların Yorumlanması
1. **Pacing aralığı vs. RTT etkileşimi:** `T05` (1 Mbps) koşusunda her 1000 byte `send()` çağrısı arasında **8 ms** bulunur; bu süre ağın ~0,47 ms'lik RTT'sinden çok büyük olduğundan önceki paket onaylanmadan yeni veri yazılmaz. Sonuç olarak her 1000 byte tek bir TCP segmenti olur (`10.000` veri, `10.002` ACK).
2. **TCP'nin byte-stream yapısı (1000 B → 1448 + 552 B / 104 B):** Gönderim hızı 10 Mbps (0,80 ms aralık) ve 50 Mbps (0,16 ms aralık) düzeyine çıktığında, yeni `send()` çağrıları önceki segmentlerin ACK'si dönmeden çekirdek gönderim tamponuna ulaşır. Nagle / çekirdek tampon birleştirmesi nedeniyle 2×1000 = 2000 byte birleşip efektif MSS sınırında **`1448 + 552`** byte olarak, 3×1000 = 3000 byte ise **`1448 + 1448 + 104`** byte olarak bölünür. Bu durum, `README.md`'de vurgulanan *"1000 byte uygulama parçası TCP segment boyutunu ifade etmez"* ilkesinin doğrudan deneysel kanıtıdır.
3. **Kümülatif / Gecikmeli ACK verimliliği:** 1 Mbps'de her veri paketine karşılık 1 ACK gönderilirken, 50 Mbps'de (`T07`) bir ACK ortalama 1,5 veri çerçevesini kümülatif onaylamakta ve saf ACK sayısı 10.002'den 6.220'ye düşmektedir. Bu da yüksek hızda göreli ACK yükünü azaltır.
4. **Kapasite sınırı:** Hyper-V sanal ağı ~20 Gbps kapasiteye sahip olduğundan 50 Mbps hızda dahi hiçbir kayıp, tıkanıklık veya pencere daralması oluşmamış; aktarım süresi hızla ters orantılı biçimde (80 s → 16 s → 8 s → 1,6 s) ölçeklenmiştir.

---

## 10. TCP Bağlantısının Sonlandırılması (Teardown)

`src/tcp/sender.c`, son veri bloğunu gönderdikten sonra `shutdown(sock, SHUT_WR)` ile yazma yönünü kapatarak (half-close) Receiver'a `FIN` gönderir ve Receiver'dan `FIN` (`recv() == 0`) gelmesini bekler. Receiver (`src/tcp/receiver.c`) EOF aldığında çıktı dosyasını ve soketi (`close(client_sock)`) kapatarak kendi `FIN` paketini yollar.

`T01_run2_tcp_receiver.pcapng` kaydındaki son 5 çerçeve klasik 4 adımlı kapanışı açıkça göstermektedir:

| Frame | Zaman (s) | Yön | Bayraklar | Rel. Seq | Rel. Ack | Len (B) | Açıklama |
|---:|---:|---|---|---:|---:|---:|---|
| **20002** | 15.994215 | Sender → Receiver | `[PSH, ACK]` | `9999001` | `1` | 1000 | Son 1000 byte uygulama verisi (toplam 10.000.000 B tamamlandı) |
| **20003** | 15.994215 | Sender → Receiver | **`[FIN, ACK]`** | `10000001` | `1` | 0 | Sender `shutdown(SHUT_WR)` sonrası kapanış başlatır (`FIN_WAIT_1`) |
| **20004** | 15.994270 | Receiver → Sender | **`[ACK]`** | `1` | `10000002` | 0 | Receiver `FIN` bayrağını onaylar (`10000001 + 1 = 10000002`, `CLOSE_WAIT`) |
| **20005** | 15.994374 | Receiver → Sender | **`[FIN, ACK]`** | `1` | `10000002` | 0 | Receiver `close()` çağırarak kendi yönünü kapatır (`LAST_ACK`) |
| **20006** | 15.995135 | Sender → Receiver | **`[ACK]`** | `10000002` | `2` | 0 | Sender Receiver'ın `FIN` bayrağını onaylar (`1 + 1 = 2`, `TIME_WAIT` / kapalı) |

> **Piggybacked FIN Gözlemi (`T01_run1`):** `T01_run1` kaydında ise Linux çekirdeği son 2000 byte veri ile `FIN` bayrağını tek pakette birleştirmiştir (Frame #18167: `[FIN, PSH, ACK] Seq=9998001 Len=2000`). Receiver yine tek hamlede `Ack=10000002` (#18168) dönüp kendi `FIN, ACK` (#18169) paketini göndermiş, Sender `Ack=2` (#18170) ile bağlantıyı sonlandırmıştır. Tüm 21 koşuda sıfır `RST` ile temiz kapanış doğrulanmıştır.

![TCP bağlantısının 4 adımlı FIN/ACK ile sonlandırılması](../captures/tcp/screenshots/07_tcp_teardown_fin.png)
*Şekil 7: `T01_run2_tcp_receiver.pcapng` Frame #20002–20006 aralığında `FIN, ACK` / `ACK` dört yönlü bağlantı sonlandırma süreci.*

---

## 11. Bulguların TCP Çalışma Mantığıyla İlişkilendirilmesi

Gerçekleştirilen Wireshark analizi, TCP'nin temel tasarım ilkelerini (RFC 9293) deneysel olarak doğrulamaktadır:
1. **Bağlantı yaşam döngüsü:** Her aktarım 3-yönlü el sıkışma ile başlamış, parametre müzakeresi (MSS, Window Scale, SACK, Timestamps) tamamlandıktan sonra veri aktarılmış ve tüm koşularda temiz 4-yönlü `FIN/ACK` ile kapanmıştır.
2. **Akış tabanlı soyutlama:** Uygulama 1000 byte'lık bloklar yazsa da TCP bunları akış olarak ele alır; hız veya kayıp kaynaklı kuyruklanmada veriyi MSS (`1448` B) sınırlarında yeniden böler veya birleştirir.
3. **Kümülatif ACK + SACK + Retransmission iş birliği:** Kayıplı koşullarda kümülatif ACK tek başına hangi sonraki paketlerin ulaştığını gösteremezken, RFC 2018 SACK blokları (`SLE–SRE`) göndericiye yalnızca eksik byte aralığını milisaniye düzeyinde (Fast Retransmission) tekrar iletme imkânı vermiştir. Fast Retransmission yetersiz kaldığında RTO ve üstel geri çekilme (exponential backoff) ağı koruyarak veri kaybını önlemiş, ancak aktarım süresini uzatmıştır.
4. **Protokol ödünleşimi (Trade-off):** TCP, %10 paket kaybı altında dahi %100 veri bütünlüğü sağlarken; kontrol paketleri (SYN, FIN, ACK, Dup ACK), 32–52 byte arası büyüyen TCP başlıkları, yeniden iletimler ve RTO gecikmeleri biçiminde ek yük üretir. Bu ek yükün UDP ile nicel karşılaştırması `docs/overhead_analysis.md` dokümanında detaylandırılacaktır.

---

## 12. Kullanılan Araçlar ve Kaynaklar

### Araçlar
- **Wireshark / `tshark` 5.0.0:** PCAPNG kayıtlarının filtrelenmesi, paket başlığı incelemesi, TCP uzman analizi (`tcp.analysis.*`) ve ekran görüntülerinin alınması.
- **Python 3:** 21 adet `.pcapng` kaydının `tshark` alan çıktıları, `.csv` ve `_qdisc.txt` dosyalarıyla birlikte toplu olarak işlenmesi ve doğrulama hesaplamaları.
- **Deney Araçları (Önceki Aşamalardan):** `tcp_sender`, `tcp_receiver` (`src/tcp/`), `dumpcap`, Linux `tc/netem`.

### Kaynaklar
- RFC 9293 — *Transmission Control Protocol (TCP)*: https://www.rfc-editor.org/rfc/rfc9293
- RFC 2018 — *TCP Selective Acknowledgment Options (SACK)*: https://www.rfc-editor.org/rfc/rfc2018
- RFC 7323 — *TCP Extensions for High Performance (Window Scale & Timestamps)*: https://www.rfc-editor.org/rfc/rfc7323
- Wireshark User's Guide — *TCP Analysis*: https://www.wireshark.org/docs/wsug_html_chunked/ChAdvTCPAnalysis.html
- Proje içi referanslar: `README.md`, `docs/tcp_implementation.md`, `docs/network_setup.md`, `docs/test_methodology.md`, `src/tcp/sender.c`, `src/tcp/receiver.c`
