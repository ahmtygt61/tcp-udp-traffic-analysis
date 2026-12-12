# Wireshark ile UDP Trafik Analizi

Bu doküman, proje kapsamında C11 ve POSIX Socket API ile geliştirilen UDP gönderici (`src/udp/sender.c`) ve alıcı (`src/udp/receiver.c`) uygulamalarının gerçek ağ deneylerinden elde edilen **21 adet PCAPNG trafik kaydının** (`captures/udp/`) Wireshark ve paket düzeyinde analizini sunar. Tüm paket sayıları, zaman damgaları ve kayıp verileri `results/udp/` altındaki 42 CSV ölçüm dosyası, `tc/netem` kuyruk istatistikleri (`*_qdisc.txt`) ve ortak `test_data/payload.bin` dosyasıyla çapraz doğrulanmıştır.

Deney ortamı ve uygulama mimarisi ayrıntıları için bkz. [network_setup.md](network_setup.md), [udp_implementation.md](udp_implementation.md) ve [test_methodology.md](test_methodology.md).

---

## 1. Analiz Kapsamı ve Veri Bütünlüğü Doğrulaması

- **Test topolojisi:** Windows 11 üzerinde Hyper-V Private sanal anahtarına bağlı iki Ubuntu Server 24.04 sanal makinesi (`eth1`).
  - **Sender VM:** `192.168.56.10` (MAC: `00:15:5d:07:3a:04`)
  - **Receiver VM:** `192.168.56.11` (MAC: `00:15:5d:07:3a:03`), dinleme portu `UDP/5001`
- **Ortak test verisi:** `test_data/payload.bin` — tam `10.000.000` bayt (`10.000` adet `1000` baytlık parça), SHA-256: `55720ea9a5fdd469cedbe29f0ccd66a585a20a9c3baa2d3133157d0c9e423876`.
- **İncelenen kayıtlar:** 7 deney koşulu (`T01`–`T07`) × 3 tekrar = **21 PCAPNG** dosyası (`captures/udp/T01_run1_udp_receiver.pcapng` – `T07_run3_udp_receiver.pcapng`).
- **Yakalama kalitesi (`dumpcap` ISB doğrulaması):** Tüm 21 kayıtta `dumpcap` arayüzü `eth1` (Ethernet II, `snaplen = 262144`, nanosaniye zaman çözünürlüğü `10^-9 s`) olup, PCAPNG Interface Statistics Block (`ISB`) alanlarında **`ifdrop = 0`** doğrulanmıştır. Yani yakalama aracının kendisi hiçbir koşuda paket düşürmemiştir.
- **Toplam veri doğrulaması:** 21 koşuda gönderilen toplam `210.000` UDP datagramından **`205.289`** adedi alıcıda yakalanmış, **`4.711`** adedi yapay kayıp koşullarında (`T02`–`T04`) düşmüştür. Yakalanan `205.289` paketin **tamamının** 1000 baytlık uygulama verisi `test_data/payload.bin` içindeki ilgili ofsetle (`seq × 1000`) bit düzeyinde `%100` eşleşmiştir.

---

## 2. Kullanılan Wireshark Filtreleri

Receiver tarafında kayıtlar `dumpcap` ile yakalanırken yakalama filtresi (capture filter) olarak `host 192.168.56.10 and udp port 5001` kullanılmıştır. Wireshark arayüzünde inceleme, doğrulama ve ekran görüntüsü alma sürecinde kullanılan görüntüleme filtreleri (display filters) aşağıda belgelenmiştir:

| Amaç | Wireshark Display Filter | Açıklama |
|---|---|---|
| Tüm UDP trafiğini listeleme | `udp` | Kayıttaki tüm UDP datagramlarını görüntüler. |
| Proje UDP portunu izole etme | `udp.port == 5001` | Kaynak veya hedef portu `5001` olan tüm UDP paketlerini filtreler. |
| Gönderici → Alıcı yönünü doğrulama | `ip.src == 192.168.56.10 && ip.dst == 192.168.56.11 && udp.dstport == 5001` | Yalnızca Sender'dan Receiver'ın 5001 portuna giden veri akışını gösterir. |
| Geri dönüş (ACK / kontrol) trafiği kontrolü | `ip.src == 192.168.56.11` | Alıcıdan göndericiye dönen herhangi bir paket olup olmadığını test eder (tüm kayıtlarda **0 paket**). |
| Belirli bir UDP uzunluğunu doğrulama | `udp.length == 1012` | Tüm datagramların 8 bayt başlık + 1004 bayt payload (`1012` bayt) taşıdığını teyit eder. |
| UDP Checksum durumunu filtreleme | `udp.checksum.status == 1` / `udp.checksum == 0x0000` | Checksum doğrulaması açıkken geçerli veya sıfır (`0x0000`) checksum değerine sahip paketleri ayırır. |
| İlk paket (Sequence Number = `0`) | `udp.payload[0:4] == 00:00:00:00` | UDP payload'ın ilk 4 baytındaki big-endian Sequence Number'ı `0` olan paketi bulur. |
| Son paket (Sequence Number = `9999`) | `udp.payload[0:4] == 00:00:27:0f` | `9999` (`0x0000270f`) sıra numaralı son datagramı bulur. |
| Eksik Sequence Number doğrulama | `udp.payload[0:4] == 00:00:00:07` (ör. `T02_run1`) | Kayıp paketin kaydın hiçbir yerinde sonradan yeniden gönderilmediğini kanıtlar (**0 paket**). |
| Eksik paket + geri dönüş yokluğu tek filtrede | `udp.payload[0:4] == 00:00:00:45 \|\| ip.src == 192.168.56.11` | `T04_run1` kaydında hem kayıp Seq `69`'un hem de alıcı yanıtının hiç oluşmadığını tek adımda gösterir (**0 paket**). |
| Kayıp boşluğu çevresini inceleme | `frame.number >= 983 && frame.number <= 989` | Belirli bir kayıp boşluğunun hemen önceki ve sonraki paketlerini yalıtır. |

> **Wireshark ipucu:** `udp.payload[0:4]` sözdizimi (veya UDP başlık başından itibaren `udp[8:4]`), üst katman sezgisel ayrıştırıcılarından (heuristic dissector) etkilenmeden doğrudan UDP payload'ının ilk 4 baytına erişir. Rastgele ikili (`payload.bin`) verinin nadir durumlarda başka bir protokol gibi yorumlanmasını önlemek için `data.data[0:4]` yerine `udp.payload[0:4]` kullanılması önerilir. Ayrıca Checksum doğrulama etiketinin (`[correct]`) görünmesi için Wireshark'ta **Edit → Preferences → Protocols → UDP → Validate the UDP checksum if possible** seçeneği etkinleştirilmelidir.

---

## 3. UDP Paket ve Başlık (Header) Yapısı

### 3.1 Katmanlı Çerçeve Anatomisi

Tüm 21 kayıttaki `205.289` paketin tamamı birebir aynı katman boyutlarına sahiptir:

```text
+-------------------+------------------+-----------------+-----------------------+--------------------------+
|  Ethernet II      |  IPv4 Header     |  UDP Header     |  App Sequence Number  |  Application Payload     |
|  14 bayt          |  20 bayt (IHL=5) |  8 bayt (sabit) |  4 bayt (uint32 BE)   |  1000 bayt (payload.bin) |
+-------------------+------------------+-----------------+-----------------------+--------------------------+
|<---------------------------- Toplam Çerçeve: 1046 bayt (FCS hariç) -------------------------------------->|
                    |<------------ IPv4 Total Length: 1032 bayt ------------------------------------------->|
                                       |<-------- UDP Length: 1012 bayt ----------------------------------->|
                                                         |<---------- UDP Payload: 1004 bayt -------------->|
```

- **Ethernet II (14 bayt):** Kaynak MAC `00:15:5d:07:3a:04`, Hedef MAC `00:15:5d:07:3a:03`, EtherType `0x0800` (IPv4).
- **IPv4 (20 bayt):** `Version = 4`, `IHL = 5` (opsiyon yok), `Total Length = 1032`, `TTL = 64` (Linux varsayılanı), `Protocol = 17` (UDP), `Flags: Don't Fragment (DF) = 1`. Çerçeve IP boyutu (`1032` bayt) Ethernet MTU (`1500` bayt) sınırının altında olduğundan hiçbir pakette IP parçalanması (fragmentation) oluşmamıştır.

### 3.2 UDP Başlık Alanlarının İncelenmesi (RFC 768)

RFC 768'e göre UDP başlığı yalnızca **8 bayt** ve **4 sabit alandan** oluşur (`T01_run1_udp_receiver.pcapng`, Frame `#1` gerçek değerleriyle):

| Bayt Ofseti (UDP içi) | Alan Adı | Boyut | `T01_run1` Frame `#1` Değeri | Tüm Kayıtlardaki Gözlem |
|---:|---|---:|---|---|
| `0–1` | **Source Port** | 2 bayt (16 bit) | `48231` (`0xbc67`) | Her koşuda işletim sistemi tarafından atanan tekil geçici port (`32977`–`60906`). |
| `2–3` | **Destination Port** | 2 bayt (16 bit) | `5001` (`0x1389`) | 21 kaydın tamamındaki 205.289 pakette sabit `5001`. |
| `4–5` | **Length** | 2 bayt (16 bit) | `1012` (`0x03f4`) | 205.289 paketin tamamında sabit `1012` bayt (`8 + 1004`). |
| `6–7` | **Checksum** | 2 bayt (16 bit) | `0x1ed9` (`[correct]`) | 205.285 paket RFC 768 geçerli; 4 paket `0x0000` (bkz. Bölüm 3.2.3); **0 hatalı**. |

#### 3.2.1 Source Port ve Destination Port
- **Destination Port (`5001`):** `src/udp/receiver.c` soketi `bind()` ile tüm arayüzlerde `UDP/5001` portuna bağlar. Tüm 21 deneyde gelen tüm paketlerin hedef portu `5001` olarak doğrulanmıştır.
- **Source Port (Ephemeral Port):** `src/udp/sender.c` gönderici soketi için açık bir `bind()` çağırmaz; ilk `sendto()` çağrısında Linux çekirdeği `net.ipv4.ip_local_port_range` (`32768–60999`) aralığından rastgele bir geçici kaynak port atar ve koşu boyunca aynı soket üzerinden tüm 10.000 datagram bu tek kaynak porttan çıkar. `src/udp/receiver.c` ise ilk geçerli paketin `(src_ip, src_port)` çiftini akışın kaynağı olarak kilitler; yabancı kaynaklardan gelen paketler kabul edilmez (tüm 21 PCAPNG'de her dosya içinde tam olarak 1 adet kaynak port gözlenmiştir — bkz. Bölüm 5 tablosu).

#### 3.2.2 UDP Length Alanı
- UDP `Length` alanı, **UDP başlığı + UDP payload** toplam uzunluğunu bayt cinsinden taşır.
- Projede her uygulama veri parçası `CHUNK_SIZE = 1000` bayt, uygulama seviyesi Sequence Number başlığı `HEADER_SIZE = 4` bayttır; dolayısıyla UDP payload `1004` bayt, UDP `Length` alanı ise `8 + 1004 = 1012` bayt olur.
- `test_data/payload.bin` tam `10.000.000` bayt (1000'in tam katı) olduğu için son paket (`Seq = 9999`) dâhil **tüm** datagramlarda `udp.length == 1012` sabittir; dolgu (padding) veya kısa son parça gerekmemiştir.

#### 3.2.3 UDP Checksum Alanı
- IPv4 üzerinde UDP checksum; 12 baytlık **IPv4 pseudo-header** (`Source IP`, `Destination IP`, `0x00`, `Protocol = 17`, `UDP Length`), 8 baytlık UDP başlığı ve 1004 baytlık UDP payload üzerinden 16-bit birler tümleyeni (one's complement) toplamının tümleyeni olarak hesaplanır.
- 21 kayıttaki `205.289` paketin tamamında bağımsız RFC 768 checksum doğrulaması çalıştırılmıştır:
  - **`205.285` paket (`%99,998`):** Hesaplanan RFC 768 checksum değeriyle **bit düzeyinde eşleşen** geçerli, sıfır olmayan checksum değerine sahiptir.
  - **`0` paket:** Hatalı/bozuk checksum (`mismatch`) sayısı sıfırdır; aktarım sırasında bit bozulması yaşanmamıştır.
  - **`4` paket (`%0,002` — özel gözlem):** `T03_run3` Frame `#6988` (Seq `7333`), `T04_run2` Frame `#787` (Seq `876`) ve Frame `#1896` (Seq `2089`) ile `T07_run1` Frame `#1982` (Seq `1981`) paketlerinde `udp.checksum == 0x0000` görülmüştür. Bu 4 paketin tamamında bağımsız RFC 768 hesabı tam **`0xFFFF`** (yani tümleyen öncesi ham birler tümleyeni sonucu `0x0000`) üretmektedir. Rastgele 16-bit checksum uzayında `205.289 / 65.536 ≈ 3,13` paket için beklenen bu sınır durumda RFC 768 alanın `0xFFFF` yazılmasını öngörürken, Hyper-V sanal ağ sürücüsünün (`hv_netvsc`) checksum offload işlemi alana `0x0000` yazmıştır. IPv4 UDP standardında `0x0000` "checksum yok" anlamına geldiğinden alıcı işletim sistemi bu 4 paketi de hatasız kabul etmiş, 1000 baytlık içerikleri `payload.bin` ile `%100` doğrulanmıştır.

---

## 4. Uygulama Seviyesindeki Sequence Number Mekanizması

Standart UDP başlığında (TCP'nin aksine) sıra numarası (Sequence Number) alanı bulunmaz. Bu nedenle proje gereği `src/udp/sender.c` her datagramın payload başlangıcına `uint32_t` tipinde 4 baytlık sıra numarasını **network byte order (big-endian)** biçiminde (`htonl`) yazar:

```c
// src/udp/sender.c (satır 57-58)
uint32_t seq = htonl((uint32_t)packets);
memcpy(buffer, &seq, HEADER_SIZE);
```

Alıcı (`src/udp/receiver.c`, satır 78-79) gelen her datagramın ilk 4 baytını `ntohl()` ile host byte order'a çevirir, bitmap (`seen[]`) ile tekrarı kontrol eder ve veriyi dosya içinde `seq × 1000` konumuna `pwrite()` ile yazar.

- **Bayt konumları:** Ethernet çerçevesinin başından itibaren `42–45` (`0x2a–0x2d`), UDP segmentinin başından itibaren `8–11` (`udp[8:4]`), UDP payload başından itibaren `0–3` (`udp.payload[0:4]`) ofsetlerindedir.
- **Değer aralığı:** `0` (`00 00 00 00`) ile `9999` (`00 00 27 0f`) arasında tam `10.000` ardışık değer.

### 4.1 Gerçek Paketler Üzerinden Sequence Number Kanıtı (`T01_run1`)

Aşağıdaki tablo `captures/udp/T01_run1_udp_receiver.pcapng` kaydından alınan gerçek paketlerin başlangıç ve bitiş Sequence Number değerlerini göstermektedir (Kaynak Port: `48231` → Hedef Port: `5001`, UDP Length: `1012`):

| Wireshark Frame # | Göreli Zaman (s) | Δt Önceki Paketten (ms) | UDP Checksum | UDP Payload İlk 4 Bayt (Hex) | Sequence Number (Dec) | Payload Devamı İlk 8 Bayt (`payload.bin`) |
|---:|---:|---:|---|---|---:|---|
| `#1` | `0.000000` | `0.000` | `0x1ed9` | `00 00 00 00` | `0` | `6a 09 d5 d0 f4 af df 9e` |
| `#2` | `0.001596` | `1.596` | `0xb6d9` | `00 00 00 01` | `1` | `8f 1e dd d7 7a d5 23 fe` |
| `#3` | `0.003250` | `1.654` | `0xe7e3` | `00 00 00 02` | `2` | `f7 4d de 7f e3 9b e6 61` |
| `#4` | `0.004819` | `1.569` | `0x4bce` | `00 00 00 03` | `3` | `3b 34 52 ed b9 07 5b 36` |
| `#5` | `0.006392` | `1.574` | `0x5e0d` | `00 00 00 04` | `4` | `dc ef 87 5b 5b 17 a0 ff` |
| ... | ... | ... | ... | ... | ... | ... |
| `#10000` | `15.999994` | `1.363` | `0x8dc4` | `00 00 27 0f` | `9999` | `87 ef 40 fc 23 1a 05 ba` |

> **Wireshark'ta özel sütun olarak izleme:** Sequence Number'ı tüm paket listesinde doğrudan görmek için **Edit → Preferences → Appearance → Columns → `+` (Add)** üzerinden yeni bir sütun oluşturulabilir; **Type:** `Custom`, **Fields:** `udp.payload[0:4]` seçildiğinde her satırın yanında `00000000`, `00000001`, ..., `0000270f` şeklinde akış kesintisiz izlenir.

---

## 5. Gönderilen ve Benzersiz Alınan Datagram Sayıları (21 Koşu Çapraz Doğrulaması)

Aşağıdaki tabloda tüm 21 deney koşusunun PCAPNG ayrıştırma sonuçları, Sender/Receiver CSV sayaçları ve kayıplı koşullardaki `tc/netem` qdisc düşüm farklarıyla (`Δdropped`) birlikte sunulmuştur:

| Koşul / Tekrar | Yapay Kayıp | Hedef Hız (Mbps) | Src Port | Gönderilen (Sender CSV) | PCAPNG Yakalanan (= Benzersiz) | Alınan (Receiver CSV) | Eksik Seq (= CSV Kayıp) | `netem` ΔDrop | Kayıp Oranı (%) | Tekrarlı (`Dup`) | Sırasız (`OOO`) | Geri Yön (`Rev`) | Alıcı Durumu |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `T01_run1` | %0 | 5 | `48231` | 10.000 | 10.000 | 10.000 | 0 | — | 0,00% | 0 | 0 | 0 | `complete` |
| `T01_run2` | %0 | 5 | `32977` | 10.000 | 10.000 | 10.000 | 0 | — | 0,00% | 0 | 0 | 0 | `complete` |
| `T01_run3` | %0 | 5 | `56294` | 10.000 | 10.000 | 10.000 | 0 | — | 0,00% | 0 | 0 | 0 | `complete` |
| `T02_run1` | %1 | 5 | `52917` | 10.000 | 9.898 | 9.898 | 102 | 102 | 1,02% | 0 | 0 | 0 | `incomplete` |
| `T02_run2` | %1 | 5 | `60906` | 10.000 | 9.904 | 9.904 | 96 | 96 | 0,96% | 0 | 0 | 0 | `incomplete` |
| `T02_run3` | %1 | 5 | `47986` | 10.000 | 9.902 | 9.902 | 98 | 98 | 0,98% | 0 | 0 | 0 | `incomplete` |
| `T03_run1` | %5 | 5 | `47946` | 10.000 | 9.508 | 9.508 | 492 | 492 | 4,92% | 0 | 0 | 0 | `incomplete` |
| `T03_run2` | %5 | 5 | `40640` | 10.000 | 9.539 | 9.539 | 461 | 461 | 4,61% | 0 | 0 | 0 | `incomplete` |
| `T03_run3` | %5 | 5 | `36057` | 10.000 | 9.500 | 9.500 | 500 | 500 | 5,00% | 0 | 0 | 0 | `incomplete` |
| `T04_run1` | %10 | 5 | `37810` | 10.000 | 8.976 | 8.976 | 1.024 | 1.024 | 10,24% | 0 | 0 | 0 | `incomplete` |
| `T04_run2` | %10 | 5 | `46990` | 10.000 | 9.041 | 9.041 | 959 | 960* | 9,59% | 0 | 0 | 0 | `incomplete` |
| `T04_run3` | %10 | 5 | `43129` | 10.000 | 9.021 | 9.021 | 979 | 979 | 9,79% | 0 | 0 | 0 | `incomplete` |
| `T05_run1` | %0 | 1 | `46189` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T05_run2` | %0 | 1 | `36835` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T05_run3` | %0 | 1 | `47414` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T06_run1` | %0 | 10 | `57429` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T06_run2` | %0 | 10 | `33685` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T06_run3` | %0 | 10 | `44133` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T07_run1` | %0 | 50 | `39849` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T07_run2` | %0 | 50 | `60426` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |
| `T07_run3` | %0 | 50 | `43968` | 10.000 | 10.000 | 10.000 | 0 | 0 | 0,00% | 0 | 0 | 0 | `complete` |

*\*Not (`T04_run2`): `netem` arayüz genelindeki (`eth1`) tüm çıkış paketlerini saydığından, 16 saniyelik pencere içinde 959 UDP datagramına ek olarak 1 adet UDP dışı arka plan kontrol çerçevesinin (ör. ARP/komşuluk keşfi) düşürülmesi `Δdropped = 960` üretmiştir. Diğer 8 kayıplı koşunun tamamında `netem` düşümü ile eksik UDP Sequence Number sayısı birebir aynıdır.*

**Önemli çapraz doğrulama sonucu:** 21 koşunun tamamında **PCAPNG paket sayısı = PCAPNG benzersiz Sequence sayısı = Receiver CSV `received_packets`** ve **PCAPNG yakalama süresi ile Receiver CSV `duration_s` arasındaki fark < `0,8 ms`** olarak doğrulanmıştır. Bu sonuç, alıcı soket tamponunun (`SO_RCVBUF`) hiçbir koşuda taşmadığını ve gözlenen kayıpların tamamının ağ katmanındaki yapay `tc/netem` kuralından kaynaklandığını kesinleştirir.

---

## 6. Normal ve Yapay Paket Kaybı Koşullarında UDP Davranışı

### 6.1 Koşul Bazlı Özet Karşılaştırma (`T01`–`T04`, Hedef Hız: `5 Mbps`, `n = 3`)

| Test ID | Yapay Kayıp | Ort. Benzersiz Alınan (/ 10.000) | Ort. Eksik Paket | Ort. Kayıp Oranı (%) | Sender Süresi (s) | Alıcı Süresi (s) | Alıcı Goodput (Mbps) | Ort. Paket Aralığı IAT (ms) | Medyan IAT (ms) | Maks. Ardışık Kayıp (Burst) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | %0 | 10.000,00 | 0,00 | %0,000 | 15,9986 | 16,0000 | 5,0000 | 1,6002 | 1,5999 | 0 |
| **T02** | %1 | 9.901,33 | 98,67 | %0,987 | 15,9985 | 15,9986 | 4,9511 | 1,6160 | 1,6005 | 2 |
| **T03** | %5 | 9.515,67 | 484,33 | %4,843 | 15,9985 | 15,9982 | 4,7584 | 1,6814 | 1,6015 | 3 |
| **T04** | %10 | 9.012,67 | 987,33 | %9,873 | 15,9985 | 15,9971 | 4,5071 | 1,7752 | 1,6030 | 4 |

### 6.2 Normal Ağ Koşulunda Davranış (`T01`, %0 Kayıp, 5 Mbps)

- Üç tekrarın tamamında gönderilen `10.000` datagramın tamamı (`Seq 0` – `Seq 9999`) kayıpsız, tekrarsız ve tam sıralı (`out_of_order = 0`) olarak alınmıştır.
- Teorik paket aralığı $\frac{1000 \times 8\ \text{bit}}{5 \times 10^6\ \text{bit/s}} = 1{,}600\ \text{ms}$ olup, PCAPNG'deki gözlenen ortalama varış aralığı `1,6002 ms` (medyan `1,5999 ms`) ile neredeyse birebir örtüşmüştür.
- Alıcı, `10.000`. benzersiz paketi aldığı anda bekleme süresine girmeden (`idle_timeout` tetiklenmeden) `status = complete` ile sonlanmıştır.

### 6.3 Yapay Paket Kaybında Eksik Sequence Number Tespiti ve Boşluk (Burst) Analizi (`T02`–`T04`)

`tc/netem` her paketi bağımsız olasılıkla ($p \in \{0{,}01,\ 0{,}05,\ 0{,}10\}$) Sender `eth1` çıkışında düşürür. Bu nedenle Receiver PCAPNG kayıtlarında hem eksik Sequence Number sıçramaları hem de bu sıçramalara karşılık gelen $\Delta t \approx (k + 1) \times 1{,}6\ \text{ms}$ (burada $k$ ardışık kayıp paket sayısıdır) zaman boşlukları açıkça gözlemlenir.

#### Gerçek Kayıtlardan Somut Eksik Sequence Number Örnekleri

| Kayıt Dosyası | Koşul | Önceki Frame / Seq (Hex) | Sonraki Frame / Seq (Hex) | Eksik Sequence Number(lar) | Kayıp Uzunluğu ($k$) | Gözlenen $\Delta t$ (ms) | Beklenen $\approx (k+1)\times 1{,}6$ (ms) |
|---|---|---|---|:---|---:|---:|---:|
| `T02_run1_udp_receiver.pcapng` | %1 | `#7` / `6` (`00 00 00 06`) | `#8` / `8` (`00 00 00 08`) | `7` (`00 00 00 07`) | 1 | `2,860` | `~3,2` |
| `T02_run1_udp_receiver.pcapng` | %1 | `#61` / `61` (`00 00 00 3d`) | `#62` / `63` (`00 00 00 3f`) | `62` (`00 00 00 3e`) | 1 | `3,199` | `~3,2` |
| `T03_run1_udp_receiver.pcapng` | %5 | `#15` / `14` (`00 00 00 0e`) | `#16` / `16` (`00 00 00 10`) | `15` (`00 00 00 0f`) | 1 | `3,273` | `~3,2` |
| `T03_run1_udp_receiver.pcapng` | %5 | `#204` / `207` (`00 00 00 cf`) | `#205` / `210` (`00 00 00 d2`) | `208, 209` | 2 | `4,827` | `~4,8` |
| `T04_run1_udp_receiver.pcapng` | %10 | `#69` / `68` (`00 00 00 44`) | `#70` / `70` (`00 00 00 46`) | `69` (`00 00 00 45`) | 1 | `3,199` | `~3,2` |
| `T04_run1_udp_receiver.pcapng` | %10 | `#985` / `1090` (`00 00 04 42`) | `#986` / `1094` (`00 00 04 46`) | `1091, 1092, 1093` | 3 | `6,513` | `~6,4` |
| `T04_run2_udp_receiver.pcapng` | %10 | `#427` / `470` (`00 00 01 d6`) | `#428` / `475` (`00 00 01 db`) | `471, 472, 473, 474` | 4 | `7,965` | `~8,0` |

#### Kayıp Boşluğu (Burst) Dağılımı

| Koşul / Tekrar | Toplam Eksik | Boşluk (Olay) Sayısı | 1 Paketlik Kayıp | 2 Ardışık Kayıp | 3 Ardışık Kayıp | 4 Ardışık Kayıp | İlk 5 Eksik Sequence Number |
|---|---:|---:|---:|---:|---:|---:|---|
| `T02_run1` (%1) | 102 | 102 | 102 | 0 | 0 | 0 | `7, 62, 386, 505, 655` |
| `T02_run2` (%1) | 96 | 95 | 94 | 1 | 0 | 0 | `129, 315, 332, 742, 761` |
| `T02_run3` (%1) | 98 | 97 | 96 | 1 | 0 | 0 | `79, 103, 200, 267, 309` |
| `T03_run1` (%5) | 492 | 465 | 438 | 27 | 0 | 0 | `15, 76, 117, 144, 208` |
| `T03_run2` (%5) | 461 | 443 | 425 | 18 | 0 | 0 | `46, 74, 77, 82, 93` |
| `T03_run3` (%5) | 500 | 477 | 456 | 19 | 2 | 0 | `15, 60, 102, 108, 115` |
| `T04_run1` (%10) | 1.024 | 918 | 819 | 92 | 7 | 0 | `69, 75, 78, 118, 120` |
| `T04_run2` (%10) | 959 | 854 | 757 | 90 | 6 | 1 | `20, 39, 47, 51, 54` |
| `T04_run3` (%10) | 979 | 876 | 786 | 78 | 11 | 1 | `1, 5, 6, 17, 29` |

- **İstatistiksel uyum:** Bağımsız $p = 0{,}10$ Bernoulli düşüm modelinde ardışık 2 paket kayıp olasılığı $(1-p)\cdot p^2$, ardışık 3 paket kayıp olasılığı $(1-p)\cdot p^3$ civarındadır. `T04` tekrarlarında 2'li (`78–92`), 3'lü (`6–11`) ve 4'lü (`0–1`) ardışık kayıpların gözlenmesi, `netem` kayıp modelinin beklenen istatistiksel dağılımıyla tam uyumludur.
- **Zamanlama ve goodput etkisi:** Kayıp oranı `%0 → %10` arttıkça medyan IAT neredeyse değişmemiştir (`1,600 ms → 1,603 ms`), çünkü kaybolmayan ardışık paketler hâlâ `1,6 ms` arayla gönderilmeye devam eder; ancak ortalama IAT (`1,600 ms → 1,775 ms`) ve P99 IAT (`2,314 ms → 4,525 ms`) boşluklar nedeniyle yükselmiştir. Sender hızı ve süresi (`15,9985 s`, `5,0005 Mbps`) sabit kalırken, alıcı goodput'u doğrudan $\text{Goodput} \approx 5{,}0 \times (1 - p)$ ilişkisiyle doğrusal düşüş göstermiştir (`5,000 → 4,951 → 4,758 → 4,507 Mbps`).

---

## 7. Artan Gönderim Hızlarında Gözlemlenen UDP Davranışı (`T05`, `T01`, `T06`, `T07`)

Kayıpsız koşullarda (`%0` yapay kayıp) hedef hız `1 Mbps`'den `50 Mbps`'e çıkarıldığında PCAPNG kayıtlarından ölçülen zamanlama ve aktarım özellikleri aşağıdadır (`n = 3` tekrar ortalaması):

| Test ID | Hedef Hız (Mbps) | Teorik IAT (ms) | Gözlenen Ort. IAT (ms) | Medyan IAT (ms) | P99 IAT (ms) | Maks. IAT (ms) | PCAPNG Süresi (s) | Alıcı Goodput (Mbps) | Kayıp / Sırasız |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T05** | 1 | `8,0000` | `8,0001` | `7,9950` | `8,7845` | `10,1957` | `79,9926` | `1,0001` | 0 / 0 |
| **T01** | 5 | `1,6000` | `1,6002` | `1,5999` | `2,3136` | `5,0814` | `16,0003` | `5,0000` | 0 / 0 |
| **T06** | 10 | `0,8000` | `0,8000` | `0,7994` | `1,1104` | `2,2168` | `7,9993` | `10,0012` | 0 / 0 |
| **T07** | 50 | `0,1600` | `0,1600` | `0,1591` | `0,2896` | `1,2755` | `1,5998` | `50,0099` | 0 / 0 |

### Gözlemler ve Yorum
1. **Hassas hız ölçekleme ve mutlak zamanlama (pacing):** Hedef hız 50 kat artırıldığında (`1 → 50 Mbps`) aktarım süresi tam `50` kat kısalmış (`79,99 s → 1,60 s`), ortalama paket varış aralığı `8,000 ms`'den `0,160 ms`'ye inmiştir. `src/udp/sender.c`'deki `CLOCK_MONOTONIC` + `TIMER_ABSTIME` mutlak zamanlama tasarımı zaman kaymasının (drift) birikmesini engellemiştir.
2. **Mikro-patlama (micro-burst) telafisi:** `T01`, `T06` ve `T07` kayıtlarında işletim sistemi zamanlayıcısının (VM scheduler) anlık gecikmesi nedeniyle tekil paketlerde `max IAT` `1–5 ms` düzeyine çıkabilmiş, hemen ardından mutlak hedef zamanı yakalamak için `min IAT ≈ 0,000 ms` ile birkaç datagram arka arkaya gönderilmiştir.
3. **50 Mbps'de neden %0 kayıp gözlenmiştir?** Ön doğrulama testlerinde (`docs/network_setup.md`) Hyper-V sanal ağının kapasitesi `~20 Gbps` ölçülmüştür. `50 Mbps` faydalı veri (kablo üzerinde Ethernet/IP/UDP başlıklarıyla `52,3 Mbps`), bağlantı kapasitesinin yalnızca `%0,26`'sına karşılık gelir; alıcı çekirdek tamponu bu hızı rahatlıkla tükettiği için tampon taşması veya sırasız teslim (`out_of_order = 0`) oluşmamıştır.
4. **Darboğazlı gerçek ağlarda beklenen etki:** UDP'de tıkanıklık kontrolü (congestion control) ve akış kontrolü (flow control) bulunmadığından, gönderim hızı ağ yolundaki darboğaz kapasitesini veya alıcı işleme hızını aştığı anda gönderici hızını düşürmez; ara yönlendirici kuyrukları ya da alıcı soket tamponu taşarak kontrolsüz paket kaybı başlar.

---

## 8. UDP'nin Kayıp Veriyi Otomatik Olarak Yeniden Göndermediğinin Kanıtı

Gerçek PCAPNG ve CSV kayıtları, UDP'nin paket kayıplarını telafi etmek için hiçbir otomatik yeniden gönderim (retransmission) yapmadığını **dört bağımsız kanıtla** doğrulamaktadır:

1. **Alıcıdan göndericiye sıfır geri bildirim trafiği:** Tüm 21 PCAPNG kaydında `ip.src == 192.168.56.11` filtresi **0 paket** döndürür. TCP'deki gibi ACK, Duplicate ACK veya SACK paketleri yoktur; gönderici hangi datagramların ulaştığından veya düştüğünden tamamen habersizdir.
2. **Sıfır yinelenen (duplicate) Sequence Number:** 21 kaydın tamamındaki `205.289` paketin her biri benzersiz Sequence Number taşır (`duplicate = 0`). Hiçbir datagram ikinci kez iletilmemiştir.
3. **Eksik Sequence Number'ların kayıtta bir daha hiç görünmemesi:** Örneğin `T02_run1`'de Frame `#7` (Seq `6`) ile `#8` (Seq `8`) arasında düşen `Seq 7` (`udp.payload[0:4] == 00:00:00:07`) veya `T04_run1`'de düşen `Seq 69` (`udp.payload[0:4] == 00:00:00:45`) ve `Seq 1091–1093` için tüm kayıt tarandığında **0 eşleşme** elde edilir.
4. **Sabit gönderici süresi ve eksik dosya tamamlaması (`incomplete`):** `%1`, `%5` ve `%10` yapay kayıpta dahi `udp_sender` tam `10.000` datagramı `15,9985 s` içinde gönderip `status = complete` ile çıkarken (bkz. `results/udp/T04_run1_udp_sender.csv`), `udp_receiver` son gelen paketten sonra `3 saniye` boşta kalıp (`idle_timeout`) `status = incomplete` ve `lost_packets = 1024` ile sonlanır. Eksik bayt bölgeleri çıktı dosyasında kalıcı boşluk olarak kalır.

---

## 9. Açıklamalı Wireshark Ekran Görüntüleri

Bu bölümdeki ekran görüntüleri `captures/udp/screenshots/` dizininde yer almak üzere standart adlandırmayla hazırlanmıştır. Her görsel gerçek deney PCAPNG kayıtlarından alınmıştır:

### 9.1 Normal Koşul Genel Akış ve Filtreleme (`T01_run1`)
![T01 normal koşul UDP trafik görünümü ve port 5001 filtresi](../captures/udp/screenshots/01_t01_udp_overview_filter.png)
- **Kaynak kayıt:** `captures/udp/T01_run1_udp_receiver.pcapng` | **Filtre:** `udp.port == 5001`
- **Gözlem:** Alt durum çubuğunda `Packets: 10000 · Displayed: 10000 (100.0%)` görünür. Tüm trafik tek yönlüdür (`192.168.56.10:48231 → 192.168.56.11:5001`) ve tüm paketlerde `Len=1004` sabittir.

### 9.2 UDP Header Yapısı ve İlk Paket Sequence Number = `0` (`T01_run1`, Frame `#1`)
![T01 Frame 1 UDP başlık alanları ve ilk 4 bayt Sequence Number 0](../captures/udp/screenshots/02_t01_udp_header_and_seq0.png)
- **Kaynak kayıt:** `captures/udp/T01_run1_udp_receiver.pcapng` | **Seçili Paket:** Frame `#1`
- **Gözlem:** Packet Details bölmesinde `Source Port: 48231`, `Destination Port: 5001`, `Length: 1012`, `Checksum: 0x1ed9 [correct]` ve `UDP payload (1004 bytes)` açık durumdadır. Packet Bytes bölmesinde UDP payload'ın ilk 4 baytı `00 00 00 00` (`Seq = 0`) vurgulanmıştır.

### 9.3 Son Paket Sequence Number = `9999` ve Kayıpsız Tamamlanma (`T01_run1`, Frame `#10000`)
![T01 Frame 10000 son paket ve Sequence Number 9999 hex 0000270f](../captures/udp/screenshots/03_t01_seq_progression_last.png)
- **Kaynak kayıt:** `captures/udp/T01_run1_udp_receiver.pcapng` | **Filtre:** `frame.number >= 9995 && frame.number <= 10000` | **Seçili Paket:** Frame `#10000`
- **Gözlem:** Üst listede son altı paket (`00:00:27:0a` – `00:00:27:0f`), `15.999994 s` göreli zamanda ulaşan `#10000`. pakette ise `Checksum: 0x8dc4 [correct]`, `Stream Packet Number: 10000` ve ilk 4 payload baytının `00 00 27 0f` (`9999` decimal) olduğu görülür. `0`'dan `9999`'a tam `10.000` datagram eksiksiz teslim edilmiştir.

### 9.4 %1 Yapay Kayıpta Eksik Sequence Number Tespiti (`T02_run1`, Frame `#7` → `#8`)
![T02 %1 kayıpta Seq 6'dan Seq 8'e atlama ve eksik Seq 7](../captures/udp/screenshots/04_t02_loss1_missing_seq7.png)
- **Kaynak kayıt:** `captures/udp/T02_run1_udp_receiver.pcapng` | **Filtre:** `frame.number >= 5 && frame.number <= 10`
- **Gözlem:** Frame `#7` (`00 00 00 06`, Seq `6`) paketini doğrudan Frame `#8` (`00 00 00 08`, Seq `8`) izler. Aradaki zaman farkı `1,6 ms` yerine `2,860 ms`'ye çıkar; `Seq 7` (`00 00 00 07`) ağda kaybolmuştur.

### 9.5 %10 Yapay Kayıpta Ardışık Paket Kaybı / Burst (`T04_run1`, Frame `#985` → `#986`)
![T04 %10 kayıpta ardışık 3 paket kaybı Seq 1091-1093](../captures/udp/screenshots/05_t04_loss10_burst_gap.png)
- **Kaynak kayıt:** `captures/udp/T04_run1_udp_receiver.pcapng` | **Filtre:** `frame.number >= 983 && frame.number <= 989`
- **Gözlem:** Alt durum çubuğunda toplam yakalanan paket sayısı `8976` (`1024` kayıp, `%10,24`) görünür. Frame `#985` (`00 00 04 42`, Seq `1090`) sonrası Frame `#986` (`00 00 04 46`, Seq `1094`) gelerek **3 ardışık datagramın** (`1091, 1092, 1093`) kaybolduğunu ve `Δt = 6,513 ms` boşluk oluştuğunu gösterir.

### 9.6 Otomatik Retransmission ve Geri Dönüş Trafiği Yokluğunun Kanıtı (`T04_run1`)
![T04 eksik paket Seq 69 ve alıcı kaynaklı paket filtresinin 0 sonuç döndürmesi](../captures/udp/screenshots/06_t04_no_retransmission_proof.png)
- **Kaynak kayıt:** `captures/udp/T04_run1_udp_receiver.pcapng` | **Filtre:** `udp.payload[0:4] == 00:00:00:45 || ip.src == 192.168.56.11`
- **Gözlem:** Paket listesi tamamen boştur (`Displayed: 0 (0.0%)`). Bu görünüm hem eksik `Seq 69` (`0x45`) paketinin kaydın devamında hiçbir zaman yeniden gönderilmediğini hem de alıcıdan göndericiye tek bir ACK/kontrol paketi dönmediğini tek karede kanıtlar.

### 9.7 Artan Gönderim Hızları Karşılaştırması: `1 Mbps` (`T05_run1`) ve `50 Mbps` (`T07_run1`)
![T05 1 Mbps düşük hızda 8 ms paket varış aralığı](../captures/udp/screenshots/07_t05_1mbps_timing.png)
![T07 50 Mbps yüksek hızda 0.16 ms paket varış aralığı ve I/O görünümü](../captures/udp/screenshots/08_t07_50mbps_timing.png)
- **Kaynak kayıtlar:** `captures/udp/T05_run1_udp_receiver.pcapng` ve `captures/udp/T07_run1_udp_receiver.pcapng` | **Filtre:** `udp.port == 5001`
- **Gözlem:** Her iki kayıtta da `10.000/10.000` paket kayıpsız ulaşmıştır. Zaman damgaları karşılaştırıldığında `T05` (1 Mbps) paketlerinin `~8,00 ms` aralıkla (`79,99 s` toplam süre), `T07` (50 Mbps) paketlerinin ise `~0,16 ms` aralıkla (`1,60 s` toplam süre) aktığı doğrudan görülür.

---

## 10. Bulguların UDP'nin Çalışma Mantığıyla İlişkilendirilmesi

Gerçek trafik kayıtlarından elde edilen tüm ölçüm ve gözlemler, UDP'nin (RFC 768) temel tasarım felsefesini doğrudan yansıtmaktadır:

- **Bağlantısız (Connectionless) ve durumsuz (Stateless) iletim:** TCP'deki 3-way handshake veya bağlantı sonlandırma (FIN) paketleri bulunmadığından ilk veri paketi (`Frame #1`, `Seq = 0`) doğrudan aktarımı başlatır. Alıcı ve gönderici arasında paylaşılan bir oturum durumu yoktur.
- **Minimal başlık ek yükü (8 bayt):** UDP yalnızca port eşleme, uzunluk ve isteğe bağlı hata denetimi (checksum) sunar; sıra numarası, pencere boyutu ve bayrak alanları taşımaz. Bu çalışmada kayıpları ölçebilmek için `4` baytlık Sequence Number uygulama katmanına eklenmek zorunda kalınmıştır.
- **En iyi çaba (Best-Effort) teslimat ve güvenilirlik yokluğu:** Ağda paket kaybı oluştuğunda (`T02`–`T04`) UDP bunu tespit etmez ve yeniden gönderim yapmaz. Bunun sonucunda gönderici aktarım süresi sabit kalır (`16,00 s`), ancak kaybolan datagramlar kalıcı veri kaybına dönüşür.
- **Akış ve tıkanıklık kontrolü olmaması:** Gönderim temposu tamamen uygulama katmanındaki pacing algoritması tarafından belirlenmiştir. Hız, ağ kapasitesinin altında kaldığı sürece (`T05`–`T07`) kayıpsız ve öngörülebilir düşük gecikme elde edilir; ancak kapasite aşılırsa UDP trafiği geri çekilmez.
- **Uygulama seçimi açısından anlamı:** Tam veri bütünlüğünün zorunlu olduğu dosya aktarımı gibi iş yüklerinde saf UDP yetersizdir (güvenilirlik gerekiyorsa ya TCP tercih edilmeli ya da QUIC gibi uygulama katmanı kurtarma mekanizmaları eklenmelidir). Buna karşılık canlı ses/görüntü (VoIP, WebRTC), çevrimiçi oyun durum güncellemeleri veya yüksek frekanslı telemetri gibi **sabit zamanlamanın** kısmi paket kaybından daha kritik olduğu senaryolarda UDP'nin öngörülebilir `16,00 s` sabit süreli davranışı belirgin avantaj sağlar.

---

## 11. Kullanılan Araçlar ve Kaynaklar

### Kullanılan Araçlar
- **Trafik yakalama ve inceleme:** `dumpcap` (Wireshark CLI yakalama aracı, Ubuntu 24.04 Receiver VM) ve **Wireshark** (PCAPNG görüntüleme, filtreleme, paket detay/bayt incelemesi ve ekran görüntüleri).
- **Paket düzeyi çapraz doğrulama:** Python 3.14 standart kütüphanesi (`struct`, `csv`, `statistics`) ile 21 PCAPNG dosyasının ikili ayrıştırılması (SHB/IDB/ISB/EPB), RFC 768 UDP checksum doğrulaması, `payload.bin` bit-düzeyi eşleştirmesi ve `results/udp/` CSV + `qdisc` çapraz kontrolü.
- **Deney uygulamaları ve ağ emülasyonu:** Proje C11 UDP uygulamaları (`src/udp/sender.c`, `src/udp/receiver.c`, `src/udp/common.h`) ve Linux `tc/netem`.
- **Yapay zeka desteği:** PCAPNG/CSV çapraz doğrulama betiği, rapor yapısının düzenlenmesi ve Wireshark filtre/çekim adımlarının hazırlanmasında Google Antigravity (AI kodlama asistanı) desteğinden yararlanılmış; rapordaki tüm sayısal bulgular, paket numaraları ve hex değerleri gerçek PCAPNG ve CSV dosyalarıyla birebir doğrulanmıştır.

### Kaynaklar
- RFC 768 — *User Datagram Protocol (UDP)*: https://www.rfc-editor.org/rfc/rfc768
- RFC 791 — *Internet Protocol (IPv4)*: https://www.rfc-editor.org/rfc/rfc791
- Wireshark User's Guide & Display Filter Reference: https://www.wireshark.org/docs/
- Proje dokümantasyonu: [README.md](../README.md), [udp_implementation.md](udp_implementation.md), [network_setup.md](network_setup.md), [test_methodology.md](test_methodology.md)
