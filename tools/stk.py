import re,sys
fn={};cur=None
for l in open(sys.argv[1],errors='replace'):
    m=re.match(r'^(\S+):\s*$',l)
    if m:
        if not m.group(1).startswith('.'): cur=m.group(1); fn.setdefault(cur,[0,0,set(),0])
        continue
    if not cur: continue
    f=fn[cur]; t=l.split('\t',1)[-1]
    m=re.search(r'\[--sp\] = \{(.*?)\}',l)
    if m:
        n=0
        for p in m.group(1).split(','):
            p=p.strip(); r=re.match(r'r(\d+)-r(\d+)',p); n+= int(r.group(1))-int(r.group(2))+1 if r else 1
        f[0]=max(f[0],4*n)
    m=re.search(r'sp \+= -(\d+)',l)
    if m: f[1]=max(f[1],int(m.group(1)))
    m=re.search(r'(?:call|goto) .*?<(\S+?)(?:\+0x\w+)? :',l)
    if m and m.group(1)!=cur: f[2].add(m.group(1))
    if re.search(r'call r\d+',l): f[3]+=1
ind={'pxn_direct':['pxn_rdm15_asm','pxn_rdm6_asm','pxn_rdl16_asm'],'pxn_post_part':['pxn_post5_asm']}
memo={}
def deep(n,seen=()):
    if n in seen or n not in fn: return (0,[])
    if n in memo: return memo[n]
    p,s,c,_=fn[n]; best=(0,[])
    for k in list(c)+ind.get(n,[]):
        d=deep(k,seen+(n,))
        if d[0]>best[0]: best=d
    r=(p+s+best[0],[f'{n}:{p}+{s}']+best[1]); memo[n]=r; return r
for r in ('lp_job','dsp_job','post_job','pipe_job','a_enc','a_dec','fm1_cpu1_main'):
    d=deep(r); print(r,d[0],' > '.join(d[1]))
for n in ('px_engine_part','post_run','dsp_out','ir_run','rfft128','pxn_lp_b','pxn_range_cpu','px_nam_lp_b','vca_run','pitch_run'): print(n,fn.get(n,[0]*4)[:2],fn.get(n,[0,0,0,0])[3])
