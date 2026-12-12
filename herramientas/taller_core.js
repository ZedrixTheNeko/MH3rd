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
 const H={hscale:[0,1,2].map(i=>dv.getFloat32(12+i*4,true)),mc:dv.getUint16(28,true),matc:dv.getUint16(30,true),mo:dv.getUint32(32,true),to:dv.getUint32(36,true),ro:dv.getUint32(40,true),bo:dv.getUint32(44,true),mt:dv.getUint32(48,true),md:dv.getUint32(52,true)};
 const ns=((H.ro||H.bo)-H.to)/16,meshes=[],stripMesh=[];
 for(let i=0;i<H.mc;i++){const b=H.mo+i*48;const m={sc:[0,1,2].map(j=>dv.getFloat32(b+j*4,true)),uvs:[dv.getFloat32(b+16,true),dv.getFloat32(b+20,true)],n:dv.getUint16(b+44,true),first:dv.getUint16(b+46,true)};meshes.push(m);for(let s=m.first;s<m.first+m.n;s++)stripMesh[s]=i;}
 H.scale=meshes.length?meshes[0].sc:H.hscale;
 const parts=[];
 for(let s=0;s<ns;s++){const b=H.to+s*16;const mat=dv.getInt16(b+2,true),dlo=dv.getUint32(b+4,true);
  const mh=meshes[stripMesh[s]!==undefined?stripMesh[s]:0]||{sc:H.hscale,uvs:[1,1]};const sc=mh.sc,uvs=mh.uvs;
  let pos=H.md+dlo,va=0,ia=0,vt=0,face=0;const prims=[];
  for(;;){const w=dv.getUint32(pos,true);pos+=4;const c=w>>>24,a=w&0xffffff;if(c==0x0b)break;if(c==1)va=a;else if(c==2)ia=a;else if(c==0x12)vt=a;else if(c==0x9b)face=a&1;else if(c==4)prims.push([(a>>16)&7,a&0xffff,face]);}
  const {i:inf,lay,sz}=vInfo(vt);const vb=H.md+dlo+va,ib=H.md+dlo+ia,isz=SZ[inf.idx];
  const tris=[];let k=0,nv=0;
  for(const [typ,cnt,fc] of prims){const ids=[];for(let j=0;j<cnt;j++)ids.push(isz==1?p[ib+k+j]:isz==2?dv.getUint16(ib+(k+j)*2,true):k+j);k+=cnt;for(const x of ids)nv=Math.max(nv,x+1);
   if(typ==3){for(let j=0;j+2<ids.length;j+=3)tris.push([ids[j],ids[j+1],ids[j+2],fc]);}
   else if(typ==4){for(let j=0;j+2<ids.length;j++){const[a,b2,c]=[ids[j],ids[j+1],ids[j+2]];if(a==b2||b2==c||a==c)continue;tris.push(j%2?[b2,a,c,fc]:[a,b2,c,fc]);}}}
  const V=[],U=[],N=[];
  for(let v=0;v<nv;v++){const o=vb+v*sz;let x,y,z;
   if(inf.pos==2){[x,y,z]=[0,1,2].map(j=>dv.getInt16(o+lay.pos+j*2,true)/32768*sc[j]);}
   else if(inf.pos==1){[x,y,z]=[0,1,2].map(j=>dv.getInt8(o+lay.pos+j)/128*sc[j]);}
   else{[x,y,z]=[0,1,2].map(j=>dv.getFloat32(o+lay.pos+j*4,true));}
   V.push([x,y,z]);
   if(lay.uv!==undefined){let u,w2;if(inf.tc==2){u=dv.getUint16(o+lay.uv,true)/32768;w2=dv.getUint16(o+lay.uv+2,true)/32768;}else if(inf.tc==1){u=p[o+lay.uv]/128;w2=p[o+lay.uv+1]/128;}else{u=dv.getFloat32(o+lay.uv,true);w2=dv.getFloat32(o+lay.uv+4,true);}U.push([u*uvs[0],w2*uvs[1]]);}
   if(lay.nor!==undefined){if(inf.nor==1)N.push([0,1,2].map(j=>dv.getInt8(o+lay.nor+j)/127));else if(inf.nor==2)N.push([0,1,2].map(j=>dv.getInt16(o+lay.nor+j*2,true)/32767));else N.push([0,1,2].map(j=>dv.getFloat32(o+lay.nor+j*4,true)));}}
  /* una parte por (strip, cara): vertices compactados */
  for(const fc of [0,1]){const tt=tris.filter(t=>t[3]==fc);if(!tt.length)continue;const map=new Map(),V2=[],U2=[],N2=[];
   const tr=tt.map(t=>t.slice(0,3).map(i=>{if(!map.has(i)){map.set(i,V2.length);V2.push(V[i]);if(U.length)U2.push(U[i]);if(N.length)N2.push(N[i]);}return map.get(i);}));
   parts.push({V:V2,U:U2,N:N2,tris:tr,mat,tex:(mat>=0&&mat<H.matc&&H.mt+mat*16+12<=p.length)?dv.getUint32(H.mt+mat*16+8,true):mat,wc:inf.wc,face:fc,strip:s});}}
 return{H,parts,meshes};}
function toOBJ(parts){let o='# Taller PAC (objetos: s<strip>_f<cara>_mat<material>)\n',off=1;parts.forEach((m,i)=>{o+='o s'+(m.strip!==undefined?m.strip:i)+'_f'+(m.face||0)+'_mat'+m.mat+'\n';for(const v of m.V)o+='v '+v.map(x=>x.toFixed(4)).join(' ')+'\n';for(const u of m.U)o+='vt '+u[0].toFixed(5)+' '+(1-u[1]).toFixed(5)+'\n';for(const n of m.N)o+='vn '+n.map(x=>x.toFixed(4)).join(' ')+'\n';
 for(const t0 of m.tris){const t=m.face?[t0[0],t0[2],t0[1]]:t0;o+=m.U.length?'f '+t.map(x=>(x+off)+'/'+(x+off)+'/'+(x+off)).join(' ')+'\n':'f '+t.map(x=>x+off).join(' ')+'\n';}off+=m.V.length;});return o;}
function readOBJ(text,scale,swap){const P=[],T=[],N=[],G={};let cur='mat0';
 for(const ln of text.split(/\r?\n/)){const t=ln.trim().split(/\s+/);if(!t[0])continue;
  if(t[0]=='v')P.push([+t[1]*scale,+t[2]*scale,+t[3]*scale]);else if(t[0]=='vt')T.push([+t[1],+t[2]]);else if(t[0]=='vn')N.push([+t[1],+t[2],+t[3]]);
  else if(t[0]=='o'||t[0]=='g'||t[0]=='usemtl')cur=t[1]||'mat0';
  else if(t[0]=='f'){const r=t.slice(1).map(tok=>{const s=tok.split('/');const f=(q,n)=>{const v=parseInt(q);return v>0?v-1:n+v;};return[f(s[0],P.length),s[1]?f(s[1],T.length):-1,s[2]?f(s[2],N.length):-1];});for(let i=1;i<r.length-1;i++)(G[cur]=G[cur]||[]).push([r[0],r[i],r[i+1]]);}}
 if(swap&&swap!='xyz'){const ix={x:0,y:1,z:2};const sg=[...swap].map(c=>c==c.toUpperCase()?-1:1),ax=[...swap].map(c=>ix[c.toLowerCase()]);const f=p=>[0,1,2].map(k=>p[ax[k]]*sg[k]);for(let i=0;i<P.length;i++)P[i]=f(P[i]);for(let i=0;i<N.length;i++)N[i]=f(N[i]);}
 return{P,T,N,G};}
function bboxP(P){const mn=[1e9,1e9,1e9],mx=[-1e9,-1e9,-1e9];for(const p of P)for(let k=0;k<3;k++){mn[k]=Math.min(mn[k],p[k]);mx[k]=Math.max(mx[k],p[k]);}return{mn,mx};}
function bboxParts(parts){const P=[];for(const m of parts)for(const v of m.V)P.push(v);return bboxP(P);}
/* modo: 0 = nada, 1 = centrar en la caja del donante, 2 = centrar y escalar (uniforme) al largo (eje mayor) del donante */
function alinear(obj,donorParts,modo){if(!modo)return;const d=bboxParts(donorParts),n=bboxP(obj.P);const len=b=>Math.max(...[0,1,2].map(k=>b.mx[k]-b.mn[k]));
 let s=1;if(modo==2)s=len(d)/(len(n)||1);const cn=[0,1,2].map(k=>(n.mn[k]+n.mx[k])/2),cd=[0,1,2].map(k=>(d.mn[k]+d.mx[k])/2);
 for(const p of obj.P)for(let k=0;k<3;k++)p[k]=(p[k]-cn[k])*s+cd[k];return{s,shift:[0,1,2].map(k=>cd[k]-cn[k]*s)};}
function unir(obj,smooth){const P=[],T=[],Ns=[],map=new Map(),G={},acc=[];
 for(const g of Object.keys(obj.G)){G[g]=[];for(const tri of obj.G[g]){const ids=tri.map(v=>{const p=obj.P[v[0]],uv=v[1]>=0?obj.T[v[1]]:[.5,.5],n=v[2]>=0?obj.N[v[2]]:null;
   let key=p.map(x=>x.toFixed(3)).join(',')+'|'+uv.map(x=>x.toFixed(4)).join(',');if(!smooth)key+='|'+(n?n.map(x=>x.toFixed(2)).join(','):'-');
   let k=map.get(key);if(k===undefined){k=P.length;map.set(key,k);P.push(p);T.push(uv);acc.push(smooth?[0,0,0]:(n?n.slice():[0,0,1]));}
   return k;});
  if(smooth){const a=P[ids[0]],b=P[ids[1]],c=P[ids[2]],u=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],w=[c[0]-a[0],c[1]-a[1],c[2]-a[2]];
   const fn=[u[1]*w[2]-u[2]*w[1],u[2]*w[0]-u[0]*w[2],u[0]*w[1]-u[1]*w[0]];for(const k of ids){acc[k][0]+=fn[0];acc[k][1]+=fn[1];acc[k][2]+=fn[2];}}
  G[g].push(ids.map(k=>[k,k,k]));}}
 return{P,T,N:acc,G};}
/* Rasgos del donante que hay que respetar: por material, los dos bytes de cabecera de cada tira (capa/modo de dibujo) y,
   por malla, su cabecera de 48 bytes (huesos a los que se une). Asi un arma con varias mallas/huesos no se rompe. */
function donorInfo(donor){const H=parsePMO(donor).H,dv=new DataView(donor.buffer,donor.byteOffset,donor.byteLength);
 const ns=((H.ro||H.bo)-H.to)/16,fl={},meshes=[];
 for(let s=0;s<ns;s++){const b=H.to+s*16,mat=dv.getInt16(b+2,true);if(!(mat in fl))fl[mat]=[dv.getUint8(b),dv.getInt8(b+1)];}
 for(let i=0;i<H.mc;i++){const b=H.mo+i*48;meshes.push({hdr:donor.slice(b,b+48),h0:dv.getUint16(b+40,true),h1:dv.getUint16(b+42,true)});}
 return{H,fl,meshes};}
function buildPMO(donor,obj0,maxv,smooth){maxv=maxv||255;const obj=unir(obj0,smooth!==false);const DI=donorInfo(donor),H=DI.H;
 const mesh0=donor.slice(H.mo,H.mo+48),mats0=donor.slice(H.mt,H.md),bone=donor.slice(H.bo,H.mt);
 let mats=mats0;
 const sc=[0,0,0];for(const p of obj.P)for(let k=0;k<3;k++)sc[k]=Math.max(sc[k],Math.abs(p[k]));for(let k=0;k<3;k++)sc[k]=(sc[k]||1)*1.0001;
 /* UV reales (v invertida respecto al OBJ); uvScale = maximo, para usar todo el rango de 16 bits */
 let mu=0,mv=0;for(const t of obj.T){mu=Math.max(mu,t[0]);mv=Math.max(mv,1-t[1]);}
 const uvs=[Math.max(1,mu/1.99),Math.max(1,mv/1.99)];
 const strips=[];
 for(const gname of Object.keys(obj.G)){let cur=new Map(),vl=[],il=[];const mm=/mat(\d+)/.exec(gname),fm=/_f(\d)/.exec(gname),dm_=/_m(\d+)/.exec(gname);const mat=mm?+mm[1]:0,face=fm?(+fm[1])&1:0,dmesh=dm_&&+dm_[1]<DI.meshes.length?+dm_[1]:0;
  const flush=()=>{if(il.length)strips.push({mat,face,dmesh,vl,il});cur=new Map();vl=[];il=[];};
  for(const tri0 of obj.G[gname]){const tri=face?[tri0[0],tri0[2],tri0[1]]:tri0;const keys=tri.map(v=>v.join(','));const nw=new Set(keys.filter(k=>!cur.has(k)));if(cur.size+nw.size>maxv)flush();
   tri.forEach((v,j)=>{const k=v.join(',');if(!cur.has(k)){cur.set(k,vl.length);vl.push(v);}il.push(cur.get(k));});}
  flush();}
 if(!strips.length)throw new Error('El OBJ no tiene caras');
 /* materiales: el OBJ puede usar mat1, mat2... y el donante tener menos. Sin entrada en la tabla el juego lee basura (arma inservible):
    se amplia la tabla clonando el material 0 del donante (misma textura). */
 {const nm0=Math.floor(mats0.length/16),need=Math.max(...strips.map(s=>s.mat))+1;if(need>nm0&&nm0>=1){mats=new Uint8Array(need*16);mats.set(mats0.slice(0,nm0*16),0);for(let k=nm0;k<need;k++)mats.set(mats0.slice(0,16),k*16);}}
 const ns=strips.length,mo=0x40,to=al(mo+ns*48,16),bo=to+ns*16,mt=bo+bone.length,md=al(mt+mats.length,16);
 const segs=[],hdr=[];let bodyLen=0;
 for(const s of strips){const dlsz=7*4+4+4,vs=al(dlsz,16),is=vs+s.vl.length*16,seg=new Uint8Array(al(is+s.il.length,16)),dv=new DataView(seg.buffer);
  [0x14000000,0x10000000,0x02000000|is,0x01000000|vs,0x12000b22,0x1d000000,0x9b000000|s.face,(0x04000000|(3<<16)|s.il.length),0x0b000000].forEach((w,i)=>dv.setUint32(i*4,w>>>0,true));
  s.vl.forEach((v,i)=>{const b=vs+i*16,p=obj.P[v[0]],uv=v[1]>=0?obj.T[v[1]]:[.5,.5];let n=v[2]>=0?obj.N[v[2]]:[0,0,1];const l=Math.hypot(...n)||1;
   const ru=uv[0],rv=1-uv[1];
   seg[b]=128;dv.setUint16(b+2,Math.max(0,Math.min(65535,Math.round(ru/uvs[0]*32768))),true);dv.setUint16(b+4,Math.max(0,Math.min(65535,Math.round(rv/uvs[1]*32768))),true);
   for(let j=0;j<3;j++)dv.setInt8(b+6+j,Math.round(n[j]/l*127));
   for(let j=0;j<3;j++)dv.setInt16(b+10+j*2,Math.max(-32768,Math.min(32767,Math.round(p[j]/sc[j]*32767))),true);});
  seg.set(s.il,is);hdr.push([s.mat,bodyLen,bodyLen+vs,bodyLen+is]);segs.push(seg);bodyLen+=seg.length;}
 const out=new Uint8Array(md+bodyLen),dv=new DataView(out.buffer);
 out.set(donor.slice(0,8),0);dv.setUint32(8,out.length,true);
 /* cabecera: si el donante la guarda permutada (ej. duales: largo, ancho, grosor), se imita */
 const dm=H.scale,dh=H.hscale,eq=(a,b)=>Math.abs(a-b)<0.01*Math.max(1,Math.abs(a));
 let hs=[sc[0],sc[0],sc[0],sc[0]];
 if(eq(dh[0],dm[2])&&eq(dh[1],dm[0])&&eq(dh[2],dm[1])&&!(eq(dm[0],dm[1])&&eq(dm[1],dm[2])))hs=[sc[2],sc[0],sc[1],sc[2]];
 else if(eq(dh[0],dm[0])&&eq(dh[1],dm[1])&&eq(dh[2],dm[2]))hs=[sc[0],sc[1],sc[2],Math.max(...sc)];
 else{const m=Math.max(...sc);hs=[m,m,m,m];}
 hs.forEach((v,i)=>dv.setFloat32(12+i*4,v,true));
 dv.setUint16(28,ns,true);dv.setUint16(30,Math.max(H.matc,Math.floor(mats.length/16)),true);[mo,to,0,bo,mt,md].forEach((v,i)=>dv.setUint32(32+i*4,v,true));
 for(let i=0;i<ns;i++){const dmI=strips[i].dmesh,mh=dmI?DI.meshes[dmI].hdr.slice():mesh0.slice();const d2=new DataView(mh.buffer);for(let j=0;j<3;j++)d2.setFloat32(j*4,sc[j],true);d2.setFloat32(12,0,true);d2.setFloat32(16,uvs[0],true);d2.setFloat32(20,uvs[1],true);[dmI?DI.meshes[dmI].h0:1,dmI?DI.meshes[dmI].h1:0,1,i].forEach((v,j)=>d2.setUint16(40+j*2,v,true));out.set(mh,mo+i*48);
  const h=hdr[i],b=to+i*16,fl=DI.fl[h[0]]||[0,1];dv.setUint8(b,fl[0]);dv.setInt8(b+1,fl[1]);dv.setInt16(b+2,h[0],true);dv.setUint32(b+4,h[1],true);dv.setUint32(b+8,h[2],true);dv.setUint32(b+12,h[3],true);}
 out.set(bone,bo);out.set(mats,mt);let o=md;for(const s of segs){out.set(s,o);o+=s.length;}
 return out;}
/* ---- TMH: bloques de textura. Bloque: 0x20 cabecera, pixeles (swizzle 16x8 bytes, filas de al menos 16 bytes), cabecera de paleta 0x10 (tam,2,formato,ncolores) y paleta ---- */
function tmhInfo(t){const dv=new DataView(t.buffer,t.byteOffset,t.byteLength);if(String.fromCharCode(...t.slice(0,4))!=='.TMH')throw new Error('No es TMH');
 const n=dv.getUint32(8,true),out=[];let b=0x10;
 for(let k=0;k<n;k++){if(b+0x20>t.length)break;const size=dv.getUint32(b,true);if(!size)break;
  const po=dv.getUint32(b+0x10,true),fmt=dv.getUint32(b+0x18,true),w=dv.getUint16(b+0x1c,true),h=dv.getUint16(b+0x1e,true),hp=b+po+0x10;
  if(hp+0x10>t.length)break;
  out.push({base:b,size,fmt,w,h,px:b+0x20,hp,pfmt:dv.getUint32(hp+8,true),ncol:dv.getUint32(hp+12,true),pal:hp+0x10});b+=size;}
 return out;}
function rowBytes(w,bpp){return Math.max(16,w*bpp/8);}
function unswz(d,rb,h){const out=new Uint8Array(rb*h);let i=0;for(let by=0;by<h;by+=8)for(let bx=0;bx<rb;bx+=16)for(let y=0;y<8;y++)for(let x=0;x<16;x++){const o=(by+y)*rb+bx+x;if(o<out.length)out[o]=d[i]||0;i++;}return out;}
function swz(d,rb,h){const hh=al(h,8),out=new Uint8Array(rb*hh);let i=0;for(let by=0;by<hh;by+=8)for(let bx=0;bx<rb;bx+=16)for(let y=0;y<8;y++)for(let x=0;x<16;x++){const o=(by+y)*rb+bx+x;if(o<d.length)out[i]=d[o];i++;}return out;}
function tmhPal(t,bl){const dv=new DataView(t.buffer,t.byteOffset,t.byteLength),pal=[];
 for(let i=0;i<bl.ncol;i++){let r,g,b,a;if(bl.pfmt==3){const o=bl.pal+i*4;if(o+4>t.length)break;r=t[o];g=t[o+1];b=t[o+2];a=t[o+3];}
  else{const o=bl.pal+i*2;if(o+2>t.length)break;const v=dv.getUint16(o,true);
   if(bl.pfmt==0){r=(v&31)*255/31;g=((v>>5)&63)*255/63;b=(v>>11)*255/31;a=255;}
   else if(bl.pfmt==1){r=(v&31)*255/31;g=((v>>5)&31)*255/31;b=((v>>10)&31)*255/31;a=(v>>15)?255:0;}
   else{r=(v&15)*17;g=((v>>4)&15)*17;b=((v>>8)&15)*17;a=(v>>12)*17;}}
  pal.push([Math.round(r),Math.round(g),Math.round(b),Math.round(a)]);}
 return pal;}
function tmhDecode(t,bl){const bpp=bl.fmt==5?8:bl.fmt==4?4:0;if(!bpp)return null;const pal=tmhPal(t,bl);if(!pal.length)return null;
 const rb=rowBytes(bl.w,bpp),raw=unswz(t.slice(bl.px,bl.hp),rb,al(bl.h,8)),rgba=new Uint8Array(bl.w*bl.h*4);
 for(let y=0;y<bl.h;y++)for(let x=0;x<bl.w;x++){const idx=bpp==8?raw[y*rb+x]:((x&1)?raw[y*rb+(x>>1)]>>4:raw[y*rb+(x>>1)]&15);rgba.set(pal[idx]||[255,0,255,255],(y*bl.w+x)*4);}
 return rgba;}
function tmhEncode(t,bl,rgba){const bpp=bl.fmt==5?8:4,pal=tmhPal(t,bl),rb=rowBytes(bl.w,bpp),hh=al(bl.h,8),cache=new Map();
 const raw=new Uint8Array(rb*hh);
 for(let y=0;y<bl.h;y++)for(let x=0;x<bl.w;x++){const p=(y*bl.w+x)*4,r=rgba[p],g=rgba[p+1],b=rgba[p+2],a=rgba[p+3],key=(r<<24|g<<16|b<<8|a)>>>0;let best=cache.get(key);
  if(best===undefined){let bd=1e18;best=0;for(let i=0;i<pal.length;i++){const q=pal[i],d=(q[0]-r)**2+(q[1]-g)**2+(q[2]-b)**2+((q[3]-a)**2)*.5;if(d<bd){bd=d;best=i;}}cache.set(key,best);}
  if(bpp==8)raw[y*rb+x]=best;else{const o=y*rb+(x>>1);raw[o]=(x&1)?(raw[o]&15)|(best<<4):(raw[o]&0xf0)|best;}}
 const sw=swz(raw,rb,hh),out=t.slice();out.set(sw.slice(0,bl.hp-bl.px),bl.px);return out;}

/* ---- Simplificar por agrupacion de vertices (rejilla) hasta que quepa en el hueco ---- */
function simplificar(obj,celda){const key=p=>p.map(x=>Math.floor(x/celda)).join(','),cl=new Map(),rep=new Array(obj.P.length);
 obj.P.forEach((p,i)=>{const k=key(p);let c=cl.get(k);if(!c){c={s:[0,0,0],n:0,id:cl.size};cl.set(k,c);}c.s[0]+=p[0];c.s[1]+=p[1];c.s[2]+=p[2];c.n++;rep[i]=c;});
 const P=[...cl.values()].map(c=>c.s.map(x=>x/c.n));const G={};let tris=0;
 for(const g of Object.keys(obj.G)){G[g]=[];for(const t of obj.G[g]){const a=rep[t[0][0]].id,b=rep[t[1][0]].id,c=rep[t[2][0]].id;if(a==b||b==c||a==c)continue;G[g].push(t.map(v=>[rep[v[0]].id,v[1],v[2]]));tris++;}}
 return{P,T:obj.T,N:obj.N,G,tris};}
/* construye y, si pasa de 'presupuesto' bytes, simplifica cada vez mas. Devuelve {pmo,nivel,tris} */
function buildPMOAjustado(donor,obj,presupuesto,smooth,auto){let pmo=buildPMO(donor,obj,255,smooth),nivel=0;
 if(!auto||pmo.length<=presupuesto)return{pmo,nivel,tris:null};
 const b=bboxP(obj.P),diag=Math.hypot(b.mx[0]-b.mn[0],b.mx[1]-b.mn[1],b.mx[2]-b.mn[2]);let res=256,cur=obj;
 for(let it=0;it<30;it++){res=Math.floor(res*.85);if(res<6)break;cur=simplificar(obj,diag/res);if(!cur.tris)break;
  nivel++;try{pmo=buildPMO(donor,cur,255,smooth);}catch(e){break;}if(pmo.length<=presupuesto)return{pmo,nivel,tris:cur.tris};}
 return{pmo,nivel,tris:cur.tris};}

/* ---- ZIP minimo (sin comprimir al crear; al leer admite sin comprimir) ---- */
const _crcT=(()=>{const t=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;t[n]=c>>>0;}return t;})();
function crc32(d){let c=0xFFFFFFFF;for(let i=0;i<d.length;i++)c=_crcT[(c^d[i])&255]^(c>>>8);return(c^0xFFFFFFFF)>>>0;}
function zipCrear(files){const enc=new TextEncoder(),chunks=[],cd=[];let off=0;
 for(const f of files){const nm=enc.encode(f.name),d=f.data instanceof Uint8Array?f.data:enc.encode(f.data),crc=crc32(d);
  const lh=new Uint8Array(30+nm.length),v=new DataView(lh.buffer);v.setUint32(0,0x04034b50,true);v.setUint16(4,20,true);v.setUint16(6,0x0800,true);v.setUint32(14,crc,true);v.setUint32(18,d.length,true);v.setUint32(22,d.length,true);v.setUint16(26,nm.length,true);lh.set(nm,30);
  chunks.push(lh,d);const ch=new Uint8Array(46+nm.length),c=new DataView(ch.buffer);c.setUint32(0,0x02014b50,true);c.setUint16(4,20,true);c.setUint16(6,20,true);c.setUint16(8,0x0800,true);c.setUint32(16,crc,true);c.setUint32(20,d.length,true);c.setUint32(24,d.length,true);c.setUint16(28,nm.length,true);c.setUint32(42,off,true);ch.set(nm,46);cd.push(ch);off+=lh.length+d.length;}
 const cdl=cd.reduce((a,x)=>a+x.length,0),end=new Uint8Array(22),e=new DataView(end.buffer);e.setUint32(0,0x06054b50,true);e.setUint16(8,files.length,true);e.setUint16(10,files.length,true);e.setUint32(12,cdl,true);e.setUint32(16,off,true);
 const all=[...chunks,...cd,end],out=new Uint8Array(all.reduce((a,x)=>a+x.length,0));let o=0;for(const x of all){out.set(x,o);o+=x.length;}return out;}
async function zipLeer(buf){const dv=new DataView(buf.buffer,buf.byteOffset,buf.byteLength),dec=new TextDecoder(),res={};let e=buf.length-22;while(e>=0&&dv.getUint32(e,true)!==0x06054b50)e--;if(e<0)throw new Error('ZIP no valido');
 const n=dv.getUint16(e+10,true);let p=dv.getUint32(e+16,true);
 for(let i=0;i<n;i++){if(dv.getUint32(p,true)!==0x02014b50)break;const met=dv.getUint16(p+10,true),cs=dv.getUint32(p+20,true),nl=dv.getUint16(p+28,true),xl=dv.getUint16(p+30,true),cl=dv.getUint16(p+32,true),lo=dv.getUint32(p+42,true),nm=dec.decode(buf.slice(p+46,p+46+nl));p+=46+nl+xl+cl;
  const ln=dv.getUint16(lo+26,true),lx=dv.getUint16(lo+28,true),ds=lo+30+ln+lx,raw=buf.slice(ds,ds+cs);
  if(met===0)res[nm]=raw;else if(met===8){const st=new Blob([raw]).stream().pipeThrough(new DecompressionStream('deflate-raw'));res[nm]=new Uint8Array(await new Response(st).arrayBuffer());}}
 return res;}
if(typeof module!=='undefined')module.exports={simplificar,buildPMOAjustado,zipCrear,zipLeer,crc32,donorInfo,alinear,pacSplit,pacBuild,parsePMO,toOBJ,readOBJ,buildPMO,tmhInfo,tmhDecode,tmhEncode};
