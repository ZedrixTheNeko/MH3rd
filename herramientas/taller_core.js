/* ===== Nucleo PAC/PMO/TMH (MHP3rd) ===== */
const al=(n,a)=>(n+a-1)&~(a-1);
function pacSplit(d){const dv=new DataView(d.buffer,d.byteOffset,d.byteLength);const n=dv.getUint32(0,true);if(n<1||n>255)throw new Error('No es un .pac');const r=[];for(let i=0;i<n;i++){const o=dv.getUint32(4+i*8,true),s=dv.getUint32(8+i*8,true);if(o+s>d.length)throw new Error('.pac corrupto');r.push(d.slice(o,o+s));}return r;}
function pacBuild(parts){let cur=0x30;const offs=[];for(const p of parts){offs.push(cur);cur=al(cur+p.length,16);}const out=new Uint8Array(cur);const dv=new DataView(out.buffer);dv.setUint32(0,parts.length,true);parts.forEach((p,i)=>{dv.setUint32(4+i*8,offs[i],true);dv.setUint32(8+i*8,p.length,true);out.set(p,offs[i]);});return out;}
const SZ=[0,1,2,4];
function vInfo(vt){const i={tc:vt&3,col:(vt>>2)&7,nor:(vt>>5)&3,pos:(vt>>7)&3,wt:(vt>>9)&3,idx:(vt>>11)&3,wc:((vt>>14)&7)+1};let off=0,lay={};
 if(i.wt){off=al(off,SZ[i.wt]);lay.w=off;off+=SZ[i.wt]*i.wc;}
 if(i.tc){off=al(off,SZ[i.tc]);lay.uv=off;off+=SZ[i.tc]*2;}
 if(i.col){const c=(i.col>=7)?4:2;off=al(off,c);lay.col=off;off+=c;}
 if(i.nor){off=al(off,SZ[i.nor]);lay.nor=off;off+=SZ[i.nor]*3;}
 if(i.pos){off=al(off,SZ[i.pos]);lay.pos=off;off+=SZ[i.pos]*3;}
 let mx=1;for(const k of['wt','tc','nor','pos'])if(i[k])mx=Math.max(mx,SZ[i[k]]);
 return{i,lay,sz:al(off,mx)};}
function parsePMO(p){const dv=new DataView(p.buffer,p.byteOffset,p.byteLength);
 if(p[0]!=0x70||p[1]!=0x6d||p[2]!=0x6f)throw new Error('No es un PMO');
 const H={scale:[dv.getFloat32(12,true),dv.getFloat32(16,true),dv.getFloat32(20,true)],mc:dv.getUint16(28,true),matc:dv.getUint16(30,true),mo:dv.getUint32(32,true),to:dv.getUint32(36,true),bo:dv.getUint32(44,true),mt:dv.getUint32(48,true),md:dv.getUint32(52,true)};
 const ns=(H.bo-H.to)/16,parts=[];
 for(let s=0;s<ns;s++){const b=H.to+s*16;const mat=dv.getInt16(b+2,true),dlo=dv.getUint32(b+4,true);
  let pos=H.md+dlo,va=0,ia=0,vt=0;const prims=[];
  for(;;){const w=dv.getUint32(pos,true);pos+=4;const c=w>>>24,a=w&0xffffff;if(c==0x0b)break;if(c==1)va=a;else if(c==2)ia=a;else if(c==0x12)vt=a;else if(c==4)prims.push([(a>>16)&7,a&0xffff]);}
  const {i:inf,lay,sz}=vInfo(vt);const vb=H.md+dlo+va,ib=H.md+dlo+ia,isz=SZ[inf.idx];
  const tris=[];let k=0;
  for(const [typ,cnt] of prims){const ids=[];for(let j=0;j<cnt;j++)ids.push(isz==1?p[ib+k+j]:isz==2?dv.getUint16(ib+(k+j)*2,true):k+j);k+=cnt;
   if(typ==3){for(let j=0;j+2<ids.length;j+=3)tris.push([ids[j],ids[j+1],ids[j+2]]);}
   else if(typ==4){for(let j=0;j+2<ids.length;j++){const[a,b2,c]=[ids[j],ids[j+1],ids[j+2]];if(a==b2||b2==c||a==c)continue;tris.push(j%2?[b2,a,c]:[a,b2,c]);}}}
  let nv=0;for(const t of tris)for(const x of t)nv=Math.max(nv,x+1);
  const V=[],U=[],N=[];
  for(let v=0;v<nv;v++){const o=vb+v*sz;let x,y,z;
   if(inf.pos==2){[x,y,z]=[0,1,2].map(j=>dv.getInt16(o+lay.pos+j*2,true)/32768*H.scale[j]);}
   else if(inf.pos==1){[x,y,z]=[0,1,2].map(j=>dv.getInt8(o+lay.pos+j)/128*H.scale[j]);}
   else{[x,y,z]=[0,1,2].map(j=>dv.getFloat32(o+lay.pos+j*4,true));}
   V.push([x,y,z]);
   if(lay.uv!==undefined){let u,w2;if(inf.tc==2){u=dv.getUint16(o+lay.uv,true)/32768;w2=dv.getUint16(o+lay.uv+2,true)/32768;}else if(inf.tc==1){u=p[o+lay.uv]/128;w2=p[o+lay.uv+1]/128;}else{u=dv.getFloat32(o+lay.uv,true);w2=dv.getFloat32(o+lay.uv+4,true);}U.push([u,w2]);}
   if(lay.nor!==undefined){if(inf.nor==1)N.push([0,1,2].map(j=>dv.getInt8(o+lay.nor+j)/127));else if(inf.nor==2)N.push([0,1,2].map(j=>dv.getInt16(o+lay.nor+j*2,true)/32767));else N.push([0,1,2].map(j=>dv.getFloat32(o+lay.nor+j*4,true)));}}
  parts.push({V,U,N,tris,mat,wc:inf.wc});}
 return{H,parts};}
function toOBJ(parts){let o='# Taller PAC\n',off=1;parts.forEach((m,i)=>{o+='o part'+i+'_mat'+m.mat+'\n';for(const v of m.V)o+='v '+v.map(x=>x.toFixed(4)).join(' ')+'\n';for(const u of m.U)o+='vt '+u[0].toFixed(5)+' '+(1-u[1]).toFixed(5)+'\n';for(const n of m.N)o+='vn '+n.map(x=>x.toFixed(4)).join(' ')+'\n';
 for(const t of m.tris){o+=m.U.length?'f '+t.map(x=>(x+off)+'/'+(x+off)+'/'+(x+off)).join(' ')+'\n':'f '+t.map(x=>x+off).join(' ')+'\n';}off+=m.V.length;});return o;}
function readOBJ(text,scale,swap){const P=[],T=[],N=[],G={};let cur='mat0';
 for(const ln of text.split(/\r?\n/)){const t=ln.trim().split(/\s+/);if(!t[0])continue;
  if(t[0]=='v')P.push([+t[1]*scale,+t[2]*scale,+t[3]*scale]);else if(t[0]=='vt')T.push([+t[1],+t[2]]);else if(t[0]=='vn')N.push([+t[1],+t[2],+t[3]]);
  else if(t[0]=='o'||t[0]=='g'||t[0]=='usemtl')cur=t[1]||'mat0';
  else if(t[0]=='f'){const r=t.slice(1).map(tok=>{const s=tok.split('/');const f=(q,n)=>{const v=parseInt(q);return v>0?v-1:n+v;};return[f(s[0],P.length),s[1]?f(s[1],T.length):-1,s[2]?f(s[2],N.length):-1];});for(let i=1;i<r.length-1;i++)(G[cur]=G[cur]||[]).push([r[0],r[i],r[i+1]]);}}
 if(swap&&swap!='xyz'){const ix={x:0,y:1,z:2};const sg=[...swap].map(c=>c==c.toUpperCase()?-1:1),ax=[...swap].map(c=>ix[c.toLowerCase()]);const f=p=>[0,1,2].map(k=>p[ax[k]]*sg[k]);for(let i=0;i<P.length;i++)P[i]=f(P[i]);for(let i=0;i<N.length;i++)N[i]=f(N[i]);}
 return{P,T,N,G};}
function buildPMO(donor,obj,maxv){maxv=maxv||255;const dv0=new DataView(donor.buffer,donor.byteOffset,donor.byteLength);const H=parsePMO(donor).H;
 const mesh0=donor.slice(H.mo,H.mo+48),mats=donor.slice(H.mt,H.md),bone=donor.slice(H.bo,H.mt).slice(0,16);
 let mx=0;for(const p of obj.P)for(const c of p)mx=Math.max(mx,Math.abs(c));if(!mx)mx=1;const scale=mx*1.0001;
 const strips=[];
 for(const gname of Object.keys(obj.G)){let cur=new Map(),vl=[],il=[];const mm=/mat(\d+)/.exec(gname);const mat=mm?+mm[1]:0;
  const flush=()=>{if(il.length)strips.push({mat,vl,il});cur=new Map();vl=[];il=[];};
  for(const tri of obj.G[gname]){const keys=tri.map(v=>v.join(','));const nw=new Set(keys.filter(k=>!cur.has(k)));if(cur.size+nw.size>maxv)flush();
   tri.forEach((v,j)=>{const k=v.join(',');if(!cur.has(k)){cur.set(k,vl.length);vl.push(v);}il.push(cur.get(k));});}
  flush();}
 if(!strips.length)throw new Error('El OBJ no tiene caras');
 const ns=strips.length,mo=0x40,to=al(mo+ns*48,16),bo=to+ns*16,mt=bo+16,md=al(mt+mats.length,16);
 const segs=[],hdr=[];let bodyLen=0;
 for(const s of strips){const dlsz=7*4+4+4,vs=al(dlsz,16),is=vs+s.vl.length*16,seg=new Uint8Array(al(is+s.il.length,16)),dv=new DataView(seg.buffer);
  [0x14000000,0x10000000,0x02000000|is,0x01000000|vs,0x12000b22,0x1d000000,0x9b000000,(0x04000000|(3<<16)|s.il.length),0x0b000000].forEach((w,i)=>dv.setUint32(i*4,w>>>0,true));
  s.vl.forEach((v,i)=>{const b=vs+i*16,p=obj.P[v[0]],uv=v[1]>=0?obj.T[v[1]]:[.5,.5];let n=v[2]>=0?obj.N[v[2]]:[0,0,1];const l=Math.hypot(...n)||1;
   seg[b]=128;dv.setUint16(b+2,Math.max(0,Math.min(65535,Math.round(uv[0]*32768))),true);dv.setUint16(b+4,Math.max(0,Math.min(65535,Math.round((1-uv[1])*32768))),true);
   for(let j=0;j<3;j++)dv.setInt8(b+6+j,Math.round(n[j]/l*127));
   for(let j=0;j<3;j++)dv.setInt16(b+10+j*2,Math.max(-32768,Math.min(32767,Math.round(p[j]/scale*32767))),true);});
  seg.set(s.il,is);hdr.push([s.mat,bodyLen,bodyLen+vs,bodyLen+is]);segs.push(seg);bodyLen+=seg.length;}
 const out=new Uint8Array(md+bodyLen),dv=new DataView(out.buffer);
 out.set(donor.slice(0,8),0);dv.setUint32(8,out.length,true);for(let i=0;i<4;i++)dv.setFloat32(12+i*4,scale,true);
 dv.setUint16(28,ns,true);dv.setUint16(30,Math.max(H.matc,Math.max(...strips.map(s=>s.mat))+1),true);[mo,to,0,bo,mt,md].forEach((v,i)=>dv.setUint32(32+i*4,v,true));
 for(let i=0;i<ns;i++){const mh=mesh0.slice();const d2=new DataView(mh.buffer);for(let j=0;j<3;j++)d2.setFloat32(j*4,scale,true);d2.setFloat32(12,0,true);[1,0,1,i].forEach((v,j)=>d2.setUint16(40+j*2,v,true));out.set(mh,mo+i*48);
  const h=hdr[i],b=to+i*16;dv.setUint8(b,0);dv.setInt8(b+1,1);dv.setInt16(b+2,h[0],true);dv.setUint32(b+4,h[1],true);dv.setUint32(b+8,h[2],true);dv.setUint32(b+12,h[3],true);}
 out.set(bone,bo);out.set(mats,mt);let o=md;for(const s of segs){out.set(s,o);o+=s.length;}
 return out;}
/* ---- TMH: lista de bloques de textura (formato deducido; solo CLUT8 con paleta RGBA8888) ---- */
function tmhInfo(t){const dv=new DataView(t.buffer,t.byteOffset,t.byteLength);if(String.fromCharCode(...t.slice(0,4))!=='.TMH')throw new Error('No es TMH');
 const out=[];let b=0x10;
 for(;;){if(b+0x20>t.length)break;const size=dv.getUint32(b,true);if(!size||b+size>t.length+16)break;
  const palOff=dv.getUint32(b+0x10,true),fmt=dv.getUint32(b+0x18,true),w=dv.getUint16(b+0x1c,true),h=dv.getUint16(b+0x1e,true);
  out.push({base:b,size,palOff,fmt,w,h,pal:b+palOff});if(b+size>=t.length-16)break;b+=size;}
 return out;}
function unswz(d,w,h,bpp){const rb=w*bpp/8,out=new Uint8Array(rb*h);let i=0;for(let by=0;by<h;by+=8)for(let bx=0;bx<rb;bx+=16)for(let y=0;y<8;y++)for(let x=0;x<16;x++){const o=(by+y)*rb+bx+x;if(o<out.length)out[o]=d[i];i++;}return out;}
function swz(d,w,h,bpp){const rb=w*bpp/8,out=new Uint8Array(rb*h);let i=0;for(let by=0;by<h;by+=8)for(let bx=0;bx<rb;bx+=16)for(let y=0;y<8;y++)for(let x=0;x<16;x++){const o=(by+y)*rb+bx+x;if(o<d.length)out[i]=d[o];i++;}return out;}
function tmhDecode(t,bl){const bpp=bl.fmt==5?8:bl.fmt==4?4:0;if(!bpp)return null;const ncol=bpp==8?256:16;const rgba=new Uint8Array(bl.w*bl.h*4);
 const pal=[];for(let i=0;i<ncol;i++){const o=bl.pal+i*4;if(o+4>t.length)pal.push([0,0,0,255]);else pal.push([t[o],t[o+1],t[o+2],t[o+3]]);}
 const n=bl.w*bl.h*bpp/8,raw=unswz(t.slice(bl.base+0x20,bl.base+0x20+n),bl.w,bl.h,bpp);
 for(let p=0;p<bl.w*bl.h;p++){const idx=bpp==8?raw[p]:((p&1)?raw[p>>1]>>4:raw[p>>1]&15);rgba.set(pal[idx],p*4);}
 return rgba;}
function tmhEncode(t,bl,rgba){const bpp=bl.fmt==5?8:4,ncol=bpp==8?256:16,pal=[];for(let i=0;i<ncol;i++){const o=bl.pal+i*4;pal.push([t[o],t[o+1],t[o+2],t[o+3]]);}
 const idx=new Uint8Array(bl.w*bl.h),cache=new Map();
 for(let p=0;p<bl.w*bl.h;p++){const r=rgba[p*4],g=rgba[p*4+1],b=rgba[p*4+2],key=(r<<16)|(g<<8)|b;let best=cache.get(key);if(best===undefined){let bd=1e9;best=0;for(let i=0;i<ncol;i++){const q=pal[i],d=(q[0]-r)**2+(q[1]-g)**2+(q[2]-b)**2;if(d<bd){bd=d;best=i;}}cache.set(key,best);}idx[p]=best;}
 let raw;if(bpp==8)raw=idx;else{raw=new Uint8Array(bl.w*bl.h/2);for(let p=0;p<idx.length;p+=2)raw[p>>1]=idx[p]|(idx[p+1]<<4);}
 let sw=swz(raw,bl.w,bl.h,bpp);const lim=(bl.pal-0x10)-(bl.base+0x20);if(sw.length>lim)sw=sw.slice(0,lim);const out=t.slice();out.set(sw,bl.base+0x20);return out;}
if(typeof module!=='undefined')module.exports={pacSplit,pacBuild,parsePMO,toOBJ,readOBJ,buildPMO,tmhInfo,tmhDecode,tmhEncode};
