#!/usr/bin/env python3
"""Make a regular-file-only SD card layout with an optional self-test App."""
import json
import sys
import zipfile
from pathlib import Path
pkg,out=map(Path,sys.argv[1:3])
root=Path(__file__).resolve().parents[1]
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
 for p in sorted(pkg.rglob('*')):
  if p.relative_to(pkg).parts[0]=='data':continue
  if p.is_symlink():raise SystemExit('Package must not require symlinks: '+str(p))
  if p.is_file():z.write(p,'App/phoneME/'+p.relative_to(pkg).as_posix())
 for name in ('games','userdata','data'):z.writestr('App/phoneME/'+name+'/',b'')
 z.writestr('App/phoneME-Test/config.json',json.dumps({'label':'phoneME 自检','icon':'icon.png','launch':'launch.sh','description':'输出 phoneME/self-test.log'},ensure_ascii=False,indent=2)+'\n')
 z.write(root/'port/mini-self-test.sh','App/phoneME-Test/launch.sh')
 z.write(root/'port/icon.png','App/phoneME-Test/icon.png')
 print('SD card ZIP:',out)
