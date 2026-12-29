// Static design-document checker, not firmware, actual HA schema, source guard or HIL.
// Run: node tests/reference/decision_consistency.js
function checkDesign(f){
 const assert=(v,m)=>{if(!v)throw Error(m)},R="docs/research/",A="docs/architecture/";
 const get=p=>{assert(typeof f[p]==="string","missing "+p);return f[p]};
 const rows=(p,re)=>get(p).split(/\r?\n/).filter(x=>re.test(x)).map(x=>x.split("|").slice(1,-1).map(s=>s.trim()));
 const seq=(v,p,n)=>{assert(v.length===n&&new Set(v).size===n,p+" count/duplicate");for(let i=1;i<=n;i++)assert(v.includes(p+String(i).padStart(2,"0")),p+" gap "+i)};
 const research=[...get(R+"DUAL_RESEARCH_AUDIT.md").matchAll(/^\|\[(\d{2})\]\(/gm)].map(m=>m[1]);seq(research,"",92);
 const features=rows(R+"FEATURE_DECISIONS.md",/^\| F\d+ \|/),accept=rows(R+"ACCEPTANCE_CRITERIA.md",/^\| A\d+ \|/),risks=rows(R+"RISK_REGISTER.md",/^\| R\d+ \|/),effects=rows(R+"LUMA_EFFECT_ENGINE_VISION.md",/^\| E\d+ \|/),ha=rows(A+"TEST_STRATEGY.md",/^\| HA\d+ \|/);
 for(const [v,p,n] of [[features,"F",51],[accept,"A",30],[risks,"R",38],[effects,"E",11],[ha,"HA",34]])seq(v.map(x=>x[0]),p,n);
 const gateIds=new Set(accept.map(x=>x[0])),haIds=new Set(ha.map(x=>x[0])),phases={};let gateRefs=0;
 for(const x of features){const v=x[4].split("/").map(Number);assert(v.length===4&&v.every(x=>Number.isInteger(x)&&x>=1&&x<=5),"score range "+x[0]);assert(3*v[0]+2*v[1]-v[2]-2*v[3]===+x[5],"score "+x[0]);phases[x[2]]=(phases[x[2]]||0)+1;for(const m of x[7].matchAll(/\bA\d{2}\b/g)){assert(gateIds.has(m[0]),"unknown gate "+m[0]);gateRefs++}}
 for(const [k,v] of Object.entries({P0:21,P1:12,P2:7,P3:1,X:10}))assert(phases[k]===v,"phase "+k);
 assert(features.find(x=>x[0]==="F21")[2]==="P0","F21 P0");assert(accept.find(x=>x[0]==="A20")[2].includes("P0 both"),"A20 P0");assert(get(R+"ACCEPTANCE_CRITERIA.md").match(/Critical gates ([^.]*) cannot be waived/)?.[1].includes("A20"),"A20 critical");assert(get(R+"ACCEPTANCE_CRITERIA.md").includes("A27 is required for owner final quality acceptance"),"A27 qualification");assert(ha.find(x=>x[0]==="HA24")[2]==="P2","HA24 P2");
 for(const x of risks){assert(x.length===5&&["Critical","High","Medium","Low"].includes(x[2]),"risk columns "+x[0]);for(const m of x[4].matchAll(/\b(?:HA|A)\d{2}\b/g)){assert((m[0].startsWith("HA")?haIds:gateIds).has(m[0]),"risk gate "+m[0]);gateRefs++}}
 const pol=JSON.parse(get(A+"dependency-policy.json")),g=pol.dependencies;assert(pol.targets.join(",")==="esp32"&&pol.reference_boards.join(",")==="LUMA-DEV-01,LUMA-DEV-02"&&pol.home_assistant.priority==="P0"&&!pol.home_assistant.broker_required_for_local_core,"target/HA policy");
 function dag(q){const a=new Set(),b=new Set();function v(k){if(a.has(k)||!Object.hasOwn(q,k))return false;if(b.has(k))return true;a.add(k);if(!Array.isArray(q[k])||new Set(q[k]).size!==q[k].length||!q[k].every(v))return false;a.delete(k);b.add(k);return true}return Object.keys(q).every(v)}
 assert(Object.keys(g).length===15&&Object.values(g).flat().length===32&&dag(g),"dependency DAG");
 const mat=rows(A+"DEPENDENCY_MATRIX.md",/^\| (?:contracts|domain|effects|audio_dsp|render|control|resources|lifecycle|storage|security|network|transport_adapters|platform|diagnostics|app) \|/);assert(mat.length===15,"matrix rows");for(const [k,s] of mat)assert(JSON.stringify(s==="—"?[]:s.split(", "))===JSON.stringify(g[k]),"matrix "+k);
 let cycleFixtures=0;for(const [a,b] of pol.graph_checks.cycle_fixtures){let x=JSON.parse(JSON.stringify(g));x[a].push(b);assert(!dag(x),"cycle fixture accepted");cycleFixtures++}
 const hw=JSON.parse(get(R+"REFERENCE_HARDWARE.json"));assert(hw.schemaVersion===3&&hw.targets.map(x=>x.id).join(",")==="LUMA-DEV-01,LUMA-DEV-02"&&hw.targets.map(x=>x.target).join(",")==="esp32,esp32"&&hw.targets.map(x=>x.revision).join(",")==="3.1,3.0"&&hw.targets.map(x=>x.jedec).join(",")==="852016,d84016"&&hw.targets.every(x=>x.flashBytes===4194304&&!x.psramRequired),"hw parity");assert(hw.targets[1].pins.qualified===false&&["led","bclk","ws","sd"].every(k=>hw.targets[1].pins[k]===null),"unknown DEV-02 pins");
 const parts=get(R+"DUAL_PARTITIONS_CANDIDATE.csv").split(/\r?\n/).filter(x=>x&&!x.startsWith("#")).map(x=>x.split(","));let prev=hw.common.partitionTableOffset+4096;const names=new Set(),apps=[];for(const [name,type,sub,off,size] of parts){const o=Number(off),z=Number(size),align=type==="app"?65536:4096;assert(!names.has(name)&&Number.isInteger(o)&&Number.isInteger(z)&&o>=prev&&o%align===0&&z>0&&z%align===0&&o+z<=hw.common.flashBytes,"partition "+name);names.add(name);prev=o+z;if(type==="app")apps.push(z)}
 assert(parts.length===7&&apps.length===2&&apps.every(x=>x===hw.common.slotBytes)&&Math.floor(apps[0]*.85)===hw.common.signedImageTargetMaxBytes,"slot ceiling");
 const mq=[...get(A+"MQTT_PROTOCOL.md").matchAll(/```json\s*\n([\s\S]*?)\n```/g)].map(m=>JSON.parse(m[1]));assert(mq.length===2&&mq[0].schema==="json"&&mq[0].transition===false&&mq[0].retain===false&&mq[0].optimistic===false,"light example");assert(mq[1].options.includes("Manual")&&mq[1].retain===false&&mq[1].optimistic===false,"select example");assert(mq[0].unique_id!==mq[1].unique_id&&JSON.stringify(mq[0].device.identifiers)===JSON.stringify(mq[1].device.identifiers),"identity");
 return {researchIds:research.length,featureIds:features.length,phaseCounts:phases,scoreChecks:features.length,acceptanceIds:accept.length,riskIds:risks.length,effectIds:effects.length,haIds:ha.length,explicitGateRefsChecked:gateRefs,dependencyNodes:Object.keys(g).length,dependencyEdges:Object.values(g).flat().length,cycleFixturesRejected:cycleFixtures,partitionEntries:parts.length,slotBytes:apps[0],signedImageTargetBytes:hw.common.signedImageTargetMaxBytes,discoveryExamples:mq.length};
}
function negativeFixtures(f){
 const R="docs/research/",A="docs/architecture/";
 const fixtures=[
 ["missing research",x=>x[R+"DUAL_RESEARCH_AUDIT.md"]=x[R+"DUAL_RESEARCH_AUDIT.md"].replace(/^\|\[01\].*$/m,"")],
 ["downgrade F21",x=>x[R+"FEATURE_DECISIONS.md"]=x[R+"FEATURE_DECISIONS.md"].replace(/(^\| F21 .*?\| )P0/m,"$1P1")],
 ["score wrong",x=>x[R+"FEATURE_DECISIONS.md"]=x[R+"FEATURE_DECISIONS.md"].replace("| 18 | Yanlış pin","| 99 | Yanlış pin")],
 ["obsolete DEV-02 C3 target",x=>{const h=JSON.parse(x[R+"REFERENCE_HARDWARE.json"]);h.targets[1].target="esp32c3";x[R+"REFERENCE_HARDWARE.json"]=JSON.stringify(h)}],
 ["DEV-02 revision drift",x=>{const h=JSON.parse(x[R+"REFERENCE_HARDWARE.json"]);h.targets[1].revision="3.1";x[R+"REFERENCE_HARDWARE.json"]=JSON.stringify(h)}],
 ["DEV-02 pin guessed",x=>{const h=JSON.parse(x[R+"REFERENCE_HARDWARE.json"]);h.targets[1].pins.led=18;x[R+"REFERENCE_HARDWARE.json"]=JSON.stringify(h)}],
 ["overlap",x=>x[R+"DUAL_PARTITIONS_CANDIDATE.csv"]=x[R+"DUAL_PARTITIONS_CANDIDATE.csv"].replace("0x1E0000,0x1C0000","0x20000,0x1C0000")],
 ["transition advertised",x=>x[A+"MQTT_PROTOCOL.md"]=x[A+"MQTT_PROTOCOL.md"].replace('"transition": false','"transition": true')],
 ["cycle",x=>{const p=JSON.parse(x[A+"dependency-policy.json"]);p.dependencies.domain=["effects"];x[A+"dependency-policy.json"]=JSON.stringify(p)}],
 ["risk missing gate",x=>x[R+"RISK_REGISTER.md"]=x[R+"RISK_REGISTER.md"].replace("| A20,A25,HA21 |","| A99 |")]
 ];
 const expected=[" count/duplicate","phase P0","score F01","hw parity","hw parity","unknown DEV-02 pins","partition ota_1","light example","dependency DAG","risk gate A99"];
 return fixtures.map(([name,mutate],i)=>{const x={...f};mutate(x);if(JSON.stringify(x)===JSON.stringify(f))throw Error("fixture unchanged "+name);try{checkDesign(x)}catch(e){if(e.message!==expected[i])throw Error("unexpected rejection "+name+": "+e.message);return {name,rejected:true,reason:e.message}}throw Error("negative fixture accepted "+name)});
}
const fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'../..');
const paths=[
  "docs/research/DUAL_RESEARCH_AUDIT.md",
  "docs/research/FEATURE_DECISIONS.md",
  "docs/research/ACCEPTANCE_CRITERIA.md",
  "docs/research/RISK_REGISTER.md",
  "docs/research/LUMA_EFFECT_ENGINE_VISION.md",
  "docs/architecture/TEST_STRATEGY.md",
  "docs/architecture/dependency-policy.json",
  "docs/architecture/DEPENDENCY_MATRIX.md",
  "docs/research/REFERENCE_HARDWARE.json",
  "docs/research/DUAL_PARTITIONS_CANDIDATE.csv",
  "docs/architecture/MQTT_PROTOCOL.md"
];
const files=Object.fromEntries(paths.map(p=>[p,fs.readFileSync(path.join(root,p),'utf8')]));
console.log(JSON.stringify({result:checkDesign(files),negative:negativeFixtures(files)},null,2));
