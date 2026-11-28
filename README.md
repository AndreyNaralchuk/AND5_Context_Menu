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

**Status: working.** Built with MSVC, `/W4`, 0 warnings. A real click in Explorer is not tested yet.

## UI example

Right click on a folder in Explorer. The menu **Andreys Tools** has the items of the target `Directory` from `AND5_context_menu.xml` (left: the XML in Notepad++).

![UI example: Andreys Tools context menu on a folder](docs/UI_example.png)

- ADMIN: administrator rights, no UAC prompt (after `install` as administrator).
- USER: rights of the user, green console window.
- UAC (always asks): administrator rights, always with the UAC prompt.
- Explorer sorts the sub-items by their `<id>` (registry key name), not by the order in the XML.

## Quick start

```powershell
# Build (Developer PowerShell, Visual Studio 2022)
cmake -S F:\DEV_HOME\AI_Projects\AND5_Context_Menu -B F:\DEV_HOME\AI_Projects\AND5_Context_Menu\build -G "Visual Studio 17 2022" -A x64
cmake --build F:\DEV_HOME\AI_Projects\AND5_Context_Menu\build --config Release

# Install the menu. As administrator: <admin> items start without the UAC prompt.
F:\DEV_HOME\AI_Projects\AND5_Context_Menu\bin\AND5_Context_Menu.exe install
```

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

The test menu `AND5_SCRIPTS_HOME\AND5_context_menu.xml` has ADMIN, USER and UAC items for `.dll`, `.xml` and folders.

Security: with the task, each program of this user can get administrator rights without UAC. Use it only on your own admin workstation or server.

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

## License

MIT License. Copyright (c) 2026 Andrey Naralchuk. See [LICENSE](LICENSE).
