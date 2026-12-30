# MEDION® SPRCHRGD 14 S1 Elite (`NM14QX4`) – Technische Dokumentation der Linux®-7.4-Patches, Credits & Messwerte

> **Marken- & Unabhängigkeitshinweis:** Dies ist eine unabhängige technische Community-Dokumentation. Sie steht in keiner Verbindung zu der MEDION AG, Lenovo®, Qualcomm Technologies, Inc., Red Hat®, Microsoft®, TUXEDO Computers oder anderen Markeninhabern. Alle genannten Marken (`®` / `™`) gehören ihren jeweiligen Inhabern (siehe [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md)). Die Nutzung erfolgt auf eigene Gefahr („AS IS“).

**Zielhardware:** MEDION® SPRCHRGD 14 S1 Elite (ODM-Mainboard `NM14QX4`, **BIOS `1.03`**, Qualcomm® Snapdragon® X Elite `X1E80100` / `X1E78100`, 12× Qualcomm® Oryon™ ARM64-Kerne, Qualcomm® Adreno™ X1-85 GPU, Qualcomm® Hexagon™ V73 HTP 45-TOPS NPU, Parade PS8830 USB4®/DisplayPort™-Retimer, Qualcomm® FastConnect™ 7800 / WCN7850 Wi-Fi® 7)  
**Kernel-Basis:** Linux® `7.4` (`aarch64`, getestet auf Basis von Fedora® Rawhide `kernel-7.4.0-59`)

---

## 1. Dreistufiger Vergleich: Unverändertes Vanilla Fedora® vs. Basis-Standby ohne unsere Fixes vs. Vollständiger Stand

Auf einem EL1-System unter Qualcomms Hypervisor **Gunyah** erreicht Vanilla Linux® 7.4 ohne virtuelle Timer-Aufweckfrist (`arm_arch_timer.c` in Patch `09`) und ohne EC-Handshake (`nm14_ec.ko`) noch keinen SoC-Tiefschlaf (bei blockiertem Tiefschlaf `APSS/DDR/CXSD/AOSD = 0 %` wurden über `1 h 24 min` **`1.264,6 mW` / `~1,26 W`** gemessen; vollständige Rohdaten in [measurements/s2idle-qcom-stats-measurements.md](./measurements/s2idle-qcom-stats-measurements.md)):

| Bereich | Stufe 1: Unverändertes Vanilla Fedora® (`kernel-7.4.0-59`, EL1) | Stufe 2: Basis-Timer/EC aktiv + unmodifizierter USB4®-RFC (ohne `upstream-01..07`) | Stufe 3: Vollständiges Repository (`Linux 7.4` + `upstream-01..07` + EC + Hooks) |
|---|---|---|---|
| **Zugeklappter Standby (`s2idle`, ohne Monitor-Historie)** | **`0 %` SoC-Tiefschlaf (`~1,26 W` bei `0 %` Collapse)** (keine EL1-Timer-Deadline; kein EC-Handshake) | Mit Timer+EC im `3 h 13 min`-Lauf **`440,8 mW` (`~0,44 W`)**, **aber unmodifizierter USB4®-RFC drückt `AOSD/CXSD/DDR` auf `0 %` oder hängt `39 s` in `noirq`** | **`0,13 s` Einschlafen · `~0,44 W` (`~0,75 %/h`)** (`99,9 % APSS`, `95,4 % DDR` über `3 h 13 min`; **`~0,82 W`** über `5 h 49 min` mit aktivem USB4®) |
| **USB-C® DisplayPort™ Alt-Mode & Abziehen (`msm/dp` + `qmp-combo`)** | Schlafende Hubs bleiben dunkel; USB 3.0 fällt auf USB 2.0 (`480 Mbit/s`); DP-PHY- & `pm_runtime`-Leck im Mainline-Code | **Per A/B-Hardwaretest belegt:** Nach einmaligem Abziehen eines USB-C®-Monitors fielen `APSS` & `DDR` auf **`0,0 %` (`0 s / 45 s`)** bis zum Reboot | Sofortiges Monitor-Aufwachen, **`5000 Mbit/s` USB 3.0 SuperSpeed**, direkt nach Abziehen wieder **`100,0 % APSS` (`27,57 s / 27,58 s`) & `95,4 % DDR`** |
| **USB4®-Host-Router (`drivers/thunderbolt/qcom.c`)** | In Mainline Linux® 7.4 noch **nicht enthalten** (USB4® inaktiv) | USB4® aktiv, aber Boot-Fehler `ring 0 rx overflow` und Standby-Blockade | **USB4® aktiv, `0` Ring-0-Overflows, `AOSD/CXSD/DDR/APSS`-Collapse aktiv** |
| **Qualcomm® Hexagon™ V73 NPU (45 TOPS)** | **Komplett inaktiv** (Board-Firmware, `/usr/lib/dsp/cdsp`-Shell, Shawn Guos `&nsp`-Fix & `uaccess`-Regel fehlen) | Nach Inbetriebnahme: offene KI-Sitzung hält `CDSP` über `s2idle` bei **`0,0 %` Schlaf (`~1,27 W`)** | **Volle 45-TOPS-NPU im Betrieb + `100,0 %` CDSP-Tiefschlaf (`0 mWh` Mehrverbrauch)** über `systemd-logind`-Delay-Hook |
| **Firmware-TPM2 (`/dev/tpmrm0`)** | In Mainline Linux® 7.4 noch **nicht enthalten** (manuelle LUKS2-Passworteingabe) | Durch `tpm_qcom_spss` (Antheas Kapenekakis) bereitgestellt | **`~40 s` Gesamtstart** mit automatischer **TPM2-Measured-Boot-Entsperrung** |
| **Browser & Video** | Schriftartefakte in Google Chrome™ bei Mausbewegung (`freedreno`) | Gleich ohne Chrome-Flag | **Artefaktfreie Schrift** (`--disable-gpu-rasterization`) + **Iris V4L2-Hardware-Videodekoder** |
| **Audio & Wi-Fi® 7** | Fehlende frühe `reset_gpio`-Ladereihenfolge; `alsactl`-Fehler bei `wcd938x`; **`5,26 W` `s2idle`-Verbrauch** bei Einschlafen `< 8 s` nach Audio-/HDMI®-Wechsel (`ADSP = 0 %`); `ath12k` `Zone DMA` `-12`/`-108` nach Langzeitbetrieb | `alsactl`-Fehler ohne `upstream-07`; AudioReach™/SoundWire®-`5,26 W`-Blockade & `Zone DMA`-WLAN-Ausfall bestehen ohne Guards/RFC-Patches fort | **4× WSA884x-Lautsprecher + Klinke + 4-Kanal-DMIC (`0` ALSA-Fehler, `ADSP` vor `s2idle` geparkt)** + stabiles **Wi-Fi® 7** |

---

## 2. Vollständige Credits & Urheberschaft (Patches `01` bis `09` + eigene Module)

### A. Eigene Arbeiten in diesem Repository
1. **7 eigenständige Highlight-Patches (`patches/upstream-highlights/upstream-01` .. `upstream-07`):**
   - **6 direkte Mainline-Linux®-7.4-Patches (`upstream-02` .. `upstream-07`):** ohne Versatz/Fuzz (`patch -F 0 -p1`) direkt auf unverändertes Linux® `7.4` anwendbar.
   - **1 USB4®-`s2idle`-Tiefschlaf-Patch (`upstream-01`):** aufsetzend auf Qualcomms USB4®-RFC-Treiber (`drivers/thunderbolt/qcom.c`).
2. **`NM14QX4` Embedded-Controller-Standby-Treiber (`ec-driver/nm14_ec.c`, `nm14_pm.h`):**
   Prüft vor dem Binden gezielt auf `DMI_BOARD_NAME == "NM14QX4"` **und `DMI_BIOS_VERSION == "1.03"`** (sowie Register `0x0e == 03 00 00 01`), um ungetestete BIOS-/EC-Versionen auszuschließen.
3. **0-Watt-Hexagon™-NPU-Standby-Hooks (`npu-zero-watt-standby/`):**
   Python- und Rust-Referenzmodule für `systemd-logind` (`Inhibit("sleep", ..., "delay")` + `0,85 s` CDSP-DCVS-Cooldown + `os.closerange(3, 4096)`).

### B. Integrierte Upstream- und Community-Arbeiten in `patches/full-against-fedora-7.4.0-59/`
Jeder der 9 Themen-Patches weist seine Upstream-Quellen auch direkt im Datei-Header aus:
- **Patches `01`, `02`, `04` (USB4®-Host-Router, Hamoa QMP-Combo-USB4-Tabellen, DWC3-Tunnel, PS883x & DT):**
  - **Konrad Dybcio & Wesley Cheng (*Qualcomm Technologies, Inc.*):** `[RFC DNM PATCH 00/15] Qualcomm USB4 host router` ([lore](https://lore.kernel.org/linux-arm-msm/?q=Qualcomm+USB4+host+router)), `phy: qualcomm: qmp-combo: Add USB4/TBT3 configuration data for Hamoa` sowie `usb: dwc3: USB4 tunnel detection` (v4).
  - **Val Packett & Jim Martin:** Hamoa USB4-DT/PCIe/Mux-Integration aus [`valpackett/linux-qclaptops` (`uwu-next`)](https://github.com/valpackett/linux-qclaptops).
  - **Ramon Jesus Miranda, Liviu Nicoara & OldSchoolSolutions:** Parade-`ps883x`-VDDIO- und Probe-Cleanup-Patches auf `linux-usb`.
  - **TUXEDO Computers & Linaro:** Mainline-`x1e80100-medion-sprchrgd-14-s1.dts` (`NM14QX4`) & UCM2-Grundlage.
  - *Ergänzt um unsere eigenen Fixes `upstream-01`, `upstream-02`, `upstream-05` und `upstream-06`.*
- **Patch `03` (`drm/msm/dp` & Adreno™):**
  - Adreno-GMU-Komponenten-/Device-Link-Anpassungen aus [`omacom/omarchy-pkgs` (`linux-omarchy-aarch64`)](https://github.com/omacom/omarchy-pkgs/tree/76b1f324a1d347eab44b507808c530d855738950/pkgbuilds/linux-omarchy-aarch64) sowie LKML-`msm/dp`-AUX-/Bandbreiten-Patches, *ergänzt um unsere eigenen Fixes `upstream-03` und `upstream-04`*.
- **Patch `05` (Qualcomm® SPSS Firmware-TPM2):**
  - **Antheas Kapenekakis** (`<lkml@antheas.dev>`, [Anatase Linux](https://github.com/antheas/linux)) & The Linux Foundation.
- **Patch `06` (Qualcomm® Iris Hardware-Videodekoder):**
  - Angepasst an Linux® 7.4 aus dem Kernel-Patchset von **[Radxa `qcom-va-driver`](https://github.com/radxa-pkg/qcom-va-driver)** sowie Qualcomm Iris Upstream-Arbeiten.
- **Patch `07` (AudioReach & `wcd938x`):**
  - X1E80100-AudioReach-Anpassungen aus `linux-omarchy-aarch64`, *ergänzt um unseren Fix `upstream-07` (`wcd938x.c`)*.
- **Patch `08` (`ath12k` WCN7850):**
  - Angepasst nach dem Qualcomm-`ath12k`-Vorschlag zur Ländercode-Wiederherstellung auf `linux-wireless` ([lore](https://lore-kernel.gnuweeb.org/linux-wireless/df37460e-f8ba-4e11-b412-4aa8b17cd32e%40oss.qualcomm.com/T/)).
- **Patch `09` (`arm_arch_timer`, `pmdomain`, `rpmhpd`, `pinctrl`, `core.c`):**
  - Gunyah-EL1-Timer-Deadline (`arm_arch_timer.c`), `pmdomain` `system-state` CL5 und `pinctrl-x1e80100` `wakeirq_dual_edge_errata` aus `linux-omarchy-aarch64` (Patches `2170–2174`, `2180`; verwandt mit den EL1-Timer-Analysen von **Nicola Nicodemo** und **Stewings** auf Snapdragon®-X-Notebooks).
  - `rpmhpd.c` (`|| pd == &nsp` für die Hexagon™-NPU-Spannungsdomäne) von **Shawn Guo** ([LKML](https://lkml.iu.edu/2612.1/14922.html)).

---

## 3. Die 7 eigenen Highlight-Patches im technischen Detail (`patches/upstream-highlights/`)

1. **`upstream-01-thunderbolt-qcom-s2idle-xo-opp-release.patch`** (`drivers/thunderbolt/qcom.c`, `qcom.h` – *auf USB4®-RFC*): Gibt `19,2 MHz bi_tcxo`-Mux-Clocks und `5 GB/s` DDR- + `CX=256`-OPP-Votes in `qcusb4_enter_sleep()` frei (symmetrischer Restore in `qcusb4_power_up()`), ergänzt `qcom_usb4_pm_ops` (`0 ms` Weiter-Schlafen im `s2idle` statt 39 s `noirq`-Kaltstart) und nutzt `DL_FLAG_STATELESS`.
2. **`upstream-02-thunderbolt-nhi-clear-stale-ring0-overflow.patch`** (`drivers/thunderbolt/nhi.c` – *Mainline 7.4*): Quittiert vor `RING_VALID` gelatchte RX-/RX-Overflow-Statusbits via `REG_RING_INT_CLEAR` und initialisiert `nhi->lock` vor der IRQ-Freigabe.
3. **`upstream-03-drm-msm-dp-hot-unplug-phy-and-rpm-leak.patch`** (`drivers/gpu/drm/msm/dp/dp_display.c` – *Mainline 7.4*): Behebt das Überspringen von `msm_dp_display_host_phy_exit()` bei `sink_count != 0` beim physischen Abziehen des USB-C®-Kabels sowie das `pm_runtime`-Refcount-Leck in `msm_dp_bridge_detect()` (`1:1`-Tracking über `plugged_rpm`).
4. **`upstream-04-drm-msm-dp-panel-dpcd-d0-wake-retry.patch`** (`drivers/gpu/drm/msm/dp/dp_panel.c` – *Mainline 7.4*): Weckt schlafende USB-C®-DP-Hubs per `DP_SET_POWER_D0` + `50 ms` Settle beim DPCD-Read-Retry.
5. **`upstream-05-phy-qcom-qmp-combo-retain-delayed-mux-mode.patch`** (`drivers/phy/qualcomm/phy-qcom-qmp-combo.c` – *Mainline 7.4*): Speichert während `dp_powered_on == true` verzögerte Type-C-Mux-Wechsel in `pending_qmpphy_mode` zwischen (Anwendung in `qmp_combo_dp_exit()`) und übernimmt `new_mode` bei `init_count == 0` (`5000 Mbit/s` USB 3.0 statt Rückfall auf USB 2.0).
6. **`upstream-06-usb-dwc3-qcom-track-wakeup-irq-state.patch`** (`drivers/usb/dwc3/dwc3-qcom.c` – *Mainline 7.4*): Verfolgt `wakeup_irqs_enabled` über Runtime- und System-Suspend.
7. **`upstream-07-asoc-wcd938x-readonly-volatile-mbhc-controls.patch`** (`sound/soc/codecs/wcd938x.c` – *Mainline 7.4*): Deklariert `HPH Type` und `HPHL/HPHR Impedance` als `READ | VOLATILE`.

---

## 4. Reproduzierbare Hexagon™-V73-NPU-Einrichtung & 0-Watt-Standby

1. **Firmware & DSP-Laufzeit lokal extrahieren:** `sudo bash scripts/extract-firmware-from-windows.sh` kopiert sowohl `qccdsp8380.mbn`, `cdsp_dtbs.elf`, `cdspr.jsn` nach `/usr/lib/firmware/qcom/x1e80100/Medion/sprchrgd-14-s1/` als auch die **5 CDSP-Laufzeitdateien (`fastrpc_shell_3`, `fastrpc_shell_unsigned_3`, `libc++.so.1`, `libc++abi.so.1`, `version.so`) nach `/usr/lib/dsp/cdsp/`** direkt aus der eingehängten Windows®-Partition (oder einem entpackten offiziellen MEDION®-Windows-Treiberarchiv).
2. **Kernel-Voraussetzungen:** `CONFIG_SM_VIDEOCC_8550=y` (in unserer Kernel-Config enthalten, nötig damit `17500000.rsc:power-controller` `state_synced = 1` erreicht) + Shawn Guos `&nsp`-Patch in `rpmhpd.c` (in Patch `09` enthalten) + `70-qualcomm-cdsp.rules` (`TAG+="uaccess"`).
3. **Host-Laufzeit (Fedora® `fastrpc` + Qualcomm® QAIRT Community SDK):**
   - `sudo dnf install fastrpc` installiert `/usr/lib64/libcdsprpc.so.1`.
   - Im entpackten kostenlosen **Qualcomm® AI Engine Direct (QAIRT) Community SDK** (getestet mit `v2.48.0.260626`) wird `lib/aarch64-oe-linux-gcc11.2/libcdsprpc.so` per Symlink auf `/usr/lib64/libcdsprpc.so.1` gelegt und `ADSP_LIBRARY_PATH` / `DSP_LIBRARY_PATH` auf `hexagon-v73/unsigned` + `/usr/lib/dsp/cdsp` gesetzt (exakte Befehle siehe [README.md](./README.md)).
4. **0-Watt-Standby (`npu-zero-watt-standby/`):** Da `drivers/misc/fastrpc.c` keinen `.suspend`-Callback hat, parken unsere Python- und Rust-Referenzmodule aktive NPU-Sitzungen über `systemd-logind`, warten die gemessenen `~0,85 s` CDSP-DCVS-Nachlaufzeit ab und schließen nicht-`O_CLOEXEC`-Deskriptoren in Kindprozessen via `os.closerange(3, 4096)` → **`100,0 %` CDSP-Deep-Sleep (`0 mWh` Zusatzverbrauch)**.

---

## 5. Wi-Fi® 7 (`WCN7850` / `ath12k_wifi7`) Post-Standby `Zone DMA`-Reserve & Selbstheilung

- **Fehlerbild im Langzeitbetrieb:** Nach mehrstündiger Nutzung (stark gefüllter Dateisystem-Pagecache) wacht das Notebook aus `s2idle` auf, findet jedoch keinerlei WLAN-Netze mehr (selbst mehrmaliges Aus-/Einschalten von WLAN im Desktop stellt die Funktion nicht wieder her).
- **Technische Ursache im Kernel (`drivers/net/wireless/ath/ath12k/dp.c`):**
  1. Beim Übergang in den Standby bzw. Firmware-Reinit gibt `ath12k_dp_srng_common_cleanup()` vier je **`2 MiB` (`order: 9`)** große, physisch zusammenhängende DMA-Ringpuffer (`tcl_comp_ring`) frei.
  2. Beim Aufwachen (`dpm_resume()` → `wiphy_resume()` → `ath12k_dp_srng_setup()`) erzwingt der Linux-PM-Core `PF_MEMALLOC_NOIO`, wodurch `dma_alloc_coherent(..., GFP_KERNEL)` auf **`GFP_NOIO | GFP_DMA` (`mode: 0xc01`)** eingeschränkt wird.
  3. Ist die `Zone DMA` (`< 4 GiB`) fragmentiert, scheitert die `order: 9`-Allokation unter `GFP_NOIO` mit `-ENOMEM` (`-12`), worauf `wiphy_resume` mit `-ESHUTDOWN` (`-108`, *„Hardware became unavailable upon resume"*) abbricht.
- **Zweistufige Lösung im Repository:**
  1. **Sofort wirksame Userspace-Reserve & Suspend-Guard (auf Hardware im Produktiveinsatz verifiziert):**
     - `system-configs/etc/sysctl.d/90-ath12k-zone-dma-reserve.conf` (`vm.min_free_kbytes = 131072`, `vm.compaction_proactiveness = 50`) hält zusammenhängende `2 MiB`-/ `4 MiB`-Blöcke in `Zone DMA` dauerhaft frei.
     - `system-configs/usr/local/libexec/ath12k-dma-resume-guard` + `92-ath12k-dma-resume-guard.conf` prüfen vor jedem `s2idle` `/proc/buddyinfo` (`Node 0, zone DMA`), kompaktieren bei Bedarf vorab den Speicher (solange I/O noch erlaubt ist) und heilen im Fehlerfall nach dem Aufwachen den Treiber automatisch per Modul-Reload bzw. PCI-Rebind.
  2. **Begleitender Kernel-RFC-Patch (`patches/rfc-ath12k-retain-high-order-srng-dma-across-resume.patch`):**
     - Behält einmal allozierte kohärente SRNG-DMA-Puffer `>= 512 KiB` über Suspend/Reinit hinweg bei (`memset(..., 0)` statt Neuallokation unter `GFP_NOIO`) und gibt sie erst beim Entladen des Treibers (`ath12k_dp_cmn_hw_group_unassign()`) frei (anwendbar mit `patch -F 0 -p1` auf Linux® 7.4).

---

## 6. Qualcomm® AudioReach™ & MIPI® SoundWire® (`snd-x1e80100` / `q6apm-dai` / `WSA884x`): `5,26 W`-Standby-Blockade nach Audio- oder HDMI®-/Monitor-Wechsel verhindern

- **Fehlerbild im Alltag (Rucksack-Heizfalle):** Wird das Notebook zugeklappt und unmittelbar danach (oder innerhalb von ~8 Sekunden nach einer Audioausgabe) ein externer HDMI®-/DisplayPort™-Monitor abgezogen, schaltet WirePlumber die Standard-Tonausgabe automatisch auf die vier internen `WSA884x`-Lautsprecher um, öffnet den ALSA-AudioReach™-Stream (`RUNNING`) für `5,0 s` (`session.suspend-timeout-seconds`) und hält danach den `qcom-soundwire`-Bus weitere `3,0 s` (`autosuspend_delay_ms = 3000`) wach. Tritt innerhalb dieses 8-Sekunden-Fensters `s2idle` ein, friert `systemd-sleep` den Userspace (`pipewire`/`wireplumber`) vor dem Schließen des PCM-Streams ein: Über einen gemessenen `5 h 35 min`-Lauf (`20.089,6 s`) im geschlossenen Rucksack blieb `ADSP` bei **`0,0 s` (`0,0 %` Schlaf)**, blockierte den gesamten SoC-Tiefschlaf (`APSS`, `DDR`, `CXSD`, `AOSD` jeweils **`0,0 s`**) und entlud den Akku mit **`5.257 mW` (`5,26 W`, `-29,34 Wh`)** unter spürbarer Erwärmung.
- **Vier Lücken in Mainline Linux® 7.4:**
  1. `sound/soc/qcom/x1e80100.c`: `snd_x1e80100_driver` registriert kein `.pm = &snd_soc_pm_ops` (anders als `sc7180.c` / `sc7280.c`) und übernimmt aus `qcom_snd_parse_of()` auf allen DPCM-Links `link->ignore_suspend = 1` (ursprünglich für Smartphone-Mobilfunktelefonate gedacht), sodass `snd_soc_suspend()` alle Streams überspringt.
  2. `sound/soc/qcom/qdsp6/q6apm-dai.c`: `q6apm_dai_trigger()` behandelt `SNDRV_PCM_TRIGGER_SUSPEND` als `break;`-No-Op, wodurch der AudioReach™-Graph auf dem ADSP im Zustand `Q6APM_STREAM_RUNNING` weiterläuft.
  3. `sound/soc/qcom/x1e80100.c`: `x1e80100_be_ops` implementiert keinen `.trigger`-Handler für `SNDRV_PCM_TRIGGER_SUSPEND`, um aktive SoundWire®-Streams per `hw_free` abzubauen.
  4. `drivers/soundwire/qcom.c`, `wsa884x.c`, `wcd938x-sdw.c` sowie `lpass-{wsa,rx,tx,va}-macro.c` definieren ausschließlich `RUNTIME_PM_OPS` ohne `SYSTEM_SLEEP_PM_OPS(pm_runtime_force_suspend, pm_runtime_force_resume)`, sodass `dpm_prepare()` laufende Autosuspend-Timer abbricht und die Bus-Takte aktiv lässt.
- **Zweistufige Lösung im Repository:**
  1. **Sofort wirksamer Userspace-Pre-Suspend-Guard (auf Hardware live verifiziert):**
     - `system-configs/usr/local/libexec/x1e80100-audioreach-standby-guard` + `88-x1e80100-audioreach-standby-guard.conf` (nicht-blockierend mit `-`-Präfix) laufen *vor* dem Einfrieren von `user.slice`, warten bei geschlossenem Deckel bis zu `3 s` auf das saubere DRM-Abschalten frisch abgezogener externer Monitore, senken `autosuspend_delay_ms` auf `50 ms`, schalten aktive `alsa_card.*`-Profile kurzzeitig auf `off` (bis `open_pcms == 0`, SoundWire® `suspended` und `qcom_stats/adsp` im Schlaf ist — gemessen `~92 ms` im Leerlauf bzw. `~649 ms` aus laufender Wiedergabe) und stellen beim Aufwachen `HiFi` sowie `3000 ms` wieder her.
  2. **Begleitender Kernel-RFC-Patch (`patches/rfc-asoc-qcom-x1e80100-audioreach-soundwire-s2idle-suspend.patch`):**
     - Behebt alle vier Kernel-Lücken in den 9 genannten Treiberdateien; mit `patch -F 0 -p1` und `make ARCH=arm64` (`0` Warnungen) gegen Mainline Linux® `7.4` verifiziert.

---

## 7. Lizenz, Markenhinweis & Haftungsausschluss

- Kernel-Patches (`patches/`) & `ec-driver/`: **GPL-2.0-only** ([LICENSE](./LICENSE)).
- Userspace-Skripte, NPU-Standby-Hooks & Dokumentation: **MIT** ([LICENSE-MIT](./LICENSE-MIT)) oder **GPL-2.0-or-later**.
- Markenhinweis & Haftungsausschluss („AS IS“ / ohne jede Gewährleistung): siehe [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md).
