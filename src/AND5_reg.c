#include "AND5_app.h"
#include <shlobj.h>

#define REG_PATH_CCH 512

static BOOL AND5_RegHasPrefix(_In_ PCWSTR p_Name)
{
    return CompareStringOrdinal(p_Name, (int)min(wcslen(p_Name), wcslen(AND5_KEY_PREFIX)), AND5_KEY_PREFIX, -1, TRUE) == CSTR_EQUAL;
}

static BOOL AND5_RegPutString(_In_ PCWSTR p_SubKey, _In_opt_ PCWSTR p_Name, _In_ PCWSTR p_Value)
{
    DWORD bytes = (DWORD)((wcslen(p_Value) + 1) * sizeof(WCHAR));

    return RegSetKeyValueW(HKEY_CURRENT_USER, p_SubKey, p_Name, REG_SZ, p_Value, bytes) == ERROR_SUCCESS;
}

// "Directory\Background" -> "AND5_Directory_Background"
static VOID AND5_RegEntryName(_In_ PCWSTR p_Key, _Out_writes_(p_Cch) PWSTR p_Name, _In_ ULONG p_Cch)
{
    StringCchPrintfW(p_Name, p_Cch, L"%s%s", AND5_KEY_PREFIX, p_Key);

    for (PWSTR p = p_Name; *p; p++)
    {
        if (*p == L'\\')
            *p = L'_';
    }
}

// A folder background has no %1. Explorer gives the folder path in %V.
static PCWSTR AND5_RegVerbArgument(_In_ PCWSTR p_Key)
{
    SIZE_T length = wcslen(p_Key);
    SIZE_T suffix = ARRAYSIZE(L"Background") - 1;

    if (length >= suffix && !_wcsicmp(p_Key + length - suffix, L"Background"))
        return L"%V";

    return L"%1";
}

static BOOL AND5_RegWriteItem(_In_ PCWSTR p_Entry, _In_ PCWSTR p_VerbArgument, _In_ PAND5_ITEM p_Item)
{
    WCHAR subkey[REG_PATH_CCH];
    WCHAR icon[MAX_PATH];
    WCHAR command[MAX_PATH * 3];

    if (FAILED(StringCchPrintfW(subkey, ARRAYSIZE(subkey), L"%s\\shell\\%s", p_Entry, p_Item->Id)))
        return FALSE;

    if (!AND5_RegPutString(subkey, L"MUIVerb", p_Item->Name))
        return FALSE;

    if (AND5_CfgResolveIcon(p_Item->Icon, icon, ARRAYSIZE(icon)) && !AND5_RegPutString(subkey, L"Icon", icon))
        return FALSE;

    if (FAILED(StringCchCatW(subkey, ARRAYSIZE(subkey), L"\\command")))
        return FALSE;

    // The XML path is in the command, so the click works without AND5_SCRIPTS_HOME.
    if (FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" run %s \"%s\" \"%s\"",
        gl_AND5_AppConfig.ExePath, p_Item->Id, p_VerbArgument, gl_AND5_AppConfig.XmlFile)))
        return FALSE;

    return AND5_RegPutString(subkey, NULL, command);
}

// A file extension (".xml") goes to SystemFileAssociations\.xml. Explorer reads that key
// for every file of the extension, whatever program is the default (UserChoice).
// Other keys (Directory, Directory\Background, a ProgId) are used as they are.
static PCWSTR AND5_RegClassParent(_In_ PCWSTR p_Key)
{
    return p_Key[0] == L'.' ? L"\\SystemFileAssociations" : L"";
}

static BOOL AND5_RegWriteTarget(_In_ PAND5_TARGET p_Target)
{
    WCHAR name[160];
    WCHAR entry[REG_PATH_CCH];
    WCHAR icon[MAX_PATH];
    PCWSTR verbArgument = AND5_RegVerbArgument(p_Target->Key);

    AND5_RegEntryName(p_Target->Key, name, ARRAYSIZE(name));

    if (FAILED(StringCchPrintfW(entry, ARRAYSIZE(entry), L"%s%s\\%s\\shell\\%s", AND5_CLASSES_KEY, AND5_RegClassParent(p_Target->Key), p_Target->Key, name)))
        return FALSE;

    if (!AND5_RegPutString(entry, L"MUIVerb", p_Target->Name[0] ? p_Target->Name : AND5_APP_TITLE))
        return FALSE;

    if (AND5_CfgResolveIcon(p_Target->Icon, icon, ARRAYSIZE(icon)) && !AND5_RegPutString(entry, L"Icon", icon))
        return FALSE;

    if (p_Target->Flags && RegSetKeyValueW(HKEY_CURRENT_USER, entry, L"CommandFlags", REG_DWORD, &p_Target->Flags, sizeof(DWORD)) != ERROR_SUCCESS)
        return FALSE;

    // An empty SubCommands tells Explorer to read the submenu from the "shell" subkey.
    if (!AND5_RegPutString(entry, L"SubCommands", L""))
        return FALSE;

    for (ULONG i = 0; i < p_Target->Count; i++)
    {
        if (!AND5_RegWriteItem(entry, verbArgument, &p_Target->Items[i]))
            return FALSE;
    }

    return TRUE;
}

// Delete every "AND5_*" child of p_Parent\p_SubKey. Foreign keys stay.
static BOOL AND5_RegDeleteEntries(_In_ HKEY p_Parent, _In_ PCWSTR p_SubKey)
{
    HKEY shell;
    WCHAR child[256];
    DWORD index = 0;
    BOOL ok = TRUE;

    if (RegOpenKeyExW(p_Parent, p_SubKey, 0, KEY_READ | KEY_WRITE | DELETE, &shell) != ERROR_SUCCESS)
        return TRUE;

    for (;;)
    {
        DWORD cch = ARRAYSIZE(child);

        if (RegEnumKeyExW(shell, index, child, &cch, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
            break;

        if (!AND5_RegHasPrefix(child))
        {
            index++;
            continue;
        }

        // RegDeleteTreeW with a subkey name deletes the key itself too.
        // After a delete the next key moves to the same index.
        if (RegDeleteTreeW(shell, child) != ERROR_SUCCESS)
        {
            ok = FALSE;
            index++;
        }
    }

    RegCloseKey(shell);
    return ok;
}

// Delete the AND5_* entries of every class under HKCU\p_SubKey.
static BOOL AND5_RegDeleteInClasses(_In_ PCWSTR p_SubKey)
{
    HKEY classes;
    WCHAR name[256];
    WCHAR path[REG_PATH_CCH];
    DWORD index = 0;
    BOOL ok = TRUE;

    if (RegOpenKeyExW(HKEY_CURRENT_USER, p_SubKey, 0, KEY_READ, &classes) != ERROR_SUCCESS)
        return TRUE;

    for (;;)
    {
        DWORD cch = ARRAYSIZE(name);
        LONG rc = RegEnumKeyExW(classes, index++, name, &cch, NULL, NULL, NULL, NULL);

        if (rc == ERROR_NO_MORE_ITEMS)
            break;

        if (rc != ERROR_SUCCESS)
            continue;

        // <class>\shell and <class>\Background\shell (folder background).
        if (SUCCEEDED(StringCchPrintfW(path, ARRAYSIZE(path), L"%s\\shell", name)) && !AND5_RegDeleteEntries(classes, path))
            ok = FALSE;

        if (SUCCEEDED(StringCchPrintfW(path, ARRAYSIZE(path), L"%s\\Background\\shell", name)) && !AND5_RegDeleteEntries(classes, path))
            ok = FALSE;
    }

    RegCloseKey(classes);
    return ok;
}

BOOL AND5_RegUninstall(VOID)
{
    BOOL ok = AND5_RegDeleteInClasses(AND5_CLASSES_KEY);

    // SystemFileAssociations\<.ext> is one level deeper. Explorer reads it for every
    // file of the extension, whatever program is the default (UserChoice).
    if (!AND5_RegDeleteInClasses(AND5_CLASSES_KEY L"\\SystemFileAssociations"))
        ok = FALSE;

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return ok;
}

BOOL AND5_RegInstall(_In_ PAND5_MENU p_Menu)
{
    // Remove the old entries first. A target that left the XML leaves the registry too,
    // and a second install gives the same result.
    if (!AND5_RegUninstall())
        return FALSE;

    for (ULONG i = 0; i < p_Menu->Count; i++)
    {
        if (!AND5_RegWriteTarget(&p_Menu->Targets[i]))
            return FALSE;
    }

    // Font of the "default" console profile. It stays after uninstall: it is a setting of the user.
    if (!AND5_ConsoleWriteFont(p_Menu))
        return FALSE;

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
    return TRUE;
}
