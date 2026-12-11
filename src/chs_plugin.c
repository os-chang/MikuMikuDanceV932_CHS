/* chs_plugin.c - Simplified Chinese localization plugin for MikuMikuDance 9.32
 *
 * Provides menu translation, an About dialog with clickable links, and UTF-8
 * decoding for text that would otherwise be garbled. None of these touch
 * rendering, file loading, or application logic.
 */
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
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

/* Capture project-file data so model names can be shown with their paths. */
#define PMM_CACHE (4 * 1024 * 1024)
static char *g_pmm;
static size_t g_pmm_len;
static char g_extra[2048];

typedef int (__cdecl *ReadFn)(int, void *, unsigned int);
static ReadFn real_read;

static int __cdecl hook_read(int fd, void *buf, unsigned int count)
{
    int n = real_read(fd, buf, count);
    if (n > 0 && g_pmm) {
        size_t room = PMM_CACHE - g_pmm_len;
        if (room > (size_t)n) {
            memcpy(g_pmm + g_pmm_len, buf, n);
            g_pmm_len += n;
        }
    }
    return n;
}

/* Error text is set via SetWindowTextA by the dialog procedure.
 * pmm model entry stores: <len><name1> <len><name2> <256-byte path>
 * name1 (+0x5)   is what Japanese-mode error shows
 * name2 (+0x105) is what English-mode error shows
 * Combine both so either mode displays both names. */
static void build_model_error(char *dst, size_t dst_size, const char *text)
{
    strncpy_s(dst, dst_size, text, _TRUNCATE);
    if (!g_pmm || !strstr(text, "Cannot open")) return;
    if (strstr(text, " (")) return;   /* already combined */

    /* Scan for a pair of short length-prefixed ASCII names near the start. */
    const char *p = g_pmm;
    const char *end = g_pmm + g_pmm_len;
    while (p + 2 < end && p < g_pmm + 0x2000) {
        unsigned char n1 = (unsigned char)*p;
        if (n1 >= 1 && n1 <= 0x40 && p + 1 + n1 + 1 < end) {
            const char *a = p + 1;
            int ok = 1;
            for (unsigned char k = 0; k < n1; k++) {
                unsigned char c = (unsigned char)a[k];
                if (c < 0x20 || c > 0x7e) { ok = 0; break; }
            }
            if (ok) {
                unsigned char n2 = (unsigned char)a[n1];
                if (n2 >= 1 && n2 <= 0x40 && a + n1 + 1 + n2 <= end) {
                    const char *b = a + n1 + 1;
                    int ok2 = 1;
                    for (unsigned char k = 0; k < n2; k++) {
                        unsigned char c = (unsigned char)b[k];
                        if (c < 0x20 || c > 0x7e) { ok2 = 0; break; }
                    }
                    if (ok2 && n1 != n2) {
                        char first[64], second[64];
                        memcpy(first, a, n1); first[n1] = 0;
                        memcpy(second, b, n2); second[n2] = 0;
                        /* Keep the model name that already appears in text as primary. */
                        const char *primary = strstr(text, first) ? first : second;
                        const char *extra   = (primary == first) ? second : first;
                        const char *pfx = "Cannot open the model file:";
                        if (strncmp(text, pfx, strlen(pfx)) == 0)
                            _snprintf_s(dst, dst_size, _TRUNCATE, "%s%s (%s)", pfx, primary, extra);
                        else
                            _snprintf_s(dst, dst_size, _TRUNCATE, "%s (%s)", primary, extra);
                        return;
                    }
                }
            }
        }
        p++;
    }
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
                 strncmp(text, "\x22%", 2) == 0)) {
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
        if (strcmp(merged, text) != 0)
            return realSetWindowTextA(hwnd, merged);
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
        g_pmm = (char *)HeapAlloc(GetProcessHeap(), 0, PMM_CACHE);
        if (g_pmm) g_pmm[0] = 0;
        HMODULE exe = GetModuleHandleA(NULL);
        real_read = (ReadFn)iat_hook(exe, "MSVCR90.dll", "_read", hook_read);
        realCreateWindowExA = (CreateWindowExAFn)
            iat_hook(exe, "USER32.dll", "CreateWindowExA", hookCreateWindowExA);
        realMultiByteToWideChar = (MultiByteToWideCharFn)
            iat_hook(exe, "KERNEL32.dll", "MultiByteToWideChar", hookMultiByteToWideChar);
        realMessageBoxA = (MessageBoxAFn)
            iat_hook(exe, "USER32.dll", "MessageBoxA", hookMessageBoxA);
        realSetWindowTextA = (SetWindowTextAFn)
            iat_hook(exe, "USER32.dll", "SetWindowTextA", hookSetWindowTextA);
    }
    return TRUE;
}
