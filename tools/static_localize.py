# -*- coding: utf-8 -*-
"""MMD 静态汉化器

只改数据，不改逻辑：
  * .rdata / .data 里的 NUL 结尾 ASCII 字符串  -> GBK，长度不够就放弃
  * .rsrc 里 UTF-16LE 字符串（菜单、对话框模板）-> 中文 UTF-16，长度不够就放弃
  * 字体名 Arial/Tahoma -> 宋体
  * LOGFONTA.lfCharSet: SHIFTJIS(128) -> GB2312(134)，一条 mov 的立即数
"""
import os, re, sys, shutil, json, struct

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tools'))
import make_ini as G

SRC = r'E:/MMDexe'
DST = r'C:/Users/OScha/Desktop/MMD-zh'

# 手工术语表（MMD 术语，不是机器翻译）
TRANS = {}
for name in ('MENU', 'UI', 'UI2', 'RDATA', 'JA'):
    for k, v in getattr(G, name).items():
        TRANS.setdefault(k, v)

# 从完整对话框清单补进来的术语（MMD 常用叫法）
EXTRA = {
    'camera/light/accessory': '相机/照明/配件',
    'light': '照明', 'gravity': '重力', 's shadow': '自阴影',
    'disp': '显示', 'shadow': '阴影', 'Add-syn': '添加同步',
    'ON': '开', 'OFF': '关', 'set': '设置', 'Go': '执行',
    'angle': '角度', 'current': '当前', 'v-sel': '竖选',
    'range-sel': '范围选择', 'expand': '展开', 'revers': '反转',
    'liner': '线性', 'perspect': '透视', 'follow bone': '跟随骨骼',
    'view angle': '视角', 'detail': '细节', 'far': '远',
    'from flame': '起始帧', 'stop flame': '结束帧', 'repeat': '循环',
    'Fshadow': '地影', 'info': '信息', 'low pow': '省电', 'axis': '坐标轴',
    'To model': '到模型', 'register': '登记', 'unregisted': '未登记',
    'load': '读取', 'reset': '重置', 'select all': '全选',
    'bone': '骨骼', 'model': '模型', 'frame': '帧', 'play': '播放',
    'stop': '停止', 'vol': '音量', 'camera': '相机', 'accessory': '配件',
    'disp': '显示', 'view': '视图', 'world': '世界', 'local': '局部',
    'X': 'X', 'Y': 'Y', 'Z': 'Z', 'Rx': 'RX', 'Ry': 'RY', 'Rz': 'RZ',
    'Si': 'SI', 'Tr': 'TR',
    # 对话框
    'バイアス付加': '偏移附加', '時間拡大(縮小)率': '时间缩放率',
    '出力画面サイズ変更': '输出画面尺寸变更', 'AVI出力設定': 'AVI输出设置',
    'シフトするﾌﾚｰﾑ数': '偏移帧数', 'まばたき登録': '眨眼登记',
    'ｶﾒﾗﾌﾚｰﾑ位置角度補正': '相机帧位置角度修正', '地面影色設定': '地面阴影颜色设置',
    'アクセサリ設定': '配件设置', 'OK': '确定', 'ｷｬﾝｾﾙ': '取消',
    'cancel': '取消', 'close': '关闭', 'Close': '关闭',
    'WAVEも出力する': '同时输出WAVE', 'WAVE出力': 'WAVE输出',
    '3D出力': '3D输出', 'ﾋﾞﾃﾞｵ圧縮ｺｰﾃﾞｯｸ': '视频压缩编码',
    '詳細設定': '详细设置', 'NVIDIA 3D Vision': 'NVIDIA 3D Vision',
    '左半分のみ出力(Discover用)': '仅输出左半(Discover用)',
    'Pixel': '像素', 'フレームレート': '帧率', '録画ﾌﾚｰﾑ': '录制帧数',
    '剛体': '刚体', '追加': '添加', '削除': '删除', 'コピー': '复制',
    'ﾍﾟｰｽﾄ': '粘贴', '名称': '名称', '位置': '位置', '回転': '旋转',
    '移動': '移动', '諸データ': '各项数据', 'Rigid Bodies': '刚体',
    'Constraints': '约束', 'Data': '数据', 'add': '添加', 'delete': '删除',
    'copy': '复制', 'paste': '粘贴', 'name': '名称', 'width': '宽度',
    'height': '高度', 'angle': '角度', 'gravity': '重力',
    'pmm ver.2.0 ロード': '读取 pmm ver.2.0',
    'このモデルを飛ばして次のデータを読み込む': '跳过此模型并读取下一份数据',
}
EXTRA.update({
    '1fps or less': '1帧以下', 'About(&A)': '关于(&A)', 'Add-syn': '附加',
    'anytime(&E)': '常时(&E)', 'axis': '轴', 'fps': '帧',
    'new(&N)': '新(&N)', 'set': '设', 'vol': '音',
    'ON.mode01(&M)': '开模式1(&M)', 'ON.mode02(&N)': '开模式2(&N)',
    'ON.mode03(&B)': '开模式3(&B)',
})
EXTRA.update({
    '1fps or less': '1帧以下', 'About(&A)': '关于(&A)', 'Add-syn': '附加',
    'anytime(&E)': '常时(&E)', 'axis': '轴', 'fps': '帧',
    'new(&N)': '新(&N)', 'set': '设', 'vol': '音',
    'ON.mode01(&M)': '开模式1(&M)', 'ON.mode02(&N)': '开模式2(&N)',
    'ON.mode03(&B)': '开模式3(&B)',
})
TRANS.update(EXTRA)


def pe_sections(d):
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    opt = pe + 24
    sz = struct.unpack_from('<H', d, pe + 20)[0]
    out = []
    p = opt + sz
    for _ in range(n):
        name = d[p:p + 8].rstrip(b'\0').decode('latin1')
        vs, va, rs, ra = struct.unpack_from('<IIII', d, p + 8)
        out.append((name, ra, rs, va, vs))
        p += 40
    return out


def scan_ascii(d, lo, hi):
    i = lo
    while i < hi:
        if 0x20 <= d[i] < 0x7f:
            j = i
            while j < hi and 0x20 <= d[j] < 0x7f:
                j += 1
            if j < hi and d[j] == 0 and j - i >= 2:
                yield i, d[i:j]
            i = j + 1
        else:
            i += 1


def scan_utf16(d, lo, hi):
    i = lo
    while i + 2 < hi:
        if d[i + 1] == 0 and 0x20 <= d[i] < 0x7f:
            j = i
            units = []
            while j + 2 <= hi and d[j + 1] == 0 and d[j] >= 0x20:
                # 接受 ASCII 与常见日文（高位字节 != 0 的情况另行处理）
                units.append(d[j])
                j += 2
            if j + 2 <= hi and d[j] == 0 and d[j + 1] == 0 and len(units) >= 2:
                s = ''.join(chr(c) for c in units)
                yield i, s
                i = j + 2
                continue
        i += 1


def patch_file(path):
    d = bytearray(open(path, 'rb').read())
    secs = pe_sections(d)
    report = {'ascii': [], 'utf16': [], 'font': []}

    # ASCII 字符串（.rdata / .data）
    for name, ra, rs, va, vs in secs:
        if name not in ('.rdata', '.data'):
            continue
        hits = []
        for off, raw in scan_ascii(d, ra, ra + rs):
            s = raw.decode('ascii')
            cn = TRANS.get(s)
            if not cn or cn == s:
                continue
            g = cn.encode('gbk')
            if len(g) > len(raw):
                continue
            hits.append((off, raw, g))
        for off, raw, g in hits:
            d[off:off + len(raw) + 1] = g.ljust(len(raw), b'\0') + b'\0'
            report['ascii'].append((hex(off), raw.decode(), g.decode('gbk')))

    # UTF-16 字符串（.rsrc）
    for name, ra, rs, va, vs in secs:
        if name != '.rsrc':
            continue
        hits = []
        i = ra
        end = ra + rs
        cands = {}
        # ASCII 串
        for off, s2 in scan_utf16(d, ra, ra + rs):
            cands[off] = s2
        # 日文串
        i = ra
        while i + 4 <= end:
            c = d[i] | (d[i + 1] << 8)
            if 0x3000 <= c <= 0x9FFF or 0xFF01 <= c <= 0xFFEF:
                j = i
                units = []
                ok = True
                while j + 2 <= end:
                    c2 = d[j] | (d[j + 1] << 8)
                    if c2 == 0:
                        break
                    if c2 < 0x20 or 0xD800 <= c2 <= 0xDFFF:
                        ok = False
                        break
                    units.append(chr(c2))
                    j += 2
                    if len(units) > 200:
                        ok = False
                        break
                if ok and j + 2 <= end and len(units) >= 2:
                    cands[i] = ''.join(units)
                    i = j + 2
                    continue
            i += 1

        for off, s2 in cands.items():
            cn = TRANS.get(s2)
            if not cn or cn == s2:
                continue
            w = cn.encode('utf-16le')
            n = len(s2)
            if len(w) <= n * 2:
                hits.append((off, s2, cn, w, n))
        for off, s2, cn, w, n in sorted(hits):
            d[off:off + n * 2 + 2] = w + b'\x20\x00' * (n - len(w) // 2) + b'\0\0'
            report['utf16'].append((hex(off), s2, cn))

    # 字体
    for font in (b'Arial\0', b'Tahoma\0'):
        i = d.find(font)
        while i >= 0:
            cn = '宋体'.encode('gbk')
            if len(cn) <= len(font) - 1:
                d[i:i + len(font)] = cn.ljust(len(font) - 1, b'\0') + b'\0'
                report['font'].append((hex(i), font[:-1].decode(), '宋体'))
            i = d.find(font, i + 1)

    # lfCharSet: SHIFTJIS -> GB2312
    pat = bytes.fromhex('c6411780')
    i = d.find(pat)
    n = 0
    while i >= 0:
        d[i + 3] = 134
        n += 1
        report['font'].append((hex(i), 'SHIFTJIS', 'GB2312'))
        i = d.find(pat, i + 1)
    print('lfCharSet patched:', n)

    open(path, 'wb').write(d)
    return report


def main():
    if os.path.isdir(DST):
        shutil.rmtree(DST)
    shutil.copytree(SRC, DST)
    exe = os.path.join(DST, 'MikuMikuDance.exe')
    rep = patch_file(exe)
    print('ASCII:', len(rep['ascii']), ' UTF16:', len(rep['utf16']), ' font:', len(rep['font']))
    json.dump(rep, open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'static_report.json'), 'w',
                        encoding='utf-8'), ensure_ascii=False, indent=1)
    print('output:', DST)


if __name__ == '__main__':
    main()
