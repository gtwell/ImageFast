"""Generate synthetic, redistributable fixtures. Requires Pillow; writes only test-output."""
from pathlib import Path
from PIL import Image, ImageDraw
import sys
root = Path(sys.argv[1] if len(sys.argv)>1 else 'test-output/fixtures')
root.mkdir(parents=True, exist_ok=True)
im = Image.new('RGB', (4000,3000), '#213653')
d = ImageDraw.Draw(im)
for y in range(0,3000,24):
    for x in range(0,4000,24):
        d.rectangle((x,y,x+23,y+23), fill=((x*7+y*3)%256,(x+y*5)%256,(x*3+y)%256))
im.save(str(root/'image1.jpg'), quality=92)
d.ellipse((1300,700,2600,2100), fill='#fbab4b')
im.save(str(root/'image2.jpg'), quality=92)
im.resize((900,675)).save(str(root/'sample.bmp'))
im.resize((1200,900)).save(str(root/'static.webp'), quality=85)
im.resize((2400,1800)).save(str(root/'large.png'))
alpha=Image.new('RGBA',(640,480),(0,0,0,0)); ad=ImageDraw.Draw(alpha)
ad.rectangle((40,40,400,300),fill=(220,80,40,120));ad.ellipse((250,150,620,450),fill=(60,150,240,255));alpha.save(str(root/'transparent.png'))
frames=[]
for n in range(8):
    f=Image.new('RGBA',(320,240),(20,30,50,255)); fd=ImageDraw.Draw(f);fd.rectangle((n*30,60,n*30+60,150), fill=(255,160,40,255));frames.append(f)
frames[0].save(str(root/'animated.gif'),save_all=True,append_images=frames[1:],duration=80,loop=0,disposal=2)
frames[0].save(str(root/'animated.webp'),save_all=True,append_images=frames[1:],duration=80,loop=0,lossless=True)
orient=Image.new('RGB',(100,60),'red');ImageDraw.Draw(orient).rectangle((0,0,49,29),fill='blue')
try:
    exif=Image.Exif();exif[274]=6;orient.save(str(root/'orientation6.jpg'),exif=exif)
except AttributeError:
    import struct
    exif=b'Exif\0\0II'+struct.pack('<HIH',42,8,1)+struct.pack('<HHI',274,3,1)+struct.pack('<H',6)+b'\0\0'+struct.pack('<I',0)
    orient.save(str(root/'orientation6.jpg'),exif=exif)
Image.new('RGB',(20000,64),'#6587c5').save(str(root/'wide.png'))
(root/'corrupt.png').write_bytes(b'not an image')
for folder,filename in [('folder-a','same.png'),('folder-b','same.png'),('中文目录','图片 2.png')]:
    dest=root/folder;dest.mkdir(exist_ok=True);alpha.save(str(dest/filename))
for side,color in [('paired-left','#315f91'),('paired-right','#8d513f')]:
    dest=root/side;dest.mkdir(exist_ok=True)
    for n in range(4):
        paired=Image.new('RGB',(720,480),color);pd=ImageDraw.Draw(paired)
        pd.rectangle((40+n*35,70,310+n*35,390),fill=(60+n*35,150,210-n*25));pd.text((24,20),side+' '+str(n+1),fill='white')
        paired.save(str(dest/('image%d.png'%(n+1))))
deep=Path('\\\\?\\'+str(root.resolve()))/'long-path' if sys.platform=='win32' else root/'long-path'
for i in range(6): deep=deep/('segment_'+str(i)+'_'+'x'*40)
deep.mkdir(parents=True,exist_ok=True);alpha.save(str(deep/'long.png'))
(root/'long-path.txt').write_text(str(deep/'long.png').replace('\\\\?\\',''),encoding='utf-8')
from PIL import ImageOps
import struct
for n in range(1,9):
    exif=b'Exif\0\0II'+struct.pack('<HIH',42,8,1)+struct.pack('<HHI',274,3,1)+struct.pack('<H',n)+b'\0\0'+struct.pack('<I',0)
    dest=root/('exif%d.jpg'%n);orient.save(str(dest),exif=exif)
    ImageOps.exif_transpose(Image.open(str(dest))).save(str(root/('exif%d-reference.png'%n)))
frames[0].save(str(root/'finite.gif'),save_all=True,append_images=frames[1:],duration=80,loop=1,disposal=[1]+[3]*7)
gif=Image.open(str(root/'finite.gif'))
for n in range(gif.n_frames):
    gif.seek(n);gif.convert('RGBA').save(str(root/('gif-frame%d.png'%n)))
transparent=Image.new('P',(100,80),0)
transparent.putpalette([0,0,0,255,100,30]+[0]*762)
ImageDraw.Draw(transparent).rectangle((25,20,75,60),fill=1)
transparent.save(str(root/'transparent.gif'),transparency=0,optimize=False)
print(str(root.resolve()))
