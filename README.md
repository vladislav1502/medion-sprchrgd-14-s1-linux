# MEDION® SPRCHRGD 14 S1 Elite (`NM14QX4`) on Linux® 7.4 – `~0.44 W` Deep Sleep, USB-C®/USB4® Fixes & 0-Watt Hexagon™ NPU Standby

> 🇩🇪 **[Deutschsprachige Übersicht: README.de.md](./README.de.md)** · **[Ausführliche deutsche Patch-Dokumentation: PATCHES-UND-PROBLEMLOESUNGEN.md](./PATCHES-UND-PROBLEMLOESUNGEN.md)**
>
> **Independent Open-Source Community Project:** This repository is **not** affiliated with, endorsed by, or sponsored by MEDION AG, Lenovo®, Qualcomm Technologies, Inc., Red Hat®, Microsoft®, TUXEDO Computers, or any other trademark holder. All company and product names (`®` / `™`) are used solely to identify compatible hardware and software (see [Trademarks & Legal Disclaimer](#trademarks--legal-disclaimer) and [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md)).

This repository provides hardware-verified **Linux® 7.4 kernel bugfixes**, an **I2C Embedded Controller `s2idle` driver**, **userspace NPU standby hooks**, and a **complete reproducible 9-patch build series** tested on the **MEDION® SPRCHRGD 14 S1 Elite** (mainboard DMI `NM14QX4`, BIOS `1.03`, **Qualcomm® Snapdragon® X Elite** `X1E80100` / `X1E78100`) running **Fedora® Linux (`aarch64`, Rawhide / `kernel-7.4.0-59`)**.

It contains **zero proprietary firmware blobs, private keys, or personal data**.

---

## How `~0.44 W` Deep Sleep Actually Works (and Why Unplugging a USB-C® Monitor Broke It)

Reaching `~0.44 W` (`~0.75% battery/h`) lid-closed `s2idle` on an EL1 Snapdragon® X Elite laptop is **not** a single-patch change — seven separate blockers had to be cleared together:

1. **Base EL1 Gunyah hypervisor & EC sleep gate (absent in unmodified Vanilla Fedora® 7.4):**
   - When SoC deep sleep is blocked (`APSS`, `CXSD`, `DDR`, and `AOSD` at `0%`), lid-closed `s2idle` on this laptop measures **`~1.26 W` (`1,264.6 mW` over `1 h 24 min`)**. On unmodified Vanilla Fedora® `kernel-7.4.0-59` booting at EL1 under Qualcomm's Gunyah hypervisor, Gunyah refuses to power down idle vCPUs unless a virtual-timer wake deadline is programmed (`arm_arch_timer.c` in Patch `09`, adapted from `linux-omarchy-aarch64` / documented by Nicola Nicodemo & Stewings), `pmdomain` must skip `system-state` CL5 during runtime idle, GPIO 92 lid wake needs `wakeirq_dual_edge_errata`, and the `NM14QX4` Embedded Controller needs its I2C `s2idle` handshake (`ec-driver/nm14_ec.c`). With that base stack active, a `3 h 13 min` battery run measured **`440.8 mW` (`~0.44 W`, `~0.75% battery/h`, `99.9% APSS`, `95.4% DDR`)**.
2. **USB4® RFC host router blocking XO & DDR shutdown (`upstream-01` + `upstream-02`):**
   - Adding Qualcomm's experimental `[RFC] Qualcomm USB4 host router` series (`drivers/thunderbolt/qcom.c`) enables USB4®, but keeps `19.2 MHz bi_tcxo` mux clocks and a `5 GB/s` DDR + `CX=256` OPP vote active while `QCUSB4_ASLEEP` (blocking `AOSD`/`CXSD`/`DDR`), cold-boots router firmware inside `suspend_noirq` (up to `39 s` hang), and triggers boot-time `ring 0 rx overflow` errors. `upstream-01` and `upstream-02` resolve all three so `s2idle` enters in `0.13 s` and `AOSD`/`CXSD`/`DDR`/`APSS` collapse cleanly with USB4® loaded.
3. **A/B-verified Mainline Linux® 7.4 bug – unplugging a USB-C® monitor breaks deep sleep until reboot (`upstream-03`):**
   - **Measured A/B on hardware** (with items 1 and 2 active; full `qcom_stats` telemetry in [measurements/s2idle-qcom-stats-measurements.md](./measurements/s2idle-qcom-stats-measurements.md)): a short `33.7 s` pre-monitor control cycle showed `77.5% APSS / 73.3% DDR / 72.5% CXSD / 71.3% AOSD` collapse, **but after plugging in a USB-C® DisplayPort™ hub/monitor once and unplugging it, `APSS` and `DDR` dropped to `0.0%` (`0.000 s` over `45.0 s`) until reboot**.
   - **Root cause in mainline `drivers/gpu/drm/msm/dp/dp_display.c`:** `msm_dp_hpd_unplug_handle()` only called `msm_dp_display_host_phy_exit()` when `sink_count == 0` (still `1` on physical cable removal), and `msm_dp_bridge_detect()` leaked `+1` `pm_runtime` reference on every poll while plugged. With `upstream-03`, `ae90000.displayport-controller` drops to `suspended (0)` on unplug and the very next `27.6 s` lid-close cycle immediately restored **`100.0% APSS` (`27.57 s`) & `95.4% DDR` (`26.32 s`) deep sleep**.
4. **Mainline USB-C® DisplayPort™ hub wake & USB 3.0 fallback bugs (`upstream-04`, `upstream-05`):**
   - Sleeping DP Alt-Mode hub branch controllers require a `DP_SET_POWER_D0` retry before `drm_dp_read_dpcd_caps()` (`upstream-04`).
   - Mainline `phy-qcom-qmp-combo.c` silently discarded `typec_mux_set()` mode switches arriving while `dp_powered_on` was still true during teardown or while `init_count == 0`, causing USB 3.0 devices behind hubs (e.g. Gigabit Ethernet) to drop to USB 2.0 (`480 Mbit/s` instead of `5000 Mbit/s`) (`upstream-05`).
5. **Hexagon™ HTP NPU bring-up & `s2idle` power drain (`~1.27 W` vs `~0.44 W` – `npu-zero-watt-standby/`):**
   - Out of the box on Vanilla Fedora®, the NPU is inactive (`linux-firmware` lacks the board-signed `qccdsp8380.mbn` / `cdsp_dtbs.elf` / `cdspr.jsn` files, `/usr/lib/dsp/cdsp/fastrpc_shell_unsigned_3` is absent, and `rpmhpd.c` clamps `&nsp` without Shawn Guo's NSP patch + `CONFIG_SM_VIDEOCC_8550=y`).
   - Once operational, mainline `drivers/misc/fastrpc.c` lacks `.suspend`, so any open QNN / FastRPC session freezes across `s2idle` at `0.0%` CDSP sleep (`~1.27 W`). Empirically measured on `/sys/kernel/debug/qcom_stats/cdsp`, CDSP also requires **`~0.85 s`** after `/dev/fastrpc-cdsp` closes to drop its DCVS vote before userspace freezes, and `libcdsprpc.so` / `libQnnHtp.so` omit `O_CLOEXEC`. Our Python & Rust `systemd-logind` hooks achieve **`100.0%` CDSP deep sleep (`0 mWh` overhead)**.
6. **Qualcomm® FastConnect™ 7800 (`WCN7850` / `ath12k_wifi7`) post-standby `Zone DMA` (`order: 9` / `2 MiB`) exhaustion after long uptime:**
   - After multi-hour desktop/browser uptime, waking from `s2idle` can leave Wi-Fi® completely unable to scan SSIDs (`wiphy_resume returns -108`, `failed to set up tcl_comp ring (0) :-12`).
   - **Root cause:** On `suspend` / reconfig, mainline `ath12k` frees its four `2 MiB` (`order: 9`) physically contiguous `tcl_comp_ring` DMA buffers and re-allocates them during `dpm_resume()` (`ath12k_dp_srng_setup()`). Because the PM core sets `PF_MEMALLOC_NOIO` during resume, `GFP_KERNEL` is downgraded to `GFP_NOIO | GFP_DMA` (`0xc01`), preventing synchronous filesystem pagecache reclaim/compaction when `Zone DMA` (`< 4 GiB`) is fragmented.
   - **Solution included:** Hardware-deployed `Zone DMA` free-page reserve & proactive compaction (`system-configs/etc/sysctl.d/90-ath12k-zone-dma-reserve.conf`: `vm.min_free_kbytes = 131072`, `vm.compaction_proactiveness = 50`), non-blocking `systemd-suspend` pre-compaction & post-resume self-healing hook (`ath12k-dma-resume-guard` + `92-ath12k-dma-resume-guard.conf`), plus an upstream-oriented kernel RFC patch (`patches/rfc-ath12k-retain-high-order-srng-dma-across-resume.patch`) that retains `>= 512 KiB` SRNG DMA rings across suspend/resume.
7. **Qualcomm® AudioReach™ (`q6apm-dai` / `snd-x1e80100`) & MIPI® SoundWire® (`qcom-soundwire` / 4× `WSA884x`) `~5.26 W` `s2idle` thermal drain when suspending within ~8 s of audio or HDMI®/DisplayPort™ unplug:**
   - Closing the lid right after unplugging an external HDMI®/DisplayPort™ monitor (as WirePlumber reroutes default audio to the 4× `WSA884x` internal speakers), or within ~8 s of media playback / a notification sound (`5 s` WirePlumber PCM hold + `3 s` `qcom-soundwire` runtime-PM autosuspend), caused a measured **`5,257 mW` (`5.26 W`, `-29.34 Wh` over `5 h 35 min`)** lid-closed battery drain with **`0.0%` `ADSP` sleep** and **`0.0%` SoC collapse (`APSS`, `DDR`, `CXSD`, `AOSD` all at `0.0 s`)**, heating the laptop inside an enclosed backpack.
   - **Root cause in mainline Linux® 7.4:** `systemd-sleep` freezes `user.slice` (`pipewire`/`wireplumber`) before the `5 s` PCM hold expires, while `snd-x1e80100` omits `.pm = &snd_soc_pm_ops` (and inherits `ignore_suspend = 1` on all DPCM links from `qcom_snd_parse_of()`), `q6apm_dai_trigger()` treats `SNDRV_PCM_TRIGGER_SUSPEND` as a no-op, `x1e80100_be_ops` leaves SoundWire® streams prepared across suspend, and `qcom-soundwire` / `wsa884x` / `wcd938x-sdw` / `lpass-*-macro` lack `SYSTEM_SLEEP_PM_OPS(pm_runtime_force_suspend, pm_runtime_force_resume)`.
   - **Solution included:** Non-blocking pre-freeze `systemd-suspend` hook (`system-configs/usr/local/libexec/x1e80100-audioreach-standby-guard` + `88-x1e80100-audioreach-standby-guard.conf`) that waits for freshly unplugged external DRM outputs to disable, switches active `alsa_card.*` profiles to `off`, lowers SoundWire® autosuspend to `50 ms` until `open_pcms == 0` and `ADSP` enters sleep (`~92–650 ms`), and restores `HiFi` + `3000 ms` on resume — paired with a compile-verified companion kernel RFC patch (`patches/rfc-asoc-qcom-x1e80100-audioreach-soundwire-s2idle-suspend.patch`).

---

## Three-Stage Comparison Table

| Subsystem | Unmodified Vanilla Fedora® (`kernel-7.4.0-59`, EL1) | Base Sleep + Unpatched USB4® RFC / Without `upstream-01..07` | Full Repository Applied (`Linux 7.4` + EC + Hooks) |
|---|---|---|---|
| **Lid-closed `s2idle` (no monitor history)** | **`0%` SoC deep sleep (`~1.26 W` when blocked)** (no EL1 Gunyah timer deadline; no EC handshake) | Base timer+EC measured **`440.8 mW` (`~0.44 W`) over `3 h 13 min`**, **but unpatched USB4® RFC drops `AOSD/CXSD/DDR` back to `0%` or hangs `39 s` in `noirq`** | **`0.13 s` suspend · `~0.44 W` (`~0.75%/h`)** (`99.9% APSS`, `95.4% DDR` over `3 h 13 min`; **`~0.82 W`** over `5 h 49 min` with USB4® active) |
| **USB-C® DisplayPort™ Alt-Mode & Unplug** | Sleeping hubs stay blank; USB 3.0 drops to USB 2.0 (`480M`); DP PHY + `pm_runtime` leak on unplug | **A/B measured:** pre-monitor control collapsed `APSS/DDR`, **after unplugging a USB-C® monitor `APSS/DDR` dropped to `0.0%` (`0 s / 45 s`) until reboot** | Instant external monitor wake, **`5000 Mbit/s` USB 3.0**, **`100.0% APSS` (`27.57 s / 27.58 s`) & `95.4% DDR` restored on unplug** |
| **USB4® Host Router** | Not present in mainline 7.4 (`drivers/thunderbolt/qcom.c` absent) | USB4® active, but logs `ring 0 rx overflow` on boot and blocks SoC deep sleep | **USB4® active, `0` Ring-0 overflows, `AOSD/CXSD/DDR/APSS` collapse restored** |
| **Hexagon™ V73 NPU (45 TOPS)** | **Inactive** (missing board firmware, `/usr/lib/dsp/cdsp` runtime, `&nsp` `rpmhpd` fix & `uaccess` rule) | Once brought up: open NPU session holds CDSP at **`0.0%` sleep (`~1.27 W` drain)** across `s2idle` | **Full NPU acceleration awake + `100.0%` CDSP deep sleep (`0 mWh` overhead)** via `systemd-logind` delay hook |
| **Firmware TPM2 (`/dev/tpmrm0`)** | Not present in mainline 7.4 (manual LUKS2 passphrase on every boot) | Provided by `tpm_qcom_spss` series (Antheas Kapenekakis) | **`~40 s` total boot** with automatic **LUKS2 TPM2 measured-boot unlock** |
| **Browser Fonts & Video Decode** | Font-edge corruption in Google Chrome™ on cursor hover (`freedreno`) | Same without Chrome flag | Crisp fonts (`--disable-gpu-rasterization`) + **Iris V4L2 hardware video decode** |
| **Audio & Wi-Fi® 7** | Missing early `reset_gpio` ordering; `alsactl` errors on RO `wcd938x` controls; **`~5.26 W` `s2idle` drain** if suspended within ~8 s of audio/HDMI® unplug (`ADSP = 0%`); post-`s2idle` `ath12k` `order:9 GFP_NOIO\|GFP_DMA` `-12`/`-108` Wi-Fi loss | `alsactl` errors without `upstream-07`; AudioReach™/SoundWire® `~5.26 W` hold & `Zone DMA` Wi-Fi® drop persist without guards/RFC patches | **4× WSA884x speakers + headset jack + 4-ch DMIC (`0` ALSA errors, `ADSP` quiesced before `s2idle`)** + **reliable post-standby Wi-Fi® 7** |

---

## Credits & Authorship (Strict Separation of Original Fixes vs. Bundled Work)

### A. Original Work Developed in This Repository
1. **Six standalone Mainline Linux® 7.4 bugfixes (`patches/upstream-highlights/upstream-02` .. `upstream-07`):**
   Apply directly with zero fuzz and zero line offset (`patch -F 0 -p1`) to unmodified mainline Linux® `7.4`:
   - `upstream-02-thunderbolt-nhi-clear-stale-ring0-overflow.patch` (`drivers/thunderbolt/nhi.c`)
   - `upstream-03-drm-msm-dp-hot-unplug-phy-and-rpm-leak.patch` (`drivers/gpu/drm/msm/dp/dp_display.c`)
   - `upstream-04-drm-msm-dp-panel-dpcd-d0-wake-retry.patch` (`drivers/gpu/drm/msm/dp/dp_panel.c`)
   - `upstream-05-phy-qcom-qmp-combo-retain-delayed-mux-mode.patch` (`drivers/phy/qualcomm/phy-qcom-qmp-combo.c`)
   - `upstream-06-usb-dwc3-qcom-track-wakeup-irq-state.patch` (`drivers/usb/dwc3/dwc3-qcom.c`)
   - `upstream-07-asoc-wcd938x-readonly-volatile-mbhc-controls.patch` (`sound/soc/codecs/wcd938x.c`)
2. **Qualcomm® USB4® `s2idle` XO/OPP release & PM fix (`patches/upstream-highlights/upstream-01`):**
   Layered on top of Qualcomm's USB4® RFC driver (`drivers/thunderbolt/qcom.c`) to release `19.2 MHz bi_tcxo` mux clocks & DDR/CX OPP votes in `QCUSB4_ASLEEP`, add `qcom_usb4_pm_ops`, and switch supplier links to `DL_FLAG_STATELESS`. *(Total: **7 standalone highlight patches** in `patches/upstream-highlights/`.)*
3. **`NM14QX4` Embedded Controller `s2idle` driver (`ec-driver/nm14_ec.c`, `nm14_pm.h`):**
   > **BIOS Version Note:** By design, `nm14_ec.c` checks `DMI_BOARD_NAME == "NM14QX4"` **and** `DMI_BIOS_VERSION == "1.03"` (plus I2C register `0x0e` firmware signature `03 00 00 01`) before binding, as a safety guard against untested EC firmware revisions.
4. **0-Watt Hexagon™ NPU `s2idle` reference hooks (`npu-zero-watt-standby/`):**
   Python (`asyncio` + `Gio` D-Bus) and Rust (`tokio` + ONNX Runtime QNN EP) `systemd-logind` sleep-delay inhibitor modules implementing the `0.85 s` post-close CDSP DCVS cooldown, `os.closerange(3, 4096)` child FD cleanup, and per-inference `burst` -> `extreme_power_saver` voting.

### B. Bundled Upstream / Out-of-Tree Series by Other Authors (`patches/full-against-fedora-7.4.0-59/`)
To let users build one complete daily-driver kernel from a clean Fedora® `kernel-7.4.0-59` source tree, the 9-patch series integrates the following work by upstream and community developers (also credited in each `.patch` header):
- **Konrad Dybcio & Wesley Cheng (*Qualcomm Technologies, Inc.*), Val Packett & Jim Martin:**
  `[RFC DNM PATCH 00/15] Qualcomm USB4 host router` ([lore.kernel.org](https://lore.kernel.org/linux-arm-msm/?q=Qualcomm+USB4+host+router)), `phy: qualcomm: qmp-combo: Add USB4/TBT3 configuration data for Hamoa`, `usb: dwc3: USB4 tunnel detection` (v4), and Hamoa USB4 DT/PCIe/mux integration from [`valpackett/linux-qclaptops` (`uwu-next`)](https://github.com/valpackett/linux-qclaptops) (`01-dts`, `02-usb4`, `04-usb-typec`).
- **`linux-omarchy-aarch64` Contributors, Nicola Nicodemo & Stewings:**
  Gunyah EL1 virtual-timer idle wake deadline (`arm_arch_timer.c`), `pmdomain` `system-state` CL5 runtime skip, `pinctrl-x1e80100` `wakeirq_dual_edge_errata`, Adreno GMU component handling, and AudioReach DSP adjustments adapted from [`omacom/omarchy-pkgs` (`linux-omarchy-aarch64`)](https://github.com/omacom/omarchy-pkgs/tree/76b1f324a1d347eab44b507808c530d855738950/pkgbuilds/linux-omarchy-aarch64) (`03-drm`, `07-asoc`, `09-pmdomain`), alongside the EL1 timer deadline findings documented by **Nicola Nicodemo** and **Stewings** on Snapdragon® X laptops.
- **Shawn Guo:**
  `pmdomain: qcom: rpmhpd` `&nsp` active/sleep corner split before `sync_state` ([LKML](https://lkml.iu.edu/2612.1/14922.html)) (`09-pmdomain`).
- **Antheas Kapenekakis (`<lkml@antheas.dev>`):**
  Qualcomm® SPSS GLINK, NVM & Firmware-TPM2 (`tpm_qcom_spss`, `qcom_glink_spss`, `qcom_spss_nvm`) from the [Anatase Linux kernel tree](https://github.com/antheas/linux) (`05-tpm`).
- **Radxa `qcom-va-driver` & Qualcomm Iris Contributors:**
  `qcom_iris` HFI Gen2 / V4L2 extensions adapted from [`radxa-pkg/qcom-va-driver`](https://github.com/radxa-pkg/qcom-va-driver) (`06-media`).
- **LKML `ps883x`, `drm/msm/dp` & `ath12k` Contributors:**
  Parade `ps883x` VDDIO/cleanup fixes (Ramon Jesus Miranda, Liviu Nicoara, OldSchoolSolutions in `04-usb-typec`), `msm/dp` AUX fallback & link bandwidth tracking (`03-drm`), and `ath12k` WCN7850 regulatory country restore ([lore](https://lore-kernel.gnuweeb.org/linux-wireless/df37460e-f8ba-4e11-b412-4aa8b17cd32e%40oss.qualcomm.com/T/) in `08-wifi`).
- **TUXEDO Computers & Linaro:**
  Mainline `x1e80100-medion-sprchrgd-14-s1.dts` (`NM14QX4` / `TXEM14QX4NM`) and `Elite-14` ALSA UCM2 base profiles (`01-dts`, `system-configs/`).

---

## Quickstart: Firmware Extraction, Kernel Build, Installation & Boot

> **Important – UEFI Secure Boot, BitLocker® & TPM2:** A self-compiled kernel is unsigned by default and will not boot while UEFI Secure Boot is enforcing. Either **disable Secure Boot** in UEFI setup or **sign `/boot/vmlinuz-$KREL` yourself** with an enrolled Machine Owner Key (`MOK` / `sbsign`). **Before changing Secure Boot settings**, always back up your **Microsoft® BitLocker® recovery key** (if dual-booting Windows®) and keep your **LUKS2 passphrase** handy, because toggling Secure Boot changes TPM2 `PCR 7` and invalidates existing TPM auto-unlock bindings.

### 1. Extract Board Firmware & Hexagon™ CDSP Runtime Locally
`scripts/extract-firmware-from-windows.sh` extracts **both** the 12 board-signed kernel firmware files (`/usr/lib/firmware/qcom/x1e80100/Medion/sprchrgd-14-s1/`) **and** the 5 FastRPC CDSP shell / Hexagon™ C++ runtime files (`fastrpc_shell_3`, `fastrpc_shell_unsigned_3`, `libc++.so.1`, `libc++abi.so.1`, `version.so` into `/usr/lib/dsp/cdsp/`) from your mounted Windows® partition (or an unpacked official MEDION® Windows driver archive):

```bash
sudo bash scripts/extract-firmware-from-windows.sh
```

### 2. Patch & Build Linux® 7.4 + `nm14_ec.ko`
```bash
# Unpack clean Fedora kernel-7.4.0-59 source, then apply all 9 patches and compile:
bash scripts/apply-and-build-kernel.sh /path/to/linux-7.4 ./build-nm14qx4
```

### 3. Install Kernel, DTB, Initramfs & Boot Entry (Keeping Stock Fedora® Kernel as Fallback)
```bash
KREL="$(make -s -C /path/to/linux-7.4 O="$PWD/build-nm14qx4" ARCH=arm64 kernelrelease)"

# Install modules + NM14QX4 EC standby module + non-blocking systemd-suspend hooks & lid guard:
sudo make -C /path/to/linux-7.4 O="$PWD/build-nm14qx4" ARCH=arm64 modules_install
sudo install -Dm644 ec-driver/nm14_ec.ko "/usr/local/lib/medion-ec/$KREL/nm14_ec.ko"
sudo mkdir -p /var/lib/medion-sleep
sudo install -Dm755 system-configs/usr/local/bin/nm14qx4-ec-standby /usr/local/bin/nm14qx4-ec-standby
sudo install -Dm755 system-configs/usr/local/bin/nm14qx4-sleep-report /usr/local/bin/nm14qx4-sleep-report
sudo install -Dm755 system-configs/usr/local/libexec/nm14qx4-wake-sources /usr/local/libexec/nm14qx4-wake-sources
sudo install -Dm755 system-configs/usr/local/libexec/nm14qx4-lid-guard /usr/local/libexec/nm14qx4-lid-guard
sudo install -Dm644 system-configs/etc/systemd/system/nm14qx4-lid-guard.service /etc/systemd/system/nm14qx4-lid-guard.service
sudo install -Dm644 system-configs/etc/systemd/sleep.conf.d/91-s2idle.conf /etc/systemd/sleep.conf.d/91-s2idle.conf
sudo install -Dm755 system-configs/usr/local/libexec/x1e80100-audioreach-standby-guard \
    /usr/local/libexec/x1e80100-audioreach-standby-guard
sudo install -Dm644 system-configs/etc/systemd/system/systemd-suspend.service.d/88-x1e80100-audioreach-standby-guard.conf \
    /etc/systemd/system/systemd-suspend.service.d/88-x1e80100-audioreach-standby-guard.conf
sudo install -Dm644 system-configs/etc/systemd/system/systemd-suspend.service.d/90-nm14qx4-suspend.conf \
    /etc/systemd/system/systemd-suspend.service.d/90-nm14qx4-suspend.conf
sudo install -Dm644 system-configs/etc/sysctl.d/90-ath12k-zone-dma-reserve.conf \
    /etc/sysctl.d/90-ath12k-zone-dma-reserve.conf
sudo install -Dm755 system-configs/usr/local/libexec/ath12k-dma-resume-guard \
    /usr/local/libexec/ath12k-dma-resume-guard
sudo install -Dm644 system-configs/etc/systemd/system/systemd-suspend.service.d/92-ath12k-dma-resume-guard.conf \
    /etc/systemd/system/systemd-suspend.service.d/92-ath12k-dma-resume-guard.conf
sudo sysctl --system
sudo systemctl daemon-reload
sudo systemctl enable --now nm14qx4-lid-guard.service

# Install kernel Image, DTB, and generate initramfs (including early reset_gpio for audio):
sudo install -Dm644 "build-nm14qx4/arch/arm64/boot/Image" "/boot/vmlinuz-$KREL"
sudo install -Dm644 "build-nm14qx4/arch/arm64/boot/dts/qcom/x1e80100-medion-sprchrgd-14-s1.dtb" \
    "/boot/dtb-$KREL/qcom/x1e80100-medion-sprchrgd-14-s1.dtb"
sudo dracut --force --add-drivers "reset_gpio" "/boot/initramfs-$KREL.img" "$KREL"

# Register BLS boot entry and append DTB inside a root shell (/boot/loader/entries is root-only on Fedora):
sudo grubby --add-kernel="/boot/vmlinuz-$KREL" \
    --initrd="/boot/initramfs-$KREL.img" \
    --title="Fedora Linux ($KREL - NM14QX4)" \
    --copy-default
sudo KREL="$KREL" sh -c 'for f in /boot/loader/entries/*-"$KREL".conf; do
  grep -q "^devicetree " "$f" || echo "devicetree /dtb-$KREL/qcom/x1e80100-medion-sprchrgd-14-s1.dtb" >> "$f"
done'
sudo grubby --info="/boot/vmlinuz-$KREL"
```

### 4. Userspace Audio, `udev` & Chrome Font Fix
```bash
sudo cp -r --no-preserve=ownership system-configs/usr/share/alsa/ucm2/* /usr/share/alsa/ucm2/
sudo install -Dm644 system-configs/etc/wireplumber/wireplumber.conf.d/91-x1e80100-dmic.conf \
    /etc/wireplumber/wireplumber.conf.d/91-x1e80100-dmic.conf
sudo install -Dm644 system-configs/etc/udev/rules.d/70-qualcomm-cdsp.rules \
    /etc/udev/rules.d/70-qualcomm-cdsp.rules
install -Dm644 system-configs/etc/chrome-flags-adreno.conf ~/.config/chrome-flags.conf
```

### 5. Reproducible Hexagon™ V73 NPU Userspace Setup (QAIRT QNN HTP)
After Step 1 populated `/usr/lib/dsp/cdsp/` (`fastrpc_shell_unsigned_3`, `libc++.so.1`, `libc++abi.so.1`) and Step 4 installed `70-qualcomm-cdsp.rules`:
1. Install Fedora's open-source FastRPC host library: `sudo dnf install fastrpc` (provides `/usr/lib64/libcdsprpc.so.1`).
2. Download and unpack the free **Qualcomm® AI Engine Direct (QAIRT) Community SDK** (tested with `v2.48.0.260626` Linux archive from Qualcomm Software Center) into e.g. `/opt/qairt`.
3. Link QAIRT's host directory to Fedora's system `libcdsprpc.so.1` and export the unsigned-PD DSP path:
   ```bash
   ln -sf /usr/lib64/libcdsprpc.so.1 /opt/qairt/lib/aarch64-oe-linux-gcc11.2/libcdsprpc.so
   export LD_LIBRARY_PATH="/opt/qairt/lib/aarch64-oe-linux-gcc11.2"
   export ADSP_LIBRARY_PATH="/opt/qairt/lib/hexagon-v73/unsigned;$LD_LIBRARY_PATH;/usr/lib/dsp/cdsp"
   export DSP_LIBRARY_PATH="$ADSP_LIBRARY_PATH"
   /opt/qairt/bin/aarch64-oe-linux-gcc11.2/qnn-platform-validator --backend dsp --testBackend
   ```
4. Integrate `npu-zero-watt-standby/hexagon_standby_hook.py` (or `rust_ort_qnn_standby_reference.rs`) into long-running NPU daemons so `s2idle` achieves `100.0%` CDSP deep sleep.

---

## License

- Kernel patches (`patches/`) and Embedded Controller driver (`ec-driver/`): **GPL-2.0-only** (see [LICENSE](./LICENSE)), preserving all upstream authors' copyrights.
- Userspace helper scripts, NPU standby reference hooks (`npu-zero-watt-standby/`), and documentation: **MIT** (see [LICENSE-MIT](./LICENSE-MIT)) or **GPL-2.0-or-later**.

---

## Trademarks & Legal Disclaimer

All product names, trademarks™, and registered® trademarks (`MEDION®`, `Lenovo®`, `Qualcomm®`, `Snapdragon®`, `Adreno™`, `Hexagon™`, `Oryon™`, `AudioReach™`, `FastConnect™`, `MIPI®`, `SoundWire®`, `Linux®`, `Fedora®`, `Red Hat®`, `Microsoft®`, `Windows®`, `Arm®`, `USB4®`, `USB Type-C®`, `DisplayPort™`, `Thunderbolt™`, `HDMI®`, `Wi-Fi®`, `Google Chrome™`, etc.) belong to their respective owners and are used strictly for nominative compatibility identification. Independent project, not affiliated with or endorsed by any trademark owner. Provided **"AS IS"** without warranty of any kind — see [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md).
