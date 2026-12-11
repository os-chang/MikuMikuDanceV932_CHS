/* MMDzh_Launcher.c - MMD 汉化启动器
 *
 * 挂起方式创建 MikuMikuDance.exe，注入汉化 DLL，再恢复运行。
 * 默认注入 MMD 目录下的 MMDzh.dll，也可通过 --dll 指定：
 *   MMDzh_Launcher.exe --dll "C:\path\to\menu_zh.dll"
 * 查找顺序：同目录 -> 上一级目录 -> E:\MMDexe。
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#define IDR_DLL 1
#define IDR_INI 2

static void msg(const wchar_t *text, UINT icon)
{
    MessageBoxW(NULL, text, L"MMD 汉化启动器", MB_OK | icon);
}

static void *res_data(int id, DWORD *size)
{
    HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!r) return NULL;
    *size = SizeofResource(NULL, r);
    HGLOBAL g = LoadResource(NULL, r);
    return g ? LockResource(g) : NULL;
}

static void dir_of(const wchar_t *path, wchar_t *out)
{
    wcscpy(out, path);
    wchar_t *p = wcsrchr(out, L'\\');
    if (p) *p = 0; else out[0] = 0;
}

static BOOL write_file(const wchar_t *path, const void *data, DWORD size)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return FALSE;
    DWORD wrote = 0;
    BOOL ok = WriteFile(f, data, size, &wrote, NULL) && wrote == size;
    CloseHandle(f);
    return ok;
}

static BOOL same_size(const wchar_t *path, DWORD size)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fa)) return FALSE;
    return fa.nFileSizeLow == size && fa.nFileSizeHigh == 0;
}

static int inject(HANDLE proc, const wchar_t *dll)
{
    size_t bytes = (wcslen(dll) + 1) * sizeof(wchar_t);
    void *remote = VirtualAllocEx(proc, NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) return 0;
    if (!WriteProcessMemory(proc, remote, dll, bytes, NULL)) return 0;
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    FARPROC load = GetProcAddress(k32, "LoadLibraryW");
    HANDLE th = CreateRemoteThread(proc, NULL, 0, (LPTHREAD_START_ROUTINE)load, remote, 0, NULL);
    if (!th) return 0;
    WaitForSingleObject(th, 15000);
    DWORD code = 0;
    GetExitCodeThread(th, &code);
    CloseHandle(th);
    VirtualFreeEx(proc, remote, 0, MEM_RELEASE);
    return code != 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show)
{
    (void)inst; (void)prev; (void)show;

    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    wchar_t dir[MAX_PATH]; dir_of(self, dir);

    /* 允许 --exe / --dll 覆盖 */
    wchar_t exe[MAX_PATH] = { 0 }, dllExt[MAX_PATH] = { 0 };
    {
        LPWSTR c = cmd;
        while (c && *c) {
            while (*c == L' ' || *c == L'\t') c++;
            if (!wcsncmp(c, L"--exe", 5)) {
                c += 5;
                while (*c == L' ') c++;
                if (*c == L'"') { c++; int i = 0; while (*c && *c != L'"') exe[i++] = *c++; exe[i] = 0; }
                else { int i = 0; while (*c && *c != L' ') exe[i++] = *c++; exe[i] = 0; }
            } else if (!wcsncmp(c, L"--dll", 5)) {
                c += 5;
                while (*c == L' ') c++;
                if (*c == L'"') { c++; int i = 0; while (*c && *c != L'"') dllExt[i++] = *c++; dllExt[i] = 0; }
                else { int i = 0; while (*c && *c != L' ') dllExt[i++] = *c++; dllExt[i] = 0; }
            } else {
                while (*c && *c != L' ') c++;
            }
        }
    }

    /* 1. 定位 MMD */
    if (!exe[0]) {
        _snwprintf(exe, MAX_PATH, L"%s\\MikuMikuDance.exe", dir);
        if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
            wchar_t up[MAX_PATH];
            wcscpy(up, dir);
            wchar_t *q = wcsrchr(up, L'\\');
            if (q) {
                *q = 0;
                _snwprintf(exe, MAX_PATH, L"%s\\MikuMikuDance.exe", up);
            }
        }
        if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES)
            wcscpy(exe, L"E:\\MMDexe\\MikuMikuDance.exe");
    }
    if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {
        msg(L"找不到 MikuMikuDance.exe。\n\n请把本程序放到 MMD 目录下，或用 --exe 指定路径。",
            MB_ICONERROR);
        return 2;
    }

    wchar_t mmdDir[MAX_PATH]; dir_of(exe, mmdDir);

    /* 2. 释放默认词表（只在缺失时写，避免覆盖用户修改） */
    wchar_t ini[MAX_PATH];
    _snwprintf(ini, MAX_PATH, L"%s\\MMDzh.ini", mmdDir);
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
        DWORD sz = 0;
        void *data = res_data(IDR_INI, &sz);
        if (data) write_file(ini, data, sz);
    }

    /* 3. 决定用哪个 DLL：外置优先，否则释放内置的 */
    wchar_t dll[MAX_PATH];
    if (dllExt[0]) {
        wcscpy(dll, dllExt);
    } else {
        wchar_t ext[MAX_PATH];
        _snwprintf(ext, MAX_PATH, L"%s\\MMDzh.dll", mmdDir);
        if (GetFileAttributesW(ext) != INVALID_FILE_ATTRIBUTES) {
            wcscpy(dll, ext);
        } else {
            DWORD sz = 0;
            void *data = res_data(IDR_DLL, &sz);
            if (!data) {
                msg(L"内置汉化模块损坏，请重新获取本程序。", MB_ICONERROR);
                return 3;
            }
            wchar_t tmp[MAX_PATH];
            GetTempPathW(MAX_PATH, tmp);
            _snwprintf(dll, MAX_PATH, L"%sMMDzh_%lu.dll", tmp, (unsigned long)sz);
            if (!same_size(dll, sz)) {
                if (!write_file(dll, data, sz)) {
                    /* 临时目录不可写就退到 MMD 目录 */
                    _snwprintf(dll, MAX_PATH, L"%s\\MMDzh_runtime.dll", mmdDir);
                    if (!write_file(dll, data, sz)) {
                        msg(L"无法释放汉化模块（临时目录与程序目录都不可写）。", MB_ICONERROR);
                        return 4;
                    }
                }
            }
        }
    }

    /* 4. 挂起创建 → 注入 → 恢复 */
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    if (!CreateProcessW(exe, NULL, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, mmdDir, &si, &pi)) {
        msg(L"启动 MikuMikuDance.exe 失败。", MB_ICONERROR);
        return 5;
    }
    if (!inject(pi.hProcess, dll)) {
        TerminateProcess(pi.hProcess, 1);
        msg(L"DLL 注入失败（可能被安全软件拦截，请把 MMD 目录加入白名单）。", MB_ICONERROR);
        return 6;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
