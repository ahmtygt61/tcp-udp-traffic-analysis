# Deney Bulguları ve Karşılaştırmalı Analiz (Findings)

Bu doküman, TCP ve UDP uygulamalarıyla gerçekleştirilen 42 gerçek ağ deneyinin (7 deney koşulu × 3 tekrar × 2 protokol) ölçüm sonuçlarını birleştirir, karşılaştırma tablolarını ve grafikleri sunar ve elde edilen bulguları protokollerin çalışma mantığı bağlamında yorumlar.

Tüm ham tekrar ölçümleri ve koşul bazlı aritmetik ortalamalar [summary.csv](../results/comparison/summary.csv) dosyasında birleştirilmiştir. Deney ortamı, uygulama komutları ve ölçüm prosedürü için bkz. [test_methodology.md](test_methodology.md) ve [network_setup.md](network_setup.md).

---

## 1. Deney Özeti ve Ölçüm Kapsamı

- **Test ortamı:** Windows 11 üzerinde Hyper-V ile çalışan iki Ubuntu Server 24.04 sanal makinesi (`eth1` özel sanal anahtar, Sender: `192.168.56.10`, Receiver: `192.168.56.11`, TCP port `5000`, UDP port `5001`).
- **Ortak test verisi:** `test_data/payload.bin` — tam `10.000.000` bayt (`10,00 MB`, 10.000 adet 1000 baytlık faydalı veri parçası), SHA-256: `55720ea9a5fdd469cedbe29f0ccd66a585a20a9c3baa2d3133157d0c9e423876`.
- **Yapay paket kaybı:** Yalnızca Sender VM'in `eth1` arayüzünden çıkan trafiğe (`egress`) `tc/netem` ile uygulanmıştır (`%1`, `%5`, `%10`).
- **Faydalı veri (Goodput) tanımı:** Her iki protokolde de ortak karşılaştırma yalnızca alıcıya ulaşan **faydalı uygulama verisi** üzerinden yapılmıştır. Protokol başlıkları (Ethernet, IP, TCP/UDP) ve UDP'nin uygulama seviyesindeki 4 baytlık Sequence Number alanı goodput hesabına dahil edilmemiştir:
  - $\text{Goodput (Mbps)} = \frac{\text{Alınan faydalı veri (bayt)} \times 8}{\text{Alıcı aktarım süresi (s)} \times 10^6}$
- **Süre ölçümü:** `CLOCK_MONOTONIC` ile ilk faydalı veriden son faydalı veriye kadar ölçülmüştür; TCP bağlantı kurulum süresi ve UDP alıcı timeout bekleme süresi aktarım süresine dahil değildir.
- **Önemli metodolojik ayrım:** TCP'de paket kayıpları taşıma katmanında yeniden gönderim (**retransmission**) ile telafi edilir; UDP'de ise kaybolan datagramlar doğrudan **uygulama verisi kaybına** dönüşür. Dolayısıyla TCP retransmission oranı ile UDP uygulama verisi kayıp oranı aynı fiziksel/mantıksal ölçüm olarak değerlendirilmemelidir.

---

## 2. Birleştirilmiş Deney Sonuçları

### 2.1 Koşul Bazlı Ortalama Karşılaştırma Tablosu (n = 3 Tekrar)

Aşağıdaki tablo, her koşul için 3 tekrarın aritmetik ortalamasını göstermektedir. Tüm tekil tekrar değerleri ve standart sapma/dağılım bilgileri alt bölümlerde ve [summary.csv](../results/comparison/summary.csv) içinde yer almaktadır.

| Test ID | Senaryo | Yapay Kayıp | Hedef Hız (Mbps) | TCP Gönderim Süresi (s) | TCP Alıcı Süresi (s) | TCP Gönderim Hızı (Mbps) | TCP Alınan Veri (bayt) | TCP Goodput (Mbps) | UDP Gönderim Süresi (s) | UDP Alıcı Süresi (s) | UDP Gönderim Hızı (Mbps) | UDP Alınan Veri (bayt) | UDP Goodput (Mbps) | UDP Kayıp Paket (Ort. / 10000) | UDP Kayıp Oranı (%) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | Normal | %0 | 5 | 15.9986 | 15.9970 | 5.0004 | 10,000,000 | 5.0009 | 15.9986 | 16.0000 | 5.0004 | 10,000,000 | 5.0000 | 0.00 | %0.000 |
| **T02** | Yapay kayıp | %1 | 5 | 15.9985 | 15.9986 | 5.0005 | 10,000,000 | 5.0004 | 15.9985 | 15.9986 | 5.0005 | 9,901,333 | 4.9511 | 98.67 | %0.987 |
| **T03** | Yapay kayıp | %5 | 5 | 15.9985 | 16.0048 | 5.0005 | 10,000,000 | 4.9985 | 15.9985 | 15.9982 | 5.0005 | 9,515,667 | 4.7584 | 484.33 | %4.843 |
| **T04** | Yapay kayıp | %10 | 5 | 17.1588 | 17.3659 | 4.6975 | 10,000,000 | 4.6548 | 15.9985 | 15.9971 | 5.0005 | 9,012,667 | 4.5071 | 987.33 | %9.873 |
| **T05** | Artan hız | %0 | 1 | 79.9922 | 79.9910 | 1.0001 | 10,000,000 | 1.0001 | 79.9924 | 79.9925 | 1.0001 | 10,000,000 | 1.0001 | 0.00 | %0.000 |
| **T06** | Artan hız | %0 | 10 | 7.9993 | 7.9990 | 10.0009 | 10,000,000 | 10.0013 | 7.9993 | 7.9990 | 10.0008 | 10,000,000 | 10.0012 | 0.00 | %0.000 |
| **T07** | Artan hız | %0 | 50 | 1.5999 | 1.5997 | 50.0023 | 10,000,000 | 50.0102 | 1.5999 | 1.5997 | 50.0021 | 10,000,000 | 50.0099 | 0.00 | %0.000 |

> **Doğrulama notu:** Tüm 21 UDP koşusunda Sender CSV dosyasında `sent_packets = 10000` doğrulanmış, alıcı CSV dosyalarındaki `lost_packets` değerlerinin `sent_packets - received_packets` formülüyle birebir örtüştüğü teyit edilmiştir.

### 2.2 Tekrarlar Arası Dağılım (Min–Max ve Standart Sapma)

| Test ID | Koşul | TCP Alıcı Süresi Min–Max (s) | TCP Goodput Ort. ± SD (Mbps) | UDP Alıcı Süresi Min–Max (s) | UDP Goodput Ort. ± SD (Mbps) | UDP Kayıp Min–Max (%) |
|---|---|---:|---:|---:|---:|---:|
| **T01** | %0, 5 Mbps | 15.9937 – 15.9994 | 5.0009 ± 0.0009 | 15.9978 – 16.0023 | 5.0000 ± 0.0007 | %0.00 – %0.00 |
| **T02** | %1, 5 Mbps | 15.9984 – 15.9987 | 5.0004 ± 0.0001 | 15.9985 – 15.9987 | 4.9511 ± 0.0015 | %0.96 – %1.02 |
| **T03** | %5, 5 Mbps | 15.9975 – 16.0188 | 4.9985 ± 0.0038 | 15.9974 – 15.9987 | 4.7584 ± 0.0102 | %4.61 – %5.00 |
| **T04** | %10, 5 Mbps | 16.0372 – 19.9523 | 4.6548 ± 0.5589 | 15.9962 – 15.9982 | 4.5071 ± 0.0167 | %9.59 – %10.24 |
| **T05** | %0, 1 Mbps | 79.9865 – 79.9945 | 1.0001 ± 0.0001 | 79.9859 – 80.0017 | 1.0001 ± 0.0001 | %0.00 – %0.00 |
| **T06** | %0, 10 Mbps | 7.9988 – 7.9992 | 10.0013 ± 0.0003 | 7.9989 – 7.9991 | 10.0012 ± 0.0001 | %0.00 – %0.00 |
| **T07** | %0, 50 Mbps | 1.5996 – 1.5998 | 50.0102 ± 0.0033 | 1.5996 – 1.5998 | 50.0099 ± 0.0032 | %0.00 – %0.00 |

### 2.3 Eksik, Başarısız veya Dikkat Çeken Deneylerin Değerlendirilmesi

42 deney koşusunun hiçbirinde uygulama çökmesi, bağlantı kopması, sıfır süreli ölçüm veya geçersiz CSV kaydı oluşmamıştır. Ancak protokol davranışları nedeniyle iki önemli durum ayrıca raporlanmaktadır:

1. **Eksik (Incomplete) UDP Aktarımları — 9 Koşu (`T02`, `T03`, `T04` × 3 tekrar):**
   - Yapay paket kaybı altındaki 9 UDP koşusunun tamamında Sender tarafı `10.000` datagramı yerel ağ yığınına teslim edip `status = complete` raporlarken, Receiver tarafı kaybolan datagramlar nedeniyle `10.000` benzersiz pakete ulaşamadığı için idle timeout sonunda transferi `status = incomplete` olarak sonlandırmıştır.
   - Bu durum bir ölçüm hatası değil, UDP'de ACK ve otomatik retransmission bulunmamasının beklenen sonucudur. Kaybedilen paketler alıcı dosyasında kalıcı eksikliğe yol açmıştır (`T02`: 96–102, `T03`: 461–500, `T04`: 959–1024 kayıp datagram).
2. **`T04` 3. TCP Tekrarında Süre Uzaması (`T04_run3_tcp`):**
   - `%10` yapay kayıp altında ilk iki TCP tekrarı `16.108 s` (`4.966 Mbps`) ve `16.037 s` (`4.988 Mbps`) sürerken, 3. tekrarda gönderim süresi `19.322 s` (`4.140 Mbps`), alıcı süresi ise `19.952 s` (`4.010 Mbps`) olarak ölçülmüştür.
   - Aktarım `10.000.000` baytın tamamını eksiksiz teslim ederek `status = OK` ile bitmiştir; ancak yüksek kayıp oranında TCP tıkanıklık penceresinin (`cwnd`) daralması ve Retransmission Timeout (RTO) tetiklenmeleri nedeniyle `send()` çağrılarında geri basınç (backpressure) oluştuğu ve transfer süresinin ciddi biçimde dalgalandığı (SD = `2.240 s`) görülmektedir.

---

## 3. Senaryo Bazlı Karşılaştırma ve Grafikler

### 3.1 Normal Ağ Koşulları (`T01` — %0 Kayıp, 5 Mbps)

Yapay kayıp uygulanmayan temel senaryoda (`T01`) iki protokol de `10.000.000` baytlık faydalı veriyi eksiksiz teslim etmiştir:

- **TCP:** Ortalama alıcı süresi `15.9970 s`, gerçekleşen gönderim hızı `5.0004 Mbps`, alıcı goodput `5.0009 Mbps`.
- **UDP:** Ortalama alıcı süresi `16.0000 s`, gerçekleşen gönderim hızı `5.0004 Mbps`, alıcı goodput `5.0000 Mbps`, paket kaybı `%0.000` (`0 / 10000`).

İki protokol arasında süre farkı yalnızca `~3 ms` (`%0.02`), goodput farkı ise `0.0009 Mbps` düzeyindedir. Test ağı kapasitesi (ön doğrulamada `~20.2 Gbit/s`) hedef hızın çok üzerinde olduğundan, kayıpsız ortamda performansı belirleyen temel etken taşıma protokolü değil, uygulamalardaki 5 Mbps hız sınırlaması (pacing) olmuştur.

### 3.2 Yapay Paket Kaybının Etkisi (`T01`–`T04` — %0, %1, %5, %10 Kayıp, 5 Mbps)

#### Transfer Süresi Karşılaştırması

![TCP ve UDP Transfer Süresi Karşılaştırması](../graphs/transfer_duration_comparison.png)

- **Sol panel (`T01`–`T04`):** `%0`, `%1` ve `%5` yapay kayıpta hem TCP hem UDP yaklaşık `16.00 s` süresini korumuştur (`T03` TCP ortalaması `16.005 s`, yalnızca 3. tekrarda `16.019 s`'ye küçük bir uzama görülmüştür).
- `%10` kayıpta (`T04`) UDP alıcı süresi yine `15.997 s` (SD = `0.001 s`) ile sabit kalırken, TCP ortalama süresi `17.366 s`'ye yükselmiş ve tekrarlar arası yayılım `16.04 – 19.95 s` aralığına açılmıştır.
- UDP'nin süresinin sabit kalması **daha hızlı tamamlama** olarak yorumlanmamalıdır; çünkü UDP bu sürede verinin yaklaşık `%9.87`'sini teslim edemeden aktarım penceresini kapatmıştır.

#### Alıcıya Ulaşan Faydalı Veri Miktarı

![Yapay Paket Kaybı ve Alıcıya Ulaşan Faydalı Veri Miktarı](../graphs/loss_vs_received_data.png)

- **TCP:** Tüm kayıp oranlarında (`%0`, `%1`, `%5`, `%10`) kaybolan segmentleri yeniden göndererek her tekrarda tam `10.000.000` bayt (`%100.0`) faydalı veriyi eksiksiz ulaştırmıştır.
- **UDP:** Yapay paket kaybı arttıkça alıcıya ulaşan faydalı veri neredeyse birebir doğrusal şekilde azalmıştır:
  - `T01` (%0): `10,000,000` bayt (`%100.0`)
  - `T02` (%1): ortalama `9,901,333` bayt (`%99.01`, gerçekleşen kayıp `%0.987`)
  - `T03` (%5): ortalama `9,515,667` bayt (`%95.16`, gerçekleşen kayıp `%4.843`)
  - `T04` (%10): ortalama `9,012,667` bayt (`%90.13`, gerçekleşen kayıp `%9.873`)
- Gerçekleşen UDP kayıp yüzdelerinin yapılandırılan `tc/netem` oranlarına çok yakın çıkması, rastgele düşürme modelinin beklenen istatistiksel dağılımıyla uyumludur ve UDP'nin kaybolan veriyi kendi başına kurtarmadığını sayısal olarak kanıtlar.

#### Paket Kaybı ve Goodput Karşılaştırması

![Yapay Paket Kaybı ve Goodput Karşılaştırması](../graphs/loss_vs_goodput.png)

Bu deney serisinin en dikkat çekici bulgularından biri, **bu düşük gecikmeli sanal ağ ortamında %1 ve %5 kayıpta TCP goodput'unun UDP'den daha yüksek kalmasıdır**:

- **`T02` (%1 kayıp):** TCP `5.000 Mbps` vs. UDP `4.951 Mbps` (TCP `%1.0` daha yüksek).
- **`T03` (%5 kayıp):** TCP `4.998 Mbps` vs. UDP `4.758 Mbps` (TCP `%5.0` daha yüksek).
- **`T04` (%10 kayıp):** TCP ortalama `4.655 Mbps` vs. UDP ortalama `4.507 Mbps`. Ancak tekrar bazında bakıldığında TCP `run1` (`4.966 Mbps`) ve `run2` (`4.988 Mbps`) yüksek goodput sağlarken, `run3` (`4.010 Mbps`) UDP ortalamasının altına düşmüştür.

**Protokol mantığıyla açıklama:** Hyper-V sanal ağında gidiş-dönüş süresi (RTT) alt-milisaniye düzeyinde ve hat kapasitesi 5 Mbps hedef hızının birkaç kat üzerindedir. Bu koşulda `%1` ve `%5` kayıpta TCP'nin Hızlı Yeniden Gönderim (Fast Retransmit / SACK) mekanizması kayıp segmentleri çok kısa sürede telafi edebildiği için uygulama pacing hızı (`5 Mbps`) kesintiye uğramamıştır. Buna karşın UDP, paket kaybettiğinde yeniden gönderim yapmadığından aynı `~16 s` içinde alıcıya daha az faydalı bayt teslim etmiş ve goodput'u doğrudan `(1 - p) × 5 Mbps` eğrisi boyunca düşmüştür. `%10` kayıpta ise ardışık kayıplar TCP'de tıkanıklık penceresini küçülterek ve zaman zaman RTO tetikleyerek gecikme varyansını belirgin biçimde artırmıştır.

### 3.3 Artan Gönderim Hızlarının Etkisi (`T05`, `T01`, `T06`, `T07` — %0 Kayıp)

![Hedef Gönderim Hızı ve Gerçekleşen Goodput Karşılaştırması](../graphs/target_rate_vs_goodput.png)

| Test ID | Hedef Hız (Mbps) | TCP Gönderim Hızı (Mbps) | TCP Goodput (Mbps) | TCP Alıcı Süresi (s) | UDP Gönderim Hızı (Mbps) | UDP Goodput (Mbps) | UDP Alıcı Süresi (s) | UDP Kayıp (%) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **T05** | 1 | 1.0001 | 1.0001 | 79.9910 | 1.0001 | 1.0001 | 79.9925 | %0.000 |
| **T01** | 5 | 5.0004 | 5.0009 | 15.9970 | 5.0004 | 5.0000 | 16.0000 | %0.000 |
| **T06** | 10 | 10.0009 | 10.0013 | 7.9990 | 10.0008 | 10.0012 | 7.9990 | %0.000 |
| **T07** | 50 | 50.0023 | 50.0102 | 1.5997 | 50.0021 | 50.0099 | 1.5997 | %0.000 |

- Hedef gönderim hızı `1 Mbps`'den `50 Mbps`'e çıkarıldıkça transfer süresi beklenen ters orantılı ilişkiye ($t \approx \frac{80\text{ Mbit}}{R}$) uyarak `79.99 s`'den `1.60 s`'ye inmiştir (bkz. `transfer_duration_comparison.png`, Panel B).
- Tüm hız basamaklarında gerçekleşen gönderim hızı ve alıcı goodput değeri hedef hızın `+%0.00` ile `+%0.02` aralığında seyretmiştir; bu küçük pozitif fark, ilk paketin $t=0$ anında gönderilip son 10.000'inci paketten sonra yapay bekleme eklenmemesinden (`9999` aralık / `10000` paket ≈ `1/10000` = `+%0.01` teorik fark) kaynaklanmaktadır.
- `50 Mbps` hızında dahi UDP'de tampon taşması veya paket kaybı yaşanmamıştır (`%0.000` kayıp). Bu sonuç, sanal test ağının ve Linux soket tamponlarının `50 Mbps` hızını ek yük oluşturmadan kaldırabildiğini; dolayısıyla bu hız aralığında sistemin **ağ sınırlı (network-limited)** değil **uygulama sınırlı (application-limited)** çalıştığını göstermektedir.

### 3.4 Protokol Ek Yükü (Protocol Overhead) Karşılaştırması

Protokol ek yükü karşılaştırması, Issue `#5` kapsamında 42 adet Receiver PCAPNG kaydından çıkarılan [overhead.csv](../results/comparison/overhead.csv) ve [overhead_analysis.md](overhead_analysis.md) verileri esas alınarak hazırlanmıştır. Karşılaştırmada yalnızca **Receiver tarafındaki gerçek yakalama ölçümlerini** yansıtan iki temel metrik kullanılmıştır:

- **`l4_l7_overhead_pct_rx`:** Transport başlığı (TCP başlığı + seçenekler veya 8 bayt UDP başlığı) ile UDP'deki 4 bayt uygulama seviyesi Sequence Number alanının, alıcıya ulaşan faydalı uygulama verisine oranı (%).
- **`total_wire_overhead_pct_rx`:** IPv4 (20 bayt) ve Ethernet II (14 bayt) başlıkları dahil toplam yakalanan hat (wire) ek yükünün alıcıya ulaşan faydalı uygulama verisine oranı (%).

![TCP ve UDP Protokol Ek Yükü Karşılaştırması](../graphs/protocol_overhead_comparison.png)

#### Receiver Gerçek Ölçümlerine Göre Protokol Ek Yükü Tablosu (n = 3 Tekrar Ortalaması)

| Test ID | Koşul | TCP Yakalanan Çerçeve | TCP L4+L7 Ek Yük (bayt) | TCP `l4_l7_overhead_pct_rx` | TCP Wire Ek Yük (bayt) | TCP `total_wire_overhead_pct_rx` | UDP Yakalanan Çerçeve | UDP L4+L7 Ek Yük (bayt) | UDP `l4_l7_overhead_pct_rx` | UDP Wire Ek Yük (bayt) | UDP `total_wire_overhead_pct_rx` |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **T01** | %0, 5 Mbps | 19,394.0 | 620,624 | **%6.21** | 1,280,020 | **%12.80** | 10,000.0 | 120,000 | **%1.20** | 460,000 | **%4.60** |
| **T02** | %1, 5 Mbps | 17,565.7 | 563,607 | **%5.64** | 1,160,839 | **%11.61** | 9,901.3 | 118,816 | **%1.20** | 455,461 | **%4.60** |
| **T03** | %5, 5 Mbps | 14,455.7 | 469,233 | **%4.69** | 960,726 | **%9.61** | 9,515.7 | 114,188 | **%1.20** | 437,721 | **%4.60** |
| **T04** | %10, 5 Mbps | 7,958.7 | 264,635 | **%2.65** | 535,229 | **%5.35** | 9,012.7 | 108,152 | **%1.20** | 414,583 | **%4.60** |
| **T05** | %0, 1 Mbps | 20,006.0 | 640,208 | **%6.40** | 1,320,412 | **%13.20** | 10,000.0 | 120,000 | **%1.20** | 460,000 | **%4.60** |
| **T06** | %0, 10 Mbps | 18,024.0 | 576,784 | **%5.77** | 1,189,600 | **%11.90** | 10,000.0 | 120,000 | **%1.20** | 460,000 | **%4.60** |
| **T07** | %0, 50 Mbps | 15,573.0 | 498,352 | **%4.98** | 1,027,834 | **%10.28** | 10,000.0 | 120,000 | **%1.20** | 460,000 | **%4.60** |

> **Ölçüm kapsamı notu:** Yukarıdaki tablo ve grafik yalnızca **Receiver arayüzünde doğrudan yakalanan gerçek ölçümleri** sunar; tahmini değerler (GRO-düzeltmeli veya gönderici-tarafı düşen paket dahil efektif maliyet tahminleri) gerçek ölçümlerle karıştırılmamıştır.

- **Kayıpsız koşullarda TCP ve UDP farkı (`T01`, `T05`–`T07`):** UDP her tam datagramda sabit `8` bayt transport başlığı (`%0.80`) + `4` bayt uygulama Sequence Number (`%0.40`) olmak üzere **`%1.20` L4+L7** ve IPv4/Ethernet dahil **`%4.60` wire** ek yükü üretir; bu oran gönderim hızından bağımsız olarak tüm koşullarda sabittir. TCP ise `32` baytlık başlıkları (20 bayt temel + 12 bayt Timestamps seçeneği) ve alıcıdan dönen saf ACK çerçeveleri nedeniyle kayıpsız koşullarda **`%4.98`–`%6.40` L4+L7** ve **`%10.28`–`%13.20` wire** ek yükü oluşturmuştur (L4+L7 düzeyinde UDP'nin yaklaşık `4.2×`–`5.3×` katı).
- **Artan hızın TCP ek yüküne etkisi (`T05` → `T07`):** Hedef hız `1 Mbps`'den `50 Mbps`'e çıktıkça TCP'de segment birleştirme ve kümülatif ACK davranışı yakalanan çerçeve sayısını `20,006`'dan `15,573`'e indirmiş; buna bağlı olarak TCP'nin gerçek Receiver L4+L7 ek yükü `%6.40`'tan `%4.98`'e, wire ek yükü ise `%13.20`'den `%10.28`'e gerilemiştir.
- **Kayıplı koşullarda Receiver ölçümünün yorumlanması (`T02`–`T04`):** Kayıp oranı `%0`'dan `%10`'a çıktıkça TCP'de Receiver PCAPNG üzerinden ölçülen `l4_l7_overhead_pct_rx` değerinin `%6.21`'den `%2.65`'e, `total_wire_overhead_pct_rx` değerinin ise `%12.80`'den `%5.35`'e düşmesi, TCP'nin kayıpta daha az yük ürettiği anlamına gelmez. [overhead_analysis.md](overhead_analysis.md) analizinde gösterildiği üzere bu düşüş iki yakalama-tarafı etkiden kaynaklanır: (1) Sender çıkışında `tc/netem` ile düşürülen paketler Receiver yakalamasına ulaşmaz, (2) kayıp sonrası ardışık gelen TCP segmentleri Receiver sanal ağ kartında Generic Receive Offload (GRO) ile daha az sayıda büyük çerçevede birleştirilir. Benzer şekilde UDP'de de alıcıya ulaşan datagram başına ek yük `%1.20` / `%4.60` sabit kalmakla birlikte yolda düşen datagramlar alıcı yakalamasında yer almaz. Bu nedenle gönderici-tarafı toplam hat maliyeti değerlendirmeleri için [overhead_analysis.md](overhead_analysis.md) Bölüm 6'daki ayrı analize başvurulmalıdır.

---

## 4. Genel Değerlendirme ve Sınırlamalar

### 4.1 Deney Koşullarına Dayalı Protokol Yorumu

Elde edilen veriler, *"UDP her zaman daha hızlıdır"* veya *"TCP her koşulda daha iyidir"* gibi genellemelerin geçersiz olduğunu açıkça göstermektedir:

- **Kayıpsız ve kapasitenin yeterli olduğu koşullarda (`T01`, `T05`–`T07`):** Uygulama hız sınırlaması altında TCP ve UDP neredeyse özdeş transfer süresi ve goodput üretmiştir. Bu senaryoda UDP'nin belirgin bir hız üstünlüğü gözlemlenmemiştir.
- **Düşük-orta yapay kayıpta (`T02` %1, `T03` %5) ve çok düşük RTT ortamında:** TCP, hızlı yeniden gönderim mekanizmasıyla `%100` veri bütünlüğünü korurken UDP'den daha yüksek efektif faydalı veri hızı (goodput) elde etmiştir.
- **Yüksek yapay kayıpta (`T04` %10):** TCP hâlâ tam veri bütünlüğü ve ortalamada biraz daha yüksek goodput (`4.655` vs. `4.507 Mbps`) sağlamış; buna karşılık tekrarlar arası süre belirsizliği ciddi biçimde artmıştır (`16.04 – 19.95 s`). UDP ise süreyi sabit tutmuş (`16.00 s`), ancak verinin `%9.87`'sini kalıcı olarak kaybetmiştir.
- **Özet ödünleşim (trade-off):** Veri bütünlüğünün zorunlu olduğu aktarımlarda (dosya aktarımı vb.) TCP'nin güvenilirlik mekanizması vazgeçilmezdir; ancak yüksek kayıp veya yüksek gecikmeli hatlarda yeniden gönderim ve tıkanıklık kontrolü gecikme kararlılığını bozar. Sabit zamanlama gereksinimi olup kısmi kayba toleranslı gerçek zamanlı akışlarda ise UDP öngörülebilir gönderim temposu sunar, fakat veri kaybı uygulama katmanında göze alınmalıdır.

### 4.2 Deney Ortamı ve Ölçüm Sınırlamaları

- **Düşük gecikmeli sanal ağ:** İki VM aynı fiziksel makine üzerinde Hyper-V Private Switch ile haberleştiğinden yayılım gecikmesi (RTT) gerçek geniş alan ağlarına (WAN) kıyasla çok düşüktür. Yüksek RTT'li (ör. 50–100 ms) bir bağlantıda `%1`–`%5` kayıpta TCP'nin goodput düşüşü bu deneydekinden çok daha belirgin olacaktır.
- **Tek yönlü yapay kayıp:** `tc/netem` yalnızca Sender çıkış yönüne uygulanmıştır; Receiver'dan Sender'a dönen TCP ACK paketleri yapay kayba maruz bırakılmamıştır.
- **Uygulama pacing sınırı:** Deneylerde maksimum hedef hız `50 Mbps` olup sanal ağın `~20 Gbps` kapasitesinin çok altındadır. Ağ doygunluğuna (congestion) ulaşılan daha yüksek hızlarda UDP'de kuyruk taşması kaynaklı paket kayıpları gözlemlenebilir.
- **Tekrar sayısı:** Her koşul 3 kez tekrarlanmıştır. `T04` TCP örneğindeki yüksek varyans, yüksek kayıplı stokastik koşullarda daha fazla tekrar sayısının güven aralığını daraltacağını göstermektedir.

---

## 5. Kullanılan Araçlar ve Kaynaklar

### Kullanılan Araçlar
- **Veri birleştirme ve doğrulama:** Python 3.14 standart kütüphanesi (`csv`, `json`, `statistics`) — 84 ham CSV dosyasının birleştirilmesi, goodput/kayıp formüllerinin çapraz doğrulanması ve `results/comparison/summary.csv` üretimi.
- **Grafik üretimi:** PowerShell ve `.NET System.Drawing` GDI+ API — `graphs/` altındaki 5 adet 300 DPI PNG grafiğin (`transfer_duration_comparison.png`, `loss_vs_received_data.png`, `loss_vs_goodput.png`, `target_rate_vs_goodput.png`, `protocol_overhead_comparison.png`) üretimi.
- **Deney verileri ve yakalama araçları:** Proje C11 TCP/UDP uygulamaları (`src/tcp/`, `src/udp/`), Linux `tc/netem`, `dumpcap` (bkz. [test_methodology.md](test_methodology.md)).
- **Yapay zeka desteği:** Veri doğrulama scripti, grafik tasarım kodları ve bulgular dokümantasyonunun yapılandırılmasında Google Antigravity (AI kodlama asistanı) desteğinden yararlanılmış; tüm sayısal değerler, tablolar ve grafikler gerçek deney CSV kayıtlarıyla birebir doğrulanmıştır.

### Kaynaklar
- RFC 9293 — *Transmission Control Protocol (TCP)*, https://www.rfc-editor.org/rfc/rfc9293
- RFC 768 — *User Datagram Protocol (UDP)*, https://www.rfc-editor.org/rfc/rfc768
- Proje dokümantasyonu: [README.md](../README.md), [docs/test_methodology.md](test_methodology.md), [docs/network_setup.md](network_setup.md), [docs/tcp_implementation.md](tcp_implementation.md), [docs/udp_implementation.md](udp_implementation.md), [docs/overhead_analysis.md](overhead_analysis.md), [results/comparison/overhead.csv](../results/comparison/overhead.csv)
