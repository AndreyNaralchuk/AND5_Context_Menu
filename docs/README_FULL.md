# AND5_Context_Menu - full description

Short version: [README.md](../README.md).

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

**Status: working.** Built with MSVC, `/W4`, 0 warnings. `install`, `uninstall`, exit codes, registry layout and the verbs `open`, `task`, `runas` are tested (see [Test results](#test-results-2026-11-27)). A real click in Explorer with the UAC prompt is not tested yet (it needs a person at the screen).

## UI example

Right click on a folder in Explorer. The menu **Andreys Tools** has the items of the target `Directory` from `AND5_context_menu.xml` (left: the XML in Notepad++).

![UI example: Andreys Tools context menu on a folder](UI_example.png)

Explorer sorts the sub-items by their `<id>` (registry key name), not by the order in the XML.

## Commands

| Command | Action |
|---|---|
| `AND5_Context_Menu.exe install [xml]` | Read the XML. Remove the old `AND5_*` entries. Write the new entries. Replaces `200`. As administrator it also registers the task `AND5_Context_Menu_<user>` (see [Admin items without UAC](#admin-items-without-uac)). |
| `AND5_Context_Menu.exe uninstall` | Remove every `AND5_*` entry. No XML needed. Also removes the task `AND5_Context_Menu_<user>` (needs administrator; else exit 5). |
| `AND5_Context_Menu.exe run <id> "<path>" [xml]` | Find the item by id. Run the script with the path, as administrator (UAC) or not (`<admin>`). Explorer calls this. |
| `AND5_Context_Menu.exe run <id> "<path>" [xml] --dry` | Test. Writes the full `powershell.exe` command, the working folder and the verb (`runas`, `task` or `open`) (console, redirected file or message window). Starts nothing. |
| `AND5_Context_Menu.exe about` | Show the About window. |
| `AND5_Context_Menu.exe assoc [.ext]` | Test. Shows which program is the default for the extension (default `.xml`) and where the registry keeps it: UserChoice, HKCU and HKCR class, OpenWithProgids, OpenWithList, the ProgId and its `shell\open\command`, the AND5 menu entries, and the answer of `AssocQueryString`. The report goes to the console or to a redirected file (UTF-8). Without them it is a message window. Source: `AND5_test.c`. |

Add `--quiet` to any command: no message windows, the exit code tells the result. Use it in scripts.

`--no-task` is only for the task: `--no-task "<xml>" run "<id>" "<path>"`, as the first word and with exactly these words. Anywhere else it is refused (exit 6): that is a task of an old version, run `install` as administrator.

Without `[xml]` the file is `%AND5_SCRIPTS_HOME%\AND5_context_menu.xml`.

The registry gets a short command. The quotes are already in place:

```
"F:\...\AND5_Context_Menu.exe" run test_dll_ps1_admin "%1" "F:\...\AND5_context_menu.xml"
```

## Decisions

| Question | Decision |
|---|---|
| Registry hive | `HKEY_CURRENT_USER\Software\Classes`. No admin rights to install. The menu is for the current user only. |
| XML path in the registry command | Yes. A click works without `AND5_SCRIPTS_HOME`, and always uses the XML that was installed. |
| File and name prefix | All source files and all public types and functions have the prefix `AND5_`. Static (file-local) helpers also have the prefix `AND5_` (`AND5_CfgJoin`, `AND5_XmlOnStart`, `AND5_RegWriteItem`). |
| Parameter prefix | Every function parameter has the prefix `p_` (for example `p_XmlFile`, `p_Menu`). Local variables and struct fields have no prefix. |
| Global variable prefix | Every global variable that is not a constant has the prefix `gl_` (`gl_AND5_AppConfig`, `gl_MainQuiet`). Constants (`#define`, `enum`) have no `gl_`. |

## Tech stack

- C17, no C++, no runtime.
- Win32 API, XmlLite (DTD prohibited), registry API (`RegSetKeyValueW`, `RegDeleteTreeW`), `ShellExecuteExW`, `PathCch*`.
- CMake + MSVC (Visual Studio 2022), x64, `/MT`, Unicode, `/W4`.
- One exe, about 150 KB. No installer. No tray icon. No window: GUI subsystem, message boxes only.
- Task Scheduler COM API (`ITaskService`): `<admin>` items without UAC.
- Scripts: PowerShell (`.ps1`) and BAT, started by `powershell.exe`. Diagrams: Mermaid. Made with Claude Code.

Badges: [markdown-badges](https://ileriayo.github.io/markdown-badges/). C, CMake, Markdown and Claude Code are from that list. Visual Studio, Win32 API, PowerShell, XML, Task Scheduler and Mermaid are not in the list; they use the same `img.shields.io` format.

## Project layout

Same layout as `AND5_Toolbar_Runner`:

```
AND5_Context_Menu\
    CMakeLists.txt
    README.md                              short description
    docs\README_FULL.md                    full description (this file)
    LICENSE
    bin\AND5_Context_Menu.exe              build result
    AND5_SCRIPTS_HOME\
        AND5_context_menu.xml              test menu: ADMIN, USER, UAC items for .dll, .xml, folder
        AND5_com\context_menu\90*_TEST_*   test scripts (ps1 and bat), print Admin True/False
        AND5_com\toolbar\*.ico             icons of the menu
    src\
        AND5_app.h                         types, constants, declarations
        AND5_resource.h                    resource ids
        AND5_app.rc                        exe icon
        AND5_ok.ico                        exe icon file (in git, so a clean clone builds)
        AND5_app.manifest                  DPI, common controls, asInvoker
        AND5_main.c                        wWinMain, command switch
        AND5_config.c                      environment, paths
        AND5_xml.c                         XmlLite parser
        AND5_reg.c                         registry install and uninstall
        AND5_exec.c                        run the script as administrator
        AND5_task.c                        task "Run with highest privileges": admin items without UAC
```

| File | Taken from `AND5_Toolbar_Runner` |
|---|---|
| `AND5_config.c` | `config.c`: `AND5_CfgGetEnv`, `AND5_CfgJoin`, home and root fallback, `VAR#path`. Added: `ExePath`, full XML path. |
| `AND5_xml.c` | `xml.c`: context parser (`AND5_XmlOnStart`, `AND5_XmlOnEnd`, `AND5_XmlParse`), copy by value, DTD prohibited. New tags. |
| `AND5_exec.c` | `exec.c`: `runas powershell.exe`, UAC cancel is not an error. Added: path argument, `'` quoting, working folder, verb `task` and `open` when elevated. |
| `AND5_task.c` | New. Task Scheduler (COM `ITaskService`): register, remove, find and start the task `AND5_Context_Menu_<user>`; `AND5_TaskIsElevated`. |
| `AND5_app.rc`, `AND5_resource.h`, `AND5_app.manifest` | Same content. |
| `CMakeLists.txt` | Same settings. Other file list and libraries. |
| `menu.c`, `icon.c`, `tray.c` | Not needed. |

## AND5_context_menu.xml

Example: [`AND5_SCRIPTS_HOME\AND5_context_menu.xml`](../AND5_SCRIPTS_HOME/AND5_context_menu.xml) (part of it).

```xml
<?xml version="1.0" encoding="utf-8"?>
<contextmenu>
	<console id="user">
		<title>AND5 USER (no admin)</title>
		<foreground>Green</foreground>
		<background>Black</background>
		<admin>false</admin>
	</console>
	<target>
		<key>.dll</key>
		<name>Andreys Tools</name>
		<icon>AND5_com\toolbar\AND5_ok.ico</icon>
		<separator>after</separator>
		<item>
			<id>test_dll_ps1_admin</id>
			<name>TEST DLL ps1 - ADMIN</name>
			<icon>AND5_com\toolbar\settings.ico</icon>
			<command>AND5_SCRIPTS_ROOT#AND5_com\context_menu\900_TEST_DLL_ps1.ps1</command>
			<admin>true</admin>
		</item>
		<item>
			<id>test_dll_ps1_user</id>
			<name>TEST DLL ps1 - USER</name>
			<command>AND5_SCRIPTS_ROOT#AND5_com\context_menu\900_TEST_DLL_ps1.ps1</command>
			<console>user</console>
			<admin>false</admin>
		</item>
	</target>
	<target>
		<key>.xml</key>
		<name>Andreys Tools</name>
		<item>
			<id>test_xml_ps1_uac</id>
			<name>TEST XML ps1 - UAC (always asks)</name>
			<command>AND5_SCRIPTS_ROOT#AND5_com\context_menu\902_TEST_XML_ps1.ps1</command>
			<args>test_option</args>
			<admin>uac</admin>
		</item>
	</target>
</contextmenu>
```

### Tags

| Tag | Meaning |
|---|---|
| `<target><key>` | Where the menu shows. Needed. A file extension (`.dll`, `.xml`, `.txt`, ...) is written to `HKCU\Software\Classes\SystemFileAssociations\<.ext>\shell`. Explorer reads that key for every file of the extension, whatever program is the default ("Open with" - "Always", for example Notepad++ for `.xml`). All file types use this one way. Other keys are used as they are: `Directory`, `Directory\Background`, `*` (all files) or a ProgId. `uninstall` also cleans `SystemFileAssociations\*`. |
| `<target><name>`, `<icon>` | Title and icon of the parent entry (`MUIVerb`, `Icon`). Without a name the title is `Andreys Context Menu`. |
| `<target><separator>` | Optional. Divider line: `after` (below the menu), `before` (above), `both`. Written as `CommandFlags` (`0x40` after, `0x20` before). |
| `<item><id>` | Unique id. Letters, digits and `_` only. Needed. |
| `<item><name>` | Title of the sub-entry. Needed. |
| `<item><icon>` | Icon of the sub-entry. Can be empty. |
| `<item><command>` | Format `VARIABLE#relative\path`. Without `VARIABLE#` the path is relative to `%AND5_SCRIPTS_ROOT%`. Same as in `AND5_Toolbar_Runner`. Needed. |
| `<item><args>` | Optional. The script gets `<path>#<args>` (the format of `300`). |
| `<item><console>` | Optional. Id of a console profile. Without it, or with an id that does not exist, the profile `default` is used. Without `default` the window is not changed. |
| `<item><admin>` | Optional. `true`: administrator rights (task without UAC, else `runas` with UAC prompt). `false`: start without UAC, with the rights of the user. `uac`: always `runas` with the UAC prompt, also when the task exists (test). Without it the `<admin>` of the console profile is used, else `true`. |

### Console profiles (optional)

A `<console id="...">` block sets the PowerShell window of the items that use it. The block and every tag in it are optional. Without any `<console>` the program works as before: `-NoExit`, no window changes. The id can also be a child `<id>`.

```xml
<console id="default">
	<font>Consolas</font>
	<fontsize>14</fontsize>
	<foreground>DarkYellow</foreground>
	<background>Black</background>
</console>
<console id="tc">
	<title>AND5 Teamcenter</title>
	<foreground>Gray</foreground>
	<background>Black</background>
	<width>192</width>
	<height>50</height>
	<bufferheight>3000</bufferheight>
	<workdir>AND5_SCRIPTS_ROOT#AND5_com\tc_scripts</workdir>
	<noexit>true</noexit>
</console>
```

| Tag | Value | How it is applied |
|---|---|---|
| `title` | text, no `"` | `$Host.UI.RawUI.WindowTitle`, at run |
| `foreground`, `background` | `ConsoleColor` name: `Black`, `DarkBlue`, `DarkGreen`, `DarkCyan`, `DarkRed`, `DarkMagenta`, `DarkYellow`, `Gray`, `DarkGray`, `Blue`, `Green`, `Cyan`, `Red`, `Magenta`, `Yellow`, `White` | `$Host.UI.RawUI.ForegroundColor/BackgroundColor`, at run. A background also gives `Clear-Host`, so the whole window gets the color. |
| `width`, `height` | 1..9999 | `[console]::WindowWidth/WindowHeight`, at run. A size that does not fit the screen is left out (`try{}catch{}`). |
| `bufferwidth`, `bufferheight` | 1..9999, not smaller than the window | `[console]::BufferWidth/BufferHeight`, at run. Without `bufferwidth` the buffer is as wide as the window (no horizontal scroll). |
| `workdir` | `VAR#path` like `<command>`, or a full path, no `"` | Working folder of `ShellExecuteExW` and `Set-Location` in the command (an elevated process can start in System32). Wins over the folder of the clicked file. A folder that does not exist is not used: then the folder of the clicked file is the working folder. |
| `noexit` | `true`/`false`, `yes`/`no`, `1`/`0` | `-NoExit` or not. Without the tag: `-NoExit`. |
| `admin` | `true`/`false`, `yes`/`no`, `1`/`0`, `uac` | `true`: administrator (verb `task`, else `runas`). `uac`: always verb `runas` (UAC prompt). `false`: verb `open` (no UAC, rights of the user; a script that stops services or writes to `HKLM` or `Program Files` fails). `<item><admin>` wins over the profile. Without both: `true`. |
| `font`, `fontsize` | font name; height in pixels 1..72 | Only in the profile `default`. `install` writes `FaceName` and `FontSize` (height << 16) to `HKCU\Console\%SystemRoot%_System32_WindowsPowerShell_v1.0_powershell.exe` and `..._SysWOW64_...`. It is for all `powershell.exe` windows started directly; a `.lnk` shortcut has its own font. `uninstall` does not remove it: it is a setting of the user. With `runas` there is no `STARTUPINFO`, so the font of one window cannot be set. |

The run command with a profile (see it with `run <id> "<path>" [xml] --dry`):

```
powershell.exe -ExecutionPolicy ByPass -NoExit -Command "$Host.UI.RawUI.WindowTitle='AND5 Teamcenter';...;Set-Location -LiteralPath '...';& '<script>' '<path>'"
```

Rules:

- `<!DOCTYPE>` is not allowed (DTD is prohibited).
- The root tag name is not checked.
- An item without id, name or command, an item with a bad or a duplicate id, and a target without key or without items are left out. `install` shows the count as `skipped`.
- A console profile without id or with a duplicate id is left out. A wrong value in a profile (unknown tag, unknown color, a number out of range, a buffer smaller than the window) is left out; the other values of the profile stay. Both count as `skipped`. `install` also shows the number of `consoles`.
- A broken XML, or no usable `<target>`: `install` stops with exit code 2 and does not change the registry.
- `<icon>` is relative to `%AND5_SCRIPTS_ROOT%`.

## Environment variables

| Variable | Purpose |
|---|---|
| `AND5_SCRIPTS_ROOT` | Scripts root. Icons and commands are relative to it. If it is not set, the home is the root. |
| `AND5_SCRIPTS_HOME` | Folder with `AND5_context_menu.xml`. If it is not set and an XML path is given, the XML folder is the home. |

## Registry layout

For each `<target>` with key `K` and each `<item>`:

```
HKCU\Software\Classes\K\shell\AND5_K
    MUIVerb      = <target name>
    Icon         = <full icon path>
    SubCommands  = ""
    CommandFlags = 0x40        (only with <separator>)
HKCU\Software\Classes\K\shell\AND5_K\shell\<item id>
    MUIVerb      = <item name>
    Icon         = <full icon path>
HKCU\Software\Classes\K\shell\AND5_K\shell\<item id>\command
    (Default)    = "<exe path>" run <item id> "%1" "<xml path>"
```

- A `\` in the key becomes `_` in the entry name: `Directory\Background` gives `AND5_Directory_Background`.
- A key that ends with `Background` gets `%V` in place of `%1`. A folder background has no `%1`.
- The program writes full paths. It does not use `%AND5_SCRIPTS_ROOT%` in the registry.
- `install` first removes all old `AND5_*` entries. A target that left the XML leaves the registry too. A second run gives the same result.
- `uninstall` looks at `HKCU\Software\Classes\<every class>\shell` and `...\Background\shell`. It deletes only keys that start with `AND5_`. Foreign keys stay.
- After a change the program calls `SHChangeNotify(SHCNE_ASSOCCHANGED)`, so Explorer reads the new menu.
- Old keys from `200` (`AND5_ANDREY_DLL`, `AND5_ANDREY_FOLDER`, `AND5_ANDREY_XML` in `HKCR`) are not touched. Remove them by hand as admin.

## When the XML is read

The XML is read twice: at `install`, and again at every click (`run`). `install` puts the full XML path into the command of each item, and `run` loads that file again to find the item by `<id>`.

| Change in the XML | `install` needed? |
|---|---|
| `<command>`, `<args>` | No. It works from the next click. |
| Console profiles `<console>` (except the font), `<item><console>`, `<admin>` | No. |
| `<font>`, `<fontsize>` in `default` | Yes. The font is written to the registry (`HKCU\Console`) only at `install`. |
| `<name>`, `<icon>`, `<separator>`, `<key>` | Yes. |
| A new item, a removed item, a new `<id>` | Yes. |

If the XML is moved, renamed or broken, the items stay in the menu, but a click fails: the program shows "XML file is not loaded" or "XML file is not found" and returns exit code 2. Run `install` again with the new path.

## Run mode

1. Read the XML. Find the item by `<id>`.
2. Resolve `<command>` with `AND5_CfgResolveCommand`. If the file is missing, show a warning.
3. Find the console profile: `<item><console>`, else `default`, else none.
4. Build the parameters: `-ExecutionPolicy ByPass [-NoExit] -Command "<profile commands>& '<script>' '<path>'"`. In a path or a title each single quote is doubled: `'` and the typographic quotes `‘ ’ ‚ ‛` (U+2018..U+201B), because PowerShell ends a single-quoted string at each of them. A control character in the path is refused.
   For a `.bat` or `.cmd` script the path is refused when it has one of `% ^ & | < > ! " ( )`: PowerShell gives the argument to `cmd.exe`, which expands `%` even in quotes and runs `&`, `|` outside quotes.
5. Start `%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe` (full path) with `ShellExecuteExW`. Admin is `<item><admin>`, else `<admin>` of the profile, else `true`. Verb:
   - `open` (no UAC): admin is `false`, or this process is already elevated (console "Administrator", or started by the task).
   - `task` (no UAC): admin is `true` and the task `AND5_Context_Menu_<user>` exists. The task starts `--no-task "<xml of install>" run "<id>" "<path>"` elevated, and that instance uses `open`. If the task does not start, `runas` is used.
   - `runas` (UAC prompt): admin is `true` and there is no task, or admin is `uac` (always; Windows does not show the prompt when the process is already elevated).

   The working folder is `<workdir>` of the profile, else the clicked folder or the folder of the clicked file.
6. `ERROR_CANCELLED` (user said No in UAC) is not an error.

## Admin items without UAC

Run `install` once from a console "Run as administrator". Then a click on an `<admin>` item does not show the UAC prompt.

- `install` (elevated) registers the task `\AND5_Context_Menu_<user>` in Task Scheduler (`AND5_task.c`, COM `ITaskService`):
  - Principal: the current user, `InteractiveToken` (the window opens on the desktop of the user), `RunLevel HighestAvailable` ("Run with highest privileges").
  - Action: `AND5_Context_Menu.exe --no-task "<xml of install>" run "$(Arg0)" "$(Arg1)"`. The XML is fixed at install and comes first: the caller of the task gives only the id and the path, not its own XML. Task Scheduler puts the values in as they are, so a quote in them can add words at the end; `run` needs exactly these 6 words, else exit 6.
  - Settings: start on demand, parallel instances, no time limit, priority 4 (normal; the default 7 gives "below normal" to the script).
- The elevated instance starts only `<admin>true</admin>` items.
- `install` checks the rights of the exe and the XML files (`AND5_SecIsProtected`, `AND5_sec.c`). When a user without administrator rights can change one of them (or a folder above it), the install message shows a WARNING. The task is created anyway.
- `install` not elevated: the task is not created. An old task is kept. The install message tells the state.
- `uninstall` removes the task. It needs administrator. Not elevated: the menu is removed, the task stays, exit code 5.
- Move or rebuild of the exe to another folder: run `install` as administrator again (the task has the exe path).
- A task of an old version (`run ... --no-task` at the end, with the XML of the caller) is refused (exit 6). Run `install` as administrator.
- Security: each program of this user can start the task. The XML and the scripts are in folders of the user, so each program of the user can change them and get administrator rights without UAC. Use it only on your own admin workstation or server.

To make it safer, keep the exe in `Program Files` and the XML and the scripts in a folder that only administrators can change (then `install` shows no WARNING):

```powershell
# as administrator
$app  = "$env:ProgramFiles\AND5_Context_Menu"
$data = "$env:ProgramData\AND5_SCRIPTS_HOME"
New-Item -ItemType Directory -Force $app, $data | Out-Null
Copy-Item .\bin\AND5_Context_Menu.exe $app -Force
# ProgramData lets users create files: remove the inherited rights
icacls $data /inheritance:r /grant:r '*S-1-5-32-544:(OI)(CI)F' '*S-1-5-18:(OI)(CI)F' '*S-1-5-32-545:(OI)(CI)RX'
[Environment]::SetEnvironmentVariable('AND5_SCRIPTS_ROOT', $data, 'Machine')
& "$app\AND5_Context_Menu.exe" install "$data\AND5_context_menu.xml"
```

Even then the elevated script runs with the variables and the PowerShell profile of the user, and Windows PowerShell 5.1 loads modules from `Documents\WindowsPowerShell\Modules` of the user.

## Program structure

### Modules

```mermaid
flowchart TD
    ENV[("Environment<br/>AND5_SCRIPTS_ROOT<br/>AND5_SCRIPTS_HOME")]
    ARG[/"Command line<br/>command, id, path, xml"/]
    XMLF[("AND5_context_menu.xml")]
    REGK[("HKCU\Software\Classes")]

    subgraph EXE["AND5_Context_Menu.exe"]
        MAIN["AND5_main.c<br/>wWinMain<br/>AND5_MainInstall, AND5_MainUninstall, AND5_MainRun"]
        CFG["AND5_config.c<br/>AND5_CfgInit<br/>AND5_CfgResolveIcon<br/>AND5_CfgResolveCommand"]
        XML["AND5_xml.c<br/>AND5_XmlLoad, AND5_XmlFree<br/>AND5_XmlFindItem"]
        REG["AND5_reg.c<br/>AND5_RegInstall<br/>AND5_RegUninstall"]
        EXEC["AND5_exec.c<br/>AND5_ExecItem<br/>verb open, task or runas"]
        TASK["AND5_task.c<br/>AND5_TaskInstall, AND5_TaskUninstall<br/>AND5_TaskExists, AND5_TaskRun<br/>AND5_TaskIsElevated"]
        CON["AND5_console.c<br/>console profiles<br/>AND5_ConsoleAdmin"]
        APP["AND5_app.h<br/>AND5_MENU, AND5_TARGET, AND5_ITEM<br/>AND5_CONFIG, constants"]
        RES["AND5_app.rc, AND5_resource.h<br/>AND5_app.manifest<br/>IDI_APP icon"]
    end

    PS["powershell.exe<br/>user or administrator"]
    TS[("Task Scheduler<br/>AND5_Context_Menu_user<br/>highest privileges")]
    SCR["test scripts 900..905<br/>ps1 and bat"]
    EXPL["Explorer<br/>right click"]

    ARG --> MAIN
    ENV --> CFG
    MAIN --> CFG
    MAIN --> XML
    MAIN --> REG
    MAIN --> EXEC
    XML --> XMLF
    REG --> REGK
    REG --> CFG
    EXEC --> CFG
    EXEC --> CON
    EXEC --> PS
    EXEC --> TASK
    MAIN --> TASK
    TASK --> TS
    TS -->|"exe --no-task xml run id path, elevated"| MAIN
    PS --> SCR
    EXPL --> REGK
    EXPL -->|"exe run id path xml"| MAIN
    RES -.-> MAIN
    APP -.-> MAIN

    style MAIN fill:#DBEAFE,stroke:#2563EB,color:#172554
    style CFG fill:#FEF3C7,stroke:#D97706,color:#422006
    style XML fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style REG fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style EXEC fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style TASK fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style CON fill:#FEF3C7,stroke:#D97706,color:#422006
    style APP fill:#F3F4F6,stroke:#6B7280,color:#111827
    style RES fill:#F3F4F6,stroke:#6B7280,color:#111827
```

### Runtime flow

```mermaid
sequenceDiagram
    participant U as User
    participant E as Explorer
    participant M as AND5_main.c
    participant X as AND5_xml.c
    participant R as AND5_reg.c
    participant C as AND5_exec.c
    participant T as Task Scheduler

    U->>M: AND5_Context_Menu.exe install (console as administrator)
    M->>T: AND5_TaskInstall (task AND5_Context_Menu_user)
    M->>X: AND5_XmlLoad
    X-->>M: AND5_MENU
    M->>R: AND5_RegInstall(menu)
    R->>R: AND5_RegUninstall (old AND5_* entries)
    R->>R: write targets and items
    R-->>U: "Context menu is installed"

    U->>E: right click on a file
    E->>M: exe run test_dll_ps1_admin "path" "xml"
    M->>X: AND5_XmlLoad, AND5_XmlFindItem
    M->>C: AND5_ExecItem(item, path)
    alt admin false, or process elevated
        C->>C: ShellExecuteExW open powershell.exe
    else admin true and the task exists
        C->>T: AND5_TaskRun(id, path)
        T->>M: exe --no-task xml run id path (elevated)
        M->>C: AND5_ExecItem: admin true? open powershell.exe, no UAC
    else admin uac, or no task
        C->>C: ShellExecuteExW runas powershell.exe (UAC prompt)
    end
```

### Data model

```mermaid
classDiagram
    class AND5_MENU {
        AND5_TARGET* Targets
        ULONG Count
        ULONG Skipped
        AND5_CONSOLE* Consoles
        ULONG ConsoleCount
    }
    class AND5_TARGET {
        WCHAR Key
        WCHAR Name
        WCHAR Icon
        DWORD Flags
        AND5_ITEM* Items
        ULONG Count
    }
    class AND5_ITEM {
        WCHAR Id
        WCHAR Name
        WCHAR Icon
        WCHAR Command
        WCHAR Args
        WCHAR Console
        LONG Admin
    }
    class AND5_CONSOLE {
        WCHAR Id
        WCHAR Title
        WCHAR Font
        WCHAR WorkDir
        ULONG FontSize
        LONG Foreground
        LONG Background
        ULONG Width
        ULONG Height
        ULONG BufferWidth
        ULONG BufferHeight
        LONG NoExit
        LONG Admin
    }
    class AND5_ADMIN {
        <<enumeration>>
        AND5_ADMIN_NO = 0
        AND5_ADMIN_YES = 1
        AND5_ADMIN_UAC = 2
    }
    class AND5_CONFIG {
        WCHAR Root
        WCHAR Home
        WCHAR XmlFile
        WCHAR ExePath
    }
    AND5_MENU "1" o-- "1..*" AND5_TARGET : Targets
    AND5_MENU "1" o-- "0..*" AND5_CONSOLE : Consoles
    AND5_TARGET "1" o-- "1..*" AND5_ITEM : Items
    AND5_ITEM ..> AND5_CONSOLE : Console (profile id)
    AND5_ITEM ..> AND5_ADMIN : Admin
    AND5_CONSOLE ..> AND5_ADMIN : Admin

    style AND5_MENU fill:#DBEAFE,stroke:#2563EB,stroke-width:2px,color:#172554
    style AND5_TARGET fill:#DCFCE7,stroke:#16A34A,stroke-width:2px,color:#14532D
    style AND5_ITEM fill:#DCFCE7,stroke:#16A34A,stroke-width:2px,color:#14532D
    style AND5_CONSOLE fill:#FEF3C7,stroke:#D97706,stroke-width:2px,color:#422006
    style AND5_ADMIN fill:#FEE2E2,stroke:#DC2626,stroke-width:2px,color:#7F1D1D
    style AND5_CONFIG fill:#F3F4F6,stroke:#6B7280,stroke-width:2px,color:#111827
```

- `-1` in `Admin`, `NoExit`, `Foreground`, `Background` means "not set". `0` in a size means "not set".
- `AND5_TARGET.Flags`: `CommandFlags` of `<separator>` (`0x20` before, `0x40` after).
- `AND5_MENU.Skipped`: items, targets, consoles or console values that were left out.
- `AND5_ITEM.Console` is the id of a profile. `AND5_ConsoleFind` gives the profile, else `default`, else none.
- Memory: `HeapAlloc` / `HeapReAlloc`, released by `AND5_XmlFree`.

### XML model

```mermaid
erDiagram
    CONTEXTMENU:::blue ||--o{ CONSOLE : has
    CONTEXTMENU ||--|{ TARGET : has
    TARGET:::green ||--|{ ITEM : has
    ITEM:::green }o--o| CONSOLE : "uses (console id)"
    CONSOLE:::yellow {
        string id PK
        string title
        string font "default only"
        int fontsize "default only"
        string foreground
        string background
        int width
        int height
        int bufferwidth
        int bufferheight
        string workdir
        bool noexit
        string admin "true, false, uac"
    }
    TARGET {
        string key "ext, Directory, Background, star"
        string name
        string icon
        string separator "before, after, both"
    }
    ITEM {
        string id PK
        string name
        string icon
        string command "VAR#path"
        string args "optional"
        string console FK
        string admin "true, false, uac"
    }

    classDef blue fill:#DBEAFE,stroke:#2563EB,color:#172554
    classDef green fill:#DCFCE7,stroke:#16A34A,color:#14532D
    classDef yellow fill:#FEF3C7,stroke:#D97706,color:#422006
```

### Verb choice

How `AND5_ExecItem` selects the verb. Source: `AND5_exec.c`, `AND5_ConsoleAdmin` in `AND5_console.c`.

```mermaid
flowchart TD
    A["AND5_ExecItem"] --> B{"admin = item admin,<br/>else profile admin,<br/>else true"}
    B -->|uac| R["runas<br/>UAC prompt"]
    B -->|false| O["open<br/>rights of the user"]
    B -->|true| C{"process<br/>elevated?"}
    C -->|yes| O2["open<br/>administrator, no UAC"]
    C -->|no| E{"task AND5_Context_Menu_user<br/>exists?"}
    E -->|no| R
    E -->|yes| T["task<br/>AND5_TaskRun"]
    T -->|start failed| R
    T -->|started| T2["elevated instance:<br/>--no-task xml run ..., verb open"]
    R --> X{"UAC answer"}
    X -->|Yes| RA["powershell.exe<br/>administrator"]
    X -->|No| K["ERROR_CANCELLED<br/>not an error"]

    style A fill:#DBEAFE,stroke:#2563EB,color:#172554
    style B fill:#FEF3C7,stroke:#D97706,color:#422006
    style C fill:#FEF3C7,stroke:#D97706,color:#422006
    style E fill:#FEF3C7,stroke:#D97706,color:#422006
    style X fill:#FEF3C7,stroke:#D97706,color:#422006
    style O fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style O2 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style T fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style T2 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style R fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style RA fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style K fill:#F3F4F6,stroke:#6B7280,color:#111827
```

### Admin item through the task

A click on an ADMIN item when `install` was run as administrator.

```mermaid
sequenceDiagram
    actor U as User
    participant E as Explorer
    participant M as AND5_Context_Menu.exe<br/>(Medium)
    participant T as Task Scheduler<br/>AND5_Context_Menu_user
    participant H as AND5_Context_Menu.exe<br/>(elevated)
    participant P as powershell.exe

    U->>E: click on an ADMIN item
    E->>M: run id "path" "xml"
    M->>M: AND5_XmlLoad, AND5_XmlFindItem
    M->>M: admin = true, not elevated, task exists: verb task
    M->>T: AND5_TaskRun (Arg0 = id, Arg1 = path)
    alt task started
        T->>H: --no-task "xml of install" run id "path" (HighestAvailable, InteractiveToken)
        H->>H: exactly 6 words? AND5_XmlLoad, AND5_XmlFindItem
        H->>H: item admin true? verb open
        H->>P: ShellExecuteExW open powershell.exe (administrator, no UAC)
    else task did not start
        M->>P: ShellExecuteExW runas (UAC prompt)
    end
```

### Install and uninstall

```mermaid
flowchart TD
    I["install [xml]"] --> L{"XML found<br/>and loaded?"}
    L -->|no| X2["exit 2"]
    L -->|yes| EL{"process<br/>elevated?"}
    EL -->|yes| TI{"AND5_TaskInstall"}
    TI -->|"ok (WARNING in the message<br/>if exe or XML not protected)"| RG
    TI -->|failed| W5["code 5"] --> RG
    EL -->|no| RG["AND5_RegInstall"]
    RG --> D1["delete old AND5_* entries"]
    D1 --> WR["write targets and items<br/>HKCU\Software\Classes"]
    WR --> FT["write font of profile default<br/>HKCU\Console"]
    FT --> N1["SHChangeNotify"]
    N1 --> OK1["message: targets, items,<br/>consoles, skipped, task state<br/>exit 0 or 5"]
    RG -->|write failed| X3["exit 3"]

    UN["uninstall"] --> D2["delete AND5_* in Classes<br/>and SystemFileAssociations"]
    D2 -->|failed| X3b["exit 3"]
    D2 --> TU{"AND5_TaskUninstall"}
    TU -->|removed or not there| OK2["exit 0"]
    TU -->|no access| X5["exit 5<br/>run as administrator"]

    style I fill:#DBEAFE,stroke:#2563EB,color:#172554
    style UN fill:#DBEAFE,stroke:#2563EB,color:#172554
    style L fill:#FEF3C7,stroke:#D97706,color:#422006
    style EL fill:#FEF3C7,stroke:#D97706,color:#422006
    style TI fill:#FEF3C7,stroke:#D97706,color:#422006
    style TU fill:#FEF3C7,stroke:#D97706,color:#422006
    style RG fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style D1 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style WR fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style FT fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style N1 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style D2 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style OK1 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style OK2 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style X2 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style X3 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style X3b fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style X5 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style W5 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
```

### Registry tree

The keys that `install` writes (example: one item of each target).

```mermaid
flowchart LR
    C["HKCU\Software\Classes"] --> S["SystemFileAssociations"]
    S --> X1[".dll"] --> SH1["shell"] --> E1["AND5_.dll<br/>MUIVerb, Icon,<br/>SubCommands, CommandFlags"]
    E1 --> SS1["shell"] --> I1["test_dll_ps1_admin<br/>MUIVerb, Icon"] --> C1["command<br/>exe run id %1 xml"]
    S --> X2[".xml"] --> SH2["shell"] --> E2["AND5_.xml"] --> SS2["shell"] --> I2["test_xml_ps1_uac"] --> C2["command<br/>exe run id %1 xml"]
    C --> D["Directory"] --> SH3["shell"] --> E3["AND5_Directory"] --> SS3["shell"] --> I3["test_dir_ps1_user"] --> C3["command<br/>exe run id %1 xml"]
    C --> B["Directory\Background"] --> SH4["shell"] --> E4["AND5_Directory_Background"] --> SS4["shell"] --> I4["item id"] --> C4["command<br/>exe run id %V xml"]

    style C fill:#DBEAFE,stroke:#2563EB,color:#172554
    style S fill:#DBEAFE,stroke:#2563EB,color:#172554
    style E1 fill:#FEF3C7,stroke:#D97706,color:#422006
    style E2 fill:#FEF3C7,stroke:#D97706,color:#422006
    style E3 fill:#FEF3C7,stroke:#D97706,color:#422006
    style E4 fill:#FEF3C7,stroke:#D97706,color:#422006
    style I1 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style I2 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style I3 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style I4 fill:#DCFCE7,stroke:#16A34A,color:#14532D
    style C1 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style C2 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style C3 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
    style C4 fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D
```

### Run mode and exit codes

```mermaid
stateDiagram-v2
    [*] --> Args : wWinMain
    Args --> Exit1 : wrong command or arguments
    Args --> LoadXml : run id path xml
    LoadXml --> Exit2 : XML missing or broken
    LoadXml --> FindItem : AND5_XmlLoad
    FindItem --> Exit4 : id not found
    FindItem --> CheckScript : AND5_XmlFindItem
    CheckScript --> Exit4 : script file not found
    CheckScript --> ChooseVerb : AND5_CfgResolveCommand
    ChooseVerb --> Started : open, task or runas
    ChooseVerb --> Cancelled : UAC answer No
    ChooseVerb --> Exit4 : ShellExecuteExW failed
    Started --> Exit0
    Cancelled --> Exit0
    Exit0 --> [*]
    Exit1 --> [*]
    Exit2 --> [*]
    Exit4 --> [*]

    classDef work fill:#DBEAFE,stroke:#2563EB,color:#172554
    classDef ok fill:#DCFCE7,stroke:#16A34A,color:#14532D
    classDef err fill:#FEE2E2,stroke:#DC2626,color:#7F1D1D

    class Args,LoadXml,FindItem,CheckScript,ChooseVerb work
    class Started,Cancelled,Exit0 ok
    class Exit1,Exit2,Exit4 err
```

Exit codes 3 (registry) and 5 (task) come only from `install` and `uninstall` (see [Install and uninstall](#install-and-uninstall)).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | OK. |
| 1 | Wrong command or arguments. |
| 2 | XML is missing or broken, or has no usable target. |
| 3 | Registry write or delete failed. |
| 4 | Item id not found, or script file not found, or the script did not start. |
| 4 | Also when the task is asked to start an item that is not `<admin>true</admin>`. |
| 5 | Task `AND5_Context_Menu_<user>` not created (`install` as administrator) or not removed (`uninstall` not as administrator). |
| 6 | Wrong arguments from the task, or a task of an old version (`--no-task` not as the first word): run `install` as administrator. |

## Build

Needs Visual Studio 2022 with the C++ desktop workload. Run in Developer PowerShell, in the repository folder:

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Result: `bin\AND5_Context_Menu.exe`. One file, no installer.

## Run

```powershell
AND5_Context_Menu.exe install                              # XML from %AND5_SCRIPTS_HOME%
AND5_Context_Menu.exe install D:\path\my_menu.xml          # custom XML
AND5_Context_Menu.exe uninstall --quiet                    # for scripts
```

## Test results (2026-11-27)

| Test | Expected | Result |
|---|---|---|
| No arguments, `--quiet` | exit 1 | OK |
| Broken XML | exit 2, registry not changed | OK |
| XML with `<!DOCTYPE>` | exit 2 | OK |
| Missing XML | exit 2 | OK |
| Test XML: duplicate id, bad id, no command, no key | only the good item is written | OK |
| `Directory\Background` style key | command has `%V` | OK |
| `run` with unknown id | exit 4 | OK |
| `install` of the example XML | 3 entries, 4 items, full icon paths, command with quotes and XML path | OK |
| `install` again | same state, entries of the old XML removed | OK |
| `uninstall` | exit 0, no `AND5_*` entry left | OK |
| `run` with a real script and UAC | PowerShell starts as admin | Not tested (needs a person at the screen) |
| Path with spaces and `'` in Explorer | The script gets the full path | Not tested |

## Test results (2026-11-28, admin items without UAC)

| Test | Expected | Result |
|---|---|---|
| Build, `/W4` | 0 warnings | OK |
| `install --quiet` elevated | exit 0, task `AND5_Context_Menu_andrey`: HighestAvailable, InteractiveToken, priority 4 | OK |
| `run --dry` from a Medium process (test task, RunLevel Limited), `<admin>true` | verb `task` | OK |
| `run` from a Medium process, folder with a space | exit 0, no UAC, script: admin=True, argument and working folder correct, priority Normal | OK |
| `run --dry` elevated | verb `open` | OK |
| `uninstall --quiet` elevated, then `install` | exit 0, task removed, then created again | OK |
| `run --dry` from a Medium process, `<admin>uac` (`test_*_ps1_uac`) | verb `runas` while the task exists | OK |
| Real click in Explorer | no UAC prompt | Not tested (needs a person at the screen) |

## Changes 2026-12-01 (security)

| Change | Where |
|---|---|
| Quotes `‘ ’ ‚ ‛` doubled like `'`; control characters refused | `AND5_ExecQuote` |
| `.bat`/`.cmd`: path with `% ^ & \| < > ! " ( )` refused | `AND5_ExecItem` |
| Full path of `powershell.exe`; a cut path is an error | `AND5_ExecItem` |
| XML fixed in the task, first in the arguments; exact count of words; old task form refused | `AND5_TaskInstall`, `wWinMain` |
| The task starts only `<admin>true</admin>` items | `AND5_ExecItem` |
| `install` warns when the exe or the XML can be changed without administrator rights | `AND5_MainInstall`, `AND5_sec.c` |
| DLLs only from System32 (`/DEPENDENTLOADFLAG:0x800`, `SetDefaultDllDirectories`) | `CMakeLists.txt`, `wWinMain` |
| Trailing `\` of a path (`C:\`) doubled in the task argument | `AND5_TaskRun` |
| Exe icon in `src\AND5_ok.ico`: a clean clone builds | `AND5_app.rc` |

Built with MSVC 14.37, `/W4`, 0 warnings. Tests:

| Test | Result |
|---|---|
| Path `a’;calc;‘b'c`: `’’`, `‘‘`, `''` in the command | OK |
| Path with a TAB | refused (message) |
| `.bat` item, path with `&` or `%PATH%` | refused (message) |
| `.bat` item, path with a space | OK, command built |
| `run ... --no-task` (old task form) | exit 6 |
| `--no-task <xml> run id x C:\evil.xml` (7 words) | refused (message) |
| `install` elevated, XML on `F:` (Everyone: Full) | exit 0, task created: `--no-task "<xml>" run "$(Arg0)" "$(Arg1)"` |
| `run test_xml_ps1_admin` from a Medium process (test task, RunLevel Limited) | verb `task`, exit 0, PowerShell elevated, no UAC |
| `uninstall` | exit 0, no `AND5_*` key left |
| `/DEPENDENTLOADFLAG` in the exe (`dumpbin /loadconfig`) | `0x800` |

A stricter mode was tried and removed the same day: the task only with `install --task`, only with exe, XML and scripts that only administrators can change, machine variables only and `-NoProfile`. On the test server no folder can be protected (`C:\` and `F:\` give Full Control to Users and Everyone), so `<admin>` items always asked UAC.

## Open items

- [ ] Test `run` with a real click in Explorer and the UAC prompt.
- [ ] Remove the old `HKCR` keys from `200` (`--legacy`, needs admin).
- [ ] Fix line 38 and the password print in `100`, `101`, `300` (outside this program).
- [ ] Option to install for all users (`HKLM`, admin).
- [ ] Warn at `install` if an icon file is missing.

## License

MIT License. Copyright (c) 2026 Andrey Naralchuk. See [LICENSE](../LICENSE).
