#!/usr/bin/env python3
"""List the string literals in Objective-C sources that look like text a
person reads (titles, labels, messages), skipping keys, paths, selectors,
font names, log lines and the like, and ones already localized.
Each line: FILE:LINE<TAB>KIND<TAB>"literal"<TAB>source line
KIND is "code" (inside a function: can be wrapped) or "static" (at file
scope, e.g. an initializer: has to be localized where it is used).
usage: find-ui-strings.py FILE.m...
"""
import re, sys

LIT = re.compile(r'@"((?:[^"\\\n]|\\.)*)"')
# What comes right before the literal and marks it as not for people.
NOT_UI_BEFORE = re.compile(
    r'(ForKey|forKey|Key|ofType|Application|FrameUsingName|AutosaveName|isEqualToString|isEqual|hasPrefix|hasSuffix|'
    r'PathComponent|PathExtension|pathForResource|NamedColor|imageNamed|'
    r'fontWithName|NSClassFromString|NSSelectorFromString|stringByAppendingPathComponent|'
    r'rangeOfString|containsString|setIdentifier|identifier|Identifier|RepresentedObject|Compare|compare|withExtension|'
    r'environment|setEnvironment|setLaunchPath|setExecutableURL|launchedTaskWithLaunchPath|'
    r'arguments|setArguments|URLWithString|fileURLWithPath|setAutosaveName|'
    r'setFrameAutosaveName|postNotificationName|addObserver.*name|name|'
    r'objectForInfoDictionaryKey|registerDefaults|predicateWithFormat|'
    r'componentsSeparatedByString|stringByReplacingOccurrencesOfString|'
    r'withString|setDateFormat|dateFormat|lw_font|font|colorNamed|'
    r'NSLog|NSDebugLog|NSWarnLog|printf|fprintf|NSAssert\w*|raise|'
    r'@selector|setDelimiter|lookUp|valueForKeyPath|value|'
    r'NSLocalizedString|NSLocalizedStringFromTable\w*|_)\s*[:(]\s*(@"(?:[^"\\]|\\.)*"\s*,\s*)*$')

def ui_like(s):
    bare = re.sub(r'%(\d+\$)?[-+ #0]*\d*(\.\d+)?(hh|h|ll|l|q|z|t|L)?[@dioxXucsSfFeEgGp%]', '', s)
    if not re.search(r'[A-Za-z]{2}', bare):
        return False
    if re.fullmatch(r'[a-z_][A-Za-z0-9_]*:([A-Za-z_][A-Za-z0-9_]*:)*', s):   # selectors
        return False
    if ' ' not in s and '_' in s:                      # identifiers, locales
        return False
    if re.fullmatch(r'[a-z]+(\.[a-z0-9]+)+', s, re.I) and ' ' not in s:   # bundle ids, file names
        return False
    if not re.search(r'[A-Za-z]{2}', s):
        return False
    if s.startswith(('/', '~', '.', '-', '#', 'http', 'file:', 'org.', 'com.', 'net.', 'NS', 'GS', 'XDG', 'LANG', 'LC_')) and ' ' not in s:
        return False
    if re.fullmatch(r'[a-z0-9_.:\-/]+', s):          # keys, commands, paths
        return False
    if re.fullmatch(r'[A-Za-z][A-Za-z0-9]*[A-Z][A-Za-z0-9]*', s) and ' ' not in s:
        return False                                  # camelCase identifiers
    if re.fullmatch(r'[A-Z0-9_]+', s):                # CONSTANTS
        return False
    if re.fullmatch(r'%[@dlusfi.0-9]*', s) or re.fullmatch(r'[\W\d%@lu]*', s):
        return False
    if re.search(r'\.(png|tiff|tif|jpg|plist|app|bundle|framework|nfont|so|conf|sh|desktop|json|xml|txt|strings|service)$', s):
        return False
    if re.match(r'(Inter|Helvetica|Monaco|DejaVu|Noto|Cantarell)\b', s) and len(s.split()) <= 2:
        return False
    return True

def strip_code(text):
    """Blank out comments (keep newlines and literal positions)."""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:j])); i = j
        elif text[i] == '"' or text[i] == "'":
            q = text[i]; j = i + 1
            while j < n and text[j] != q and text[j] != '\n':
                j += 2 if text[j] == '\\' else 1
            out.append(text[i:j + 1]); i = j + 1
        else:
            out.append(text[i]); i += 1
    return ''.join(out)

def depth_map(code):
    """Brace depth at each offset, plus whether the outermost brace there
    opens a function/method body (vs. an initializer or @interface)."""
    depth = [0] * (len(code) + 1)
    d = 0
    stack = []
    infunc = [False] * (len(code) + 1)
    in_str = False
    for i, c in enumerate(code):
        if c == '"' and (i == 0 or code[i - 1] != '\\'):
            in_str = not in_str
        if not in_str:
            if c == '{':
                before = code[max(0, i - 200):i].rstrip()
                is_init = before.endswith('=') or before.endswith('[]') or before.endswith(',') or before.endswith('{')
                stack.append(not is_init if not stack else stack[-1])
                d += 1
            elif c == '}':
                d = max(0, d - 1)
                if stack: stack.pop()
        depth[i] = d
        infunc[i] = bool(stack) and stack[0] if stack else False
    return depth, infunc

def scan(path):
    text = open(path, encoding='utf-8', errors='replace').read()
    code = strip_code(text)
    depth, infunc = depth_map(code)
    lines = text.split('\n')
    for m in LIT.finditer(code):
        s = m.group(1)
        if not ui_like(s):
            continue
        start = m.start()
        line_start = code.rfind('\n', 0, start) + 1
        before = code[max(line_start - 300, 0):start]
        before_line = code[line_start:start]
        if re.search(r'@"(?:[^"\\\n]|\\.)*"\s*$', before):
            continue                                  # tail of a run: its head is listed
        if NOT_UI_BEFORE.search(before.replace('\n', ' ')):
            continue
        if re.match(r'\s*#\s*(include|import|pragma|error|warning)', before_line):
            continue
        lineno = code.count('\n', 0, start) + 1
        is_define = re.match(r'\s*#\s*define', lines[lineno - 1]) is not None
        kind = 'code' if infunc[start] or is_define else 'static'
        yield '%s:%d\t%s\t"%s"\t%s' % (path, lineno, kind, s, lines[lineno - 1].strip())

for f in sys.argv[1:]:
    for row in scan(f):
        print(row)
