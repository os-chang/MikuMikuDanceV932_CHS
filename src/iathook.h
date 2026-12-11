/* iathook.h - 极简 IAT 钩子（x64），不依赖任何第三方库 */
#ifndef IATHOOK_H
#define IATHOOK_H
#include <windows.h>

static void *iat_find(HMODULE mod, const char *dll, const char *func)
{
    BYTE *base = (BYTE *)mod;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(base + dos->e_lfanew);
    IMAGE_DATA_DIRECTORY *dir = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir->VirtualAddress) return NULL;
    IMAGE_IMPORT_DESCRIPTOR *imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir->VirtualAddress);
    for (; imp->Name; imp++) {
        const char *name = (const char *)(base + imp->Name);
        if (_stricmp(name, dll) != 0) continue;
        IMAGE_THUNK_DATA64 *t = (IMAGE_THUNK_DATA64 *)(base + (imp->OriginalFirstThunk ?
                                   imp->OriginalFirstThunk : imp->FirstThunk));
        IMAGE_THUNK_DATA64 *ft = (IMAGE_THUNK_DATA64 *)(base + imp->FirstThunk);
        for (; t->u1.Function; t++, ft++) {
            if (t->u1.Ordinal & IMAGE_ORDINAL_FLAG64) continue;
            IMAGE_IMPORT_BY_NAME *ib = (IMAGE_IMPORT_BY_NAME *)(base + t->u1.AddressOfData);
            if (strcmp((const char *)ib->Name, func) == 0)
                return (void *)&ft->u1.Function;
        }
    }
    return NULL;
}

/* 返回原函数指针；slot 为空表示导入表里没有该函数 */
static void *iat_hook(HMODULE mod, const char *dll, const char *func, void *hook)
{
    void **slot = (void **)iat_find(mod, dll, func);
    if (!slot) return NULL;
    void *orig = *slot;
    DWORD old;
    if (VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old)) {
        *slot = hook;
        VirtualProtect(slot, sizeof(void *), old, &old);
    }
    return orig;
}
#endif
