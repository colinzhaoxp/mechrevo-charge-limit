<p align="center">
  <img src="assets/icon_source_800.png" width="64" height="64" alt="">
</p>

<h1 align="center">Battery Charge Limit</h1>

<p align="center">Stop charging at 50%, 60%, 70%, 80% or 90% on compatible Mechrevo and TongFang laptops running Windows.</p>

<p align="center">
  <a href="https://github.com/colinzhaoxp/mechrevo-charge-limit/releases"><strong>Download x64 preview</strong></a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#compatibility">Compatibility</a> ·
  <a href="README.md">简体中文</a>
</p>

<p align="center">
  <img src="assets/tray-panel.png" width="368" alt="Windows tray panel showing a 64% battery level and an 80% charge limit">
</p>

**Tested on the Mechrevo WUJIE 15X (WUJIE15XA).** On this model, the firmware keeps the limit after you quit the app, restart the laptop or disconnect power. For other models, check [compatibility](#compatibility) first.

## Quick start

1. **Install the driver and runtime.** Mechrevo Control Console for your model includes the embedded controller (EC) driver. The tray app also requires [Windows App Runtime 1.8 (x64)](https://aka.ms/windowsappsdk/1.8/latest/windowsappruntimeinstall-x64.exe).
2. **Start the tray app.** Download `ChargeLimit-windows-x64.zip` from the **Assets** section of [Releases](https://github.com/colinzhaoxp/mechrevo-charge-limit/releases). Extract the entire ZIP and run `ChargeLimit.exe`.
3. **Set a limit.** Choose a new percentage, then click **应用上限** (Apply limit) when it appears. Allow about 10 seconds for confirmation.

The screenshot shows a battery level of **64%** inside the ring and an active limit of **80%** beside it. To restore full charging, select **100%** and click **应用上限**.

### Tray controls and startup

| Task | Action |
| --- | --- |
| Check status | Hover over the blue battery icon in the system tray. |
| Change the limit | Left-click the icon to open the panel or right-click to preselect a percentage. Confirm with **应用上限**. |
| Start at sign-in | Check or clear **开机自启动**. Click **完成** (Done) to save this preference and close the panel. Esc or × discards the change. |
| Quit | Right-click the icon and select **退出** (Exit). |

<details>
<summary>Troubleshoot startup and missing tray icons</summary>

- If the app fails to launch, check that Windows App Runtime 1.8 (x64) is installed and that `Microsoft.WindowsAppRuntime.Bootstrap.dll` is in the same folder as `ChargeLimit.exe`.
- If the tray icon is missing after sign-in, check the tray's hidden icons and Windows **Settings → Apps → Startup**.
- If you moved the app, run it from its new location, check **开机自启动** and click **完成** to update the saved path.

</details>

<details>
<summary>Use the Python utility instead</summary>

Install Python 3 with tkinter and the same EC driver. Extract the [source ZIP](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip) and run this command from the project folder.

```powershell
pythonw 电池充电上限.pyw
```

<img src="assets/screenshot.png" width="440" alt="Python utility showing charging stopped at the 50% limit">

Click a percentage to apply it directly. **100%** and **取消限充** (Clear limit) both restore full charging. **刷新** refreshes the status.

</details>

## Compatibility

Both apps require driver access to a TongFang (Uniwill) EC.

| Mechrevo model | Support |
| --- | --- |
| WUJIE 15X (WUJIE15XA) | **Verified.** Works with a standard Windows account. |
| WUJIE 14 SE (7445HS) | Unsupported. This model uses a vendor WMI interface. |
| WUJIE 14X (GX4HRXL / 14XA) | Requires a different way to access the EC. |
| WUJIE 14 Pro (WUJIE14 Series-HPT) | Unverified. Run the read-only check below. |
| Xingyao 14 (P916F-STX) | Incompatible ITE controller. |

Some XMG, TUXEDO, Eluktronics, Hasee and Huoying models also use Uniwill controllers. For unlisted models, run the [read-only check](#read-only-check) first.

### Read-only check

If you see a battery level alongside an EC error, check the driver for your model and click the refresh icon.

Extract the [source ZIP](https://github.com/colinzhaoxp/mechrevo-charge-limit/archive/refs/heads/main.zip) and run the [probe script](tools/probe_charge_channels.ps1) in PowerShell from the project folder.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/probe_charge_channels.ps1
```

| Result | What to do |
| --- | --- |
| Channel A available | The driver can read the EC. On unverified models, confirm the register layout before applying a limit. |
| Only channel B available | The probe found a vendor WMI interface. Both apps require channel A. |
| Neither available | Check your model and driver version. Use the manufacturer's charging controls if available. |

For help, attach the full probe output to a [GitHub issue](https://github.com/colinzhaoxp/mechrevo-charge-limit/issues).

<details>
<summary>Hardware details by model</summary>

- **WUJIE 15X** exposes `ACPI\INOU0000`. The probe checks channel A by reading `0x0740` through `\\.\ACPIDriver` or `\\.\ACPIH`. Only reads have been verified through the separate WMI mailbox, which requires administrator rights.
- **WUJIE 14 SE** exposes `EmdAcpi_BatteryChargeRationing` through WMI. It requires administrator rights and an instance-level call.
- **WUJIE 14X** exposes `INOU0000` and uses a separate 4 KiB MMIO window.
- **WUJIE 14 Pro** exposes `WMID.WMAA`. Its DSDT lacks `INOU`.
- **Xingyao 14** uses Insyde H2O firmware and an ITE IT5571 controller with two PMC2 thresholds. [Third-party findings](https://github.com/YMGPwcca/Mechrevo-Xingyao-14)

</details>

## Test results and risks

With a 50% limit set, the test WUJIE 15X (Ryzen 7 8745HS, BIOS N.1.14MRO50) stayed off and unplugged for ten minutes. When reconnected, it charged from 48% to 50% and stopped. Clearing the limit restored charging within 12 seconds. [Firmware details and test records](docs/FINDINGS.md)

Both apps write to undocumented EC registers. Unsupported charging thresholds can damage the battery. Long-term effects remain unknown. Use the official driver for your model and proceed at your own risk. [Linux kernel documentation](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html)

## Credits and license

This fork adds a [Win32 tray app and WinUI 3 panel](native/) to the charge-limit implementation and Python utility from [Leo-stro/mechrevo-charge-limit](https://github.com/Leo-stro/mechrevo-charge-limit). [MIT License](LICENSE)

Technical references include [w568w](https://gist.github.com/w568w/957976b59906e0ce5d6c13ad342e1593), [losewayy](https://github.com/losewayy/uniwill-ec-charge-limit), [ArchWiki](https://wiki.archlinux.org/title/Mechrevo_WUJIE14X), [tuxedo-drivers](https://github.com/tuxedocomputers/tuxedo-drivers) and the [Linux uniwill-laptop driver](https://docs.kernel.org/next/admin-guide/laptops/uniwill-laptop.html).

<details>
<summary>Build the Windows tray app from source</summary>

With the Windows 11 SDK installed, open a Visual Studio 2022 x64 Developer PowerShell in the project folder and run the build script.

```powershell
.\native\build.ps1
```

The [build script](native/build.ps1) fetches NuGet dependencies and writes the executable and bootstrap DLL to `dist`. [GitHub Actions](https://github.com/colinzhaoxp/mechrevo-charge-limit/actions/workflows/windows-release.yml) creates `build-` previews for relevant pushes to `main` and attaches the ZIP to published releases.

</details>
