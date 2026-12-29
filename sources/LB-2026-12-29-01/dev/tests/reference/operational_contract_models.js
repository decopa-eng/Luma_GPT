// Design-only reference predicate model. NOT firmware, MQTT parser, HA, or SDK durability test.
// Run: node tests/reference/operational_contract_models.js
function runOperationalModels(){
 const assert=(x,m)=>{if(!x)throw Error(m)};
 let cases=0;
 const base=()=>({on:false,brightness:128,color:[255,255,255],effect:"Solid",preset:"Manual",latch:false,fence:0,rev:0});
 function patch(s,p,ctx={}) {
  if(ctx.retained||ctx.fence!==undefined&&ctx.fence!==s.fence)return s;
  const allowed=["state","brightness","color","effect"];
  if(!p||typeof p!=="object"||Array.isArray(p)||!Object.keys(p).length||Object.keys(p).some(k=>!allowed.includes(k)))return s;
  if("state"in p&&!["ON","OFF"].includes(p.state))return s;
  const int=x=>Number.isInteger(x)&&x>=0&&x<=255;
  if("brightness"in p&&!int(p.brightness))return s;
  if("color"in p&&(!Array.isArray(p.color)||p.color.length!==3||!p.color.every(int)))return s;
  if("effect"in p&&!["Solid","Aurora"].includes(p.effect))return s;
  if(s.latch&&p.state==="ON")return s;
  let n={...s};
  if("brightness"in p&&p.brightness>0)n.brightness=p.brightness;
  if("color"in p)n.color=[...p.color];
  if("effect"in p)n.effect=p.effect;
  if(p.state==="OFF"||p.brightness===0){n.on=false;n.fence=s.fence+1}
  else if(p.state==="ON"&&!s.latch)n.on=true;
  if(JSON.stringify([s.brightness,s.color,s.effect])!==JSON.stringify([n.brightness,n.color,n.effect]))n.preset="Manual";
  if(JSON.stringify([s.on,s.brightness,s.color,s.effect,s.preset,s.latch])!==JSON.stringify([n.on,n.brightness,n.color,n.effect,n.preset,n.latch]))n.rev++;
  return n;
 }
 function choose(s,id){if(!["Manual","preset-0001"].includes(id))return s;const n={...s,preset:id};if(id==="preset-0001"){n.effect="Aurora";n.brightness=180;}if(JSON.stringify(n)!==JSON.stringify(s))n.rev++;return n;}
 function check(m,ok){assert(ok,m);cases++}
 let s=base();check("brightness while off",!patch(s,{brightness:80}).on);
 let on=patch(s,{state:"ON"});check("on",on.on);
 check("no-op ON",patch(on,{state:"ON"}).rev===on.rev);
 let off=patch(on,{state:"OFF",brightness:200});check("OFF dominates",!off.on&&off.brightness===200);
 check("zero dominates",!patch(on,{state:"ON",brightness:0}).on);
 check("fence old ON",patch(off,{state:"ON"},{fence:on.fence})===off);
 check("retained ON",patch(s,{state:"ON"},{retained:true})===s);
 let lat={...s,latch:true,fence:1};check("latch",patch(lat,{state:"ON"})===lat);
 for(const p of [{brightness:256},{brightness:-1},{brightness:1.2},{state:"toggle"},{color:[0,0,256]},{effect:"unknown"},{flash:"short"},{transition:2},{state:"ON",effect:"invalid"},{}])check("invalid patch",patch(s,p)===s);
 let picked=choose(s,"preset-0001");check("preset off preserved",!picked.on&&picked.effect==="Aurora");
 check("preset repeated no-op",choose(picked,"preset-0001").rev===picked.rev);
 check("manual clears association only",choose(picked,"Manual").effect===picked.effect);
 check("unknown preset",choose(s,"deleted")===s);
 check("preset edited manual",patch(picked,{brightness:99}).preset==="Manual");
 let a=patch(on,{brightness:100}),b=patch(a,{brightness:200}),replay=patch(b,{brightness:100});check("interleaved replay not exactly once",replay.brightness===100);
 // Abstract boot recovery plan, not a flash/SDK simulation. A verified selector
 // is distinct from a verified generation. Controls stay disabled until the
 // selector is committed and read back; pending image health is tested elsewhere.
 function recover(imageValid,oldVerified,newVerified,selector){
  if(!imageValid)return oldVerified?"old":"safe";
  if(!newVerified)return "safe";
  return selector==="new-verified"?"new-ready":"commit-selector";
 }
 let ota=0;
 for(const [valid,old,newV,sel,want] of [
  [false,true,false,"old","old"],
  [false,true,true,"old","old"],
  [false,true,true,"new-verified","old"],
  [false,false,true,"old","safe"],
  [true,true,true,"old","commit-selector"],
  [true,true,true,"new-verified","new-ready"],
  [true,true,true,"torn","commit-selector"],
  [true,true,true,"new-unverified","commit-selector"],
  [true,true,false,"old","safe"],
  [true,true,false,"new-verified","safe"],
  [true,false,true,"old","commit-selector"],
  [true,false,false,"torn","safe"]
 ]){assert(recover(valid,old,newV,sel)===want,"OTA abstract state: "+[valid,old,newV,sel]);ota++}
 // Power loss or failed readback leaves selection unverified. Reboot must
 // repeat the same bounded recovery action, never enable normal controls.
 for(const interrupted of ["old","torn","new-unverified"]){
  assert(recover(true,true,true,interrupted)==="commit-selector","OTA retry");ota++;
  assert(recover(true,true,true,"new-verified")==="new-ready","OTA verified completion");ota++;
 }
 return {commandAndPresetCases:cases,abstractOtaCases:ota,total:cases+ota};
}
console.log(JSON.stringify(runOperationalModels(),null,2));
