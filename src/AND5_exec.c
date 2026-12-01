#include "AND5_app.h"
#include <pathcch.h>

#define EXEC_PARAMS_CCH 4096
#define EXEC_PREFIX_CCH 2048

// --dry: the command is written to the output and not started (test).
BOOL gl_AND5_ExecDryRun;

// --no-task: do not start the task (the task itself calls run with it). This is the task mode:
// the process is elevated without UAC and starts only <admin>true</admin> items.
BOOL gl_AND5_ExecNoTask;

// cmd.exe cannot take these characters safely in an argument: % is expanded even in quotes.
#define EXEC_CMD_UNSAFE L"%^&|<>!\"()"

// PowerShell ends a single-quoted string also at the typographic quotes U+2018..U+201B
// (CodeGeneration.EscapeSingleQuotedStringContent). Each of them is doubled like '.
static BOOL AND5_ExecIsQuote(_In_ WCHAR p_Char)
{
    return p_Char == L'\'' || (p_Char >= 0x2018 && p_Char <= 0x201B);
}

// Copy p_Source to p_Dest for a PowerShell single-quoted string.
// FALSE: too long, or a control character (no file name has one).
BOOL AND5_ExecQuote(_Out_writes_(p_Cch) PWSTR p_Dest, _In_ ULONG p_Cch, _In_ PCWSTR p_Source)
{
    ULONG n = 0;

    for (; *p_Source; p_Source++)
    {
        if (n + 3 > p_Cch || *p_Source < L' ')
            return FALSE;

        if (AND5_ExecIsQuote(*p_Source))
            p_Dest[n++] = *p_Source;

        p_Dest[n++] = *p_Source;
    }

    p_Dest[n] = UNICODE_NULL;
    return TRUE;
}

// Working folder is the clicked folder, or the folder of the clicked file.
static VOID AND5_ExecWorkDir(_In_opt_ PCWSTR p_Path, _Out_writes_(p_Cch) PWSTR p_Dir, _In_ ULONG p_Cch)
{
    DWORD attributes;

    p_Dir[0] = UNICODE_NULL;

    if (!p_Path || !p_Path[0] || FAILED(StringCchCopyW(p_Dir, p_Cch, p_Path)))
        return;

    attributes = GetFileAttributesW(p_Path);

    if (attributes == INVALID_FILE_ATTRIBUTES)
        p_Dir[0] = UNICODE_NULL;
    else if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
        PathCchRemoveFileSpec(p_Dir, p_Cch);
}

BOOL AND5_ExecItem(_In_opt_ HWND p_Window, _In_ PAND5_ITEM p_Item, _In_opt_ PAND5_CONSOLE p_Console, _In_opt_ PCWSTR p_Path)
{
    SHELLEXECUTEINFOW sei = { sizeof(sei) };
    WCHAR script[MAX_PATH];
    WCHAR argument[MAX_PATH + 160];
    WCHAR scriptQuoted[MAX_PATH * 2];
    WCHAR argumentQuoted[(MAX_PATH + 160) * 2];
    WCHAR params[EXEC_PARAMS_CCH];
    WCHAR prefix[EXEC_PREFIX_CCH];
    WCHAR workDir[MAX_PATH];
    WCHAR text[MAX_PATH + 160];
    WCHAR powershell[MAX_PATH];
    PCWSTR verb;
    PCWSTR extension;
    LONG admin;
    DWORD attributes;

    if (!AND5_CfgResolveCommand(p_Item->Command, script, MAX_PATH) && FAILED(StringCchCopyW(script, MAX_PATH, p_Item->Command)))
    {
        MessageBoxW(p_Window, L"The path is too long.", L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    attributes = GetFileAttributesW(script);

    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        StringCchPrintfW(text, ARRAYSIZE(text), L"Executable file is not found.\n%s", script);
        MessageBoxW(p_Window, text, L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    // Old scripts (300) read "<path>#<option>" from $Args. A cut path would be another path.
    if (FAILED(p_Item->Args[0] ?
        StringCchPrintfW(argument, ARRAYSIZE(argument), L"%s#%s", p_Path ? p_Path : L"", p_Item->Args) :
        StringCchCopyW(argument, ARRAYSIZE(argument), p_Path ? p_Path : L"")))
    {
        MessageBoxW(p_Window, L"The path is too long.", L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    // PowerShell gives the argument of a .bat or .cmd to cmd.exe, in quotes only when it has a space.
    if (SUCCEEDED(PathCchFindExtension(script, MAX_PATH, &extension)) &&
        (!_wcsicmp(extension, L".bat") || !_wcsicmp(extension, L".cmd")) && wcspbrk(argument, EXEC_CMD_UNSAFE))
    {
        StringCchPrintfW(text, ARRAYSIZE(text), L"The path has characters that a .bat script cannot take safely:\n%s\n\n%s", EXEC_CMD_UNSAFE, argument);
        MessageBoxW(p_Window, text, L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    // The full path: no powershell.exe from the clicked folder or from PATH.
    if (!GetSystemDirectoryW(powershell, ARRAYSIZE(powershell)) ||
        FAILED(PathCchAppend(powershell, ARRAYSIZE(powershell), L"WindowsPowerShell\\v1.0\\powershell.exe")))
        return FALSE;

    if (!AND5_ExecQuote(scriptQuoted, ARRAYSIZE(scriptQuoted), script) ||
        !AND5_ExecQuote(argumentQuoted, ARRAYSIZE(argumentQuoted), argument) ||
        !AND5_ConsolePrefix(p_Console, prefix, ARRAYSIZE(prefix)) ||
        FAILED(StringCchPrintfW(params, ARRAYSIZE(params), L"-ExecutionPolicy ByPass %s-Command \"%s& '%s' '%s'\"",
            AND5_ConsoleNoExit(p_Console) ? L"-NoExit " : L"", prefix, scriptQuoted, argumentQuoted)))
    {
        MessageBoxW(p_Window, L"The path is too long, or it has a control character.", L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    // <workdir> of the console profile wins over the folder of the clicked file.
    if (!AND5_ConsoleWorkDir(p_Console, workDir, ARRAYSIZE(workDir)))
        AND5_ExecWorkDir(p_Path, workDir, ARRAYSIZE(workDir));

    // "open" starts with the rights of this process: no UAC. It is enough when the item is not <admin>
    // or this process is already elevated (console "Administrator", the task).
    // "task": the task of install (as administrator) gives administrator rights without UAC.
    // "runas" asks UAC and gives administrator rights. <admin>uac</admin> always uses it
    // (Windows does not show the prompt when this process is already elevated).
    admin = AND5_ConsoleAdmin(p_Item, p_Console);

    // Task mode: the task is only for <admin>true</admin> items. Other items are not started by it.
    if (gl_AND5_ExecNoTask && admin != AND5_ADMIN_YES)
    {
        MessageBoxW(p_Window, L"This item is not an <admin>true</admin> item. The task does not start it.", L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    if (admin == AND5_ADMIN_UAC)
        verb = L"runas";
    else if (admin == AND5_ADMIN_NO || AND5_TaskIsElevated())
        verb = L"open";
    else if (!gl_AND5_ExecNoTask && AND5_TaskExists())
        verb = L"task";
    else
        verb = L"runas";

    if (gl_AND5_ExecDryRun)
    {
        WCHAR dry[EXEC_PARAMS_CCH + MAX_PATH * 2 + 32];

        StringCchPrintfW(dry, ARRAYSIZE(dry), L"%s %s\r\nworkdir: %s\r\nverb: %s\r\n", powershell, params, workDir, verb);

        if (!AND5_TestWrite(dry))
            MessageBoxW(p_Window, dry, AND5_APP_TITLE, MB_OK | MB_ICONINFORMATION);

        return TRUE;
    }

    // The task calls "run <id> <path> <xml> --no-task" elevated. If it does not start, ask UAC.
    if (!_wcsicmp(verb, L"task"))
    {
        if (AND5_TaskRun(p_Item->Id, p_Path, gl_AND5_AppConfig.XmlFile))
            return TRUE;

        verb = L"runas";
    }

    sei.hwnd = p_Window;
    sei.lpVerb = verb;
    sei.lpFile = powershell;
    sei.lpParameters = params;
    sei.lpDirectory = workDir[0] ? workDir : NULL;
    sei.nShow = SW_SHOWNORMAL;

    // ERROR_CANCELLED: the user said No in the UAC prompt.
    if (!ShellExecuteExW(&sei))
    {
        if (GetLastError() == ERROR_CANCELLED)
            return TRUE;

        StringCchPrintfW(text, ARRAYSIZE(text), L"Command is not started.\n%s", script);
        MessageBoxW(p_Window, text, L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    return TRUE;
}
