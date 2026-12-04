# AND5_Context_Menu

Full description: [docs/README_FULL.md](docs/README_FULL.md).

![C](https://img.shields.io/badge/c-%2300599C.svg?style=for-the-badge&logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-%23008FBA.svg?style=for-the-badge&logo=cmake&logoColor=white)
![Visual Studio](https://img.shields.io/badge/Visual%20Studio%202022-%235C2D91.svg?style=for-the-badge&logo=visualstudio&logoColor=white)
![Windows](https://img.shields.io/badge/Win32%20API-%230078D6.svg?style=for-the-badge&logo=windows&logoColor=white)
![PowerShell](https://img.shields.io/badge/PowerShell-%235391FE.svg?style=for-the-badge&logo=powershell&logoColor=white)
![XML](https://img.shields.io/badge/XML%20%28XmlLite%29-%23005FAD.svg?style=for-the-badge&logo=xml&logoColor=white)
![Task Scheduler](https://img.shields.io/badge/Task%20Scheduler-%23404040.svg?style=for-the-badge&logo=windows&logoColor=white)
![Markdown](https://img.shields.io/badge/markdown-%23000000.svg?style=for-the-badge&logo=markdown&logoColor=white)
![Mermaid](https://img.shields.io/badge/Mermaid-%23FF3670.svg?style=for-the-badge&logo=mermaid&logoColor=white)

<hr>

A Windows Explorer context menu manager. One XML file describes the menu. The program writes the menu into the registry (`HKCU`, no admin rights needed) and runs the chosen script with the rights of the user or as administrator.
> [!WARNING]
> This program is made mainly for developers, for their own admin workstation or server.
> After `install` as administrator, `<admin>` items start with administrator rights **without the UAC prompt**. Any program of the same user that can change the XML file or a script can then also get administrator rights without UAC.

**Status: working.** Built with MSVC, `/W4`, 0 warnings. A real click in Explorer is not tested yet.

## 📥 Download

You can download the latest stable version of the program on the releases page:

[![Download Latest Release](https://img.shields.io/github/v/release/AndreyNaralchuk/AND5_Context_Menu?style=for-the-badge&label=Download&logo=github)](https://github.com/AndreyNaralchuk/AND5_Context_Menu/releases/latest)

| Platform | File | Size | Note |
| :--- | :--- | ---: | :--- |
| **Windows** | [`AND5_Context_Menu.exe`](https://github.com/AndreyNaralchuk/AND5_Context_Menu/releases/latest/download/AND5_Context_Menu.exe) | 174 KB | Windows 10 and later, x64, one file, no installer |

## UI example

Right click on a folder in Explorer. The menu **Andreys Tools** has the items of the target `Directory` from `AND5_context_menu.xml` (left: the XML in Notepad++).

![UI example: Andreys Tools context menu on a folder](docs/UI_example.png)

- ADMIN: administrator rights, no UAC prompt (after `install` as administrator).
- USER: rights of the user, green console window.
- UAC (always asks): administrator rights, always with the UAC prompt.
- Explorer sorts the sub-items by their `<id>` (registry key name), not by the order in the XML.

## Install with PowerShell

Build the program first (see [Build](#build)). Then run in PowerShell **as administrator** (then `<admin>` items start without the UAC prompt). The script copies the program to `%LOCALAPPDATA%\AND5_Context_Menu` and writes the menu into the registry.

```powershell
$src = (Resolve-Path .\bin\AND5_Context_Menu.exe).Path   # run in the repository folder
$dir = Join-Path $env:LOCALAPPDATA 'AND5_Context_Menu'
$exe = Join-Path $dir 'AND5_Context_Menu.exe'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
Copy-Item $src $exe -Force

# Folder with AND5_context_menu.xml (once, for the user)
[Environment]::SetEnvironmentVariable('AND5_SCRIPTS_HOME', 'D:\path\AND5_SCRIPTS_HOME', 'User')
$env:AND5_SCRIPTS_HOME = 'D:\path\AND5_SCRIPTS_HOME'

# Write the menu (and the task, as administrator)
Start-Process $exe -ArgumentList 'install' -Wait
```

The registry and the task keep the full path of the exe. Do not move the exe after `install`.

To remove the program: run `AND5_Context_Menu.exe uninstall` as administrator, then delete the folder `%LOCALAPPDATA%\AND5_Context_Menu`.

## Features

- One XML file describes the menu: targets (`.ext`, `Directory`, `Directory\Background`, `*`), items, icons, separators.
- `install` writes the menu into `HKCU`. No admin rights needed. A second run gives the same result.
- `uninstall` removes only the `AND5_*` entries. Foreign keys stay.
- A click starts the script in `powershell.exe` with the clicked path. Paths with spaces work.
- Paths with `'` and the typographic quotes `‘ ’ ‚ ‛` are quoted for PowerShell. A `.bat` script does not get a path with `% ^ & | < > ! " ( )`.
- Rights per item: user, administrator without UAC (Task Scheduler task), or always UAC.
- Console profiles: colors, font, title, working folder.
- Changes of `<command>` and `<args>` work from the next click, without `install`.
- `--quiet` and exit codes for scripts. `--dry` shows the command and starts nothing.

## Build

Needs Visual Studio 2022 with the C++ desktop workload. Run in Developer PowerShell, in the repository folder:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Result: `bin\AND5_Context_Menu.exe`. One file, no installer.

## Commands

| Command | Action |
|---|---|
| `install [xml]` | Write the menu from the XML. As administrator also register the task `AND5_Context_Menu_<user>`. |
| `uninstall` | Remove every `AND5_*` entry and the task (the task needs administrator). |
| `run <id> "<path>" [xml]` | Run the item. Explorer calls this. `--dry`: show the command and the verb, start nothing. |
| `assoc [.ext]` | Test: default program of the extension and its registry keys. |
| `about` | About window. |

`--quiet`: no message windows, only the exit code. Without `[xml]` the file is `%AND5_SCRIPTS_HOME%\AND5_context_menu.xml`.

## XML in short

```xml
<contextmenu>
	<target>
		<key>.dll</key>                 <!-- .ext, Directory, Directory\Background, * -->
		<name>Andreys Tools</name>
		<item>
			<id>test_dll_ps1_admin</id>
			<name>TEST DLL ps1 - ADMIN</name>
			<command>AND5_SCRIPTS_ROOT#AND5_com\context_menu\900_TEST_DLL_ps1.ps1</command>
			<admin>true</admin>
		</item>
	</target>
</contextmenu>
```

| `<admin>` | Result |
|---|---|
| `false` | Rights of the user. No UAC. |
| `true` (default) | Administrator. Task exists: no UAC. No task: UAC prompt. |
| `uac` | Administrator, always the UAC prompt (test). |

Full example: [`AND5_SCRIPTS_HOME\AND5_context_menu.xml`](AND5_SCRIPTS_HOME/AND5_context_menu.xml). This test menu has ADMIN, USER and UAC items for `.dll`, `.xml` and folders.

Security: with the task, each program of this user can get administrator rights without UAC (it can change the XML or a script, then start the task). `install` warns when the exe or the XML is in a folder that a user without administrator rights can change. Use it only on your own admin workstation or server.

## Tech stack

- C17, no C++, no runtime.
- Win32 API, XmlLite (DTD prohibited), registry API, `ShellExecuteExW`, Task Scheduler COM API (`ITaskService`).
- CMake + MSVC (Visual Studio 2022), x64, `/MT`, Unicode, `/W4`.

## Program structure

Diagrams of the modules, runtime flow and data model: [docs/README_FULL.md](docs/README_FULL.md#program-structure).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | OK |
| 1 | Wrong command or arguments |
| 2 | XML missing, broken or empty |
| 3 | Registry write or delete failed |
| 4 | Item or script not found, or the script did not start |
| 5 | Task not created or not removed |
| 6 | Task: wrong arguments, or a task of an old version (run `install` as administrator) |

## License

MIT License. Copyright (c) 2026 Andrey Naralchuk. See [LICENSE](LICENSE).
