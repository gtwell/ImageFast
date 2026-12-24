"""Run serial, fresh-process GUI measurements on the supplied drive. No cache flushes."""
import csv,json,subprocess,sys,time,statistics
from pathlib import Path
exe=Path(sys.argv[1] if len(sys.argv)>1 else 'build/ImageFast.exe').resolve()
root=Path(sys.argv[2] if len(sys.argv)>2 else 'test-output/fixtures').resolve()
runs=int(sys.argv[3]) if len(sys.argv)>3 else 30
out=Path(sys.argv[4] if len(sys.argv)>4 else 'test-output/benchmark').resolve();out.mkdir(parents=True,exist_ok=True)
scenarios={'jpeg':['image1.jpg'],'png':['large.png'],'webp':['static.webp'],'four':['image1.jpg','image2.jpg','large.png','static.webp'],'wide':['wide.png']}
if len(sys.argv)>5:
    requested=set(sys.argv[5].split(','));scenarios={k:v for k,v in scenarios.items() if k in requested}
summary={}
for name,files in scenarios.items():
    target=out/(name+'.csv');target.write_text('interactive_ms,first_image_ms,cached_switch_ms,draw_p95_ms,software,frame_interval_p95_ms\n')
    for run in range(runs):
        args=[str(exe)]+[str(root/f) for f in files]+['--bench-report',str(target)]
        process=subprocess.Popen(args)
        try:code=process.wait(timeout=25)
        except subprocess.TimeoutExpired:process.terminate();raise RuntimeError('Benchmark timed out: '+name)
        if code:raise RuntimeError('Benchmark exited '+str(code))
        if (run+1)%10==0:print('%s %d/%d'%(name,run+1,runs),flush=True)
    rows=list(csv.DictReader(target.open()))
    def percentile(values,q):
        a=sorted(values);return a[min(len(a)-1,int((len(a)-1)*q+.5))]
    metrics={}
    for key in rows[0]:
        values=[float(r[key]) for r in rows if float(r[key])>=0]
        metrics[key]={'first':float(rows[0][key]),'n':len(values),'p50':statistics.median(values),'p95':percentile(values,.95),'max':max(values)} if values else {'n':0}
    summary[name]=metrics
    (out/'summary.json').write_text(json.dumps(summary,indent=2))
print(json.dumps(summary,indent=2))
