#!/usr/bin/env python3
"""Generate 256 Latin-1 glyphs from X.Org's 9x15 BDF, baseline ascent 12."""
from pathlib import Path
import re
import sys
source=Path(sys.argv[1]).read_text()
glyphs=[[0]*15 for _ in range(256)]
for block in source.split('STARTCHAR ')[1:]:
    encoding=int(re.search(r'^ENCODING (\d+)',block,re.M)[1])
    if encoding>=256:
        continue
    width,height,xoffset,yoffset=map(int,re.search(r'^BBX (\d+) (\d+) (-?\d+) (-?\d+)',block,re.M).groups())
    for row,value in enumerate(block.split('BITMAP\n')[1].split('ENDCHAR')[0].split()):
        y=12-yoffset-height+row
        if not 0<=y<15:
            continue
        bits=int(value,16)
        for column in range(width):
            x=xoffset+column
            if 0<=x<9 and bits&(1<<(len(value)*4-1-column)):
                glyphs[encoding][y]|=1<<x
out=Path(__file__).resolve().parents[1]/'assets/font9x15.inc'
out.write_text('// Generated from X.Org font-misc-misc 1.1.3 9x15.bdf; see FONT-LICENSE.txt.\n'+''.join('{'+','.join(hex(v) for v in row)+'},\n' for row in glyphs))
