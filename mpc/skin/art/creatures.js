// Stained-glass star creatures on a brass star chart
const INK='#04161b',IVORY='#fbf0d2',BRASS='#e3b660',SOFT='#a9c9c4';
const JEWEL=['#e8354f','#ff8426','#ffce33','#2fc56b','#1ecbd0','#3d78ff','#a357ff','#ff5aa6'];
function rng(s){return()=>{s=(s*1664525+1013904223)>>>0;return s/4294967296}}
const hex=h=>[1,3,5].map(i=>parseInt(h.slice(i,i+2),16));
const mix=(a,b,t)=>{a=hex(a);b=hex(b);return '#'+a.map((v,i)=>Math.round(v+(b[i]-v)*t).toString(16).padStart(2,'0')).join('')};
const rgba=(h,a)=>`rgba(${hex(h).join(',')},${a})`;
function ribbon(p,w){const L=[],R=[];p.forEach((q,i)=>{const a=p[Math.max(0,i-1)],b=p[Math.min(p.length-1,i+1)],t=Math.atan2(b[1]-a[1],b[0]-a[0])+Math.PI/2,k=typeof w=='function'?w(i/(p.length-1)):w;L.push([q[0]+Math.cos(t)*k,q[1]+Math.sin(t)*k]);R.unshift([q[0]-Math.cos(t)*k,q[1]-Math.sin(t)*k])});return L.concat(R)}
const spikes=(n,a,b,cx=50,cy=50,o=-Math.PI/2)=>[...Array(n*2)].map((_,i)=>{const r=i%2?b:a,t=o+i*Math.PI/n;return [cx+Math.cos(t)*r,cy+Math.sin(t)*r]});
// parts: glass panes. lines: loose gold threads. eyes: bright stars
const FIG={
 Bass:{parts:[[[3,54],[9,40],[24,29],[45,27],[63,35],[76,47],[81,36],[72,20],[86,25],[99,13],[95,33],[90,48],[83,63],[67,75],[45,79],[23,75],[8,65]],[[36,76],[46,96],[56,77]]],lines:[[[3,54],[20,62],[44,64],[64,60]],[[26,26],[24,12],[16,6]],[[24,12],[33,5]]],eyes:[[19,50]]},
 Lead:{parts:[[[50,34],[62,36],[73,20],[99,6],[94,32],[80,49],[63,57],[59,70],[68,94],[50,84],[32,94],[41,70],[37,57],[20,49],[6,32],[1,6],[27,20],[38,36]],[[50,2],[62,9],[65,22],[59,34],[50,43],[41,34],[35,22],[38,9]]],lines:[],eyes:[[43,19],[57,19]]},
 Pluck:{parts:[[[12,6],[22,8],[27,86],[14,94]],[[12,6],[32,17],[54,10],[76,13],[93,4],[91,20],[68,27],[42,28],[22,22]],[[92,18],[80,22],[26,82],[14,94],[36,92]]],lines:[[[34,26],[34,73]],[[44,27],[44,62]],[[54,26],[54,51]],[[64,26],[64,40]]],eyes:[]},
 Pad:{parts:[[[8,48],[14,27],[30,10],[50,4],[70,10],[86,27],[92,48],[77,44],[64,51],[50,45],[36,51],[23,44]]],lines:[[[23,44],[18,62],[26,78],[20,94]],[[36,51],[42,66],[35,82],[41,97]],[[50,45],[50,64],[56,80],[50,92]],[[64,51],[60,68],[68,82],[63,98]],[[77,44],[82,62],[75,78],[82,92]]],eyes:[[40,30],[60,30]]},
 Keys:{parts:[[[10,46],[22,8],[94,30],[92,48]],[[4,54],[96,54],[96,68],[4,68]],[[12,70],[20,70],[18,94],[14,94]],[[80,70],[88,70],[86,94],[82,94]]],lines:[[[4,58],[96,58]]],keys:1,eyes:[]},
 Bell:{parts:[[[50,3],[57,13],[71,22],[77,44],[80,62],[93,78],[7,78],[20,62],[23,44],[29,22],[43,13]],[[50,80],[59,88],[50,98],[41,88]]],lines:[[[20,62],[80,62]]],eyes:[]},
 Chord:{parts:[[[5,26],[27,50],[50,10],[73,50],[95,26],[86,74],[14,74]],[[14,78],[86,78],[84,92],[16,92]]],lines:[],eyes:[[5,22],[50,6],[95,22]]},
 Arp:{parts:[ribbon([[8,92],[14,74],[34,80],[36,60],[56,66],[56,44],[74,48],[72,28]],t=>3+t*4),[[72,30],[60,16],[70,4],[84,4],[93,16],[82,30]]],lines:[[[77,4],[77,-4],[72,-9]],[[77,-4],[83,-9]]],eyes:[[71,15],[83,15]]},
 Brass:{parts:[spikes(11,49,36),[[50,24],[68,32],[73,50],[62,68],[50,76],[38,68],[27,50],[32,32]]],lines:[[[50,54],[50,64],[41,69]],[[50,64],[59,69]]],eyes:[[40,45],[60,45]]},
 Strings:{parts:[[[10,25],[20,15],[31,14],[39,22],[36,35],[31,47],[36,56],[54,46],[74,36],[97,24],[93,50],[78,72],[52,82],[27,78],[14,64],[15,48],[25,33],[24,26]]],lines:[[[36,56],[56,64],[78,56]]],eyes:[[28,21]]},
 Guitar:{parts:[[[43,1],[57,1],[55,13],[54,42],[68,42],[73,52],[67,62],[79,74],[74,91],[50,98],[26,91],[21,74],[33,62],[27,52],[32,42],[46,42],[45,13]]],lines:[[[48,8],[48,84]],[[52,8],[52,84]],[[40,84],[60,84]]],eyes:[]},
 Vocal:{parts:[[[4,30],[17,25],[25,13],[39,11],[50,21],[60,37],[78,46],[99,42],[89,56],[72,65],[56,77],[38,76],[25,63],[20,46],[17,35]]],lines:[[[44,77],[42,94],[34,97]],[[54,77],[55,94],[47,97]],[[34,40],[52,58],[70,56]]],eyes:[[31,24]]},
 Synth:{parts:[[[8,4],[34,27],[50,30],[66,27],[92,4],[90,46],[72,70],[50,95],[28,70],[10,46]]],lines:[[[10,46],[34,56],[50,84],[66,56],[90,46]]],eyes:[[33,48],[67,48]]},
 FX:{parts:[spikes(5,30,14,30,68),[[44,50],[97,3],[66,42]],[[50,62],[98,34],[60,74]],[[30,42],[60,4],[42,46]]],lines:[],eyes:[]},
 Other:{parts:[spikes(8,49,23)],lines:[],eyes:[]},
 Any:{parts:[spikes(4,49,13),spikes(4,30,9,50,50,-Math.PI/4)],lines:[],eyes:[]}};
function inside(p,x,y){let c=false;for(let i=0,j=p.length-1;i<p.length;j=i++){const[a,b]=p[i],[d,e]=p[j];if((b>y)!=(e>y)&&x<(d-a)*(y-b)/(e-b)+a)c=!c}return c}
function glint(c,x,y,R,col='#fff',glow=BRASS,blur=R*2.4){c.save();c.translate(x,y);c.shadowColor=glow;c.shadowBlur=blur;c.fillStyle=col;c.beginPath();
 for(let i=0;i<8;i++){const t=i*Math.PI/4,r=i%2?R*.2:R;c[i?'lineTo':'moveTo'](Math.cos(t)*r,Math.sin(t)*r)}c.closePath();c.fill();c.beginPath();c.arc(0,0,R*.32,0,7);c.fill();c.restore()}
// state: 0 unlit, 1 glass, 2 playing
function creature(c,name,x,y,S,col,state=1,reach){const f=FIG[name],k=S/100,r=rng(name.length*977+name.charCodeAt(0)*31+name.charCodeAt(1)),T=p=>[x+p[0]*k,y+p[1]*k];
 const path=p=>{c.beginPath();p.forEach((q,i)=>c[i?'lineTo':'moveTo'](...T(q)));c.closePath()};
 c.save();c.lineJoin='round';c.lineCap='round';
 if(state){c.save();const g=c.createRadialGradient(x+S/2,y+S/2,S*.1,x+S/2,y+S/2,S*(reach||(state==2?1.02:.8)));g.addColorStop(0,rgba(col,state==2?.75:.34));g.addColorStop(1,rgba(col,0));c.fillStyle=g;c.fillRect(x-S*.6,y-S*.6,S*2.2,S*2.2);c.restore()}
 const lead=state?(state==2?'#fff3cf':BRASS):S<80?'rgba(190,220,214,.85)':'rgba(169,201,196,.55)';
 for(const p of f.parts){
  if(state){const pts=p.slice(),xs=p.map(q=>q[0]),ys=p.map(q=>q[1]),x0=Math.min(...xs),x1=Math.max(...xs),y0=Math.min(...ys),y1=Math.max(...ys);
   const want=Math.min(16,Math.round((x1-x0)*(y1-y0)/330));for(let i=0,n=0;i<400&&n<want;i++){const q=[x0+r()*(x1-x0),y0+r()*(y1-y0)];if(inside(p,...q)&&pts.every(o=>Math.hypot(o[0]-q[0],o[1]-q[1])>9)){pts.push(q);n++}}
   const d=new Delaunator(pts.flat()).triangles;c.save();path(p);c.clip();c.fillStyle=mix(col,INK,.35);c.fillRect(x-S,y-S,S*3,S*3);
   for(let i=0;i<d.length;i+=3){const t=[pts[d[i]],pts[d[i+1]],pts[d[i+2]]],m=[(t[0][0]+t[1][0]+t[2][0])/3,(t[0][1]+t[1][1]+t[2][1])/3];
    const l=(1-m[1]/100)*.55+r()*.45;let a=l>.5?mix(col,'#fff6d8',(l-.5)*(state==2?1.5:1.05)):mix(col,'#12063a',(.5-l)*1.15);
    const q=t.map(T),g=c.createLinearGradient(...q[0],...q[1]);g.addColorStop(0,a);g.addColorStop(1,mix(a,r()>.5?'#ffffff':'#1a0b44',.2));
    c.beginPath();q.forEach((v,j)=>c[j?'lineTo':'moveTo'](...v));c.closePath();c.fillStyle=g;c.fill();c.strokeStyle=rgba(state==2?'#fff3cf':'#2b1a10',state==2?.5:.75);c.lineWidth=Math.max(1,S*.009);c.stroke()}
   c.restore()}
  path(p);if(!state)c.setLineDash(S<80?[1,4]:[S*.012,S*.035]);c.strokeStyle=lead;c.lineWidth=state?S*.02:Math.max(1.8,S*.014);if(state==2){c.shadowColor=col;c.shadowBlur=20}c.stroke();c.setLineDash([]);c.shadowBlur=0}
 c.strokeStyle=lead;c.lineWidth=S*.014;for(const l of f.lines){c.beginPath();l.forEach((q,i)=>c[i?'lineTo':'moveTo'](...T(q)));c.stroke()}
 if(f.keys)for(let i=0;i<14;i++){c.beginPath();c.moveTo(...T([10+i*6.2,58]));c.lineTo(...T([10+i*6.2,68]));c.stroke()}
 const st=[];f.parts.forEach(p=>p.forEach((q,i)=>{if(p.length<9?1:i%(p.length>18?3:2)==0)st.push(q)}));f.lines.forEach(l=>st.push(l[l.length-1]));
 for(const q of st){const[u,v]=T(q);if(state)glint(c,u,v,S*(state==2?.055:.036),'#fffbe9');else{c.fillStyle='rgba(210,230,226,.8)';c.beginPath();c.arc(u,v,S*.014,0,7);c.fill()}}
 for(const q of f.eyes){const[u,v]=T(q);if(state){c.fillStyle='#1a0b2c';c.beginPath();c.arc(u,v,S*.05,0,7);c.fill()}glint(c,u,v,S*(state?.05:.03),'#fff')}
 c.restore()}
function sky(c,w,h,seed=3,cx=.5,cy=1.25){const g=c.createLinearGradient(0,0,0,h);g.addColorStop(0,'#04141a');g.addColorStop(.6,'#073038');g.addColorStop(1,'#0d5055');c.fillStyle=g;c.fillRect(0,0,w,h);const r=rng(seed);
 for(let i=0;i<9;i++){const X=r()*w,Y=r()*h,R=180+r()*260,q=c.createRadialGradient(X,Y,0,X,Y,R),k=['#0e6a6a','#5a2560','#0c4f66'][i%3];q.addColorStop(0,rgba(k,.28));q.addColorStop(1,rgba(k,0));c.fillStyle=q;c.fillRect(0,0,w,h)}
 // engraved star-chart rings
 c.save();c.translate(w*cx,h*cy);c.strokeStyle=rgba(BRASS,.17);c.lineWidth=1.4;for(const R of [330,352,500,640,656,800,960]){c.beginPath();c.arc(0,0,R,0,7);c.stroke()}
 for(let i=0;i<360;i+=2){const t=i*Math.PI/180,L=i%10?9:20;c.beginPath();c.moveTo(Math.cos(t)*330,Math.sin(t)*330);c.lineTo(Math.cos(t)*(330+L),Math.sin(t)*(330+L));c.moveTo(Math.cos(t)*640,Math.sin(t)*640);c.lineTo(Math.cos(t)*(640+L*.8),Math.sin(t)*(640+L*.8));c.stroke()}
 for(let i=0;i<24;i++){const t=i*Math.PI/12;c.beginPath();c.moveTo(Math.cos(t)*352,Math.sin(t)*352);c.lineTo(Math.cos(t)*1000,Math.sin(t)*1000);c.stroke()}c.restore();
 for(let i=0;i<230;i++){c.fillStyle=rgba(r()>.8?BRASS:'#dff3ee',.15+r()*.5);c.beginPath();c.arc(r()*w,r()*h,.5+r()*1.2,0,7);c.fill()}}
