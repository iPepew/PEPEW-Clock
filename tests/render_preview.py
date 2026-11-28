from PIL import Image
from pathlib import Path
root=Path(__file__).resolve().parent.parent
im=Image.open(root/'docs'/'preview_320x240.png')
assert im.size == (320,240)
im.resize((960,720),Image.Resampling.NEAREST).save(root/'docs'/'preview_x3.png')
print('PNG preview: 320x240; zoomed 960x720')