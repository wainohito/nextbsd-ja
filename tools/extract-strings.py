#!/usr/bin/env python3
"""Collect NSLocalizedString (@"key", @"comment") from Objective-C sources
(adjacent string literals joined, as the compiler does) and write a
Localizable.strings: one entry per key, with its comments and where it
is used. With -m MACRO, also MACRO(@"key") (a bundle's own lookup).
usage: extract-strings.py [-m MACRO] OUT.strings FILE.m...
"""
import re, sys

LIT = r'@"(?:[^"\\]|\\.)*"'
# A run of adjacent literals, the later ones possibly plain C strings.
RUN = LIT + r'(?:\s*@?"(?:[^"\\]|\\.)*")*'
def call(names):
    return re.compile(r'(?:' + names + r')\s*\(\s*(' + RUN + r')(?:,\s*(' + RUN + r'|nil)\s*)?\)')
CALL = call('NSLocalizedString|NBMark')

def join(lits):
    return ''.join(m[m.index('"') + 1:-1] for m in re.findall(r'@?"(?:[^"\\]|\\.)*"', lits))

def main():
    global CALL
    args = sys.argv[1:]
    if args[:1] == ['-m']:
        CALL = call('NSLocalizedString|NBMark|' + re.escape(args[1]))
        args = args[2:]
    out, files = args[0], args[1:]
    entries = {}
    order = []
    for f in files:
        text = open(f, encoding='utf-8').read()
        for m in CALL.finditer(text):
            key = join(m.group(1))
            comment = '' if m.group(2) in (None, 'nil') else join(m.group(2))
            line = text.count('\n', 0, m.start()) + 1
            if key not in entries:
                entries[key] = {'comments': [], 'where': []}
                order.append(key)
            if comment and comment not in entries[key]['comments']:
                entries[key]['comments'].append(comment)
            entries[key]['where'].append('%s:%d' % (f, line))
    with open(out, 'w', encoding='utf-8') as o:
        for key in order:
            e = entries[key]
            note = '; '.join(e['comments'])
            o.write('/* %s%s */\n' % (note + ' — ' if note else '', ', '.join(e['where'])))
            o.write('"%s" = "%s";\n\n' % (key, key))
    print('%s: %d strings' % (out, len(order)))

main()
