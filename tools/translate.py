#!/usr/bin/env python3
"""Write LANG.lproj/Localizable.strings from English.lproj/Localizable.strings
and translation dictionaries: JSON files ({"English": "translation"}, keys
starting with "_" ignored -- nextspace-j's format) or TSV (English<TAB>
translation), merged left to right so later ones win. Keys with no
translation stay English and are listed.
usage: translate.py ENGLISH.strings OUT.strings DICT [DICT...]"""
import json, re, sys

def load(path):
    if path.endswith('.json'):
        d = json.load(open(path, encoding='utf-8'))
        return {k: v for k, v in d.items() if not k.startswith('_') and isinstance(v, str)}
    d = {}
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if line and not line.startswith('#'):
            k, v = line.split('\t', 1)
            d[k] = v
    return d

def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n').replace('\r', '\\r')

def unesc(s):
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 't': '\t', 'r': '\r'}.get(m.group(1), m.group(1)), s)

eng, out, dicts = sys.argv[1], sys.argv[2], sys.argv[3:]
tr = {}
for p in dicts:
    tr.update(load(p))
text = open(eng, encoding='utf-8').read()
norm = {}
for k, v in tr.items():
    norm.setdefault(k.replace('\u2026', '...').strip(), v)
def lookup(key):
    """The key's translation; failing that, one for its spelling with "..."
    for "…", or for it without a trailing ":" / "..." (put back after)."""
    if key in tr:
        return tr[key]
    k = key.replace('\u2026', '...')
    if k in norm:
        return norm[k]
    for tail in (':', '...'):
        if k.endswith(tail) and k[:-len(tail)] in norm:
            return norm[k[:-len(tail)]] + tail
    return None
missing, done = [], 0
def sub(m):
    global done
    key = unesc(m.group(2))
    if lookup(key) is not None:
        tr[key] = lookup(key)
        done += 1
        return '%s"%s" = "%s";' % (m.group(1) or '', m.group(2), esc(tr[key]))
    missing.append(key)
    return m.group(0)
res = re.sub(r'^(/\*.*?\*/\n)?"((?:[^"\\]|\\.)*)" = "(?:[^"\\]|\\.)*";', sub, text, flags=re.M | re.S)
open(out, 'w', encoding='utf-8').write(res)
for k in missing:
    print('untranslated: ' + k, file=sys.stderr)
print('%s: %d translated, %d missing' % (out, done, len(missing)))
