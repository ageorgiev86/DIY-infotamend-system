"""Tiny S-expression reader/writer for KiCad files."""
import re
TOK = re.compile(r'\s*(?:(\()|(\))|("(?:[^"\\]|\\.)*")|([^\s()"]+))')

class Sym(str):
    """An unquoted atom."""

class Raw(str):
    """A quoted string read from a file, kept with its escapes."""

def parse(text):
    stack, cur, pos = [], [], 0
    while True:
        m = TOK.match(text, pos)
        if not m or m.end() == pos:
            break
        pos = m.end()
        if m.group(1):
            stack.append(cur); cur = []
        elif m.group(2):
            done = cur; cur = stack.pop(); cur.append(done)
        elif m.group(3):
            cur.append(Raw(m.group(3)[1:-1]))
        else:
            cur.append(Sym(m.group(4)))
    return cur[0]

def dump(e, ind=0):
    if isinstance(e, list):
        inner = [dump(x, ind + 1) for x in e]
        flat = '(' + ' '.join(inner) + ')'
        if len(flat) < 100 and '\n' not in flat:
            return flat
        return '(' + inner[0] + ''.join('\n' + '  ' * (ind + 1) + s for s in inner[1:]) + ')'
    if isinstance(e, Sym):
        return str(e)
    if isinstance(e, (int, float)):
        return ('%.4f' % e).rstrip('0').rstrip('.') if isinstance(e, float) else str(e)
    if isinstance(e, Raw):
        return '"' + str(e) + '"'
    return '"' + str(e).replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'

def find(e, key):
    return [x for x in e if isinstance(x, list) and x and x[0] == key]
