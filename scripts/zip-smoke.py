"""Exercise ZIP browsing in the test-owned viewer, without extraction."""
from pathlib import Path
exec(Path('scripts/search-smoke.py').read_text(encoding='utf-8').split('\ntry:\n')[0])
import hashlib
out=Path('test-output/zip-ui');out.mkdir(parents=True,exist_ok=True)
p=None

def text_of(control):
    text=c.create_unicode_buffer(32768);send(control,0x000d,32768,c.cast(text,c.c_void_p).value);return text.value

try:
    archive=root/'zip-fixtures'/'压缩图片.zip'
    before=hashlib.sha256(archive.read_bytes()).hexdigest()
    existing={str(path.relative_to(archive.parent)) for path in archive.parent.rglob('*')}
    p,h=launch([archive]);b=child(h,'ImageFastBrowser');gallery=child(h,'ImageFastGallery')
    expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)==7),'ZIP command line opens files and folders')
    expect(send(gallery,0x8028,4)==0,'ZIP opens in thumbnails')
    expect(wait(lambda:send(gallery,0x8028,3)>=5),'ZIP thumbnails decode')
    expect(text_of(u.GetDlgItem(b,401))==str(archive),'ZIP address shown')
    expect(wait(lambda:send(gallery,0x8028,9)==1),'ZIP selected in directory tree')
    expect(send(gallery,0x802c,4)==0 and send(gallery,0x802c,5)==0,'non-images are hidden by default')
    send(b,0x111,417)
    expect(send(gallery,0x8028,0)==8 and send(gallery,0x802c,5)==1,'show non-images toggle reveals document')
    capture(h,'zip-other-files')
    combo(402,1);search('说明');expect(send(gallery,0x8028,0)==1,'search can find ZIP documents')
    pick(0);send(gallery,0x100,13)
    expect(wait(lambda:send(gallery,0x802c,0)==1),'Enter prepares document for external open')
    expect(send(gallery,0x802c,1)==1 and send(gallery,0x802c,2)==12 and send(gallery,0x802c,3)==1,'external copy preserves file size and extension')
    send(b,0x111,414);send(b,0x111,417);combo(402,0)
    expect(send(gallery,0x8028,0)==7 and send(gallery,0x802c,5)==0,'toggle hides documents again')
    capture(h,'zip-thumbnails');combo(402,1);search('子目录');expect(send(gallery,0x8028,0)==1,'ZIP search finds the child folder')
    send(gallery,0x203,0,(50<<16)|40)
    expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(archive/'子目录') and send(gallery,0x8028,0)==2),'double click enters the ZIP subdirectory')
    expect(wait(lambda:send(gallery,0x8028,9)==1),'ZIP subtree follows current folder')
    combo(412,2);expect(send(gallery,0x8028,0)==1,'ZIP format filter combines with search')
    capture(h,'zip-search');send(b,0x111,414)
    combo(413,1);expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)>=1),'ZIP orientation filter reads dimensions')
    send(b,0x111,414);combo(402,1);pick(0);send(gallery,0x100,0x7a)
    expect(wait(lambda:query(h,0)==1 and query(h,4)==1),'ZIP image enters fullscreen')
    first=query(h,23);command(h,103);expect(wait(lambda:query(h,23)==first+1 and query(h,4)==1),'ZIP fullscreen next image')
    capture(h,'zip-fullscreen');send(h,0x100,0x1b);expect(send(gallery,0x8028,0)==2,'ZIP fullscreen returns to the same subdirectory')
    send(gallery,0x100,8);expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(archive) and send(gallery,0x8028,0)==7),'Backspace returns from ZIP folder to root')
    search('动画.gif');combo(402,2);expect(wait(lambda:send(gallery,0x8028,13)>0),'GIF animates directly from ZIP')
    send(gallery,0x100,0x20);expect(send(gallery,0x8028,14)==0,'ZIP animation can pause');send(b,0x111,414)
    combo(402,1);pick(2);pick(3,8)
    # Stage through the same command as the comparison toolbar.
    send(b,0x111,407);tray=child(h,'ImageFastCompareTray');expect(wait(lambda:send(tray,0x8028,0)==2),'ZIP images enter comparison tray')
    send(tray,0x111,460);expect(wait(lambda:query(h,0)==2 and query(h,4)==3),'ZIP images compare without extraction')
    send(h,0x100,0x1b);send(h,0x100,0x1b)
    browse(root/'zip-fixtures'/'empty.zip');expect(send(gallery,0x8028,0)==0,'empty ZIP has an empty result')
    browse(root/'zip-fixtures'/'corrupt.zip');expect(send(gallery,0x8028,0)==0,'corrupt ZIP shows no unrelated pictures')
    browse(archive);expect(send(gallery,0x8028,0)==7,'valid ZIP recovers after error')
    hierarchy=root/'zip-fixtures'/'层级.zip';browse(hierarchy);combo(402,1)
    expect(send(gallery,0x8028,0)==2,'ZIP with no root pictures displays child folders')
    tree=u.GetDlgItem(b,400);root_item=send(tree,0x110a,9);send(tree,0x1102,2,root_item)
    expect(wait(lambda:send(tree,0x110a,4,root_item)!=0),'ZIP node expands to internal folders')
    first_child=send(tree,0x110a,4,root_item);send(tree,0x110b,9,first_child)
    expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(hierarchy/'one')),'single click in ZIP directory tree enters folder')
    expect(wait(lambda:send(gallery,0x8028,1)==0 and send(gallery,0x8028,0)==2),'implicit nested folders appear in content list')
    pick(1);send(gallery,0x100,13)
    expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(hierarchy/'one'/'two') and send(gallery,0x8028,0)==1),'Enter opens deep ZIP directory')
    pick(0);send(gallery,0x100,0x7a);expect(wait(lambda:query(h,4)==1),'deep ZIP image opens in fullscreen')
    send(h,0x100,0x1b);expect(text_of(u.GetDlgItem(b,401))==str(hierarchy/'one'/'two'),'deep fullscreen returns to exact directory')
    send(gallery,0x100,8);send(gallery,0x100,8);expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(hierarchy)),'multiple Backspace returns to ZIP root')
    combo(402,0);capture(h,'zip-folders');command(h,122);capture(h,'zip-folders-light');command(h,122)
    combo(402,1);pick(1);send(gallery,0x100,13)
    expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(hierarchy/'onlyempty') and send(gallery,0x8028,0)==0),'empty ZIP directory can be entered')
    send(gallery,0x100,8);expect(wait(lambda:text_of(u.GetDlgItem(b,401))==str(hierarchy)),'empty ZIP directory can be left')
    browse(archive)
    # ZIP contents are read only, including keyboard commands.
    combo(402,1);pick(2);u.PostMessageW(gallery,0x100,0x2e,0);dialog=[None]
    expect(wait(lambda:(dialog.__setitem__(0,process_window(p,'#32770')) or dialog[0])),'ZIP delete shows a read-only notice')
    expect(text_of(dialog[0])=='无法删除','ZIP delete does not offer destructive confirmation');send(dialog[0],0x111,1)
    expect(hashlib.sha256(archive.read_bytes()).hexdigest()==before,'ZIP remains byte-for-byte unchanged')
    expect({str(path.relative_to(archive.parent)) for path in archive.parent.rglob('*')}==existing,'ZIP viewing creates no extracted files or folders')
    browse(root);close(p,h);p=None
    print('PASS:',len(checks),'ZIP UI checks')
finally:
    if p and p.poll() is None:p.terminate();p.wait(timeout=10)
    (out/'results.json').write_text(json.dumps(checks,ensure_ascii=False,indent=2),encoding='utf-8')
