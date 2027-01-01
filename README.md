<p align="center">
  <img src="assets/icon_source_800.png" width="64" height="64" alt="">
</p>

<h1 align="center">机械革命 / 同方限充工具</h1>

<p align="center">在 Windows 上为笔记本设置充电上限，电量达到 50%、60%、70%、80% 或 90% 时自动停充。</p>

<p align="center">
  <a href="https://github.com/colinzhaoxp/mechrevo-charge-limit/releases"><strong>下载 x64 测试版</strong></a> ·
  <a href="#快速开始">快速开始</a> ·
  <a href="#机型兼容性">机型支持</a> ·
  <a href="README_EN.md">English</a>
</p>

<p align="center">
  <img src="assets/tray-panel.png" width="368" alt="Windows 托盘版，电池正在充电，当前电量 64%，充电上限 80%">
</p>

**已在机械革命无界 15X（WUJIE15XA）上验证。** 该机型由固件保存上限，退出程序或重启电脑后限充仍然有效。其他型号请先核对[机型兼容性](#机型兼容性)。

## 快速开始

1. 从机械革命官网下载并安装对应机型的控制中心（含 EC 驱动），再安装 [Windows App Runtime 1.8（x64）](https://aka.ms/windowsappsdk/1.8/latest/windowsappruntimeinstall-x64.exe)。
2. 在 [Releases](https://github.com/colinzhaoxp/mechrevo-charge-limit/releases) 的 **Assets** 中下载 `ChargeLimit-windows-x64.zip`，完整解压后双击 `ChargeLimit.exe`。
3. 选择新的充电上限，点击底部出现的 **应用上限**。等待约 10 秒，确认面板显示「充电上限已生效」。

上图中，圆环里的 **64%** 是当前电量，右侧的 **80%** 是已生效的上限。只有选中不同的档位后，「应用上限」按钮才会出现。

### 托盘版常用操作

| 操作 | 方法 |
| --- | --- |
| 恢复充满 | 选择 **100%**，点击 **应用上限**。 |
| 查看或调整上限 | 悬停在托盘的蓝色电池图标上查看状态。左键打开面板，右键可预选档位。 |
| 设置开机自启动 | 勾选或取消勾选 **开机自启动**，点击 **完成** 保存并收起面板。 |
| 关闭面板 | 点击 × 或按 Esc，放弃本次自启动更改。 |
| 退出程序 | 右键托盘图标，选择 **退出**。 |

<details>
<summary>程序打不开，或登录后找不到托盘图标怎么办？</summary>

- **双击后无法启动** — 确认已安装 Windows App Runtime 1.8（x64），并将 `Microsoft.WindowsAppRuntime.Bootstrap.dll` 和 `ChargeLimit.exe` 放在同一目录。
- **登录后找不到图标** — 先查看任务栏右侧的「显示隐藏的图标」，再到 Windows「设置 → 应用 → 启动」检查启动项。
- **移动过程序** — 从新位置运行程序，确认已勾选「开机自启动」，再点击「完成」更新启动路径。

</details>

<details>
<summary>使用 Python 版（点击档位直接设置）</summary>

Python 版使用相同的控制中心驱动。安装带 tkinter 的 Python 3，下载并解压[项目源码](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip)，在项目根目录运行以下命令。

```powershell
pythonw 电池充电上限.pyw
```

<img src="assets/screenshot.png" width="440" alt="Python 版，电量已达到 50% 的充电上限">

点击 **100%** 或 **取消限充** 可恢复充满。点击 **刷新** 可重新读取状态。

</details>

## 机型兼容性

托盘版和 Python 版都通过驱动访问同方（Uniwill）嵌入式控制器（EC）。兼容性取决于具体机型和固件。

| 机械革命机型 | 当前支持情况 |
| --- | --- |
| 无界 15X（WUJIE15XA） | **已验证**，普通用户权限即可设置和取消上限。 |
| 无界 14 SE（7445HS） | 需要厂商 WMI 接口，当前版本暂不支持。 |
| 无界 14X（GX4HRXL / 14XA） | 控制器的访问方式不同，需要单独适配。 |
| 无界 14 Pro（WUJIE14 Series-HPT） | 尚未验证，建议先做只读自查。 |
| 星耀 14（P916F-STX） | 使用 ITE 控制器，与本工具不兼容。 |

部分 XMG、TUXEDO、Eluktronics、神舟和火影机型也使用同方方案。型号未列出时，请先做[只读自查](#只读自查)。

<details>
<summary>查看各机型的硬件接口和判断依据</summary>

- **无界 15X** 有 `ACPI\INOU0000` 设备。程序依次尝试 `\\.\ACPIDriver` 和 `\\.\ACPIH`，自查脚本通过读取 `0x0740` 判断通道 A 是否可用。独立的 WMI 邮箱 `AcpiTest_MULong.GetSetULong` 需要管理员权限，目前仅验证过读取。
- **无界 14 SE** 的 Windows 环境缺少 `INOU0000`，通过 `ACPI\PNP0C14\HWMI` 提供 `EmdAcpi_BatteryChargeRationing`。该接口需要管理员权限和实例级调用。
- **无界 14X** 存在 `INOU0000`，但 EC 使用独立的 4 KiB MMIO 窗口。
- **无界 14 Pro** 已知固件使用 `WMID.WMAA`，DSDT 中未发现 `INOU`。
- **星耀 14** 使用 Insyde H2O 固件和 ITE IT5571 EC，由 PMC2 接口控制双阈值。[第三方分析](https://github.com/YMGPwcca/Mechrevo-Xingyao-14)

</details>

## 找不到 EC 怎么办

若面板提示「无法读取 EC」且所有档位都呈灰色，请检查控制中心驱动是否与机型匹配，再点击右上角的 **刷新状态**。圆环显示的电量来自 Windows，读取充电上限还需要访问 EC。

### 只读自查

下载并解压[项目源码](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip)，在项目根目录打开 PowerShell，运行[自查脚本](tools/probe_charge_channels.ps1)。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/probe_charge_channels.ps1
```

- **通道 A 可用** 表示驱动能读取 EC。新机型仍需确认寄存器含义与实测机型一致。
- **仅通道 B 可用** 表示检测到了厂商 WMI 接口。托盘版和 Python 版都需要通道 A。
- **两个通道均不可用** 时，建议核对机型与驱动版本，优先使用厂商提供的电池管理功能。

需要协助判断时，请在 [GitHub Issues](https://github.com/colinzhaoxp/mechrevo-charge-limit/issues) 中附上完整的脚本输出。

## 实测结果与风险

在无界 15X（Ryzen 7 8745HS，BIOS N.1.14MRO50）上将上限设为 50%，关机并拔掉电源 10 分钟。重新接电后，电池从 48% 充到 50% 时停止充电。取消限充后，电池在 12 秒内恢复充电。[固件原理与实测记录](docs/FINDINGS.md)

本工具会写入未公开的 EC 寄存器。强行在不兼容的设备上启用充电阈值可能损伤电池，长期影响尚未验证。请使用对应机型的官方驱动。使用者自行承担风险，作者对硬件损坏或数据丢失免责。[Linux 内核文档](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html)

## 项目来源与许可

本项目基于 [Leo-stro/mechrevo-charge-limit](https://github.com/Leo-stro/mechrevo-charge-limit) 的限充方案和 Python 工具，新增了 [Win32 托盘程序与 WinUI 3 设置面板](native/)，采用 [MIT 许可证](LICENSE)。

<details>
<summary>从源码构建 Windows 托盘版</summary>

安装 Visual Studio 2022 和 Windows 11 SDK，在 x64 开发者 PowerShell 中进入项目根目录，执行以下命令。

```powershell
.\native\build.ps1
```

[构建脚本](native/build.ps1) 从 NuGet 获取依赖，将程序和运行库输出到 `dist`。托盘源码、图标、许可证或发布工作流的改动推送到 `main` 后，GitHub Actions 会生成 `build-` 开头的预发布版。发布 Release 时会按标签构建并附加 ZIP。[工作流](.github/workflows/windows-release.yml) · [构建记录](https://github.com/colinzhaoxp/mechrevo-charge-limit/actions/workflows/windows-release.yml)

</details>

感谢 [w568w](https://gist.github.com/w568w/957976b59906e0ce5d6c13ad342e1593) 的固件分析、[losewayy](https://github.com/losewayy/uniwill-ec-charge-limit) 的驱动协议研究，以及 [ArchWiki](https://wiki.archlinux.org/title/Mechrevo_WUJIE14X)、[TUXEDO](https://github.com/tuxedocomputers/tuxedo-drivers) 和 [Linux 内核文档](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html) 提供的技术资料。
