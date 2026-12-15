# Goodix GXFP5130 Linux Parmak İzi Sürücüsü

Huawei MateBook dizüstü bilgisayarlardaki **Goodix GXFP5130** parmak izi sensörü
için eksiksiz Linux desteği — çekirdek modülü, kullanıcı alanı araçları, libfprint
entegrasyonu ve PAM kurulumu bir arada.

**[English](README.md)** | Türkçe

> Huawei MateBook D16 2024 (MCLF-XX) üzerinde çalışıyor.
> Farklı bir modelde çalıştırdıysanız lütfen
> [uyumluluk raporu açın](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml).

## Desteklenen Donanım

| Dizüstü | ACPI ID | Donanım Yazılımı | Durum |
|---|---|---|---|
| Huawei MateBook D16 2024 (MCLF-XX / M1010) | `GXFP5130:00` | `GF_GCC_EC_20067` | ✅ Doğrulandı |
| Huawei MateBook MCLG-XX / M1010 | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Doğrulandı (topluluk raporu) |
| Huawei MateBook D (MDG-XX / M1010) | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Doğrulandı (topluluk raporu) |
| Huawei MateBook D14 (MDF-XX / M1010) | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Doğrulandı (topluluk raporu) |
| Huawei MateBook 13 2023 (KLVG-XX) | `GXFP5130:00` | `GF_GCC_EC_20067` | ✅ Doğrulandı (topluluk raporu) |
| Huawei MateBook 14 2022 (KLVF-XX / M1010) | `GXFP5130:00` | `GF_GCC_EC_20040` | ⚠️ Kısmi (topluluk raporu) — aşağıdaki nota bakın |
| GXFP5130:00 bulunan diğer MateBook modelleri | `GXFP5130:00` | bilinmiyor | ❓ Test edilmedi — lütfen bildirin |

MateBook 14 2022'de (FW `GF_GCC_EC_20040`) bir kullanıcı doğrulamanın konuma
duyarlı olduğunu bildirdi: tam-pad merkez basışlar eşleşiyor, ama kısmi
kenar/uç basışlar eşleşmiyor. Kayıt da normalden fazla pas gerektirdi
(~17). Sensörün küçük yakalama alanıyla ilişkili olabilir; bu durumu
görürseniz tam-pad merkez basışlarla yeniden kayıt yapın.

Sensörün mevcut olup olmadığını kontrol etmek için:

```sh
find /sys/bus/acpi/devices -name 'GXFP5130*'
```

**Çalıştığı raporlanan kurulumlar:** Arch Linux ve `7.2.9-arch1-1` ile
MateBook D16 2024, Arch Linux ve `7.2.3-arch1-3` ile MateBook MCLG-XX,
Omarchy ve `7.2.5-3-omarchy` ile MateBook D (MDG-XX). Kaynaklar ve kısmi
sonuçlar için çekirdek notlarına bakın.

[Raporlanan dağıtım ve çekirdek sürümleri](docs/kernel-compat.md) | [Arch gereksinimleri](#gereksinimler) | [Fedora ve SELinux](#fedora--selinux-enforcing) | [Modelini bildir](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml)

![Terminal kaydı: fprintd-enroll (16 aşama) ve verify-match dönen fprintd-verify](docs/demo.gif)

<sub>Bakımcının Huawei MateBook D16 2024 cihazında kaydedildi: `fprintd-enroll` (16 aşama) ve `fprintd-verify`. Kayıttaki son `sudo` adımı yarıda kesildi.</sub>

> **Emek:** Orijinal çekirdek sürücüsü, `gxfpmoc` kullanıcı alanı kütüphanesi ve
> libfprint SIGFM çatalı [**Void755**](https://github.com/Void755) tarafından
> oluşturulmuştur. Bu repo o çalışmayı dağıtım için paketler (Arch paketi, PAM
> entegrasyonu) — tam kaynak anlık görüntüleri için
> aşağıdaki [Kaynak Kodun Kökeni](#kaynak-kodun-kökeni) bölümüne bakın.

---

## Upstream durumu

Çekirdek sürücüsünün ilk sürümü Linux kernel mailing list'ine [[PATCH 0/4] drivers/misc: add Goodix GXFP5130 eSPI fingerprint sensor driver](https://lore.kernel.org/linux-kernel/20260718080917.21893-1-metehangnen@gmail.com/) başlığıyla
gönderildi (Temmuz 2026). İnceleme geri bildirimi sonrası seri **geri çekildi**.
Mevcut modül hâlâ kullanıcı alanına ait olabilecek sensöre özgü protokol mantığı
içeriyor, bu yüzden tasarım yeniden ele alınıyor. Yeniden gönderim için bir takvim yok.

O zamana kadar modül çekirdek ağacının dışındadır ve **desteklenen kurulum yolu DKMS'tir**.

---

## Ne işe yarar?

GXFP5130, USB veya PCIe üzerinde değil — Gömülü Denetleyici'nin (EC) dahili SPI
veri yoluna bağlı. Standart Linux sürücü yollarından hiçbiriyle erişilemiyor.
Kutudan çıktığı haliyle `fprintd-enroll` şunu söylüyor:

```
No devices available
```

Bu paket sorunu uçtan uca çözüyor:

- **Çekirdek modülü** — eSPI posta kutusu taşıması + GPIO el sıkışması; `/dev/gxfp` oluşturur
- **Kullanıcı alanı araçları** — TLS-PSK yönetimi, ham görüntü yakalama, tanılar
- **libfprint çatallı sürümü** — GXFP sürücüsü + SIGFM eşleştirme algoritması
- **PAM entegrasyonu** — `sudo` ve giriş ekranı parmak izini kabul eder

## Gereksinimler

**Arch Linux:**

```sh
sudo pacman -S --needed base-devel linux-headers dkms cmake meson ninja \
  mbedtls3 glib2 glib2-devel libgusb pixman nss libgudev cairo opencv doctest fprintd
```

LTS çekirdeği kullanıyorsanız `linux-lts-headers` paketini tercih edin. Diğer
dağıtımlar için şunlara ihtiyaç var: C/C++ derleyici, CMake ≥ 3.16, Meson,
Ninja, Mbed TLS, GLib 2, GUsb, pixman, NSS, Cairo, OpenCV ≥ 4.5, fprintd.

## Hızlı Başlangıç

```sh
# 1. Derle (root gerekmez)
./scripts/doctor.sh
./scripts/build.sh

# 2. Taşıma katmanını ve DKMS modülünü kur
sudo ./scripts/install.sh
sudo modprobe gxfp
./scripts/verify.sh

# 3. TLS PSK'yı yükle ve yakalamayı doğrula
sudo ./scripts/provision-psk.sh
sudo gxfp_capture --psk-raw32 /var/lib/fprint/gxfp/psk_raw32.bin
```

Windows ile çift önyükleme yapıyorsanız ve sensör daha önce Windows üzerinde
yapılandırıldıysa mevcut anahtarı PSK'nın yerine kullanın:
[userspace/PSK.md](userspace/PSK.md)

## libfprint Entegrasyonu

Bu çatal, dağıtımın standart `libfprint` paketinin yerine geçer. Arch'ta kurulum
ve kaldırma işlemlerinin takip edilebilmesi için pacman paketi oluşturun:

```sh
./scripts/build-arch-package.sh
sudo pacman -U config/arch/libfprint-gxfp-*.pkg.tar.zst
sudo systemctl restart fprintd
fprintd-enroll
fprintd-verify
```

Dağıtım paketine geri dönmek için: `sudo pacman -S libfprint`

Diğer dağıtımlar için yerel kurulum:

```sh
sudo meson install -C build/libfprint
sudo ldconfig
sudo systemctl restart fprintd
fprintd-enroll
fprintd-verify
```

Hata ayıklama için ayrıntılı günlük:

```sh
sudo systemctl stop fprintd
sudo env FP_GXFP_LOG=1 /usr/lib/fprintd
```

## PAM Entegrasyonu (sudo + Giriş Ekranı)

`/etc/pam.d/system-auth` dosyasında şifre satırının üstüne `pam_fprintd.so`
ekleyin:

```
auth    required    pam_faillock.so   preauth
auth    sufficient  pam_fprintd.so timeout=10   ← bu satırı ekleyin
auth    [success=2 default=ignore]  pam_systemd_home.so
auth    [success=1 default=bad]     pam_unix.so  try_first_pass nullok
```

`timeout=10` önemli — olmadan şifre girildiğinde parmak izi modülü ~120 sn
timeout bekleyip sonra şifreye düştüğü için giriş çok yavaş olur.

Aynı değişikliği `/etc/pam.d/system-login` dosyasına eklemek ekran yöneticisini
de kapsar.

## PSK yolları ve mevcut kurulumlar

Yeni kurulum yolu `/var/lib/fprint/gxfp/psk_raw32.bin`. Yeni dosya yoksa sürücü
eski `/var/lib/fprintd/gxfp/psk_raw32.bin` yolunu okur. **fprintd servis ortamındaki**
boş olmayan `FP_GXFP_PSK` ikisini de geçersiz kılar; bu yol okunamıyorsa geri dönüş
olmaz. Yeni yoldaki izin hatası, bozuk anahtar veya kırık sembolik bağlantı da
eski anahtarın seçilmesine yol açmaz.

`sudo ./scripts/doctor.sh` seçilen yolu gösterir. Aşağıdaki sorun giderme komutundan
önce `PSK_PATH` değişkenini gösterilen yola ayarlayın. Yetkisiz
çalıştırma root'a özel dizinleri inceleyemeyebilir. Provisioning mevcut anahtarı
`--replace` olmadan değiştirmez; yalnız eski dosya varsa açıkça istenen replacement
yine eski yola yazılır. İki dosya varsa önce bu belirsizlik çözülmelidir.
Otomatik taşıma yapılmaz. Taşımak için aynı anahtarı kopyalayın, kısıtlı izinlerini
koruyun ve etiketleri düzeltin; yeni anahtar üretmeyin. [PSK rehberi](userspace/PSK.md).

Çevrimdışı regresyon testleri (root ve sensör erişimi yok):
`python3 -B -m unittest discover -s tests -v`.

## Fedora / SELinux (enforcing)

SELinux'u varsayılan olarak enforcing gelen dağıtımlarda (Fedora) `fprintd`,
PSK dosyasına ve `/dev/gxfp`'ye erişimden reddedilir; kayıt
`read PSK ... failed: Permission denied` ile başarısız olur. `setenforce 0`
her şeyi çalıştırdığı için bu bir sürücü değil, politika sorunudur. Teşhis ve
çözüm [@TarekELz'in #8 numaralı issue'sundan](https://github.com/Metrohan/gxfp5130-linux/issues/8)
alınmıştır; raportör Fedora 44'te (MateBook 14 2022, FW `GF_GCC_EC_20040`)
doğrulamıştır. **Bakımcı tarafından henüz test edilmedi.**

Cihaz etiketi hâlâ gereklidir. PSK adımı kurulumun yoluna bağlıdır:

1. Yeni `/var/lib/fprint/gxfp/` yolu Fedora'nın `fprintd_var_lib_t` kuralı
   kapsamındadır. Provisioning, varsa `restorecon` çalıştırır. Elle kopyalamadan
   sonra `sudo restorecon -Rv /var/lib/fprint/gxfp` çalıştırın. Yeni yolun Fedora
   enforcing kabul testi henüz yapılmadı.

   **Yalnız eski kurulumlar:** `/var/lib/fprintd/gxfp/`, Fedora'nın fprintd kuralının
   (`/var/lib/fprint`, sonunda `d` yok) dışında kalır ve `var_lib_t` olarak
   kalır. Tek başına `restorecon` hiçbir şey değiştirmez. Önce kural ekleyin:

   ```sh
   sudo semanage fcontext -a -t fprintd_var_lib_t '/var/lib/fprintd(/.*)?'
   sudo restorecon -Rv /var/lib/fprintd
   ```

2. `/dev/gxfp`'nin SELinux tipi yoktur ve `device_t`'ye düşer. Yukarıdaki
   issue'dan alınan minimal bir yerel politika modülü tip tanımlar. Bu depoda
   [`config/selinux/gxfp_local.te`](config/selinux/gxfp_local.te) olarak bulunur:

   ```sh
   cd config/selinux
   make -f /usr/share/selinux/devel/Makefile gxfp_local.pp   # selinux-policy-devel gerekir
   sudo semodule -i gxfp_local.pp
   sudo semanage fcontext -a -t gxfp_device_t '/dev/gxfp'
   sudo restorecon -v /dev/gxfp
   ```

Kalan reddleri `sudo ausearch -m avc -ts recent` ile kontrol edin.

## Mimari

```
Tarayıcı / sudo / giriş ekranı
        │
        ▼
   pam_fprintd.so
        │
        ▼
    fprintd  ←─── libfprint (GXFP sürücüsü + SIGFM eşleştirici)
        │
        ▼
   /dev/gxfp  (karakter aygıtı, DKMS çekirdek modülü)
        │
        ▼
  eSPI posta kutusu @ 0xFE800000
  GPIO 816 darbesi → EC → GXFP5130 çipi (EC dahili SPI)
  GPIO 813 darbesi ← EC  (yanıt hazır)
```

İşlemci çiple doğrudan konuşamaz. Her komut, eSPI posta kutusu aracılığıyla
Gömülü Denetleyici üzerinden geçer. Çekirdek modülü taşımayı yönetir;
kullanıcı alanı basit bir okuma/yazma karakter aygıtı görür.

## Sorun Giderme

| Belirti | Olası neden | Çözüm |
|---|---|---|
| `/sys/bus/acpi/devices` altında `GXFP5130:00` yok | BIOS'ta parmak izi okuyucu kapalı | BIOS/UEFI'den etkinleştirin |
| `modprobe gxfp` sonrası `/dev/gxfp` yok | Çekirdek/modül sürüm uyumsuzluğu | `modinfo gxfp` vermagic ile `uname -r` karşılaştırın |
| `fprintd-enroll` `No devices available` yazıyor | Modül yüklü değil (`/dev/gxfp` yok) ya da GXFP sürücüsü olmayan stok `libfprint` kullanılıyor | `lsmod \| grep gxfp` ve `journalctl -k -b -g gxfp` kontrol edin; bu repodan derlenen yamalı `libfprint-gxfp` paketini kurun |
| fprintd'den `Operation not permitted` | `DeviceAllow` drop-in eksik | `sudo ./scripts/install.sh` çalıştırın, fprintd'yi yeniden başlatın |
| `SSL - Verification of the message MAC failed` (TLS MAC doğrulama hatası) | Ana PSK sensör PSK'sıyla eşleşmiyor | fprintd olmadan doğrulayın: `sudo systemctl stop fprintd && sudo gxfp_capture --psk-raw32 "$PSK_PATH"`. Hâlâ başarısızsa anahtarı Windows'tan çıkarın ya da seçilen `PSK_PATH` dosyasını güvenli biçimde yedekleyip `sudo ./scripts/provision-psk.sh --replace` çalıştırın (sensördeki anahtarın üzerine yazar; Windows'un anahtarı geçersiz olur) |
| Yakalama çalışıyor, kayıt başarısız | libfprint/SIGFM katman sorunu | `FP_GXFP_LOG=1` çıktısı toplayın ve bir sorun bildirin |
| Parmak kaldırma zaman zaman algılanmıyor | `GF_GCC_EC_20067` donanım yazılımı özgünlüğü | Sürücü otomatik yeniden deniyor; işlem gerekmez |
| İlk kayıt denemesi parmak istemeden ~13sn içinde başarısız oluyor: `fdt wait-up retry failed: Connection timed out` | `GF_GCC_EC_20055` donanım yazılımında bir kez gözlendi; kök neden doğrulanmadı | Yeniden başlatıp tekrar deneyin. Tekrarlarsa `FP_GXFP_LOG=1`'e ek olarak çekirdek tarafı izini de toplayın: `echo 1 \| sudo tee /sys/kernel/debug/gxfp/trace_enable`, tekrar üretin, sonra `sudo cat /sys/kernel/debug/gxfp/trace_dump`; ikisini de bir sorun bildirimine ekleyin |
| Tam-pad merkez basışlarda eşleşiyor ama kenar/uç basışlarda eşleşmiyor | Küçük sensör alanı, konuma duyarlı (FW `GF_GCC_EC_20040`'ta gözlendi) | Tam-pad merkez basışlarla yeniden kayıt yapın; kısmi/kenar basışlardan kaçının |
| Fedora'da `fprintd` için `read PSK ... Permission denied` veya `avc: denied` | SELinux enforcing; PSK yolu ve `/dev/gxfp` `fprintd_t` için etiketsiz | Bkz. [Fedora / SELinux](#fedora--selinux-enforcing) |
| Omarchy'de `omarchy-setup-security-fingerprint` "No fingerprint sensor detected" ile çıkıyor veya `libfprint-gxfp`'in yerini alıyor | Betik yalnız USB okuyucuları algılıyor (sysfs ile); bu sensör eSPI. MateBook D MDG-XX'te (FW `GF_GCC_EC_20055`) [choirib](https://github.com/choirib) bildirdi; bakımcı tarafından test edilmedi | Bu betiği çalıştırmayın. Kilit ekranı için `/etc/pam.d/omarchy-lock-fingerprint` dosyasını elle oluşturun |
| Çekirdek yükseltmesinden sonra modül yok | DKMS yeniden derleme gerekiyor | `sudo dkms autoinstall -k "$(uname -r)"` |

## Kaldırma

```sh
sudo ./scripts/uninstall.sh
```

Kaldırma betiği PSK'yı veya kayıtlı parmak izlerini silmez.

## Katkıda Bulunma

[CONTRIBUTING.md](.github/CONTRIBUTING.md) dosyasına bakın.

README'de listelenmeyen bir MateBook modelinde sürücü çalışıyorsa, lütfen bir
[uyumluluk raporu](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml)
açın — iki dakika sürer ve aynı donanıma sahip herkese yardımcı olur.

## Katkıda Bulunanlar

- [**nawka12**](https://github.com/nawka12): güncel Arch derleme düzeltmeleri (harici/DKMS
  modül derlemesi, Mbed TLS 3, RX kuyruğu ayırma) ve SIGFM eşleştirme düzeltmeleri
  ([#3](https://github.com/Metrohan/gxfp5130-linux/pull/3)), günler arası SIGFM eşleşmesi
  (oran 0.85 + CLAHE, [#11](https://github.com/Metrohan/gxfp5130-linux/pull/11)) ve
  testleri ([#13](https://github.com/Metrohan/gxfp5130-linux/pull/13)), ayrıca print
  serileştirme sızıntısı düzeltmesi ([#12](https://github.com/Metrohan/gxfp5130-linux/pull/12)),
  eşleşmeden sonra SIGFM şablon güncellemesi ve sertleştirilmiş kayıt yolu
  ([#10](https://github.com/Metrohan/gxfp5130-linux/pull/10))
- [**TarekELz**](https://github.com/TarekELz): Fedora/SELinux raporu ve testi
  ([#8](https://github.com/Metrohan/gxfp5130-linux/issues/8)), `gxfp_local.te` politika
  modülü ([#9](https://github.com/Metrohan/gxfp5130-linux/pull/9))
- [**fstronin**](https://github.com/fstronin): `GF_GCC_EC_20069` donanım yazılımı için
  WAIT_UP düzeltmesi ve genişletilmiş yeniden-kurma bütçesi
  ([#14](https://github.com/Metrohan/gxfp5130-linux/pull/14))
- [**shern2**](https://github.com/shern2): MateBook MCLG-XX uyumluluk raporu ve Arch
  bağımlılık raporu ([#4](https://github.com/Metrohan/gxfp5130-linux/issues/4),
  [#5](https://github.com/Metrohan/gxfp5130-linux/issues/5))
- [**JonasKenke**](https://github.com/JonasKenke): MateBook 14 2022 uyumluluk raporu
  ([#7](https://github.com/Metrohan/gxfp5130-linux/issues/7))
- [**choirib**](https://github.com/choirib): MateBook D MDG-XX uyumluluk raporu
  ([#15](https://github.com/Metrohan/gxfp5130-linux/issues/15))
- [**tutan0558**](https://github.com/tutan0558): Deepin 25'te MateBook D MDG-XX raporu ve yeniden başlatma testi
  ([#26](https://github.com/Metrohan/gxfp5130-linux/issues/26)), `doctor.sh` başlık yolu düzeltmesi
  ([#31](https://github.com/Metrohan/gxfp5130-linux/pull/31))
- [**Playershut**](https://github.com/Playershut): MateBook D14 MDF-XX uyumluluk raporu
  ([#34](https://github.com/Metrohan/gxfp5130-linux/issues/34))

## İlgili projeler

- [**KemalK/gxfp5130-fingerprint-fully-working-matebook-x-pro**](https://github.com/KemalK/gxfp5130-fingerprint-fully-working-matebook-x-pro):
  Aynı sensör için Huawei MateBook X Pro 2024'te (VGHH-XX, FW `GF_GCC_EC_20068`)
  ayrı bir yaklaşım. Eşleştirme SIGFM yerine, kullanıcının kendi Windows
  kurulumundan alınan Goodix'in `AlgoChicago.dll` dosyasıyla Wine altında yapılır.
  Bu repodan kod kullanmaz. Yazarının beyanına göre kod yapay zekâ modelleriyle
  yazılmış, tek bir Fedora makinesinde denenmiş ve sürücü deneyimi olan biri
  tarafından incelenmemiştir. Biz de incelemedik veya denemedik. Bkz.
  [tartışma #40](https://github.com/Metrohan/gxfp5130-linux/discussions/40).

## Lisans

Çekirdek modülü: [GPL-2.0-only](LICENSE)
libfprint çatalı: [LGPL-2.1+](libfprint/COPYING)
Kullanıcı alanı araçları: GPL-2.0-only

## Kaynak Kodun Kökeni

- Çekirdek taşıması: [`Void755/gxfp_linux_driver`](https://github.com/Void755/gxfp_linux_driver), anlık görüntü `594c372`
- Kullanıcı alanı kütüphanesi/araçları: [`Void755/gxfpmoc`](https://github.com/Void755/gxfpmoc), anlık görüntü `4b489a7`
- libfprint çatalı: [`Void755/libfprint`](https://github.com/Void755/libfprint), anlık görüntü `1f7941e` + OpenCV 5 desteği

`gxfpmoc` anlık görüntüsünde yerel değişiklik: `tools/requirements.txt` (`unseal_bb010002.py`'nin hiç
import etmediği tek satırlık `cryptography` sabitlemesi) ve `PSK.md`'deki ilgili `pip install` satırı kaldırıldı.

Veri kökeni: 224 baytlık sensör yapılandırma tablosu (`gxfp_milanl_cfg_template`,
`userspace/src/algo/sensor_cfg.c`), `Void755/gxfpmoc` içindeki tabloyla (commit
`2db33f7`) bayt bayt aynıdır; o depo baytların nereden geldiğini belgelemiyor. Aynı
tablo başka açık Goodix sürücü projelerinde de var; bunlardan biri tabloyu üreticinin
Windows sürücüsüne atfediyor. Asıl kaynağı ve lisans durumunu doğrulamadık;
`gxfpmoc`'un MIT lisansı, kendisinin üretmediği veriyi kapsamayabilir.

Bu yığın deneyseldir ve Goodix veya Huawei ile herhangi bir bağlantısı yoktur.
