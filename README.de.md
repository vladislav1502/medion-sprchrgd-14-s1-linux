# MEDION® SPRCHRGD 14 S1 Elite (`NM14QX4`) unter Linux® 7.4 – `~0,44 W` Tiefschlaf, USB-C®/USB4®-Fixes & 0-Watt Hexagon™-NPU

> 🇬🇧 **[English Version & Full Build Guide: README.md](./README.md)** · **[Hardware-Messprotokolle (`qcom_stats`): measurements/s2idle-qcom-stats-measurements.md](./measurements/s2idle-qcom-stats-measurements.md)** · **[Ausführliche technische Dokumentation: PATCHES-UND-PROBLEMLOESUNGEN.md](./PATCHES-UND-PROBLEMLOESUNGEN.md)**
>
> **Unabhängiges Open-Source-Community-Projekt:** Dieses Repository steht in **keinerlei** geschäftlicher Verbindung zu der MEDION AG, Lenovo®, Qualcomm Technologies, Inc., Red Hat®, Microsoft®, TUXEDO Computers oder anderen genannten Markeninhabern und wird von diesen weder unterstützt noch gesponsert (siehe [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md)).

Dieses Repository liefert auf echter Hardware durchgemessene **Linux®-7.4-Kernel-Bugfixes**, einen **Embedded-Controller-`s2idle`-Treiber**, **NPU-Energiespar-Hooks** sowie eine **vollständige 9-teilige Patch-Serie** für das **MEDION® SPRCHRGD 14 S1 Elite** (Mainboard `NM14QX4`, BIOS `1.03`, **Qualcomm® Snapdragon® X Elite** `X1E80100` / `X1E78100`) unter **Fedora® Linux (`aarch64`, Rawhide / `kernel-7.4.0-59`)**.

---

## Wie der `~0,44 W`-Tiefschlaf wirklich entsteht (und warum ein abgezogener USB-C®-Monitor ihn wieder zerstörte)

Auf einem Snapdragon®-X-Elite-Notebook, das unter Qualcomms Hypervisor **Gunyah auf EL1** startet, entsteht echter Tiefschlaf (`~0,44 W` / `~0,75 % Akku pro Stunde`) erst durch das Zusammenspiel mehrerer Bausteine:

1. **Basis-Tiefschlaf unter EL1/Gunyah fehlt in Vanilla Fedora® 7.4 (`~1,26 W` bei blockiertem SoC-Tiefschlaf, `0 %` SoC-Schlaf):**
   - Solange der SoC-Tiefschlaf blockiert ist (`APSS`, `CXSD`, `DDR`, `AOSD` bei `0 %`), verbraucht das Notebook zugeklappt gemessene **`1.264,6 mW` (`~1,26 W` über `1 h 24 min`)**. Auf einem unveränderten Fedora®-Kernel `7.4.0-59` schaltet der Gunyah-Hypervisor schlafende vCPUs ohne virtuelle Timer-Aufweckfrist (`arm_arch_timer.c` in Patch `09`, aus `linux-omarchy-aarch64` / dokumentiert von Nicola Nicodemo & Stewings) nicht ab und der I2C-Standby-Handshake zum Embedded Controller (`ec-driver/nm14_ec.c`) fehlt. Mit aktivem Basis-Stack + EC sank der Verbrauch im `3 h 13 min`-Akkulauf auf **`440,8 mW` (`~0,44 W`, `~0,75 % Akku/h`, `99,9 % APSS`, `95,4 % DDR`)**.
2. **USB4®-RFC-Treiber blockierte Quarz-Takt & DDR-Schlaf (`upstream-01`, `upstream-02`):**
   - Fügt man Qualcomms experimentellen `[RFC] Qualcomm USB4 host router`-Treiber (`drivers/thunderbolt/qcom.c`) hinzu, funktioniert zwar USB4®, aber der Router hält im Schlafzustand seinen `19,2 MHz bi_tcxo`-Takt und einen `5 GB/s`-DDR-OPP-Vote aktiv (`AOSD/CXSD/DDR` fallen wieder auf `0 %`), hängt beim Einschlafen bis zu **39 Sekunden** in `suspend_noirq` und meldet beim Start `ring 0 rx overflow`. Unsere Patches `upstream-01` und `upstream-02` beheben alle drei Probleme (`0,13 s` Einschlafen und aktiver `AOSD`/`CXSD`/`DDR`/`APSS`-Collapse bei geladenem USB4®-Treiber).
3. **A/B-gemessener Mainline-Bug in Linux® 7.4 – Abziehen eines USB-C®-Monitors zerstört den Tiefschlaf bis zum Reboot (`upstream-03`):**
   - **Per A/B-Messung auf unserer Hardware nachgewiesen** ([Messprotokoll](./measurements/s2idle-qcom-stats-measurements.md)): Während der kurze `33,7 s`-Kontrollzyklus vor dem Monitor-Anstecken sauberen `APSS`/`DDR`/`CXSD`/`AOSD`-Tiefschlaf zeigte (`77,5 % / 73,3 % / 72,5 % / 71,3 %`), reichte **ein einziges An- und Abstecken eines USB-C®-Monitors/Hubs**, damit `APSS` und `DDR` bis zum nächsten Neustart auf **`0,0 %` (`0,000 s` in `45,0 s`)** fielen!
   - **Ursache im Mainline-Treiber `dp_display.c`:** `msm_dp_hpd_unplug_handle()` schaltete den DisplayPort™-PHY nur bei `sink_count == 0` ab (beim Ziehen des Kabels steht `sink_count` noch auf `1`), und `msm_dp_bridge_detect()` verlor bei jeder Abfrage eine `pm_runtime`-Referenz. Mit `upstream-03` schaltet `ae90000.displayport-controller` beim Abziehen sofort auf `suspended (0)` ab und der nächste `27,6 s`-Deckel-Standby erreichte direkt wieder **`100,0 % APSS` (`27,57 s`) & `95,4 % DDR` (`26,32 s`)**.
4. **Schlafende USB-C®-Hubs & USB-3.0-Rückfall (`upstream-04`, `upstream-05`):**
   - `upstream-04` weckt schlafende USB-C®-DisplayPort™-Hubs per `DP_SET_POWER_D0`-Retry zuverlässig auf; `upstream-05` verhindert in `phy-qcom-qmp-combo.c`, dass verzögerte Type-C-Mux-Wechsel verloren gehen und USB-3.0-Zubehör am Hub auf USB 2.0 (`480 Mbit/s` statt `5000 Mbit/s`) zurückfällt.
5. **Qualcomm® Hexagon™-NPU (45 TOPS): Inbetriebnahme + 0-Watt-Standby (`npu-zero-watt-standby/`):**
   - Out-of-the-Box ist die NPU unter Vanilla Fedora® komplett inaktiv (Board-Firmware `qccdsp8380.mbn`/`cdsp_dtbs.elf`/`cdspr.jsn` und `/usr/lib/dsp/cdsp/fastrpc_shell_unsigned_3` fehlen; beide werden jetzt automatisch von `scripts/extract-firmware-from-windows.sh` aus der eigenen Windows®-Partition extrahiert, ergänzt um Shawn Guos `&nsp`-Fix in `rpmhpd.c`).
   - Im Betrieb verhindert unser `systemd-logind`-Delay-Hook (`0,85 s` Nachlaufzeit + `os.closerange`), dass eine offene NPU-Sitzung über `s2idle` bei `~1,27 W` (`0 %` CDSP-Schlaf) wach einfriert → **`100,0 %` CDSP-Tiefschlaf (`0 mWh` Mehrverbrauch)**.
6. **Qualcomm® FastConnect™ 7800 (`WCN7850` / `ath12k_wifi7`): WLAN-Ausfall nach langem Standby durch `Zone DMA`-Fragmentierung (`order: 9` / `2 MiB`):**
   - Nach mehrstündiger Desktop-/Browser-Laufzeit konnte das WLAN beim Aufklappen aus `s2idle` komplett ausfallen (keine SSIDs sichtbar, auch Aus-/Einschalten in der Oberfläche half nicht). Im Kernel-Log erschien `page allocation failure: order:9, mode:0xc01(GFP_NOIO|GFP_DMA)` → `ath12k_wifi7_pci: failed to set up tcl_comp ring (0) :-12` → `wiphy_resume returns -108`.
   - **Ursache:** Mainline-`ath12k` gibt beim Suspend seine vier je `2 MiB` großen zusammenhängenden `tcl_comp_ring`-DMA-Puffer frei und fordert sie beim Aufwachen in `dpm_resume()` neu an. Da der PM-Core beim Resume `PF_MEMALLOC_NOIO` setzt, wird `GFP_KERNEL` zu `GFP_NOIO | GFP_DMA` herabgestuft; bei fragmentierter `Zone DMA` (`< 4 GiB`) darf der Kernel keinen Dateicache synchron zurückschreiben/kompaktieren und bricht mit `-ENOMEM` (`-12`) ab.
   - **Enthaltene Lösung:** `Zone DMA`-Freispeicherreserve & proaktive Kompaktierung (`system-configs/etc/sysctl.d/90-ath12k-zone-dma-reserve.conf`: `vm.min_free_kbytes = 131072`, `vm.compaction_proactiveness = 50`), nicht-blockierender `systemd-suspend`-Hook zur Vorab-Kompaktierung & automatischen Selbstheilung (`ath12k-dma-resume-guard` + `92-ath12k-dma-resume-guard.conf`) sowie begleitender Kernel-RFC-Patch (`patches/rfc-ath12k-retain-high-order-srng-dma-across-resume.patch`), der `>= 512 KiB` große SRNG-DMA-Ringe über Suspend/Resume behält.
7. **Qualcomm® AudioReach™ (`q6apm-dai` / `snd-x1e80100`) & MIPI® SoundWire® (`qcom-soundwire` / 4× `WSA884x`): `5,26 W`-Standby-Heizfalle im Rucksack nach Audio- oder HDMI®-/Monitor-Wechsel:**
   - Wird das Notebook zugeklappt, während oder kurz (`< 8 s`) nachdem Ton lief bzw. ein externer HDMI®-/DisplayPort™-Monitor abgezogen wurde (WirePlumber schaltet dabei die Standardausgabe auf die 4× `WSA884x`-Lautsprecher um und hält den ALSA-PCM-Stream `5 s` im Zustand `RUNNING`, gefolgt von `3 s` `qcom-soundwire`-Autosuspend), friert `systemd-sleep` den Userspace ein, bevor der Audio-Pfad geschlossen wird. Über `5 h 35 min` im geschlossenen Rucksack wurden dadurch **`5.257 mW` (`5,26 W`, `-29,34 Wh`)** bei **`0,0 %` `ADSP`-Schlaf** und **`0,0 %` SoC-Tiefschlaf (`APSS/DDR/CXSD/AOSD = 0,0 s`)** gemessen.
   - **Ursache in Mainline Linux® 7.4:** `snd-x1e80100` besitzt kein `.pm = &snd_soc_pm_ops` (und erbt `ignore_suspend = 1` auf allen DPCM-Links aus `qcom_snd_parse_of()`), `q6apm_dai_trigger()` ignoriert `SNDRV_PCM_TRIGGER_SUSPEND`, `x1e80100_be_ops` deaktiviert aktive SoundWire®-Streams beim Suspend nicht, und `qcom-soundwire` / `wsa884x` / `wcd938x-sdw` / `lpass-*-macro` definieren nur Runtime-PM ohne `SYSTEM_SLEEP_PM_OPS(pm_runtime_force_suspend, pm_runtime_force_resume)`.
   - **Enthaltene Lösung:** Nicht-blockierender `systemd-suspend`-Guard (`system-configs/usr/local/libexec/x1e80100-audioreach-standby-guard` + `88-x1e80100-audioreach-standby-guard.conf`), der vor dem Einfrieren des Userspace auf den DRM-Abbau abgezogener Monitore wartet, aktive `alsa_card.*`-Profile in `~92–650 ms` sauber auf `off` parkt (bis `open_pcms == 0`, SoundWire® `suspended` und `ADSP` im Schlaf ist) und beim Aufwachen `HiFi` wiederherstellt — ergänzt um den kompilier-geprüften Kernel-RFC-Patch (`patches/rfc-asoc-qcom-x1e80100-audioreach-soundwire-s2idle-suspend.patch`).

---

## Credits & Urheberschaft (7 eigene Highlight-Patches + integrierte Upstream-Serien)

### A. Eigene Arbeiten in diesem Repository
- **7 eigenständige Highlight-Patches (`patches/upstream-highlights/`):**
  - **6 direkte Mainline-Linux®-7.4-Bugfixes (`upstream-02` .. `upstream-07`):** ohne Zeilenversatz/Fuzz (`patch -F 0 -p1`) auf unverändertes Linux® 7.4 anwendbar (`nhi.c`, `dp_display.c`, `dp_panel.c`, `phy-qcom-qmp-combo.c`, `dwc3-qcom.c`, `wcd938x.c`).
  - **1 USB4®-`s2idle`-Tiefschlaf-Patch (`upstream-01`):** aufsetzend auf Qualcomms USB4®-RFC-Treiber (`qcom.c` / `qcom.h`).
- **`NM14QX4` EC-Standby-Treiber (`ec-driver/`):** I2C-Standby-Treiber (aus Sicherheitsgründen gezielt auf **BIOS `1.03`** beschränkt).
- **0-Watt-Hexagon™-NPU-Hooks (`npu-zero-watt-standby/`):** Python- & Rust-Referenzmodule für `systemd-logind`.

### B. Integrierte Arbeiten anderer Entwickler (in `patches/full-against-fedora-7.4.0-59/`)
- **Konrad Dybcio & Wesley Cheng (*Qualcomm Technologies, Inc.*), Val Packett & Jim Martin:** `[RFC DNM PATCH 00/15] Qualcomm USB4 host router`, Hamoa QMP-Combo-USB4-Tabellen, DWC3-USB4-Tunnelerkennung sowie [`valpackett/linux-qclaptops`](https://github.com/valpackett/linux-qclaptops) (`01`, `02`, `04`).
- **`linux-omarchy-aarch64`, Nicola Nicodemo & Stewings:** Gunyah-EL1-Timer-Deadline (`arm_arch_timer.c`), `pmdomain` `system-state` CL5, `pinctrl` GPIO-92-Errata, Adreno-GMU & AudioReach aus [`omacom/omarchy-pkgs`](https://github.com/omacom/omarchy-pkgs/tree/76b1f324a1d347eab44b507808c530d855738950/pkgbuilds/linux-omarchy-aarch64) (`03`, `07`, `09`).
- **Shawn Guo:** `rpmhpd.c` `&nsp`-Sleep-Corner-Fix ([LKML](https://lkml.iu.edu/2612.1/14922.html)) (`09`).
- **Antheas Kapenekakis (`<lkml@antheas.dev>`):** Qualcomm® SPSS Firmware-TPM2 `tpm_qcom_spss` ([Anatase Linux](https://github.com/antheas/linux)) (`05`).
- **Radxa `qcom-va-driver` & LKML-Autoren (`ps883x`, `msm/dp`, `ath12k`) & TUXEDO Computers / Linaro:** `qcom_iris`-Erweiterungen (`06`), `ps883x`-Retimer-Fixes (`04`), `ath12k`-Ländercode-Restore (`08`) sowie Mainline-`NM14QX4`-DT/UCM2-Basis (`01`, `system-configs/`).

---

## Schnellstart (inkl. EC-Suspend-Unit, Kernel-Installation & Secure-Boot-Hinweis)

> **Wichtiger Hinweis zu Secure Boot, BitLocker® & TPM2:** Ein selbst kompilierter Kernel ist standardmäßig unsigniert und startet nur, wenn UEFI Secure Boot deaktiviert ist (oder das Kernel-Image selbst mit einem eigenen `MOK`-Schlüssel signiert wird). **Vor jedem Umschalten von Secure Boot** unbedingt den **Microsoft® BitLocker®-Wiederherstellungsschlüssel** (bei Windows®-Dual-Boot) bzw. die **LUKS2-Passphrase** bereithalten, da sich durch Secure-Boot-Änderungen TPM2 `PCR 7` ändert!

Vollständige Schritt-für-Schritt-Befehle (inklusive Installation von `nm14qx4-ec-standby`, `90-nm14qx4-suspend.conf`, Root-sicherem `grubby`-/BLS-`devicetree`-Eintrag und QAIRT-NPU-Einrichtung) stehen in [README.md](./README.md):

```bash
# 1. Alle 12 Kernel-Firmwaredateien UND 5 CDSP-Shell-Dateien (/usr/lib/dsp/cdsp/) lokal aus Windows extrahieren:
sudo bash scripts/extract-firmware-from-windows.sh

# 2. Linux-7.4-Quellbaum patchen und Kernel + DTB + nm14_ec.ko kompilieren:
bash scripts/apply-and-build-kernel.sh /pfad/zu/linux-7.4 ./build-nm14qx4

# 3. ALSA-UCM2-Overrides (5 reguläre Dateien, 0 Symlinks) mit sauberen Root-Rechten kopieren:
sudo cp -r --no-preserve=ownership system-configs/usr/share/alsa/ucm2/* /usr/share/alsa/ucm2/
install -Dm644 system-configs/etc/chrome-flags-adreno.conf ~/.config/chrome-flags.conf
```

---

## Lizenz, Markenhinweis & Haftungsausschluss

- Kernel-Patches (`patches/`) & `ec-driver/`: **GPL-2.0-only** ([LICENSE](./LICENSE)).
- Userspace-Skripte, NPU-Standby-Hooks & Dokumentation: **MIT** ([LICENSE-MIT](./LICENSE-MIT)) oder **GPL-2.0-or-later**.
- Markenhinweis & Haftungsausschluss („AS IS“ / auf eigene Gefahr): siehe [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md).
