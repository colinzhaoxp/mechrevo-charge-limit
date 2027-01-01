# -*- coding: utf-8 -*-
"""电池充电上限 — 机械革命/同方(Uniwill)笔记本 EC 充电上限设置。

最终方案(已实测持久化):
  1) 写 0x07B9 = <上限%>           设置实时上限
  2) 临时写 0x07C3 = 0x04 停 2.5 秒再恢复原值
     —— 让固件在这几秒里把实时上限抄进存储区(0x087F),
        之后门控由存储值维持,重启/关机/拔电源都不丢,不需要任何后台程序。
  取消:上限写 0,再走一次同样的"临时开门控"让存储值也归零,门控自动回落。

注意(踩过的坑):
  - 判断是否生效要看 0x0742 的 bit2,但它有滞后,写入后需等几秒再读;
  - 取消时若只关 0x0770 而不清 0x07B9,电池会被卡住不充电;
  - 本程序不写 ROMID(0x0770),不改任何身份字节。
"""
import ctypes
import struct
import sys
import threading
import time
import tkinter as tk
from math import atan2, cos, hypot, sin, tau
from pathlib import Path

# ---------- EC 访问 ----------
IOCTL_EC_READ = 0x9C40A488
IOCTL_EC_WRITE = 0x9C40A48C
DEVICE_PATHS = ["\\\\.\\ACPIDriver", "\\\\.\\ACPIH"]
GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
FILE_SHARE_RW = 0x3
OPEN_EXISTING = 3

REG_ROMID = 0x0770
REG_PLATFORM = 0x07C3
REG_GATE = 0x0742
REG_LIMIT = 0x07B9
STORE_MAGIC = 0x04        # 临时写入的值:让固件的门控条件成立
STORE_HOLD_SEC = 2.5      # 保持时长:给固件控制循环(每秒一次)留足执行时间
GATE_SETTLE_SEC = 7.0     # 之后等待门控位更新

LIMIT_CHOICES = [50, 60, 70, 80, 90, 100]

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.CreateFileW.restype = ctypes.c_void_p
kernel32.DeviceIoControl.restype = ctypes.c_bool
kernel32.CloseHandle.restype = ctypes.c_bool


class SYSTEM_POWER_STATUS(ctypes.Structure):
    _fields_ = [("ACLineStatus", ctypes.c_ubyte), ("BatteryFlag", ctypes.c_ubyte),
                ("BatteryLifePercent", ctypes.c_ubyte), ("SystemStatusFlag", ctypes.c_ubyte),
                ("BatteryLifeTime", ctypes.c_ulong), ("BatteryFullLifeTime", ctypes.c_ulong)]


def _open_driver():
    for path in DEVICE_PATHS:
        h = kernel32.CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_RW, None, OPEN_EXISTING, 0, None)
        if h and h != ctypes.c_void_p(-1).value:
            return h
    return None


def _ec_read(h, addr):
    inb = (ctypes.c_ubyte * 4).from_buffer_copy(struct.pack("<I", addr))
    outb = (ctypes.c_ubyte * 4)()
    ret = ctypes.c_ulong(0)
    if not kernel32.DeviceIoControl(h, IOCTL_EC_READ, inb, 4, outb, 4,
                                    ctypes.byref(ret), None):
        raise OSError(ctypes.get_last_error())
    return struct.unpack("<I", bytes(outb))[0] & 0xFF


def _ec_write(h, addr, val):
    inb = (ctypes.c_ubyte * 8).from_buffer_copy(struct.pack("<II", addr, val))
    outb = (ctypes.c_ubyte * 4)()
    ret = ctypes.c_ulong(0)
    kernel32.DeviceIoControl(h, IOCTL_EC_WRITE, inb, 8, outb, 4,
                             ctypes.byref(ret), None)


def read_state():
    st = {"error": None, "pct": None, "ac": None, "charging": None,
          "limit": None, "gate": None, "romid": None, "platform": None}
    sps = SYSTEM_POWER_STATUS()
    if kernel32.GetSystemPowerStatus(ctypes.byref(sps)):
        # Windows 用 255 表示未知，不能把它当成充电标志或电量。
        if sps.BatteryLifePercent <= 100:
            st["pct"] = sps.BatteryLifePercent
        if sps.ACLineStatus in (0, 1):
            st["ac"] = sps.ACLineStatus == 1
        if sps.BatteryFlag != 255:
            st["charging"] = bool(sps.BatteryFlag & 8)
    h = _open_driver()
    if h is None:
        st["error"] = "无法打开 EC 通道(未找到 UWACPIDriver 设备)"
        return st
    try:
        st["limit"] = _ec_read(h, REG_LIMIT) & 0x7F
        st["gate"] = (_ec_read(h, REG_GATE) >> 2) & 1
        st["romid"] = _ec_read(h, REG_ROMID)
        st["platform"] = _ec_read(h, REG_PLATFORM)
    except OSError as exc:
        st["error"] = f"EC 读取失败(err={exc})"
    finally:
        kernel32.CloseHandle(h)
    return st


def _store_trigger(h):
    """临时开门控 2.5 秒,让固件把当前实时上限抄进存储区;然后恢复平台值。

    返回 (是否成功恢复, 恢复后的平台值)。
    """
    if _ec_read(h, REG_PLATFORM) in (STORE_MAGIC, 5):
        return True, _ec_read(h, REG_PLATFORM)      # 门控本来就开着,无需临时改动
    original = _ec_read(h, REG_PLATFORM)
    _ec_write(h, REG_PLATFORM, STORE_MAGIC)
    time.sleep(STORE_HOLD_SEC)
    _ec_write(h, REG_PLATFORM, original)
    time.sleep(0.3)
    restored = _ec_read(h, REG_PLATFORM)
    if restored != original:                        # 恢复失败重试一次
        _ec_write(h, REG_PLATFORM, original)
        time.sleep(0.5)
        restored = _ec_read(h, REG_PLATFORM)
    return restored == original, restored


def apply_limit(limit):
    """设置上限:写实时上限 -> 触发固件存储 -> 等门控置位。返回 (成功?, 说明)"""
    h = _open_driver()
    if h is None:
        return False, "无法打开 EC 通道"
    try:
        _ec_write(h, REG_LIMIT, limit & 0x7F)
        ok, plat = _store_trigger(h)
        if not ok:
            return False, f"平台寄存器(0x07C3)恢复失败,当前值 {plat:#04x},请手动检查"
        time.sleep(GATE_SETTLE_SEC)
        gate = (_ec_read(h, REG_GATE) >> 2) & 1
        live = _ec_read(h, REG_LIMIT) & 0x7F
        if gate != 1:
            return False, "写入完成,但门控未置位(固件可能未响应),请重试一次"
        if live != limit:
            return False, f"上限被固件改成了 {live}%,未达到 {limit}%"
        return True, f"已设为 {limit}% 并写入固件(重启/关机都不失效)"
    except OSError as exc:
        return False, f"EC 写入失败(err={exc})"
    finally:
        kernel32.CloseHandle(h)


def clear_limit():
    """取消上限:实时上限归零 -> 触发存储 -> 等门控回落。返回 (成功?, 说明)"""
    h = _open_driver()
    if h is None:
        return False, "无法打开 EC 通道"
    try:
        _ec_write(h, REG_LIMIT, 0x00)
        ok, plat = _store_trigger(h)
        if not ok:
            return False, f"平台寄存器(0x07C3)恢复失败,当前值 {plat:#04x},请手动检查"
        time.sleep(GATE_SETTLE_SEC)
        gate = (_ec_read(h, REG_GATE) >> 2) & 1
        if gate == 1:
            return False, "已解除上限,但门控未回落;电池仍可能受限,请再点一次"
        return True, "已取消限充,电池恢复充满"
    except OSError as exc:
        return False, f"EC 写入失败(err={exc})"
    finally:
        kernel32.CloseHandle(h)


# ---------- 界面 ----------
BG = "#f5f6f8"
CARD = "#ffffff"
BORDER = "#dfe3e9"
FG = "#192232"
MUTED = "#586579"
ACCENT = "#0967ce"
OK = "#117047"
BAD = "#b42318"
FONT = "Microsoft YaHei UI"


class App(tk.Tk):
    def __init__(self):
        super().__init__()
        self.withdraw()
        self.title("电池充电上限")
        try:
            self.iconbitmap(str(Path(__file__).with_name("assets") / "battery_limit.ico"))
        except tk.TclError:  # 也支持单独运行脚本。
            pass
        self.configure(bg=BG)
        self.resizable(False, False)
        self._scale = self.winfo_pixels("1i") / 96
        self._busy = False
        self.protocol("WM_DELETE_WINDOW", self._close)
        self._build()
        self.update_idletasks()
        x = (self.winfo_screenwidth() - self.winfo_reqwidth()) // 2
        y = (self.winfo_screenheight() - self.winfo_reqheight()) // 3
        self.geometry(f"+{max(0, x)}+{max(0, y)}")
        self.deiconify()
        self.after_idle(self.refresh)

    def _px(self, size):
        return round(size * self._scale)

    def _button(self, parent, col, text, command, padding=0):
        border = tk.Frame(parent, bg=BORDER)
        border.grid(row=0, column=col, sticky="ew")
        button = tk.Button(border, text=text, command=command, state="disabled",
                           font=(FONT, 10), fg=FG, bg=CARD, relief="flat", bd=0,
                           padx=self._px(padding), pady=self._px(6), cursor="hand2",
                           disabledforeground="#8c96a6", activebackground="#e6eef9")
        button.pack(fill="x", padx=1, pady=1)
        button.bind("<FocusIn>", lambda event: border.config(bg=ACCENT))
        button.bind("<FocusOut>", lambda event: border.config(bg=BORDER))
        button.bind("<Return>", lambda event: button.invoke())
        return button

    def _build(self):
        px = self._px
        self.columnconfigure(0, minsize=px(440))
        body = tk.Frame(self, bg=BG)
        body.grid(sticky="ew", padx=px(20), pady=px(20))
        top = tk.Frame(body, bg=CARD, padx=px(20), pady=px(16),
                       highlightbackground=BORDER, highlightthickness=1)
        top.pack(fill="x")
        self.meter = tk.Label(top, bg=CARD, fg=FG, font=("Segoe UI", 16, "bold"),
                              compound="center", padx=0, pady=0, bd=0)
        self._draw_level(None)
        self.meter.pack(side="left", padx=(0, px(24)))
        status = tk.Frame(top, bg=CARD)
        status.pack(side="left")
        self.power = tk.Label(status, bg=CARD, fg=FG, font=(FONT, 13, "bold"))
        self.power.pack(anchor="w")
        self.limit = tk.Label(status, bg=CARD, fg=MUTED, font=(FONT, 10))
        self.limit.pack(anchor="w", pady=(px(4), 0))

        tk.Label(body, text="充电上限", bg=BG, fg=FG, font=(FONT, 10, "bold")).pack(
            anchor="w", pady=(px(18), px(8)))
        row = tk.Frame(body, bg=BG)
        row.pack(fill="x")
        self.btns = {}
        for i, pct in enumerate(LIMIT_CHOICES):
            col = 2 * i
            row.columnconfigure(col, weight=1, uniform="limit")
            if col:
                row.columnconfigure(col - 1, minsize=px(6))
            self.btns[pct] = self._button(row, col, f"{pct}%", lambda p=pct: self.on_apply(p))
        self.message = tk.Label(body, bg=BG, fg=MUTED, anchor="w", justify="left",
                                font=(FONT, 9), wraplength=px(396))
        self.message.pack(fill="x", pady=(px(8), 0))

        tk.Frame(self, height=1, bg=BORDER).grid(sticky="ew")
        footer = tk.Frame(self, bg=BG)
        footer.grid(sticky="ew", padx=px(20), pady=px(14))
        footer.columnconfigure(0, weight=1)
        footer.columnconfigure(2, minsize=px(8))
        self.reload = self._button(footer, 1, "刷新", self.refresh, 20)
        self.cancel = self._button(footer, 3, "取消限充", self.on_cancel, 18)

    def _draw_level(self, pct):
        # Windows 上 Tk 的弧线没有抗锯齿。按像素到圆环的距离混合边缘颜色。
        size = self._px(84)
        stroke = self._px(6)
        radius = size / 2 - stroke
        edge = stroke / 2 + 0.5
        sweep = tau * (pct or 0) / 100
        tip_x, tip_y = radius * sin(sweep), -radius * cos(sweep)
        accent = bytes.fromhex(ACCENT[1:])
        track = bytes.fromhex("e4ecf6")
        white = bytes.fromhex(CARD[1:])

        def blend(background, foreground, distance):
            opacity = max(0, min(1, edge - distance))
            return bytes(round(a + opacity * (b - a)) for a, b in zip(background, foreground))

        def pixel(x, y):
            distance = abs(hypot(x, y) - radius)
            if distance >= edge:
                return white
            if pct and atan2(x, -y) % tau <= sweep:
                return blend(white, accent, distance)
            base = blend(white, track, distance)
            if not pct:
                return base
            # 圆弧两端使用同半径的圆帽。
            cap = min(hypot(x, y + radius), hypot(x - tip_x, y - tip_y))
            return blend(base, accent, cap)

        axis = [i - (size - 1) / 2 for i in range(size)]
        data = f"P6 {size} {size} 255\n".encode() + b"".join(pixel(x, y) for y in axis for x in axis)
        self._ring = tk.PhotoImage(data=data, format="ppm")
        self.meter.config(image=self._ring, text="—" if pct is None else f"{pct}%")

    def _close(self):
        if not self._busy:
            self.destroy()

    def _run(self, fn, *args):
        if self._busy:
            return
        self._busy = True
        for button in (*self.btns.values(), self.cancel, self.reload):
            button.config(state="disabled")
        self.message.config(text="正在写入固件，约需 10 秒…", fg=ACCENT)

        # 等待固件响应时保持窗口可用，写入结束前禁止关闭和重复操作。
        def write():
            try:
                result = fn(*args)
            except Exception as exc:
                result = False, f"设置失败：{exc}"
            self.after(0, self._finish, *result)

        threading.Thread(target=write).start()

    def _finish(self, ok, message):
        self._busy = False
        read_error = self.refresh()
        if not ok or not read_error:
            self.message.config(text=message, fg=OK if ok else BAD)

    def on_apply(self, limit):
        if limit >= 100:
            self.on_cancel()
        else:
            self._run(apply_limit, limit)

    def on_cancel(self):
        self._run(clear_limit)

    def refresh(self):
        if self._busy:
            return
        st = read_state()
        pct = st["pct"]
        self._draw_level(pct)
        limit = st["limit"]
        active = not st["error"] and st["gate"] == 1 and 0 < limit <= 100
        if st["ac"] is None:
            power = "电源状态未知"
        elif not st["ac"]:
            power = "正在使用电池"
        elif st["charging"] is None:
            power = "已接通电源"
        elif st["charging"]:
            power = "正在充电"
        elif pct == 100:
            power = "已充满"
        elif active and pct is not None and pct >= limit:
            power = "已达上限，停止充电"
        else:
            power = "已接通电源，未充电"
        self.power.config(text=power)

        selected = None
        if st["error"]:
            status = "无法读取充电上限"
        elif active:
            selected = limit if limit < 100 else None
            status = f"当前上限 {limit}%"
        elif limit == 0:
            selected = 100
            status = "未限制充电"
        else:
            status = "限充未生效"
        self.limit.config(text=status)
        state = "disabled" if st["error"] else "normal"
        for choice, button in self.btns.items():
            on = choice == selected
            button.config(state=state, bg=ACCENT if on else CARD, fg=CARD if on else FG,
                          disabledforeground=CARD if on else "#8c96a6",
                          activebackground="#0754ab" if on else "#e6eef9",
                          activeforeground=CARD if on else FG)
        self.cancel.config(state=state)
        self.reload.config(state="normal")
        self.message.config(text=st["error"] or "点击档位即可设置，选择 100% 可取消限充。",
                            fg=BAD if st["error"] else MUTED)
        return st["error"]


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        s = read_state()
        print({k: s[k] for k in ("pct", "limit", "gate", "romid", "platform",
                                 "ac", "charging", "error")})
        sys.exit(0)
    ctypes.windll.user32.SetProcessDPIAware()
    App().mainloop()
