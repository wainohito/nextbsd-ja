#!/usr/bin/env python3
"""Keys of ENGLISH.strings that no dictionary translates, one JSON string a
line (to write the app's dict/APP.json from). usage: missing.py ENGLISH.strings DICT..."""
import json, re, sys
sys.argv = [sys.argv[0], sys.argv[1], '/dev/null'] + sys.argv[2:]
tr = {}
src = open(__file__.replace('missing.py', 'translate.py')).read()
exec(src.split("eng, out, dicts")[0])
for p in sys.argv[3:]:
    tr.update(load(p))
exec('norm = {}' + src.split('norm = {}')[1].split('missing, done')[0])
text = open(sys.argv[1], encoding='utf-8').read()
for m in re.finditer(r'^"((?:[^"\\]|\\.)*)" = ', text, re.M):
    k = unesc(m.group(1))
    if lookup(k) is None:
        print(json.dumps(k, ensure_ascii=False))
