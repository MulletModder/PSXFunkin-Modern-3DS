"""Pack a losing animation into one file that the game streams from the disc.
usage: death.py MOD_DIR ISO_DIR PREVIEW.png
Layout: u8 frames, u8 steps[3] (dying, waiting, retry), s16 focus x, y, u16 texel size (1024 = 1 pixel), u16 0,
steps (frame numbers, 12 a second) padded to 4, then per frame u32 position, u16 w, h, s16 x, y, then LZ4 packed TIMs."""
import sys,os,json,math,struct,subprocess,tempfile
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
from sheet import load
from nogun import nogun_dead
MOD,ISO,PREV=sys.argv[1:4]; CD=MOD+'/shared/images/characters/'; TOOLS=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# sheet, json, world position, base scale, world pixel that is the character's (0,0) on the PS1
W1=(4,751,470); W2=(5,975,460)
def at(w,x,y): return w[1]+x*w[0],w[2]+y*w[0]
D={
 'solid_a':('solid_dead','solid-dead',(330,250),W1,at(W1,90,100)),
 'solid_b':('solid_guitar_dead','solid-guitar-dead',(330,250),W1,at(W1,90,100)),
 'solid_c':('solid_mad_dead','solid-mad-dead',(640,330),W1,at(W1,90,100)),
 'liquid_a':('liquid_fail','liquid-dead',(-70,10),W1,at(W1,-125,100)),
 'liquid_b':('liquid_fail_guitar','liquid-guitar-dead',(-80,-20),W1,at(W1,-125,100)),
 'chris':('CHRIS_GUN_PICKLED','chris-gun-pickled',(1195,185),W2,at(W2,85,100)),
 'bf':('BOYFRIEND_DEAD',None,(-217,-368),W1,(0,0)),
}
BF={'firstDeath':('BF dies',[37,11]),'deathLoop':('BF Dead Loop',[37,5]),'deathConfirm':('BF Dead confirm',[37,69])}
def palette(px,k=15):
    q=(px/8).round().clip(0,31).astype(int); u,n=np.unique(q,axis=0,return_counts=True)
    w=np.array([1.2,1.6,.9]); P=u*8.*w; n=n**.6; c=[P[n.argmax()]]
    for _ in range(k-1):
        d=((P[:,None]-np.array(c)[None])**2).sum(2).min(1); c.append(P[(d*n).argmax()])
    c=np.array(c)
    for _ in range(30):
        l=((P[:,None]-c[None])**2).sum(2).argmin(1)
        for i in range(k):
            s=l==i
            if s.any(): c[i]=(P[s]*n[s,None]).sum(0)/n[s].sum()
    return c/w,w
rows=[]
for name,(sheet,js,pos,world,org) in D.items():
    fr=load(CD+sheet)
    if js: an={a['anim']:(a['name'],a['offsets']) for a in json.load(open(f'{MOD}/characters/{js}.json'))['animations']}
    else: an=BF
    uniq=[]; keys={}; seqs=[]
    for anim in ('firstDeath','deathLoop','deathConfirm'):
        n,off=an[anim]; src=fr[n] if n in fr else fr[n[:-1]] if n[:-1] in fr else fr[[q for q in fr if q.startswith(n)][0]]
        seq=[]; cache={}
        for i in range(2 if name=='chris' and anim=='firstDeath' else 0,len(src),2):  # the first choking frame is a blur around the gun
            b=(off[0],off[1],src[i].tobytes())
            if b not in keys:
                im=src[i]
                if name=='chris' and anim=='firstDeath': im=nogun_dead(im)
                if im is None: keys[b]=seq[-1]          # the gun hides part of him: hold the frame before
                else: keys[b]=len(uniq); uniq.append((im,pos[0]-off[0],pos[1]-off[1]))
            seq.append(keys[b])
        while len(seq)>2 and seq[-1]==seq[-2] and anim!='deathLoop': seq.pop()
        seqs.append(seq)
    boxes=[im.getchannel('A').point(lambda v:255*(v>40)).getbbox() for im,_,_ in uniq]
    S=max(world[0],max(max(b[2]-b[0],b[3]-b[1]) for b in boxes)/252)
    out=[]
    for (im,wx,wy),b in zip(uniq,boxes):
        w,h=math.ceil((b[2]-b[0])/S),math.ceil((b[3]-b[1])/S)
        a=np.asarray(im,np.float32).copy(); a[...,:3]*=a[...,3:]/255          # everything is shown on black
        ch=[np.asarray(Image.fromarray(a[...,i],'F').resize((w,h),Image.BOX,(b[0],b[1],min(b[0]+w*S,im.width),min(b[1]+h*S,im.height)))) for i in range(4)]
        rgb=np.stack(ch[:3],2); m=(ch[3]>=100)&(rgb.max(2)>12); rgb=np.where(ch[3][...,None]>0,rgb/np.maximum(ch[3][...,None]/255,.4),0)
        out.append((rgb.clip(0,255),m,round((wx+b[0]-org[0])/world[0]),round((wy+b[1]-org[1])/world[0])))
    pal,w=palette(np.concatenate([r[m] for r,m,_,_ in out])); data=b''; table=[]
    with tempfile.TemporaryDirectory() as T:
        for r,m,x,y in out:
            h,wd=m.shape; o=np.zeros((h+(h&1),(wd+15)//16*16,4),np.uint8)
            l=(((r[:,:,None]-pal[None,None])*w)**2).sum(3).argmin(2); o[:h,:wd,:3]=np.clip(pal[l]/8+.5,0,31).astype(int)*8; o[:h,:wd,3]=m*255; o[o[...,3]==0]=0
            Image.fromarray(o).save(T+'/f.png'); open(T+'/f.png.txt','w').write('448 0 0 480 4\n')
            subprocess.run([TOOLS+'/funkintimpak/funkintimpak',T+'/f.tim',T+'/f.png'],check=True,stdout=subprocess.DEVNULL)
            subprocess.run([TOOLS+'/funkinlzpak/funkinlzpak',T+'/f.lz',T+'/f.tim'],check=True,stdout=subprocess.DEVNULL)
            d=open(T+'/f.lz','rb').read(); d+=b'\0'*(-len(d)%4); table.append((len(data),wd,h,x,y)); data+=d
            rows.append((name,Image.fromarray(o)))
    k=scale=S/world[0]; r,m,x,y=out[seqs[1][0]]; fx=round(x+m.shape[1]*k/2); fy=round(y+m.shape[0]*k/2)
    st=bytes(sum(seqs,[])); st+=b'\0'*(-len(st)%4); base=12+len(st)+12*len(table); assert base<=2048
    f=struct.pack('<4B2h2H',len(table),*map(len,seqs),fx,fy,round(k*1024),0)+st+b''.join(struct.pack('<I2H2h',base+p,*q) for p,*q in table)+data
    os.makedirs(ISO+'/death',exist_ok=True); open(f'{ISO}/death/{name}.dth','wb').write(f)
    print(name,len(f),'bytes',len(table),'frames','steps',[len(s) for s in seqs],'scale %.2f'%k,'focus',fx,fy)
C=130; cols=20; names=list(D); lines=[]
for n in names:
    v=[i for m,i in rows if m==n]; lines+=[v[i:i+cols] for i in range(0,len(v),cols)]
o=Image.new('RGB',(C*cols,C*len(lines)))
for y,l in enumerate(lines):
    for x,i in enumerate(l): i=i.copy(); i.thumbnail((C,C)); o.paste(i,(x*C,y*C),i)
o.save(PREV)
