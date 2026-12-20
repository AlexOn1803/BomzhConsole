import sys, glob
from PIL import Image
d = sys.argv[1]; files = sys.argv[2:] or sorted(glob.glob(d + '/shot_*.ppm'))
ims = [Image.open(f if '/' in f else d + '/' + f) for f in files]
W = sum(i.width for i in ims) + 10 * len(ims); H = max(i.height for i in ims)
c = Image.new('RGB', (W, H), (40, 40, 40)); x = 0
for i in ims: c.paste(i, (x, 0)); x += i.width + 10
c.save(d + '/strip.png')
