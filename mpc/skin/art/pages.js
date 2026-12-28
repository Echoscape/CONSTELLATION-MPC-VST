// The pages of Constellation. Each star slot has its own jewel colour, and its creature shows what kind of sound it holds.
const KINDS=['Any','Bass','Lead','Pluck','Pad','Keys','Bell','Chord','Arp','Brass','Strings','Guitar','Vocal','Synth','FX','Other'];
const PRESETS=['Galaxy Bells','Chiptune Rush','Hyperpop Sparkle','Slushwave Dream','PlugnB Keys','Future R&B Pluck','K-pop Bright Arp','Velocity Zones','Bar by Bar','Lo-fi Toybox','Stacked Nebula','Glitch Ratchets','Init','Bass: Sub Deep','Bass: Reese Rumble','Bass: Acid Line','Bass: Pluck Groove','808: Boom Glide','808: Punch Slide','808: Dirty Trap','808: Hyperpop Blown','Piano: Grand Room','Piano: Lo-fi Tape','Piano: Toy Box','Keys: Neo Soul EP','Bell: Tubular Hall','Bell: Crystal Shimmer','Bell: Music Box Lullaby','Pluck: Bright Stack','Pluck: Koto Garden','Pluck: Future Arp','Lead: Sync Scream','Pad: Nebula Wash','Chip: NES Hero Lead','Chip: Game Boy Arp','Chip: Boss Battle','Chip: 8-bit Bells','Chip: Arcade Bass','Chip: Pixel Trills','Chip: Overworld Theme'];
const slots=[0,1,2,3,4,5,6,7],S=n=>`S${n+1} `;
const Q=(...a)=>a;                                                 // Q-Links, top row of knobs first

function definePages(){
 // ------------------------------------------------ creatures
 const big=164,mini=74;
 for(const i of slots){img('star'+i,big,big,k=>creature(c,KINDS[k],7,7,150,JEWEL[i],1,.54),16);img('mini'+i,mini,mini,k=>creature(c,KINDS[k],8,8,58,JEWEL[i],1,.62),16)}
 img('star_off',big,big,k=>creature(c,KINDS[k],7,7,150,BRASS,0),16);img('mini_off',mini,mini,k=>creature(c,KINDS[k],8,8,58,BRASS,0),16);
 // the light over a star that is playing, fading out
 img('blaze',240,240,k=>{if(!k)return;const a=k/7,g=c.createRadialGradient(120,120,8,120,120,118);g.addColorStop(0,`rgba(255,250,226,${.62*a})`);g.addColorStop(.45,`rgba(255,226,150,${.3*a})`);g.addColorStop(1,'rgba(255,226,150,0)');c.fillStyle=g;c.fillRect(0,0,240,240);
  c.globalAlpha=a;for(const[x,y,R]of[[52,70,20],[190,58,26],[176,180,18],[66,176,14]])glint(c,x,y,R*(.6+.4*a),'#fffbe9','#ffce33')},8);
 img('comet',150,84,()=>{const g=c.createLinearGradient(0,0,130,0);g.addColorStop(0,'rgba(255,246,216,0)');g.addColorStop(1,'rgba(255,246,216,.95)');c.fillStyle=g;c.beginPath();c.moveTo(4,34);c.quadraticCurveTo(76,0,128,42);c.lineTo(116,60);c.quadraticCurveTo(70,14,4,34);c.fill();glint(c,122,52,24,'#fffbe9',JEWEL[2],10)});

 // ------------------------------------------------ SKY
 const mid=i=>[161+(i%4)*317-(i%4==3?6:0),i<4?(i%2?98:118):(i%2?328:348)];
 newPage('SKY',0,0,Q('Cutoff','Space','Change Chance','Dice Amount','Preset','Pick Mode','Change Every','Stack','Reverb Mix','Delay Mix','Rnd Pitch','Rnd Octave','Level','Output','Freeze','XY Strip'),()=>{sky(c,W,H);
  c.strokeStyle=rgba(BRASS,.6);c.lineWidth=2;c.setLineDash([2,9]);c.lineCap='round';c.beginPath();[0,1,2,3,7,6,5,4].forEach((i,k)=>c[k?'lineTo':'moveTo'](...mid(i)));c.stroke();c.setLineDash([]);
  plate(238,512,560,92);txt('PRESET',518,541,22,SOFT,'center',{w:600});arrow(270,558,-1,1.1);arrow(766,558,1,1.1);
  glass(818,506,434,104,JEWEL[1],true,4,18);title('New sky',1035,575,56,'center','#1d0820')});
 img('preset_name',392,56,i=>title(PRESETS[i],196,41,40,'center',IVORY,384),40);
 for(const i of slots){const[x,y]=mid(i),on=[at(`Vis Lit ${i+1}`,1,2)],off=[at(`Vis Lit ${i+1}`,0,2)];
  follow('star'+i,`Vis Figure ${i+1}`,x-82,y-82,on);follow('star_off',`Vis Figure ${i+1}`,x-82,y-82,off);
  follow('blaze',`Vis Slot ${i+1}`,x-120,y-116);
  pic('comet',x-208,y-96,150,84,null,[at('Vis Now',i+1,9)]);
  value(S(i)+'Sound',x-150,y+80,300,42,27,IVORY,'centre',on);value(S(i)+'Sound',x-150,y+80,300,42,27,'rgba(169,201,196,.8)','centre',off)}
 for(const i of slots){const[x,y]=mid(i);toggle(`Star Tap ${i+1}`,x-140,y-104,280,220)}   // after every picture, so that no picture takes their taps
 button('hold','HOLD','Freeze',1,1,28,512,190,92,JEWEL[4],32);
 follow('preset_name','Preset',322,548);menu('Preset',322,516,392,88,0,IVORY);
 toggle('Preset Back',238,506,84,104);toggle('Preset Forward',714,506,84,104);toggle('New Sky',818,500,434,116);

 // ------------------------------------------------ ROLL
 const cards=[['New stars','eight new sounds','Bell',0,'New Stars'],['New drift','how notes vary','Pad',4,'New Drift'],['New space','the effects','FX',5,'New Space'],['New sky','all of it','Any',1,'New Sky']];
 newPage('ROLL',0,1,Q('Dice Amount','Dice Source','Dice Category'),()=>{sky(c,W,H,9,.5,.5);title('What should change?',40,62);
  cards.forEach(([a,b,f,k],i)=>{const x=36+i*305;plate(x,88,293,268,18);creature(c,f,x+82,104,128,JEWEL[k],1);title(a,x+146,288,40,'center');txt(b,x+146,328,26,SOFT,'center',{w:600})});
  field('Roll from',240,392,320,104);field('Sound type',240,508,320,104);plate(580,392,666,220);txt('Tap a star to keep its sound',913,430,26,SOFT,'center',{w:600})});
 cards.forEach((k,i)=>toggle(k[4],36+i*305,88,293,268));
 dial('Dice Amount','How much',122,486,62,1);
 fieldMenu('Dice Source',240,392,320,104,JEWEL[2]);fieldMenu('Dice Category',240,508,320,104,JEWEL[4]);
 for(const i of slots){const x=596+i*81,y=1,on=[at(S(i)+'Lock',1,2)],off=[at(S(i)+'Lock',0,2)];
  follow('mini'+i,`Vis Figure ${i+1}`,x+2,450,on);follow('mini_off',`Vis Figure ${i+1}`,x+2,450,off);label('KEEP',x-4,538,86,40,23,IVORY,'centre',on);label('roll',x-4,538,86,40,23,SOFT,'centre',off);toggle(S(i)+'Lock',x,440,80,164)}

 // ------------------------------------------------ STAR
 newPage('STAR',1,0,Q(...slots.map(i=>S(i)+'Weight'),...slots.map(i=>S(i)+'Level')),()=>{sky(c,W,H,5,.17,.52);field('Sound type',440,128,398,100);field('Sound',850,128,398,100,{drag:1})});
 // The portrait is a window: the sky with a creature cut into it, over a sheet of the star's colour.
 const PX=52,PY=56,PS=336;
 img('sheet',8,8,i=>{c.fillStyle=i<8?JEWEL[i]:'#123b40';c.fillRect(0,0,8,8)},16);
 img('window',PS,PS,k=>{c.save();c.translate(-PX,-PY);sky(c,W,H,5,.17,.52);c.restore();pane(KINDS[k],24,24,PS-48)},16);
 add({t:'strip',img:'sheet',frames:16,param:'Vis Portrait Colour',...box(PX+1,PY+1,PS-2,PS-2)});follow('window','Vis Portrait',PX,PY);
 for(const i of slots){const x=440+i*102;pic('frame'+i,x-PAD,14-PAD,96+PAD*2,96+PAD*2,()=>{glass(PAD,PAD,96,96,'#0b4a50',true,i+1,14,18);rr(PAD,PAD,96,96,14);c.strokeStyle=JEWEL[i];c.lineWidth=5;c.stroke()},[at('Star View',i,8)]);
  follow('mini'+i,`Vis Figure ${i+1}`,x+11,25,[at(`Vis Lit ${i+1}`,1,2)]);follow('mini_off',`Vis Figure ${i+1}`,x+11,25,[at(`Vis Lit ${i+1}`,0,2)])}
 for(const i of slots)choose('Star View',i,8,437+i*102,8,102,108)
 img('playing',172+PAD*2,92+PAD*2,k=>{glass(PAD,PAD,172,92,JEWEL[k%8],k<8,3);txt(k<8?'PLAYING':'RESTING',PAD+86,PAD+57,30,k<8?onInk(JEWEL[k%8]):IVORY,'center',{max:156})},16);follow('playing','Vis Portrait Colour',44-PAD,508-PAD);
 [['Chance',0],['Level',0],['Pan',1],['Tune',1],['Fine',1],['Start',0],['Root',0]].forEach(([n],i)=>{const x=540+(i%4)*204,y=i<4?314:500;follow(rings(62),'Star View',x-79,y-79);label(n,x-90,y+67,180,36,26,IVORY)});
 for(const i of slots){const v=[at('Star View',i,8)],col=JEWEL[i];
  value(S(i)+'Sound',20,398,400,60,38,IVORY,'centre',v);value(S(i)+'Info',20,452,400,44,25,SOFT,'centre',v);
  toggle(S(i)+'On',44,508,172,92,v);button('keep'+i,'KEEP',S(i)+'Lock',1,1,228,508,172,92,col,30,{when:v});button('reverse'+i,'REVERSE',S(i)+'Reverse',1,1,1064,454,176,92,col,28,{when:v});
  fieldMenu(S(i)+'Category',440,128,398,100,col,v);fieldDrag(S(i)+'Sound',850,128,398,100,col,v);
  [['Weight',0],['Level',0],['Pan',1],['Tune',1],['Fine',1],['Start',0],['Root',0]].forEach(([n,bi],k)=>dialTop(S(i)+n,540+(k%4)*204,k<4?314:500,62,{bi,when:v}))}

 // ------------------------------------------------ PADS
 const corner=[['Pad Top Left',0,0],['Pad Top Right',1,0],['Pad Low Left',0,1],['Pad Low Right',1,1]],BX=30,BY=24,BW=700,BH=580;
 newPage('PADS',1,1,Q('MPCe Pads','Pad Style','MPE Press On',null,'Pad Top Left','Pad Top Right','Pad Low Left','Pad Low Right'),()=>{sky(c,W,H,31,.3,.5);
  corner.forEach(([,a,b])=>plate(BX+a*(BW/2+6),BY+b*(BH/2+6),BW/2-6,BH/2-6,26,{lw:2.4}));corner.forEach(([,a,b])=>down(BX+a*(BW/2+6)+BW/2-44,BY+b*(BH/2+6)+246));
  title('Every pad has four corners',764,62,40);['Each corner plays its own star.','Tap a corner to choose which.'].forEach((s,i)=>txt(s,764,104+i*34,25,SOFT,'left',{w:600}));
  plate(760,484,492,120,14);txt('No corners? Switch MPE on',784,528,25,IVORY,'left',{w:600});txt("in this track's settings on the MPC.",784,564,25,SOFT,'left',{w:600})});
 img('corner',104,104,k=>{if(!k){c.save();c.translate(2,18);c.scale(.66,.66);c.drawImage(cometArt(),0,0);c.restore();return}k--;creature(c,KINDS[k%16],8,8,88,JEWEL[k>>4],1,.62)},129);
 corner.forEach(([n,a,b],i)=>{const x=BX+a*(BW/2+6),y=BY+b*(BH/2+6),w=BW/2-6,h=BH/2-6;
  pic('corner_lit',x-6,y-6,w+12,h+12,()=>{rr(6,6,w,h,26);c.shadowColor=JEWEL[2];c.shadowBlur=10;c.fillStyle='rgba(255,206,51,.3)';c.fill();c.shadowBlur=0;c.strokeStyle='#fff3cf';c.lineWidth=5;c.stroke()},[at('Vis Pad Corner',i+2,6)]);
  follow('corner','Vis '+n,x+(w-104)/2,y+50);menu(n,x,y,w,h,32,IVORY,'low')});
 img('puck',84,84,()=>glint(c,42,42,30,'#fffbe9',JEWEL[2],12));
 add({t:'xy',px:'Vis Pad X',py:'Vis Pad Y',img:'puck',shield:1,...box(BX,BY,BW,BH),when:[['Vis Pad Corner',2,5,6]]});
 button('pads','PADS ON','MPCe Pads',1,1,764,164,488,100,JEWEL[2],40,{off:'PADS OFF',r:18,seed:9});
 [['hit','Hit','where you land picks the star'],['slide','Slide','roll to a corner to add its star']].forEach(([id,a,b],i)=>button('style_'+id,'','Pad Style',i,2,764+i*250,288,238,86,JEWEL[4],34,{draw:on=>{txt(a,PAD+119,PAD+40,32,on?onInk(JEWEL[4]):IVORY,'center');txt(b,PAD+119,PAD+68,20,on?onInk(JEWEL[4]):SOFT,'center',{w:600,max:222})}}));
 button('press','PRESS HARDER TO WOBBLE','MPE Press On',1,1,764,394,488,72,JEWEL[7],27);

 // ------------------------------------------------ PICK
 const modes=[['Random',[0,5,2,7,3]],['No repeat',[1,6,3,0,5]],['Shuffle',[3,0,6,2,5]],['Cycle up',[0,1,2,3,4,5,6,7]],['Cycle down',[7,6,5,4,3,2,1,0]],['Ping-pong',[0,2,4,6,4.01,2.01]],['Weighted',[1,4,1.01,6]],['By velocity',[0,3,7]],['By key',[0,2,5,7]],['Wander',[3,4,3.01,2,3.02]],['Bar shuffle',[2,7,0,4]]];
 newPage('PICK',2,0,Q('Pick Mode','Change Every','Stack','Change Chance'),()=>{sky(c,W,H,11,.33,.5);title('How the comet picks the next star',34,56,42);field('New star every',876,78,376,112);txt('Stars at once',1064,230,26,SOFT,'center',{w:600})});
 modes.forEach(([n,p],i)=>{const lo=i>7,w=lo?267:198,x=lo?30+(i-8)*277.5:30+i%4*208,y=78+(i/4|0)*180,o=(w-198)/2;
  const pt=k=>{const j=Math.floor(k),t=Math.PI*(1.12+j*.108);return i==7?[26+j*21,104-j*10]:i==8?[26+j*21,62]:i==10?[26+j*21,j%2?44:88]:[99+Math.cos(t)*78,112+Math.sin(t)*84+(j%2)*14]};
  button('pick'+i,n,'Pick Mode',i,11,x,y,w,170,JEWEL[5],28,{r:16,seed:i+2,draw:on=>{c.translate(PAD+o,PAD);c.strokeStyle=on?'#ffffff':BRASS;c.lineWidth=3;c.lineJoin='round';c.beginPath();p.forEach((k,j)=>c[j?'lineTo':'moveTo'](...pt(k)));c.stroke();
   for(let j=0;j<8;j++){const hit=p.some(k=>Math.floor(k)==j);c.fillStyle=on?(hit?'#fff':'rgba(255,255,255,.4)'):hit?'#fff6d8':'rgba(169,201,196,.5)';c.beginPath();c.arc(...pt(j),i==6?(j==1?11:j==4?7:4):hit?7:4,0,7);c.fill()}txt(n,99,154,28,IVORY,'center')}})});
 fieldMenu('Change Every',876,78,376,112,JEWEL[5]);
 [1,2,3,4].forEach((n,i)=>button('stack'+n,''+n,'Stack',i,4,876+i*96,248,88,82,JEWEL[5],36,{seed:n+3}));
 dial('Change Chance','Change chance',1064,440,62,5);label('Lower: it stays on a star longer',876,546,376,40,24,SOFT);

 // ------------------------------------------------ DRIFT
 const drifts=[['Pitch','Rnd Pitch',0],['Octave','Rnd Octave',0],['Level','Rnd Level',1],['Pan','Rnd Pan',1],['Start','Rnd Start',2],['Reverse','Rnd Reverse',2],['Filter','Rnd Filter',3],['Attack','Rnd Attack',3],['Decay','Rnd Decay',4],['Timing','Rnd Timing',4],['Crush','Rnd Crush',5],['Echo','Rnd Delay Throw',5],['Glide','Rnd Glide',6],['Repeats','Ratchet Chance',7]];
 newPage('DRIFT',2,1,Q(...drifts.map(d=>d[1]),'Ratchet Rate','Ratchet Count'),()=>{sky(c,W,H,13,.5,-.2);title('How much each note drifts',34,56,42);plate(30,78,1220,390,18,{fill:'#062127'});
  drifts.forEach(([n,,k],i)=>{const x=76+i*86.5;c.strokeStyle=JEWEL[k];c.lineWidth=6;c.lineCap='round';c.beginPath();c.moveTo(x,146);c.lineTo(x,392);c.stroke();txt(n,x,444,25,IVORY,'center',{w:600,max:84})});
  field('Octave range',30,488,396,116);field('Repeat speed',442,488,396,116);field('Repeat count',854,488,396,116)});
 img('drift',84,290,i=>{const y=18+246*(1-i/(FR-1));c.lineCap='butt';if(i<FR-1){c.strokeStyle='#062127';c.lineWidth=12;c.beginPath();c.moveTo(42,6);c.lineTo(42,y+(i?0:8));c.stroke();c.strokeStyle='rgba(169,201,196,.28)';c.lineWidth=2;c.beginPath();c.moveTo(42,18);c.lineTo(42,y);c.stroke()}
  if(i)glint(c,42,y,22,'#fffbe9','#ffe9b5',18);else{c.fillStyle='#07272d';c.strokeStyle=SOFT;c.lineWidth=3;c.beginPath();c.arc(42,y,10,0,7);c.fill();c.stroke()}},FR);
 drifts.forEach(([,p],i)=>{const x=76+i*86.5;value(p,x-43,88,86,40,23,IVORY);add({t:'knob',img:'drift',frames:FR,drag:'Vertical',param:p,...box(x-42,128,84,290)})});
 fieldMenu('Octave Range',30,488,396,116,JEWEL[0]);fieldMenu('Ratchet Rate',442,488,396,116,JEWEL[7]);fieldMenu('Ratchet Count',854,488,396,116,JEWEL[7]);

 // ------------------------------------------------ STEPS
 const TYPES=['Rest','On','Accent','Tie','Oct +','Oct -','Repeat','Fifth'],rise=[0,140,140,140,56,228,140,94];
 newPage('STEPS',3,0,Q('Arp Gate','Arp Swing','Arp Accent','Arp Octaves','Arp Mode','Arp Rate','Arp Steps','Arp Ratchet','Arp On','Arp Latch','Arp New Slot'),()=>{sky(c,W,H,17,.5,1.35);field('Order',232,16,250,82);field('Speed',496,16,220,82);field('Length',730,16,200,82)});
 for(const q of [0,1,2,3])img('step'+q,76,334,k=>{const type=k%8,state=k>>3,now=state==1,x=2,y=2,w=72,X=38,col=JEWEL[q*2],top=rise[type];
  if(state==2)c.globalAlpha=.32;plate(x,y,w,330,10,{fill:now?rgba(col,.45):q&1?'rgba(3,20,25,.72)':'rgba(8,44,50,.72)',line:now?'#ffe9b5':rgba(BRASS,.35),lw:now?4:1.4});
  if(!type){c.strokeStyle='rgba(169,201,196,.6)';c.lineWidth=3;c.beginPath();c.arc(X,262,9,0,7);c.stroke()}else{c.strokeStyle=col;c.lineWidth=6;c.lineCap='round';c.beginPath();c.moveTo(X,278);c.lineTo(X,top);c.stroke();
   if(type==6){glint(c,X-14,top+18,17,'#fffbe9',col,8);glint(c,X+14,top-6,17,'#fffbe9',col,8)}else if(type==3){c.strokeStyle='#fffbe9';c.lineWidth=8;c.beginPath();c.moveTo(X-32,top);c.lineTo(X+24,top);c.stroke()}else{glint(c,X,top,type==2?34:25,'#fffbe9',col,type==2?6:14);if(type==2)glint(c,X,top,20,'#fff',col,6)}}
  txt(TYPES[type],X,320,24,type?IVORY:SOFT,'center',{max:66})},24);
 for(let i=0;i<16;i++){const x=28+i*76.6;follow('step'+(i>>2),`Vis Step ${i+1}`,x-2,110);toggle(`Step Tap ${i+1}`,x-2,110,76,334)}
 const nums=()=>{for(let i=0;i<16;i++)txt(''+(i+1),36+i*76.6,20,22,SOFT,'center',{w:600})};img('step_numbers',1224,24,nums);
 const taps=page.items.filter(o=>o.param&&o.param.startsWith('Step Tap'));page.items=page.items.filter(o=>!taps.includes(o));pic('step_numbers',28,120,1224,24,nums);page.items.push(...taps);
 button('arp','ARP ON','Arp On',1,1,28,16,190,82,JEWEL[3],30,{off:'ARP OFF',seed:6});
 fieldMenu('Arp Mode',232,16,250,82,JEWEL[3]);fieldMenu('Arp Rate',496,16,220,82,JEWEL[3]);fieldMenu('Arp Steps',730,16,200,82,JEWEL[3]);
 button('tap_onoff','ON / OFF','Step Tap Mode',0,2,944,16,150,82,JEWEL[3],26,{seed:8});button('tap_cycle','CYCLE','Step Tap Mode',1,2,1102,16,150,82,JEWEL[3],26);
 [['Gate','Arp Gate'],['Swing','Arp Swing'],['Accent','Arp Accent'],['Octaves','Arp Octaves'],['Repeats','Arp Ratchet']].forEach(([n,p],i)=>dial(p,n,96+i*150,518,48,3));
 button('latch','LATCH','Arp Latch',1,1,790,478,220,100,JEWEL[3],30);button('newslot','STAR PER STEP','Arp New Slot',1,1,1026,478,226,100,JEWEL[3],28,{seed:9});

 // ------------------------------------------------ TONE
 const TX=30,TY=24,TW=580,TH=486;
 newPage('TONE',4,0,Q('Cutoff','Space','Resonance','Filter Env','Attack','Decay','Sustain','Release','Glide','Velocity','Transpose','Level','Filter Drive','Filter Decay','Filter Type','Voice Mode'),()=>{sky(c,W,H,19,.27,.5);
  c.save();rr(TX,TY,TW,TH,20);c.clip();const g=c.createLinearGradient(TX,0,TX+TW,0);g.addColorStop(0,'#1a0f3a');g.addColorStop(.5,'#8a2a6a');g.addColorStop(1,'#ffb347');c.fillStyle=g;c.fillRect(TX,TY,TW,TH);
  const p=[],q=rng(8);for(let i=0;i<=8;i++)for(let j=0;j<=6;j++)p.push([TX+i*TW/8+(i%8?q()*50-25:0),TY+j*TH/6+(j%6?q()*50-25:0)]);
  triangles(p,t=>{const v=((t[0][1]+t[1][1]+t[2][1])/3-TY)/TH;path(t);c.fillStyle=q()>.5?`rgba(255,255,255,${q()*.16*(1-v*.6)})`:`rgba(5,10,40,${q()*.3+v*.25})`;c.fill();c.strokeStyle='rgba(4,16,24,.6)';c.lineWidth=2;c.stroke()});c.restore();rr(TX,TY,TW,TH,20);c.strokeStyle=BRASS;c.lineWidth=3;c.stroke();
  txt('dark',TX+20,TY+TH-20,30);txt('bright',TX+TW-20,TY+TH-20,30,'#fff','right');txt('far away',TX+TW/2,TY+44,30,IVORY,'center');txt('close',TX+TW/2,TY+TH-20,30,IVORY,'center');
  txt('Cutoff',36,566,26,SOFT,'left',{w:600});txt('Space',360,566,26,SOFT,'left',{w:600});field('Filter',636,24,300,96);field('Voices',950,24,300,96)});
 img('star_puck',132,132,()=>{c.strokeStyle='rgba(255,246,216,.5)';c.lineWidth=2;c.beginPath();c.arc(66,66,50,0,7);c.stroke();glint(c,66,66,50,'#fffbe9','#ffce33',14)});
 add({t:'xy',px:'Cutoff',py:'Space',img:'star_puck',...box(TX,TY,TW,TH)});value('Cutoff',122,532,220,50,33,IVORY,'left');value('Space',440,532,170,50,33,IVORY,'left');
 fieldMenu('Filter Type',636,24,300,96,JEWEL[2]);fieldMenu('Voice Mode',950,24,300,96,JEWEL[7]);
 [['Resonance','Resonance',2],['Drive','Filter Drive',2],['Env','Filter Env',2,1],['Env decay','Filter Decay',2],['Attack','Attack',7],['Decay','Decay',7],['Sustain','Sustain',7],['Release','Release',7],['Glide','Glide',4],['Velocity','Velocity',4],['Transpose','Transpose',4,1],['Volume','Level',4]].forEach(([n,p,k,bi],i)=>dial(p,n,706+i%4*158,192+(i/4|0)*160,48,k,{bi}));

 // ------------------------------------------------ FINE (the knobs you rarely need)
 newPage('FINE',4,1,Q('LFO Rate','LFO > Cutoff','Vib Rate','Vib Delay','Trem Rate','Pan Rate','Filter Attack','Filter Key','Filter Vel','Polyphony','Bend Range','Start Fade','LFO Shape','LFO Sync','Key Track','Fine Tune'),()=>{sky(c,W,H,37,.8,.6);
  const P=(n,x,y,w)=>{plate(x,y,w,284,18);title(n,x+22,y+48,38)};P('Filter wave',30,20,604);P('Wobble speeds',646,20,604);P('Filter reach',30,320,470);P('Playing',512,320,738);
  field('Shape',50,88,250,92);field('Follow the song',50,194,250,92)});
 fieldMenu('LFO Shape',50,88,250,92,JEWEL[2]);fieldMenu('LFO Sync',50,194,250,92,JEWEL[2]);dial('LFO Rate','Speed',388,166,48,2);dial('LFO > Cutoff','Amount',546,166,48,2,{bi:1});
 [['Vibrato','Vib Rate'],['Starts after','Vib Delay'],['Tremolo','Trem Rate'],['Auto pan','Pan Rate']].forEach(([n,p],i)=>dial(p,n,722+i*150,166,48,7));
 [['Env attack','Filter Attack'],['Follows key','Filter Key'],['Follows hits','Filter Vel']].forEach(([n,p],i)=>dial(p,n,112+i*152,466,48,3));
 [['Voices','Polyphony'],['Bend','Bend Range'],['Soft start','Start Fade']].forEach(([n,p],i)=>dial(p,n,592+i*146,466,48,4));
 button('keytrack','PADS PLAY NOTES','Key Track',1,1,972,390,256,86,JEWEL[4],27,{off:'ONE PITCH ONLY',seed:5});button('finetune','ROUND THE TUNING','Fine Tune',1,1,972,494,256,86,JEWEL[4],25,{off:'EXACT TUNING',seed:7});

 // ------------------------------------------------ MOTION: movers tied to sounds
 newPage('MOTION',4,2,Q(...slots.map(i=>`Mod ${i+1} Amount`),'LFO A Rate','LFO B Rate','Vibrato','Tremolo','Auto Pan'),()=>{sky(c,W,H,23,.5,.5);title('Tie a mover to a sound',34,56,42);
  for(let i=0;i<4;i++){const y=78+i*94;plate(30,y,1220,84,14);down(274,y+44,.9);down(1224,y+44,.9);c.strokeStyle=rgba(BRASS,.35);c.lineWidth=1.5;c.beginPath();c.moveTo(300,y+12);c.lineTo(300,y+72);c.moveTo(940,y+12);c.lineTo(940,y+72);c.stroke()}
  ['A','B'].forEach((n,i)=>{const x=176+i*354;plate(x,468,342,136,16);title(n,x+18,552,58,'left',JEWEL[4+i])})});
 const RW=520,RH=64;
 img('route',RW,RH,i=>{const t=i/(FR-1),x0=28,x1=RW-28,m=RW/2,X=x0+(x1-x0)*t,v=(t-.5)*2,col=v<0?JEWEL[6]:JEWEL[2],y=RH/2,off=Math.abs(v)<.01;
  c.lineCap='round';c.strokeStyle='rgba(169,201,196,.25)';c.lineWidth=4;c.beginPath();c.moveTo(x0,y);c.lineTo(x1,y);c.stroke();if(!off){c.strokeStyle=col;c.shadowColor=col;c.shadowBlur=8;c.lineWidth=5+Math.abs(v)*5;c.beginPath();c.moveTo(m,y);c.lineTo(X,y);c.stroke();c.shadowBlur=0}
  c.fillStyle=SOFT;c.fillRect(m-1.5,y-16,3,32);if(off){c.fillStyle='#07272d';c.strokeStyle=SOFT;c.lineWidth=3;c.beginPath();c.arc(X,y,11,0,7);c.fill();c.stroke()}else glint(c,X,y,22,'#fffbe9',col,10)},FR);
 for(const i of slots){const y=78+(i%4)*94,v=[at('Route Page',i>>2,2)],n=`Mod ${i+1} `;
  menu(n+'Source',38,y,254,84,30,JEWEL[[4,0,6,5][i%4]],'left',v);menu(n+'Dest',952,y,290,84,30,IVORY,'left',v);
  value(n+'Amount',836,y+22,100,42,27,IVORY,'centre',v);add({t:'knob',img:'route',frames:FR,drag:'Horizontal',param:n+'Amount',...box(308,y+10,RW,RH),when:v})}
 button('routes1','1 to 4','Route Page',0,2,30,468,130,62,JEWEL[4],28,{seed:3});button('routes2','5 to 8','Route Page',1,2,30,542,130,62,JEWEL[4],28);
 const waves=[t=>Math.sin(t*12.566),t=>1-4*Math.abs((t*2+.25)%1-.5),t=>2*((t*2)%1)-1,t=>1-2*((t*2)%1),t=>(t*2)%1<.5?1:-1,t=>[.3,-.7,.9,-.2,.6,-1,.1,.8][Math.min(7,t*8|0)],t=>Math.sin(t*9)*.5+Math.sin(t*21+1)*.5];
 ['A','B'].forEach((n,i)=>{const x=176+i*354,L=`LFO ${n} `,col=JEWEL[4+i];
  img('wave'+n,124,76,k=>{c.strokeStyle=col;c.lineWidth=5;c.lineJoin='round';c.beginPath();for(let j=0;j<=112;j++)c[j?'lineTo':'moveTo'](6+j,38-waves[k](j/112)*28);c.stroke()},7);follow('wave'+n,L+'Shape',x+66,492);
  menu(L+'Shape',x+60,474,138,124,0,IVORY);menu(L+'Sync',x+200,476,138,56,30,IVORY);drag(L+'Rate',x+200,536,138,58,30,col,[at(L+'Sync',0,12)]);label('in time',x+200,540,138,50,26,SOFT,'centre',[[L+'Sync',1,11,12]])});
 [['Vibrato','Vibrato'],['Tremolo','Tremolo'],['Auto pan','Auto Pan']].forEach(([n,p],i)=>dial(p,n,942+i*124,526,48,7));

 // ------------------------------------------------ SPACE: six planets
 const V='Space View',NAMES=['Drive','Chorus','Phaser','Delay','Reverb','Output'],B=[['Drive',0,100,150],['Chorus Mix',1,316,106],['Phaser Mix',6,532,170],['Delay Mix',4,748,106],['Reverb Mix',5,964,156],['Output',2,1180,112]],PR=90;
 newPage('SPACE',5,0,Q('Drive','Chorus Mix','Phaser Mix','Delay Mix','Reverb Mix','Space','Width','Output','Low Cut','High Cut','Delay Fdbk','Reverb Size','Drive Preset','Chorus Preset','Delay Preset','Reverb Preset'),()=>{sky(c,W,H,29,.5,.3);
  c.strokeStyle=rgba(BRASS,.5);c.lineWidth=2;for(const k of[1,.72]){c.beginPath();c.ellipse(640,150,590*k,108*k,0,0,7);c.stroke()}plate(24,352,1232,258,20)});
 B.forEach(([p,k,x,y],i)=>{const col=JEWEL[k];
  img('planet'+i,PR*2,PR*2,f=>{const R=30+f/8*36,o=PR,q=rng(i*31+3);
   if(f){const g=c.createRadialGradient(o,o,R*.5,o,o,Math.min(PR,R*1.7));g.addColorStop(0,rgba(col,.5));g.addColorStop(1,rgba(col,0));c.fillStyle=g;c.fillRect(0,0,PR*2,PR*2);c.save();c.beginPath();c.arc(o,o,R,0,7);c.clip();
    const p=[...Array(14)].map((_,j)=>[o+Math.cos(j*.449)*R*1.2,o+Math.sin(j*.449)*R*1.2]);for(let j=0;j<8;j++)p.push([o+(q()-.5)*R*1.4,o+(q()-.5)*R*1.4]);
    triangles(p,t=>{const mx=(t[0][0]+t[1][0]+t[2][0])/3-o,my=(t[0][1]+t[1][1]+t[2][1])/3-o,l=.5-(mx+my)/R*.45+q()*.2-.1;path(t);c.fillStyle=l>.5?mix(col,'#fff6d8',Math.min(.8,(l-.5)*1.1)):mix(col,'#0a0428',Math.min(.75,(.5-l)*1.2));c.fill();c.strokeStyle='rgba(43,26,16,.7)';c.lineWidth=1.5;c.stroke()});c.restore()}
   c.beginPath();c.arc(o,o,R,0,7);c.strokeStyle=f?BRASS:SOFT;c.lineWidth=3;if(!f)c.setLineDash([3,8]);c.stroke()},9);
  follow('planet'+i,p,x-PR,y-PR);
  pic('orbit',x-PR,y-PR,PR*2,PR*2,()=>{c.strokeStyle='#fff3cf';c.lineWidth=5;c.beginPath();c.ellipse(PR,PR,PR-8,24,-.3,-.35,Math.PI+.35);c.stroke();glint(c,PR+74,PR-42,12,'#fffbe9',BRASS,4)},[at(V,i,6)]);
  label(NAMES[i],x-95,y+72,190,38,29,IVORY);value(p,x-95,y+104,190,34,24,col);choose(V,i,6,x-104,8,208,y+134)});
 const fx=[
  {k:0,pre:['Drive Preset',['Clean','Warm','Hard clip','Wavefold','8-bit','Game boy','Lo-fi','Blown out']],pick:['Kind','Drive Type'],d:[['Drive','Drive'],['Tone','Drive Tone'],['Mix','Drive Mix'],['Crush bits','Crush Bits'],['Crush rate','Crush Rate'],['Crush mix','Crush Mix']]},
  {k:1,pre:['Chorus Preset',['Off','Classic','Ensemble','Jet','Wobble','Double','Shimmer']],pick:['Kind','Chorus Mode'],d:[['Mix','Chorus Mix'],['Speed','Chorus Rate'],['Depth','Chorus Depth'],['Feedback','Chorus Fdbk'],['Width','Chorus Width']]},
  {k:6,pre:['Phaser Preset',['Off','Classic','Slow','Swirl','Deep','Laser']],pick:['Poles','Phaser Poles'],d:[['Mix','Phaser Mix'],['Speed','Phaser Rate'],['Depth','Phaser Depth'],['Feedback','Phaser Fdbk',1],['Center','Phaser Center']]},
  {k:4,pre:['Delay Preset',['Off','1/8 ping','Dotted','Quarter','Slap','Chip','Dub','Tape']],d:[['Mix','Delay Mix'],['Feedback','Delay Fdbk'],['Tone','Delay Tone'],['Spread','Delay Spread']]},
  {k:5,pre:['Reverb Preset',['Off','Room','Hall','Plate','Cathedral','Galaxy','Lo-fi']],d:[['Mix','Reverb Mix'],['Size','Reverb Size'],['Damp','Reverb Damp'],['Bright','Reverb Bright'],['Delay first','Reverb Pre'],['Width','Reverb Width']]},
  {k:2,d:[['Output','Output',1],['Width','Width',1],['Low cut','Low Cut'],['High cut','High Cut'],['Space','Space'],['Strip','XY Strip']]}];
 fx.forEach(({k,pre,pick,d},i)=>{const v=[at(V,i,6)],col=JEWEL[k];pic('fx_title'+i,40,362,180,60,()=>title(NAMES[i],8,43,42),v);
  if(pre){const n=pre[1].length,w=Math.min(136,Math.floor(1016/n)-8),x0=1244-n*(w+8);pre[1].forEach((s,j)=>button(`fx${i}_${j+1}`,s,pre[0],j+1,n+1,x0+j*(w+8),368,w,56,col,25,{when:v,seed:j+2}))}
  const x0=pick||i==3?96:132,dx=pick||i==3?(d.length>5?158:176):203;d.forEach(([n,p,bi],j)=>dial(p,n,x0+j*dx,502,48,k,{when:v,bi}));
  if(pick){pic('fx_field',1034,452,208,112,()=>{field('',2,2,204,108)},v);label(pick[0],1034,458,208,38,24,SOFT,'centre',v);fieldMenu(pick[1],1036,454,204,108,col,v)}});
 {const v=at(V,3,6),yes=at('Delay Sync',1,2),no=at('Delay Sync',0,2);
  pic('fx_field',800,452,208,112,null,[v,yes]);label('Time',800,458,208,38,24,SOFT,'centre',[v,yes]);fieldMenu('Delay Time',802,454,204,108,JEWEL[4],[v,yes]);dial('Delay Ms','Time',904,502,48,4,{when:[v,no]});
  button('dsync','IN TIME','Delay Sync',1,1,1034,448,208,62,JEWEL[4],27,{when:[v],off:'FREE TIME'});button('dping','PING-PONG','Delay Ping-Pong',1,1,1034,524,208,62,JEWEL[4],27,{when:[v],seed:4});
  const o=[at(V,5,6)];button('limiter','LIMITER ON','Limiter',1,1,1006,366,236,60,JEWEL[2],26,{when:o,off:'LIMITER OFF'});label('The touch strip moves',420,366,280,60,25,SOFT,'right',o);pic('strip_field',712,364,270,64,()=>{plate(2,2,266,60,12);down(240,33)},o);menu('Strip Path',714,366,230,60,29,JEWEL[2],'centre',o)}
}

// pictures for the MPC's browser, written to thumbnails/
function defineThumbnails(){
 thumb('mpc-tile-270x110',270,110,()=>{c.save();c.scale(.5,.5);sky(c,540,220,5,.75,.4);
  creature(c,'Pad',300,8,112,JEWEL[4],1);creature(c,'Pluck',428,-2,100,JEWEL[6],1);creature(c,'Bass',338,96,190,JEWEL[1],1);c.restore();
  txt('ECHOSCAPE',12,24,13,JEWEL[4]);title('Constellation',11,64,27);txt('Every note picks a star',12,92,13,SOFT,'left',{w:600})});
 thumb('mpc-track-64',64,64,()=>{c.beginPath();c.arc(32,32,32,0,7);c.clip();glass(-4,-4,72,72,JEWEL[1],true,4,0,0);
  c.fillStyle='#fff';c.beginPath();c.moveTo(23,17);c.lineTo(48,32);c.lineTo(23,47);c.closePath();c.fill()})}

function cometArt(){const k=document.createElement('canvas');k.width=150;k.height=84;const old=c;c=k.getContext('2d');images.get('comet').draw(0);c=old;return k}

// a creature as a hole in the sky: the sheet of colour behind shows through, shaded like cut glass
function pane(name,x,y,Z){const f=FIG[name],k=Z/100,r=rng(name.length*977+name.charCodeAt(0)*31+name.charCodeAt(1)),T=p=>[x+p[0]*k,y+p[1]*k];
 c.lineJoin='round';c.lineCap='round';
 c.save();c.globalCompositeOperation='destination-out';const g=c.createRadialGradient(x+Z/2,y+Z/2,Z*.1,x+Z/2,y+Z/2,Z*.56);g.addColorStop(0,'rgba(0,0,0,.36)');g.addColorStop(1,'rgba(0,0,0,0)');c.fillStyle=g;c.fillRect(0,0,c.canvas.width,Z*2);
 c.fillStyle='#000';for(const p of f.parts){path(p.map(T));c.fill()}c.restore();
 for(const p of f.parts){const pts=p.slice(),xs=p.map(q=>q[0]),ys=p.map(q=>q[1]),x0=Math.min(...xs),x1=Math.max(...xs),y0=Math.min(...ys),y1=Math.max(...ys),want=Math.min(16,Math.round((x1-x0)*(y1-y0)/330));
  for(let i=0,n=0;i<400&&n<want;i++){const q=[x0+r()*(x1-x0),y0+r()*(y1-y0)];if(inside(p,...q)&&pts.every(o=>Math.hypot(o[0]-q[0],o[1]-q[1])>9)){pts.push(q);n++}}
  c.save();path(p.map(T));c.clip();triangles(pts,t=>{const m=(t[0][1]+t[1][1]+t[2][1])/3,l=(1-m/100)*.55+r()*.45;path(t.map(T));c.fillStyle=l>.5?`rgba(255,246,216,${Math.min(.7,(l-.5)*1.05)})`:`rgba(18,6,58,${Math.min(.7,(.5-l)*1.15)})`;c.fill();
   const q=t.map(T),h=c.createLinearGradient(...q[0],...q[1]);h.addColorStop(0,'rgba(255,255,255,0)');h.addColorStop(1,r()>.5?'rgba(255,255,255,.2)':'rgba(26,11,68,.2)');c.fillStyle=h;c.fill();c.strokeStyle='rgba(43,26,16,.75)';c.lineWidth=Z*.009;c.stroke()});c.restore();
  path(p.map(T));c.strokeStyle=BRASS;c.lineWidth=Z*.02;c.stroke()}
 c.strokeStyle=BRASS;c.lineWidth=Z*.014;for(const l of f.lines){c.beginPath();l.forEach((q,i)=>c[i?'lineTo':'moveTo'](...T(q)));c.stroke()}
 if(f.keys)for(let i=0;i<14;i++){c.beginPath();c.moveTo(...T([10+i*6.2,58]));c.lineTo(...T([10+i*6.2,68]));c.stroke()}
 const st=[];f.parts.forEach(p=>p.forEach((q,i)=>{if(p.length<9?1:i%(p.length>18?3:2)==0)st.push(q)}));f.lines.forEach(l=>st.push(l[l.length-1]));for(const q of st)glint(c,...T(q),Z*.036,'#fffbe9');
 for(const q of f.eyes){const[u,v]=T(q);c.fillStyle='#1a0b2c';c.beginPath();c.arc(u,v,Z*.05,0,7);c.fill();glint(c,u,v,Z*.05,'#fff')}}
