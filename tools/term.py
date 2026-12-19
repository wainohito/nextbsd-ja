#!/usr/bin/env python3
"""term.py WORD...: the Japanese the UI uses for each word (all dictionaries,
NextBSD's last), for keeping help books in step with the screens. With -b
FILE.xlp: every <b>...</b> in the file."""
import glob, json, re, sys, os
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N = here + '/ref/nextspace-j/Localization/Japanese/'
d = {}
for f in [N + x + '.json' for x in ['Extra', 'Apps', 'Terminal', 'TextEdit', 'DesktopKit', 'Preferences', 'Workspace', 'Common']] + \
        [here + '/dict/' + x + '.json' for x in ['NextBSD', 'libs-gui', 'loginwindow', 'NextBSD-theme', 'Dock', 'Installer', 'Workspace', 'Settings', 'MoreApps', 'TextEdit']]:
    if os.path.exists(f):
        d.update({k: v for k, v in json.load(open(f)).items() if not k.startswith('_')})
def look(w):
    for k in (w, w.rstrip('.…:'), w + '...', w + '…', w + ':'):
        if k in d: return d[k]
    return '?'
words = sys.argv[1:]
if words[:1] == ['-b']:
    words = sorted(set(re.sub(r'<[^>]+>', '', m) for f in words[1:] for m in re.findall(r'<b>(.*?)</b>', open(f).read(), re.S)))
for w in words:
    print(f'{w} => {look(w)}')
