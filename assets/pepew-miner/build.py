from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parent
(root/'png').mkdir(exist_ok=True)
im=Image.open(root/'source/pepew-miner-original.png').convert('RGBA')
l,t,r,b=im.getchannel('A').point(lambda x:255 if x>16 else 0).getbbox()
im=im.crop((max(0,l-12),max(0,t-12),min(im.width,r+12),min(im.height,b+12)))
for n in [16,20,24,32,40,48,64,96,128,192,256,512]:
    canvas=Image.new('RGBA',(n,n)); logo=im.copy(); logo.thumbnail((max(1,round(n*.94)),max(1,round(n*.94))),Image.Resampling.LANCZOS)
    canvas.alpha_composite(logo,((n-logo.width)//2,(n-logo.height)//2)); canvas.save(root/f'png/pepew-miner-{n}.png',optimize=True)
