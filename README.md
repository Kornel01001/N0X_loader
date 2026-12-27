<div align="center">

# N0X_loader

**An interactive alpine landscape for a native Windows loading screen.**

[Download for Windows x64](https://github.com/Kornel01001/N0X_loader/releases/latest/download/N0X_loader.exe) · [Build from source](#build-from-source) · [Explore the code](#explore-the-code)

<img src="docs/start.png" width="840" alt="The N0X logo surrounded by an orbit above a pine forest with three visual presets">

</div>

Move the pointer across the mountains. The foreground pines shift faster than the peaks in the distance. Choose **Lunar** to bring out the stars, or **Eclipse** to turn the orbit into a sunburst.

**Load module** starts a 3.6-second animation. The orbit fills in sync with the progress bar. This is a standalone UI demo. All three modules are visual presets, and the app runs offline without downloading or executing external code.

| Lunar · Loading | Eclipse · Complete |
| --- | --- |
| ![Lunar with the progress bar and a crescent above the logo](docs/loading.png) | ![Eclipse showing the completed orbit and wide wordmark](docs/done.png) |

## Run it

Download `N0X_loader.exe` from [Releases](https://github.com/Kornel01001/N0X_loader/releases/latest) and open it on Windows 10 or 11 x64. The artwork and C++ runtime are bundled in the executable.

- **Move the window** by dragging the landscape.
- **Cancel or go back** with `Esc`. The same key closes Settings.
- **Adjust motion** with the gear in the upper right. Background animation and cursor parallax have separate switches.
- **Pin the window** with Always on top. By default it stays above other windows only during the opening fade.

<details>
<summary>View Settings</summary>

![Settings for background animation, cursor parallax, logo width and window pinning](docs/settings.png)

Preferences apply to the current session.

</details>

## Build from source

Use Windows x64 with Visual Studio or Build Tools and the MSVC C++ x64 toolset. Open PowerShell in the repository root.

```powershell
.\build.ps1
.\build\N0X_loader.exe
```

The build uses C++20 and the installed Windows SDK. If the SDK is missing, the script downloads Microsoft’s SDK packages at version `10.0.26100.9457` from NuGet, verifies their SHA-256 hashes and extracts them into `.sdk`. Use `-SdkCache` and `-OutDir` to choose different paths.

## Explore the code

| File | What to look for |
| --- | --- |
| [ui.cpp](ui.cpp) | Custom Dear ImGui controls, orbital progress, layered motion and transitions |
| [ui.h](ui.h) | The three loading states, visual presets and animation parameters |
| [main.cpp](main.cpp) | Window placement, DPI scaling, the DirectComposition fade and the Direct3D 11 render loop |
| [app.rc](app.rc) | Embedded artwork, application icon and version metadata |
| [test.h](test.h) | Scripted UI checks, frame timing and screenshots |

The renderer waits for DXGI before drawing another frame. Minimizing the window suspends rendering. With both motion options disabled, an idle scene sleeps until the next interaction.

## UI checks

The optional test build requires an interactive Windows desktop. It exercises the three presets, loading and cancellation, settings and window restoration. It writes four BMP frames and a report in the working directory. The regular build writes no test files.

```powershell
.\build.ps1 -Tests -OutDir "$PWD\check"
Start-Process -FilePath "$PWD\check\N0X_loader.exe" -WorkingDirectory "$PWD\check" -Wait
Get-Content .\check\probe.txt
```

## Credits

The project bundles [Dear ImGui v1.92.9b](https://github.com/ocornut/imgui/tree/f1cc2ae15e53a861a874c3034aae6798fde194ab) under its [MIT license](imgui/LICENSE.txt). The DirectX 11 backend allows mipmap filtering for the landscape textures.
