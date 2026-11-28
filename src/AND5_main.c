#include "AND5_app.h"

#define MAIN_USAGE \
    L"AND5_Context_Menu.exe install [xml]\n" \
    L"AND5_Context_Menu.exe uninstall\n" \
    L"AND5_Context_Menu.exe run <id> \"<path>\" [xml] [--dry]\n" \
    L"AND5_Context_Menu.exe about\n" \
    L"AND5_Context_Menu.exe assoc [.ext]   (default program of the extension, default .xml)\n\n" \
    L"Without [xml] the file is %AND5_SCRIPTS_HOME%\\" AND5_XML_NAME L".\n" \
    L"--quiet: no message windows, the exit code tells the result.\n" \
    L"install as administrator: <admin> items start without UAC (task " AND5_APP_NAME L"_<user>).\n" \

// --quiet: for scripts. The exit code tells the result.
static BOOL gl_MainQuiet;

static VOID AND5_MainWarning(_In_ PCWSTR p_Title, _In_ PCWSTR p_Text)
{
    if (!gl_MainQuiet)
        MessageBoxW(NULL, p_Text, p_Title, MB_OK | MB_ICONWARNING);
}

static VOID AND5_MainInfo(_In_ PCWSTR p_Text)
{
    if (!gl_MainQuiet)
        MessageBoxW(NULL, p_Text, AND5_APP_TITLE, MB_OK | MB_ICONINFORMATION);
}

static int AND5_MainLoad(_In_opt_ PCWSTR p_XmlFile, _Out_ PAND5_MENU p_Menu)
{
    ZeroMemory(p_Menu, sizeof(AND5_MENU));

    if (!AND5_CfgInit(p_XmlFile))
    {
        AND5_MainWarning(L"XML file is not found", gl_AND5_AppConfig.XmlFile[0] ? gl_AND5_AppConfig.XmlFile : L"Set AND5_SCRIPTS_HOME or give the XML file as an argument.");
        return AND5_EXIT_XML;
    }

    if (!AND5_XmlLoad(gl_AND5_AppConfig.XmlFile, p_Menu))
    {
        AND5_MainWarning(L"XML file is not loaded", gl_AND5_AppConfig.XmlFile);
        return AND5_EXIT_XML;
    }

    return AND5_EXIT_OK;
}

static int AND5_MainInstall(_In_opt_ PCWSTR p_XmlFile)
{
    AND5_MENU menu;
    WCHAR text[MAX_PATH + 400];
    WCHAR task[160];
    PCWSTR noUac;
    ULONG items = 0;
    int code = AND5_MainLoad(p_XmlFile, &menu);

    if (code != AND5_EXIT_OK)
        return code;

    for (ULONG i = 0; i < menu.Count; i++)
        items += menu.Targets[i].Count;

    if (!AND5_TaskName(task, ARRAYSIZE(task)))
        task[0] = UNICODE_NULL;

    // Only an elevated install can register a task with "Run with highest privileges".
    if (AND5_TaskIsElevated())
    {
        if (AND5_TaskInstall())
            noUac = L"on, task";
        else
        {
            noUac = L"FAILED, task";
            code = AND5_EXIT_TASK;
        }
    }
    else
        noUac = AND5_TaskExists() ? L"on (old task kept), task" : L"off (install as administrator to turn on), task";

    if (AND5_RegInstall(&menu))
    {
        StringCchPrintfW(text, ARRAYSIZE(text), L"Context menu is installed.\nTargets: %lu, items: %lu, consoles: %lu, skipped: %lu.\n%s\n<admin> items without UAC: %s %s",
            menu.Count, items, menu.ConsoleCount, menu.Skipped, gl_AND5_AppConfig.XmlFile, noUac, task);

        if (code == AND5_EXIT_OK)
            AND5_MainInfo(text);
        else
            AND5_MainWarning(AND5_APP_TITLE, text);
    }
    else
    {
        AND5_MainWarning(AND5_APP_TITLE, L"Registry write failed.");
        code = AND5_EXIT_REG;
    }

    AND5_XmlFree(&menu);
    return code;
}

static int AND5_MainUninstall(VOID)
{
    // No XML needed. It removes every AND5_* entry.
    if (!AND5_RegUninstall())
    {
        AND5_MainWarning(AND5_APP_TITLE, L"Registry delete failed.");
        return AND5_EXIT_REG;
    }

    // The task of an elevated install. To delete it, uninstall must run as administrator too.
    if (!AND5_TaskUninstall())
    {
        AND5_MainWarning(AND5_APP_TITLE, L"Context menu is removed.\nThe task " AND5_APP_NAME L"_<user> is not removed. Run uninstall as administrator.");
        return AND5_EXIT_TASK;
    }

    AND5_MainInfo(L"Context menu is removed.");
    return AND5_EXIT_OK;
}

static int AND5_MainRun(_In_ PCWSTR p_Id, _In_opt_ PCWSTR p_Path, _In_opt_ PCWSTR p_XmlFile)
{
    AND5_MENU menu;
    PAND5_ITEM item;
    int code = AND5_MainLoad(p_XmlFile, &menu);

    if (code != AND5_EXIT_OK)
        return code;

    item = AND5_XmlFindItem(&menu, p_Id);

    if (!item)
    {
        AND5_MainWarning(L"Item is not found", p_Id);
        code = AND5_EXIT_ITEM;
    }
    else if (!AND5_ExecItem(NULL, item, AND5_ConsoleFind(&menu, item->Console), p_Path))
        code = AND5_EXIT_ITEM;

    AND5_XmlFree(&menu);
    return code;
}

// Test: which program opens the extension and where the registry keeps it.
// The report goes to the console or a redirected file. Without them it is a message window.
static int AND5_MainAssoc(_In_opt_ PCWSTR p_Extension)
{
    WCHAR text[AND5_TEST_TEXT_CCH];

    if (!AND5_TestAssoc(p_Extension && p_Extension[0] ? p_Extension : L".xml", text, ARRAYSIZE(text)))
    {
        AND5_MainWarning(AND5_APP_TITLE, L"The report is not built.");
        return AND5_EXIT_ARGS;
    }

    if (!AND5_TestWrite(text))
        AND5_MainInfo(text);

    return AND5_EXIT_OK;
}

int WINAPI wWinMain(_In_ HINSTANCE p_Instance, _In_opt_ HINSTANCE p_PrevInstance, _In_ PWSTR p_CmdLine, _In_ int p_CmdShow)
{
    PWSTR *argv;
    int argc;
    int code = AND5_EXIT_ARGS;

    UNREFERENCED_PARAMETER(p_Instance);
    UNREFERENCED_PARAMETER(p_PrevInstance);
    UNREFERENCED_PARAMETER(p_CmdLine);
    UNREFERENCED_PARAMETER(p_CmdShow);

    argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    // Take --quiet, --dry and --no-task out of the list, so the other arguments keep their places.
    for (int i = 1; argv && i < argc; i++)
    {
        if (!_wcsicmp(argv[i], L"--quiet") || !_wcsicmp(argv[i], L"--dry") || !_wcsicmp(argv[i], L"--no-task"))
        {
            if (!_wcsicmp(argv[i], L"--quiet"))
                gl_MainQuiet = TRUE;
            else if (!_wcsicmp(argv[i], L"--dry"))
                gl_AND5_ExecDryRun = TRUE;
            else
                gl_AND5_ExecNoTask = TRUE;

            MoveMemory(&argv[i], &argv[i + 1], (argc - i - 1) * sizeof(PWSTR));
            argc--;
            i--;
        }
    }

    if (!argv || argc < 2)
        AND5_MainInfo(MAIN_USAGE);
    else if (!_wcsicmp(argv[1], L"install"))
        code = AND5_MainInstall(argc > 2 ? argv[2] : NULL);
    else if (!_wcsicmp(argv[1], L"uninstall"))
        code = AND5_MainUninstall();
    else if (!_wcsicmp(argv[1], L"run") && argc > 2)
        code = AND5_MainRun(argv[2], argc > 3 ? argv[3] : NULL, argc > 4 ? argv[4] : NULL);
    else if (!_wcsicmp(argv[1], L"assoc"))
        code = AND5_MainAssoc(argc > 2 ? argv[2] : NULL);
    else if (!_wcsicmp(argv[1], L"about"))
    {
        AND5_MainInfo(AND5_ABOUT_TEXT);
        code = AND5_EXIT_OK;
    }
    else
        AND5_MainInfo(MAIN_USAGE);

    LocalFree(argv);
    return code;
}
