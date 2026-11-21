#!/usr/bin/env python3
"""Copy the Mini SDK's dependency closure as regular, FAT-compatible files."""
import hashlib
import re
import shutil
import subprocess
import sys
from pathlib import Path
sysroot,pkg,libdir=map(Path,sys.argv[1:4])
sysroot=sysroot.resolve()
lib=pkg/'lib';lib.mkdir(exist_ok=True)
readelf,strip=sys.argv[4:6]
# Keep the board's SDL2, glibc and loader. Package the launcher's SDL add-ons.
system={'libSDL2-2.0.so.0','libc.so.6','libm.so.6','libdl.so.2','libpthread.so.0','librt.so.1','libresolv.so.2','libutil.so.1','ld-linux-armhf.so.3'}
search=[libdir,sysroot/'usr/lib',sysroot/'lib']
seen=set();manifest=[]
def find_library(name):
 for directory in search:
  exact=directory/name
  if exact.is_file():return exact.resolve()
  versions=[path for path in directory.glob(name+'.*') if path.is_file()]
  if len(versions)==1:return versions[0].resolve()
  if versions:raise SystemExit(f'Provide {name} or a single version in {directory}')
 raise SystemExit('Missing Mini dependency: '+name)

def record(dest, source):
 try:
  origin=source.relative_to(sysroot)
 except ValueError:
  origin=source
 manifest.append(f'{dest.relative_to(lib).as_posix()}  {hashlib.sha256(dest.read_bytes()).hexdigest()}  {origin}')

def copy(name):
 if name in system or name in seen:return
 seen.add(name)
 source=find_library(name)
 dest=lib/name;shutil.copyfile(source,dest)
 subprocess.run([strip,'--strip-unneeded',str(dest)],check=True)
 record(dest, source)
 scan(dest)
def scan(path):
 output=subprocess.check_output([readelf,'-d',str(path)],text=True)
 for name in re.findall(r'\(NEEDED\).*?\[([^\]]+)\]',output):copy(name)
for name in ('libSDL2_ttf-2.0.so.0','libSDL2_image-2.0.so.0','libz.so.1'):
 copy(name)
(pkg/'legal/MINI-SDK-LIBRARIES.txt').write_text('Runtime libraries from the user-provided Miyoo Mini SDK.\nSHA256 values apply to the stripped packaged files.\n\n'+'\n'.join(sorted(manifest))+'\n')
for binary in (pkg/'bin').iterdir():
 if binary.is_file():subprocess.run([strip,'--strip-unneeded',str(binary)],check=True)
print('Mini SDK libraries:',len(manifest))
