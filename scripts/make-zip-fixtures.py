"""Generate ZIP reading fixtures without external compression tools."""
from pathlib import Path
import zipfile,struct,shutil
root=Path('test-output/fixtures');target=root/'zip-fixtures';target.mkdir(parents=True,exist_ok=True)
images=[('image2.jpg','image2.jpg'),('image10.jpg','image1.jpg'),('子目录/透明.png','transparent.png'),('子目录/静态.webp','static.webp'),('动画.gif','animated.gif'),('动画.webp','animated.webp'),('方向.jpg','orientation6.jpg')]
for name,compression in [('压缩图片.zip',zipfile.ZIP_DEFLATED),('stored.zip',zipfile.ZIP_STORED)]:
    with zipfile.ZipFile(target/name,'w',compression=compression) as archive:
        for member,source in images:archive.write(root/source,member)
        archive.writestr('说明.txt','not an image');archive.writestr('../unsafe.png',(root/'transparent.png').read_bytes());archive.writestr('/absolute.png',b'unsafe');archive.writestr('C:/absolute.png',b'unsafe');archive.writestr('empty/',b'')
with zipfile.ZipFile(target/'empty.zip','w') as archive:archive.writestr('readme.txt','empty')
with zipfile.ZipFile(target/'zip64.zip','w',compression=zipfile.ZIP_DEFLATED) as archive:
    with archive.open('zip64.png','w',force_zip64=True) as stream:stream.write((root/'transparent.png').read_bytes())
(target/'corrupt.zip').write_bytes(b'not a zip')
# CRC mismatch, encryption flag, and declared oversize entries exercise explicit errors.
for name in ['bad-crc.zip','encrypted.zip','oversize.zip','unsupported.zip']:
    with zipfile.ZipFile(target/name,'w',compression=zipfile.ZIP_STORED) as archive:archive.write(root/'transparent.png','test.png')
    data=bytearray((target/name).read_bytes());central=data.index(b'PK\x01\x02')
    if name=='bad-crc.zip':struct.pack_into('<I',data,central+16,0x12345678)
    if name=='encrypted.zip':struct.pack_into('<H',data,6,1);struct.pack_into('<H',data,central+8,1)
    if name=='oversize.zip':struct.pack_into('<I',data,22,512*1024*1024+1);struct.pack_into('<I',data,central+24,512*1024*1024+1)
    if name=='unsupported.zip':struct.pack_into('<H',data,8,99);struct.pack_into('<H',data,central+10,99)
    (target/name).write_bytes(data)
# An unflagged GBK filename, as emitted by older Chinese ZIP tools.
with zipfile.ZipFile(target/'legacy.zip','w') as archive:archive.writestr('aaaa.png',(root/'transparent.png').read_bytes())
data=(target/'legacy.zip').read_bytes().replace(b'aaaa.png','测试.png'.encode('gbk'));(target/'legacy.zip').write_bytes(data)
with zipfile.ZipFile(target/'层级.zip','w',compression=zipfile.ZIP_DEFLATED) as archive:
    archive.write(root/'transparent.png','one/two/image.png')
    archive.writestr('onlyempty/',b'')
    archive.writestr('one/no-images/readme.txt','folder without images')
# A directory with a .zip suffix must remain an ordinary directory.
ordinary=target/'ordinary.zip';ordinary.mkdir(exist_ok=True);shutil.copyfile(root/'transparent.png',ordinary/'normal.png')
print(target.resolve())
