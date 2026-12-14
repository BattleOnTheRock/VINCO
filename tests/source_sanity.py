#!/usr/bin/env python3
from pathlib import Path
import re
root = Path(__file__).resolve().parents[1]
files = [root/'menu/menu.cpp', root/'src/input.cpp', root/'src/overlay.cpp', root/'tests/overlaytest.cpp']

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

overlaytest=(root/'tests/overlaytest.cpp').read_text(encoding='utf-8')
assert len(re.findall(r'\b(?:const\s+)?int\s+tex\s*=', overlaytest)) == 1
assert len(re.findall(r'\b(?:const\s+)?int\s+missing\s*=', overlaytest)) == 1
assert overlaytest.find('const int missing') < overlaytest.find('drawImage(')
assert 'g_building.size() >= 40' in overlaytest

# No accidental full-screen per-frame library filtering call remains in draw.
menu=(root/'menu/menu.cpp').read_text(encoding='utf-8')
draw=menu[menu.index('void draw() {'):menu.index('void drawHud() {')]
assert 'filteredLibraryIndices(' not in draw or 'drawLibraryPage(' in draw
assert 'refreshCatalogPages(' not in draw
print('source_sanity PASS: balanced C++ delimiters, overlaytest declarations, cached catalog rendering')
