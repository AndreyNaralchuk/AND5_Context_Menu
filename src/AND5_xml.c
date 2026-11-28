#include "AND5_app.h"
#include <objbase.h>
#include <initguid.h>
#include <xmllite.h>
#include <shlwapi.h>
#include <wctype.h>

typedef enum _XML_FIELD
{
    FieldNone,
    FieldKey,
    FieldId,
    FieldName,
    FieldIcon,
    FieldCommand,
    FieldArgs,
    FieldSeparator,
    FieldItemConsole,   // <item><console>: id of a profile
    FieldItemAdmin,     // <item><admin>: true / false / uac
    FieldConsoleValue   // a child tag of <console id="...">
} XML_FIELD;

typedef struct _XML_CONTEXT
{
    PAND5_MENU Menu;
    AND5_TARGET Target; // <target> being read; its children are <item> entries
    AND5_ITEM Item;     // <item> being read
    AND5_CONSOLE Console; // <console> profile being read
    WCHAR ConsoleTag[32]; // child tag of <console> being read
    BOOL InTarget;
    BOOL InItem;
    BOOL InConsole;
    XML_FIELD Field;
} XML_CONTEXT;

// Grow an array by one zeroed element.
static PVOID AND5_XmlGrow(_In_opt_ PVOID p_Items, _In_ ULONG p_Count, _In_ SIZE_T p_Size)
{
    if (p_Items)
        return HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, p_Items, (p_Count + 1) * p_Size);

    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, p_Size);
}

// Elements are copied by value, so a parent never keeps pointers into its own array.
static BOOL AND5_XmlAppendItem(_Inout_ PAND5_TARGET p_Target, _In_ const AND5_ITEM *p_Item)
{
    PAND5_ITEM items = AND5_XmlGrow(p_Target->Items, p_Target->Count, sizeof(AND5_ITEM));

    if (!items)
        return FALSE;

    p_Target->Items = items;
    items[p_Target->Count++] = *p_Item;
    return TRUE;
}

static BOOL AND5_XmlAppendTarget(_Inout_ PAND5_MENU p_Menu, _In_ const AND5_TARGET *p_Target)
{
    PAND5_TARGET targets = AND5_XmlGrow(p_Menu->Targets, p_Menu->Count, sizeof(AND5_TARGET));

    if (!targets)
        return FALSE;

    p_Menu->Targets = targets;
    targets[p_Menu->Count++] = *p_Target;
    return TRUE;
}

static BOOL AND5_XmlAppendConsole(_Inout_ PAND5_MENU p_Menu, _In_ const AND5_CONSOLE *p_Console)
{
    PAND5_CONSOLE consoles = AND5_XmlGrow(p_Menu->Consoles, p_Menu->ConsoleCount, sizeof(AND5_CONSOLE));

    if (!consoles)
        return FALSE;

    p_Menu->Consoles = consoles;
    consoles[p_Menu->ConsoleCount++] = *p_Console;
    return TRUE;
}

// The id is a registry key name and a command-line word: letters, digits and '_' only.
static BOOL AND5_XmlValidId(_In_ PCWSTR p_Id)
{
    if (!p_Id[0])
        return FALSE;

    for (; *p_Id; p_Id++)
    {
        if (!(iswalnum(*p_Id) || *p_Id == L'_'))
            return FALSE;
    }

    return TRUE;
}

static BOOL AND5_XmlIdUsed(_In_ XML_CONTEXT *p_Context, _In_ PCWSTR p_Id)
{
    if (AND5_XmlFindItem(p_Context->Menu, p_Id))
        return TRUE;

    for (ULONG i = 0; i < p_Context->Target.Count; i++)
    {
        if (!wcscmp(p_Context->Target.Items[i].Id, p_Id))
            return TRUE;
    }

    return FALSE;
}

static VOID AND5_XmlSetField(_Inout_ XML_CONTEXT *p_Context, _In_ PCWSTR p_Text)
{
    PAND5_TARGET target = &p_Context->Target;
    PAND5_ITEM item = &p_Context->Item;

    switch (p_Context->Field)
    {
    case FieldKey:
        StringCchCopyW(target->Key, ARRAYSIZE(target->Key), p_Text);
        break;
    case FieldId:
        StringCchCopyW(item->Id, ARRAYSIZE(item->Id), p_Text);
        break;
    case FieldName:
        if (p_Context->InItem)
            StringCchCopyW(item->Name, ARRAYSIZE(item->Name), p_Text);
        else
            StringCchCopyW(target->Name, ARRAYSIZE(target->Name), p_Text);
        break;
    case FieldIcon:
        if (p_Context->InItem)
            StringCchCopyW(item->Icon, ARRAYSIZE(item->Icon), p_Text);
        else
            StringCchCopyW(target->Icon, ARRAYSIZE(target->Icon), p_Text);
        break;
    case FieldCommand:
        StringCchCopyW(item->Command, ARRAYSIZE(item->Command), p_Text);
        break;
    case FieldArgs:
        StringCchCopyW(item->Args, ARRAYSIZE(item->Args), p_Text);
        break;
    case FieldItemConsole:
        StringCchCopyW(item->Console, ARRAYSIZE(item->Console), p_Text);
        break;
    case FieldItemAdmin:
        if (!AND5_ConsoleParseAdmin(p_Text, &item->Admin))
            p_Context->Menu->Skipped++;
        break;
    case FieldConsoleValue:
        if (!AND5_ConsoleSetField(&p_Context->Console, p_Context->ConsoleTag, p_Text))
            p_Context->Menu->Skipped++;
        break;
    case FieldSeparator:
        // "before", "after" or "both". Other text gives no separator.
        if (!_wcsicmp(p_Text, L"before"))
            target->Flags = AND5_SEP_BEFORE;
        else if (!_wcsicmp(p_Text, L"after"))
            target->Flags = AND5_SEP_AFTER;
        else if (!_wcsicmp(p_Text, L"both"))
            target->Flags = AND5_SEP_BEFORE | AND5_SEP_AFTER;
        else
            target->Flags = 0;
        break;
    default:
        break;
    }
}

static VOID AND5_XmlOnStart(_Inout_ XML_CONTEXT *p_Context, _In_ PCWSTR p_Name)
{
    p_Context->Field = FieldNone;

    // Every child of <console> is a value. AND5_ConsoleSetField knows the tags.
    if (p_Context->InConsole)
    {
        if (SUCCEEDED(StringCchCopyW(p_Context->ConsoleTag, ARRAYSIZE(p_Context->ConsoleTag), p_Name)))
            p_Context->Field = FieldConsoleValue;

        return;
    }

    if (!p_Context->InTarget)
    {
        if (!wcscmp(p_Name, L"target"))
        {
            ZeroMemory(&p_Context->Target, sizeof(AND5_TARGET));
            p_Context->InTarget = TRUE;
        }
        else if (!wcscmp(p_Name, L"console"))
        {
            AND5_ConsoleInit(&p_Context->Console);
            p_Context->InConsole = TRUE;
        }

        return;
    }

    if (!p_Context->InItem)
    {
        if (!wcscmp(p_Name, L"item"))
        {
            ZeroMemory(&p_Context->Item, sizeof(AND5_ITEM));
            p_Context->Item.Admin = -1;
            p_Context->InItem = TRUE;
        }
        else if (!wcscmp(p_Name, L"key"))
            p_Context->Field = FieldKey;
        else if (!wcscmp(p_Name, L"name"))
            p_Context->Field = FieldName;
        else if (!wcscmp(p_Name, L"icon"))
            p_Context->Field = FieldIcon;
        else if (!wcscmp(p_Name, L"separator"))
            p_Context->Field = FieldSeparator;

        return;
    }

    if (!wcscmp(p_Name, L"id"))
        p_Context->Field = FieldId;
    else if (!wcscmp(p_Name, L"name"))
        p_Context->Field = FieldName;
    else if (!wcscmp(p_Name, L"icon"))
        p_Context->Field = FieldIcon;
    else if (!wcscmp(p_Name, L"command"))
        p_Context->Field = FieldCommand;
    else if (!wcscmp(p_Name, L"args"))
        p_Context->Field = FieldArgs;
    else if (!wcscmp(p_Name, L"console"))
        p_Context->Field = FieldItemConsole;
    else if (!wcscmp(p_Name, L"admin"))
        p_Context->Field = FieldItemAdmin;
}

// The profile id is a word like an item id, and one id is used once.
static BOOL AND5_XmlConsoleIdUsed(_In_ XML_CONTEXT *p_Context, _In_ PCWSTR p_Id)
{
    for (ULONG i = 0; i < p_Context->Menu->ConsoleCount; i++)
    {
        if (!wcscmp(p_Context->Menu->Consoles[i].Id, p_Id))
            return TRUE;
    }

    return FALSE;
}

static BOOL AND5_XmlOnEnd(_Inout_ XML_CONTEXT *p_Context, _In_ PCWSTR p_Name)
{
    BOOL ok = TRUE;

    p_Context->Field = FieldNone;

    if (p_Context->InConsole)
    {
        if (!wcscmp(p_Name, L"console"))
        {
            PAND5_CONSOLE console = &p_Context->Console;

            if (AND5_XmlValidId(console->Id) && !AND5_XmlConsoleIdUsed(p_Context, console->Id))
            {
                p_Context->Menu->Skipped += AND5_ConsoleCheck(console);
                ok = AND5_XmlAppendConsole(p_Context->Menu, console);
            }
            else
                p_Context->Menu->Skipped++;

            p_Context->InConsole = FALSE;
        }

        return ok;
    }

    if (p_Context->InItem && !wcscmp(p_Name, L"item"))
    {
        PAND5_ITEM item = &p_Context->Item;

        if (AND5_XmlValidId(item->Id) && item->Name[0] && item->Command[0] && !AND5_XmlIdUsed(p_Context, item->Id))
            ok = AND5_XmlAppendItem(&p_Context->Target, item);
        else
            p_Context->Menu->Skipped++;

        p_Context->InItem = FALSE;
    }
    else if (p_Context->InTarget && !p_Context->InItem && !wcscmp(p_Name, L"target"))
    {
        if (p_Context->Target.Key[0] && p_Context->Target.Count)
        {
            ok = AND5_XmlAppendTarget(p_Context->Menu, &p_Context->Target);

            if (ok)
                ZeroMemory(&p_Context->Target, sizeof(AND5_TARGET)); // items now belong to Menu
        }
        else
            p_Context->Menu->Skipped++;

        if (p_Context->Target.Items)
            HeapFree(GetProcessHeap(), 0, p_Context->Target.Items);

        ZeroMemory(&p_Context->Target, sizeof(AND5_TARGET));
        p_Context->InTarget = FALSE;
    }

    return ok;
}

// <console id="..."> keeps its id in an attribute. A child <id> also works.
static HRESULT AND5_XmlReadConsoleId(_In_ IXmlReader *p_Reader, _Inout_ XML_CONTEXT *p_Context)
{
    PCWSTR value;
    HRESULT hr = p_Reader->lpVtbl->MoveToAttributeByName(p_Reader, L"id", NULL);

    if (hr != S_OK)
        return FAILED(hr) ? hr : S_OK;

    hr = p_Reader->lpVtbl->GetValue(p_Reader, &value, NULL);

    if (SUCCEEDED(hr))
        StringCchCopyW(p_Context->Console.Id, ARRAYSIZE(p_Context->Console.Id), value);

    p_Reader->lpVtbl->MoveToElement(p_Reader);
    return hr;
}

static HRESULT AND5_XmlParse(_In_ IXmlReader *p_Reader, _Inout_ XML_CONTEXT *p_Context)
{
    XmlNodeType type;
    PCWSTR text;
    WCHAR name[64];
    BOOL empty;
    BOOL wasInConsole;
    HRESULT hr;

    while ((hr = p_Reader->lpVtbl->Read(p_Reader, &type)) == S_OK)
    {
        switch (type)
        {
        case XmlNodeType_Element:
            hr = p_Reader->lpVtbl->GetLocalName(p_Reader, &text, NULL);

            if (FAILED(hr))
                return hr;

            // The name is copied: reading an attribute makes the reader text invalid.
            StringCchCopyW(name, ARRAYSIZE(name), text);
            empty = p_Reader->lpVtbl->IsEmptyElement(p_Reader);
            wasInConsole = p_Context->InConsole;

            AND5_XmlOnStart(p_Context, name);

            if (!wasInConsole && p_Context->InConsole)
            {
                hr = AND5_XmlReadConsoleId(p_Reader, p_Context);

                if (FAILED(hr))
                    return hr;
            }

            // An empty element such as <icon /> has no end node.
            if (empty && !AND5_XmlOnEnd(p_Context, name))
                return E_OUTOFMEMORY;

            break;
        case XmlNodeType_EndElement:
            hr = p_Reader->lpVtbl->GetLocalName(p_Reader, &text, NULL);

            if (FAILED(hr))
                return hr;

            if (!AND5_XmlOnEnd(p_Context, text))
                return E_OUTOFMEMORY;

            break;
        case XmlNodeType_Text:
        case XmlNodeType_CDATA:
            if ((p_Context->InTarget || p_Context->InConsole) && p_Context->Field != FieldNone)
            {
                hr = p_Reader->lpVtbl->GetValue(p_Reader, &text, NULL);

                if (FAILED(hr))
                    return hr;

                AND5_XmlSetField(p_Context, text);
            }

            break;
        default:
            break;
        }
    }

    return hr == S_FALSE ? S_OK : hr;
}

BOOL AND5_XmlLoad(_In_ PCWSTR p_XmlFile, _Out_ PAND5_MENU p_Menu)
{
    XML_CONTEXT context = { 0 };
    IStream *stream = NULL;
    IXmlReader *reader = NULL;
    HRESULT hr;

    ZeroMemory(p_Menu, sizeof(AND5_MENU));
    context.Menu = p_Menu;

    hr = SHCreateStreamOnFileW(p_XmlFile, STGM_READ | STGM_SHARE_DENY_NONE, &stream);

    if (SUCCEEDED(hr))
        hr = CreateXmlReader(&IID_IXmlReader, (PVOID *)&reader, NULL);

    // DTD is prohibited.
    if (SUCCEEDED(hr))
        hr = reader->lpVtbl->SetProperty(reader, XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit);

    if (SUCCEEDED(hr))
        hr = reader->lpVtbl->SetInput(reader, (IUnknown *)stream);

    if (SUCCEEDED(hr))
        hr = AND5_XmlParse(reader, &context);

    if (reader)
        reader->lpVtbl->Release(reader);

    if (stream)
        stream->lpVtbl->Release(stream);

    // Partly read <target>.
    if (context.Target.Items)
        HeapFree(GetProcessHeap(), 0, context.Target.Items);

    if (FAILED(hr) || !p_Menu->Count)
    {
        AND5_XmlFree(p_Menu);
        return FALSE;
    }

    return TRUE;
}

VOID AND5_XmlFree(_Inout_ PAND5_MENU p_Menu)
{
    for (ULONG i = 0; i < p_Menu->Count; i++)
    {
        if (p_Menu->Targets[i].Items)
            HeapFree(GetProcessHeap(), 0, p_Menu->Targets[i].Items);
    }

    if (p_Menu->Targets)
        HeapFree(GetProcessHeap(), 0, p_Menu->Targets);

    if (p_Menu->Consoles)
        HeapFree(GetProcessHeap(), 0, p_Menu->Consoles);

    ZeroMemory(p_Menu, sizeof(AND5_MENU));
}

PAND5_ITEM AND5_XmlFindItem(_In_ PAND5_MENU p_Menu, _In_ PCWSTR p_Id)
{
    for (ULONG t = 0; t < p_Menu->Count; t++)
    {
        for (ULONG i = 0; i < p_Menu->Targets[t].Count; i++)
        {
            if (!wcscmp(p_Menu->Targets[t].Items[i].Id, p_Id))
                return &p_Menu->Targets[t].Items[i];
        }
    }

    return NULL;
}
