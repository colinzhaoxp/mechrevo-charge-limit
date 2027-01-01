<p align="center">
  <img src="assets/icon_source_800.png" width="64" alt="">
</p>

<h1 align="center">Battery Charge Limit</h1>

<p align="center">Set a charging limit on Windows for compatible Mechrevo and other TongFang (Uniwill) laptops.</p>

<p align="center">
  <a href="https://github.com/colinzhaoxp/mechrevo-charge-limit/releases"><strong>Download for Windows x64 (preview)</strong></a> ·
  <a href="#compatibility">Compatibility</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="README.md">简体中文</a>
</p>

<p align="center">
  <img src="assets/tray-panel.png" width="368" alt="Windows tray panel showing a 64% battery level and an 80% charge limit">
</p>

Tested on the **Mechrevo WUJIE 15X** (WUJIE15XA, Ryzen 7 8745HS, BIOS N.1.14MRO50). The firmware kept the limit across restarts, shutdowns and unplugging, even with the app closed.

This fork adds a [Win32 tray app and WinUI 3 panel](native/) to the charge-limit implementation and Python utility from [Leo-stro/mechrevo-charge-limit](https://github.com/Leo-stro/mechrevo-charge-limit).

## Quick start

1. **Check your model.** Both apps use a compatible embedded controller (EC) driver. On the tested model, Mechrevo Control Console provides `UWACPIDriver.sys`. For other models, run the [read-only check](#compatibility) first.
2. **Install the runtime.** The tray app requires [Windows App Runtime 1.8 (x64)](https://aka.ms/windowsappsdk/1.8/latest/windowsappruntimeinstall-x64.exe).
3. **Run the tray app.** Download `ChargeLimit-windows-x64.zip` from [Releases](https://github.com/colinzhaoxp/mechrevo-charge-limit/releases). Extract the entire ZIP and run `ChargeLimit.exe`. Keep `Microsoft.WindowsAppRuntime.Bootstrap.dll` beside the executable.
4. **Set the limit.** Choose 50%, 60%, 70%, 80% or 90%, then click **应用上限** (Apply limit). Allow about 10 seconds for confirmation. To restore full charging, select **100%** and apply it.

Left-click the tray icon to open the panel, or right-click to preselect a percentage. **应用上限** appears when you select a different limit. The panel shows the active limit beside the battery gauge.

**Start at sign-in** is optional. Check or clear **开机自启动**, then click **完成** (Done) to save. After moving the executable, save again from its new location. Closing with × or Esc discards changes to the startup preference. **退出** (Exit) ends the current tray session and preserves that preference.

<details>
<summary>Use the standalone Python utility</summary>

With Python 3, tkinter and the same EC driver installed, run this command from the repository root.

```powershell
pythonw 电池充电上限.pyw
```

Click a percentage to apply it immediately. **100%** and **取消限充** (Clear limit) both clear the live and stored limits.

<img src="assets/screenshot.png" width="440" alt="Python utility showing charging stopped at the 50% limit">

</details>

## Compatibility

The EC platform varies even within a single product line. Some XMG, TUXEDO, Eluktronics, Hasee and Huoying laptops also use Uniwill firmware. For Lenovo, Dell, HP, ASUS, Acer and Apple devices, use the manufacturer's charging controls.

| Mechrevo model | Status | Hardware or driver evidence |
| --- | --- | --- |
| WUJIE 15X (WUJIE15XA) | Verified | Uniwill EC, AMI BIOS and `INOU0000`. The driver works without administrator rights. |
| WUJIE 14 SE (7445HS) | Vendor WMI available | Windows exposes `EmdAcpi_BatteryChargeRationing` via `ACPI\PNP0C14\HWMI` but lacks the `INOU0000` device. |
| WUJIE 14X (GX4HRXL / 14XA) | Different access path | `INOU0000` is present. The EC uses a separate 4 KiB MMIO window. |
| WUJIE 14 Pro (WUJIE14 Series-HPT) | Likely incompatible | The DSDT exposes `WMID.WMAA` without `INOU`. Compatibility remains unconfirmed. |
| Xingyao 14 (P916F-STX) | Incompatible | Insyde H2O and an ITE IT5571 controller use PMC2 thresholds. [Third-party findings](https://github.com/YMGPwcca/Mechrevo-Xingyao-14) |

### Read-only check

Run the following command from the repository root. The script reports your model and available interfaces without changing EC registers, the Windows registry or power settings. [Probe source](tools/probe_charge_channels.ps1)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/probe_charge_channels.ps1
```

- **Channel A** checks whether `\\.\ACPIDriver` or `\\.\ACPIH` can read `0x0740`. A successful read confirms driver access. Verify the register layout for your model before applying a limit.
- **Channel B** lists vendor battery classes in `root\WMI`. Both apps require channel A. The WMI findings are for diagnostics and research.

For help identifying a model, include the full probe output in a [GitHub issue](https://github.com/colinzhaoxp/mechrevo-charge-limit/issues).

## Technical details

<details>
<summary>How the firmware stores the limit and what was verified</summary>

On the WUJIE15XA, the firmware uses the live limit at `0x07B9` when the platform value or ROM ID equals 4 or 5, or when a valid limit is stored at `0x087F`. The factory values (`0x07C3 = 0x07`, `0x0770 = 0xFF`) explain why the OEM switch can have no effect with an empty stored limit.

The utility sets the live limit and briefly sets `0x07C3` to `0x04` for 2.5 seconds so the firmware saves it. It restores and verifies the original platform value, then waits seven seconds to check bit 2 of `0x0742`. The ROM ID stays at `0xFF`. Clearing the limit repeats the storage cycle with a value of zero.

After a shutdown and ten minutes unplugged, the test laptop charged from 48% to exactly 50% (`Charging=False`, `ChargeRate=0`). Clearing the limit restored charging within 12 seconds. The [register map and test results](docs/FINDINGS.md) include the firmware logic and readback data.

</details>

<details>
<summary>Alternative interfaces and model-specific findings</summary>

- On the WUJIE 14 SE (7445HS), `EmdAcpi_BatteryChargeRationing` requires administrator rights and an instance-level `Invoke-CimMethod` call. The tested `SetBatteryChargeRationing(Data)` encoding uses percentages from 0 to 100, with 0 restoring full charging. Verify each model independently.
- The Uniwill `AcpiTest_MULong.GetSetULong` mailbox requires administrator rights. Read-only tests confirmed the stored value at `0x087F`. Writes over this interface remain unverified.
- Some OEM `GCUService` versions implement `BatteryProtection2` with upper and lower limits even when the control center hides them. Direct EC access on the tested platform depends on `INOU0000` and an H2RAM driver.
- The Xingyao 14 uses T1/T2 thresholds at `0x0D13` and `0x0D14` via ports `0x68` and `0x6C`. This requires kernel-mode port access and a different protocol.

</details>

<details>
<summary>Build and release the Windows app</summary>

Run `.\native\build.ps1` in a Visual Studio 2022 x64 Developer PowerShell with the Windows 11 SDK. The script downloads its NuGet dependencies and places the executable and bootstrap DLL in `dist`.

[GitHub Actions](https://github.com/colinzhaoxp/mechrevo-charge-limit/actions/workflows/windows-release.yml) creates a `build-` prerelease when a push to `main` changes the tray app, icon, license or release workflow. Publishing a release builds the tagged commit and attaches the ZIP.

</details>

## Hardware risks

The apps write to undocumented EC registers. The tested procedure changes volatile RAM and the stored limit without flashing firmware. Forcing unsupported thresholds can damage the battery. Long-term effects remain unknown. Use the correct OEM driver for your model and avoid redistributed kernel drivers, generic EC writers and speculative BIOS or EC flashes. Use at your own risk.

## Credits and license

[w568w](https://gist.github.com/w568w/957976b59906e0ce5d6c13ad342e1593) ·
[losewayy/uniwill-ec-charge-limit](https://github.com/losewayy/uniwill-ec-charge-limit) ·
[ArchWiki: Mechrevo WUJIE14X](https://wiki.archlinux.org/title/Mechrevo_WUJIE14X) ·
[tuxedo-drivers](https://github.com/tuxedocomputers/tuxedo-drivers) ·
[Linux `uniwill-laptop` driver](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html)

[MIT License](LICENSE)
