#!/usr/bin/env python3
"""Copy default.xex and the game data to the console over FTP, then check sizes.

Usage: XBOX_HOST=<ip> XBOX_USER=<user> XBOX_PASS=<password> XBOX_DIR=<folder on the console>
       port/xbox360/deploy.py [log|new]
XBOX_RUN: the game folder to copy, ../game/run by default.
Only missing files and files of another size are sent; default.xex is always sent. "deploy.py log" prints default.log;
"deploy.py new" creates the folder if the console lacks it.
"""
import ftplib, os, sys

repo = os.path.dirname(os.path.abspath(__file__)) + '/../..'
run = os.environ.get('XBOX_RUN', repo + '/../game/run')
missing = [v for v in ('XBOX_HOST', 'XBOX_USER', 'XBOX_PASS', 'XBOX_DIR') if not os.environ.get(v)]
if missing:
    sys.exit('set ' + ', '.join(missing) + ' (see the top of this script)')
base = os.environ['XBOX_DIR'].rstrip('/')
ftp = ftplib.FTP(os.environ['XBOX_HOST'], os.environ['XBOX_USER'], os.environ['XBOX_PASS'], timeout=30)

if sys.argv[1:] == ['log']:
    ftp.cwd(base)
    ftp.retrbinary('RETR default.log', sys.stdout.buffer.write)
    sys.exit()

if 'new' not in sys.argv[1:]:
    try:
        ftp.cwd(base)
    except ftplib.error_perm:
        sys.exit(f'no {base} on the console: check XBOX_DIR, or "deploy.py new" to create it')

local = {}
for d, _, files in os.walk(run):
    for f in files:
        if not f.endswith('.log'):
            path = os.path.join(d, f)
            local[os.path.relpath(path, run)] = path
local['default.xex'] = repo + '/build-xbox360/default.xex'

def remote_sizes():
    sizes = {}
    for d in {os.path.dirname(p) for p in local}:
        lines = []
        try:
            ftp.cwd(base + ('/' + d if d else ''))
        except ftplib.error_perm:
            continue
        ftp.retrlines('LIST', lines.append)
        for line in lines:
            if not line.startswith('d'):
                field = line.split(None, 8)
                sizes[os.path.join(d, field[8])] = int(field[4])
    return sizes

def wrong():
    sizes = remote_sizes()
    return [p for p, src in local.items() if sizes.get(p) != os.path.getsize(src)]

def enter(folder):
    ftp.cwd('/')
    for part in (base + '/' + folder).split('/'):
        if not part:
            continue
        try:
            ftp.cwd(part)
        except ftplib.error_perm:
            ftp.mkd(part)
            ftp.cwd(part)

todo = sorted(set(wrong()) | {'default.xex'})
for p in todo:
    enter(os.path.dirname(p))
    with open(local[p], 'rb') as f:
        ftp.storbinary('STOR ' + os.path.basename(p), f)
left = wrong()
print(f'sent {len(todo)} of {len(local)} files, missing or wrong size: {len(left)} {left[:10]}')
sys.exit(1 if left else 0)
