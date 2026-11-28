#include "AND5_app.h"
#include <stdarg.h>
#include <wchar.h>
#include <wctype.h>

#define AND5_CONSOLE_PS_KEY L"Console\\%SystemRoot%_System32_WindowsPowerShell_v1.0_powershell.exe"
#define AND5_CONSOLE_PS32_KEY L"Console\\%SystemRoot%_SysWOW64_WindowsPowerShell_v1.0_powershell.exe"
#define AND5_CONSOLE_MAX_SIZE 9999
#define AND5_CONSOLE_MAX_FONT 72

// Names of System.ConsoleColor, in the order of their values.
static PCWSTR const AND5_CONSOLE_COLORS[16] =
{
    L"Black", L"DarkBlue", L"DarkGreen", L"DarkCyan", L"DarkRed", L"DarkMagenta", L"DarkYellow", L"Gray",
    L"DarkGray", L"Blue", L"Green", L"Cyan", L"Red", L"Magenta", L"Yellow", L"White"
};

VOID AND5_ConsoleInit(_Out_ PAND5_CONSOLE p_Console)
{
    ZeroMemory(p_Console, sizeof(AND5_CONSOLE));
    p_Console->Foreground = -1;
    p_Console->Background = -1;
    p_Console->NoExit = -1;
    p_Console->Admin = -1;
}

static BOOL AND5_ConsoleParseColor(_In_ PCWSTR p_Text, _Out_ PLONG p_Color)
{
    for (ULONG i = 0; i < ARRAYSIZE(AND5_CONSOLE_COLORS); i++)
    {
        if (!_wcsicmp(p_Text, AND5_CONSOLE_COLORS[i]))
        {
            *p_Color = (LONG)i;
            return TRUE;
        }
    }

    return FALSE;
}

// Digits only, 1..p_Max.
static BOOL AND5_ConsoleParseNumber(_In_ PCWSTR p_Text, _In_ ULONG p_Max, _Out_ PULONG p_Value)
{
    PWSTR end;
    ULONG value;

    if (!iswdigit(p_Text[0]))
        return FALSE;

    value = wcstoul(p_Text, &end, 10);

    if (*end || !value || value > p_Max)
        return FALSE;

    *p_Value = value;
    return TRUE;
}

BOOL AND5_ConsoleParseBool(_In_ PCWSTR p_Text, _Out_ PLONG p_Value)
{
    if (!_wcsicmp(p_Text, L"true") || !_wcsicmp(p_Text, L"yes") || !wcscmp(p_Text, L"1"))
        *p_Value = 1;
    else if (!_wcsicmp(p_Text, L"false") || !_wcsicmp(p_Text, L"no") || !wcscmp(p_Text, L"0"))
        *p_Value = 0;
    else
        return FALSE;

    return TRUE;
}

// <admin>: true / false (as AND5_ConsoleParseBool) or "uac" (always "runas", UAC prompt).
BOOL AND5_ConsoleParseAdmin(_In_ PCWSTR p_Text, _Out_ PLONG p_Value)
{
    if (!_wcsicmp(p_Text, L"uac"))
    {
        *p_Value = AND5_ADMIN_UAC;
        return TRUE;
    }

    return AND5_ConsoleParseBool(p_Text, p_Value);
}

// A text that goes into the PowerShell command line cannot have a double quote.
static BOOL AND5_ConsoleCopyText(_Out_writes_(p_Cch) PWSTR p_Dest, _In_ ULONG p_Cch, _In_ PCWSTR p_Text)
{
    if (!p_Text[0] || wcschr(p_Text, L'"'))
        return FALSE;

    return SUCCEEDED(StringCchCopyW(p_Dest, p_Cch, p_Text));
}

// One child tag of <console>. FALSE: unknown tag or wrong value; the value is left out.
BOOL AND5_ConsoleSetField(_Inout_ PAND5_CONSOLE p_Console, _In_ PCWSTR p_Tag, _In_ PCWSTR p_Text)
{
    if (!wcscmp(p_Tag, L"id"))
        return SUCCEEDED(StringCchCopyW(p_Console->Id, ARRAYSIZE(p_Console->Id), p_Text));

    if (!wcscmp(p_Tag, L"title"))
        return AND5_ConsoleCopyText(p_Console->Title, ARRAYSIZE(p_Console->Title), p_Text);

    if (!wcscmp(p_Tag, L"font"))
        return AND5_ConsoleCopyText(p_Console->Font, ARRAYSIZE(p_Console->Font), p_Text);

    if (!wcscmp(p_Tag, L"workdir"))
        return AND5_ConsoleCopyText(p_Console->WorkDir, ARRAYSIZE(p_Console->WorkDir), p_Text);

    if (!wcscmp(p_Tag, L"fontsize"))
        return AND5_ConsoleParseNumber(p_Text, AND5_CONSOLE_MAX_FONT, &p_Console->FontSize);

    if (!wcscmp(p_Tag, L"foreground"))
        return AND5_ConsoleParseColor(p_Text, &p_Console->Foreground);

    if (!wcscmp(p_Tag, L"background"))
        return AND5_ConsoleParseColor(p_Text, &p_Console->Background);

    if (!wcscmp(p_Tag, L"width"))
        return AND5_ConsoleParseNumber(p_Text, AND5_CONSOLE_MAX_SIZE, &p_Console->Width);

    if (!wcscmp(p_Tag, L"height"))
        return AND5_ConsoleParseNumber(p_Text, AND5_CONSOLE_MAX_SIZE, &p_Console->Height);

    if (!wcscmp(p_Tag, L"bufferwidth"))
        return AND5_ConsoleParseNumber(p_Text, AND5_CONSOLE_MAX_SIZE, &p_Console->BufferWidth);

    if (!wcscmp(p_Tag, L"bufferheight"))
        return AND5_ConsoleParseNumber(p_Text, AND5_CONSOLE_MAX_SIZE, &p_Console->BufferHeight);

    if (!wcscmp(p_Tag, L"noexit"))
        return AND5_ConsoleParseBool(p_Text, &p_Console->NoExit);

    if (!wcscmp(p_Tag, L"admin"))
        return AND5_ConsoleParseAdmin(p_Text, &p_Console->Admin);

    return FALSE;
}

// Start as administrator ("runas", UAC prompt) or not: <item><admin>, else <admin> of the
// profile, else AND5_ADMIN_YES (the behavior before the tag).
// The result is AND5_ADMIN_NO, AND5_ADMIN_YES or AND5_ADMIN_UAC.
LONG AND5_ConsoleAdmin(_In_ PAND5_ITEM p_Item, _In_opt_ PAND5_CONSOLE p_Console)
{
    if (p_Item->Admin >= 0)
        return p_Item->Admin;

    if (p_Console && p_Console->Admin >= 0)
        return p_Console->Admin;

    return AND5_ADMIN_YES;
}

// Check the values together at </console>. The result is the number of values left out.
ULONG AND5_ConsoleCheck(_Inout_ PAND5_CONSOLE p_Console)
{
    ULONG skipped = 0;

    // The window cannot be bigger than its buffer.
    if (p_Console->Width && p_Console->BufferWidth && p_Console->Width > p_Console->BufferWidth)
    {
        p_Console->BufferWidth = 0;
        skipped++;
    }

    if (p_Console->Height && p_Console->BufferHeight && p_Console->Height > p_Console->BufferHeight)
    {
        p_Console->BufferHeight = 0;
        skipped++;
    }

    return skipped;
}

// The profile with the id, else "default", else NULL (no console settings).
PAND5_CONSOLE AND5_ConsoleFind(_In_ PAND5_MENU p_Menu, _In_ PCWSTR p_Id)
{
    for (ULONG i = 0; p_Id[0] && i < p_Menu->ConsoleCount; i++)
    {
        if (!wcscmp(p_Menu->Consoles[i].Id, p_Id))
            return &p_Menu->Consoles[i];
    }

    for (ULONG i = 0; i < p_Menu->ConsoleCount; i++)
    {
        if (!wcscmp(p_Menu->Consoles[i].Id, AND5_CONSOLE_DEFAULT))
            return &p_Menu->Consoles[i];
    }

    return NULL;
}

// <workdir> as a full path ("VAR#path" like <command>).
// FALSE: not set, or the folder does not exist (then the folder of the clicked file is used).
BOOL AND5_ConsoleWorkDir(_In_opt_ PAND5_CONSOLE p_Console, _Out_writes_(p_Cch) PWSTR p_Dir, _In_ ULONG p_Cch)
{
    DWORD attributes;

    p_Dir[0] = UNICODE_NULL;

    if (!p_Console || !p_Console->WorkDir[0])
        return FALSE;

    if (!AND5_CfgResolveCommand(p_Console->WorkDir, p_Dir, p_Cch) && FAILED(StringCchCopyW(p_Dir, p_Cch, p_Console->WorkDir)))
        return FALSE;

    attributes = GetFileAttributesW(p_Dir);

    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        p_Dir[0] = UNICODE_NULL;
        return FALSE;
    }

    return TRUE;
}

// Without a value the window stays open, as before the profiles.
BOOL AND5_ConsoleNoExit(_In_opt_ PAND5_CONSOLE p_Console)
{
    return !p_Console || p_Console->NoExit != 0;
}

static BOOL AND5_ConsoleAdd(_Inout_updates_z_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch, _In_z_ PCWSTR p_Format, ...)
{
    size_t length;
    va_list args;
    HRESULT hr;

    if (FAILED(StringCchLengthW(p_Text, p_Cch, &length)))
        return FALSE;

    va_start(args, p_Format);
    hr = StringCchVPrintfW(p_Text + length, p_Cch - (ULONG)length, p_Format, args);
    va_end(args);

    return SUCCEEDED(hr);
}

// PowerShell commands that set the window. They go before the script call in -Command.
// Only single quotes are used, because the whole -Command is in double quotes.
BOOL AND5_ConsolePrefix(_In_opt_ PAND5_CONSOLE p_Console, _Out_writes_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch)
{
    WCHAR dir[MAX_PATH];
    WCHAR quoted[MAX_PATH * 2];
    ULONG bufferWidth;
    BOOL ok = TRUE;

    p_Text[0] = UNICODE_NULL;

    if (!p_Console)
        return TRUE;

    if (p_Console->Title[0])
    {
        ok = ok && AND5_ExecQuote(quoted, ARRAYSIZE(quoted), p_Console->Title);
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"$Host.UI.RawUI.WindowTitle='%s';", quoted);
    }

    if (p_Console->Foreground >= 0)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"$Host.UI.RawUI.ForegroundColor='%s';", AND5_CONSOLE_COLORS[p_Console->Foreground]);

    if (p_Console->Background >= 0)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"$Host.UI.RawUI.BackgroundColor='%s';", AND5_CONSOLE_COLORS[p_Console->Background]);

    // Without <bufferwidth> the buffer is as wide as the window: no horizontal scroll bar.
    // Buffer, window, then buffer again: one of the two orders always works,
    // whether the window gets bigger or smaller. A size that does not fit the screen is left out.
    bufferWidth = p_Console->BufferWidth ? p_Console->BufferWidth : p_Console->Width;

    if (bufferWidth)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{[console]::BufferWidth=%lu}catch{};", bufferWidth);

    if (p_Console->Width)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{[console]::WindowWidth=%lu}catch{};", p_Console->Width);

    if (bufferWidth)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{[console]::BufferWidth=%lu}catch{};", bufferWidth);

    if (p_Console->BufferHeight)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{[console]::BufferHeight=%lu}catch{};", p_Console->BufferHeight);

    if (p_Console->Height)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{if([console]::BufferHeight -lt %lu){[console]::BufferHeight=%lu};[console]::WindowHeight=%lu}catch{};",
            p_Console->Height, p_Console->Height, p_Console->Height);

    if (p_Console->BufferHeight)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"try{[console]::BufferHeight=%lu}catch{};", p_Console->BufferHeight);

    // A new background color shows on the whole window only after a clear.
    if (p_Console->Background >= 0)
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"Clear-Host;");

    // An elevated process can start in System32, so the folder is also set in the command.
    if (AND5_ConsoleWorkDir(p_Console, dir, ARRAYSIZE(dir)))
    {
        ok = ok && AND5_ExecQuote(quoted, ARRAYSIZE(quoted), dir);
        ok = ok && AND5_ConsoleAdd(p_Text, p_Cch, L"Set-Location -LiteralPath '%s';", quoted);
    }

    return ok;
}

// Font of the PowerShell windows: HKCU\Console\<powershell.exe>, 64 and 32 bit.
// Only the "default" profile has it: the font of one window cannot change
// when the script starts as administrator (no STARTUPINFO with "runas").
BOOL AND5_ConsoleWriteFont(_In_ PAND5_MENU p_Menu)
{
    static PCWSTR const keys[] = { AND5_CONSOLE_PS_KEY, AND5_CONSOLE_PS32_KEY };
    PAND5_CONSOLE console = AND5_ConsoleFind(p_Menu, AND5_CONSOLE_DEFAULT);

    if (!console || wcscmp(console->Id, AND5_CONSOLE_DEFAULT))
        return TRUE;

    for (ULONG i = 0; i < ARRAYSIZE(keys); i++)
    {
        if (console->Font[0])
        {
            DWORD bytes = (DWORD)((wcslen(console->Font) + 1) * sizeof(WCHAR));

            if (RegSetKeyValueW(HKEY_CURRENT_USER, keys[i], L"FaceName", REG_SZ, console->Font, bytes) != ERROR_SUCCESS)
                return FALSE;
        }

        // FontSize: height in the high word, width 0 (from the font).
        if (console->FontSize)
        {
            DWORD size = console->FontSize << 16;

            if (RegSetKeyValueW(HKEY_CURRENT_USER, keys[i], L"FontSize", REG_DWORD, &size, sizeof(size)) != ERROR_SUCCESS)
                return FALSE;
        }
    }

    return TRUE;
}
