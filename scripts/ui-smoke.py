"""Isolated UI integration tests for ImageFast_test.exe. Controls only its own process."""
import ctypes as c
from ctypes import wintypes as w
import subprocess,time,sys,json
from pathlib import Path
from PIL import Image, ImageChops
u=c.WinDLL('user32',use_last_error=True);g=c.WinDLL('gdi32',use_last_error=True)
u.SendMessageW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM];u.SendMessageW.restype=w.LPARAM
u.PostMessageW.argtypes=[w.HWND,w.UINT,w.WPARAM,w.LPARAM]
u.GetDlgItem.argtypes=[w.HWND,c.c_int];u.GetDlgItem.restype=w.HWND
u.GetWindowThreadProcessId.argtypes=[w.HWND,c.POINTER(w.DWORD)]
u.ShowWindow.argtypes=[w.HWND,c.c_int];u.UpdateWindow.argtypes=[w.HWND]
u.GetWindowRect.argtypes=[w.HWND,c.POINTER(w.RECT)]
u.GetClassNameW.argtypes=[w.HWND,w.LPWSTR,c.c_int]
u.SetWindowTextW.argtypes=[w.HWND,w.LPCWSTR];u.SetWindowTextW.restype=w.BOOL
u.GetDC.argtypes=[w.HWND];u.GetDC.restype=w.HDC
g.CreateCompatibleDC.argtypes=[w.HDC];g.CreateCompatibleDC.restype=w.HDC
g.CreateCompatibleBitmap.argtypes=[w.HDC,c.c_int,c.c_int];g.CreateCompatibleBitmap.restype=w.HBITMAP
g.SelectObject.argtypes=[w.HDC,w.HGDIOBJ];g.SelectObject.restype=w.HGDIOBJ
g.DeleteObject.argtypes=[w.HGDIOBJ];g.DeleteDC.argtypes=[w.HDC]
u.PrintWindow.argtypes=[w.HWND,w.HDC,w.UINT];u.ReleaseDC.argtypes=[w.HWND,w.HDC]
class BMI(c.Structure):
    _fields_=[('size',w.DWORD),('width',w.LONG),('height',w.LONG),('planes',w.WORD),('bits',w.WORD),('compression',w.DWORD),('imageSize',w.DWORD),('x',w.LONG),('y',w.LONG),('used',w.DWORD),('important',w.DWORD)]
g.GetDIBits.argtypes=[w.HDC,w.HBITMAP,w.UINT,w.UINT,c.c_void_p,c.POINTER(BMI),w.UINT]
exe=Path(sys.argv[1] if len(sys.argv)>1 else 'build/ImageFast_test.exe').resolve()
root=Path(sys.argv[2] if len(sys.argv)>2 else 'test-output/fixtures').resolve()
out=Path('test-output/ui');out.mkdir(parents=True,exist_ok=True)
checks=[]
def expect(ok,label):
    checks.append({'test':label,'pass':bool(ok)})
    if not ok: raise AssertionError(label)
def wait(pred,timeout=12):
    end=time.monotonic()+timeout
    while time.monotonic()<end:
        if pred():return True
        time.sleep(.03)
    return False
def launch(names):
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    args=[str(n) if str(n).startswith('--') else str(root/n) for n in names]
    proc=subprocess.Popen([str(exe)]+args,startupinfo=startup)
    def find():
        found=[]
        @c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
        def cb(hwnd,_):
            pid=w.DWORD();u.GetWindowThreadProcessId(hwnd,c.byref(pid));buf=c.create_unicode_buffer(80);u.GetClassNameW(hwnd,buf,80)
            if pid.value==proc.pid and buf.value=='ImageFastWindow':found.append(hwnd)
            return True
        u.EnumWindows(cb,0)
        return found
    holder=[]
    def ready():
        windows=find()
        if len(windows)==1:holder[:]=windows;return True
        return False
    if not wait(ready):proc.terminate();raise RuntimeError('No test window')
    hwnd=holder[0]
    # Rendering and screenshots use this test-owned window without moving user focus.
    u.ShowWindow(hwnd,4);u.UpdateWindow(hwnd)
    return proc,hwnd
def send(h,msg,wp=0,lp=0):return u.SendMessageW(h,msg,wp,lp)
def query(h,field):return send(h,0x800a,field)
def command(h,id):send(h,0x111,id);u.UpdateWindow(h)
def close(proc,h):
    u.PostMessageW(h,0x10,0,0)
    try:proc.wait(timeout=8)
    except subprocess.TimeoutExpired:proc.terminate();raise
    expect(proc.returncode==0,'clean shutdown')
def process_window(proc,classname):
    found=[]
    @c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    def cb(hwnd,_):
        pid=w.DWORD();u.GetWindowThreadProcessId(hwnd,c.byref(pid));buf=c.create_unicode_buffer(80);u.GetClassNameW(hwnd,buf,80)
        if pid.value==proc.pid and buf.value==classname:found.append(hwnd)
        return True
    u.EnumWindows(cb,0)
    return found[0] if found else None
def child_window(parent,classname):
    found=[]
    @c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    def cb(hwnd,_):
        name=c.create_unicode_buffer(80);u.GetClassNameW(hwnd,name,80)
        if name.value==classname:found.append(hwnd)
        return True
    u.EnumChildWindows(parent,cb,0)
    return found[0] if found else None
def capture(h,name):
    u.UpdateWindow(h);time.sleep(.1)
    rect=w.RECT();u.GetWindowRect(h,c.byref(rect));width=rect.right-rect.left;height=rect.bottom-rect.top
    dc=u.GetDC(h);mem=g.CreateCompatibleDC(dc);bmp=g.CreateCompatibleBitmap(dc,width,height);old=g.SelectObject(mem,bmp)
    ok=u.PrintWindow(h,mem,2);g.SelectObject(mem,old);data=c.create_string_buffer(width*height*4);info=BMI(c.sizeof(BMI),width,-height,1,32,0,0,0,0,0,0)
    lines=g.GetDIBits(mem,bmp,0,height,data,c.byref(info),0);g.DeleteObject(bmp);g.DeleteDC(mem);u.ReleaseDC(h,dc)
    expect(ok and lines==height,'capture '+name)
    im=Image.frombuffer('RGB',(width,height),data.raw,'raw','BGRX',0,1);im.save(str(out/(name+'.png')));return im
try:
    p,h=launch([]);capture(h,'empty');close(p,h)
    p,h=launch(['image1.jpg']);expect(wait(lambda:query(h,0)==0 and query(h,25)==1 and query(h,33)==2),'ordinary single open uses browser single-view page');capture(h,'single-open-browser');close(p,h)
    p,h=launch(['--test-viewer','image1.jpg']);expect(wait(lambda:query(h,4)==1 and query(h,3)==0),'single image loaded');expect(query(h,26)==0,'empty comparison bar hidden in single viewer');expect(query(h,32)==0,'single-image context menu does not offer remove')
    capture(h,'single');expect(wait(lambda:query(h,17)>1),'background directory scan')
    image_index=query(h,23);send(h,0x20a,0xffc40000,(300<<16)|300);expect(query(h,23)==image_index,'precision wheel partial delta is accumulated')
    send(h,0x20a,0xffc40000,(300<<16)|300);expect(wait(lambda:query(h,23)==image_index+1 and query(h,3)==0),'wheel down opens next image');expect(query(h,25)==1 and query(h,27)==1,'directory tree remains visible and clipped during wheel navigation')
    send(h,0x20a,0x00780000,(300<<16)|300);expect(wait(lambda:query(h,23)==image_index and query(h,3)==0),'wheel up opens previous image');expect(query(h,25)==1,'directory tree remains after wheel navigation')
    before_scale=query(h,5);send(h,0x20a,0x00780008,(300<<16)|300);expect(query(h,23)==image_index and query(h,5)>before_scale,'Ctrl+wheel zooms without changing image')
    command(h,105);expect(wait(lambda:query(h,3)==0),'native resolution loaded');expect(query(h,5)==100000,'1:1 scale');command(h,106);expect(query(h,13)==90,'rotate 90');command(h,104)
    for i in range(15):command(h,103);command(h,102)
    expect(wait(lambda:query(h,4)==1 and query(h,3)==0),'rapid navigation keeps newest image')
    send(h,0x203,0,(300<<16)|500);expect(query(h,12)==1 and query(h,20)==1 and query(h,21)==0 and query(h,24)==0,'double-click enters full immersive canvas');expect(query(h,25)==0 and query(h,26)==0 and not u.IsWindowVisible(u.GetDlgItem(h,100)),'single fullscreen hides browser tray and toolbar');expect(query(h,34)>0,'single fullscreen keeps the image filename visible');capture(h,'single-fullscreen');send(h,0x203,0,(300<<16)|500);expect(query(h,12)==0 and query(h,20)==0 and query(h,25)==1,'double-click exits fullscreen and restores interface')
    send(h,0x800b,0);capture(h,'device-recreated');expect(query(h,4)==1,'device reset preserves image')
    send(h,0x800b,1);capture(h,'software');expect(query(h,9)==1,'software renderer')
    send(h,0x800b,2,144);capture(h,'dpi150');expect(query(h,16)==150,'150 percent layout')
    close(p,h)
    p,h=launch(['--test-viewer','image1.jpg']);expect(wait(lambda:query(h,4)==1),'single image for defensive remove');send(h,0x203,0,(300<<16)|500);expect(query(h,12)==1,'defensive remove test enters fullscreen');command(h,119);expect(wait(lambda:query(h,0)==0 and query(h,12)==0 and query(h,25)==1),'single remove exits fullscreen and returns to browser');close(p,h)
    p,h=launch(['folder-a/same.png','folder-b/same.png']);expect(wait(lambda:query(h,4)==3 and query(h,3)==0),'two-image comparison loaded');command(h,119);expect(wait(lambda:query(h,0)==0 and query(h,25)==1 and query(h,33)==2),'removing comparison down to one returns to browser single view');close(p,h)
    p,h=launch(['folder-a/same.png','folder-b/same.png','image1.jpg','static.webp']);expect(wait(lambda:query(h,4)==15 and query(h,3)==0),'four images across folders');expect(query(h,32)==1,'ordinary multi-image comparison offers remove');compare_scale=query(h,5);send(h,0x20a,0xff880000,(300<<16)|300);expect(query(h,5)==compare_scale,'plain wheel does not alter comparison');capture(h,'four-up')
    command(h,111);expect(query(h,7)==0,'independent views');command(h,111)
    command(h,109);expect(query(h,1)==1,'overlay mode');alpha=u.GetDlgItem(h,114)
    send(alpha,0x405,1,0);send(h,0x114,0,alpha);expect(query(h,10)==0,'alpha zero');capture(h,'overlay-zero')
    send(alpha,0x405,1,100);send(h,0x114,0,alpha);expect(query(h,10)==100,'alpha hundred');capture(h,'overlay-full')
    send(alpha,0x405,1,50);send(h,0x114,0,alpha)
    command(h,110);expect(query(h,1)==2,'flicker mode');interval=u.GetDlgItem(h,115);send(interval,0x405,1,100);send(h,0x114,0,interval);expect(query(h,11)==100,'100ms interval')
    before=query(h,15);expect(wait(lambda:query(h,15)!=before),'automatic alternation');command(h,116);before=query(h,15);time.sleep(.25);expect(query(h,15)==before,'pause alternation');command(h,117);expect(query(h,15)!=before,'manual alternation');capture(h,'flicker')
    count=query(h,0);command(h,103);expect(query(h,0)==count,'directory navigation disabled in compare');command(h,119);expect(query(h,0)==3,'remove selected');command(h,108);capture(h,'three-up');send(h,0x100,0x1b);expect(query(h,0)==3,'Esc returns to browser preserving comparison');close(p,h)
    p,h=launch(['paired-left','paired-right']);expect(wait(lambda:query(h,28)==1 and query(h,4)==3 and query(h,3)==0),'two-folder comparison loads and enters viewer');expect(query(h,12)==1 and query(h,29)==1 and u.IsWindowVisible(u.GetDlgItem(h,124)),'two-folder comparison starts fullscreen with linked navigation control');expect(query(h,32)==0,'two-folder context menu does not offer remove')
    send(h,0x20a,0xff880000,(300<<16)|300);expect(wait(lambda:query(h,30)==1 and query(h,31)==1),'wheel over either pane advances both folders when linked')
    command(h,124);expect(query(h,29)==0,'folder navigation link can be disabled')
    send(h,0x20a,0xff880000,(300<<16)|1500);expect(wait(lambda:query(h,30)==1 and query(h,31)==2),'wheel advances only hovered pane when unlinked')
    capture(h,'two-folder-independent');command(h,124);send(h,0x20a,0x00780000,(300<<16)|300);expect(wait(lambda:query(h,30)==0 and query(h,31)==1),'linked reverse wheel moves both folders together');close(p,h)
    p,h=launch([]);u.PostMessageW(h,0x111,123,0);prompt=[None];expect(wait(lambda:(prompt.__setitem__(0,process_window(p,'ImageFastFolderComparePrompt')) or prompt[0])),'manual folder comparison dialog opens');expect(bool(u.GetDlgItem(prompt[0],1001) and u.GetDlgItem(prompt[0],1002)),'manual comparison provides two path fields');capture(prompt[0],'folder-compare-input');left=c.create_unicode_buffer(str(root/'paired-left'));right=c.create_unicode_buffer(str(root/'paired-right'));send(u.GetDlgItem(prompt[0],1001),0x000c,0,c.cast(left,c.c_void_p).value);send(u.GetDlgItem(prompt[0],1002),0x000c,0,c.cast(right,c.c_void_p).value);u.PostMessageW(prompt[0],0x111,1,0);expect(wait(lambda:not u.IsWindow(prompt[0])),'typed folder paths are accepted');expect(wait(lambda:query(h,28)==1 and query(h,4)==3),'typed folder paths start comparison');close(p,h)
    for name in ['animated.gif','animated.webp']:
        p,h=launch(['--test-viewer',name]);expect(wait(lambda:query(h,4)==1),'animation loaded '+name);before=query(h,6);expect(wait(lambda:query(h,6)!=before),'animation advances '+name);send(h,0x100,0x20);time.sleep(.2);before=query(h,6);time.sleep(.3);expect(query(h,6)==before,'animation pauses '+name);close(p,h)
    p,h=launch(['animated.gif','animated.webp']);expect(wait(lambda:query(h,4)==3),'animation comparison loaded');time.sleep(.3);expect(query(h,6)==0,'comparison freezes first frame');close(p,h)
    p,h=launch(['--test-viewer','corrupt.png']);expect(wait(lambda:query(h,8)==1),'corrupt image error');capture(h,'error');close(p,h)
    p,h=launch(['--test-viewer','中文目录/图片 2.png']);expect(wait(lambda:query(h,4)==1),'unicode path');close(p,h)
    long_path=(root/'long-path.txt').read_text(encoding='utf-8');p,h=launch(['--test-viewer',long_path]);expect(wait(lambda:query(h,4)==1),'path longer than 260 characters');close(p,h)
    p,h=launch(['--test-viewer','finite.gif']);expect(wait(lambda:query(h,4)==1),'finite GIF loaded');time.sleep(1.8);before=query(h,6);time.sleep(.3);expect(before==7 and query(h,6)==7,'finite GIF stops on last frame');send(h,0x100,0x20);expect(wait(lambda:query(h,6)!=7),'finite GIF replays');close(p,h)
    managed=root/'fullscreen-management';managed.mkdir(exist_ok=True);target=managed/'delete-me.png';Image.new('RGB',(65,45),(70,130,190)).save(str(target))
    p,h=launch([str(target)]);expect(wait(lambda:query(h,25)==1 and query(h,33)==2),'managed image opens in browser single view');gallery=child_window(h,'ImageFastGallery');send(gallery,0x203,0,(300<<16)|500);expect(wait(lambda:query(h,12)==1),'managed image enters fullscreen');u.PostMessageW(h,0x100,0x2e,0);confirm=[None];expect(wait(lambda:(confirm.__setitem__(0,process_window(p,'#32770')) or confirm[0])),'fullscreen Delete asks before recycling');send(confirm[0],0x111,6,0);expect(wait(lambda:not target.exists() and query(h,12)==0 and query(h,25)==1 and query(h,0)==0),'deleting fullscreen image returns to browser without stale canvas');close(p,h)
finally:
    if 'p' in globals() and p.poll() is None:
        u.PostMessageW(h,0x10,0,0)
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.terminate()
    (out/'results.json').write_text(json.dumps(checks,ensure_ascii=False,indent=2),encoding='utf-8')
print('PASS: %d UI checks'%len(checks))
