#!/usr/bin/env python3
"""Wrap the literals find-ui-strings.py listed (its output, possibly
edited: delete the lines to leave alone, or list them in a skip file)
in NSLocalizedString(@"...", nil), or MACRO(@"...") with -m MACRO (for
bundles, whose strings are not in the main bundle). A literal that is
part of a run of adjacent literals ("a" "b", the compiler joins them) is
wrapped with its whole run. Only "code" rows are wrapped; "static" rows
are reported. A run already inside a localizing call is left.
usage: wrap-strings.py [-m MACRO] [-s SKIP] LIST.tsv
SKIP: one entry a line, FILE:LINE or "literal" (with its quotes), # comments.
"""
import re, sys
from collections import defaultdict

args = sys.argv[1:]
macro, skip = None, set()
while args and args[0] in ('-m', '-s'):
    if args[0] == '-m':
        macro = args[1]
    else:
        for l in open(args[1], encoding='utf-8'):
            l = l.split('\t#')[0].rstrip('\n')
            if l.strip() and not l.startswith('#'):
                skip.add(l.strip())
    args = args[2:]

rows = defaultdict(list)
for line in open(args[0], encoding='utf-8'):
    if not line.strip() or line.startswith('#'):
        continue
    where, kind, lit = line.rstrip('\n').split('\t')[:3]
    f, n = where.rsplit(':', 1)
    if where in skip or lit in skip or ('%s:%s' % (f.rsplit('/', 1)[-1], n)) in skip:
        continue
    if kind != 'code':
        print('skipped (static): %s %s' % (where, lit), file=sys.stderr)
        continue
    rows[f].append((int(n), lit[1:-1]))

LIT = r'@"(?:[^"\\\n]|\\.)*"'
# A second copy of a literal on the same line may be a key or value
# (title:@"Desktop" value:@"Desktop"): the finder's rule decides each.
import importlib.util, os
_spec = importlib.util.spec_from_file_location('finder', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'find-ui-strings.py'))
_finder = importlib.util.module_from_spec(_spec)
_argv, sys.argv = sys.argv, [sys.argv[0]]
_spec.loader.exec_module(_finder)
sys.argv = _argv
NOT_UI_BEFORE = _finder.NOT_UI_BEFORE
# Literals after the first may be plain C strings: @"a" "b" is one string.
RUN_AFTER = re.compile(r'(\s*@?"(?:[^"\\\n]|\\.)*")*')
names = r'NSLocalizedString\w*|_|__' + ('|' + re.escape(macro) if macro else '')
LOCALIZED = re.compile(r'(' + names + r')\s*\(\s*$')
total = 0
for f, items in rows.items():
    text = open(f, encoding='utf-8').read()
    starts = [0]
    for m in re.finditer('\n', text):
        starts.append(m.end())
    spans = set()
    for n, s in items:
        lo, hi = starts[n - 1], starts[n] if n < len(starts) else len(text)
        lit = '@"%s"' % s
        found = False
        for m in re.finditer(re.escape(lit), text[lo:hi]):
            a = lo + m.start()
            if NOT_UI_BEFORE.search(text[max(lo - 300, 0):a].replace('\n', ' ')):
                found = True
                continue
            # Back up over literals right before this one.
            while True:
                pm = re.search(r'(' + LIT + r')\s*$', text[max(0, a - 2000):a])
                if not pm:
                    break
                a = a - (len(text[max(0, a - 2000):a]) - pm.start())
            b = lo + m.end()
            b += RUN_AFTER.match(text, b).end() - b
            found = True
            if LOCALIZED.search(text[max(0, a - 200):a]):
                continue
            spans.add((a, b))
        if not found:
            print('not found: %s:%d %s' % (f, n, lit), file=sys.stderr)
    for a, b in sorted(spans, reverse=True):
        run = text[a:b]
        text = text[:a] + ('%s(%s)' % (macro, run) if macro else 'NSLocalizedString(%s, nil)' % run) + text[b:]
        total += 1
    open(f, 'w', encoding='utf-8').write(text)
print('wrapped %d' % total)
