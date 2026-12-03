# UDP Sender ve Receiver — Issue #3

## Amaç ve kapsam

C11 / POSIX UDP socket uygulamaları binary dosyayı IPv4 üzerinden taşır.
ACK, teslim onayı, otomatik retransmission veya TCP üzerinden yardımcı
aktarım yoktur. Sender'ın `complete` sonucu yalnızca verinin yerel işletim
sistemine başarıyla verildiğini gösterir; alıcıya teslim garantisi değildir.

## Derleme

Linux üzerinde GCC gerekir. Repo kökünde:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 src/udp/sender.c -o udp_sender
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -O2 src/udp/receiver.c -o udp_receiver
```

`common.h` sayısal parametre kontrolü, sabitler, monoton saat ve hız çıktısı
fonksiyonlarını paylaşır. Ek kütüphane veya ortak Makefile gerektirmez.

## Veri ve çalıştırma

```bash
mkdir -p test_data results/udp
dd if=/dev/urandom of=test_data/payload.bin bs=1000 count=10000
```

Nihai TCP/UDP karşılaştırmasında takım liderinin ortak dosyasını kullanın;
her deney için yeniden rastgele dosya üretmeyin. Kaynak dosyayı aktarım
sırasında değiştirmeyin.

Önce alıcı terminalinde:

```bash
./udp_receiver 5001 received_udp.bin 10000 > results/udp/receiver.csv 2> results/udp/receiver.log
```

Ardından başka terminalde, en geç 10 saniye içinde:

```bash
./udp_sender 127.0.0.1 5001 test_data/payload.bin 5 > results/udp/sender.csv 2> results/udp/sender.log
```

Kayıpsız aktarım sonrasında:

```bash
cmp test_data/payload.bin received_udp.bin
sha256sum test_data/payload.bin received_udp.bin
```

`cmp` çıktısız ve 0 çıkış koduyla biterse dosyalar aynıdır. Her yeni deneyde
**farklı çıktı dosyası adı** kullanın: Receiver mevcut dosyanın üzerine yazmaz.
CSV ve log yönlendirmeleri ise mevcut aynı adlı dosyaları değiştirir.

Sender parametreleri sırasıyla IPv4, port (1–65535), kaynak dosya ve faydalı
veri hedef hızı (Mbps) şeklindedir. Receiver parametreleri port, çıktı dosyası
ve beklenen datagram sayısıdır. Parametreler zorunludur; örnekler ortak
varsayılan deney değerlerini kullanır. Receiver tüm yerel IPv4 arayüzlerinde
dinler. İki makine için Sender'da `127.0.0.1` yerine alıcının test ağı IP'si
(örneğin `192.168.56.11`) kullanılır. Güvenlik duvarı UDP 5001'e izin vermelidir.

Farklı boyuttaki dosyalarda beklenen sayı `ceil(dosya_byte / 1000)` olur.
Boş dosya için 0 kullanılır; paket gönderilmez, alıcı boş dosya oluşturup çıkar.
Tamamı 0'dan başlayan 32-bit sıra numaralarıyla adreslenebilir en fazla
2^32 paket desteklenir. Alıcı takip bitmap'i paket başına bir bit ayırır;
çok büyük deneyler yeterli RAM ve disk alanı gerektirir.

## Paket biçimi ve algoritma

| Alan | Boyut | İşlem |
|---|---:|---|
| Sequence Number | 4 byte | `uint32_t`; gönderirken `htonl`, alırken `ntohl` |
| Faydalı veri | 1–1000 byte | Binary dosyadan değiştirilmeden alınır |

Tam UDP payload 1004 byte'tır. Son parça kısa ise yalnız mevcut veri
gönderilir; doldurma yapılmaz. Sıfır uzunlukta veri paketi veya bitiş paketi yoktur.

Sender dosyayı 1000 byte'lık parçalarla okur. İlk paket 0 numaralıdır.
Sonraki gönderimin hedef zamanı ilk gönderim zamanı + daha önce gönderilmiş
faydalı byte * 8 / hedef bit hızıdır. `CLOCK_MONOTONIC` ve mutlak
`clock_nanosleep` zamanları, ardışık göreli beklemelerin sapmasını önler.
İşletim sistemi zamanlaması nedeniyle hedef hız tam garanti edilmez; gecikme
sonrasında kısa aralıklı gönderimler olabilir. Başlıklar pacing hesabına girmez.
Son paket sonrasında yapay bekleme eklenmez.

Receiver:

1. Datagram uzunluğunu ve sıra numarasını doğrular. 5–1004 byte dışında
   datagramlar, beklenen aralığın dışındaki numaralar ve son paket dışındaki
   kısa parçalar reddedilir. Büyük datagramın kırpılmış hali geçerli sayılmaz.
2. İlk geçerli paketin kaynak IP/port çiftini transferin kaynağı olarak tutar;
   diğer kaynakları sayar ve yok sayar. Bu bir kimlik doğrulama mekanizması değildir.
3. Bitmap ile tekrarı tespit eder. Tekrarlar dosyayı değiştirmez, faydalı byte
   ve benzersiz paket sayacını artırmaz.
4. Daha önce görülen en yüksek numaradan küçük **yeni** numarayı sırasız sayar.
   Bir ileri sıçrama anında kesin kayıp sayılmaz; paket daha sonra gelebilir.
5. `pwrite` ile veriyi `sequence * 1000` dosya konumuna yazar.
6. Beklenen benzersiz paket sayısına ulaştığında hemen tamamlanır.

Tekrar, sırasız, geçersiz ve yabancı kaynak sayıları stderr loguna yazılır;
ortak CSV şeması değiştirilmez. Tamamlanma sonrasında gelen tekrarlar sayılmaz.

## Timeout ve bitiş koşulları

- İlk geçerli faydalı paket için varsayılan süre: **10 saniye**.
- Son yeni geçerli paketten sonra ilerleme olmadan bekleme: **3 saniye**.
- Tekrarlar, bozuk paketler ve yabancı kaynaklar süreyi uzatmaz.
- Beklenen paket sayısı tamamlanırsa `complete`, veri geldikten sonra timeout
  olursa `incomplete`, hiç geçerli veri gelmezse `no_data` üretilir.
- `UDP_FIRST_TIMEOUT_S` ve `UDP_IDLE_TIMEOUT_S` ortam değişkenleriyle pozitif,
  en fazla 86400 saniyelik süreler seçilebilir. Örneğin:

```bash
UDP_FIRST_TIMEOUT_S=60 UDP_IDLE_TIMEOUT_S=10 ./udp_receiver 5001 received_run2.bin 10000
```

Çok düşük gönderim hızında veya uzun ağ gecikmesinde idle süresi beklenen paket
aralığından büyük seçilmelidir. UDP'de bitiş mesajı olmadığı için sessizliğin
nedeni kesin bilinemez; timeout sonrası geç gelen paketler kayıp sayılabilir.
Çıkış kodları: 0 tamamlandı, 1 argüman/I/O/socket hatası, 2 eksik veya verisiz aktarım.
Hatalarda da CSV başlığı ve `error` satırı üretilir; hata açıklaması stderr'dedir.

## Ölçümler

Sender stdout şeması:

```csv
sent_bytes,duration_s,send_rate_mbps,sent_packets,status
```

Receiver stdout şeması:

```csv
received_bytes,duration_s,goodput_mbps,received_packets,lost_packets,packet_loss_pct,status
```

Tüm süreler `CLOCK_MONOTONIC` ile saniye cinsinden ölçülür. Sender süresi ilk
`sendto` işleminden hemen öncesinden son gönderme işleminin tamamlanmasına
kadardır. Receiver süresi ilk geçerli benzersiz faydalı paketin alınmasından
son benzersiz paketin alınmasına kadardır; timeout beklemesi dahil değildir.
Tek paket alımında süre 0'dır. Sıfır/geçersiz süre için hız hücresi boş bırakılır.

- Hız / goodput: `faydalı_byte * 8 / duration_s / 1000000`.
- `received_packets`: benzersiz, geçerli ve dosyaya yazılan datagramlar.
- `lost_packets`: `expected_packets - received_packets`.
- Kayıp yüzdesi: `lost_packets * 100 / expected_packets`; 0 beklenen pakette
  tanımsız olduğu için boş hücre.

4 byte sıra alanı, UDP/IP başlıkları, tekrarlar ve eksik parçaların dosyadaki
boşlukları faydalı veri sayılmaz. Alıcı kaybı **beklenen sayıya göre tahmindir**;
nihai analizde Sender'ın gerçek `sent_packets` değeriyle yeniden doğrulanmalıdır.
Yerel gönderim hatası yaşanan deneyler başarılı ağ ölçümü olarak sunulmamalıdır.
Kısa transferlerde ilk/son paket aralığı ve saat çözünürlüğü hızları etkiler.

## Eksik dosyalar ve sınırlar

Eksik orta parçaların yerlerinde dosya boşlukları oluşabilir; okumada sıfır
görünmesi alınmış veri olduğu anlamına gelmez. Son paket kaybolursa özgün dosya
boyutu bilinemez; dosya yalnız alınmış en yüksek konuma kadar uzanır. Eksik
aktarım dosyası korunur, CSV'de başarı olarak gösterilmez. `complete` paket
sayısını doğrular; içerik bütünlüğü ayrıca `cmp` veya SHA-256 ile kontrol edilir.

Protokolde transfer ID ve dosya boyutu yoktur. Her deney için alıcıyı yeniden
başlatın, doğru beklenen sayı verin ve tek Sender kullanın. Gecikmiş eski
paketler veya aynı kaynak IP/port'tan karışan aktarımlar ayırt edilemez.
Dosyalar belleğe bütünüyle yüklenmez. Socket, dosya ve bellek tahsis hataları
kontrol edilir; başarısız alımda kısmi çıktı kalabilir.

## Localhost doğrulama

Python 3 yalnız test otomasyonu için kullanılır; aktarımı C uygulamaları yapar:

```bash
python3 tests/test_udp.py > results/udp/localhost_tests.json
```

Testler geçici dizinde derleme/veri üretimi yapar, Receiver'ın hazır olmasını
bekler, uygulamaların çıkış kodlarını ve CSV alanlarını denetler. Kayıpsız
aktarımlarda dosyalar byte byte karşılaştırılır. Saklanan JSON, gerçekleşmiş
ölçümleri ve SHA-256 değerlerini içerir. Başarısız assertion test komutunu
başarısız bitirir.

Kapsam: 10.000.000 byte / 5 Mbps, 1 ve 10 Mbps, kısa son parça, tek paket,
boş dosya, eksik orta/son paket, tekrar, sıra değişimi, geçersiz sıra ve
uzunluk, yabancı kaynak, ilk paketin gelmemesi, sürekli geçersiz/tekrarlı trafik
altında timeout, hatalı argümanlar, eksik kaynak, mevcut çıktı ve dolu port.
Kontrollü paket enjeksiyonu kayıp hesabını test eder; netem ağı kurmaz.

Bu sonuçlar geliştirme ortamındaki **loopback testleridir**. İki fiziksel
bilgisayar/VM, Wireshark ve ortak netem deneylerinin yerine geçmez. Onlar takımın
entegrasyon/deney görevlerinde ayrıca yürütülmelidir.

## Kaynaklar ve araçlar

- Repository README ve GitHub issue #3'teki ortak teknik standartlar.
- GCC, Linux/POSIX socket API ve standart C kütüphanesi kullanıldı.
- Python 3 standart kütüphanesi: test süreçleri, kontrollü datagramlar, CSV,
  dosya karşılaştırması ve SHA-256.
- OpenAI ChatGPT/Codex: kod, test ve dokümantasyon hazırlama desteği.
  Teslim eden öğrenci kodu incelemeli ve işleyişini açıklayabilmelidir.
- API başvuru kılavuzları yerel Linux man sayfalarıdır: `socket(2)`, `bind(2)`,
  `sendto(2)`, `recvfrom(2)`, `poll(2)`, `pwrite(2)`, `byteorder(3)`,
  `clock_gettime(2)`, `clock_nanosleep(2)`.
