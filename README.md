<div align="center">
  <img
    src="src/HaloDesktop/Assets/halo-mark.png"
    alt="Halo Ember logo"
    width="180"
    height="180"
  >

  <h1>Halo Ember</h1>

  <p>
    <strong>The experimental Windows app for Halo.</strong>
  </p>

  <p>
    Halo Ember is where new ideas for Halo on Windows are tried first, written in C++ with WinUI 3 and playing through libmpv, with no browser or web view inside. It works with a Halo server or entirely on its own, and it is planned to ship with Last Video Player once it is ready.
  </p>

  <p>
    <a href="https://github.com/xMags/Halo-Ember/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/xMags/Halo-Ember?style=for-the-badge&labelColor=20232a&color=FF6A3D&label=release"></a>
    <img alt="Platform" src="https://img.shields.io/badge/platform-Windows%2011%20x64%20%7C%20ARM64-FF6A3D?style=for-the-badge&labelColor=20232a">
    <img alt="UI" src="https://img.shields.io/badge/ui-WinUI%203-E5484D?style=for-the-badge&labelColor=20232a">
    <img alt="Playback" src="https://img.shields.io/badge/playback-libmpv-16A34A?style=for-the-badge&labelColor=20232a">
    <img alt="Status" src="https://img.shields.io/badge/status-experimental-EAB308?style=for-the-badge&labelColor=20232a">
  </p>

  <p>
    <a href="https://halo.lastprojects.com/#desktop">Website</a> ·
    <a href="https://lastprojects.com/docs/halo/halo-ember">Guide</a> ·
    <a href="https://github.com/xMags/Halo">Halo</a> ·
    <a href="#download">Download</a> ·
    <a href="#build-from-source">Build from source</a> ·
    <a href="#license">License</a>
  </p>
</div>

<p align="center">
  <img src=".github/screenshots/home.png" alt="Halo Ember's Home page" width="900">
</p>

## Download

Get the latest installer from the [releases page](https://github.com/xMags/Halo-Ember/releases/latest), the ARM64 one for ARM devices. It needs Windows 11. The installer is not code-signed, so SmartScreen may warn before it runs: choose **More info**, then **Run anyway**.

Signing in, adding addons, shortcuts and where your data lives are covered in the [Halo Ember guide](https://lastprojects.com/docs/halo/halo-ember). The Halo server and the other apps live in [xMags/Halo](https://github.com/xMags/Halo).

## Build from source

You need Visual Studio 2026 with **Desktop development with C++** and **C++/WinRT**, and PowerShell 7. Copy `src\HaloDesktop\Config\ServerConfig.example.h` to `ServerConfig.local.h` beside it and set your server address there; Git ignores that file. Then, from the repository root:

```powershell
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild `
  -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1

& $msbuild "Halo-Desktop.slnx" -t:Restore -p:RestorePackagesConfig=true -p:Configuration=Debug -p:Platform=x64
& ".\tools\fetch-mpv.ps1"
& ".\tools\Build-VulkanLoader.ps1"
& $msbuild "Halo-Desktop.slnx" -p:Configuration=Debug -p:Platform=x64 -m -v:m
& ".\x64\Debug\HaloDesktop\HaloDesktop.exe"
```

Use `-Platform ARM64` with the scripts and the build for ARM devices. `tools\Build-Installer.ps1 -Version X.Y.Z` builds the installer with Inno Setup 6. For a test server with sample data, see the [Halo repository](https://github.com/xMags/Halo).

## License

Halo Ember is **source available, not open source**, under the [Last Projects License 1.0](LICENSE): personal, noncommercial study, building, running and modification are allowed; everything else needs permission from `info@lastprojects.com`. Installed builds are also covered by the [End-User Terms](licenses/TERMS.txt), and third-party components keep [their own licenses](licenses/THIRD-PARTY-NOTICES.txt).

Bug reports with clear steps to reproduce are welcome. Code contributions need a Contributor License Agreement first.

## Credits

[cryguy/halo](https://github.com/cryguy/halo) for the original Halo project, [Stremio](https://www.stremio.com/) for the addon protocol, [mpv](https://mpv.io/) for playback, and Microsoft for C++/WinRT, WinUI 3 and the Windows App SDK. This product uses the TMDB API but is not endorsed or certified by TMDB.
