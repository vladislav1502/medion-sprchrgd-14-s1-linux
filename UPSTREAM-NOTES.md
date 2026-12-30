# Upstream Kernel & NPU Standby Notes – Qualcomm® Snapdragon® X Elite (`X1E80100` / MEDION® `NM14QX4`)

> **Trademark & Independence Notice:** Independent community hardware-enablement project, not affiliated with or endorsed by MEDION AG, Lenovo®, Qualcomm Technologies, Inc., Red Hat®, Microsoft®, TUXEDO Computers, or other trademark owners (see [TRADEMARKS-AND-DISCLAIMER.md](./TRADEMARKS-AND-DISCLAIMER.md)). Provided "AS IS" without warranty.

This document summarizes the **7 standalone bugfix patches** and NPU power-management findings verified on the **MEDION® SPRCHRGD 14 S1 Elite** (`DMI board_name: NM14QX4`, BIOS `1.03`, **Qualcomm® Snapdragon® X Elite** `X1E80100` / `X1E78100`, booted at EL1 under Gunyah).

## 1. Deep-Sleep Baseline Context (EL1 Gunyah + USB-C® Unplug A/B Verification)

- When SoC deep-sleep residencies (`APSS`, `CXSD`, `DDR`, `AOSD`) are blocked at `0%`, lid-closed `s2idle` on this laptop measures **`~1.26 W` (`1,264.6 mW` over `1 h 24 min`)**. On unmodified mainline Linux® `7.4` running at EL1 under Qualcomm's Gunyah hypervisor, idle vCPUs do not power down until an EL1 virtual-timer idle wake deadline is programmed (`arm_arch_timer.c`, bundled in `patches/full-against-fedora-7.4.0-59/09-...patch` from `linux-omarchy-aarch64` / Nicola Nicodemo & Stewings) and the `NM14QX4` EC receives its I2C `s2idle` notification (`ec-driver/nm14_ec.c`).
- With that base `s2idle` stack active, a `3 h 13 min` battery run measured **`440.8 mW` (`~0.44 W`, `99.9% APSS`, `95.4% DDR`; `93.4% CXSD`, `91.9% AOSD`)**. Adding `upstream-01` preserves `AOSD`/`CXSD`/`DDR`/`APSS` collapse when Qualcomm's USB4® RFC driver is loaded (full logs in [measurements/s2idle-qcom-stats-measurements.md](./measurements/s2idle-qcom-stats-measurements.md)).
- **Hardware A/B test of `upstream-03`:** On a kernel with all base `s2idle` + USB4® sleep fixes active (short `33.7 s` pre-monitor control cycle: `77.5% APSS`, `73.3% DDR`, `72.5% CXSD`, `71.3% AOSD`), hot-plugging and hot-unplugging an external USB-C® DisplayPort™ monitor once caused `APSS` and `DDR` deep sleep to drop to **`0.0%` (`0.000 s` over `45.0 s`) until reboot** due to two mainline `drivers/gpu/drm/msm/dp/dp_display.c` bugs. Applying `upstream-03` immediately restored `ae90000.displayport-controller -> suspended (0)` and **`100.0% APSS` (`27.57 s / 27.58 s`) / `95.4% DDR` (`26.32 s / 27.58 s`)** deep sleep right after unplug.

---

## 2. The 7 Standalone Bugfix Patches (`patches/upstream-highlights/`)

- **`upstream-02` through `upstream-07` (6 patches):** Apply directly with zero fuzz and zero line offset (`patch -F 0 -p1`) to unmodified mainline Linux® `7.4` / `7.4-rc7`.
- **`upstream-01` (1 patch):** Applies on top of `drivers/thunderbolt/qcom.c` from `[RFC DNM PATCH 00/15] Qualcomm USB4 host router` by Konrad Dybcio & Wesley Cheng (*Copyright (c) Qualcomm Technologies, Inc.*).

1. **`upstream-03-drm-msm-dp-hot-unplug-phy-and-rpm-leak.patch`** (`drivers/gpu/drm/msm/dp/dp_display.c` – *Mainline 7.4*)
   - Fixes `msm_dp_hpd_unplug_handle()` skipping `msm_dp_display_host_phy_exit()` when `sink_count != 0` on physical USB-C® cable/hub removal.
   - Fixes `msm_dp_bridge_detect()` leaking `+1` `pm_runtime` reference on every connector poll while `priv->plugged == true` (`1:1` tracked via `plugged_rpm`).
   - Guards `msm_dp_ctrl_reinit_phy()` in `msm_dp_display_unprepare()` on `dp->plugged && dp->link->sink_count == 0`.

2. **`upstream-04-drm-msm-dp-panel-dpcd-d0-wake-retry.patch`** (`drivers/gpu/drm/msm/dp/dp_panel.c` – *Mainline 7.4*)
   - Sends `DP_SET_POWER_D0` + `50 ms` settle on retry in `msm_dp_panel_read_dpcd()` to wake sleeping USB-C® DisplayPort™ Alt-Mode multiport hubs.

3. **`upstream-05-phy-qcom-qmp-combo-retain-delayed-mux-mode.patch`** (`drivers/phy/qualcomm/phy-qcom-qmp-combo.c` – *Mainline 7.4*)
   - Caches `pending_qmpphy_mode` when `qmp_combo_typec_mux_set()` is delayed by `qmp->dp_powered_on` during teardown (applying it in `qmp_combo_dp_exit()`) and updates `qmp->qmpphy_mode` when `qmp->init_count == 0` (`5000 Mbit/s` USB 3.0 instead of USB 2.0 fallback).

4. **`upstream-02-thunderbolt-nhi-clear-stale-ring0-overflow.patch`** (`drivers/thunderbolt/nhi.c` – *Mainline 7.4*)
   - Clears stale pre-`RING_VALID` RX and RX-overflow interrupt status latches via `REG_RING_INT_CLEAR` on ring startup when `!QUIRK_AUTO_CLEAR_INT`, and initializes `nhi->lock` before enabling interrupts.

5. **`upstream-06-usb-dwc3-qcom-track-wakeup-irq-state.patch`** (`drivers/usb/dwc3/dwc3-qcom.c` – *Mainline 7.4*)
   - Tracks `wakeup_irqs_enabled` so system suspend updates PDC wakeup interrupts even when the controller was already runtime-suspended.

6. **`upstream-07-asoc-wcd938x-readonly-volatile-mbhc-controls.patch`** (`sound/soc/codecs/wcd938x.c` – *Mainline 7.4*)
   - Marks read-only MBHC impedance/type controls `SNDRV_CTL_ELEM_ACCESS_READ | SNDRV_CTL_ELEM_ACCESS_VOLATILE`.

7. **`upstream-01-thunderbolt-qcom-s2idle-xo-opp-release.patch`** (`drivers/thunderbolt/qcom.c`, `qcom.h` – *On top of Qualcomm® USB4® RFC*)
   - Releases `mux_clks` (`19.2 MHz bi_tcxo`) and `dev_pm_opp_set_opp(dev, NULL)` (`5 GB/s` DDR sleep-set vote + `CX=256`) inside `qcusb4_enter_sleep()` (restored symmetrically in `qcusb4_power_up()`), adds `qcom_usb4_pm_ops` (`0 ms` keep-asleep across `s2idle` instead of 39 s `noirq` cold-boot), and switches supplier links to `DL_FLAG_STATELESS`.

*(For full credits of all third-party patches bundled in `patches/full-against-fedora-7.4.0-59/` — including Konrad Dybcio, Wesley Cheng, Val Packett, Jim Martin, `linux-omarchy-aarch64`, Nicola Nicodemo, Stewings, Shawn Guo, Antheas Kapenekakis, Radxa `qcom-va-driver`, and TUXEDO Computers — see [README.md](./README.md).)*

---

## 3. Qualcomm® Hexagon™ V73 HTP NPU & `s2idle` Power Collapse (`npu-zero-watt-standby/`)

Once CDSP firmware and unsigned-PD runtime files (`/usr/lib/dsp/cdsp/fastrpc_shell_unsigned_3`, Hexagon™ `libc++.so.1`/`libc++abi.so.1`, extracted locally via `scripts/extract-firmware-from-windows.sh`) plus `CONFIG_SM_VIDEOCC_8550=y` and Shawn Guo's `rpmhpd.c` `&nsp` patch are in place:
- Mainline `drivers/misc/fastrpc.c` lacks a `.suspend` PM callback, so any open `/dev/fastrpc-cdsp` session freezes across `s2idle` with its Hexagon™ CDSP DCVS vote held high (`0.0%` CDSP sleep, `~1.27 W` vs `~0.44 W`).
- Empirical `/sys/kernel/debug/qcom_stats/cdsp` measurement shows CDSP requires **`~0.85 s`** after `/dev/fastrpc-cdsp` closes to drop its QNN DCVS vote before userspace freeze, and `libcdsprpc.so` / `libQnnHtp.so` omit `O_CLOEXEC` (requiring `os.closerange(3, 4096)` in child processes).

---

## 4. Qualcomm® WCN7850 (`ath12k_wifi7`) Post-`s2idle` `order: 9` (`2 MiB`) `Zone DMA` Failure

After multi-hour uptime with heavy file pagecache activity, `ath12k_wifi7` can fail on `s2idle` resume with:

```text
page allocation failure: order:9, mode:0xc01(GFP_NOIO|GFP_DMA)
ath12k_wifi7_pci: failed to set up tcl_comp ring (0) :-12
ath12k_wifi7_pci: failed to init DP: -12
wiphy_resume [cfg80211] returns -108
```

- **Cause:** `ath12k_dp_srng_common_cleanup()` frees all four `2 MiB` (`order: 9`) physically contiguous `tcl_comp_ring` buffers on stop/suspend, and `ath12k_dp_srng_setup()` (`drivers/net/wireless/ath/ath12k/dp.c`) re-allocates them via `dma_alloc_coherent(..., GFP_KERNEL)` inside `dpm_resume()` where `PF_MEMALLOC_NOIO` is set — forcing `GFP_NOIO | GFP_DMA` (`0xc01`) in `Zone DMA` (`< 4 GiB`), where synchronous pagecache reclaim/compaction cannot run.
- **Mitigation & Upstream RFC:**
  1. **Hardware-verified userspace mitigation (`system-configs/`):** `90-ath12k-zone-dma-reserve.conf` (`vm.min_free_kbytes = 131072`, `vm.compaction_proactiveness = 50`) + `ath12k-dma-resume-guard` (`92-ath12k-dma-resume-guard.conf`, non-blocking `-` prefix) compacts `Zone DMA` *before* `PF_MEMALLOC_NOIO` enters `s2idle` and self-heals via module reload / PCI rebind if `-12`/`-108` ever occurs.
  2. **Companion Kernel RFC (`patches/rfc-ath12k-retain-high-order-srng-dma-across-resume.patch`):** Retains `>= 512 KiB` coherent SRNG DMA allocations across device stop/reinit while `dp->ag` remains assigned (`memset(..., 0)` on reuse, freed in `ath12k_dp_cmn_hw_group_unassign()` on driver unload); verified with `patch -F 0 -p1` against mainline Linux® `7.4`.

---

## 5. Qualcomm® AudioReach™ & MIPI® SoundWire® (`snd-x1e80100`, `q6apm-dai`, `qcom-soundwire`, `wsa884x`) `~5.26 W` `s2idle` Drain

Closing the lid while an ALSA/PipeWire stream is active or still inside its ~8 s post-event hold window (for example, unplugging an external HDMI®/DisplayPort™ monitor `2–5 s` after closing the lid so WirePlumber reroutes audio to the internal 4× `WSA884x` speakers and holds the PCM `RUNNING` for `5.0 s`, followed by `3.0 s` `qcom-soundwire` `autosuspend_delay_ms`) leaves the entire ADSP AudioReach™ graph and SoundWire® speaker buses powered for the full duration of `s2idle`:

- **Measured hardware impact (`20,089.6 s` = `5 h 34 min 50 s` lid-closed battery run inside a backpack):**
  - Battery delta: **`-29,338 mWh` (`5,257.3 mW` / `5.26 W`, `8.60%/h`)** vs. **`817.1 mW` (`0.82 W`, `1.38%/h`)** over a `20,919.9 s` (`5 h 48 min 40 s`) healthy USB4®-loaded run and **`440.8 mW` (`0.44 W`)** without USB4®.
  - `qcom_stats` residencies: `ADSP = 0.0 s (0.0%)`, `APSS = 0.0 s (0.0%)`, `DDR = 0.0 s (0.0%)`, `CXSD = 0.0 s (0.0%)`, `AOSD = 0.0 s (0.0%)`, while `CDSP = 20,092.8 s (100%)`.
  - Reproduced deterministically on live hardware using a silent zero-amplitude PCM stream: `qcom_stats/adsp` sleep drops from `1.676 s / 2.0 s` (`83.8%`) to `0.000 s / 2.0 s` (`0.0%`) both while streaming and `1–3 s` after playback ends, recovering to `1.664 s / 2.0 s` (`83.2%`) only after the `5 s + 3 s` window elapses.
- **Four mainline Linux® 7.4 kernel omissions:**
  1. `sound/soc/qcom/x1e80100.c`: `snd_x1e80100_driver` omits `.pm = &snd_soc_pm_ops` (unlike `sc7180.c` / `sc7280.c`), and `qcom_snd_parse_of()` (`sound/soc/qcom/common.c`) sets `link->ignore_suspend = 1` on every DPCM FE/BE link (legacy cellular voice-call default), causing `snd_soc_suspend()` to skip all PCMs and DAPM widgets.
  2. `sound/soc/qcom/qdsp6/q6apm-dai.c`: `q6apm_dai_trigger()` treats `SNDRV_PCM_TRIGGER_SUSPEND` as a `break;` no-op, leaving the ADSP AudioReach™ graph in `Q6APM_STREAM_RUNNING` across system sleep.
  3. `sound/soc/qcom/x1e80100.c`: `x1e80100_be_ops` lacks a `.trigger` callback to disable/deprepare active SoundWire® streams on `SNDRV_PCM_TRIGGER_SUSPEND` (safe because Qualcomm DPCM links set `nonatomic = 1`, and `dpcm_be_dai_prepare()` re-prepares `SND_SOC_DPCM_STATE_SUSPEND` backends on resume).
  4. `drivers/soundwire/qcom.c`, `sound/soc/codecs/wsa884x.c`, `sound/soc/codecs/wcd938x-sdw.c`, and `sound/soc/codecs/lpass-{wsa,rx,tx,va}-macro.c`: all seven drivers only register `RUNTIME_PM_OPS` without `SYSTEM_SLEEP_PM_OPS(pm_runtime_force_suspend, pm_runtime_force_resume)` (unlike `drivers/soundwire/amd_manager.c` and `intel_auxdevice.c`), cancelling pending runtime-suspend timers when `dpm_prepare()` disables runtime PM.
- **Mitigation & Upstream RFC:**
  1. **Hardware-verified pre-freeze userspace guard (`system-configs/`):** `x1e80100-audioreach-standby-guard` (`88-x1e80100-audioreach-standby-guard.conf`, non-blocking `-` prefix) runs *before* `systemd-sleep` freezes `user.slice`, waits up to `3 s` for freshly unplugged external DRM connectors to disable when the lid is closed, lowers SoundWire® `autosuspend_delay_ms` to `50 ms`, switches active `alsa_card.*` profiles to `off` until `open_pcms == 0` and `ADSP` enters sleep (`~92 ms` idle / `~649 ms` under active playback), and restores `HiFi` + `3000 ms` on resume.
  2. **Companion Kernel RFC (`patches/rfc-asoc-qcom-x1e80100-audioreach-soundwire-s2idle-suspend.patch`):** Fixes all four kernel omissions across the 9 files above; verified with `patch -F 0 -p1` and `make ARCH=arm64` (`0` warnings) against mainline Linux® `7.4`.
