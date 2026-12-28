// Draws every picture of pages.js into ../images, the browser pictures into ../../../thumbnails, and writes the pages' layout to ../layout.json.
// Needs Playwright with Chromium:  node mpc/skin/art/render.js
const {chromium}=require('playwright'),fs=require('fs'),path=require('path');
(async()=>{
 const dir=path.join(__dirname,'..','images'),b=await chromium.launch({args:['--allow-file-access-from-files']});
 fs.rmSync(dir,{recursive:true,force:true});fs.mkdirSync(dir,{recursive:true});
 const open=async()=>{const p=await b.newPage();p.on('pageerror',e=>{console.error(e.stack);process.exit(1)});
  await p.goto('file://'+path.join(__dirname,'art.html'));return[p,await p.evaluate(()=>build())]};
 const tabs=await Promise.all([0,1,2,3].map(open)),layout=tabs[0][1],list=layout.images;
 await Promise.all(tabs.map(async([p],t)=>{for(let i=t;i<list.length;i+=tabs.length){const n=list[i].name;
  fs.writeFileSync(path.join(dir,n+'.png'),Buffer.from(await p.evaluate(n=>render(n),n),'base64'))}}));
 for(const n of layout.thumbs)fs.writeFileSync(path.join(__dirname,'../../../thumbnails',n+'.png'),Buffer.from(await tabs[0][0].evaluate(n=>render(n),n),'base64'));delete layout.thumbs;
 fs.writeFileSync(path.join(__dirname,'..','layout.json'),JSON.stringify(layout,null,1)+'\n');await b.close();
 const mb=list.reduce((s,o)=>s+o.w*o.h*o.frames*4,0)/1e6;console.log(list.length+' pictures, '+mb.toFixed(1)+' MB when decoded');
})();
