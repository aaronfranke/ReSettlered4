"""Checks the launcher's languages against the English one: every text of
runtime/launcher_en.c is there, none is extra, and each takes the same printf
arguments in the same order (a wrong one would crash the window).

    python tools/check_texts.py

Run it from the checkout; make runs it before it compiles the launcher."""
import glob
import re
import sys

ENTRY = re.compile(r'\[(T_\w+)\]\s*=\s*((?:"(?:[^"\\]|\\.)*"\s*)+)')
PIECE = re.compile(r'"((?:[^"\\]|\\.)*)"')
# %% takes no argument, so it may come and go with the wording
ARGUMENT = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[a-zA-Z]')


def texts(path):
    source = open(path, encoding='utf-8').read()
    return {key: ''.join(PIECE.findall(value)) for key, value in ENTRY.findall(source)}


def arguments(text):
    return ARGUMENT.findall(text.replace('%%', ''))


english = texts('runtime/launcher_en.c')
keys = re.findall(r'^\s*(T_\w+),', open('runtime/launcher.h', encoding='utf-8').read(), re.M)
problems = [f'runtime/launcher_en.c: {key} is missing' for key in keys if key not in english]

for path in sorted(glob.glob('runtime/launcher_??.c')):
    if path.endswith('launcher_en.c'):
        continue
    other = texts(path)
    for key, text in english.items():
        if key not in other:
            problems.append(f'{path}: {key} is missing')
        elif arguments(other[key]) != arguments(text):
            problems.append(f'{path}: {key} takes {arguments(other[key])}, English takes {arguments(text)}')
    problems += [f'{path}: {key} is not in launcher_en.c' for key in other if key not in english]

if problems:
    sys.exit('\n'.join(problems))
