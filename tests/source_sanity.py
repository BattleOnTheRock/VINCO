#!/usr/bin/env python3
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
files = [root/'menu/menu.cpp', root/'hook/input.cpp', root/'hook/overlay.cpp']

def strip_cpp(s: str) -> str:
    # Lightweight lexer for comments and quoted literals, sufficient for delimiter balance.
    out=[]; i=0; state='code'
    while i < len(s):
        c=s[i]; n=s[i+1] if i+1 < len(s) else ''
        if state=='code':
            if c=='/' and n=='/': state='line'; out.extend('  '); i+=2; continue
            if c=='/' and n=='*': state='block'; out.extend('  '); i+=2; continue
            if c=='"': state='string'; out.append(' '); i+=1; continue
            if c=="'": state='char'; out.append(' '); i+=1; continue
            out.append(c); i+=1; continue
        if state=='line':
            if c=='\n': state='code'; out.append('\n')
            else: out.append(' ')
            i+=1; continue
        if state=='block':
            if c=='*' and n=='/': state='code'; out.extend('  '); i+=2
            else: out.append('\n' if c=='\n' else ' '); i+=1
            continue
        if state in ('string','char'):
            if c=='\\': out.append(' '); i+=1
            elif (state=='string' and c=='"') or (state=='char' and c=="'"):
                state='code'; out.append(' '); i+=1
            else: out.append('\n' if c=='\n' else ' '); i+=1
    assert state in ('code','line'), f'unterminated comment/string in {files}'
    return ''.join(out)

for f in files:
    text=strip_cpp(f.read_text(encoding='utf-8'))
    for left,right in [('(',')'),('{','}'),('[',']')]:
        depth=0
        for ch in text:
            if ch==left: depth+=1
            elif ch==right: depth-=1
            assert depth>=0, f'{f.name}: extra {right}'
        assert depth==0, f'{f.name}: unbalanced {left}{right}: {depth}'

# Whose finding a fact is stands in the credits, not in the code of the hook: no address or licence of another project there.
# The lists our generator makes carry the credit of their data at their head.
made = {'native_table.inc', 'natives.h'}
code = [f for d in ('hook', 'sdk/vinco') for f in sorted((root/d).glob('*')) if f.suffix in ('.cpp', '.h', '.inc')]
for f in code:
    text = f.read_text(encoding='utf-8')
    if f.name in made and 'tools/native_lists.py' in text[:400]: continue
    hit = re.search(r'\b[AL]?GPL|github|no code taken|https?://', text, re.I)
    assert not hit, f'{f.name}: line {text[:hit.start()].count(chr(10)) + 1} names a source or its licence ({hit.group()}): that belongs in the credits'

# The same for these files of the menu, and there none of the projects of the credits by its name either.
credits = (root/'CREDITS.md').read_text(encoding='utf-8')
projects = {p.split('/')[-1].strip() for p in re.findall(r'\[([^\]]+)\]\(https://github\.com/', credits)} - {'VODKA', 'issue'}  # the layer the menu runs in, and a plain word
assert len(projects) >= 5, 'the credits name no projects'
named = re.compile(r'\b(?:' + '|'.join(map(re.escape, sorted(projects))) + r')\b|\(MIT|github|https?://', re.I)
for name in ('wallet_inventory.h', 'game_bridge_core.h', 'row_keys.inc', 'lua_page.inc', 'foot_gravity.inc', 'kept_file.h', 'widget_file.h', 'worn_place.h', 'studio_view.h'):
    text = (root/'menu'/name).read_text(encoding='utf-8')
    hit = named.search(text)
    assert not hit, f'{name}: line {text[:hit.start()].count(chr(10)) + 1} names another project ({hit.group()}): that belongs in the credits'

# No accidental full-screen per-frame library filtering call remains in draw.
menu=(root/'menu/menu.cpp').read_text(encoding='utf-8')
draw=menu[menu.index('void draw() {'):menu.index('void drawHud() {')]
assert 'filteredLibraryIndices(' not in draw or 'drawLibraryPage(' in draw
assert 'refreshCatalogPages(' not in draw

# Every program that is built is a test, or something in tools/ or tests/ uses it: nothing is built for nobody. A test may also be given it
# in the lists themselves: as an argument, $<TARGET_FILE:name>, or to link with, LIBS name.
def for_nobody(lists, users):
    found = [(f, name, rest) for f, text in lists.items() for name, rest in re.findall(r'^[ \t]*(?:\w+_)?test\((\w+)([^)]*)\)', re.sub(r'#.*', '', text), re.M)]
    for f, name, rest in found:
        if not re.search(r'\b(?:NOT_A_TEST|SHARED)\b', rest) or re.search(rf'\b{name}\b', users): continue
        if not any(other != name and re.search(rf'\$<TARGET_FILE:{name}>|\bLIBS\b[^)]*(?<![\w:]){name}\b(?!>)', given) for _, other, given in found):
            yield f, name

trial = {'x': 'vinco_test(a SHARED SOURCES a.cpp)\nvinco_test(b SHARED SOURCES b.cpp LIBS c)\nvinco_test(c SHARED SOURCES c.cpp)\nvinco_test(d NOT_A_TEST SOURCES d.cpp)\n'
              'x_test(e SHARED SOURCES e.cpp)  # vinco_test(t ARGS $<TARGET_FILE:e>)\nvinco_test(t SOURCES t.cpp\n  ARGS $<TARGET_FILE:a>)\nset_target_properties(e OUTPUT_NAME e)'}
assert [n for _, n in for_nobody(trial, 'run b')] == ['d', 'e'] and [n for _, n in for_nobody(trial, '')] == ['b', 'd', 'e'], 'the search for programs nobody uses is wrong itself'

lists = {f: f.read_text(encoding='utf-8') for f in [root/'CMakeLists.txt', *sorted((root/'tests/cmake').glob('*.cmake'))]}
users = '\n'.join(f.read_text(encoding='utf-8') for d in ('tools', 'tests') for f in sorted((root/d).iterdir()) if f.suffix in ('.py', '.ps1', '.cpp'))
for f, text in lists.items():
    # lua: the plain interpreter that runs tests/*.lua; a part built alone with its tests makes its own (R7.cmake)
    assert set(re.findall(r'add_executable\((\S+)', text)) <= {'${program}', 'lua'}, f'{f.name}: a program without vinco_test'
for f, name in for_nobody(lists, users): raise AssertionError(f'{f.name}: {name} is no test, and nobody uses it')
# ... and the other way round: every test program in tests/ is built, or CMakeLists.txt names it among those that are not any more.
for f in sorted((root/'tests').glob('*.cpp')):
    text = f.read_text(encoding='utf-8')
    if re.search(r'^(?:int|void)\s+w?main\s*\(', text, re.M):
        assert re.search(rf'\b{f.stem}\b', '\n'.join(lists.values())), f'tests/{f.name}: no build file knows this test'

# The game's hash of a name stands once, in menu/text_core.h: nobody writes its last steps a second time.
for f in sorted(p for d in ('menu', 'studio/src') for p in (root/d).rglob('*') if p.suffix in ('.cpp', '.h', '.inc')):
    if f != root/'menu/text_core.h':
        assert not re.search(r'\^=?\s*\(?\w+\s*>>\s*11\b', f.read_text(encoding='utf-8')), f'{f.name}: a second hash of names, use textcore::nameHash'

# A folder of ours may come as \\?\C:\... (menu/folders.h: long paths). Behind that Windows does not turn '/' into '\' and finds
# nothing, so a name with '/' is only put behind a folder by vhfolders::inside.
folder = r'(?:Folder\(\)|\bg_thumbDirectory|\blogDirectory|\.string\(\)|\bdir|(?:menuFile|besideMenu)\([^()]*\))'
for f in sorted(p for p in (root/'menu').rglob('*') if p.suffix in ('.cpp', '.h', '.inc')):
    for n, line in enumerate(f.read_text(encoding='utf-8').splitlines(), 1):
        assert not re.search(folder + r'\s*[/+]\s*(?:std::string\(|std::filesystem::path\()?L?"[^"]*/', line), f'{f.name}:{n}: a name with / behind a folder'
        assert not re.search(r'/\s*(?:\w+::)*PageFile\(', line), f'{f.name}:{n}: a picture page without vhfolders::inside'
# Such a folder may also have letters that the code page of Windows does not know (a Russian name on a German Windows). path::string()
# throws then, and nobody catches it before the script of the menu ends: a path is passed on as a path, or as text with u8string().
for f in sorted(p for d in ('menu', 'hook', 'studio/src') for p in (root/d).rglob('*') if p.suffix in ('.cpp', '.h', '.inc')):
    for n, line in enumerate(f.read_text(encoding='utf-8').splitlines(), 1):
        assert not re.search(r'\.(?:generic_)?string\(\)', line), f'{f.name}:{n}: a path as narrow text throws in folders with other letters'
# Whoever keeps the pad from the game has to understand it: until 2026-12-31 a question and the phone swallowed every button and knew none.
for name in ('notes.inc', 'phone.inc', 'screens.inc'):
    text = (root/'menu'/name).read_text(encoding='utf-8')
    keys = text[text.index('bool onKey(int vk'):]
    assert 'VH_BLOCK_PAD_NAV' in text and ('padAsKey(' in keys[:keys.index('\n}\n')] or 'case VK_GAMEPAD_B' in text), f'{name}: it takes the pad from the game and knows none of its buttons'
print('source_sanity PASS: balanced C++ delimiters, cached catalog rendering, every program has its use, every test is built, no / behind a folder, no path as narrow text')
