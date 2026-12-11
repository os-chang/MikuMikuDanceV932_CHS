# -*- coding: utf-8 -*-
"""补全静态汉化：
  A. MikuMikuDance.exe
     - 第 4 处 LOGFONTA charset: c6 46 17 80 -> c6 46 17 86（选中态乱码根因）
     - gravity setting 对话框等此前漏掉的 ASCII 词条
  B. MMEffect.dll
     - .rsrc 里的英文/日文菜单、按钮、标题（UTF-16LE，补空格保持长度）
  C. MMHack.dll / MMDxShow.dll
     - 检查并汉化可见 UI 文本
原则：只改数据字节，不改代码逻辑（除了字体 charset 立即数——那是渲染参数，不是机制）。
"""
import os, re, sys, shutil, struct, json

SRC = r'E:/MMDexe'
DST = r'C:/Users/OScha/Desktop/MMD-zh'

# 补充词条（MMD 社区通行译法）
UI_EXTRA = {
    'gravity setting': '重力设定',
    'acceleration': '加速度',
    'noise': '噪声',
    'noize': '噪声',
    'dir': '方向',
    'gravity': '重力',
    'set': '设置', 'To model': '移到模型',
    'dir x': '方向 X', 'dir y': '方向 Y', 'dir z': '方向 Z',
    'x': 'X', 'y': 'Y', 'z': 'Z',
    'register': '登记', 'close': '关闭', 'cancel': '取消',
    'Go': '执行', 'axis': '轴',
    'speed': '速度', 'size': '尺寸', 'angle': '角度',
    'world': '世界', 'local': '局部',
}

MMEF = {
    'Effect Mapping(&M)': '效果映射(&M)',
    'Enable Effect(&E)': '启用效果(&E)',
    'Auto Reload(&O)': '自动重载(&O)',
    'Auto Save Mapping File(&S)': '自动保存映射文件(&S)',
    'Reload All(&R)': '全部重载(&R)',
    'Log Window(&L)': '日志窗口(&L)',
    'About MMEffect(&A)': '关于 MMEffect(&A)',
    'MMEffectのバージョン情報(&A)': 'MMEffect 版本信息(&A)',
    'File(&F)': '文件(&F)', 'Open(&O)': '打开(&O)', 'Save(&S)': '保存(&S)',
    'Open by Model(&M)': '按模型打开(&M)', 'Save by Model(&N)': '按模型保存(&N)',
    'Close(&C)': '关闭(&C)', 'Edit(&E)': '编辑(&E)',
    'Set Effect File(&F)': '设置效果文件(&F)', 'Remove Effect(&N)': '移除效果(&N)',
    'Hide/Show(&H)': '隐藏/显示(&H)', 'Reset with default(&R)': '恢复默认(&R)',
    'Subset-Extract(&E)': '子集提取(&E)', 'Tool(&T)': '工具(&T)',
    'Disassemble Effect(&D)': '反汇编效果(&D)',
    'Skip Device Validation(&S)': '跳过设备验证(&S)',
    'MMEffect Log': 'MMEffect 日志', 'Close': '关闭',
    'Main RenderTarget': '主渲染目标',
    'default設定でリセット(&R)': '以默认设置重置(&R)',
    '/表示(&H)': '/显示(&H)',
}


def sections(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    opt = pe + 24
    sz = struct.unpack_from('<H', d, pe + 20)[0]
    out = []
    p = opt + sz
    for _ in range(n):
        nm = d[p:p + 8].rstrip(b'\0').decode('latin1')
        vs, va, rs, ra = struct.unpack_from('<IIII', d, p + 8)
        out.append((nm, va, vs, ra, rs))
        p += 40
    return out


def patch_ascii(d, lo, hi, table, report):
    i = lo
    while i < hi:
        if 0x20 <= d[i] < 0x7f:
            j = i
            while j < hi and 0x20 <= d[j] < 0x7f:
                j += 1
            if j < hi and d[j] == 0 and j - i >= 3:
                s = d[i:j].decode('ascii')
                cn = table.get(s)
                if cn and cn != s:
                    g = cn.encode('gbk')
                    need = len(g) + 1
                    have = len(s) + 1
                    # 利用字符串后的连续 0 填充（不越过下一个非空字节）
                    k = j + 1
                    while k < hi and d[k] == 0 and have < need:
                        have += 1
                        k += 1
                    if need <= have:
                        d[i:i + have] = g + b'\0' * (have - len(g))
                        report.append((hex(i), s, cn))
                i = j + 1
            else:
                i = j + 1
        else:
            i += 1


def patch_utf16(d, lo, hi, table, report):
    i = lo
    while i + 4 <= hi:
        c = d[i] | (d[i + 1] << 8)
        if 0x20 <= c <= 0xFFEF:
            j = i
            units = []
            ok = True
            while j + 2 <= hi:
                c2 = d[j] | (d[j + 1] << 8)
                if c2 == 0:
                    break
                if c2 < 0x20 or 0xD800 <= c2 <= 0xDFFF:
                    ok = False
                    break
                units.append(chr(c2))
                j += 2
                if len(units) > 120:
                    ok = False
                    break
            if ok and j + 2 <= hi and len(units) >= 3:
                s = ''.join(units)
                cn = table.get(s)
                if cn and cn != s:
                    w = cn.encode('utf-16le')
                    if len(w) <= len(units) * 2:
                        d[i:j + 2] = w + b'\x20\x00' * (len(units) - len(w) // 2) + b'\0\0'
                        report.append((hex(i), s, cn))
                        i = j + 2
                        continue
            i += 2
        else:
            i += 1


def main():
    rep = {}
    # exe
    exe = os.path.join(DST, 'MikuMikuDance.exe')
    shutil.copy2(os.path.join(SRC, 'MikuMikuDance.exe'), exe)
    d = bytearray(open(exe, 'rb').read())
    # 复用上一版术语表
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import static_localize as SL
    table = dict(SL.TRANS)
    table.pop('fps', None)          # fps 保留原文
    table.pop('set', None)
    table.pop('To model', None)
    table.update(UI_EXTRA)
    table.update({
        'file(&F)': '文件(&F)', 'new(&N)': '新建(&N)',
        'open(&O)': '打开(&O)', 'save(&S)': '保存(&S)',
    })
    r1 = []
    for nm, va, vs, ra, rs in sections(d):
        if nm in ('.rdata', '.data'):
            patch_ascii(d, ra, ra + rs, table, r1)
    # 菜单/对话框由 menu_zh.dll 按 HMENU 结构翻译，不修改资源字节。
    rsrc = []
    # 字体：4 处 lfCharSet
    f = []
    for pat, new in ((bytes.fromhex('c6411780'), 0x86),
                     (bytes.fromhex('c6461780'), 0x86)):
        i = 0
        while True:
            i = d.find(pat, i)
            if i < 0:
                break
            d[i + 3] = new
            f.append((hex(i), pat.hex(), hex(new)))
            i += 1
    for font in (b'Arial\0', b'Tahoma\0'):
        i = 0
        while True:
            i = d.find(font, i)
            if i < 0:
                break
            d[i:i + len(font)] = '宋体'.encode('gbk').ljust(len(font) - 1, b'\0') + b'\0'
            f.append((hex(i), font[:-1].decode(), '宋体'))
            i += 1
    open(exe, 'wb').write(d)
    rep['exe'] = {'text': r1, 'font': f}

    # DLL
    for fn, tbl in (('MMEffect.dll', MMEF), ('MMHack.dll', {}),
                    ('Data/MMDxShow.dll', {}), ('d3d9.dll', {})):
        src = os.path.join(SRC, fn.replace('/', '\\'))
        dst = os.path.join(DST, fn.replace('/', '\\'))
        if not os.path.exists(src):
            continue
        shutil.copy2(src, dst)
        if not tbl:
            continue
        b = bytearray(open(dst, 'rb').read())
        rr = []
        for src_s, cn in tbl.items():
            needle = src_s.encode('utf-16le')
            pos = 0
            while True:
                i = b.find(needle, pos)
                if i < 0:
                    break
                w = cn.encode('utf-16le')
                if len(w) == len(needle):
                    b[i:i + len(needle)] = w
                    rr.append((hex(i), src_s, cn))
                pos = i + len(needle)
        open(dst, 'wb').write(b)
        rep[fn] = rr

    json.dump(rep, open('patch2_report.json', 'w', encoding='utf-8'),
              ensure_ascii=False, indent=1)
    print('exe text', len(r1), 'font', len(f))
    for k, v in rep.items():
        if k != 'exe':
            print(k, len(v))
            for x in v[:8]:
                print('   ', x)


if __name__ == '__main__':
    main()
