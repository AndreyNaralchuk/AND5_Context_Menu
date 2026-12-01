#include "AND5_app.h"
#define COBJMACROS
#define SECURITY_WIN32
#include <taskschd.h>
#include <security.h>

#define TASK_NAME_CCH 160
#define TASK_USER_CCH 256
#define TASK_XML_CCH 8192

// Task "AND5_Context_Menu_<user>" in the root folder of Task Scheduler.
// install (as administrator) registers it with "Run with highest privileges" for the current user.
// run starts it for an <admin> item: the script gets administrator rights and UAC does not ask.

BOOL AND5_TaskIsElevated(VOID)
{
    HANDLE token;
    TOKEN_ELEVATION elevation = { 0 };
    DWORD bytes = 0;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return FALSE;

    if (!GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &bytes))
        elevation.TokenIsElevated = 0;

    CloseHandle(token);
    return elevation.TokenIsElevated != 0;
}

BOOL AND5_TaskName(_Out_writes_(p_Cch) PWSTR p_Name, _In_ ULONG p_Cch)
{
    WCHAR user[TASK_USER_CCH];
    DWORD cch = ARRAYSIZE(user);

    if (!GetUserNameW(user, &cch))
        return FALSE;

    return SUCCEEDED(StringCchPrintfW(p_Name, p_Cch, L"%s_%s", AND5_APP_NAME, user));
}

// Copy p_Source to the end of p_Dest. & < > " become XML entities.
static BOOL AND5_TaskXmlCat(_Inout_updates_(p_Cch) PWSTR p_Dest, _In_ ULONG p_Cch, _In_ PCWSTR p_Source)
{
    WCHAR one[2] = { 0 };

    for (; *p_Source; p_Source++)
    {
        PCWSTR text;

        switch (*p_Source)
        {
        case L'&': text = L"&amp;"; break;
        case L'<': text = L"&lt;"; break;
        case L'>': text = L"&gt;"; break;
        case L'"': text = L"&quot;"; break;
        default: one[0] = *p_Source; text = one; break;
        }

        if (FAILED(StringCchCatW(p_Dest, p_Cch, text)))
            return FALSE;
    }

    return TRUE;
}

// Connect to Task Scheduler and open the root folder. COM must be started.
static BOOL AND5_TaskConnect(_Out_ ITaskService **p_Service, _Out_ ITaskFolder **p_Folder)
{
    VARIANT empty;
    BSTR root;
    HRESULT hr;

    *p_Service = NULL;
    *p_Folder = NULL;
    VariantInit(&empty);

    if (FAILED(CoCreateInstance(&CLSID_TaskScheduler, NULL, CLSCTX_INPROC_SERVER, &IID_ITaskService, (PVOID *)p_Service)))
        return FALSE;

    root = SysAllocString(L"\\");
    hr = root ? ITaskService_Connect(*p_Service, empty, empty, empty, empty) : E_OUTOFMEMORY;

    if (SUCCEEDED(hr))
        hr = ITaskService_GetFolder(*p_Service, root, p_Folder);

    SysFreeString(root);

    if (FAILED(hr))
    {
        ITaskService_Release(*p_Service);
        *p_Service = NULL;
        *p_Folder = NULL;
        return FALSE;
    }

    return TRUE;
}

static VOID AND5_TaskDisconnect(_In_opt_ ITaskService *p_Service, _In_opt_ ITaskFolder *p_Folder)
{
    if (p_Folder)
        ITaskFolder_Release(p_Folder);

    if (p_Service)
        ITaskService_Release(p_Service);
}

// Open the registered task of this user. NULL: there is no task or no access.
static IRegisteredTask *AND5_TaskOpen(_In_ ITaskFolder *p_Folder)
{
    WCHAR name[TASK_NAME_CCH];
    IRegisteredTask *task = NULL;
    BSTR bstrName;

    if (!AND5_TaskName(name, ARRAYSIZE(name)))
        return NULL;

    bstrName = SysAllocString(name);

    if (bstrName && FAILED(ITaskFolder_GetTask(p_Folder, bstrName, &task)))
        task = NULL;

    SysFreeString(bstrName);
    return task;
}

BOOL AND5_TaskInstall(VOID)
{
    WCHAR name[TASK_NAME_CCH];
    WCHAR user[TASK_USER_CCH];
    WCHAR xml[TASK_XML_CCH];
    ULONG cch = ARRAYSIZE(user);
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL;
    IRegisteredTask *task = NULL;
    VARIANT empty;
    VARIANT sddl;
    BSTR bstrName = NULL;
    BSTR bstrXml = NULL;
    HRESULT init;
    BOOL ok = FALSE;

    if (!AND5_TaskName(name, ARRAYSIZE(name)) || !GetUserNameExW(NameSamCompatible, user, &cch))
        return FALSE;

    // Priority 4 is "normal". The default 7 gives the script "below normal".
    // --no-task: the started instance does not start the task again.
    // Arguments: --no-task "<xml>" run "$(Arg0)" "$(Arg1)". The XML file of install is fixed and goes
    // first: Task Scheduler puts the values of the caller in as they are, so a quote in them can add
    // words at the end, but cannot change the first words. run checks the exact count (AND5_main.c).
    xml[0] = UNICODE_NULL;

    if (FAILED(StringCchCatW(xml, ARRAYSIZE(xml),
            L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
            L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
            L"<RegistrationInfo><Author>" AND5_APP_NAME L"</Author>"
            L"<Description>Starts the &lt;admin&gt; items of the context menu with administrator rights, without UAC prompt. "
            L"Created by '" AND5_APP_NAME L".exe install' as administrator, removed by 'uninstall' as administrator.</Description>"
            L"</RegistrationInfo>"
            L"<Principals><Principal id=\"Author\"><UserId>")) ||
        !AND5_TaskXmlCat(xml, ARRAYSIZE(xml), user) ||
        FAILED(StringCchCatW(xml, ARRAYSIZE(xml),
            L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
            L"<Settings><MultipleInstancesPolicy>Parallel</MultipleInstancesPolicy>"
            L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
            L"<AllowStartOnDemand>true</AllowStartOnDemand><AllowHardTerminate>true</AllowHardTerminate>"
            L"<ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>4</Priority><Enabled>true</Enabled></Settings>"
            L"<Actions Context=\"Author\"><Exec><Command>")) ||
        !AND5_TaskXmlCat(xml, ARRAYSIZE(xml), gl_AND5_AppConfig.ExePath) ||
        FAILED(StringCchCatW(xml, ARRAYSIZE(xml), L"</Command><Arguments>--no-task \"")) ||
        !AND5_TaskXmlCat(xml, ARRAYSIZE(xml), gl_AND5_AppConfig.XmlFile) ||
        FAILED(StringCchCatW(xml, ARRAYSIZE(xml), L"\" run \"$(Arg0)\" \"$(Arg1)\"</Arguments></Exec></Actions></Task>")))
        return FALSE;

    init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    if (AND5_TaskConnect(&service, &folder))
    {
        VariantInit(&empty);
        VariantInit(&sddl);
        bstrName = SysAllocString(name);
        bstrXml = SysAllocString(xml);

        if (bstrName && bstrXml && SUCCEEDED(ITaskFolder_RegisterTask(folder, bstrName, bstrXml, TASK_CREATE_OR_UPDATE,
            empty, empty, TASK_LOGON_INTERACTIVE_TOKEN, sddl, &task)))
        {
            IRegisteredTask_Release(task);
            ok = TRUE;
        }

        SysFreeString(bstrName);
        SysFreeString(bstrXml);
    }

    AND5_TaskDisconnect(service, folder);

    if (SUCCEEDED(init))
        CoUninitialize();

    return ok;
}

// TRUE: the task is removed or was not there.
BOOL AND5_TaskUninstall(VOID)
{
    WCHAR name[TASK_NAME_CCH];
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL;
    IRegisteredTask *task;
    BSTR bstrName;
    HRESULT init;
    BOOL ok = FALSE;

    if (!AND5_TaskName(name, ARRAYSIZE(name)))
        return FALSE;

    init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    if (AND5_TaskConnect(&service, &folder))
    {
        task = AND5_TaskOpen(folder);

        if (!task)
            ok = TRUE;
        else
        {
            IRegisteredTask_Release(task);
            bstrName = SysAllocString(name);
            ok = bstrName && SUCCEEDED(ITaskFolder_DeleteTask(folder, bstrName, 0));
            SysFreeString(bstrName);
        }
    }

    AND5_TaskDisconnect(service, folder);

    if (SUCCEEDED(init))
        CoUninitialize();

    return ok;
}

BOOL AND5_TaskExists(VOID)
{
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL;
    IRegisteredTask *task;
    HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    BOOL ok = FALSE;

    if (AND5_TaskConnect(&service, &folder))
    {
        task = AND5_TaskOpen(folder);

        if (task)
        {
            IRegisteredTask_Release(task);
            ok = TRUE;
        }
    }

    AND5_TaskDisconnect(service, folder);

    if (SUCCEEDED(init))
        CoUninitialize();

    return ok;
}

// Start the task with $(Arg0) = id, $(Arg1) = path. The task has its own XML file (install);
// p_XmlFile is not given to it.
BOOL AND5_TaskRun(_In_ PCWSTR p_Id, _In_opt_ PCWSTR p_Path, _In_ PCWSTR p_XmlFile)
{
    WCHAR path[MAX_PATH * 2 + 2];
    PCWSTR values[2] = { p_Id, path };
    SIZE_T length;
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL;
    IRegisteredTask *task = NULL;
    IRunningTask *running = NULL;
    VARIANT params;
    HRESULT init;
    BOOL ok = FALSE;

    UNREFERENCED_PARAMETER(p_XmlFile);

    // "$(Arg1)" is in quotes. A path like C:\ would end with \" and the quote would be text:
    // the backslashes at the end are doubled, then the command line gives them back once.
    if (FAILED(StringCchCopyW(path, ARRAYSIZE(path), p_Path ? p_Path : L"")))
        return FALSE;

    length = wcslen(path);

    for (SIZE_T i = length; i > 0 && path[i - 1] == L'\\'; i--)
    {
        if (FAILED(StringCchCatW(path, ARRAYSIZE(path), L"\\")))
            return FALSE;
    }

    init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    VariantInit(&params);

    if (AND5_TaskConnect(&service, &folder) && (task = AND5_TaskOpen(folder)) != NULL)
    {
        params.vt = VT_ARRAY | VT_BSTR;
        params.parray = SafeArrayCreateVector(VT_BSTR, 0, ARRAYSIZE(values));
        ok = params.parray != NULL;

        for (LONG i = 0; ok && i < (LONG)ARRAYSIZE(values); i++)
        {
            BSTR value = SysAllocString(values[i]);

            // SafeArrayPutElement keeps a copy.
            ok = value && SUCCEEDED(SafeArrayPutElement(params.parray, &i, value));
            SysFreeString(value);
        }

        if (ok && SUCCEEDED(IRegisteredTask_Run(task, params, &running)))
            IRunningTask_Release(running);
        else
            ok = FALSE;

        if (!params.parray)
            params.vt = VT_EMPTY;

        VariantClear(&params);
        IRegisteredTask_Release(task);
    }

    AND5_TaskDisconnect(service, folder);

    if (SUCCEEDED(init))
        CoUninitialize();

    return ok;
}
