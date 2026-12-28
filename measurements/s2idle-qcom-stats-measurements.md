# Hardware `s2idle` & `qcom_stats` Measurements (`MEDION® SPRCHRGD 14 S1 Elite` / `NM14QX4`)

All figures below were captured on battery (`Discharging`) on a **MEDION® SPRCHRGD 14 S1 Elite** (`DMI board_name: NM14QX4`, BIOS `1.03`, **Qualcomm® Snapdragon® X Elite** `X1E80100` / `X1E78100`, ~58 Wh battery) using `nm14qx4-sleep-report`, which samples:
- `/sys/kernel/debug/qcom_stats/{aosd,cxsd,ddr,apss,adsp,cdsp}` (`Accumulated Duration` ticks at `19.2 MHz` = `ticks / 19,200,000` seconds, plus `Count` of entries),
- `/sys/kernel/debug/pm_genpd/power-domain-system/idle_states`, and
- `/sys/class/power_supply/qcom-battmgr-bat/{energy_now,energy_full,status}` across `CLOCK_BOOTTIME - CLOCK_MONOTONIC`.

*(Note on fuel-gauge resolution: `qcom-battmgr-bat/energy_now` updates in steps of roughly `~580–590 mWh` (~1% SoC). Consequently, average Watt figures require ~1–3+ hour runs, whereas short 25–480 s cycles are used to verify hardware `qcom_stats` power-collapse residencies.)*

---

## 1. Multi-Hour Battery Standby Runs: `440.8 mW` (`~0.44 W`, `~0.75% / hour`) vs. `~1.26–1.28 W`

| Test Configuration | Suspend Duration | Battery Energy Delta | Average Standby Power | `APSS` Sleep | `DDR` Sleep | `CXSD` / `AOSD` Sleep | `CDSP` (Hexagon™ NPU) Sleep |
|---|---:|---:|---:|---:|---:|---:|---:|
| **Linux® 7.4 with SoC deep sleep blocked (`0%` collapse, prior to EC/sleep fixes)** | `5,047.1 s` (`1 h 24 min`) | `-1,773 mWh` | **`1,264.6 mW` (`1.26 W`)** | `0.0 s` (`0%`) | `0.0 s` (`0%`) | `0.0 s` / `0.0 s` (`0%`) | `5,050.1 s` (`100%`) |
| **Base sleep active, but open Hexagon™ NPU session (no NPU sleep hook)** | `3,457.2 s` (`57 min 37 s`) | `-1,225 mWh` | **`1,275.6 mW` (`1.28 W`)** | `3,457.2 s` (`100%`) | `0.0 s` (`0%`) | `0.0 s` / `0.0 s` (`0%`) | **`0.0 s` (`0.0%`)** |
| **Base deep-sleep stack + EC standby (`3 h 13 min` battery run, pre-USB4 module)** | `11,612.6 s` (`3 h 13 min 33 s`) | `-1,422 mWh` | **`440.8 mW` (`0.44 W`, `0.75%/h`)** | **`11,605.2 s` (`99.9%`)** | **`11,076.9 s` (`95.4%`)** | *(confirmed in `7 min 50 s` run below)* | **`11,615.7 s` (`100%`)** |
| **Same base deep-sleep stack (`7 min 50 s` `qcom_stats` counter check)** | `469.8 s` (`7 min 50 s`) | `0 mWh` *(below ~580 mWh BMS step)* | — | **`469.8 s` (`100.0%`)** | **`443.6 s` (`94.4%`)** | **`438.7 s` (`93.4%`) / `431.5 s` (`91.9%`)** | **`472.9 s` (`100%`)** |

*(A separate multi-hour overnight battery run with the USB4® host-router module loaded on top of `upstream-01` + `upstream-03` has not yet been logged; short-cycle `qcom_stats` collapse with USB4® loaded is shown in Section 2 below.)*

---

## 2. Live A/B Hardware Proof for `upstream-03` (`drm/msm/dp` USB-C® Monitor Unplug Leak)

All three cycles below were recorded on the **same hardware with the EL1 Gunyah virtual-timer deadline (`arm_arch_timer.c`), `nm14_ec.ko`, and `upstream-01` USB4® host-router sleep fixes active**:

### Cycle A – Fresh boot *before* connecting any external USB-C® monitor (Control, USB4® loaded)
- **Frozen `s2idle` window:** `33.69 s` (Wake IRQ: lid GPIO 92 `gpio_keys`)
- **`qcom_stats` deltas:**
  - `APSS`: `+26.10 s` (`77.5%` of short 33.7 s window, `Count: +1`)
  - `DDR`: `+24.68 s` (`73.3%`, `Count: +294`)
  - `CXSD`: `+24.42 s` (`72.5%`, `Count: +294`)
  - `AOSD`: `+24.02 s` (`71.3%`, `Count: +262`)
  - `ADSP`: `+33.32 s` · `CDSP`: `+36.75 s`

### Cycle B – *After* plugging in a USB-C® DisplayPort™ multiport hub + external monitor and unplugging it (**WITHOUT `upstream-03`**)
- **Runtime state observed immediately after unplugging the USB-C® cable:**
  - `/sys/bus/platform/devices/ae90000.displayport-controller/power/runtime_status` remained **`active`** (leaked `pm_runtime` references from `msm_dp_bridge_detect()`, `mmcx` held active).
  - QMP Combo PHY (`fd5000.phy`) DP branch remained initialized (`msm_dp_hpd_unplug_handle()` skipped `msm_dp_display_host_phy_exit()` because `dp->link->sink_count` was `1` at cable pull; `dptx0_aux_clk` / `bi_tcxo` stayed ungated).
- **Subsequent lid-closed `s2idle` window:** `45.00 s` (`typec_partner: nein -> nein`)
- **`qcom_stats` deltas:**
  - `APSS`: **`+0.000 s` (`Count: +0` – `0.0%` deep sleep!)**
  - `DDR`: **`+0.000 s` (`Count: +0` – `0.0%` deep sleep!)**
  - `CXSD`: **`+0.000 s` (`Count: +0`)**
  - `AOSD`: **`+0.000 s` (`Count: +0`)**
  - `ADSP`: `+39.09 s` · `CDSP`: `+48.11 s` (`100%` NPU sleep via `systemd-logind` hook)

### Cycle C – *Immediately after* plugging in the exact same USB-C® DisplayPort™ hub + external monitor (also verifying `5000 Mbit/s` USB 3.0 LAN via `upstream-05`) and unplugging it (**WITH `upstream-03` applied**)
- **Runtime state observed immediately after unplugging the USB-C® cable:**
  - `/sys/bus/platform/devices/ae90000.displayport-controller/power/runtime_status` dropped to **`suspended`** (`usage_count = 0`, `dptx0_aux_clk = 0`).
- **Subsequent lid-closed `s2idle` window:** `27.58 s` (`typec_partner: nein -> nein`, Wake IRQ: lid GPIO 92)
- **`qcom_stats` deltas:**
  - `APSS`: **`+27.57 s` (`Count: +1` – `100.0%` of `27.58 s` window restored!)**
  - `DDR`: **`+26.32 s` (`Count: +277` – `95.4%` DDR collapse restored!)**
  - `ADSP`: `+28.87 s` · `CDSP`: `+30.33 s`

---

## 3. Live Verification of `npu-zero-watt-standby/` (`systemd-logind` Delay Hook with Active NPU Daemon)

- **Without app sleep hook (`57 min 37 s` lid-closed `s2idle` while an NPU model remained loaded on `/dev/fastrpc-cdsp`):**
  - `CDSP` sleep: **`+0.000 s` out of `3,457.19 s` (`0.00%`)**, average draw **`1,275.6 mW` (`1.28 W`)**.
- **With `hexagon_standby_hook.py` (`Inhibit("sleep", ..., "delay")` + `PrepareForSleep` unload + `0.85 s` post-close CDSP DCVS cooldown):**
  - Closing the lid while an NPU chat daemon had an active HTP0 session loaded unloaded the FastRPC domain before userspace freeze and achieved **`+48.114 s` `CDSP` deep sleep across a `48.115 s` total cycle (`100.00%` CDSP sleep)**.
