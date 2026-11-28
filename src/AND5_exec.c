#include "AND5_app.h"
#include <pathcch.h>

#define EXEC_PARAMS_CCH 4096
#define EXEC_PREFIX_CCH 2048

// --dry: the command is written to the output and not started (test).
BOOL gl_AND5_ExecDryRun;

// --no-task: do not start the task (the task itself calls run with it).
BOOL gl_AND5_ExecNoTask;

// Copy p_Source to p_Dest and double every ' (PowerShell single-quoted string).
BOOL AND5_ExecQuote(_Out_writes_(p_Cch) PWSTR p_Dest, _In_ ULONG p_Cch, _In_ PCWSTR p_Source)
{
    ULONG n = 0;

    for (; *p_Source; p_Source++)
    {
        if (n + 3 > p_Cch)
            return FALSE;

        if (*p_Source == L'\'')
            p_Dest[n++] = L'\'';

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
    WCHAR text[MAX_PATH + 64];
    PCWSTR verb;
    LONG admin;
    DWORD attributes;

    if (!AND5_CfgResolveCommand(p_Item->Command, script, MAX_PATH))
        StringCchCopyW(script, MAX_PATH, p_Item->Command);

    attributes = GetFileAttributesW(script);

    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        StringCchPrintfW(text, ARRAYSIZE(text), L"Executable file is not found.\n%s", script);
        MessageBoxW(p_Window, text, L"Warning", MB_OK | MB_ICONWARNING);
        return FALSE;
    }

    // Old scripts (300) read "<path>#<option>" from $Args.
    if (p_Item->Args[0])
        StringCchPrintfW(argument, ARRAYSIZE(argument), L"%s#%s", p_Path ? p_Path : L"", p_Item->Args);
    else
        StringCchCopyW(argument, ARRAYSIZE(argument), p_Path ? p_Path : L"");

    if (!AND5_ExecQuote(scriptQuoted, ARRAYSIZE(scriptQuoted), script) ||
        !AND5_ExecQuote(argumentQuoted, ARRAYSIZE(argumentQuoted), argument) ||
        !AND5_ConsolePrefix(p_Console, prefix, ARRAYSIZE(prefix)) ||
        FAILED(StringCchPrintfW(params, ARRAYSIZE(params), L"-ExecutionPolicy ByPass %s-Command \"%s& '%s' '%s'\"",
            AND5_ConsoleNoExit(p_Console) ? L"-NoExit " : L"", prefix, scriptQuoted, argumentQuoted)))
    {
        MessageBoxW(p_Window, L"The path is too long.", L"Warning", MB_OK | MB_ICONWARNING);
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
        WCHAR dry[EXEC_PARAMS_CCH + MAX_PATH + 32];

        StringCchPrintfW(dry, ARRAYSIZE(dry), L"powershell.exe %s\r\nworkdir: %s\r\nverb: %s\r\n", params, workDir, verb);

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
    sei.lpFile = L"powershell.exe";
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
