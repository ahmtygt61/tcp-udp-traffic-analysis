# Ağ Test Ortamı

## Topoloji

| Rol | Ortam | IP adresi | Test arayüzü |
|---|---|---|---|
| Sender | Hyper-V üzerinde Ubuntu VM | `192.168.56.10` | `eth1` |
| Receiver | Hyper-V üzerinde Ubuntu VM | `192.168.56.11` | `ip -br addr` ile belirlenir |

Hyper-V üzerinde iki Ubuntu VM oluşturulur ve her ikisi aynı test
ağına bağlanır. Test arayüzleri `ip -br addr` ile belirlenir. Sender'a
`192.168.56.10`, Receiver'a `192.168.56.11` atanır. İki adres aynı
IPv4 alt ağında olmalıdır.

Kullanılan araçlar Bash, iproute2 (`ip` ve `tc`), ping, iperf3 ve
tcpdump'tır. `tc netem`, yapay paket kaybını yalnızca Sender'ın
`eth1` arayüzünden çıkan trafiğe (egress) uygular. Receiver'dan
Sender'a gelen trafik bu kurala tabi değildir.

## Scriptlerin kullanımı

Aşağıdaki komutlar Sender VM'de, repo kök dizininden çalıştırılır.
Kayıp ayarını uygulamak veya kaldırmak için `sudo` yetkisi gerekir.

| Komut | İşlev |
|---|---|
| `./scripts/setup_network.sh` | Sender IP adresini kontrol eder, Receiver'a ping atar ve mevcut `qdisc` ayarını gösterir. |
| `./scripts/configure_loss.sh 1` | Sender çıkışına %1 yapay kayıp uygular. |
| `./scripts/configure_loss.sh 5` | Sender çıkışına %5 yapay kayıp uygular. |
| `./scripts/configure_loss.sh 10` | Sender çıkışına %10 yapay kayıp uygular. |
| `./scripts/configure_loss.sh 0` | Scriptin oluşturduğu `netem` kuralını kaldırır. |
| `./scripts/reset_network.sh` | `configure_loss.sh 0` çağırarak kayıp kuralını kaldırır. |
| `tc qdisc show dev eth1` | Aktif ağ kuyruk ayarını gösterir. |

Kayıp açıkken `tc` çıktısında `qdisc netem 10: root` ve seçilen
`loss` değeri görülür. Sıfırlamadan sonra `netem` satırı kaybolur.
Bu ortamda varsayılan kuyruklar `mq` ve `fq_codel` olarak görüldü.

## Ön doğrulama

Receiver'da `iperf3 -s` çalıştırıldı. Sender'da TCP için
`iperf3 -c 192.168.56.11 -t 20`, UDP için
`iperf3 -c 192.168.56.11 -u -b 1M -t 10` kullanıldı.

| Protokol | Yapay kayıp ayarı | Süre | Gözlem |
|---|---:|---:|---|
| TCP | %0 | 20 sn | Gönderici hızı 27,0 Gbit/s, `Retr = 0` |
| TCP | %10 | 20 sn | Gönderici 10,5 Mbit/s, alıcı 10,4 Mbit/s, `Retr = 1896` |
| UDP | %0 | 10 sn | 1 Mbit/s hedef hız, alıcıda 0/864 kayıp ve 0,124 ms jitter |
| UDP | %10 | 10 sn | Alıcıda 912 kbit/s, 77/864 (%8,9) kayıp ve 0,063 ms jitter |

İlk trafik kayıtları `tcp-test.pcap` ve `udp-test.pcap` olarak
alındı ve tcpdump ile okunabildi. TCP kaydında SYN, SYN-ACK ve ACK
paketleri görüldü.

Bu ölçümler Hyper-V ortamının iperf3 ile ön doğrulamasına aittir.
Projenin karşılaştırmalı deneyleri geliştirilen C uygulamalarıyla
ayrıca yürütülür.

## Planlanan gönderim hızlarının ön doğrulaması

Yapay paket kaybı kapalıyken UDP 5001 üzerinden 1, 5, 10 ve 50 Mbit/s
hedefleri 10'ar saniye boyunca iperf3 ile test edildi. Alıcı dört hızda
da hedefe ulaştı ve %0 datagram kaybı raporladı. Bu ölçümlere göre dört
hedef hız da hazırlanan Hyper-V test ortamı için uygundur.

Ham çıktılar: [UDP hız testleri](../results/network_validation/udp_rate_checks.txt).
