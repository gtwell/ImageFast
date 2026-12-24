"""Search/filter and recycle integration checks in the test-owned process."""
from pathlib import Path
exec(Path('scripts/browser-smoke.py').read_text(encoding='utf-8').split('\ntry:\n')[0])
out=Path('test-output/search-ui');out.mkdir(parents=True,exist_ok=True)
p=None

def search(text):
    buffer=c.create_unicode_buffer(text)
    send(u.GetDlgItem(b,411),0x000c,0,c.cast(buffer,c.c_void_p).value)
    send(b,0x113,2)

def confirm_delete(accept):
    u.PostMessageW(gallery,0x100,0x2e,0)
    dialog=[None]
    expect(wait(lambda:(dialog.__setitem__(0,process_window(p,'#32770')) or dialog[0])),'delete confirmation appears')
    title=c.create_unicode_buffer(100);send(dialog[0],0x000d,100,c.cast(title,c.c_void_p).value)
    expect(title.value=='删除','delete confirmation uses the requested label')
    send(dialog[0],0x111,6 if accept else 7)

try:
    sample=root/'search-filter';sample.mkdir(parents=True,exist_ok=True)
    fixtures=[('假期_A1.png',(120,60)),('假期_A2.jpg',(60,120)),('假期_A3.jpeg',(60,60)),('Other.png',(50,80)),('Square.bmp',(40,40)),('Other.webp',(80,40))]
    for name,size in fixtures:Image.new('RGB',size,(40,130,190)).save(sample/name)
    (sample/'broken.png').write_bytes(b'broken')
    p,h=launch([]);b=child(h,'ImageFastBrowser');gallery=child(h,'ImageFastGallery')
    combo(402,1);combo(403,0)
    if send(gallery,0x8028,6):send(b,0x111,406)
    browse(sample);expect(send(gallery,0x8028,0)==7,'all supported files listed including corrupt file')
    def check_row(label):
        controls=[u.GetDlgItem(b,id) for id in (401,409,411,412,413,414)]
        rects=[]
        for control in controls:
            rect=w.RECT();u.GetWindowRect(control,c.byref(rect));rects.append(rect)
        bounds=w.RECT();u.GetWindowRect(b,c.byref(bounds))
        expect(all(rect.top==rects[0].top for rect in rects),'directory search and filters share a row '+label)
        expect(all(rects[i].right<=rects[i+1].left for i in range(5)) and rects[-1].right<=bounds.right,'compact row fits without overlap '+label)
        gallery_bounds=w.RECT();u.GetWindowRect(gallery,c.byref(gallery_bounds))
        expect(gallery_bounds.top-rects[0].bottom<20,'no separate search row consumes image space '+label)
        modes=[u.GetDlgItem(b,id) for id in (402,415,416)]
        expect(all(u.IsWindowVisible(button) for button in modes),'three mode buttons are visible '+label)
        for button in modes:
            classname=c.create_unicode_buffer(40);u.GetClassNameW(button,classname,40)
            expect(classname.value=='Button','view mode uses a button '+label)
        continuous=w.RECT();theme=w.RECT();u.GetWindowRect(u.GetDlgItem(b,410),c.byref(continuous));u.GetWindowRect(u.GetDlgItem(h,122),c.byref(theme))
        expect(continuous.right<=theme.left,'continuous folder toggle fits beside theme '+label)
    check_row('normal');capture(h,'compact-row-dark')
    original=w.RECT();u.GetWindowRect(h,c.byref(original));u.MoveWindow.argtypes=[w.HWND,c.c_int,c.c_int,c.c_int,c.c_int,w.BOOL]
    u.MoveWindow(h,original.left,original.top,960,650,True);check_row('narrow');capture(h,'compact-row-narrow')
    send(h,0x800b,2,144);check_row('150 percent DPI');capture(h,'compact-row-dpi150');send(h,0x800b,2,96)
    u.MoveWindow(h,original.left,original.top,original.right-original.left,original.bottom-original.top,True)
    search('假期_a');expect(wait(lambda:send(gallery,0x8028,0)==3),'Chinese and case insensitive filename search')
    combo(412,1);expect(send(gallery,0x8028,0)==2,'JPEG format includes jpg and jpeg extensions')
    combo(413,2);expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)==1),'combined search format and portrait filter')
    capture(h,'combined-filter-dark');command(h,122);capture(h,'combined-filter-light');command(h,122)
    send(b,0x111,414);expect(send(gallery,0x8028,0)==7,'clear restores all files')
    combo(413,1);expect(wait(lambda:send(gallery,0x8028,0)==2),'landscape filter excludes unknown dimensions')
    combo(413,3);expect(wait(lambda:send(gallery,0x8028,0)==2),'square filter')
    search('not-found');expect(send(gallery,0x8028,0)==0,'no matching search has empty results')
    capture(h,'empty-search');send(b,0x111,414)
    search('假期');expect(send(gallery,0x8028,0)==3,'search restores matching subset')
    pick(0);send(gallery,0x100,0x7a);expect(wait(lambda:query(h,0)==1 and query(h,18)==120),'filtered fullscreen opens first image')
    command(h,103);expect(wait(lambda:query(h,18)==60 and query(h,23)==2),'fullscreen navigation follows filtered order')
    send(h,0x100,0x1b);expect(send(gallery,0x8028,0)==3,'fullscreen exit retains search')
    combo(402,1);pick(0);pick(1,8);expect(send(gallery,0x8028,2)==2,'multiple filtered images selected')
    confirm_delete(False);expect(all((sample/name).exists() for name,_ in fixtures),'cancel leaves files intact')
    confirm_delete(True);expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)==1),'multi delete refreshes filtered list')
    expect(not (sample/'假期_A1.png').exists() and not (sample/'假期_A2.jpg').exists() and (sample/'Other.png').exists(),'only selected matching files recycled')
    send(b,0x111,414);expect(send(gallery,0x8028,0)==5,'clear after delete uses refreshed source list')
    # Single view deletes only the displayed image, even after a list multiselection.
    pick(0);pick(1,8);combo(402,2)
    confirm_delete(True);expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)==4),'single view delete removes exactly one file')
    combo(402,1);send(b,0x111,414);close(p,h);p=None
    print('PASS:',len(checks),'search/filter/delete checks')
finally:
    if p and p.poll() is None:p.terminate();p.wait(timeout=10)
    Path('test-output/search-results.json').write_text(json.dumps(checks,ensure_ascii=False,indent=2),encoding='utf-8')
