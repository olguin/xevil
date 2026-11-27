#!/usr/bin/env python3
"""Verify preserved archive hashes and every extracted regular file, read-only."""
from pathlib import Path
import hashlib
import json
import tarfile

root = Path(__file__).resolve().parent.parent
record = json.loads((root / 'notes/PROVENANCE.json').read_text())
for key in ('primary', 'xorg_comparison'):
    item = record[key]
    data = (root / 'original' / item['filename']).read_bytes()
    assert hashlib.sha256(data).hexdigest() == item['sha256'], item['filename']
count = 0
expected = set()
with tarfile.open(root / 'original' / record['primary']['filename']) as archive:
    for member in archive.getmembers():
        if member.isfile():
            expected.add(member.name)
            assert (root / 'original/source' / member.name).read_bytes() == archive.extractfile(member).read(), member.name
            count += 1
actual = {str(p.relative_to(root / 'original/source')) for p in (root / 'original/source').rglob('*') if p.is_file()}
assert actual == expected, 'Original tree has missing or extra files'
print(f'PASS both archive SHA-256 values; all {count} original files unchanged; no extra files')
