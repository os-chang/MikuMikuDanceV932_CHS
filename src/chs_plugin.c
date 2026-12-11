/* chs_plugin.c - Simplified Chinese localization plugin for MikuMikuDance 9.32
 *
 * Provides menu translation, an About dialog, automatic text-encoding
 * detection, and bilingual model names in the project-load error dialog.
 * The model names are read straight from MMD's own record (the sprintf_s
 * argument), so the dialog always matches the model being processed.
 */
#include <windows.h>
#include <stdio.h>
#include <commctrl.h>
#include <string.h>
#include "iathook.h"

#define MAX_PAIRS 512
#define REPO_URL "https://github.com/os-chang/MikuMikuDanceV932_CHS"

typedef struct { WCHAR src[128]; WCHAR dst[128]; } Pair;
static Pair g_pairs[MAX_PAIRS];
static int g_count;

static void load_dictionary(void)
{
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    char *slash = strrchr(path, '\\');
    if (slash) *slash = 0;
    strcat(path, "\\menu_zh.txt");

    FILE *fp = fopen(path, "rb");
    if (!fp) return;

    char line[1024];
    while (fgets(line, sizeof line, fp)) {
        char *nl = strchr(line, '\n'); if (nl) *nl = 0;
        char *cr = strchr(line, '\r'); if (cr) *cr = 0;
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        if (g_count >= MAX_PAIRS) break;
        MultiByteToWideChar(CP_UTF8, 0, line, -1, g_pairs[g_count].src, 128);
        MultiByteToWideChar(CP_UTF8, 0, eq + 1, -1, g_pairs[g_count].dst, 128);
        g_count++;
    }
    fclose(fp);
}

static const WCHAR *translate(const WCHAR *text)
{
    int i;
    for (i = 0; i < g_count; i++)
        if (wcscmp(text, g_pairs[i].src) == 0) return g_pairs[i].dst;
    return NULL;
}

static void translate_menu(HMENU menu)
{
    if (!menu) return;
    /* Only real menus; child-window IDs passed as HMENU are small integers. */
    if ((ULONG_PTR)menu < 0x10000) return;
    int count = GetMenuItemCount(menu);
    if (count < 0) return;
    int i;
    for (i = 0; i < count; i++) {
        WCHAR label[512];
        HMENU sub = GetSubMenu(menu, i);
        if (!GetMenuStringW(menu, i, label, 512, MF_BYPOSITION)) continue;
        const WCHAR *zh = translate(label);
        if (sub) {
            if (zh) ModifyMenuW(menu, i, MF_BYPOSITION | MF_POPUP, (UINT_PTR)sub, zh);
            translate_menu(sub);
        } else if (zh) {
            ModifyMenuW(menu, i, MF_BYPOSITION | MF_STRING, GetMenuItemID(menu, i), zh);
        }
    }
}

typedef HWND (WINAPI *CreateWindowExAFn)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int,
                                         HWND, HMENU, HINSTANCE, LPVOID);
static CreateWindowExAFn realCreateWindowExA;

static HWND WINAPI hookCreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR name, DWORD style,
                                       int x, int y, int w, int h, HWND parent, HMENU menu,
                                       HINSTANCE inst, LPVOID param)
{
    HWND hwnd = realCreateWindowExA(ex, cls, name, style, x, y, w, h, parent, menu, inst, param);
    if (hwnd && !parent) {          /* top-level window only */
        HMENU m = GetMenu(hwnd);
        if (m) {
            translate_menu(m);
        }
    }
    return hwnd;
}

/* UTF-8 decoding for text that would otherwise be mojibake */
typedef int (WINAPI *MultiByteToWideCharFn)(UINT, DWORD, LPCSTR, int, LPWSTR, int);
static MultiByteToWideCharFn realMultiByteToWideChar;

/* Project files store model names in Shift-JIS. Decode them as CP932 when the
   byte sequence is valid Shift-JIS but not valid UTF-8. */
/* Automatic code page detection for CP_ACP conversions.
 * UI strings are ASCII or GBK; project-file names are UTF-8 or Shift-JIS.
 * Detection never changes ASCII input.
 */
static int looks_like_utf8(LPCSTR text, int bytes)
{
    int i = 0, non_ascii = 0;
    if (bytes == -1) bytes = (int)strlen(text);
    while (i < bytes) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x80) { i++; continue; }
        non_ascii++;
        if (c >= 0xC2 && c <= 0xDF && i + 1 < bytes &&
            ((unsigned char)text[i + 1] & 0xC0) == 0x80) { i += 2; continue; }
        if (c >= 0xE0 && c <= 0xEF && i + 2 < bytes &&
            ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
            ((unsigned char)text[i + 2] & 0xC0) == 0x80) {
            unsigned char c1 = (unsigned char)text[i + 1];
            if ((c == 0xE0 && c1 < 0xA0) || (c == 0xED && c1 >= 0xA0)) return 0;
            i += 3; continue;
        }
        if (c >= 0xF0 && c <= 0xF4 && i + 3 < bytes &&
            ((unsigned char)text[i + 1] & 0xC0) == 0x80 &&
            ((unsigned char)text[i + 2] & 0xC0) == 0x80 &&
            ((unsigned char)text[i + 3] & 0xC0) == 0x80) { i += 4; continue; }
        return 0;
    }
    return non_ascii ? 1 : 0;
}

static int looks_like_shiftjis(LPCSTR text, int bytes)
{
    int i = 0;
    if (bytes == -1) bytes = (int)strlen(text);
    while (i < bytes) {
        unsigned char c = (unsigned char)text[i];
        if (c < 0x80) { i++; continue; }
        if ((c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC)) {
            if (i + 1 < bytes) { i += 2; continue; }
        }
        if (c >= 0xA1 && c <= 0xDF) { i++; continue; }
        return 0;
    }
    return 1;
}

static int WINAPI hookMultiByteToWideChar(UINT cp, DWORD flags, LPCSTR text, int bytes,
                                          LPWSTR out, int out_size)
{
    if ((cp == CP_ACP || cp == 0) && text && text[0]) {
        if (looks_like_utf8(text, bytes)) cp = CP_UTF8;
        else if (looks_like_shiftjis(text, bytes)) cp = 932;
    }
    return realMultiByteToWideChar(cp, flags, text, bytes, out, out_size);
}

/* MMD keeps two names per model: +0x5 (shown in Japanese mode) and +0x105
 * (shown in English mode), 0x100 bytes apart in the same record. The error
 * text is built with sprintf_s(buf, 0x100, fmt, name2_ptr), so the pointer
 * reaches us in r9. Capturing it lets us read the sibling name directly from
 * the record instead of guessing from the file cache. */
void *g_name2_ptr = NULL;
void *g_real_sprintf_s = NULL;

__attribute__((naked)) static void sprintf_stub(void)
{
    __asm__ __volatile__(
        "movq %r9, g_name2_ptr(%rip)\n\t"
        "jmp *g_real_sprintf_s(%rip)\n\t"
    );
}

static int printable_run(const char *p, size_t max, size_t *len_out)
{
    const char *nul = (const char *)memchr(p, 0, max);
    if (!nul) return 0;
    size_t n = (size_t)(nul - p);
    if (n == 0) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)p[i];
        if (c < 0x20) return 0;
    }
    *len_out = n;
    return 1;
}

static void build_model_error(char *dst, size_t dst_size, const char *text)
{
    strncpy_s(dst, dst_size, text, _TRUNCATE);
    if (!g_name2_ptr) return;
    if (strstr(text, " (")) return;                 /* already combined */

    const char *prefix = "Cannot open the model file:";
    const char *name1, *name2;

    if (strncmp(text, prefix, strlen(prefix)) == 0) {
        /* English branch passes name2 (r13, +0x105). */
        name2 = (const char *)g_name2_ptr;
        name1 = name2 - 0x100;
    } else if (text[0] == '"') {
        /* Japanese branch passes name1 (r12, +0x5). */
        name1 = (const char *)g_name2_ptr;
        name2 = name1 + 0x100;
    } else {
        return;
    }

    size_t l1 = 0, l2 = 0;
    if (!printable_run(name1, 0x100, &l1)) return;
    if (!printable_run(name2, 0x100, &l2)) return;
    if (l1 == 0 || l2 == 0) return;

    if (strncmp(text, prefix, strlen(prefix)) == 0)
        _snprintf_s(dst, dst_size, _TRUNCATE, "%s%s (%s)", prefix, name2, name1);
    else
        _snprintf_s(dst, dst_size, _TRUNCATE, "%s (%s)", name1, name2);
}

/* True when the text carries Shift-JIS bytes (Japanese model names). */
static int has_high_byte(const char *s)
{
    for (; *s; s++)
        if ((unsigned char)*s >= 0x80) return 1;
    return 0;
}

/* About dialog */
static void show_about(HWND parent)
{
    MessageBoxA(NULL,
        "MikuMikuDance Ver.9.32 (64bit)\n\n"
        "汉化者：os-chang\n"
        "汉化仓库：" REPO_URL "\n"
        "汉化仓库：" REPO_URL "\n\n"
        "本汉化完全免费。\n"
        "请勿从付费渠道获取。\n"
        "更新请关注上述仓库地址。",
        "版本信息", MB_OK | MB_ICONINFORMATION);
}

typedef BOOL (WINAPI *SetWindowTextAFn)(HWND, LPCSTR);
static SetWindowTextAFn realSetWindowTextA;

static BOOL WINAPI hookSetWindowTextA(HWND hwnd, LPCSTR text)
{
    if (text && (strncmp(text, "Cannot open the model file:", 27) == 0 ||
                 (text[0] == '"' && strchr(text + 1, '"') != NULL))) {
        /* Translate this dialog's buttons (IDs 0x2af..0x2b2). */
        HWND dlg = GetParent(hwnd);
        if (dlg) {
            struct { int id; const WCHAR *zh; } items[] = {
                { 0x2af, L"指定模型文件的位置并读取" },
                { 0x2b0, L"跳过此模型并继续" },
                { 0x2b1, L"取消读取此项目" },
                { 0x2b2, L"取消" },
            };
            for (size_t i = 0; i < sizeof items / sizeof items[0]; i++)
                SetDlgItemTextW(dlg, items[i].id, items[i].zh);
        }

        char merged[2048];
        build_model_error(merged, sizeof merged, text);
        if (strcmp(merged, text) != 0) {
            if (has_high_byte(merged)) {
                /* Japanese names are Shift-JIS: hand the control wide text. */
                int need = MultiByteToWideChar(932, 0, merged, -1, NULL, 0);
                if (need > 0) {
                    WCHAR *w = (WCHAR *)HeapAlloc(GetProcessHeap(), 0,
                                                  (SIZE_T)need * sizeof(WCHAR));
                    if (w) {
                        MultiByteToWideChar(932, 0, merged, -1, w, need);
                        BOOL ok = SetWindowTextW(hwnd, w);
                        HeapFree(GetProcessHeap(), 0, w);
                        return ok;
                    }
                }
            }
            return realSetWindowTextA(hwnd, merged);
        }
    }
    return realSetWindowTextA(hwnd, text);
}

typedef int (WINAPI *MessageBoxAFn)(HWND, LPCSTR, LPCSTR, UINT);
static MessageBoxAFn realMessageBoxA;

static int WINAPI hookMessageBoxA(HWND hwnd, LPCSTR text, LPCSTR caption, UINT type)
{
    if (text && strstr(text, "MikuMikuDance Ver.")) {
        show_about(hwnd);
        return IDOK;
    }
    if (text && strstr(text, "Cannot open the model file:")) {
        char merged[2048];
        build_model_error(merged, sizeof merged, text);
        if (strcmp(merged, text) != 0) {
            /* Show with CP932 so the Japanese path renders correctly. */
            int need = MultiByteToWideChar(932, 0, merged, -1, NULL, 0);
            if (need > 0) {
                WCHAR *wide = (WCHAR *)HeapAlloc(GetProcessHeap(), 0, need * sizeof(WCHAR));
                if (wide) {
                    MultiByteToWideChar(932, 0, merged, -1, wide, need);
                    int r = MessageBoxW(hwnd, wide, L"版本信息", type);
                    HeapFree(GetProcessHeap(), 0, wide);
                    return r;
                }
            }
        }
    }
    return realMessageBoxA(hwnd, text, caption, type);
}

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        load_dictionary();
        HMODULE exe = GetModuleHandleA(NULL);
        realCreateWindowExA = (CreateWindowExAFn)
            iat_hook(exe, "USER32.dll", "CreateWindowExA", hookCreateWindowExA);
        realMultiByteToWideChar = (MultiByteToWideCharFn)
            iat_hook(exe, "KERNEL32.dll", "MultiByteToWideChar", hookMultiByteToWideChar);
        realMessageBoxA = (MessageBoxAFn)
            iat_hook(exe, "USER32.dll", "MessageBoxA", hookMessageBoxA);
        realSetWindowTextA = (SetWindowTextAFn)
            iat_hook(exe, "USER32.dll", "SetWindowTextA", hookSetWindowTextA);
        g_real_sprintf_s = iat_hook(exe, "MSVCR90.dll", "sprintf_s", sprintf_stub);
    }
    return TRUE;
}
