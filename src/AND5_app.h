#pragma once

#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "AND5_resource.h"

#define AND5_APP_NAME L"AND5_Context_Menu"
#define AND5_APP_TITLE L"Andreys Context Menu"
#define AND5_XML_NAME L"AND5_context_menu.xml"
#define AND5_KEY_PREFIX L"AND5_"
#define AND5_TEST_TEXT_CCH 8192
#define AND5_CLASSES_KEY L"Software\\Classes"
#define AND5_ABOUT_TEXT L"This context menu created by Andrey Naralchuk to speed up routine operations.\nCopyright 2026."

// Explorer CommandFlags: divider line above or below the entry
#define AND5_SEP_BEFORE 0x20
#define AND5_SEP_AFTER 0x40

// Exit codes
#define AND5_EXIT_OK 0
#define AND5_EXIT_ARGS 1
#define AND5_EXIT_XML 2
#define AND5_EXIT_REG 3
#define AND5_EXIT_ITEM 4
#define AND5_EXIT_TASK 5
#define AND5_EXIT_SECURITY 6    // task mode: wrong arguments, or a task of an old version

// Console profile: <console id="...">. All values are optional.
#define AND5_CONSOLE_DEFAULT L"default"
#define AND5_CONSOLE_FONT_CCH 32

// <admin>: false = rights of the user; true = administrator (task without UAC, else "runas");
// uac = always "runas" with the UAC prompt.
#define AND5_ADMIN_NO 0
#define AND5_ADMIN_YES 1
#define AND5_ADMIN_UAC 2

typedef struct _AND5_CONSOLE
{
    WCHAR Id[64];
    WCHAR Title[128];
    WCHAR Font[AND5_CONSOLE_FONT_CCH];
    WCHAR WorkDir[MAX_PATH];
    ULONG FontSize;     // pixels; 0: not set
    LONG Foreground;    // ConsoleColor 0..15; -1: not set
    LONG Background;    // ConsoleColor 0..15; -1: not set
    ULONG Width;        // 0: not set
    ULONG Height;
    ULONG BufferWidth;
    ULONG BufferHeight;
    LONG NoExit;        // -1: not set (the window stays open), 0, 1
    LONG Admin;         // -1: not set (as administrator), else AND5_ADMIN_*
} AND5_CONSOLE, *PAND5_CONSOLE;

typedef struct _AND5_ITEM
{
    WCHAR Id[64];
    WCHAR Name[128];
    WCHAR Icon[MAX_PATH];
    WCHAR Command[MAX_PATH];
    WCHAR Args[128];
    WCHAR Console[64];  // id of a console profile; empty: "default"
    LONG Admin;         // -1: not set (the profile decides), else AND5_ADMIN_*
} AND5_ITEM, *PAND5_ITEM;

typedef struct _AND5_TARGET
{
    WCHAR Key[128];
    WCHAR Name[128];
    WCHAR Icon[MAX_PATH];
    DWORD Flags;        // CommandFlags: AND5_SEP_BEFORE, AND5_SEP_AFTER
    PAND5_ITEM Items;
    ULONG Count;
} AND5_TARGET, *PAND5_TARGET;

typedef struct _AND5_MENU
{
    PAND5_TARGET Targets;
    ULONG Count;
    ULONG Skipped;      // items, targets, consoles or console values left out
    PAND5_CONSOLE Consoles;
    ULONG ConsoleCount;
} AND5_MENU, *PAND5_MENU;

typedef struct _AND5_CONFIG
{
    WCHAR Root[MAX_PATH];
    WCHAR Home[MAX_PATH];
    WCHAR XmlFile[MAX_PATH];
    WCHAR ExePath[MAX_PATH];
} AND5_CONFIG;

extern AND5_CONFIG gl_AND5_AppConfig;

// AND5_config.c
BOOL AND5_CfgInit(_In_opt_ PCWSTR p_XmlFile);
BOOL AND5_CfgResolveIcon(_In_ PCWSTR p_Icon, _Out_writes_(p_Cch) PWSTR p_Path, _In_ ULONG p_Cch);
BOOL AND5_CfgResolveCommand(_In_ PCWSTR p_Command, _Out_writes_(p_Cch) PWSTR p_Path, _In_ ULONG p_Cch);

// AND5_xml.c
BOOL AND5_XmlLoad(_In_ PCWSTR p_XmlFile, _Out_ PAND5_MENU p_Menu);
VOID AND5_XmlFree(_Inout_ PAND5_MENU p_Menu);
PAND5_ITEM AND5_XmlFindItem(_In_ PAND5_MENU p_Menu, _In_ PCWSTR p_Id);

// AND5_reg.c
BOOL AND5_RegInstall(_In_ PAND5_MENU p_Menu);
BOOL AND5_RegUninstall(VOID);

// AND5_test.c
BOOL AND5_TestAssoc(_In_ PCWSTR p_Extension, _Out_writes_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch);
BOOL AND5_TestWrite(_In_ PCWSTR p_Text);

// AND5_console.c
VOID AND5_ConsoleInit(_Out_ PAND5_CONSOLE p_Console);
BOOL AND5_ConsoleParseBool(_In_ PCWSTR p_Text, _Out_ PLONG p_Value);
BOOL AND5_ConsoleParseAdmin(_In_ PCWSTR p_Text, _Out_ PLONG p_Value);
LONG AND5_ConsoleAdmin(_In_ PAND5_ITEM p_Item, _In_opt_ PAND5_CONSOLE p_Console);
BOOL AND5_ConsoleSetField(_Inout_ PAND5_CONSOLE p_Console, _In_ PCWSTR p_Tag, _In_ PCWSTR p_Text);
ULONG AND5_ConsoleCheck(_Inout_ PAND5_CONSOLE p_Console);
PAND5_CONSOLE AND5_ConsoleFind(_In_ PAND5_MENU p_Menu, _In_ PCWSTR p_Id);
BOOL AND5_ConsoleWorkDir(_In_opt_ PAND5_CONSOLE p_Console, _Out_writes_(p_Cch) PWSTR p_Dir, _In_ ULONG p_Cch);
BOOL AND5_ConsoleNoExit(_In_opt_ PAND5_CONSOLE p_Console);
BOOL AND5_ConsolePrefix(_In_opt_ PAND5_CONSOLE p_Console, _Out_writes_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch);
BOOL AND5_ConsoleWriteFont(_In_ PAND5_MENU p_Menu);

// AND5_task.c
BOOL AND5_TaskIsElevated(VOID);
BOOL AND5_TaskName(_Out_writes_(p_Cch) PWSTR p_Name, _In_ ULONG p_Cch);
BOOL AND5_TaskInstall(VOID);
BOOL AND5_TaskUninstall(VOID);
BOOL AND5_TaskExists(VOID);
BOOL AND5_TaskRun(_In_ PCWSTR p_Id, _In_opt_ PCWSTR p_Path, _In_ PCWSTR p_XmlFile);

// AND5_sec.c
BOOL AND5_SecIsProtected(_In_ PCWSTR p_Path);

// AND5_exec.c
extern BOOL gl_AND5_ExecDryRun;
extern BOOL gl_AND5_ExecNoTask;
BOOL AND5_ExecQuote(_Out_writes_(p_Cch) PWSTR p_Dest, _In_ ULONG p_Cch, _In_ PCWSTR p_Source);
BOOL AND5_ExecItem(_In_opt_ HWND p_Window, _In_ PAND5_ITEM p_Item, _In_opt_ PAND5_CONSOLE p_Console, _In_opt_ PCWSTR p_Path);
