# domar (0099): for tests/vhead. Each stdin line a Matroska file's path; stdout: its video track's CodecID, a tab, its
# CodecPrivate in hex (for vhead_test.exe). With --ref FILE: a parse of its own (written apart from vhead.c, from the
# specs) in vhead_test's format, one line per file, to compare. Reads only the first 4 MiB of each file.
import sys, struct
sys.stdout.reconfigure(encoding='utf-8')
ref = open(sys.argv[2], 'w') if len(sys.argv) > 2 and sys.argv[1] == '--ref' else None

def vint(b, i, keep=False):
    c = b[i]; n = 1; m = 0x80
    while n <= 8 and not (c & m): n += 1; m >>= 1
    if n > 8: raise ValueError('vint')
    v = c if keep else c & (m - 1)
    for k in range(1, n): v = (v << 8) | b[i + k]
    return v, n
def elems(b, s, e):
    i = s
    while i < e:
        try: eid, n1 = vint(b, i, True); sz, n2 = vint(b, i + n1)
        except Exception: return
        d = i + n1 + n2
        if sz == (1 << (7 * n2)) - 1: sz = -1
        yield eid, d, sz
        if sz < 0: return
        i = d + sz
class BR:
    def __init__(s, b): s.b = b; s.p = 0
    def u(s, n):
        v = 0
        for _ in range(n):
            if s.p >= len(s.b) * 8: raise ValueError('eof')
            v = (v << 1) | ((s.b[s.p >> 3] >> (7 - (s.p & 7))) & 1); s.p += 1
        return v
    def ue(s):
        z = 0
        while not s.u(1):
            z += 1
            if z > 31: raise ValueError('ue')
        return (1 << z) - 1 + s.u(z)
    def se(s):
        k = s.ue(); return (k + 1) // 2 if k & 1 else -(k // 2)
def unesc(n, skip):
    o = bytearray(); z = 0
    for c in n[skip:]:
        if z >= 2 and c == 3: z = 0; continue
        o.append(c); z = z + 1 if c == 0 else 0
    return bytes(o)
def vui(r, o, avc):
    if r.u(1):
        if r.u(8) == 255: r.u(32)
    if r.u(1): r.u(1)
    if r.u(1):
        r.u(3); r.u(1)
        if r.u(1): o['prim'] = r.u(8); o['trc'] = r.u(8); r.u(8)
    if r.u(1): r.ue(); r.ue()
    if not avc:
        r.u(1); o['fs'] = r.u(1); r.u(1)
        if r.u(1): r.ue(); r.ue(); r.ue(); r.ue()
    if r.u(1):
        nu = r.u(32); ts = r.u(32)
        if nu and ts: o['fps'] = ts / nu / (2 if avc else 1)
def hevc_sps(n, o):
    r = BR(unesc(n, 2))
    r.u(4); msl = r.u(3); r.u(1); r.u(8); r.u(32); prog = r.u(1); intl = r.u(1); r.u(2 + 43 + 1 + 8)
    fl = [(r.u(1), r.u(1)) for _ in range(msl)]
    if msl: r.u(2 * (8 - msl))
    for a, b2 in fl: r.u((88 if a else 0) + (8 if b2 else 0))
    r.ue(); cf = r.ue()
    if cf == 3: r.u(1)
    o['w'] = r.ue(); o['h'] = r.ue()
    if r.u(1): [r.ue() for _ in range(4)]
    o['bd'] = r.ue() + 8; r.ue(); lpoc = r.ue() + 4
    f_ = r.u(1)
    for i in range(0 if f_ else msl, msl + 1): r.ue(); r.ue(); r.ue()
    for _ in range(6): r.ue()
    if r.u(1) and r.u(1):
        for sid in range(4):
            for mid in range(0, 6, 3 if sid == 3 else 1):
                if not r.u(1): r.ue()
                else:
                    if sid > 1: r.se()
                    for _ in range(min(64, 1 << (4 + (sid << 1)))): r.se()
    r.u(1); r.u(1)
    if r.u(1): r.u(4); r.u(4); r.ue(); r.ue(); r.u(1)
    ndp = []
    for idx in range(r.ue()):
        if idx and r.u(1):
            r.u(1); r.ue(); c = 0
            for j in range(ndp[-1] + 1):
                used = r.u(1); ud = 1 if used else r.u(1)
                if used or ud: c += 1
            ndp.append(c)
        else:
            a = r.ue(); b2 = r.ue()
            for _ in range(a + b2): r.ue(); r.u(1)
            ndp.append(a + b2)
    if r.u(1):
        for _ in range(r.ue()): r.u(lpoc); r.u(1)
    r.u(1); r.u(1)
    o['intl'] = 1 if intl and not prog else 2 if prog and not intl else 0
    if r.u(1):
        vui(r, o, False)
        if o.get('fs'): o['intl'] = 1
def hevc_sei(n, o):
    b = unesc(n, 2); i = 0
    while i < len(b) and b[i] != 0x80:
        t = 0
        while b[i] == 255: t += 255; i += 1
        t += b[i]; i += 1; s = 0
        while b[i] == 255: s += 255; i += 1
        s += b[i]; i += 1; p = b[i:i + s]
        if t == 137 and s >= 24: o['mast'] = int(struct.unpack('>I', p[16:20])[0] / 10000.0 + 0.5)
        if t == 144 and s >= 4: o['cll'] = struct.unpack('>H', p[0:2])[0]
        i += s
def avc_sps(n, o):
    r = BR(unesc(n, 1)); prof = r.u(8); r.u(16); r.ue(); o['bd'] = 8
    if prof in (100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135):
        cf = r.ue()
        if cf == 3: r.u(1)
        o['bd'] = r.ue() + 8; r.ue(); r.u(1)
        if r.u(1):
            for i in range(8 if cf != 3 else 12):
                if r.u(1):
                    last = nxt = 8
                    for j in range(16 if i < 6 else 64):
                        if nxt: nxt = (last + r.se() + 256) % 256
                        last = nxt or last
    r.ue(); poc = r.ue()
    if poc == 0: r.ue()
    elif poc == 1:
        r.u(1); r.se(); r.se()
        for _ in range(r.ue()): r.se()
    r.ue(); r.u(1); wm = r.ue() + 1; hm = r.ue() + 1; fmo = r.u(1)
    if not fmo: r.u(1)
    o['w'] = wm * 16; o['h'] = hm * 16 * (2 - fmo); o['intl'] = 2 if fmo else 1
    r.u(1)
    if r.u(1): [r.ue() for _ in range(4)]
    if r.u(1): vui(r, o, True)
def parse(codec, p):
    o = {}
    try:
        if 'HEVC' in codec:
            i = 23
            for _ in range(p[22]):
                t = p[i] & 0x3f; cnt = struct.unpack('>H', p[i+1:i+3])[0]; i += 3
                for _ in range(cnt):
                    l = struct.unpack('>H', p[i:i+2])[0]; n = p[i+2:i+2+l]; i += 2 + l
                    if t == 33 and 'bd' not in o:
                        try: hevc_sps(n, o)
                        except ValueError: pass
                    elif t in (39, 40): hevc_sei(n, o)
        else:
            i = 6
            for _ in range(p[5] & 31):
                l = struct.unpack('>H', p[i:i+2])[0]; n = p[i+2:i+2+l]; i += 2 + l
                if n[0] & 31 == 7:
                    try: avc_sps(n, o)
                    except ValueError: pass
                    break
    except Exception: pass
    return o
def video(path):
    with open(path, 'rb') as fh: b = fh.read(4 << 20)
    for eid, d, sz in elems(b, 0, len(b)):
        if eid != 0x18538067: continue
        for e2, d2, s2 in elems(b, d, len(b)):
            if e2 != 0x1654AE6B: continue
            for e3, d3, s3 in elems(b, d2, d2 + s2):
                if e3 != 0xAE: continue
                t = {}
                for e4, d4, s4 in elems(b, d3, d3 + s3):
                    if e4 == 0x83: t['type'] = b[d4]
                    elif e4 == 0x86: t['codec'] = b[d4:d4+s4].decode('latin1').split('\x00')[0]
                    elif e4 == 0x63A2: t['priv'] = b[d4:d4+s4]
                if t.get('type') == 1: return t.get('codec', ''), t.get('priv', b'')
            return None
    return None
for line in sys.stdin:
    path = line.strip()
    if not path: continue
    try: v = video(path)
    except Exception: v = None
    if not v or not v[1] or not ('HEVC' in v[0] or 'AVC' in v[0]): continue
    print('%s\t%s' % (v[0], v[1].hex()))
    if ref:
        o = parse(v[0], v[1])
        if 'bd' in o: ref.write('ok=1 bd=%d trc=%d prim=%d intl=%d w=%d h=%d fps=%.3f cll=%d mast=%d\n' % (o['bd'], o.get('trc', -1), o.get('prim', -1), o.get('intl', 0), o['w'], o['h'], o.get('fps', 0), o.get('cll', 0), o.get('mast', 0)))
        else: ref.write('ok=0\n')
