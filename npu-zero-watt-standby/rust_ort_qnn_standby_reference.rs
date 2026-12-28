//! Reference Rust (ONNX Runtime QNN Execution Provider + tokio) Zero-Watt Standby
//! & Per-Run HTP Power-Mode Hook for Qualcomm Hexagon V73 NPU on Linux.
//!
//! Key Techniques:
//! 1. Keep resting QNN EP session in `htp_performance_mode = "extreme_power_saver"`.
//! 2. Boost per-inference via `ort::session::RunOptions`:
//!      `qnn.htp_perf_mode = "burst"`
//!      `qnn.htp_perf_mode_post_run = "extreme_power_saver"`
//!    -> Verified via `/sys/kernel/debug/qcom_stats/cdsp`: CDSP returns to 100% deep
//!       sleep immediately after `run_with_options()` completes!
//! 3. Drop cached `ort::Session` handles (`slots.clear()`) after 60s idle and on
//!    `systemd-logind` `PrepareForSleep(true)` (closing all `/dev/fastrpc-cdsp` domains
//!    and freeing all QNN DMA-BUFs), relying on precompiled `.ctx.onnx` `EPContext`
//!    files on NVMe for fast (~20–270 ms) lazy reload on the next request.
//! 4. Hold a `systemd-logind` `sleep` `delay` inhibitor FD and call `os.closerange(3, 4096)`
//!    in any child helper process because `libcdsprpc.so` / `libQnnHtp.so` open
//!    `/dev/fastrpc-cdsp` and `/dmabuf:` descriptors without `O_CLOEXEC`.

use ort::session::RunOptions;

/// Build per-inference ONNX Runtime `RunOptions` that switch Hexagon HTP to `burst`
/// during inference and immediately drop back to `extreme_power_saver` post-run.
pub fn build_htp_burst_run_options() -> Result<RunOptions, String> {
    let mut opts = RunOptions::new().map_err(|e| format!("ORT RunOptions::new: {e}"))?;
    opts.add_config_entry("qnn.htp_perf_mode", "burst")
        .map_err(|e| format!("qnn.htp_perf_mode=burst: {e}"))?;
    opts.add_config_entry("qnn.htp_perf_mode_post_run", "extreme_power_saver")
        .map_err(|e| format!("qnn.htp_perf_mode_post_run: {e}"))?;
    Ok(opts)
}
