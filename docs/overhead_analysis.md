# TCP ve UDP Protokol Ek Yüklerinin (Protocol Overhead) Karşılaştırılması

Bu doküman, proje kapsamında geliştirilen TCP ve UDP uygulamalarının (`src/tcp/`, `src/udp/`) gerçek deney kayıtları (`captures/tcp/` ve `captures/udp/`, toplam **42 adet `.pcapng`**) ile ölçüm çıktıları (`results/tcp/`, `results/udp/`) üzerinden protokol ek yüklerinin (protocol overhead) nicel karşılaştırmasını sunar.

Tüm hesaplamalarda **alıcıya ulaşan faydalı uygulama verisi** (`received_useful_bytes`) protokol ek yükünden net biçimde ayrılmış, aynı byte'ların farklı kalemlerde iki kez sayılması (double counting) kesin olarak engellenmiş ve IPv4/Ethernet başlıklarının dahil edildiği/edilmediği kapsamlar ayrı sütunlarda açıkça belirtilmiştir.

Makine tarafından okunabilir karşılaştırma tablosu `results/comparison/overhead.csv` dosyasında yer almaktadır.

---

## 1. Ölçüm Kapsamı ve Hesaplama Yöntemi

### 1.1. İncelenen Veri Seti
- **Deney koşulları:** 7 senaryo (`T01`–`T07`) × 3 tekrar × 2 protokol = **42 koşu** (42 `.pcapng`, 84 `.csv`, 36 `_qdisc.txt`).
- **Ortak test verisi:** `test_data/payload.bin` — tam **10.000.000 byte** (1000 byte × 10.000 uygulama veri parçası).
- **Yakalama noktası:** Receiver VM (`192.168.56.11`, `eth1`, `dumpcap`). Yapay kayıp (`tc netem`) yalnızca Sender VM (`192.168.56.10`, `eth1`) çıkışına uygulanmıştır.

### 1.2. Çift Sayımı Önleyen Ayrık Byte Ayrıştırması (Disjoint Partitioning)
Her yakalanan çerçevedeki (`frame.len`) byte'lar **birbirini dışlayan (mutually exclusive)** kalemlere ayrılmış ve 42 kaydın tamamında toplamların yakalanan çerçeve uzunluğuna birebir eşit olduğu doğrulanmıştır:

#### Katman Ayrımı
1. **Transport + Uygulama Katmanı (L4 + L7 — Ana Karşılaştırma Kapsamı):**
   - **TCP:** Yalnızca TCP başlıkları (`tcp.hdr_len` = 20 B temel + seçenekler) ve varsa alıcıya ulaşan yinelenen payload byte'ları. (IPv4 ve Ethernet hariç.)
   - **UDP:** Sabit **8 byte UDP transport başlığı** + bundan **ayrı olarak** hesaplanan **4 byte uygulama seviyesi Sequence Number** ek yükü. (IPv4 ve Ethernet hariç.)
2. **Ağ ve Veri Bağı Katmanı Dahil Tam Çerçeve (L2 + L3 + L4 + L7 — Wire Kapsamı):**
   - Yukarıdaki L4+L7 toplamına her çerçeve için **IPv4 başlığı (20 byte)** + **Ethernet II başlığı (14 byte)** = **34 byte/çerçeve** eklenerek tam hat yükü hesaplanır (`total_wire_bytes_rx = sum(frame.len)`).

#### TCP Paketlerinin Tekil Sınıflandırması (Her Paket Yalnızca Bir Kategoride)
Her yakalanan TCP paketi aşağıdaki 6 ayrık sınıftan **yalnızca birine** atanır:
1. **Bağlantı Kurulumu (`handshake`):** `SYN` (40 B), `SYN-ACK` (40 B) ve veri taşımayan 3. el sıkışma `ACK` (32 B). *(Not: `T03_run2`'de 3. ACK kaybolup ilk veri paketine piggyback edildiği için o paketin 32 B başlığı yalnızca `data_normal` içinde sayılmıştır.)*
2. **Bağlantı Sonlandırma (`teardown_ctrl`):** Veri taşımayan (`tcp.len == 0`) `FIN, ACK` ve kapanış `ACK` paketleri. *(Not: `FIN` bayrağı son veri paketine piggyback edildiyse, ör. `T01_run1` Frame #18167, o paketin 32 B başlığı yalnızca `data_normal` içinde sayılır; teardown'da tekrar sayılmaz.)*
3. **Normal Saf ACK (`ack_normal`):** Veri, SYN, FIN, Dup ACK veya SACK içermeyen saf ACK paketleri (32 B TCP başlığı).
4. **Dup ACK / SACK Kontrol Paketleri (`ack_dupack_sack`):** Kayıp/boşluk nedeniyle üretilen yinelenen ACK veya SACK bloğu taşıyan saf kontrol paketleri (32 B, 44 B veya 52 B TCP başlığı).
5. **Normal Veri Segmentleri (`data_normal`):** Yeniden iletim olmayan (`!tcp.analysis.retransmission`) veri paketlerinin TCP başlığı (32 B).
6. **Retransmission Veri Segmentleri (`data_retrans`):** `tcp.analysis.retransmission` işaretli veri paketlerinin TCP başlığı (32 B).

$$\text{Toplam TCP Başlığı} = H_{\text{handshake}} + H_{\text{teardown}} + H_{\text{ack\_normal}} + H_{\text{ack\_dupack\_sack}} + H_{\text{data\_normal}} + H_{\text{data\_retrans}}$$

> **Retransmission Payload ve Çift Sayım Kuralı:**
> TCP retransmission verileri yeni faydalı uygulama verisi değildir. Bu deney ortamında `tc netem` orijinal paketleri **Sender çıkışında** düşürdüğü için, düşen segmentlerin ilk kopyaları Receiver PCAPNG'sine hiç ulaşmamış; 21 TCP kaydının tamamında alıcıya ulaşan benzersiz faydalı veri (`unique_payload_bytes = 10.000.000 B`) ile yakalanan toplam TCP payload'ı (`total_tcp_payload_bytes = 10.000.000 B`) eşit çıkmıştır (`duplicate_payload_at_rx = 0`). Bu nedenle `tcp_retrans_payload_bytes_rx` (alıcıya yeniden iletim yoluyla teslim edilen byte miktarı) bilgi sütunu olarak raporlanmış, ancak Receiver toplamında 10.000.000 B'ın üzerine **tekrar eklenmemiştir**. Düşen orijinal paketlerin Sender tarafında oluşturduğu gerçek ek ağ trafiği ise Bölüm 6'da `qdisc` drop sayaçlarıyla ayrı olarak hesaplanmıştır.

### 1.3. Yüzde Ek Yük Formülleri

$$\text{L4+L7 Ek Yük Oranı (\%)} = \frac{\text{L4+L7 Ek Yük (byte)}}{\text{Alınan Faydalı Uygulama Verisi (byte)}} \times 100$$

$$\text{Tam Çerçeve (L2) Ek Yük Oranı (\%)} = \frac{\text{Toplam Yakalanan Byte} - \text{Alınan Faydalı Veri}}{\text{Alınan Faydalı Uygulama Verisi}} \times 100$$

---

## 2. TCP ve UDP Başlık Yapıları ile Açıklamalı Paket Örnekleri

### 2.1. TCP Başlık Yapısı ve Seçeneklerin Boyuta Etkisi
TCP başlığının sabit minimum boyutu **20 byte**'tır (`Data Offset = 5`). Ancak Linux TCP yığını tüm bağlantılarda TCP seçeneklerini (options) etkinleştirdiği için 21 gerçek TCP kaydında 4 farklı TCP başlık boyutu gözlemlenmiştir:

| Paket Türü | Gerçek Örnek (PCAPNG) | Ethernet (B) | IPv4 (B) | TCP Temel (B) | TCP Seçenekleri (B) | Toplam TCP Başlığı (B) | Faydalı Veri (B) | Toplam Çerçeve (B) |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| **TCP `SYN`** | `T01_run1` Frame #1 | 14 | 20 | 20 | **20** (`MSS` 4 + `SACK_PERM` 2 + `TS` 10 + `NOP` 1 + `WS` 3) | **40** | 0 | **74** |
| **TCP Veri (1000 B)** | `T01_run1` Frame #4 | 14 | 20 | 20 | **12** (`NOP` 1 + `NOP` 1 + `Timestamps` 10) | **32** | 1000 | **1066** |
| **TCP Saf ACK** | `T01_run1` Frame #5 | 14 | 20 | 20 | **12** (`NOP` + `NOP` + `Timestamps`) | **32** | 0 | **66** |
| **TCP Dup ACK + 1 SACK** | `T02_run1` Frame #169 | 14 | 20 | 20 | **24** (12 B `TS` + `NOP` + `NOP` + 10 B `SACK` `SLE/SRE`) | **44** | 0 | **78** |
| **TCP Dup ACK + 2 SACK** | `T04_run1` (13 paket) | 14 | 20 | 20 | **32** (12 B `TS` + `NOP` + `NOP` + 18 B `SACK` 2 blok) | **52** | 0 | **86** |

> **TCP Seçeneklerinin Etkisi:** Yalnızca 12 byte'lık `Timestamps` seçeneği bile her TCP paketinin transport başlığını minimum 20 B'dan **32 B'a (%60 artış)** çıkarmakta ve toplam TCP başlık yükünün yaklaşık **%37,5–%39,9'unu** tek başına oluşturmaktadır.

### 2.2. UDP Başlık Yapısı ve Uygulama Seviyesi Sequence Number Ayrımı
RFC 768 uyarınca UDP başlığı seçenek barındırmaz ve **her zaman sabit 8 byte**'tır (`Source Port` 2 B, `Destination Port` 2 B, `Length` 2 B, `Checksum` 2 B). Proje kapsamında paket kaybı takibi için her datagramın payload başına eklenen **4 byte `uint32_t` Sequence Number**, UDP transport başlığının parçası **değildir**; uygulama seviyesinde (L7) bir ek yüktür ve ayrı hesaplanır.

**Gerçek Paket Örneği — `captures/udp/T01_run1_udp_receiver.pcapng` Frame #1:**
- **Toplam Çerçeve (`frame.len`):** `1046 byte`
  - **Ethernet II başlığı:** `14 byte` (`00:15:5d:07:3a:04 → 00:15:5d:07:3a:03`, Type `0x0800`)
  - **IPv4 başlığı:** `20 byte` (`192.168.56.10 → 192.168.56.11`, Protocol `17 / UDP`, Total Length `1032 B`)
  - **UDP Transport başlığı:** **`8 byte`** (`Src Port: 48231 → Dst Port: 5001`, `UDP Length: 1012 B`, Checksum `0x1ed9`)
  - **UDP Payload (`1004 byte`):**
    - İlk 4 byte (`00 00 00 00`): **`4 byte` Uygulama Seviyesi Sequence Number** (`seq = 0`, network byte order)
    - Kalan 1000 byte (`6a 09 d5 d0 f4 af ...`): **`1000 byte` Faydalı Uygulama Verisi** (`payload.bin` ilk 1000 byte'ı)

$$\underbrace{14}_{\text{Eth}} + \underbrace{20}_{\text{IPv4}} + \underbrace{8}_{\text{UDP Hdr}} + \underbrace{4}_{\text{App Seq}} + \underbrace{1000}_{\text{Faydalı Veri}} = \mathbf{1046\text{ byte}}$$

Tek bir tam UDP datagramında:
- Yalnızca UDP transport başlığı oranı: `8 / 1000 = %0,80`
- Uygulama seviyesi Sequence Number oranı: `4 / 1000 = %0,40`
- Toplam L4+L7 ek yük oranı: `12 / 1000 = %1,20`
- IPv4 + Ethernet dahil tam çerçeve ek yük oranı: `46 / 1000 = %4,60`

---

## 3. TCP ve UDP Protokol Ek Yükü Karşılaştırma Tablosu (T01–T07)

Aşağıdaki tablo, 3 tekrarın aritmetik ortalamaları üzerinden **Receiver PCAPNG kayıtlarından doğrudan ölçülen** ayrık ek yükleri karşılaştırmaktadır (tam sütunlar: `results/comparison/overhead.csv`):

| Koşul | Kayıp / Hız | Protokol | Alınan Faydalı Veri (B) | Yakalanan Çerçeve | Transport Başlığı (B) | UDP App Seq (B) | Toplam L4+L7 Ek Yük (B) | **L4+L7 Ek Yük (%)** | IPv4 + Eth Başlığı (B) | Toplam Wire Ek Yük (B) | **Wire Ek Yük (%)** |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | %0 / 5M | **TCP** | 10.000.000 | 19.394,0 | 620.624 | 0 | 620.624 | **%6,21** | 659.396 | 1.280.020 | **%12,80** |
| **T01** | %0 / 5M | **UDP** | 10.000.000 | 10.000,0 | 80.000 | 40.000 | 120.000 | **%1,20** | 340.000 | 460.000 | **%4,60** |
| **T02** | %1 / 5M | **TCP** | 10.000.000 | 17.565,7 | 563.607 | 0 | 563.607 | **%5,64** | 597.233 | 1.160.839 | **%11,61** |
| **T02** | %1 / 5M | **UDP** | 9.901.333 | 9.901,3 | 79.211 | 39.605 | 118.816 | **%1,20** | 336.645 | 455.461 | **%4,60** |
| **T03** | %5 / 5M | **TCP** | 10.000.000 | 14.455,7 | 469.233 | 0 | 469.233 | **%4,69** | 491.493 | 960.726 | **%9,61** |
| **T03** | %5 / 5M | **UDP** | 9.515.667 | 9.515,7 | 76.125 | 38.063 | 114.188 | **%1,20** | 323.533 | 437.721 | **%4,60** |
| **T04** | %10 / 5M | **TCP** | 10.000.000 | 7.958,7 | 264.635 | 0 | 264.635 | **%2,65** *(GRO öncesi: %3,59)* | 270.595 | 535.229 | **%5,35** |
| **T04** | %10 / 5M | **UDP** | 9.012.667 | 9.012,7 | 72.101 | 36.051 | 108.152 | **%1,20** | 306.431 | 414.583 | **%4,60** |
| **T05** | %0 / 1M | **TCP** | 10.000.000 | 20.006,0 | 640.208 | 0 | 640.208 | **%6,40** | 680.204 | 1.320.412 | **%13,20** |
| **T05** | %0 / 1M | **UDP** | 10.000.000 | 10.000,0 | 80.000 | 40.000 | 120.000 | **%1,20** | 340.000 | 460.000 | **%4,60** |
| **T06** | %0 / 10M | **TCP** | 10.000.000 | 18.024,0 | 576.784 | 0 | 576.784 | **%5,77** | 612.816 | 1.189.600 | **%11,90** |
| **T06** | %0 / 10M | **UDP** | 10.000.000 | 10.000,0 | 80.000 | 40.000 | 120.000 | **%1,20** | 340.000 | 460.000 | **%4,60** |
| **T07** | %0 / 50M | **TCP** | 10.000.000 | 15.573,0 | 498.352 | 0 | 498.352 | **%4,98** *(GRO öncesi: %5,15)* | 529.482 | 1.027.834 | **%10,28** |
| **T07** | %0 / 50M | **UDP** | 10.000.000 | 10.000,0 | 80.000 | 40.000 | 120.000 | **%1,20** | 340.000 | 460.000 | **%4,60** |

> **Kritik Uyarı:** Yukarıdaki tablo yalnızca **Receiver arayüzüne ulaşan** çerçevelerin ölçümüdür. Kayıplı koşullarda (T02–T04) Sender çıkışında `tc netem` tarafından düşürülen paketlerin ve Receiver GRO birleştirmesinin gerçek gönderici-tarafı ek yüküne etkisi **Bölüm 6**'da ayrıca değerlendirilmiştir.

---

## 4. TCP Ek Yükünün Alt Bileşenlere Göre Dağılımı

TCP'nin Receiver PCAPNG'deki toplam transport başlık yükünün (ve seçenek payının) ayrık bileşenleri aşağıdaki tabloda sunulmuştur (3 tekrar ortalaması, byte):

| Koşul | TCP Temel (20 B) | TCP Seçenekler | Kurulum (Handshake) | Sonlandırma (Teardown) | Normal Saf ACK | Dup ACK / SACK | Normal Veri Başlığı | Retr. Veri Başlığı | Toplam TCP Başlığı | Retr. Payload (Bilgi — Çift Sayılmaz) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** (%0, 5M) | 387.880 | 232.744 (%37,5) | 112,0 | 117,3 | 300.416 | 0 | 319.979 | 0 | **620.624** | 0 |
| **T02** (%1, 5M) | 351.313 | 212.293 (%37,7) | 112,0 | 106,7 | 240.288 | 5.447 | 316.640 | 1.013 | **563.607** | 43.040 (31,7 pkt) |
| **T03** (%5, 5M) | 289.113 | 180.120 (%38,4) | 101,3 | 117,3 | 188.501 | 24.268 | 251.723 | 4.523 | **469.233** | 221.032 (141,3 pkt) |
| **T04** (%10, 5M) | 159.173 | 105.461 (%39,9) | 112,0 | 96,0 | 92.373 | 36.245 | 124.523 | 11.285 | **264.635** | 656.347 (352,7 pkt) |
| **T05** (%0, 1M) | 400.120 | 240.088 (%37,5) | 112,0 | 128,0 | 319.968 | 0 | 320.000 | 0 | **640.208** | 0 |
| **T06** (%0, 10M) | 360.480 | 216.304 (%37,5) | 112,0 | 117,3 | 256.640 | 0 | 319.915 | 0 | **576.784** | 0 |
| **T07** (%0, 50M) | 311.460 | 186.892 (%37,5) | 112,0 | 85,3 | 198.944 | 0 | 299.211 | 0 | **498.352** | 0 |

### TCP Bileşenlerinin Değerlendirmesi
1. **Bağlantı Kurulumu (Handshake):** Standart 3 pakette (`SYN` 40 B + `SYN-ACK` 40 B + `ACK` 32 B) yalnızca **112 byte** TCP başlığı (IP+Eth dahil **214 byte**) oluşturur. 10 MB'lık bir transferde toplam ek yükün `%0,02`'sinden bile küçüktür; ancak çok kısa/küçük transferlerde oransal maliyeti büyür. (`T03_run2`'de 3. ACK düşüp ilk veri paketine piggyback edildiğinden saf handshake yükü 80 B olmuştur.)
2. **Bağlantı Sonlandırma (Teardown):** Temiz 4 adımlı kapanışta (`FIN, ACK` + `ACK` + `FIN, ACK` + `ACK`, her biri 32 B) **128 byte** TCP başlığı (IP+Eth dahil **264 byte**) üretir. Sender `FIN` bayrağını son veri paketine piggyback ettiğinde saf kapanış kontrol yükü **96 B** (3 paket), Receiver da `FIN, ACK` birleştirdiğinde **64 B** (2 paket, `T07_run3`) olarak ölçülmüştür.
3. **Saf ACK ve Dup ACK / SACK Trafiği (En Büyük Kontrol Kalemi):**
   - Kayıpsız `T05` (1 Mbps) koşusunda **10.002 adet saf ACK** paketi tek başına **319.968 B TCP başlığı** (toplam TCP başlığının **%50,0**'ı!) ve IP+Eth dahil **660.132 B** (toplam hat ek yükünün tam **%50,0**'ı!) oluşturmuştur.
   - Kayıplı koşullarda `Dup ACK + SACK` paketleri 44–52 B başlıklarıyla belirginleşmiş; `T04`'te (%10 kayıp) saf kontrol ACK'lerinin %28,2'si (`36.245 B`) Dup ACK / SACK trafiğinden oluşmuştur.
4. **TCP Seçeneklerinin Payı:** `Timestamps` (12 B) ve kayıpta eklenen `SACK` (12–20 B) seçenekleri nedeniyle toplam TCP başlığının **%37,5 ile %39,9 arası** zorunlu 20 byte'lık temel başlığın üzerindeki opsiyonel alanlardan kaynaklanmaktadır.

---

## 5. UDP Ek Yükünün Ayrıştırılması

UDP'de bağlantı kurulumu (**0 B**), bağlantı sonlandırma (**0 B**), geri bildirim ACK trafiği (**0 B**) ve otomatik yeniden iletim (**0 B**) bulunmaz.

| Metrik | Gönderici Tarafı (Tüm Koşullar, 10.000 Paket) | Alıcı Tarafı — %0 Kayıp (T01, T05, T06, T07) | Alıcı Tarafı — %1 Kayıp (T02) | Alıcı Tarafı — %5 Kayıp (T03) | Alıcı Tarafı — %10 Kayıp (T04) |
|---|---:|---:|---:|---:|---:|
| **Faydalı Uygulama Verisi** | 10.000.000 B | 10.000.000 B | 9.901.333 B | 9.515.667 B | 9.012.667 B |
| **UDP Transport Header (8 B/pkt)** | **80.000 B** (%0,80) | **80.000 B** (%0,80) | **79.211 B** (%0,80) | **76.125 B** (%0,80) | **72.101 B** (%0,80) |
| **Uygulama Seq. Number (4 B/pkt)** | **40.000 B** (%0,40) | **40.000 B** (%0,40) | **39.605 B** (%0,40) | **38.063 B** (%0,40) | **36.051 B** (%0,40) |
| **Toplam L4+L7 Ek Yük (12 B/pkt)** | **120.000 B** (%1,20) | **120.000 B** (%1,20) | **118.816 B** (%1,20) | **114.188 B** (%1,20) | **108.152 B** (%1,20) |
| **IPv4 + Ethernet (34 B/pkt)** | **340.000 B** (%3,40) | **340.000 B** (%3,40) | **336.645 B** (%3,40) | **323.533 B** (%3,40) | **306.431 B** (%3,40) |
| **Toplam Wire Yükü (46 B/pkt)** | **460.000 B** (%4,60) | **460.000 B** (%4,60) | **455.461 B** (%4,60) | **437.721 B** (%4,60) | **414.583 B** (%4,60) |
| **Kayıp / Boşa Giden Trafik (L4+L7)** | — | 0 B | 99.851 B (98,7 pkt) | 490.145 B (484,3 pkt) | 999.181 B (987,3 pkt) |

- **Uygulama Seviyesi Sequence Number Payı:** 4 byte'lık sıra numarası, UDP'nin kendi 8 byte'lık transport başlığının **tam yarısı** kadardır (`40.000 B` vs. `80.000 B`) ve L4+L7 ek yükünü %0,80'den **%1,20**'ye çıkarır. Buna rağmen TCP'nin kayıpsız durumdaki %4,98–%6,40'lık başlık yükünün dörtte birinden daha düşüktür.
- **Kayıpsız Koşullarda Hızdan Bağımsızlık:** UDP göndericisi her hızda (1, 5, 10, 50 Mbps) birebir 10.000 adet 1046 byte'lık çerçeve ürettiği için UDP'nin ek yükü gönderim hızıyla değişmez (%1,20 L4+L7 / %4,60 Wire).

---

## 6. Kayıplı Koşullarda Gerçek Gönderici-Tarafı (Wire) Ek Yükü: GRO ve Düşen Paket Etkisi

Bölüm 3'teki ham Receiver PCAPNG tablosuna yüzeysel bakıldığında, kayıp oranı %0'dan %10'a çıktıkça TCP'nin ek yükünün %6,21'den %2,65'e **düştüğü** gibi yanıltıcı bir izlenim doğabilir. Gerçek nedenin incelenmesi iki kritik mekanizmayı ortaya koymaktadır:

### 6.1. Receiver GRO (Generic Receive Offload) Kanıtı (`qdisc` Sağlaması)
Linux/Hyper-V alıcı ağ kartı (`hv_netvsc`), kayıp sonrası peş peşe gelen `1448 B` segmentleri `dumpcap` yakalamasından önce `2896 B`–`15.928 B` büyüklüğünde tek çerçevelerde birleştirmiştir (GRO). Birleştirilen gerçek segment sayısı $\sum \lceil \text{tcp.len} / 1448 \rceil$ ile hesaplanıp her birleştirilmiş segment için `66 B` (`14 B Eth + 20 B IP + 32 B TCP`) geri eklendiğinde, elde edilen hat byte toplamı **9 kayıplı TCP koşusunun tamamında Sender `tc -s qdisc` sayacıyla birebir örtüşmüştür** (`qdisc_sent - est_wire = tam 42 byte = 1 adet ARP çerçevesi`, 0 byte hata!).
- Bu düzeltme uygulandığında (`gro_adjusted_l4_l7_overhead_pct`), Receiver'a ulaşan gerçek hat segmentlerinin TCP başlık yükü `T03`'te %4,69'dan **%5,03**'e, `T04`'te %2,65'ten **%3,59**'a, `T07`'de %4,98'den **%5,15**'e çıkmaktadır.
- `T04`'te GRO düzeltmesine rağmen TCP başlık oranının `T01`'den (%6,21) düşük kalmasının gerçek protokol nedeni ise şudur: Kayıplı kuyruklanmada 1000 B parçalar tam `1448 B` MSS segmentlerine dolmakta (`~7.204` veri segmenti vs. `10.000`) ve saf ACK sayısı `9.391`'den `3.712`'ye düşmektedir.

### 6.2. Sender Tarafında Düşen Paketler Dahil Efektif Ek Yük Karşılaştırması (T02–T04)
Kayıplı koşullarda her iki protokolün de **alıcıya gerçekten teslim edilen faydalı veri başına gönderici tarafında harcadığı toplam ağ yükü** karşılaştırıldığında tablo dramatik biçimde değişir:
- **TCP (Tahmini Sender-Tarafı Toplam):** GRO düzeltmeli Receiver trafiği + Sender `tc netem` tarafından düşürülen paketlerin tahmini maliyeti (`qdisc_dropped_pkts × (ort. segment payload + 32 B TCP Hdr [+ 34 B IP/Eth])`).
- **UDP (Kesin Sender-Tarafı Toplam):** Sender'ın her koşulda gönderdiği `10.120.000 B` (L4+L7) / `10.460.000 B` (Wire) ile alıcıya gerçekten ulaşan `received_useful_bytes` arasındaki farkın `received_useful_bytes`'a oranı.

| Koşul | Yapay Kayıp | TCP Alınan Faydalı Veri | TCP Tahmini Düşen Paket Maliyeti (L4+L7) | **TCP Toplam Efektif L4+L7 Ek Yük (%)** *(Tahmini)* | **TCP Toplam Efektif Wire Ek Yük (%)** *(Tahmini)* | UDP Alınan Faydalı Veri | UDP Kayıp / Boşa Giden Trafik (L4+L7) | **UDP Efektif L4+L7 Ek Yük (%)** *(Teslim Edilene Oran)* | **UDP Efektif Wire Ek Yük (%)** *(Teslim Edilene Oran)* |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | %0 | 10.000.000 B (%100) | 0 B | **%6,21** | **%12,80** | 10.000.000 B (%100) | 0 B | **%1,20** | **%4,60** |
| **T02** | %1 | 10.000.000 B (%100) | ~103.158 B | **%6,68** | **%12,70** | 9.901.333 B (%99,0) | 99.851 B | **%2,21** | **%5,64** |
| **T03** | %5 | 10.000.000 B (%100) | ~518.318 B | **%10,21** | **%15,64** | 9.515.667 B (%95,2) | 490.145 B | **%6,35** | **%9,92** |
| **T04** | %10 | 10.000.000 B (%100) | ~862.793 B | **%12,22** | **%16,14** | 9.012.667 B (%90,1) | 999.181 B | **%12,29** | **%16,06** |

---

## 7. Sonuçların Yorumlanması

1. **Normal (Kayıpsız) Ağ Koşullarında UDP Çok Daha Hafiftir:** %0 kayıpta UDP, 4 byte'lık uygulama seviyesi Sequence Number dahil yalnızca **%1,20** (L4+L7) / **%4,60** (Wire) ek yük üretirken; TCP, 32 B'lık başlıkları ve geri dönen saf ACK trafiği nedeniyle hızına bağlı olarak **%4,98–%6,40** (L4+L7) / **%10,28–%13,20** (Wire) ek yük üretmektedir — yani TCP'nin taşıma ek yükü UDP'nin **4,2× ile 5,3×** katıdır.
2. **Artan Hız TCP'nin Göreli Ek Yükünü Azaltır, UDP'ninkini Değiştirmez:** 1 Mbps'den (`T05`) 50 Mbps'ye (`T07`) çıkıldığında TCP'nin çekirdek tampon birleştirmesi (1000 B → 1448 B MSS) ve kümülatif ACK davranışı saf ACK sayısını %38 azaltarak TCP'nin GRO-düzeltmeli L4 ek yükünü **%6,40'tan %5,15'e** düşürmüştür. UDP ise her hızda 10.000 sabit datagram ürettiği için %1,20 oranında sabit kalmıştır.
3. **Yüksek Kayıpta (%10 — T04) "Efektif Maliyet" Makası Kapanır:** Paket kaybı arttıkça TCP'de yeniden iletimler ve SACK/Dup ACK trafiği toplam gönderici yükünü **~%12,22 (L4+L7) / ~%16,14 (Wire)** düzeyine çıkarır; ancak dosya **%100 eksiksiz** ulaşır. UDP'de ise alıcıya ulaşan paket başı ek yük hâlâ %1,20 görünse de göndericinin harcayıp yolda kaybettiği ~987 datagram hesaba katıldığında teslim edilen faydalı byte başına efektif maliyet **%12,29 (L4+L7) / %16,06 (Wire)** ile TCP'yi yakalar — üstelik alıcıdaki dosya **%9,87 eksik** kalır.
4. **Protokol Seçimi Ödünleşimi:** Düşük kayıplı ve gecikmeye duyarlı (gerçek zamanlı ses/video/telemetri) akışlarda UDP'nin sabit 8 B başlığı ve sıfır ACK maliyeti büyük bant genişliği verimliliği sağlar. Veri bütünlüğünün zorunlu olduğu dosya aktarımı gibi uygulamalarda ise TCP'nin ek başlık, ACK ve retransmission maliyeti güvenilir teslimatın karşılığıdır; yüksek kayıplı hatlarda UDP'ye uygulama seviyesinde yeniden iletim eklenseydi benzer ek yükler yeniden ortaya çıkacaktı.

---

## 8. Ölçüm Sınırlamaları

1. **Receiver-Taraflı Yakalama:** Tüm `.pcapng` dosyaları Receiver VM'de yakalandığından, Sender çıkışında `tc netem` tarafından düşürülen orijinal TCP ve UDP paketleri PCAPNG'de yer almaz. Bu sınırlama, Sender tarafındaki `tc -s qdisc` sayaçları ve Sender CSV dosyaları kullanılarak Bölüm 6'da şeffaf biçimde telafi edilmiştir.
2. **GRO (Generic Receive Offload) Etkisi:** Receiver sanal ağ kartı (`hv_netvsc`), özellikle yüksek hız (`T07`) ve yüksek kayıp (`T03`, `T04`) koşularında ardışık TCP segmentlerini `dumpcap` yakalamasından önce birleştirmiştir. Ham PCAPNG başlık toplamları ile GRO-düzeltmeli değerler bu nedenle ayrı sütunlarda raporlanmıştır.
3. **T01 Koşusunda `qdisc` Dosyasının Bulunmaması:** `T01` (%0 kayıp, 5 Mbps) koşusu için `results/tcp/` ve `results/udp/` altında `_qdisc.txt` kaydı yer almadığından `overhead.csv` içinde `T01` için `qdisc_dropped_pkts` hücresi boş bırakılmıştır (`T01`'de kayıp %0 ve `netem` kapalıdır).
4. **TCP Seçeneklerinin İşletim Sistemine Bağlılığı:** Gözlemlenen 32 B / 40 B / 44 B / 52 B TCP başlık boyutları Ubuntu 24.04 Linux çekirdeğinin varsayılan TCP seçeneklerine (Timestamps, SACK, Window Scale) bağlıdır; farklı işletim sistemlerinde veya `net.ipv4.tcp_timestamps = 0` ayarında TCP başlık yükü ~12 B/paket daha düşük ölçülecektir.
5. **Ethernet FCS (4 B) ve Fiziksel Katman Önekleri:** `dumpcap` yakalamalarında `frame.len` 14 B Ethernet başlığını içerir ancak 4 B Ethernet FCS (CRC) ve fiziksel katman preamble/IFG byte'larını içermez.

---

## 9. Kullanılan Araçlar ve Kaynaklar

### Araçlar
- **Wireshark / `tshark` 5.0.0:** 42 adet TCP ve UDP `.pcapng` dosyasının alan bazlı (`frame.len`, `ip.hdr_len`, `tcp.hdr_len`, `tcp.len`, `udp.length`, `tcp.analysis.*`) çıkarımı ve doğrulaması.
- **Python 3:** Ayrık byte toplama, çift sayım doğrulama testleri (`assert`), `results/comparison/overhead.csv` üretimi ve `qdisc` sağlamaları.
- **Önceki Aşama Verileri:** `captures/tcp/`, `captures/udp/`, `results/tcp/`, `results/udp/`.

### Kaynaklar
- RFC 9293 — *Transmission Control Protocol (TCP)*: https://www.rfc-editor.org/rfc/rfc9293
- RFC 768 — *User Datagram Protocol (UDP)*: https://www.rfc-editor.org/rfc/rfc768
- RFC 2018 — *TCP Selective Acknowledgment Options (SACK)*: https://www.rfc-editor.org/rfc/rfc2018
- RFC 7323 — *TCP Extensions for High Performance (Window Scale & Timestamps)*: https://www.rfc-editor.org/rfc/rfc7323
- Proje içi referanslar: `README.md`, `docs/tcp_implementation.md`, `docs/udp_implementation.md`, `docs/test_methodology.md`, `docs/tcp_analysis.md`, `results/comparison/overhead.csv`
