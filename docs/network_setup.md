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
| TCP | %0 | 20 sn | Gönderici ve alıcı hızı 20,2 Gbit/s, `Retr = 0` |
| TCP | %10 | 20 sn | Gönderici hızı 8,18 Mbit/s, alıcı hızı 7,29 Mbit/s, `Retr = 1403` |
| UDP | %0 | 10 sn | Alıcı hızı 1,00 Mbit/s, 0/864 (%0) kayıp ve 0,112 ms jitter |
| UDP | %10 | 10 sn | Alıcı hızı 905 kbit/s, 83/864 (%9,6) kayıp ve 0,198 ms jitter |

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

## Hyper-V ve Ubuntu kurulumu

1. Windows'ta Hyper-V'yi etkinleştirin. Hyper-V Yöneticisi'nde
   `TCP-UDP-Sender` ve `TCP-UDP-Receiver` adlı iki VM oluşturun.
   Ubuntu Server ISO'sunu seçin, iki VM'de de kurulumu tamamlayın.
2. Her VM'de bir ağ bağdaştırıcısını `Default Switch`e bağlayın.
   Bu bağlantıyı paket kurulumu için kullanın. Windows'tan SSH ile
   bağlanacaksanız Ubuntu Server kurulumu sırasında OpenSSH Server'ı seçin
   ve `ip -br -4 addr` ile Default Switch üzerinden alınan IP'yi bulun.
3. Hyper-V Sanal Anahtar Yöneticisi'nde VM'ler arası test için bir
   **Private** sanal anahtar oluşturabilirsiniz. Her iki VM'ye ikinci
   bir ağ bağdaştırıcısı ekleyin ve ikisini de aynı test anahtarına bağlayın.
4. `ip -br link` ve `ip -br -4 addr` ile test arayüzünü belirleyin.
   Gerekirse Hyper-V ayarlarındaki bağdaştırıcı MAC adresini
   `ip -br link` çıktısıyla eşleştirin.
5. Her VM'de `/etc/netplan/` altındaki yapılandırmaya test arayüzünü
   ekleyin. Mevcut Default Switch arayüzünün DHCP ayarını koruyun.
   Aşağıdaki örnek Sender içindir. Receiver'da arayüz adını kendi
   sisteminizdeki adla, adresi `192.168.56.11/24` ile değiştirin.

   ```yaml
   network:
     version: 2
     ethernets:
       eth1:
         dhcp4: false
         addresses:
           - 192.168.56.10/24
   ```

6. Hyper-V konsolunda `sudo netplan try` ile yapılandırmayı deneyin
   ve bağlantı çalışıyorsa onaylayın. Test arayüzüne varsayılan ağ geçidi
   eklemeyin. Sender'dan `ping -c 3 192.168.56.11` ile VM'ler arası
   bağlantıyı doğrulayın.
7. Her iki Ubuntu VM'de araçları kurun:

   ```bash
   sudo apt update
   sudo apt install git iproute2 iputils-ping iperf3 tcpdump
   ```

## IP ve arayüzleri başka ortama uyarlama

- Sender'ın test arayüzü `eth1` yerine başka bir adla görünüyorsa
  `scripts/setup_network.sh` ve `scripts/configure_loss.sh` içindeki
  `interface` değerini güncelleyin. `scripts/reset_network.sh`, kayıp
  ayarı scriptini çağırdığı için aynı arayüzü kullanır.
- Test IP'leri değişirse iki VM'ye aynı alt ağdan farklı adresler verin.
  `scripts/setup_network.sh` içindeki `sender_ip` ve `receiver_ip`
  değerlerini, ayrıca `ping` ve `iperf3` komutlarındaki hedef IP'yi güncelleyin.
- SSH için Default Switch IP'sini, trafik testleri için VM'ler arası
  test ağının IP'lerini kullanın.

## Doğrulama çıktıları

- [TCP 5000 ve UDP 5001 port testleri](../results/network_validation/port_checks.md)
- [%0, %1, %5, %10 kayıp ayarları ve sıfırlama](../results/network_validation/loss_settings.txt)

## Kaynaklar

- [Microsoft Learn — Hyper-V üzerinde sanal makine oluşturma](https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/get-started/create-a-virtual-machine-in-hyper-v)
- [Microsoft Learn — Hyper-V sanal anahtar yapılandırması](https://learn.microsoft.com/en-us/windows-server/virtualization/hyper-v/get-started/create-a-virtual-switch-for-hyper-v-virtual-machines)
- [Canonical — Ubuntu Server kurulumu](https://ubuntu.com/server/docs/installation/)
- [Canonical — Ubuntu Server ağ yapılandırması](https://ubuntu.com/server/docs/configuring-networks/)
- [ESnet — iperf3 kullanım kılavuzu](https://software.es.net/iperf/invoking.html)
- Ubuntu üzerinde yerel kılavuzlar `man tc-netem`, `man tcpdump` ve `man ping`.
