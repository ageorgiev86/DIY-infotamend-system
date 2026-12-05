#!/usr/bin/env python3
"""Generates the RT3 replacement schematic (KiCad 7) for the Raspberry Pi Zero 2 W test build.

Run:  python3 gen_schematic.py   (writes rt3.kicad_sch, the sheet files, rt3.kicad_sym, sym-lib-table)
Every pin of every part gets a short wire and a net label; parts connect by net name.
Library symbols come from the official KiCad library (/usr/share/kicad/symbols);
parts the library does not have are drawn here (rt3.kicad_sym).
"""
import copy, json, os, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexpr import parse, dump, find, Sym

KICAD_LIB = '/usr/share/kicad/symbols/'
OUT = os.path.dirname(os.path.abspath(__file__))
PROJECT = 'rt3'
DATE = '2026-12-05'
S = Sym

def uid():
    return str(uuid.uuid4())

def font(size=1.27, *extra):
    return [S('effects'), [S('font'), [S('size'), size, size]], *extra]

# ---------------------------------------------------------------- library

_libcache = {}
def _lib(name):
    if name not in _libcache:
        t = parse(open(KICAD_LIB + name + '.kicad_sym').read())
        _libcache[name] = {s[1]: s for s in find(t, 'symbol')}
    return _libcache[name]

def lib_symbol(lib_id):
    """The symbol as it is embedded in a schematic: flattened, named Lib:Name."""
    lib, name = lib_id.split(':')
    if lib == 'rt3':
        s = copy.deepcopy(CUSTOM[name])
    else:
        syms = _lib(lib)
        s = copy.deepcopy(syms[name])
        ext = find(s, 'extends')
        if ext:
            parent = copy.deepcopy(syms[ext[0][1]])
            props = find(s, 'property')
            body = [x for x in parent if not (isinstance(x, list) and x and x[0] == 'property')]
            # parent's sub-units renamed to the child
            for x in body:
                if isinstance(x, list) and x and x[0] == 'symbol':
                    x[1] = x[1].replace(parent[1], name, 1)
            s = [body[0], name] + [b for b in body[2:] if not (isinstance(b, list) and b[0] in ('extends',))]
            # properties go right after the header items
            s[2:2] = props
    s[1] = lib_id
    return s

def pins_of(sym, unit):
    out = []
    for u in find(sym, 'symbol'):
        parts = u[1].rsplit('_', 2)
        un = int(parts[-2])
        if un not in (0, unit):
            continue
        for p in find(u, 'pin'):
            at = find(p, 'at')[0]
            out.append(dict(num=find(p, 'number')[0][1], name=find(p, 'name')[0][1], type=str(p[1]),
                            x=float(at[1]), y=float(at[2]), rot=int(float(at[3])),
                            hidden=any(isinstance(z, Sym) and z == 'hide' for z in p)))
    return out

def default_prop(sym, key):
    for p in find(sym, 'property'):
        if p[1] == key:
            return p[2]
    return ''

# ---------------------------------------------------------------- custom symbols

CUSTOM = {}

def make_ic(name, ref, value, left, right, width=25.4, desc='', footprint='', datasheet=''):
    """IC drawn as a box. left/right: lists of (number, name, type) or None for a gap."""
    n = max(len(left), len(right))
    top = (n - 1) * 2.54 / 2
    top = round(top / 2.54) * 2.54
    w = width / 2
    pins = []
    def col(lst, x, rot):
        for i, p in enumerate(lst):
            if p is None:
                continue
            num, pname, typ = p
            y = top - i * 2.54
            pins.append([S('pin'), S(typ), S('line'), [S('at'), x, round(y, 2), rot], [S('length'), 2.54],
                         [S('name'), pname, font()], [S('number'), num, font()]])
    col(left, -w - 2.54, 0)
    col(right, w + 2.54, 180)
    bottom = top - (n - 1) * 2.54
    sym = [S('symbol'), name, [S('in_bom'), S('yes')], [S('on_board'), S('yes')],
           [S('property'), 'Reference', ref, [S('at'), 0, round(top + 3.81, 2), 0], font()],
           [S('property'), 'Value', value, [S('at'), 0, round(bottom - 3.81, 2), 0], font()],
           [S('property'), 'Footprint', footprint, [S('at'), 0, 0, 0], font(1.27, S('hide'))],
           [S('property'), 'Datasheet', datasheet, [S('at'), 0, 0, 0], font(1.27, S('hide'))],
           [S('property'), 'ki_description', desc, [S('at'), 0, 0, 0], font(1.27, S('hide'))],
           [S('symbol'), name + '_0_1',
            [S('rectangle'), [S('start'), -w, round(top + 2.54, 2)], [S('end'), w, round(bottom - 2.54, 2)],
             [S('stroke'), [S('width'), 0.254], [S('type'), S('default')]], [S('fill'), [S('type'), S('background')]]]],
           [S('symbol'), name + '_1_1', *pins]]
    CUSTOM[name] = sym

P, PI, PO, IN, OUT_, BI, OC, NC = 'passive', 'power_in', 'power_out', 'input', 'output', 'bidirectional', 'open_collector', 'no_connect'

# NXP TJA1055T/3, SO14 (pins from the NXP data sheet, table "Pin description")
make_ic('TJA1055T3', 'U', 'TJA1055T/3',
        [('2', 'TXD', IN), ('3', 'RXD', OUT_), ('4', '~{ERR}', OUT_), ('5', '~{STB}', IN), ('6', 'EN', IN),
         ('7', '~{WAKE}', IN), ('1', 'INH', OUT_)],
        [('10', 'VCC', PI), ('14', 'BAT', PI), ('12', 'CANL', BI), ('11', 'CANH', BI), ('9', 'RTL', P),
         ('8', 'RTH', P), ('13', 'GND', PI)],
        width=17.78, desc='Fault-tolerant low-speed CAN transceiver, 3.3 V I/O', footprint='Package_SO:SOIC-14_3.9x8.7mm_P1.27mm',
        datasheet='https://www.nxp.com/docs/en/data-sheet/TJA1055.pdf')

# ST TDA7850, Flexiwatt25 (pins from the ST data sheet, figure "Pin connection")
make_ic('TDA7850', 'U', 'TDA7850',
        [('11', 'IN1', IN), ('12', 'IN2', IN), ('15', 'IN3', IN), ('14', 'IN4', IN), None,
         ('16', 'AC-GND', P), ('10', 'SVR', P), ('13', 'S-GND', P), None,
         ('4', 'ST-BY', IN), ('22', 'MUTE', IN), ('25', 'HSD', OUT_), None,
         ('6', 'VCC1', PI), ('20', 'VCC2', PI)],
        [('9', 'OUT1+', OUT_), ('7', 'OUT1-', OUT_), ('5', 'OUT2+', OUT_), ('3', 'OUT2-', OUT_),
         ('17', 'OUT3+', OUT_), ('19', 'OUT3-', OUT_), ('21', 'OUT4+', OUT_), ('23', 'OUT4-', OUT_), None,
         ('8', 'PGND1', P), ('2', 'PGND2', P), ('18', 'PGND3', P), ('24', 'PGND4', P), ('1', 'TAB', P)],
        width=20.32, desc='4 x 50 W MOSFET quad bridge car audio amplifier', footprint='Package_TO_SOT_THT:TO-220-25_Flexiwatt',
        datasheet='https://www.st.com/resource/en/datasheet/tda7850.pdf')

# TI PCM3168A, HTQFP-64. Pin numbers marked "?n" could not be read from the TI data sheet here:
# fill them in from table "Pin Functions" before a PCB is made.
_vout = []
for ch in range(1, 9):
    _vout += [(str(31 - 2 * (ch - 1)), 'VOUT%d+' % ch, OUT_), (str(32 - 2 * (ch - 1)), 'VOUT%d-' % ch, OUT_)]
make_ic('PCM3168A', 'U', 'PCM3168A',
        [('52', 'VIN1+', IN), ('51', 'VIN1-', IN), ('?1', 'VIN2+', IN), ('?2', 'VIN2-', IN), ('?3', 'VIN3+', IN),
         ('?4', 'VIN3-', IN), ('?5', 'VIN4+', IN), ('?6', 'VIN4-', IN), ('?7', 'VIN5+', IN), ('?8', 'VIN5-', IN),
         ('64', 'VIN6+', IN), ('?9', 'VIN6-', IN), None,
         ('?10', 'SCKAD', IN), ('7', 'BCKAD', BI), ('6', 'LRCKAD', BI), ('8', 'DOUT1', OUT_), ('9', 'DOUT2', OUT_),
         ('10', 'DOUT3', OUT_), ('5', 'OVF', OUT_), None,
         ('?11', 'SCKDA', IN), ('36', 'BCKDA', BI), ('?12', 'LRCKDA', BI), ('?13', 'DIN1', IN), ('?14', 'DIN2', IN),
         ('?15', 'DIN3', IN), ('?16', 'DIN4', IN), ('13', 'ZERO', OUT_), None,
         ('4', '~{RST}', IN), ('48', 'MODE', IN), ('45', 'MS/ADR0', IN), ('?17', 'MD/ADR1', IN),
         ('?18', 'MC/SCL', IN), ('?19', 'MDI/SDA', BI), ('?20', 'MDO', OUT_)],
        _vout + [None,
         ('1', 'VCOMAD', P), ('15', 'VCOMDA', P), None,
         ('49', 'VCCAD1', PI), ('3', 'VCCAD2', PI), ('?21', 'VCCDA1', PI), ('?22', 'VCCDA2', PI),
         ('46', 'VDD1', PI), ('12', 'VDD2', PI), None,
         ('50', 'AGNDAD1', PI), ('2', 'AGNDAD2', PI), ('16', 'AGNDDA1', PI), ('?23', 'AGNDDA2', PI),
         ('47', 'DGND1', PI), ('11', 'DGND2', PI), ('65', 'EP', P)],
        width=30.48, desc='24-bit 6-in / 8-out audio codec, differential I/O. Pins "?n": check the TI data sheet.',
        footprint='Package_QFP:HTQFP-64-1EP_10x10mm_P0.5mm_EP8x8mm', datasheet='https://www.ti.com/lit/ds/symlink/pcm3168a.pdf')

# TEF6686 FM/AM tuner module (the boards sold with the NXP TEF6686 chip; header order differs per board)
make_ic('TEF6686_Module', 'M', 'TEF6686 модул',
        [('1', 'VCC', PI), ('2', 'GND', PI), ('3', 'SDA', BI), ('4', 'SCL', IN)],
        [('5', 'ANT_FM', P), ('6', 'ANT_GND', P), ('7', 'AUDIO_L', OUT_), ('8', 'AUDIO_R', OUT_)],
        width=20.32, desc='NXP TEF6686 tuner module, I2C 0x64. Header numbers depend on the board.')

# SparkFun Pro Micro 3.3 V / 8 MHz (ATmega32U4), 2 x 12 header + PB0 wire
make_ic('ProMicro_3V3', 'M', 'Pro Micro 3,3 V',
        [('1', 'TX0/D1', OUT_), ('2', 'RX1/D0', IN), ('3', 'GND', PI), ('4', 'GND', P), ('5', 'D2', BI), ('6', 'D3', BI),
         ('7', 'D4', BI), ('8', 'D5', BI), ('9', 'D6', BI), ('10', 'D7', BI), ('11', 'D8', BI), ('12', 'D9', BI)],
        [('24', 'RAW', PI), ('23', 'GND', P), ('22', 'RST', IN), ('21', 'VCC', PO), ('20', 'A3', BI), ('19', 'A2', BI),
         ('18', 'A1', BI), ('17', 'A0', BI), ('16', 'D15', BI), ('15', 'D14', BI), ('14', 'D16', BI), ('13', 'D10', BI),
         ('25', 'D17/PB0 (жица)', BI)],
        width=22.86, desc='SparkFun Pro Micro 3.3 V / 8 MHz. D17 (PB0) is a wire soldered to the RX LED line.')

# ---------------------------------------------------------------- schematic sheets

REFS = {}
def next_ref(prefix):
    REFS[prefix] = REFS.get(prefix, 0) + 1
    return '%s%d' % (prefix, REFS[prefix])

ROOT_UUID = uid()

class Sheet:
    def __init__(self, name, fname, title, page):
        self.name, self.fname, self.title, self.page = name, fname, title, page
        self.uuid = uid()
        self.sheet_uuid = uid()
        self.items, self.libs = [], {}

    def path(self):
        return '/%s/%s' % (ROOT_UUID, self.sheet_uuid)

    def part(self, lib_id, value, x, y, nets, unit=1, ref=None, footprint=None, ref_prefix=None, nc_ok=()):
        sym = self.libs.get(lib_id) or lib_symbol(lib_id)
        self.libs[lib_id] = sym
        prefix = ref_prefix or default_prop(sym, 'Reference') or 'U'
        ref = ref or next_ref(prefix)
        pins = pins_of(sym, unit)
        seen = {}
        for p in pins:
            ex, ey = round(x + p['x'], 2), round(y - p['y'], 2)
            net = nets.get(p['num'], nets.get(p['name'], 'NC'))
            if p['type'] == 'no_connect' and net == 'NC':
                continue
            key = (ex, ey)
            if key in seen:
                if seen[key] != net:
                    raise SystemExit('%s %s: stacked pins with different nets' % (ref, p['num']))
                continue
            seen[key] = net
            if net == 'NC':
                if p['num'] not in nets and p['name'] not in nets and p['num'] not in nc_ok and p['name'] not in nc_ok and not p['hidden']:
                    print('  note: %s pin %s (%s) left unconnected' % (ref, p['num'], p['name']))
                self.items.append([S('no_connect'), [S('at'), ex, ey], [S('uuid'), uid()]])
                continue
            self.label_at_pin(ex, ey, p['rot'], net)
        top = max([-p['y'] for p in pins] + [0]); bot = min([-p['y'] for p in pins] + [0])
        ymin = min(-p['y'] for p in pins) if pins else 0
        ymax = max(-p['y'] for p in pins) if pins else 0
        small = (ymax - ymin) <= 10.2 and max(abs(p['x']) for p in pins) <= 5.1
        if small:
            rpos, vpos, just = (x + 3.0, y - 1.27), (x + 3.0, y + 1.27), [S('justify'), S('left')]
        else:
            rpos, vpos, just = (x, y + ymin - 5.08), (x, y + ymax + 5.08), None
        fp = footprint if footprint is not None else default_prop(sym, 'Footprint')
        eff = lambda: font(1.27, just) if just else font()
        inst = [S('symbol'), [S('lib_id'), lib_id], [S('at'), x, y, 0], [S('unit'), unit],
                [S('in_bom'), S('yes')], [S('on_board'), S('yes')], [S('dnp'), S('no')], [S('uuid'), uid()],
                [S('property'), 'Reference', ref, [S('at'), rpos[0], rpos[1], 0], eff()],
                [S('property'), 'Value', value, [S('at'), vpos[0], vpos[1], 0], eff()],
                [S('property'), 'Footprint', fp, [S('at'), x, y, 0], font(1.27, S('hide'))],
                [S('property'), 'Datasheet', default_prop(sym, 'Datasheet'), [S('at'), x, y, 0], font(1.27, S('hide'))]]
        for p in pins_of(sym, unit):
            inst.append([S('pin'), p['num'], [S('uuid'), uid()]])
        inst.append([S('instances'), [S('project'), PROJECT, [S('path'), self.path(), [S('reference'), ref], [S('unit'), unit]]]])
        self.items.append(inst)
        return ref

    def label_at_pin(self, ex, ey, rot, net):
        # outward direction from the pin end (schematic y grows downward)
        dx, dy, ang = {0: (-1, 0, 180), 180: (1, 0, 0), 90: (0, 1, 270), 270: (0, -1, 90)}[rot]
        lx, ly = round(ex + dx * 2.54, 2), round(ey + dy * 2.54, 2)
        self.items.append([S('wire'), [S('pts'), [S('xy'), ex, ey], [S('xy'), lx, ly]],
                           [S('stroke'), [S('width'), 0], [S('type'), S('default')]], [S('uuid'), uid()]])
        just = S('left') if ang in (0, 90) else S('right')
        self.items.append([S('global_label'), net, [S('shape'), S('passive')], [S('at'), lx, ly, ang],
                           [S('fields_autoplaced')], font(1.27, [S('justify'), just]), [S('uuid'), uid()],
                           [S('property'), 'Intersheetrefs', '${INTERSHEET_REFS}', [S('at'), lx, ly, 0],
                            font(1.27, S('hide'))]])

    def text(self, x, y, s, size=1.8):
        self.items.append([S('text'), s, [S('at'), x, y, 0], font(size, [S('justify'), S('left'), S('top')]), [S('uuid'), uid()]])

    def box(self, x1, y1, x2, y2, title):
        self.items.append([S('rectangle'), [S('start'), x1, y1], [S('end'), x2, y2],
                           [S('stroke'), [S('width'), 0.3], [S('type'), S('dash')]], [S('fill'), [S('type'), S('none')]],
                           [S('uuid'), uid()]])
        self.text(x1 + 2, y1 + 2, title, 2.5)

    def write(self):
        doc = [S('kicad_sch'), [S('version'), 20230121], [S('generator'), S('eeschema')], [S('uuid'), self.uuid],
               [S('paper'), 'A3'],
               [S('title_block'), [S('title'), self.title], [S('date'), DATE], [S('rev'), '0.1'],
                [S('company'), 'RT3 заместител, Citroën C5 II'],
                [S('comment'), 1, 'Тест с Raspberry Pi Zero 2 W. Частите се свързват по името на мрежата (етикетите).']],
               [S('lib_symbols'), *self.libs.values()], *self.items]
        with open(os.path.join(OUT, self.fname), 'w') as f:
            f.write(dump(doc) + '\n')


def R(sh, val, x, y, a, b, **kw): return sh.part('Device:R', val, x, y, {'1': a, '2': b}, **kw)
def C(sh, val, x, y, a, b, **kw): return sh.part('Device:C', val, x, y, {'1': a, '2': b}, **kw)
def CP(sh, val, x, y, plus, minus, **kw): return sh.part('Device:C_Polarized', val, x, y, {'1': plus, '2': minus}, **kw)
def D(sh, val, x, y, anode, cathode, **kw): return sh.part('Diode:1N4148', val, x, y, {'2': anode, '1': cathode}, **kw)

SHEETS = []
def sheet(name, fname, title):
    s = Sheet(name, fname, title, len(SHEETS) + 2)
    SHEETS.append(s)
    return s

# ================================================================ 1. Power
pw = sheet('Захранване', 'power.kicad_sch', 'Захранване: 12 V от колата, ключ за изключване, 5 V и 3,3 V')
pw.box(10, 15, 135, 150, 'Вход от колата и защита')
pw.part('Connector_Generic:Conn_01x08', 'RT3 конектор (A)', 25, 50,
        {'1': 'BAT_12V', '2': 'ACC_12V', '3': 'GND', '4': 'LIGHTS_12V', '5': 'REV_12V', '6': 'ANT_PWR_12V',
         '7': 'CAN_COMF_H', '8': 'CAN_COMF_L'}, ref_prefix='J')
pw.text(12, 70, 'Изводите са по смисъл, не по номер:\nразпиновката на RT3 е в docs/rt3-connector.md\n(потвърждава се на твоя RT3).', 1.5)
pw.part('Device:Fuse', '10 A', 60, 35, {'1': 'BAT_12V', '2': '+12V_F'})
pw.part('Diode:SMAJ24A', 'SMAJ24A', 75, 45, {'1': '+12V_F', '2': 'GND'}, ref_prefix='D')
pw.part('Power_Management:LM74700', 'LM74700-Q1', 105, 60,
        {'6': '+12V_F', '4': '+12V_PROT', '5': 'RP_GATE', '1': 'RP_VCAP', '3': '+12V_F', '2': 'GND'})
pw.part('Transistor_FET:IRF3205', 'IRF3205', 105, 95, {'1': 'RP_GATE', '3': '+12V_F', '2': '+12V_PROT'}, ref_prefix='Q')
C(pw, '100n', 80, 85, 'RP_VCAP', '+12V_F')
pw.text(12, 110, 'LM74700 + N-MOSFET: идеален диод срещу обърнат поляритет\n(като диод, но без загубите). SMAJ24A гаси пиковете в мрежата.\n+12V_PROT е винаги под напрежение: усилвателят и CAN (BAT).', 1.5)

pw.box(140, 15, 280, 150, 'Ключ: запалването или Pi държат захранването')
pw.part('Transistor_FET:IRF4905', 'IRF4905', 210, 45, {'3': '+12V_PROT', '2': '+12V_SW', '1': 'LATCH_G'}, ref_prefix='Q')
R(pw, '10k', 190, 40, '+12V_PROT', 'LATCH_G')
pw.part('Device:D_Zener', '15V', 175, 40, {'1': '+12V_PROT', '2': 'LATCH_G'}, ref_prefix='D')
R(pw, '4k7', 210, 75, 'LATCH_G', 'LATCH_C')
pw.part('Transistor_BJT:BC817', 'BC817', 210, 100, {'3': 'LATCH_C', '1': 'LATCH_B', '2': 'GND'}, ref_prefix='Q')
D(pw, '1N4148', 160, 90, 'ACC_12V', 'LATCH_D1')
R(pw, '22k', 175, 95, 'LATCH_D1', 'LATCH_B')
D(pw, '1N4148', 160, 115, 'PWR_HOLD', 'LATCH_D2')
R(pw, '4k7', 175, 120, 'LATCH_D2', 'LATCH_B')
R(pw, '100k', 190, 120, 'LATCH_B', 'GND')
pw.text(145, 130, 'Запалване (ACC) или PWR_HOLD от Pi (GPIO26) отпушват BC817,\nтой отваря IRF4905. След изключване Pi спира сам, после\nпуска GPIO26 (dtoverlay=gpio-poweroff,gpiopin=26,active_low=1)\nи захранването изгасва.  Ценерът пази гейта.', 1.5)

pw.box(285, 15, 410, 150, '12 V → 5 V (LMR33640, 4 A) и 3,3 V')
pw.part('Regulator_Switching:LMR33640ADDA', 'LMR33640ADDA', 330, 55,
        {'2': '+12V_SW', '3': 'BUCK_EN', '1': 'GND', '9': 'GND', '7': 'BUCK_BOOT', '8': 'BUCK_SW', '5': 'BUCK_FB',
         '6': 'BUCK_VCC', '4': 'NC'}, nc_ok=('4',))
R(pw, '100k', 300, 45, '+12V_SW', 'BUCK_EN')
C(pw, '10u 50V', 300, 70, '+12V_SW', 'GND')
C(pw, '100n', 312, 70, '+12V_SW', 'GND')
C(pw, '1u', 315, 90, 'BUCK_VCC', 'GND')
C(pw, '100n', 360, 40, 'BUCK_BOOT', 'BUCK_SW')
pw.part('Device:L', '6.8u', 360, 60, {'1': 'BUCK_SW', '2': '+5V'})
R(pw, '100k', 375, 70, '+5V', 'BUCK_FB')
R(pw, '24k9', 375, 90, 'BUCK_FB', 'GND')
C(pw, '22u', 390, 60, '+5V', 'GND')
C(pw, '22u', 400, 60, '+5V', 'GND')
pw.part('Regulator_Linear:AP2112K-3.3', 'AP2112K-3.3', 330, 120, {'1': '+5V', '3': '+5V', '2': 'GND', '5': '+3V3'})
C(pw, '1u', 312, 125, '+5V', 'GND')
C(pw, '1u', 350, 125, '+3V3', 'GND')
pw.part('Device:FerriteBead', '600R@100MHz', 375, 115, {'1': '+5V', '2': '+5VA'}, ref_prefix='FB')
C(pw, '10u', 390, 120, '+5VA', 'GND')
C(pw, '100n', 400, 120, '+5VA', 'GND')
pw.text(287, 135, '+5V: Pi (изводи 2, 4), USB хъб, екран.  +3V3: CAN, кодек, микрофон, радио.\n+5VA: аналоговата част на кодека (в колата: TPS7A4700).', 1.5)

pw.box(10, 160, 200, 200, 'Флагове за проверката (ERC)')
for i, net in enumerate(['+12V_F', '+12V_PROT', '+12V_SW', '+5V', '+5VA', 'GND']):
    pw.part('power:PWR_FLAG', 'PWR_FLAG', 25 + i * 28, 185, {'1': net}, ref_prefix='#FLG')

# ================================================================ 2. Pi + inputs
pi = sheet('Raspberry Pi и входове', 'pi.kicad_sch', 'Raspberry Pi Zero 2 W (40-изводен гребен) и сигналите от колата')
pi.box(10, 15, 200, 200, 'Raspberry Pi Zero 2 W')
pi.part('Connector:Raspberry_Pi_2_3', 'Raspberry Pi Zero 2 W', 100, 100,
        {'2': '+5V', '4': '+5V', '6': 'GND', '9': 'GND', '14': 'GND', '20': 'GND', '25': 'GND', '30': 'GND',
         '34': 'GND', '39': 'GND',
         '3': 'I2C_SDA', '5': 'I2C_SCL', '8': 'UART_PI_TX', '10': 'UART_PI_RX',
         '11': 'REV_IN', '13': 'LIGHTS_IN', '15': 'IGN_IN',
         '19': 'SPI_MOSI', '21': 'SPI_MISO', '23': 'SPI_SCK', '24': 'CAN1_CS', '22': 'CAN1_INT',
         '26': 'CAN2_CS', '18': 'CAN2_INT',
         '12': 'I2S_BCK', '35': 'I2S_LRCK', '38': 'I2S_DIN', '40': 'I2S_DOUT',
         '29': 'AMP_MUTE', '31': 'AMP_STBY', '37': 'PWR_HOLD'}, ref_prefix='M')
pi.text(12, 150, 'Номерата на изводите в символа = физическите изводи 1–40.\n'
        'I²C: TEF6686 (0x64), PCM3168A (0x44).  UART: клавиатурата (Pro Micro).\n'
        'SPI0: CE0 → CAN комфорт (INT GPIO25), CE1 → CAN IS (INT GPIO24, план).\n'
        'I²S: BCK 12, LRCK 35, вход 38, изход 40 (кодекът е master, Pi е slave).\n'
        'GPIO5 (29) MUTE и GPIO6 (31) STBY към TDA7850 през NPN.\n'
        'GPIO26 (37) държи захранването.  3,3 V от Pi не се ползва навън.\n'
        'USB (през хъб): камера, флашка; HDMI: екранът.', 1.5)

pi.box(210, 15, 410, 200, 'Входове от колата през оптрони PC817 (12 V → 3,3 V)')
for i, (src, dst, what) in enumerate([('REV_12V', 'REV_IN', 'задна скорост → GPIO17'),
                                      ('LIGHTS_12V', 'LIGHTS_IN', 'светлини → GPIO27'),
                                      ('ACC_12V', 'IGN_IN', 'запалване → GPIO22')]):
    y = 50 + i * 50
    R(pi, '2k2', 240, y - 5, src, src.replace('_12V', '_LED'))
    pi.part('Isolator:PC817', 'PC817', 300, y, {'1': src.replace('_12V', '_LED'), '2': 'GND',
                                              '4': dst, '3': 'GND'})
    D(pi, '1N4148', 265, y + 12, 'GND', src.replace('_12V', '_LED'))
    pi.text(330, y - 3, what, 1.5)
pi.text(215, 175, 'Транзисторът на оптрона дърпа GPIO към маса; вътрешният\n'
        'издърпващ резистор към 3,3 V е включен от приложението.\n'
        'Диодът обратно успоредно пази светодиода от обратни пикове.\n'
        'Сигналът е обърнат: 12 V = 0 на GPIO.', 1.5)

# ================================================================ 3. CAN
cn = sheet('CAN', 'can.kicad_sch', 'CAN: комфортна шина (TJA1055) и CAN IS (SN65HVD230, план)')
for k, (cs, intr, title) in enumerate([('CAN1_CS', 'CAN1_INT', 'CAN комфорт, 125 kbit/s, устойчива на повреди'),
                                         ('CAN2_CS', 'CAN2_INT', 'CAN IS, 500 kbit/s (план)')]):
    x0 = 10 + k * 205
    n = k + 1
    cn.box(x0, 15, x0 + 195, 200, title)
    cn.part('Interface_CAN_LIN:MCP2515-xSO', 'MCP2515-I/SO', x0 + 70, 75,
            {'18': '+3V3', '9': 'GND', '14': 'SPI_MOSI', '15': 'SPI_MISO', '13': 'SPI_SCK', '16': cs, '12': intr,
             '17': 'CAN%d_RST' % n, '8': 'CAN%d_OSC1' % n, '7': 'CAN%d_OSC2' % n,
             '1': 'CAN%d_TX' % n, '2': 'CAN%d_RX' % n},
            nc_ok=('3', '4', '5', '6', '10', '11'))
    cn.part('Device:Crystal', '8 MHz', x0 + 25, 115, {'1': 'CAN%d_OSC1' % n, '2': 'CAN%d_OSC2' % n}, ref_prefix='Y')
    C(cn, '22p', x0 + 15, 135, 'CAN%d_OSC1' % n, 'GND')
    C(cn, '22p', x0 + 35, 135, 'CAN%d_OSC2' % n, 'GND')
    R(cn, '10k', x0 + 115, 115, '+3V3', 'CAN%d_RST' % n)
    C(cn, '100n', x0 + 125, 135, 'CAN%d_RST' % n, 'GND')
    C(cn, '100n', x0 + 50, 135, '+3V3', 'GND')
    if k == 0:
        cn.part('rt3:TJA1055T3', 'TJA1055T/3', x0 + 150, 75,
                {'2': 'CAN1_TX', '3': 'CAN1_RX', '5': '+3V3', '6': '+3V3', '7': 'CAN1_WAKE',
                 '10': '+5V', '14': 'CAN1_BAT', '13': 'GND', '11': 'CAN_COMF_H', '12': 'CAN_COMF_L',
                 '9': 'CAN1_RTL', '8': 'CAN1_RTH'}, nc_ok=('1', '4'))
        R(cn, '1k', x0 + 140, 120, 'CAN1_RTH', 'CAN_COMF_H')
        R(cn, '1k', x0 + 155, 120, 'CAN1_RTL', 'CAN_COMF_L')
        D(cn, '1N4148', x0 + 95, 150, '+12V_PROT', 'CAN1_BAT')
        R(cn, '33k', x0 + 165, 140, 'CAN1_BAT', 'CAN1_WAKE')
        C(cn, '100n', x0 + 180, 120, '+5V', 'GND')
        C(cn, '100n', x0 + 180, 140, 'CAN1_BAT', 'GND')
        cn.text(x0 + 3, 155, 'TJA1055T/3: входовете/изходите са за 3,3 V, захранването е 5 V.\n'
                '~{STB} и EN на 3,3 V = нормален режим. INH (събуждане на\n'
                'захранването от шината) и ~{ERR} остават за CM4 версията.\n'
                'RTH/RTL: товарът на възела; 1 kΩ е начална стойност, крайната\n'
                'се избира по броя възли (NXP AH0801).\n'
                'Кой приемо-предавател е верен решава измерването на A10/A13/A14.', 1.5)
    else:
        cn.part('Interface_CAN_LIN:SN65HVD230', 'SN65HVD230', x0 + 150, 75,
                {'3': '+3V3', '2': 'GND', '1': 'CAN2_TX', '4': 'CAN2_RX', '8': 'GND',
                 '7': 'CAN_IS_H', '6': 'CAN_IS_L'}, nc_ok=('5',))
        C(cn, '100n', x0 + 170, 110, '+3V3', 'GND')
        cn.part('Connector_Generic:Conn_01x03', 'CAN IS', x0 + 150, 140,
                {'1': 'CAN_IS_H', '2': 'CAN_IS_L', '3': 'GND'}, ref_prefix='J')
        cn.text(x0 + 3, 160, 'Без терминиращ резистор: шината в колата вече е терминирана.\n'
                'Rs на маса = най-бърз фронт (high speed).\n'
                'В /boot/firmware/config.txt:\n'
                'dtoverlay=mcp2515-can0,oscillator=8000000,interrupt=25\n'
                'dtoverlay=mcp2515-can1,oscillator=8000000,interrupt=24', 1.5)

# ================================================================ 4. Keypad + radio
kp = sheet('Клавиатура и радио', 'keypad_radio.kicad_sch', 'Клавиатурата на RT3 (Pro Micro) и FM радио (TEF6686)')
kp.box(10, 15, 250, 200, 'Бутоните и копчетата на RT3: Pro Micro 3,3 V, матрица 6 × 7')
kp.part('rt3:ProMicro_3V3', 'Pro Micro 3,3 V / 8 MHz', 90, 90,
        {'1': 'UART_PI_RX', '2': 'UART_PI_TX', '3': 'GND', '4': 'GND', '23': 'GND', '24': '+5V',
         '5': 'ROW1', '6': 'ROW2', '7': 'ROW3', '8': 'ROW4', '9': 'ROW5', '10': 'ROW6',
         '11': 'COL1', '12': 'COL2', '13': 'COL3', '15': 'COL4', '16': 'COL5', '14': 'COL6', '25': 'COL7',
         '17': 'ENC1_A', '18': 'ENC1_B', '19': 'ENC2_A', '20': 'ENC2_B'}, nc_ok=('21', '22'))
kp.part('Connector_Generic:Conn_01x20', 'лицев панел RT3', 190, 90,
        dict({str(i + 1): 'ROW%d' % (i + 1) for i in range(6)},
             **{str(i + 7): 'COL%d' % (i + 1) for i in range(7)},
             **{'14': 'ENC1_A', '15': 'ENC1_B', '16': 'ENC2_A', '17': 'ENC2_B', '18': 'GND', '19': '+5V', '20': 'PANEL_LED_K'}),
        ref_prefix='J')
kp.part('Transistor_FET:AO3400A', 'AO3400A', 215, 160, {'3': 'PANEL_LED_K', '2': 'GND', '1': 'PANEL_LED_G'}, ref_prefix='Q')
R(kp, '10k', 175, 150, 'LIGHTS_12V', 'PANEL_LED_G')
R(kp, '4k7', 160, 175, 'PANEL_LED_G', 'GND')
kp.text(12, 150, 'UART: TX на Pi (извод 8) → RX1/D0, TX0/D1 → RX на Pi (извод 10).\n'
        'RAW от +5 V, регулаторът на платката дава 3,3 V: нивата\n'
        'съвпадат с Pi, затова е без делител.\n'
        'Редове D2–D7, колони D8 D9 D10 D14 D15 D16 D17.\n'
        'Копчета: централното A0/A1, VOL A2/A3.\n'
        'D17 (PB0) не е изведен: жица към линията на RX светодиода.\n'
        'Подсветката на бутоните: +5 V и AO3400A към маса, отваря от\n12 V на светлините (резисторите на светодиодите са на панела).\n'
        'Конекторът на лицевия панел (!) се уточнява след разглобяване.', 1.5)

kp.box(260, 15, 410, 200, 'FM радио: модул TEF6686')
kp.part('rt3:TEF6686_Module', 'TEF6686 модул', 330, 70,
        {'1': '+3V3', '2': 'GND', '3': 'I2C_SDA', '4': 'I2C_SCL', '5': 'ANT_RF', '6': 'GND',
         '7': 'TUNER_L', '8': 'TUNER_R'})
C(kp, '100n', 300, 100, '+3V3', 'GND')
kp.part('Connector:Conn_Coaxial', 'антена (ISO/Fakra)', 380, 120, {'1': 'ANT_RF', '2': 'GND'}, ref_prefix='J')
kp.part('Device:Polyfuse', '200 mA', 330, 140, {'1': '+12V_SW', '2': 'ANT_PWR_12V'}, ref_prefix='F')
kp.text(262, 160, 'I²C на 3,3 V (адрес 0x64). Ако модулът е с издърпващи\n'
        'резистори към 5 V, те се махат.  Провери кварца (12 MHz?) и дали\n'
        'модулът иска 3,3 V или 5 V.\n'
        'Антената е активна: +12 V за усилвателя ѝ по ANT_PWR_12V\n'
        '(извод A11 на RT3), само при включено захранване.\n'
        'Номерата 1–8 на модула са условни: гребенът е различен при\n'
        'различните платки.', 1.5)

# ================================================================ 5. Audio
au = sheet('Звук', 'audio.kicad_sch', 'Звук: кодек PCM3168A, усилвател TDA7850, микрофон MAX9814')
au.box(10, 15, 205, 280, 'Кодек PCM3168A (I²C 0x44, I²S към Pi)')
au.part('rt3:PCM3168A', 'PCM3168A', 95, 140,
        {'VIN1+': 'ADC1_P', 'VIN1-': 'ADC1_N', 'VIN2+': 'ADC2_P', 'VIN2-': 'ADC2_N', 'VIN3+': 'ADC3_P', 'VIN3-': 'ADC3_N',
         'SCKAD': 'MCLK', 'SCKDA': 'MCLK', 'BCKAD': 'I2S_BCK', 'BCKDA': 'I2S_BCK',
         'LRCKAD': 'I2S_LRCK', 'LRCKDA': 'I2S_LRCK', 'DOUT1': 'I2S_DIN', 'DIN1': 'I2S_DOUT', 'DIN2': 'I2S_DOUT', 'DIN3': 'I2S_DOUT',
         '~{RST}': 'CODEC_RST', 'MODE': 'CODEC_MODE', 'MS/ADR0': 'GND', 'MD/ADR1': 'GND',
         'MC/SCL': 'I2C_SCL', 'MDI/SDA': 'I2C_SDA',
         'VOUT1+': 'DAC_FL_P', 'VOUT1-': 'DAC_FL_N', 'VOUT2+': 'DAC_FR_P', 'VOUT2-': 'DAC_FR_N',
         'VOUT3+': 'DAC_RL_P', 'VOUT3-': 'DAC_RL_N', 'VOUT4+': 'DAC_RR_P', 'VOUT4-': 'DAC_RR_N',
         'VOUT5+': 'DAC_SUB1_P', 'VOUT5-': 'DAC_SUB1_N', 'VOUT6+': 'DAC_SUB2_P', 'VOUT6-': 'DAC_SUB2_N',
         'VCOMAD': 'VCOMAD', 'VCOMDA': 'VCOMDA',
         'VCCAD1': '+5VA', 'VCCAD2': '+5VA', 'VCCDA1': '+5VA', 'VCCDA2': '+5VA', 'VDD1': '+3V3', 'VDD2': '+3V3',
         'AGNDAD1': 'GND', 'AGNDAD2': 'GND', 'AGNDDA1': 'GND', 'AGNDDA2': 'GND', 'DGND1': 'GND', 'DGND2': 'GND',
         'EP': 'GND'},
        nc_ok=('VIN4+', 'VIN4-', 'VIN5+', 'VIN5-', 'VIN6+', 'VIN6-', 'DOUT2', 'DOUT3', 'OVF',
               'DIN4', 'ZERO', 'MDO') + tuple('VOUT%d%s' % (c, s) for c in range(7, 9) for s in '+-'))
au.text(140, 75, 'VOUT5 и VOUT6 (DAC_SUB1/DAC_SUB2): изходи\nза субуфер, свързват се по-късно\n(усилвател за субуфер).\nDIN3 носи VOUT5–6.', 1.5)
au.part('Oscillator:ASE-xxxMHz', '24.576 MHz', 40, 40, {'1': '+3V3', '4': '+3V3', '2': 'GND', '3': 'MCLK'}, ref_prefix='X')
C(au, '100n', 20, 45, '+3V3', 'GND')
R(au, '10k', 165, 40, '+3V3', 'CODEC_RST')
C(au, '1u', 180, 45, 'CODEC_RST', 'GND')
R(au, '10k', 195, 62, '+3V3', 'CODEC_MODE')
C(au, '10u', 20, 240, 'VCOMAD', 'GND')
C(au, '10u', 32, 240, 'VCOMDA', 'GND')
for i, (net, val) in enumerate([('+5VA', '10u'), ('+5VA', '100n'), ('+5VA', '100n'), ('+3V3', '10u'),
                                ('+3V3', '100n'), ('+3V3', '100n')]):
    C(au, val, 50 + i * 12, 240, net, 'GND')
# inputs: tuner L/R and microphone, single-ended, AC coupled; the "-" input goes to AC ground
for i, (src, ch) in enumerate([('TUNER_L', 1), ('TUNER_R', 2), ('MIC_OUT', 3)]):
    C(au, '10u', 140 + i * 12, 240, src, 'ADC%d_P' % ch)
    C(au, '10u', 140 + i * 12, 262, 'ADC%d_N' % ch, 'GND')
au.text(12, 250, 'MODE и ADR0/ADR1 избират I²C с адрес 0x44: нивото на MODE за I²C\n'
        'да се провери в таблицата на datasheet (тук е 10 kΩ към 3,3 V).\n'
        'Кодекът е master (такт от генератора 24,576 MHz), Pi е slave.\n'
        'DIN1 → изходи 1–2 (предни), DIN2 → изходи 3–4 (задни). Zero 2 W дава\n'
        'един стерео поток: DIN2 е вързан към същия, а силата отпред/отзад\n'
        'се оправя с затихването на всеки канал в кодека. CM4 с TDM: 8 канала по DIN1.\n'
        'Изводите с номер „?n“ в символа не можах да прочета от TI: попълват\n'
        'се от „Pin Functions“ в datasheet, преди да се прави платка.', 1.5)

au.box(210, 15, 410, 120, 'Предни канали: от диференциален изход към обикновен (OPA1678)')
au.box(415, 15, 582, 125, 'Задни канали (OPA1678)')
R(au, '10k', 225, 50, '+5VA', 'VCC_HALF')
R(au, '10k', 225, 95, 'VCC_HALF', 'GND')
C(au, '10u', 237, 95, 'VCC_HALF', 'GND')
for pair, chans in enumerate([('FL', 'FR'), ('RL', 'RR')]):
    ref = next_ref('U')
    for k, ch in enumerate(chans):
        x0 = (255 if pair == 0 else 430) + k * 65
        unit = k + 1
        au.part('Amplifier_Operational:OPA1678', 'OPA1678', x0 + 30, 60,
                {'3': 'DIF_%s_P' % ch, '2': 'DIF_%s_N' % ch, '1': 'LINE_%s' % ch,
                 '5': 'DIF_%s_P' % ch, '6': 'DIF_%s_N' % ch, '7': 'LINE_%s' % ch}, unit=unit, ref=ref)
        R(au, '10k', x0, 40, 'DAC_%s_P' % ch, 'DIF_%s_P' % ch)
        R(au, '10k', x0, 85, 'DIF_%s_P' % ch, 'VCC_HALF')
        R(au, '10k', x0 + 12, 85, 'DAC_%s_N' % ch, 'DIF_%s_N' % ch)
        R(au, '10k', x0 + 55, 40, 'DIF_%s_N' % ch, 'LINE_%s' % ch)
        C(au, '470p', x0 + 55, 85, 'DIF_%s_N' % ch, 'LINE_%s' % ch)
    px = 400 if pair == 0 else 572
    au.part('Amplifier_Operational:OPA1678', 'OPA1678', px, 95 if pair == 0 else 95, {'8': '+5VA', '4': 'GND'}, unit=3, ref=ref)
    C(au, '100n', px - 12, 108, '+5VA', 'GND')
au.text(212, 109, 'Изходи 1–4 на кодека (±): предни ляв/десен, задни ляв/десен.\n'
        'Усилване 1, филтър около 30 kHz. LINE_* са спрямо 2,5 V:\n'
        'към усилвателя минават през кондензатор.', 1.5)
au.text(417, 113, 'Задните канали са отделни: фейдърът\n'
        'и еквалайзерът са в кодека/софтуера.', 1.5)

au.box(210, 125, 410, 280, 'Усилвател TDA7850 (4 × 50 W) и микрофон')
au.part('rt3:TDA7850', 'TDA7850', 300, 195,
        {'11': 'AMP_IN1', '12': 'AMP_IN2', '15': 'AMP_IN3', '14': 'AMP_IN4', '16': 'AMP_ACGND', '10': 'AMP_SVR',
         '13': 'GND', '4': 'TDA_STBY', '22': 'TDA_MUTE', '6': '+12V_PROT', '20': '+12V_PROT',
         '9': 'SPK_FL+', '7': 'SPK_FL-', '5': 'SPK_FR+', '3': 'SPK_FR-', '17': 'SPK_RL+', '19': 'SPK_RL-',
         '21': 'SPK_RR+', '23': 'SPK_RR-', '8': 'GND', '2': 'GND', '18': 'GND', '24': 'GND', '1': 'GND'},
        nc_ok=('25',))
for i, (src, dst) in enumerate([('LINE_FL', 'AMP_IN1'), ('LINE_FR', 'AMP_IN2'), ('LINE_RL', 'AMP_IN3'), ('LINE_RR', 'AMP_IN4')]):
    C(au, '470n', 222 + i * 10, 150, src, dst)
C(au, '470n', 265, 150, 'AMP_ACGND', 'GND')
CP(au, '47u', 277, 150, 'AMP_SVR', 'GND')
CP(au, '2200u 25V', 360, 140, '+12V_PROT', 'GND')
C(au, '100n', 375, 140, '+12V_PROT', 'GND')
R(au, '10k', 235, 205, '+5V', 'TDA_STBY')
au.part('Transistor_BJT:BC817', 'BC817', 250, 225, {'3': 'TDA_STBY', '1': 'STBY_B', '2': 'GND'}, ref_prefix='Q')
R(au, '4k7', 225, 235, 'AMP_STBY', 'STBY_B')
R(au, '47k', 270, 245, '+5V', 'TDA_MUTE')
C(au, '1u', 285, 232, 'TDA_MUTE', 'GND')
au.part('Transistor_BJT:BC817', 'BC817', 300, 260, {'3': 'TDA_MUTE', '1': 'MUTE_B', '2': 'GND'}, ref_prefix='Q')
R(au, '4k7', 255, 265, 'AMP_MUTE', 'MUTE_B')
au.part('Connector_Generic:Conn_01x08', 'говорители', 390, 200,
        {'1': 'SPK_FL+', '2': 'SPK_FL-', '3': 'SPK_FR+', '4': 'SPK_FR-', '5': 'SPK_RL+', '6': 'SPK_RL-',
         '7': 'SPK_RR+', '8': 'SPK_RR-'}, ref_prefix='J')
au.text(330, 235, 'GPIO5/6 на Pi са с издърпване нагоре при\n'
        'включване: транзисторите са отпушени и\n'
        'усилвателят е в STBY и MUTE, докато\n'
        'приложението не ги свали на 0 (без пукане).\n'
        'IN1–IN4: предни Л/Д, задни Л/Д, всеки\n'
        'от свой изход на кодека.\n'        'Захранване 12 V с дебел проводник; радиатор.', 1.5)

# microphone (on the same sheet, lower left of the amp box would be crowded: own small box)
au.box(10, 285, 205, 410, 'Микрофон: MAX9814 (оригиналният електретен микрофон)')
au.part('Amplifier_Audio:MAX9814', 'MAX9814', 100, 345,
        {'5': '+3V3', '2': '+3V3', '4': 'GND', '7': 'GND', '11': 'GND', '15': 'GND',
         '13': 'MICBIAS', '8': 'MIC_IN', '6': 'MIC_OUT', '1': 'MIC_CT', '3': 'MIC_CG', '12': 'MIC_BIASCAP',
         '10': '+3V3', '9': 'GND', '14': 'MICBIAS'})
R(au, '2k2', 40, 310, 'MICBIAS', 'MIC_P')
C(au, '1u', 40, 335, 'MIC_P', 'MIC_IN')
C(au, '470n', 40, 365, 'MIC_CT', 'GND')
C(au, '2u2', 52, 365, 'MIC_CG', 'GND')
C(au, '470n', 64, 365, 'MIC_BIASCAP', 'GND')
C(au, '100n', 150, 320, '+3V3', 'GND')
au.part('Connector_Generic:Conn_01x02', 'микрофон', 20, 335, {'1': 'MIC_P', '2': 'GND'}, ref_prefix='J')
au.text(110, 375, 'GAIN към 3,3 V = 40 dB, A/R на маса.\n'
        'TH към MICBIAS. Изходът (около 1,25 V) отива\n'
        'към вход 3 на кодека през кондензатор.', 1.5)

# fix: the paper of the audio sheet must fit y up to 410 mm
AUDIO_PAPER = 'A2'

# ================================================================ write

def write_all():
    for s in SHEETS:
        s.write()
    # audio sheet is taller
    p = os.path.join(OUT, au.fname)
    txt = open(p).read().replace('(paper "A3")', '(paper "%s")' % AUDIO_PAPER, 1)
    open(p, 'w').write(txt)
    # root sheet with one box per sheet
    items = []
    for i, s in enumerate(SHEETS):
        x, y = 20 + (i % 3) * 90, 40 + (i // 3) * 60
        items.append([S('sheet'), [S('at'), x, y], [S('size'), 70, 40], [S('fields_autoplaced')],
                      [S('stroke'), [S('width'), 0.1524], [S('type'), S('solid')]],
                      [S('fill'), [S('color'), 0, 0, 0, 0.0]], [S('uuid'), s.sheet_uuid],
                      [S('property'), 'Sheetname', s.name, [S('at'), x, y - 0.7, 0], font(1.27, [S('justify'), S('left'), S('bottom')])],
                      [S('property'), 'Sheetfile', s.fname, [S('at'), x, y + 40.6, 0], font(1.27, [S('justify'), S('left'), S('top')])],
                      [S('instances'), [S('project'), PROJECT, [S('path'), '/' + ROOT_UUID, [S('page'), str(s.page)]]]]])
    notes = [S('text'), 'Схема на свързване: RT3 заместител с Raspberry Pi Zero 2 W (тестова версия).\n'
             'Всеки извод е с етикет на мрежата; изводи с едно и също име са свързани.\n'
             'Генерира се с hardware/kicad/gen_schematic.py.\n„План“ = изводът е избран, софтуерът още не е написан.\n'
             'Изводите „?n“ на PCM3168A трябва да се попълнят от datasheet на TI преди платка.',
             [S('at'), 20, 145, 0], font(2, [S('justify'), S('left'), S('top')]), [S('uuid'), uid()]]
    doc = [S('kicad_sch'), [S('version'), 20230121], [S('generator'), S('eeschema')], [S('uuid'), ROOT_UUID],
           [S('paper'), 'A4'],
           [S('title_block'), [S('title'), 'RT3 заместител: схема на свързване'], [S('date'), DATE], [S('rev'), '0.1'],
            [S('company'), 'Citroën C5 II Break 2.0 HDi']],
           [S('lib_symbols')], *items, notes,
           [S('sheet_instances'), [S('path'), '/', [S('page'), '1']]]]
    with open(os.path.join(OUT, PROJECT + '.kicad_sch'), 'w') as f:
        f.write(dump(doc) + '\n')
    # custom symbol library, for editing in KiCad
    lib = [S('kicad_symbol_lib'), [S('version'), 20220914], [S('generator'), S('rt3_gen')], *CUSTOM.values()]
    with open(os.path.join(OUT, 'rt3.kicad_sym'), 'w') as f:
        f.write(dump(lib) + '\n')
    with open(os.path.join(OUT, 'sym-lib-table'), 'w') as f:
        f.write('(sym_lib_table\n  (version 7)\n  (lib (name "rt3")(type "KiCad")(uri "${KIPRJMOD}/rt3.kicad_sym")(options "")(descr "RT3 project parts"))\n)\n')
    pro = os.path.join(OUT, PROJECT + '.kicad_pro')
    if not os.path.exists(pro):
        with open(pro, 'w') as f:
            json.dump({'meta': {'filename': PROJECT + '.kicad_pro', 'version': 1},
                       'sheets': [[ROOT_UUID, 'Root']] + [[s.sheet_uuid, s.name] for s in SHEETS]}, f, indent=2)

if __name__ == '__main__':
    write_all()
    print('written:', ', '.join(s.fname for s in SHEETS), '+ rt3.kicad_sch')
