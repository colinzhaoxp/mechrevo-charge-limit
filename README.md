<p align="center">
  <img src="assets/icon_source_800.png" width="64" height="64" alt="">
</p>

<h1 align="center">机械革命 / 同方笔记本充电上限</h1>

<p align="center">在 Windows 上可选 50% 至 90% 五档充电上限，选择 100% 可恢复充满。</p>

<p align="center">
  <a href="https://github.com/colinzhaoxp/mechrevo-charge-limit/releases"><strong>下载 Windows x64 测试版</strong></a> ·
  <a href="#机型兼容性">机型兼容性</a> ·
  <a href="#快速开始">快速开始</a> ·
  <a href="README_EN.md">English</a>
</p>

<p align="center">
  <img src="assets/tray-panel.png" width="368" alt="Windows 托盘面板，当前电量 64%，充电上限 80%">
</p>

本工具适用于搭载 Uniwill 嵌入式控制器（EC）的部分笔记本。在 **机械革命无界 15X** 上实测，固件会保存上限。退出程序、重启电脑或关机后拔掉电源，限充仍然生效。

本项目基于 [Leo-stro/mechrevo-charge-limit](https://github.com/Leo-stro/mechrevo-charge-limit)，沿用上游的 EC 限充方案和 Python 工具，新增 [Win32 托盘程序与 WinUI 3 设置面板](native/)。

## 快速开始

同一品牌的不同型号可能使用不同的 EC。首次设置前，请先核对[机型兼容性](#机型兼容性)。型号未列出时，先做[只读自查](#只读自查)。

### Windows 托盘版

1. **准备运行环境。** 从机械革命官网下载对应机型的控制中心，安装随附的 `UWACPIDriver.sys` 驱动。托盘版还需要 [Windows App Runtime 1.8（x64）](https://aka.ms/windowsappsdk/1.8/latest/windowsappruntimeinstall-x64.exe)。
2. **启动程序。** 从 [Releases](https://github.com/colinzhaoxp/mechrevo-charge-limit/releases) 下载 `ChargeLimit-windows-x64.zip`，完整解压后双击 `ChargeLimit.exe`。请将 `Microsoft.WindowsAppRuntime.Bootstrap.dll` 保留在同一目录。
3. **设置上限。** 选择 50%、60%、70%、80% 或 90%。选中新的档位后，点击底部的 **应用上限**。等待约 10 秒，在电量圆环旁确认当前上限。

| 操作 | 方法 |
| --- | --- |
| 查看状态 | 悬停在托盘的蓝色电池图标上查看电量和上限。左键打开面板，右键可预选档位。 |
| 恢复充满 | 选择 **100%**，点击 **应用上限**。 |
| 开机自启动 | 勾选或取消勾选 **开机自启动**，点击 **完成** 保存。启用后，登录 Windows 时程序会在托盘运行。 |
| 收起或退出 | 点击 × 或按 Esc 放弃本次自启动更改。右键托盘图标，选择 **退出** 可结束本次运行。 |

<details>
<summary>找不到托盘图标或开机自启动未生效</summary>

先检查任务栏右侧的「显示隐藏的图标」。自启动项记录的是程序完整路径，移动文件后，请在新位置重新打开程序，确认已勾选「开机自启动」并点击「完成」。如果曾在 Windows 设置中禁用该启动项，请在「应用 → 启动」中重新启用。

</details>

<details>
<summary><strong>Python 版</strong> · 点击档位直接设置</summary>

Python 版使用与托盘版相同的 EC 驱动。安装带有 tkinter 的 Python 3，下载并解压[项目源码](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip)，在项目根目录运行以下命令。

```powershell
pythonw 电池充电上限.pyw
```

<img src="assets/screenshot.png" width="440" alt="Python 界面，电量已达到 50% 的充电上限">

点击档位立即设置，点击 **100%** 或 **取消限充** 恢复充满。点击 **刷新** 可重新读取电量、供电状态和上限。

</details>

## 机型兼容性

本项目在 **机械革命无界 15X**（WUJIE15XA，Ryzen 7 8745HS，BIOS N.1.14MRO50）上完成实测。XMG、TUXEDO、Eluktronics 及部分神舟、火影机型也采用同方方案，具体支持情况取决于机型、固件与驱动通道。

| 机型 | 支持情况 | 依据 |
| --- | --- | --- |
| 无界 15X · WUJIE15XA | **实测可用** | ACPI 中存在 `INOU0000`，普通用户可通过驱动设置和取消上限。 |
| 无界 14 SE · 7445HS | 需厂商 WMI 接口 | Windows 下缺少 `INOU0000`，可见 `EmdAcpi_BatteryChargeRationing`。 |
| 无界 14X · GX4HRXL / 14XA | 需单独适配 | 存在 `INOU0000`，EC 使用独立的 4 KiB MMIO 窗口。 |
| 无界 14 Pro · WUJIE14 Series-HPT | 尚未验证 | 已知固件使用 `WMID.WMAA`，DSDT 中未发现 `INOU`。 |
| 星耀 14 · P916F-STX | 不兼容 | 使用 Insyde H2O 固件与 ITE IT5571 EC，采用另一套充电阈值接口。[第三方记录](https://github.com/YMGPwcca/Mechrevo-Xingyao-14) |

联想、戴尔、惠普、华硕、宏碁及苹果等使用其他 EC 方案的设备，请使用对应厂商的电池管理工具。

### 只读自查

下载并解压[项目源码](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip)，在项目根目录打开 PowerShell，运行[自查脚本](tools/probe_charge_channels.ps1)。脚本以只读方式检查机型、EC 寄存器快照和厂商 WMI 接口。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/probe_charge_channels.ps1
```

- **通道 A 可用** 表示驱动能够读回 `0x0740`。托盘版和 Python 版均使用该通道，正常运行时无需管理员权限。其他机型仍需核对寄存器含义。
- **仅通道 B 可用** 表示发现了厂商 WMI 接口。两个图形界面目前只支持通道 A，WMI 读写权限和参数取决于具体机型。
- **两个通道均不可用** 时，请先检查本机型号与控制中心驱动。反馈兼容性问题时，请附上脚本完整输出。[提交 Issue](https://github.com/colinzhaoxp/mechrevo-charge-limit/issues)

<details>
<summary>找不到 EC 时如何判断驱动和厂商接口</summary>

- **驱动通道。** 程序依次尝试 `\\.\ACPIDriver` 和 `\\.\ACPIH`。无界 15X 通过 `ACPI\INOU0000` 和 H2RAM 访问 `0x0700–0x07FF`。请从官方渠道安装对应机型的控制中心，避免转发或混用 OEM 内核驱动。另可参考开源控制中心 [OpenRevo](https://github.com/faintonce/open-revo)。
- **厂商电池类。** 无界 14 SE 的 `ACPI\PNP0C14\HWMI` 提供 `EmdAcpi_BatteryChargeRationing`。该机型需要管理员权限，先枚举实例，再在实例上调用 `Invoke-CimMethod`。实测 `SetBatteryChargeRationing(Data)` 接受 0–100，0 代表充满。其他型号需单独验证。
- **Uniwill WMI 邮箱。** `root\WMI` 下的 `AcpiTest_MULong.GetSetULong` 使用 AMW0/WMBC 链路。无界 15X 已通过管理员权限读回存储区 `0x087F`，写入路径尚未验证。
- **控制中心。** 部分机型的 `GCUService` 包含 `BatteryProtection2`、`SetBatteryChargingLimit_Up` 和 `ReadBatteryChargingLimit_Down` 等功能，控制中心界面可能隐藏了入口。
- **ITE 平台。** 星耀 14 通过 ITE PMC2 管理 T1/T2 双阈值，对应 EC XRAM `0x0D13`、`0x0D14` 以及端口 `0x68`、`0x6C`。Windows 下需要专用内核接口，本项目的 Uniwill 寄存器表仅适用于对应平台。

</details>

## 工作原理与实测

部分机型的控制中心仅提供 100%、80% 和 60% 三档。无界 15X 的固件还会检查平台标识和已存储的上限，单独更新实时上限可能无法启动限充。工具会短暂触发固件的保存逻辑，再恢复原平台值。之后由 EC 执行限充，应用可以退出。

| 无界 15X 测试场景 | 实测结果 |
| --- | --- |
| 从 48% 充电，上限设为 50% | 到 50% 时停止充电，`Charging=False`、`ChargeRate=0`。 |
| 重启，或关机拔掉电源 10 分钟 | 上限仍为 50%，无需后台程序或登录任务。 |
| 取消限充 | 12 秒内恢复充电，`ChargeRate=34034 mW`。 |

EC 由电池持续供电。电池完全耗尽后，如果设置丢失，可重新应用一次上限。

<details>
<summary>固件存储、取消限充与自动化验证</summary>

1. 核对 Uniwill 平台和可用通道，先只读并保存 `0x0770`、`0x07C3`、`0x07B9`、`0x0742` 的快照。
2. 将目标百分比写入实时上限 `0x07B9`。当 `0x07C3` 或 `0x0770` 为 4 或 5，或存储上限 `0x087F` 有效时，固件会执行限充控制循环。
3. 如果平台值需要临时切换，程序将 `0x07C3` 设为 `0x04`，保持 2.5 秒，再恢复原值并回读确认。实测机原值为 `0x07`，ROM ID `0x0770` 始终为 `0xFF`。
4. 等待约 7 秒，检查 `0x0742` 的 bit 2 与实时上限。可在电量低于上限时接通电源，观察到达目标值后的充电状态。
5. 取消时将实时上限清零，并再次触发存储，使固件同步清除已存上限。只关闭门控可能导致旧值残留，电池持续停充。

通过独立的 WMI 邮箱曾读回 `0x087F = 50`，与设定的 50% 一致。完整寄存器表、门控伪代码和测试记录见[技术笔记](docs/FINDINGS.md)。

</details>

<details>
<summary>源码构建、自动发布与上游文件</summary>

在安装了 Windows 11 SDK 的 Visual Studio 2022 x64 开发者 PowerShell 中，从项目根目录执行以下命令。脚本从 NuGet 获取依赖并将程序和运行库输出到 `dist`。

```powershell
.\native\build.ps1
```

推送到 `main` 的改动涉及托盘源码、应用图标、许可证或发布工作流时，GitHub Actions 会构建 `build-` 开头的预发布版。发布正式 Release 时，工作流按对应标签编译并附加 ZIP。[构建脚本](native/build.ps1) · [发布工作流](.github/workflows/windows-release.yml) · [构建记录](https://github.com/colinzhaoxp/mechrevo-charge-limit/actions/workflows/windows-release.yml)

本仓库的[源码 ZIP](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip) 包含托盘版和 Python 版。以下为 Leo-stro 上游文件直链，中文文件名已做 URL 编码。

[说明](https://raw.githubusercontent.com/Leo-stro/mechrevo-charge-limit/main/README.md) · [技术记录](https://raw.githubusercontent.com/Leo-stro/mechrevo-charge-limit/main/docs/FINDINGS.md) · [Python 工具](https://raw.githubusercontent.com/Leo-stro/mechrevo-charge-limit/main/%E7%94%B5%E6%B1%A0%E5%85%85%E7%94%B5%E4%B8%8A%E9%99%90.pyw) · [自查脚本](https://raw.githubusercontent.com/Leo-stro/mechrevo-charge-limit/main/tools/probe_charge_channels.ps1) · [上游 ZIP](https://github.com/Leo-stro/mechrevo-charge-limit/archive/refs/heads/main.zip)

</details>

## 风险与免责

本工具基于社区逆向研究，操作未公开的 EC 寄存器，写入范围为运行时 RAM 和固件管理的上限存储区。请避免盲刷 BIOS、EC 或使用通用工具强行写入。部分设备的充电阈值接口存在实现缺陷，强制启用可能损伤电池。[Linux 内核文档](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html)

无界 15X 实测限充可逆，测试期间温度和风扇正常。其他机型和长期使用仍存在不确定性。使用者自行承担风险，作者对硬件损坏或数据丢失免责。

## 致谢与许可

- EC 充电控制逻辑与门控条件的逆向分析来自 [w568w](https://gist.github.com/w568w/957976b59906e0ce5d6c13ad342e1593)。
- 驱动 IOCTL 协议与门控方案参考 [losewayy/uniwill-ec-charge-limit](https://github.com/losewayy/uniwill-ec-charge-limit)。
- 临时切换平台值以触发固件存储的方法参考 [ArchWiki · Mechrevo WUJIE14X](https://wiki.archlinux.org/title/Mechrevo_WUJIE14X)。
- WMI 邮箱协议和寄存器定义参考 [tuxedo-drivers](https://github.com/tuxedocomputers/tuxedo-drivers) 和 [Linux uniwill-laptop 驱动文档](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html)。

本项目采用 [MIT 许可证](LICENSE)。
