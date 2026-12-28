#!/usr/bin/python3 -I
"""Reference systemd-logind sleep-delay inhibitor hook for Qualcomm Hexagon HTP NPU
servers & CLI apps on Linux (Snapdragon X Elite X1E80100 / /dev/fastrpc-cdsp).

Why this hook is needed:
1. Linux drivers/misc/fastrpc.c currently lacks a .suspend PM callback. Any open
   active QNN/GGML_HEXAGON session keeps CDSP at 0% sleep (~1.27 W instead of ~0.44 W).
2. Empirical /sys/kernel/debug/qcom_stats/cdsp measurement shows CDSP needs ~0.85 s
   after closing /dev/fastrpc-cdsp to drop its QNN HTP DCVS power vote into deep sleep.
3. Qualcomm libcdsprpc.so / libQnnHtp.so open /dev/fastrpc-cdsp and DMA-BUFs without
   O_CLOEXEC; any child helper process must call os.closerange(3, 4096) on entry.
"""
import asyncio
import os
import threading

from gi.repository import Gio, GLib


class HexagonStandbyInhibitor:
    """Asyncio-integrated systemd-logind 'delay' sleep inhibitor for NPU daemons."""

    def __init__(self, loop: asyncio.AbstractEventLoop, app_name: str, unload_coro_fn):
        """
        unload_coro_fn(entering: bool) -> awaitable returning bool (True if an active
        Hexagon HTP session was just unloaded and needs the 0.85s CDSP DCVS cooldown).
        """
        self.loop = loop
        self.app_name = app_name
        self.unload_coro_fn = unload_coro_fn
        self.bus = None
        self.fd = -1
        self.sub_id = 0
        self.glib_loop = None
        self.lock = threading.Lock()

    def _acquire(self):
        with self.lock:
            if self.fd >= 0 or self.bus is None:
                return
            res, fds = self.bus.call_with_unix_fd_list_sync(
                "org.freedesktop.login1",
                "/org/freedesktop/login1",
                "org.freedesktop.login1.Manager",
                "Inhibit",
                GLib.Variant(
                    "(ssss)",
                    ("sleep", self.app_name, "Release Qualcomm Hexagon NPU before s2idle", "delay"),
                ),
                GLib.VariantType("(h)"),
                Gio.DBusCallFlags.NONE,
                2000,
                None,
                None,
            )
            raw = fds.steal_fds()
            idx = res.unpack()[0]
            for i, h in enumerate(raw):
                if i == idx:
                    self.fd = h
                else:
                    os.close(h)

    def _release(self):
        with self.lock:
            if self.fd >= 0:
                try:
                    os.close(self.fd)
                except OSError:
                    pass
                self.fd = -1

    async def _on_prepare_for_sleep(self, entering: bool):
        if entering:
            try:
                had_active_npu = await self.unload_coro_fn(True)
                if had_active_npu:
                    # Wait ~0.85s post-PD-release so CDSP drops QNN DCVS vote before freeze
                    await asyncio.sleep(0.85)
            finally:
                self._release()
        else:
            await self.unload_coro_fn(False)
            self._acquire()

    def _signal_cb(self, _conn, _sender, _path, _iface, _signal, params):
        entering = bool(params.unpack()[0])
        asyncio.run_coroutine_threadsafe(self._on_prepare_for_sleep(entering), self.loop)

    def start(self):
        def runner():
            ctx = GLib.MainContext.new()
            ctx.push_thread_default()
            self.bus = Gio.bus_get_sync(Gio.BusType.SYSTEM, None)
            self.sub_id = self.bus.signal_subscribe(
                "org.freedesktop.login1",
                "org.freedesktop.login1.Manager",
                "PrepareForSleep",
                "/org/freedesktop/login1",
                None,
                Gio.DBusSignalFlags.NONE,
                self._signal_cb,
            )
            self._acquire()
            self.glib_loop = GLib.MainLoop(ctx)
            self.glib_loop.run()

        threading.Thread(target=runner, name="hexagon-npu-standby-hook", daemon=True).start()

    def stop(self):
        if self.glib_loop is not None:
            self.glib_loop.quit()
        self._release()
