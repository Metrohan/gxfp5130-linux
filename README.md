> **Project Status: Active**
>
> This project is actively maintained. Current priorities and planned work are documented below or in GitHub Issues.

# Goodix GXFP5130 Linux Fingerprint Driver

English | **[Türkçe](README.tr.md)**

[![License: GPL-2.0](https://img.shields.io/badge/License-GPL--2.0-blue.svg)](LICENSE)

Full Linux support for the **Goodix GXFP5130** fingerprint sensor found in
Huawei MateBook laptops — kernel module, userspace tools, libfprint integration,
and PAM setup, all in one place.

> Works on Huawei MateBook D16 2024 (MCLF-XX). If it works on your machine,
> please [open a compatibility report](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml).

## Supported hardware

| Laptop                                     | ACPI ID         | Firmware            | Status                       |
| ------------------------------------------ | --------------- | ------------------- | ---------------------------- |
| Huawei MateBook D16 2024 (MCLF-XX / M1010) | `GXFP5130:00` | `GF_GCC_EC_20067` | ✅ Verified                  |
| Huawei MateBook MCLG-XX / M1010            | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Verified (community report) |
| Huawei MateBook D (MDG-XX / M1010)         | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Verified (community report) |
| Huawei MateBook D14 (MDF-XX / M1010)       | `GXFP5130:00` | `GF_GCC_EC_20055` | ✅ Verified (community report) |
| Huawei MateBook 13 2023 (KLVG-XX)          | `GXFP5130:00` | `GF_GCC_EC_20067` | ✅ Verified (community report) |
| Huawei MateBook 14 2022 (KLVF-XX / M1010)  | `GXFP5130:00` | `GF_GCC_EC_20040` | ⚠️ Partial (community report) — see note below |
| Other MateBook models with`GXFP5130:00`  | `GXFP5130:00` | unknown             | ❓ Untested — please report |

On the MateBook 14 2022 (FW `GF_GCC_EC_20040`), one reporter found verify to be
placement-sensitive: centered full-pad presses match, but partial edge/tip
captures don't. Enrollment also took more passes than usual (~17). Likely
related to the sensor's small capture area; re-enroll using full-pad centered
presses if you see this.

Check whether your sensor is present: `find /sys/bus/acpi/devices -name 'GXFP5130*'`

**Reported working installations:** MateBook D16 2024 on Arch Linux with
`7.2.9-arch1-1`, MateBook MCLG-XX on Arch Linux with `7.2.3-arch1-3`, and
MateBook D (MDG-XX) on Omarchy with `7.2.5-3-omarchy`. See the sources and
partial results in the kernel notes.

[Reported distribution and kernel combinations](docs/kernel-compat.md) | [Arch prerequisites](#prerequisites) | [Fedora and SELinux](#fedora--selinux-enforcing) | [Report your model](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml)

![Terminal recording: fprintd-enroll (16 stages) and fprintd-verify returning verify-match](docs/demo.gif)

<sub>Recorded on the maintainer's Huawei MateBook D16 2024: `fprintd-enroll` (16 stages) and `fprintd-verify`. The trailing `sudo` step in the recording was cut off.</sub>

> **Credits:** The original kernel driver, `gxfpmoc` userspace library, and
> the libfprint SIGFM fork were created by [**Void755**](https://github.com/Void755).
> This repository packages that work for distribution (Arch package, PAM
> integration) — see [Upstream provenance](#upstream-provenance)
> for exact source snapshots.

---

## Upstream status

A first version of the kernel driver was sent to the Linux kernel mailing list
as [[PATCH 0/4] drivers/misc: add Goodix GXFP5130 eSPI fingerprint sensor driver](https://lore.kernel.org/linux-kernel/20260718080917.21893-1-metehangnen@gmail.com/) (July 2026).
After review feedback, the series was **withdrawn**. The current module still
contains sensor-specific protocol logic that arguably belongs in userspace, so
the design is being reconsidered. There is no timeline for a resubmission.

Until then, the module is out of tree and **DKMS is the supported way to install it**.

---

## What this does

The GXFP5130 is not a USB or PCIe device — it lives on the Embedded Controller's
internal SPI bus and is unreachable through any standard Linux driver path. Out of
the box, `fprintd-enroll` prints `No devices available` and nothing works.

This package fixes that end-to-end:

- **Kernel module** — eSPI mailbox transport + GPIO handshake; creates `/dev/gxfp`
- **Userspace tools** — TLS-PSK provisioning, raw capture, diagnostics
- **libfprint fork** — GXFP driver + SIGFM matching algorithm
- **PAM integration** — `sudo` and the login screen accept a fingerprint

## Prerequisites

**Arch Linux:**

```sh
sudo pacman -S --needed base-devel linux-headers dkms cmake meson ninja \
  mbedtls3 glib2 glib2-devel libgusb pixman nss libgudev cairo opencv doctest fprintd
```

Use `linux-lts-headers` if you are running the LTS kernel. Other distributions
need the equivalent packages: C/C++ compiler, CMake ≥ 3.16, Meson, Ninja,
Mbed TLS, GLib 2, GUsb, pixman, NSS, Cairo, OpenCV ≥ 4.5, fprintd.

## Quick start

```sh
# 1. Build (no root needed)
./scripts/doctor.sh
./scripts/build.sh

# 2. Install transport + DKMS module
sudo ./scripts/install.sh
sudo modprobe gxfp
./scripts/verify.sh

# 3. Provision the TLS PSK and confirm capture
sudo ./scripts/provision-psk.sh
sudo gxfp_capture --psk-raw32 /var/lib/fprint/gxfp/psk_raw32.bin
```

If you dual-boot Windows and the sensor was already provisioned there, extract
the existing key instead of replacing it: see [userspace/PSK.md](userspace/PSK.md).

## Install libfprint integration

Installing this fork replaces the stock `libfprint` package. On Arch, the build
script creates a pacman-managed package so removal is tracked:

```sh
./scripts/build-arch-package.sh
sudo pacman -U config/arch/libfprint-gxfp-*.pkg.tar.zst
sudo systemctl restart fprintd
fprintd-enroll
fprintd-verify
```

To return to the distribution package later: `sudo pacman -S libfprint`.

For other distributions (local install only):

```sh
sudo meson install -C build/libfprint
sudo ldconfig
sudo systemctl restart fprintd
fprintd-enroll
fprintd-verify
```

Debug a session with verbose logging:

```sh
sudo systemctl stop fprintd
sudo env FP_GXFP_LOG=1 /usr/lib/fprintd
```

## PAM integration (sudo + login screen)

Add `pam_fprintd.so` as a `sufficient` rule above the password line in
`/etc/pam.d/system-auth`:

```
auth    required    pam_faillock.so   preauth
auth    sufficient  pam_fprintd.so timeout=10   ← add this line
auth    [success=2 default=ignore]  pam_systemd_home.so
auth    [success=1 default=bad]     pam_unix.so  try_first_pass nullok
```

`timeout=10` is important — without it, typing a password causes a ~120 s
wait while the fingerprint module times out before falling through to
password auth.

The same change in `/etc/pam.d/system-login` covers the display manager.

## PSK paths and existing installations

New installs use `/var/lib/fprint/gxfp/psk_raw32.bin`. The driver still reads
`/var/lib/fprintd/gxfp/psk_raw32.bin` when the new default is absent. A nonempty
`FP_GXFP_PSK` in the **fprintd service environment** overrides both; a missing
or unreadable explicit path fails rather than falling back. Permission errors,
invalid keys and broken symlinks at the new default also do not fall back.

`sudo ./scripts/doctor.sh` reports the selected path. Set `PSK_PATH` to that printed path before using
the troubleshooting command below.
Unprivileged checks may be unable to inspect root-only PSK directories.
Provisioning refuses existing keys without `--replace`; explicit replacement
on a legacy-only installation stays at the legacy path. If both files exist,
resolve the duplicate before provisioning. No automatic key migration occurs.
For migration, copy the existing key, keep its restrictive permissions, and
restore labels; do **not** generate a new key. See [PSK guide](userspace/PSK.md).

Offline regression checks (unprivileged, no sensor access):
`python3 -B -m unittest discover -s tests -v`.

## Fedora / SELinux (enforcing)

On distributions that ship SELinux enforcing (Fedora), `fprintd` is denied
access to the PSK and to `/dev/gxfp`, and enrollment fails with
`read PSK ... failed: Permission denied`. `setenforce 0` makes it work, so this
is a policy problem, not a driver problem. Diagnosed and worked out by
[@TarekELz in #8](https://github.com/Metrohan/gxfp5130-linux/issues/8), verified
by the reporter on Fedora 44 (MateBook 14 2022, FW `GF_GCC_EC_20040`). **Not
yet tested by the maintainer.**

The device label is still required. PSK handling depends on the installation:

1. New installs use `/var/lib/fprint/gxfp/`, covered by Fedora's existing
   `fprintd_var_lib_t` rule. Provisioning runs `restorecon` when available;
   after copying a key manually, run `sudo restorecon -Rv /var/lib/fprint/gxfp`.
   This path change still requires Fedora enforcing acceptance testing.

   **Legacy installs only:** `/var/lib/fprintd/gxfp/` is outside Fedora's fprintd rule
   (`/var/lib/fprint`, no trailing `d`), so it stays `var_lib_t`. `restorecon`
   alone changes nothing. Add a rule first:

   ```sh
   sudo semanage fcontext -a -t fprintd_var_lib_t '/var/lib/fprintd(/.*)?'
   sudo restorecon -Rv /var/lib/fprintd
   ```

2. `/dev/gxfp` has no SELinux type and falls back to `device_t`. A minimal local
   policy module (from the issue above) defines one. It ships in this repo as
   [`config/selinux/gxfp_local.te`](config/selinux/gxfp_local.te):

   ```sh
   cd config/selinux
   make -f /usr/share/selinux/devel/Makefile gxfp_local.pp   # needs selinux-policy-devel
   sudo semodule -i gxfp_local.pp
   sudo semanage fcontext -a -t gxfp_device_t '/dev/gxfp'
   sudo restorecon -v /dev/gxfp
   ```

Check for remaining denials with `sudo ausearch -m avc -ts recent`.

## Architecture

```
Browser / sudo / login screen
        │
        ▼
   pam_fprintd.so
        │
        ▼
    fprintd  ←─── libfprint (GXFP driver + SIGFM matcher)
        │
        ▼
   /dev/gxfp  (character device, DKMS kernel module)
        │
        ▼
  eSPI mailbox @ 0xFE800000
  GPIO 816 pulse → EC → GXFP5130 chip (EC-internal SPI)
  GPIO 813 pulse ← EC  (response ready)
```

The CPU cannot talk to the chip directly. Every command goes through the
Embedded Controller via the eSPI mailbox. The kernel module handles the
transport; userspace sees a simple read/write character device.

## Troubleshooting

| Symptom                                        | Likely cause                            | Fix                                                           |
| ---------------------------------------------- | --------------------------------------- | ------------------------------------------------------------- |
| No`GXFP5130:00` in `/sys/bus/acpi/devices` | Fingerprint reader disabled in firmware | Enable in BIOS/UEFI                                           |
| No`/dev/gxfp` after `modprobe gxfp`        | Kernel/module version mismatch          | Check`modinfo gxfp` vermagic vs `uname -r`                |
| `fprintd-enroll` prints `No devices available` | Module not loaded (no `/dev/gxfp`), or stock `libfprint` without the GXFP driver is in use | Check `lsmod \| grep gxfp` and `journalctl -k -b -g gxfp`; install the patched `libfprint-gxfp` package built from this repo |
| `Operation not permitted` from fprintd       | Missing`DeviceAllow` drop-in          | Re-run`sudo ./scripts/install.sh`, restart fprintd          |
| `SSL - Verification of the message MAC failed` (TLS MAC verification failure)                   | Host PSK ≠ sensor PSK                  | Confirm without fprintd: `sudo systemctl stop fprintd && sudo gxfp_capture --psk-raw32 "$PSK_PATH"`. If it still fails, extract the key from Windows, or securely back up the selected `PSK_PATH` and run `sudo ./scripts/provision-psk.sh --replace` (overwrites the sensor key; Windows' key stops working) |
| Capture works, enrollment fails                | libfprint/SIGFM layer issue             | Collect`FP_GXFP_LOG=1` output and open an issue             |
| Finger-up occasionally missed                  | Known firmware`GF_GCC_EC_20067` quirk | Driver retries automatically; no action needed                |
| First enroll attempt fails ~13s in, before any finger prompt: `fdt wait-up retry failed: Connection timed out` | Observed once on FW `GF_GCC_EC_20055`; root cause not confirmed | Reboot and retry. If it recurs, in addition to `FP_GXFP_LOG=1`, capture the kernel-side trace: `echo 1 \| sudo tee /sys/kernel/debug/gxfp/trace_enable`, reproduce, then `sudo cat /sys/kernel/debug/gxfp/trace_dump`, and attach both to an issue |
| Verify matches on centered full-pad presses but not on edge/tip captures | Small sensor area, placement-sensitive (observed on FW `GF_GCC_EC_20040`) | Re-enroll using full-pad centered presses; avoid partial/edge captures |
| `read PSK ... Permission denied` or `avc: denied` for `fprintd` on Fedora | SELinux enforcing; PSK path and `/dev/gxfp` unlabeled for `fprintd_t` | See [Fedora / SELinux](#fedora--selinux-enforcing) |
| On Omarchy, `omarchy-setup-security-fingerprint` exits with "No fingerprint sensor detected" or replaces `libfprint-gxfp` | The script detects USB readers only (via sysfs), and this is an eSPI sensor. Reported by [choirib](https://github.com/choirib) on a MateBook D MDG-XX (FW `GF_GCC_EC_20055`); not tested by the maintainer | Do not run that script. For the lock screen, create `/etc/pam.d/omarchy-lock-fingerprint` manually |
| Module missing after kernel upgrade            | DKMS rebuild needed                     | `sudo dkms autoinstall -k "$(uname -r)"`                    |

## Removal

```sh
sudo ./scripts/uninstall.sh
```

Enrolled fingerprints and the PSK are not deleted.

## Contributing

See [CONTRIBUTING.md](.github/CONTRIBUTING.md).

If the driver works on a MateBook model not listed above, please open a
[compatibility report](https://github.com/Metrohan/gxfp5130-linux/issues/new?template=compatibility_report.yml)
— it takes two minutes and helps everyone with the same hardware.

## Contributors

- [**nawka12**](https://github.com/nawka12): modern Arch build fixes (external/DKMS module
  build, Mbed TLS 3, RX queue allocation) and SIGFM matching fixes
  ([#3](https://github.com/Metrohan/gxfp5130-linux/pull/3)), day-to-day SIGFM matching
  (ratio 0.85 + CLAHE, [#11](https://github.com/Metrohan/gxfp5130-linux/pull/11)) with its
  tests ([#13](https://github.com/Metrohan/gxfp5130-linux/pull/13)), and a print
  serialization leak fix ([#12](https://github.com/Metrohan/gxfp5130-linux/pull/12)), and
  SIGFM template update after matches with a hardened save path
  ([#10](https://github.com/Metrohan/gxfp5130-linux/pull/10))
- [**TarekELz**](https://github.com/TarekELz): Fedora/SELinux report and testing
  ([#8](https://github.com/Metrohan/gxfp5130-linux/issues/8)), `gxfp_local.te` policy
  module ([#9](https://github.com/Metrohan/gxfp5130-linux/pull/9))
- [**fstronin**](https://github.com/fstronin): WAIT_UP fix and wider re-arm budget for
  firmware `GF_GCC_EC_20069`
  ([#14](https://github.com/Metrohan/gxfp5130-linux/pull/14))
- [**shern2**](https://github.com/shern2): MateBook MCLG-XX compatibility report and Arch
  dependency report ([#4](https://github.com/Metrohan/gxfp5130-linux/issues/4),
  [#5](https://github.com/Metrohan/gxfp5130-linux/issues/5))
- [**JonasKenke**](https://github.com/JonasKenke): MateBook 14 2022 compatibility report
  ([#7](https://github.com/Metrohan/gxfp5130-linux/issues/7))
- [**choirib**](https://github.com/choirib): MateBook D MDG-XX compatibility report
  ([#15](https://github.com/Metrohan/gxfp5130-linux/issues/15))
- [**tutan0558**](https://github.com/tutan0558): MateBook D MDG-XX report on Deepin 25 with a reboot test
  ([#26](https://github.com/Metrohan/gxfp5130-linux/issues/26)), `doctor.sh` header path fix
  ([#31](https://github.com/Metrohan/gxfp5130-linux/pull/31))
- [**Playershut**](https://github.com/Playershut): MateBook D14 MDF-XX compatibility report
  ([#34](https://github.com/Metrohan/gxfp5130-linux/issues/34))

## Related projects

- [**KemalK/gxfp5130-fingerprint-fully-working-matebook-x-pro**](https://github.com/KemalK/gxfp5130-fingerprint-fully-working-matebook-x-pro):
  a separate approach for the same sensor on a Huawei MateBook X Pro 2024
  (VGHH-XX, FW `GF_GCC_EC_20068`). Matching uses Goodix's own `AlgoChicago.dll`
  from the user's Windows install, run under Wine, instead of SIGFM. It does
  not use code from this repository. Per its author it was written by AI
  models, tested on one Fedora machine, and has not been reviewed by anyone
  with driver experience. We have not reviewed or tested it either. See
  [discussion #40](https://github.com/Metrohan/gxfp5130-linux/discussions/40).

## Upstream provenance

- Kernel transport: [`Void755/gxfp_linux_driver`](https://github.com/Void755/gxfp_linux_driver), snapshot `594c372`
- Userspace library/tools: [`Void755/gxfpmoc`](https://github.com/Void755/gxfpmoc), snapshot `4b489a7`
- libfprint fork: [`Void755/libfprint`](https://github.com/Void755/libfprint), snapshot `1f7941e` + OpenCV 5 fallback

Local change to the `gxfpmoc` snapshot: `tools/requirements.txt` (a lone `cryptography` pin that
`unseal_bb010002.py` never imports) was removed, and the matching `pip install` line in `PSK.md`.

Data provenance: the 224-byte sensor configuration table
(`gxfp_milanl_cfg_template`, `userspace/src/algo/sensor_cfg.c`) is
byte-identical to the one in `Void755/gxfpmoc` (commit `2db33f7`), which does not
document where the bytes came from. The same table appears in other public
Goodix driver projects, one of which attributes it to the vendor's Windows driver.
We have not verified the original source or its licensing status, and the MIT
licence of `gxfpmoc` may not cover data it did not create.

The stack is experimental and is not affiliated with Goodix or Huawei.

## License

Kernel module: [GPL-2.0-only](LICENSE)
libfprint fork: [LGPL-2.1+](libfprint/COPYING)
Userspace tools: GPL-2.0-only
