#include "AND5_app.h"
#include <shlwapi.h>
#include <stdarg.h>

#define AND5_TEST_VALUE_CCH 1024
#define AND5_TEST_LINE_CCH 2048
#define AND5_TEST_EXTS_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts"

// Add a formatted line to the report. A text that is too long is cut.
static VOID AND5_TestAdd(_Inout_updates_z_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch, _In_z_ PCWSTR p_Format, ...)
{
    WCHAR line[AND5_TEST_LINE_CCH];
    va_list args;

    va_start(args, p_Format);
    StringCchVPrintfW(line, ARRAYSIZE(line), p_Format, args);
    va_end(args);

    StringCchCatW(p_Text, p_Cch, line);
}

// Read a string value. p_Name NULL means the (Default) value. The text is not expanded.
static BOOL AND5_TestReadString(_In_ HKEY p_Root, _In_ PCWSTR p_SubKey, _In_opt_ PCWSTR p_Name, _Out_writes_(p_Cch) PWSTR p_Value, _In_ ULONG p_Cch)
{
    DWORD bytes = p_Cch * sizeof(WCHAR);

    p_Value[0] = UNICODE_NULL;

    return RegGetValueW(p_Root, p_SubKey, p_Name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND, NULL, p_Value, &bytes) == ERROR_SUCCESS;
}

static BOOL AND5_TestKeyExists(_In_ HKEY p_Root, _In_ PCWSTR p_SubKey)
{
    HKEY key;

    if (RegOpenKeyExW(p_Root, p_SubKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return FALSE;

    RegCloseKey(key);
    return TRUE;
}

// One line with the full registry path of a string value and its content.
static VOID AND5_TestAddValue(_Inout_updates_z_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch, _In_ HKEY p_Root, _In_ PCWSTR p_RootName, _In_ PCWSTR p_SubKey, _In_opt_ PCWSTR p_Name)
{
    WCHAR value[AND5_TEST_VALUE_CCH];
    PCWSTR name = p_Name ? p_Name : L"(Default)";

    if (AND5_TestReadString(p_Root, p_SubKey, p_Name, value, ARRAYSIZE(value)))
        AND5_TestAdd(p_Text, p_Cch, L"  %s\\%s\r\n      %s = %s\r\n", p_RootName, p_SubKey, name, value);
    else
        AND5_TestAdd(p_Text, p_Cch, L"  %s\\%s\r\n      %s = (not found)\r\n", p_RootName, p_SubKey, name);
}

// Names of all values of a key (OpenWithProgids and OpenWithList keep their data in the names or the values).
static VOID AND5_TestAddValueNames(_Inout_updates_z_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch, _In_ HKEY p_Root, _In_ PCWSTR p_RootName, _In_ PCWSTR p_SubKey)
{
    HKEY key;
    WCHAR name[256];
    DWORD index = 0;

    if (RegOpenKeyExW(p_Root, p_SubKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
    {
        AND5_TestAdd(p_Text, p_Cch, L"  %s\\%s\r\n      (key not found)\r\n", p_RootName, p_SubKey);
        return;
    }

    AND5_TestAdd(p_Text, p_Cch, L"  %s\\%s\r\n", p_RootName, p_SubKey);

    for (;;)
    {
        DWORD cch = ARRAYSIZE(name);

        if (RegEnumValueW(key, index++, name, &cch, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;

        AND5_TestAdd(p_Text, p_Cch, L"      %s\r\n", name[0] ? name : L"(Default)");
    }

    RegCloseKey(key);
}

// How many AND5_* menu entries are under HKCU\<p_SubKey>.
static ULONG AND5_TestCountMenu(_In_ PCWSTR p_SubKey)
{
    HKEY key;
    WCHAR name[256];
    DWORD index = 0;
    ULONG count = 0;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, p_SubKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return 0;

    for (;;)
    {
        DWORD cch = ARRAYSIZE(name);

        if (RegEnumKeyExW(key, index++, name, &cch, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;

        if (!_wcsnicmp(name, AND5_KEY_PREFIX, ARRAYSIZE(AND5_KEY_PREFIX) - 1))
            count++;
    }

    RegCloseKey(key);
    return count;
}

// What Windows says about the "open" verb of the extension (AssocQueryStringW follows UserChoice).
static VOID AND5_TestAddAssocString(_Inout_updates_z_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch, _In_ PCWSTR p_Title, _In_ ASSOCSTR p_Type, _In_ PCWSTR p_Extension)
{
    WCHAR value[AND5_TEST_VALUE_CCH];
    DWORD cch = ARRAYSIZE(value);
    HRESULT hr = AssocQueryStringW(ASSOCF_NONE, p_Type, p_Extension, L"open", value, &cch);

    if (SUCCEEDED(hr))
        AND5_TestAdd(p_Text, p_Cch, L"  %s: %s\r\n", p_Title, value);
    else
        AND5_TestAdd(p_Text, p_Cch, L"  %s: (not found, 0x%08lX)\r\n", p_Title, (ULONG)hr);
}

// Build the report: which program opens the extension and where the registry keeps it.
BOOL AND5_TestAssoc(_In_ PCWSTR p_Extension, _Out_writes_(p_Cch) PWSTR p_Text, _In_ ULONG p_Cch)
{
    WCHAR ext[64];
    WCHAR subKey[AND5_TEST_VALUE_CCH];
    WCHAR progId[AND5_TEST_VALUE_CCH];
    WCHAR hkcuProgId[AND5_TEST_VALUE_CCH];
    WCHAR hkcrProgId[AND5_TEST_VALUE_CCH];
    PCWSTR source;
    BOOL hasUserChoice;
    BOOL hasHkcu;
    BOOL hasHkcr;

    p_Text[0] = UNICODE_NULL;

    if (!p_Extension[0])
        return FALSE;

    if (FAILED(StringCchPrintfW(ext, ARRAYSIZE(ext), L"%s%s", p_Extension[0] == L'.' ? L"" : L".", p_Extension)))
        return FALSE;

    AND5_TestAdd(p_Text, p_Cch, L"Default program for %s\r\n\r\n", ext);

    // 1. Explorer reads UserChoice first. This is the choice of the user ("Open with" - "Always").
    StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"%s\\%s\\UserChoice", AND5_TEST_EXTS_KEY, ext);
    hasUserChoice = AND5_TestReadString(HKEY_CURRENT_USER, subKey, L"ProgId", progId, ARRAYSIZE(progId));
    AND5_TestAdd(p_Text, p_Cch, L"1. User choice (it wins)\r\n");
    AND5_TestAddValue(p_Text, p_Cch, HKEY_CURRENT_USER, L"HKCU", subKey, L"ProgId");

    // 2. The class registration of the extension: HKCU is the user, HKCR is HKCU and HKLM together.
    StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"Software\\Classes\\%s", ext);
    hasHkcu = AND5_TestReadString(HKEY_CURRENT_USER, subKey, NULL, hkcuProgId, ARRAYSIZE(hkcuProgId));
    AND5_TestAdd(p_Text, p_Cch, L"\r\n2. Class of the extension\r\n");
    AND5_TestAddValue(p_Text, p_Cch, HKEY_CURRENT_USER, L"HKCU", subKey, NULL);
    AND5_TestAddValue(p_Text, p_Cch, HKEY_LOCAL_MACHINE, L"HKLM", subKey, NULL);

    hasHkcr = AND5_TestReadString(HKEY_CLASSES_ROOT, ext, NULL, hkcrProgId, ARRAYSIZE(hkcrProgId));
    AND5_TestAddValue(p_Text, p_Cch, HKEY_CLASSES_ROOT, L"HKCR", ext, NULL);

    // 3. The other programs that the user can choose.
    AND5_TestAdd(p_Text, p_Cch, L"\r\n3. Other programs offered for the extension\r\n");
    StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"%s\\%s\\OpenWithProgids", AND5_TEST_EXTS_KEY, ext);
    AND5_TestAddValueNames(p_Text, p_Cch, HKEY_CURRENT_USER, L"HKCU", subKey);
    StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"%s\\%s\\OpenWithList", AND5_TEST_EXTS_KEY, ext);
    AND5_TestAddValueNames(p_Text, p_Cch, HKEY_CURRENT_USER, L"HKCU", subKey);

    // 4. The ProgId that is in use: the user choice, else the class of the extension.
    if (hasUserChoice)
        source = L"user choice";
    else if (hasHkcu)
    {
        StringCchCopyW(progId, ARRAYSIZE(progId), hkcuProgId);
        source = L"HKCU class";
    }
    else if (hasHkcr)
    {
        StringCchCopyW(progId, ARRAYSIZE(progId), hkcrProgId);
        source = L"HKCR class";
    }
    else
        source = NULL;

    AND5_TestAdd(p_Text, p_Cch, L"\r\n4. ProgId in use\r\n");

    if (!source || !progId[0])
        AND5_TestAdd(p_Text, p_Cch, L"  (none: the extension has no program)\r\n");
    else
    {
        AND5_TestAdd(p_Text, p_Cch, L"  %s (from: %s)\r\n", progId, source);

        // 5. Where the ProgId is registered and how it starts the program.
        StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"Software\\Classes\\%s", progId);
        AND5_TestAdd(p_Text, p_Cch, L"\r\n5. Registration of the ProgId\r\n");
        AND5_TestAdd(p_Text, p_Cch, L"  HKCU\\%s - %s\r\n", subKey, AND5_TestKeyExists(HKEY_CURRENT_USER, subKey) ? L"exists" : L"no");
        AND5_TestAdd(p_Text, p_Cch, L"  HKLM\\%s - %s\r\n", subKey, AND5_TestKeyExists(HKEY_LOCAL_MACHINE, subKey) ? L"exists" : L"no");
        StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"%s\\shell\\open\\command", progId);
        AND5_TestAddValue(p_Text, p_Cch, HKEY_CLASSES_ROOT, L"HKCR", subKey, NULL);

        // 6. The menu entries of this program, in the keys that Explorer reads.
        AND5_TestAdd(p_Text, p_Cch, L"\r\n6. AND5 menu entries (HKCU)\r\n");
        StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"Software\\Classes\\%s\\shell", ext);
        AND5_TestAdd(p_Text, p_Cch, L"  %s - %lu\r\n", subKey, AND5_TestCountMenu(subKey));
        StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"Software\\Classes\\%s\\shell", progId);
        AND5_TestAdd(p_Text, p_Cch, L"  %s - %lu\r\n", subKey, AND5_TestCountMenu(subKey));
    }

    // Explorer reads this key for every file of the extension, whatever the ProgId is.
    StringCchPrintfW(subKey, ARRAYSIZE(subKey), L"Software\\Classes\\SystemFileAssociations\\%s\\shell", ext);
    AND5_TestAdd(p_Text, p_Cch, L"  %s - %lu (works with any default program)\r\n", subKey, AND5_TestCountMenu(subKey));

    // 7. The answer of Windows itself.
    AND5_TestAdd(p_Text, p_Cch, L"\r\n7. Windows answer (AssocQueryString, verb open)\r\n");
    AND5_TestAddAssocString(p_Text, p_Cch, L"Program name", ASSOCSTR_FRIENDLYAPPNAME, ext);
    AND5_TestAddAssocString(p_Text, p_Cch, L"Executable ", ASSOCSTR_EXECUTABLE, ext);
    AND5_TestAddAssocString(p_Text, p_Cch, L"Command    ", ASSOCSTR_COMMAND, ext);

    return TRUE;
}

// Write the report to the standard output, or to the console of the parent. FALSE: no output place.
BOOL AND5_TestWrite(_In_ PCWSTR p_Text)
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    ULONG cch = (ULONG)wcslen(p_Text);
    DWORD written;
    DWORD mode;
    BOOL ok = FALSE;

    if (!out || out == INVALID_HANDLE_VALUE)
    {
        // The GUI exe has no console. A parent console can be taken.
        if (!AttachConsole(ATTACH_PARENT_PROCESS))
            return FALSE;

        out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);

        if (out == INVALID_HANDLE_VALUE)
            return FALSE;

        ok = WriteConsoleW(out, p_Text, cch, &written, NULL);
        CloseHandle(out);
        return ok;
    }

    if (GetConsoleMode(out, &mode))
        return WriteConsoleW(out, p_Text, cch, &written, NULL);

    // A file or a pipe gets UTF-8.
    int bytes = WideCharToMultiByte(CP_UTF8, 0, p_Text, (int)cch, NULL, 0, NULL, NULL);
    PSTR buffer = bytes > 0 ? HeapAlloc(GetProcessHeap(), 0, bytes) : NULL;

    if (buffer)
    {
        WideCharToMultiByte(CP_UTF8, 0, p_Text, (int)cch, buffer, bytes, NULL, NULL);
        ok = WriteFile(out, buffer, (DWORD)bytes, &written, NULL);
        HeapFree(GetProcessHeap(), 0, buffer);
    }

    return ok;
}
