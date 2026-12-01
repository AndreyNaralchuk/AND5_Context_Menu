#include "AND5_app.h"
#include <aclapi.h>
#include <sddl.h>
#include <pathcch.h>
#include <wctype.h>

// install as administrator warns when the exe or the XML can be changed without administrator rights:
// the task starts the items as administrator without UAC, and any program of the user can start it.

#define SEC_PATH_CCH 1024

// The file and its folder: a user must not change, replace or delete the file,
// or put a file next to it (a DLL next to the exe).
#define SEC_RIGHTS_NEAR (FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_DELETE_CHILD | DELETE | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL)

// Upper folders: a user must not rename or replace the folder below.
// New files or folders in C:\ or C:\ProgramData do not change an existing path.
#define SEC_RIGHTS_UPPER (FILE_DELETE_CHILD | DELETE | WRITE_DAC | WRITE_OWNER | GENERIC_ALL)

// Administrators, SYSTEM, TrustedInstaller. The user and its groups are not trusted:
// a not elevated program has the same user SID.
static BOOL AND5_SecTrusted(_In_ PSID p_Sid)
{
    static PCWSTR const trusted[] =
    {
        L"S-1-5-32-544",
        L"S-1-5-18",
        L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464"
    };
    PWSTR text;
    BOOL ok = FALSE;

    if (!ConvertSidToStringSidW(p_Sid, &text))
        return FALSE;

    for (ULONG i = 0; !ok && i < ARRAYSIZE(trusted); i++)
        ok = !_wcsicmp(text, trusted[i]);

    LocalFree(text);
    return ok;
}

// One file or folder: a trusted owner (the owner can always change the DACL),
// and no ACE gives p_Rights to an account that is not trusted.
static BOOL AND5_SecCheckOne(_In_ PCWSTR p_Path, _In_ ACCESS_MASK p_Rights)
{
    PSECURITY_DESCRIPTOR sd = NULL;
    PSID owner = NULL;
    PACL dacl = NULL;
    BOOL ok;

    if (GetNamedSecurityInfoW(p_Path, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner, NULL, &dacl, NULL, &sd) != ERROR_SUCCESS)
        return FALSE;

    // A NULL DACL gives full access to everyone.
    ok = owner && dacl && AND5_SecTrusted(owner);

    for (DWORD i = 0; ok && i < dacl->AceCount; i++)
    {
        PACE_HEADER header;

        if (!GetAce(dacl, i, (PVOID *)&header))
        {
            ok = FALSE;
            break;
        }

        // An inherit-only ACE is for the children, not for this object.
        if ((header->AceFlags & INHERIT_ONLY_ACE) || header->AceType == ACCESS_DENIED_ACE_TYPE)
            continue;

        // Object and callback ACEs are not expected on files: not checked, so not trusted.
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE)
        {
            ok = FALSE;
            break;
        }

        if ((((PACCESS_ALLOWED_ACE)header)->Mask & p_Rights) && !AND5_SecTrusted((PSID)&((PACCESS_ALLOWED_ACE)header)->SidStart))
            ok = FALSE;
    }

    LocalFree(sd);
    return ok;
}

// TRUE: only administrators can change the file, its folder and the folders above.
// Links and junctions on the way are resolved first. A network path is not accepted.
BOOL AND5_SecIsProtected(_In_ PCWSTR p_Path)
{
    WCHAR path[SEC_PATH_CCH];
    HANDLE file;
    DWORD length;
    ULONG level = 0;

    file = CreateFileW(p_Path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    length = GetFinalPathNameByHandleW(file, path, ARRAYSIZE(path), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle(file);

    if (!length || length >= ARRAYSIZE(path))
        return FALSE;

    // "\\?\C:\dir\file" -> "C:\dir\file". "\\?\UNC\..." is a network path.
    if (wcsncmp(path, L"\\\\?\\", 4) || !iswalpha(path[4]) || path[5] != L':')
        return FALSE;

    MoveMemory(path, path + 4, (wcslen(path + 4) + 1) * sizeof(WCHAR));

    for (;;)
    {
        if (!AND5_SecCheckOne(path, level < 2 ? SEC_RIGHTS_NEAR : SEC_RIGHTS_UPPER))
            return FALSE;

        // S_FALSE: the root of the drive is checked.
        if (PathCchRemoveFileSpec(path, ARRAYSIZE(path)) != S_OK)
            break;

        level++;
    }

    return TRUE;
}
