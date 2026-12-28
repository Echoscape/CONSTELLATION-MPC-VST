// Drawing helpers, and the registry that turns one description of a page into pictures (../images) and controls (../layout.json).
const W=1280,H=628,CLEAR='clear';
let c;                                                             // the canvas being drawn on
const images=new Map(),pages=[];let page;

// ---------------------------------------------------------------- registry
function img(name,w,h,draw,frames=1){if(!images.has(name))images.set(name,{name,w:Math.round(w),h:Math.round(h),frames,draw});return images.get(name)}
const thumbs=[];function thumb(name,w,h,draw){img(name,w,h,draw).thumb=true;thumbs.push(name)}
function add(o){page.items.push(o);return o}
const box=(x,y,w,h)=>({x:Math.round(x),y:Math.round(y),w:Math.round(w),h:Math.round(h)});
const at=(param,step,count)=>[param,step,count];                   // "only while this parameter is at this step"
function newPage(name,fn,sub,qlinks,bg){page={name,fn,sub,qlinks,items:[]};pages.push(page);img('bg_'+name.toLowerCase(),W,H,bg).opaque=true;add({t:'pic',img:'bg_'+name.toLowerCase(),...box(0,0,W,H)})}
function pic(name,x,y,w,h,draw,when){img(name,w,h,draw);add({t:'pic',img:name,...box(x,y,w,h),when})}
// a strip of pictures that follows a parameter
function follow(name,param,x,y,when){const o=images.get(name);add({t:'strip',img:name,frames:o.frames,param,...box(x,y,o.w,o.h),when})}
// touch areas: toggle(param) flips a switch, choose(param, step, count) picks one of several. On top of everything they cover.
const toggle=(param,x,y,w,h,when)=>add({t:'button',img:CLEAR,off:CLEAR,step:1,count:1,param,...box(x,y,w,h),when});
const choose=(param,step,count,x,y,w,h,when)=>add({t:'button',img:CLEAR,off:CLEAR,step,count,param,...box(x,y,w,h),when});
const value=(param,x,y,w,h,z,col,just='centre',when)=>add({t:'value',param,z,col,just,...box(x,y,w,h),when});
const label=(str,x,y,w,h,z,col,just='centre',when)=>add({t:'text',str,z,col,just,...box(x,y,w,h),when});
const menu=(param,x,y,w,h,z,col,just='centre',when)=>add({t:'menu',param,z,col,just,...box(x,y,w,h),when});
const drag=(param,x,y,w,h,z,col,when)=>add({t:'drag',param,z,col,...box(x,y,w,h),when});

function build(){pages.length=0;img(CLEAR,8,8,()=>{});definePages();defineThumbnails();return{thumbs,images:[...images.values()].filter(o=>!o.thumb).map(({name,w,h,frames,opaque})=>({name,w,h,frames,opaque:!!opaque})),pages,presets:PRESETS}}
async function render(name){await Promise.all(['40px Fed','600 40px Tit','700 40px Tit'].map(f=>document.fonts.load(f)));
 const o=images.get(name),k=document.createElement('canvas');k.width=o.w;k.height=o.h*o.frames;c=k.getContext('2d',{alpha:!o.opaque});
 for(let i=0;i<o.frames;i++){c.save();c.translate(0,i*o.h);c.beginPath();c.rect(0,0,o.w,o.h);c.clip();o.draw(i);c.restore()}
 return k.toDataURL('image/png').split(',')[1]}

// ---------------------------------------------------------------- drawing
function txt(s,x,y,z,col=IVORY,al='left',o={}){c.save();c.font=`${o.w||700} ${z}px ${o.f||'Tit'}`;c.textAlign=al;c.fillStyle=col;if(o.max)while(c.measureText(s).width>o.max){z--;c.font=`${o.w||700} ${z}px ${o.f||'Tit'}`}c.fillText(s,x,y);c.restore()}
const title=(s,x,y,z=46,al='left',col=IVORY,max)=>txt(s,x,y,z,col,al,{f:'Fed',w:400,max});
function rr(x,y,w,h,r){c.beginPath();c.roundRect(x,y,w,h,r)}
function plate(x,y,w,h,r=14,o={}){rr(x,y,w,h,r);c.fillStyle=o.fill||'rgba(3,20,25,.72)';c.fill();c.strokeStyle=o.line||rgba(BRASS,.5);c.lineWidth=o.lw||1.6;c.stroke()}
// a pane of cut glass: anything that is switched on
function glass(x,y,w,h,col,on=true,seed=1,r=12,glow=14){const q=rng(seed*77+5);c.save();if(on){c.shadowColor=col;c.shadowBlur=glow}rr(x,y,w,h,r);c.fillStyle=on?col:'rgba(3,20,25,.72)';c.fill();c.shadowBlur=0;
 if(on){c.clip();const p=[[x,y],[x+w,y],[x,y+h],[x+w,y+h]],n=Math.max(4,Math.min(16,w*h/3600));for(let i=0;i<n;i++)p.push([x+q()*w,y+q()*h]);for(let i=1;i<4;i++)p.push([x+w*i/4+q()*20-10,y],[x+w*i/4+q()*20-10,y+h]);
  triangles(p,t=>{path(t);c.fillStyle=q()>.5?`rgba(255,255,255,${q()*.2})`:`rgba(30,5,60,${q()*.16})`;c.fill();c.strokeStyle='rgba(43,26,16,.2)';c.lineWidth=1;c.stroke()})}
 c.restore();rr(x,y,w,h,r);c.strokeStyle=on?'#ffe9b5':rgba(BRASS,.5);c.lineWidth=on?3:1.6;c.stroke()}
function path(p){c.beginPath();p.forEach((v,j)=>c[j?'lineTo':'moveTo'](...v));c.closePath()}
function triangles(p,fn){const d=new Delaunator(p.flat()).triangles;for(let i=0;i<d.length;i+=3)fn([p[d[i]],p[d[i+1]],p[d[i+2]]])}
const onInk=col=>['#e8354f','#3d78ff','#a357ff'].includes(col)?'#ffffff':'#16071f';
const arrow=(x,y,s,k=1)=>{c.beginPath();c.moveTo(x+s*12*k,y);c.lineTo(x-s*10*k,y-20*k);c.lineTo(x-s*10*k,y+20*k);c.closePath();c.fillStyle=BRASS;c.fill()};
const down=(x,y,k=1)=>{c.beginPath();c.moveTo(x-11*k,y-6*k);c.lineTo(x+11*k,y-6*k);c.lineTo(x,y+8*k);c.closePath();c.fillStyle=BRASS;c.fill()};

// ---------------------------------------------------------------- controls
const PAD=14;                                                      // room for the glow round a button
// a button with its words in the picture; count 1 is a switch
function button(name,words,param,step,count,x,y,w,h,col,z=28,o={}){
 for(const on of [0,1])img(name+(on?'_on':'_off'),w+PAD*2,h+PAD*2,()=>{glass(PAD,PAD,w,h,col,on,o.seed||name.length,o.r||12);
  if(o.draw)o.draw(on);else txt(on||!o.off?words:o.off,PAD+w/2,PAD+h/2+z*.35,z,on?onInk(col):IVORY,'center',{max:w-16})});
 add({t:'button',img:name+'_on',off:name+'_off',step,count,param,...box(x-PAD,y-PAD,w+PAD*2,h+PAD*2),when:o.when})}

// Dials. The coloured ring is one small picture; a shared strip of dark covers on top hides the part that is not lit.
const A0=Math.PI*.75,A1=Math.PI*2.25,FR=31,ROOM=17;
function ring(R,k){const d=(R+ROOM)*2,name=`ring${R}_${k}`;img(name,d,d,()=>ringArt(R,JEWEL[k]));return name}
function ringArt(R,col){const x=R+ROOM,y=x;c.beginPath();c.arc(x,y,R,0,7);c.fillStyle='rgba(3,20,25,.8)';c.fill();c.strokeStyle=rgba(BRASS,.5);c.lineWidth=1.5;
 if(R>=60)for(let i=0;i<=20;i++){const u=A0+(A1-A0)*i/20,L=i%5?4:8;c.beginPath();c.moveTo(x+Math.cos(u)*(R-8),y+Math.sin(u)*(R-8));c.lineTo(x+Math.cos(u)*(R-8-L),y+Math.sin(u)*(R-8-L));c.stroke()}
 c.lineCap='round';c.strokeStyle=col;c.lineWidth=7;c.beginPath();c.arc(x,y,R,A0,A1);c.stroke()}
function cover(R,bi){const d=(R+ROOM)*2,name=`cover${R}${bi?'b':''}`;img(name,d,d,i=>{const x=R+ROOM,y=x,a=A0+(A1-A0)*i/(FR-1),m=(A0+A1)/2;
  c.save();c.lineWidth=10;c.strokeStyle='#1c4348';const arc=(u,v)=>{if(v-u<.001)return;c.beginPath();c.arc(x,y,R,u-(u==A0?.09:0),v+(v==A1?.09:0));c.stroke()};
  if(bi){arc(A0,Math.min(a,m));arc(Math.max(a,m),A1)}else arc(a,A1);
  glint(c,x+Math.cos(a)*R,y+Math.sin(a)*R,13,'#fffbe9','#ffe9b5',7);c.restore()},FR);return name}
// name goes under the dial, unless o.bare
function dial(param,name,x,y,R,k,o={}){const d=R+ROOM;
 if(o.view)follow(rings(R),o.view,x-d,y-d,o.first?undefined:o.when);else pic(ring(R,k),x-d,y-d,d*2,d*2,null,o.when);
 dialTop(param,x,y,R,o);if(name)label(name,x-90,y+R+6,180,34,o.nz||25,IVORY,'centre',o.when)}
function dialTop(param,x,y,R,o={}){const d=R+ROOM,z=o.z||(R>=60?26:21);value(param,x-R+4,y-18,R*2-8,36,z,IVORY,'centre',o.when);
 add({t:'knob',img:cover(R,o.bi),frames:FR,drag:'Vertical',param,...box(x-d,y-d,d*2,d*2),when:o.when})}
// all eight star colours in one strip, for the STAR page
function rings(R){const d=(R+ROOM)*2,name='rings'+R;img(name,d,d,i=>ringArt(R,JEWEL[i]),8);return name}

// a framed choice: tap it and the list opens. The frame is part of the background, see field().
function field(name,x,y,w,h,o={}){plate(x,y,w,h);txt(name,x+w/2,y+h*.36,24,SOFT,'center',{w:600});if(!o.drag)down(x+w-26,y+h*.64);else{arrow(x+24,y+h*.64,-1,.6);arrow(x+w-24,y+h*.64,1,.6)}}
const fieldMenu=(param,x,y,w,h,col,when)=>menu(param,x+4,y+4,w-8,h-8,34,col,'low',when);
const fieldDrag=(param,x,y,w,h,col,when)=>drag(param,x+44,y+h*.4,w-88,h*.56,34,col,when);
