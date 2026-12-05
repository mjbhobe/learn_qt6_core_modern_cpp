# Qt 6 Core and Modern C++, Lesson 2: Installing Qt 6, Clang, CMake and Ninja

*Part 1: Environment and Tooling · Lesson 2 of 44*

Time to get our hands dirty. By the end of this lesson you'll have Qt 6.12, Qt Creator, a C++23-capable clang, CMake and Ninja installed and checked from a terminal.

Here's the plan:

1. Get a Qt account and download Qt's online installer.
2. Install the compiler, debuggers and a few helpers. This is the only part that differs by OS, so just read the section for yours.
3. Run the Qt installer and pick components. Same steps for everyone.
4. Verify the whole setup from a terminal.

The screenshots come from my Manjaro KDE machine. The installer looks the same on Windows and macOS, apart from a few component names, and I'll point those out.

Grab a decent internet connection. Qt plus tools comes to a few gigabytes.

---
## The shopping list 🛒

Here's what we're installing and the versions current as I write this (December 2026):

- **Qt 6.12.1**: released November 24, 2026. Qt 6.12 is an LTS release with standard support until September 30, 2031. Any later 6.12.x patch release is fine.
- **Qt Creator 21**: released November 23, 2026. The installer gives you the latest version automatically.
- **clang++**: from your OS on Linux and macOS, and from Qt's llvm-mingw kit on Windows.
- **CMake and Ninja**: from Qt's installer on every OS, so we all run the same versions.

A quick word on two terms we'll keep using:

- A **toolchain** is the set of programs that turn source into an executable: compiler, linker, and the standard library that ships with them.
- The **C++ standard library** (the STL and friends) is not part of the compiler itself. On Linux, clang uses GCC's library, **libstdc++**. On macOS and on Windows llvm-mingw, clang uses LLVM's library, **libc++**. This matters for `std::print`, as you'll see.

### Will `std::print` work for me?

`std::print` and `std::println` live in the `<print>` header (C++23). Here's where support stands:

- **libstdc++** (Linux): available from **GCC 14**. You need GCC 14 or newer *installed*, even though you compile with clang.
- **libc++** (Windows llvm-mingw): complete from **libc++ 18**. Qt's llvm-mingw kit for Qt 6.12 is LLVM 22.1.7, so we're well covered.
- **Apple libc++** (macOS): needs **Xcode 15.3 or later** (Xcode 16 for the terminal-sync part). Qt 6.12 already requires Xcode 16, so you're fine.

> **Windows heads-up:** Qt's installer also offers a plain **MinGW** kit, which uses GCC rather than clang. Don't pick it for this series. With GCC 14's MinGW build, `std::print` needs an extra `-lstdc++exp` link flag on Windows. The llvm-mingw kit has no such catch.

---

## Step 1: Get a Qt account and the online installer

Qt's online installer needs a free **Qt account**. It's a one-time sign-up.

1. Go to the Qt open-source download page: <https://www.qt.io/download-qt-installer-oss>
![Qt Download Page](images/qt_installer_page.png)
2. Create a Qt account if you don't have one, and confirm the email. Click the _Login_ link you see in the top right corner of the image and sign-up for a new account.
3. Download the online installer for your OS.
*  Click on the image for your OS - for example, for my Manjaro machine I clicked the _Linux x64_ image. 
* Then click the "Qt Online Installer for Linux (x64)" button (you will see a similar button for your OS). 
* Save the installer to any convenient location on disk. I saved mine in the `~/Downloads` folder.

The macOS installer is named "x64" but installs Qt builds that run natively on Apple Silicon too.

**Don't run it yet.** We'll install the compilers first & then come back to the installer.

---

## Step 2: Install the compiler, debuggers and helpers

> [!Note]
>
> Jump to your OS, then carry on at Step 3.

### Manjaro KDE

Manjaro is a rolling release, so its clang and GCC are recent. Arch Linux, which Manjaro tracks, had clang **23.1.5** in its repositories as of November 13, 2026. Manjaro's stable branch usually trails Arch by a couple of weeks, so you may see a slightly older clang. Anything from clang 18 up handles everything in this series.

Open Konsole and run:

```bash
sudo pacman -Syu
sudo pacman -S --needed base-devel clang lldb gdb xcb-util-cursor
```

What each package is for:

- `base-devel`: GCC, make and friends. We need GCC for its **libstdc++** headers, which clang uses on Linux.
- `clang`: the compiler.
- `lldb` and `gdb`: debuggers. We'll use GDB in Qt Creator on Linux, but having LLDB around doesn't hurt.
- `xcb-util-cursor`: a small X11 library that Qt 6 apps (including the installer and Qt Creator) need. KDE usually has it already; `--needed` skips anything installed.

> [!Warning]
> **Don't install Qt from pacman** for this series. We want the same Qt version on every OS, and that means Qt's own installer.

### Debian and Ubuntu

You'll need a release with **GCC 14 or newer** for `std::print`:

- **Debian 13 (trixie)** or newer.
- **Ubuntu 26.04 LTS** or newer. Its default clang is 21.
- **Ubuntu 24.04 LTS** works too, with one extra package (see below). Its default clang is 18 and default GCC is 13, with GCC 14 available.

Debian 12 and Ubuntu 22.04 ship GCC 12 and GCC 11. They can run Qt 6.12, but `<print>` won't be found. If that's you, either upgrade or use a newer GCC from your distro's backports.

```bash
sudo apt update
sudo apt install build-essential clang lldb gdb libxcb-cursor0 libxkbcommon-x11-0
```

On **Ubuntu 24.04 only**, add GCC 14's C++ library headers:

```bash
sudo apt install g++-14
```

> **Ubuntu 24.04 gotcha:** clang picks the *newest* GCC it can find on the system. Ubuntu 24.04 often has GCC 14's runtime installed but not its headers, so clang goes looking for headers that aren't there. The symptom is `fatal error: 'iostream' file not found`. Installing `g++-14` fixes both that and `std::print`.

### Fedora

Fedora 43 ships GCC 15.2, so any current Fedora covers `std::print`.

```bash
sudo dnf install gcc-c++ clang lldb gdb xcb-util-cursor libxkbcommon-x11
```

### Windows 11

Nothing to install here. On Windows, the Qt installer downloads the whole toolchain for us in Step 3. No Visual Studio, no MSYS2, no separate LLVM download 😃.

What we'll get is **llvm-mingw**, a clang-based toolchain for Windows. It uses clang as the compiler, LLVM's `lld` as the linker, **libc++** as the standard library, and the MinGW-w64 headers to talk to Windows. It also includes the **LLDB** debugger. Qt ships a prebuilt Qt for it. For Qt 6.12, Qt's repository lists it as **LLVM-MinGW 22.1.7 64-bit**.

### macOS

On macOS, clang comes from Apple's **Xcode**. Qt 6.12 needs **Xcode 16 or newer** (macOS 15 SDK) to build, and your apps run on macOS 14.4 or newer.

1. Install **Xcode** from the Mac App Store. Get the full Xcode, not only the Command Line Tools; Qt's macOS support expects it.
2. Launch Xcode once and let it install its extra components. Then quit it.
3. In Terminal, point the command-line tools at Xcode and accept the license:

```bash
sudo xcode-select --switch /Applications/Xcode.app/Contents/Developer
sudo xcodebuild -license accept
```

Xcode includes clang, libc++ and the **LLDB** debugger. Nothing else to install for the compiler.

---

## Step 3: Run the Qt installer and pick components

This part is the same on every OS. Only a few component names differ, and I'll call them out as we go.

### Start the installer

- **Linux**:

  ```bash
  cd ~/Downloads
  chmod +x qt-online-installer-linux-x64-online.run
  ./qt-online-installer-linux-x64-online.run
  ```

- **Windows**: double-click `qt-online-installer-windows-x64-online.exe`.
- **macOS**: open `qt-online-installer-macOS-x64-online.dmg`, then run the installer app inside it.

### Walk through the pages

1. **Login**: your Qt account email and password.
2. **Open Source Obligations**: tick the box that you've read the obligations, and say whether you're an individual or a company. We're using Qt under its open-source licenses (mostly LGPLv3 for the modules in this series).
3. **Contribute to Qt Development**: pick either option. It only affects anonymous usage stats.
4. **Installation Folder**: keep the default folder and choose **Custom installation**.
   - Linux: `/home/<you>/Qt`
   - Windows: `C:\Qt`. Keep it short and free of spaces.
   - macOS: `/Users/<you>/Qt`
5. **Select Components**: covered just below.
6. **License Agreement**, then **Ready to Install**.

![Qt Installer, with installation optons](images/qt_installer_app-1.png)

**Why custom?** The "Qt for desktop development" shortcut picks a default compiler for you. On Windows that's the GCC-based MinGW, which isn't what we want. Custom installation keeps us in control on every OS.

### Select components

Under **Qt > Qt 6.12.1**, tick the prebuilt Qt for your OS:

- **Linux**: **Desktop** (it may say "Desktop gcc 64-bit").
- **Windows**: **LLVM-MinGW 22.1.7 64-bit** (or whatever LLVM-MinGW version your installer lists). **Untick MinGW 15.1.0 64-bit** and **any MSVC entries** if they're ticked.
- **macOS**: **macOS**. This build contains both Intel and Apple Silicon code.

Optional on every OS: **Qt Debug Information Files**, if you want to step into Qt's own code in the debugger. It's big; you can add it later.

Under **Qt > Developer and Designer Tools**, tick:

- **Qt Creator 21.x** (ticked and locked by default)
- **CMake**
- **Ninja**
- **Windows only: LLVM-MinGW 22.1.7 64-bit**. Yes, it appears here too. *This* one is the compiler toolchain itself; the one under Qt 6.12.1 is the Qt libraries built with it. You need both.

![Qt Components to Choose](images/qt_components_to_install.png)

Leave everything else unticked. We'll add extra modules (Qt HTTP Server, for example) when a lesson needs them.

Keep clicking Next (License Agreement), Next (Installation Summary) & click Install button on this page to kick off the install. 

> [!Note]
> The install is quite huge and will take some time depending on your internet speed. Here is where the coffee comes in handy. Relax & enjoy the coffee till the install completes ☕☕☕😊. 

### A note for Linux users: "the Qt build says gcc?"

Good catch. Qt's Linux binaries are compiled with GCC, but clang on Linux uses the same standard library and the same binary interface. Our clang-compiled code links against GCC-built Qt without any fuss.

### Where things landed

You should now have folders like these. Check the exact names, especially on Windows, because the toolchain folder name follows the LLVM version.

- **Linux**: Qt in `~/Qt/6.12.1/gcc_64`, tools in `~/Qt/Tools` (CMake, Ninja, QtCreator).
- **Windows**: Qt in `C:\Qt\6.12.1\llvm-mingw_64`, the clang toolchain in `C:\Qt\Tools\llvm-mingw2217_64`, plus `C:\Qt\Tools\CMake_64`, `C:\Qt\Tools\Ninja` and `C:\Qt\Tools\QtCreator`.
- **macOS**: Qt in `~/Qt/6.12.1/macos`, tools in `~/Qt/Tools`, and Qt Creator at `~/Qt/Qt Creator.app`.

---

## Verify the install (everyone)

Before we touch Qt Creator, let's prove from a terminal that each piece works. If something's broken, it's much easier to spot here than inside an IDE.

We'll check four things:

1. clang runs and reports its version.
2. CMake and Ninja from Qt's install run.
3. Qt 6.12.1 is where we expect it.
4. A tiny C++23 program using `std::println` compiles and runs.

### Linux (Manjaro, Debian, Ubuntu, Fedora)

Run these commands one-by-one from your command line, or paste these in a script, such as `check_install.sh` (I prefer the script 😊)

```bash
# 1. Compiler
clang++ --version

# 2. Qt's CMake and Ninja
~/Qt/Tools/CMake/bin/cmake --version
~/Qt/Tools/Ninja/ninja --version

# 3. Qt itself
~/Qt/6.12.1/gcc_64/bin/qtpaths --qt-version

# 4. std::print probe
mkdir -p ~/qt-probe && cd ~/qt-probe
cat > print_probe.cpp <<'EOF'
#include <print>

int main()
{
    std::println("std::print works. __cplusplus = {}", __cplusplus);
}
EOF
clang++ -std=c++23 print_probe.cpp -o print_probe && ./print_probe
```

After running the script in your terminal, you should see something like this, apart from other lines.

```text
std::print works. __cplusplus = 202302
```

`202302` is the value compilers report for C++23. If you see this line, then congratulations! You have a working C++ 23 compiler installed.

![Script run output](images/check-install-script-run.png)

### Windows 11 (PowerShell)

Adjust the toolchain folder name if yours differs:

```powershell
# Put the llvm-mingw toolchain first on PATH, for this window only
$env:PATH = "C:\Qt\Tools\llvm-mingw2217_64\bin;$env:PATH"

# 1. Compiler
clang++ --version

# 2. Qt's CMake and Ninja
C:\Qt\Tools\CMake_64\bin\cmake.exe --version
C:\Qt\Tools\Ninja\ninja.exe --version

# 3. Qt itself
C:\Qt\6.12.1\llvm-mingw_64\bin\qtpaths.exe --qt-version

# 4. std::print probe
mkdir $HOME\qt-probe -Force; cd $HOME\qt-probe
@'
#include <print>

int main()
{
    std::println("std::print works. __cplusplus = {}", __cplusplus);
}
'@ | Set-Content -Encoding utf8 print_probe.cpp
clang++ -std=c++23 print_probe.cpp -o print_probe.exe; .\print_probe.exe
```

`clang++ --version` should mention a target like `x86_64-w64-windows-gnu`. That `windows-gnu` part tells you it's the MinGW flavor, not MSVC.

We only change `PATH` inside this PowerShell window. Qt Creator manages its own environment, so there's no need to touch your system `PATH`.

[SCREENSHOT 5: PowerShell on Windows 11 showing the output of all four checks]

### macOS (Terminal)

```bash
# 1. Compiler
clang++ --version

# 2. Qt's CMake and Ninja
~/Qt/Tools/CMake/CMake.app/Contents/bin/cmake --version
~/Qt/Tools/Ninja/ninja --version

# 3. Qt itself
~/Qt/6.12.1/macos/bin/qtpaths --qt-version

# 4. std::print probe
mkdir -p ~/qt-probe && cd ~/qt-probe
cat > print_probe.cpp <<'EOF'
#include <print>

int main()
{
    std::println("std::print works. __cplusplus = {}", __cplusplus);
}
EOF
clang++ -std=c++23 print_probe.cpp -o print_probe && ./print_probe
```

On macOS, `clang++ --version` says "Apple clang". Apple numbers its clang differently from upstream LLVM, so don't compare the two version numbers directly.

---

## Your environment card

Write these down somewhere (a text file in your home folder is fine). Later lessons refer back to them by name, so when I say "your Qt prefix", you'll know exactly what to type.

- **Qt version**: `6.12.1`
- **Qt prefix** (the folder containing Qt's `bin`, `lib` and `include`):
  - Linux: `~/Qt/6.12.1/gcc_64`
  - Windows: `C:\Qt\6.12.1\llvm-mingw_64`
  - macOS: `~/Qt/6.12.1/macos`
- **Compiler**: the output of `clang++ --version`
- **Toolchain folder** (Windows only): `C:\Qt\Tools\llvm-mingw2217_64`
- **Maintenance Tool**:
  - Linux: `~/Qt/MaintenanceTool`
  - Windows: `C:\Qt\MaintenanceTool.exe`
  - macOS: `~/Qt/MaintenanceTool.app`

---

## Adding things later

Our install is deliberately lean. As the series goes on, we'll add pieces on top of it. Here's how that will work, so future lessons can keep their setup notes short.

### Extra Qt modules: the Maintenance Tool

Qt Core, SQL, XML, Network, Concurrent and Test are all part of the base install you just did. A few later lessons need add-on modules, such as **Qt HTTP Server** in Lesson 38.

To add one with the graphical tool:

1. Run the Maintenance Tool from your environment card.
2. Sign in, choose **Add or remove components**.
3. Expand **Qt > Qt 6.12.1 > Additional Libraries**, tick the module, and finish.

![Maintenance Tool, Add or remove components, with Qt 6.12.1](images/maintenance-tool-add-remove-components.png)

When a lesson needs a new module, it'll just say something like "add **Qt HTTP Server** with the Maintenance Tool" and move on.

### Updating Qt

When Qt 6.12.2 lands (planned for January 2027), open the Maintenance Tool and choose **Update components**. Or from a terminal:

```bash
~/Qt/MaintenanceTool update
```

After a Qt update, your Qt prefix folder name changes (for example `6.12.2`), so update your environment card.

### Third-party libraries: CMake does the downloading

For non-Qt libraries, like **spdlog** for logging (Lesson 16) or a CSV parser (Lesson 26), we won't install anything system-wide. We'll use CMake's **FetchContent** module, which downloads a library's source at configure time and builds it with your project. Same steps on every OS, and no version mismatches between machines.

---

## Troubleshooting

**The Linux installer or Qt Creator won't start, mentioning "xcb" or "Could not load the Qt platform plugin".**
A display library is missing. Install `xcb-util-cursor` (Manjaro, Fedora) or `libxcb-cursor0` (Debian, Ubuntu), then try again.

**`fatal error: 'print' file not found`.**
Your standard library is too old. On Linux you need GCC 14 or newer installed (`g++ --version` tells you). On Ubuntu 24.04, `sudo apt install g++-14`. On Windows, make sure you're using the llvm-mingw toolchain, not MinGW.

**`fatal error: 'iostream' file not found` on Ubuntu 24.04.**
See the Ubuntu gotcha above. `sudo apt install g++-14`.

**`xcrun: error: invalid active developer path` on macOS.**
The command-line tools aren't pointed at Xcode. Run the `xcode-select --switch` command from the macOS section.

**The installer is crawling.**
The online installer picks a download mirror automatically. You can choose another one by starting it with `--mirror <url>`, using a mirror from the list at <https://download.qt.io/static/mirrorlist/>.

**Windows: `clang++` is not recognized.**
The `PATH` line didn't match your folder. Check the exact name under `C:\Qt\Tools\` and fix the line.

---

## What's next

Everything's installed and you've proven from a terminal that it works. In **Lesson 3**, we open Qt Creator, set up a proper clang C++23 kit on each OS, and build, run and debug a small Qt program that reports on your whole environment.

