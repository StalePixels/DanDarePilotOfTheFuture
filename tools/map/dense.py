#!/usr/bin/env python3
"""Prints the listing of dis.py with one line for each run of instructions.

usage: dense.py FROM TO    addresses in hexadecimal
"""
import sys

from dis import ENTRIES, trace
from orig import MEM, START

low, high = (int(a, 16) for a in sys.argv[1:3])
code, callers, refs = trace([START] + ENTRIES)
line, end = '', None
for pc in sorted(p for p in code if low <= p < high):
    n, text = code[pc]
    if pc != end or pc in callers or len(line) > 130:
        if line:
            print(line)
        if end is not None and pc > end:
            print('   -- data %04x-%04x' % (end, pc - 1))
        mark = '<' + ','.join('%04x' % c for c in callers[pc][:4]) if pc in callers and any(abs(c - pc) > 100 for c in callers[pc]) else ''
        line = '%04x%s%s ' % (pc, ':' if pc in callers else ' ', mark)
    line += text.replace('ld ', '').replace('$', '') .replace(' ', ' ') + '; ' if text.startswith('ld ') else text.replace('$', '') + '; '
    end = pc + n
print(line)
