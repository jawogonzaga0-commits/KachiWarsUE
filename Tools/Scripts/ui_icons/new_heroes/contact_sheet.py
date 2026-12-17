import sys
from PIL import Image
base=sys.argv[1];out=sys.argv[2];ids=sys.argv[3].split(',');cell=int(sys.argv[4]);small=len(sys.argv)>5
from pathlib import Path
w=6*cell+ (6*52+10 if small else 0)
im=Image.new('RGB',(w,len(ids)*cell),(20,22,30))
for r,i in enumerate(ids):
  for c,s in enumerate('qwedrf'):
    p=Path(base)/f'T_Skill_{i}_{s}.png'
    if not p.exists():continue
    a=Image.open(p).convert('RGBA');bg=Image.new('RGBA',a.size,(20,22,30,255));bg.alpha_composite(a);a=bg.convert('RGB')
    im.paste(a.resize((cell-4,cell-4),Image.LANCZOS),(c*cell+2,r*cell+2))
    if small: im.paste(a.resize((48,48),Image.LANCZOS),(6*cell+10+c*52,r*cell+cell//2-24))
im.save(out)
