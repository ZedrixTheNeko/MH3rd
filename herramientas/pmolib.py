import struct
def pac_split(d):
    n=struct.unpack_from('<I',d,0)[0]
    return [d[o:o+s] for o,s in (struct.unpack_from('<II',d,4+i*8) for i in range(n))]
def parse_pmo(p):
    magic,ver,fsz,c0,c1,c2,c3,mc,matc,mo,to,ro,bo,mt,md=struct.unpack_from('<4sI I 4f HH 6I',p,0)
    H=dict(magic=magic,ver=ver,fsz=fsz,scale=(c0,c1,c2,c3),mc=mc,matc=matc,mo=mo,to=to,ro=ro,bo=bo,mt=mt,md=md)
    meshes=[struct.unpack_from('<4f4f2I4H',p,mo+i*48) for i in range(mc)]
    nts=(bo-to)//16
    strips=[struct.unpack_from('<BbhIII',p,to+i*16) for i in range(nts)]
    return H,meshes,strips
def read_dl(p,md,start):
    """interpret GE list; yield (vtype,vaddr,iaddr,prims)"""
    pos=md+start; vaddr=iaddr=0; vt=0; base=0; out=[]; prims=[]
    while True:
        w=struct.unpack_from('<I',p,pos)[0]; pos+=4
        c=w>>24; a=w&0xffffff
        if c==0x0b: break
        elif c==1: vaddr=a
        elif c==2: iaddr=a
        elif c==0x12: vt=a
        elif c==4: prims.append(((a>>16)&7,a&0xffff))
        elif c==0x10: base=a
    return dict(vt=vt,vaddr=vaddr,iaddr=iaddr,prims=prims,end=pos)
def vtinfo(vt):
    tc=vt&3; col=(vt>>2)&7; nor=(vt>>5)&3; pos=(vt>>7)&3; wt=(vt>>9)&3; idx=(vt>>11)&3
    wc=((vt>>14)&7)+1; mc=((vt>>18)&7)+1; th=(vt>>23)&1
    return dict(tc=tc,col=col,nor=nor,pos=pos,wt=wt,idx=idx,wc=wc,mc=mc,through=th)
SZ={0:0,1:1,2:2,3:4}
def vsize(vt):
    i=vtinfo(vt); off=0
    def al(n,a): return (n+a-1)//a*a
    layout={}
    if i['wt']:
        off=al(off,SZ[i['wt']]); layout['w']=off; off+=SZ[i['wt']]*i['wc']
    if i['tc']:
        off=al(off,SZ[i['tc']]); layout['uv']=off; off+=SZ[i['tc']]*2
    if i['col']:
        csz={4:2,5:2,6:2,7:4}[i['col']]; off=al(off,csz); layout['col']=off; off+=csz
    if i['nor']:
        off=al(off,SZ[i['nor']]); layout['nor']=off; off+=SZ[i['nor']]*3
    if i['pos']:
        off=al(off,SZ[i['pos']]); layout['pos']=off; off+=SZ[i['pos']]*3
    mx=max([SZ[i[k]] for k in('wt','tc','nor','pos') if i[k]]+[1])
    return al(off,mx),layout,i

def pmo_to_mesh(p):
    """returns list of dict(verts=[(x,y,z)], uvs, nors, tris=[(a,b,c)], mat) per tristrip"""
    H,M,S=parse_pmo(p); sc=H['scale']; out=[]
    for si,s in enumerate(S):
        st=H['md']+s[3]
        dl=read_dl(p,H['md'],s[3])
        sz,lay,inf=vsize(dl['vt'])
        va=st+dl['vaddr']; ia=st+dl['iaddr']
        # vertex count = max index+1
        tris=[]; k=0; idxs=[]
        isz=SZ[inf['idx']]
        for typ,cnt in dl['prims']:
            if isz==1: ids=list(p[ia+k:ia+k+cnt])
            elif isz==2: ids=list(struct.unpack_from('<%dH'%cnt,p,ia+k*2))
            else: ids=list(range(k,k+cnt))
            k+=cnt
            if typ==3:
                tris+=[tuple(ids[i:i+3]) for i in range(0,len(ids)-2,3)]
            elif typ==4:
                for i in range(len(ids)-2):
                    a,b,c=ids[i:i+3]
                    if a==b or b==c or a==c: continue
                    tris.append((a,b,c) if i%2==0 else (b,a,c))
        nv=max([t for tr in tris for t in tr]+[0])+1
        V=[];U=[];N=[];W=[]
        for v in range(nv):
            b=va+v*sz
            if inf['pos']==2:
                x,y,z=struct.unpack_from('<3h',p,b+lay['pos']); x,y,z=[q/32768*sc[j] for j,q in enumerate((x,y,z))]
            elif inf['pos']==1:
                x,y,z=struct.unpack_from('<3b',p,b+lay['pos']); x,y,z=[q/128*sc[j] for j,q in enumerate((x,y,z))]
            else: x,y,z=struct.unpack_from('<3f',p,b+lay['pos'])
            V.append((x,y,z))
            if 'uv' in lay:
                if inf['tc']==2: u,vv=struct.unpack_from('<2H',p,b+lay['uv']); u/=32768;vv/=32768
                elif inf['tc']==1: u,vv=struct.unpack_from('<2B',p,b+lay['uv']); u/=128;vv/=128
                else: u,vv=struct.unpack_from('<2f',p,b+lay['uv'])
                U.append((u,vv))
            if 'nor' in lay:
                if inf['nor']==1: n=[q/127 for q in struct.unpack_from('<3b',p,b+lay['nor'])]
                elif inf['nor']==2: n=[q/32767 for q in struct.unpack_from('<3h',p,b+lay['nor'])]
                else: n=list(struct.unpack_from('<3f',p,b+lay['nor']))
                N.append(n)
            if 'w' in lay: W.append(list(p[b+lay['w']:b+lay['w']+inf['wc']]))
        out.append(dict(V=V,U=U,N=N,W=W,tris=tris,mat=s[2],wc=inf['wc'],strip=s))
    return H,out
def mesh_to_obj(parts,name='pmo'):
    o=['# '+name]; off=1
    for i,m in enumerate(parts):
        o.append('o part%d_mat%d'%(i,m['mat']))
        for v in m['V']: o.append('v %.4f %.4f %.4f'%v)
        for u in m['U']: o.append('vt %.5f %.5f'%(u[0],1-u[1]))
        for n in m['N']: o.append('vn %.4f %.4f %.4f'%tuple(n))
        for a,b,c in m['tris']:
            if m['U']: o.append('f %d/%d/%d %d/%d/%d %d/%d/%d'%tuple(x+off for x in (a,a,a,b,b,b,c,c,c)))
            else: o.append('f %d %d %d'%(a+off,b+off,c+off))
        off+=len(m['V'])
    return '\n'.join(o)+'\n'
