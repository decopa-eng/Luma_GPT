// Planning-only checker. No firmware, CI, HA, SDK or HIL claims.
// Run: node tests/reference/work_plan_consistency.js
function validatePlan(m,featureText,acceptanceText,riskText){
 const ok=(v,msg)=>{if(!v)throw Error(msg)},rows=(s,re)=>s.split(/\r?\n/).filter(l=>re.test(l)).map(l=>l.split("|").slice(1,-1).map(x=>x.trim()));
 const F=rows(featureText,/^\| F\d+ \|/), A=rows(acceptanceText,/^\| A\d+ \|/), R=rows(riskText,/^\| R\d+ \|/);
 const p=m.packages,by=new Map(p.map(x=>[x.id,x])),counts={};ok(m.targets.join(",")==="esp32"&&m.reference_boards.join(",")==="LUMA-DEV-01,LUMA-DEV-02"&&m.status==="approved-planning-only","scope");ok(p.length===16&&by.size===16,"packages");
 const seen=new Set(),active=new Set();
 function dfs(k){ok(by.has(k),"unknown dependency "+k);ok(!active.has(k),"cycle "+k);if(seen.has(k))return;active.add(k);const x=by.get(k);ok(new Set(x.depends_on).size===x.depends_on.length,"duplicate dependency "+k);for(const q of x.depends_on)dfs(q);active.delete(k);seen.add(k)}
 for(let n=1;n<=16;n++){const k="WP"+String(n).padStart(2,"0");ok(by.has(k),"missing package "+k);dfs(k)}
 const featureOwner=new Map(),gateOwner=new Map(),riskOwner=new Map(),tasks=new Set();
 function own(map,k,v,valid){ok(valid.has(k),"unknown ID "+k);ok(!map.has(k),"duplicate owner "+k);map.set(k,v)}
 const fset=new Set(F.map(x=>x[0])),aset=new Set(A.map(x=>x[0])),rset=new Set(R.map(x=>x[0]));
 ok(fset.size===F.length&&aset.size===A.length&&rset.size===R.length,"source duplicate");
 for(const x of p){ok(x.entry&&x.exit&&x.tasks.length,"missing entry/exit/tasks");for(const t of x.tasks){ok(t.id.startsWith(x.id+".")&&t.title&&!tasks.has(t.id),"invalid/duplicate task "+t.id);tasks.add(t.id)}
 for(const k of x.feature_owners)own(featureOwner,k,{x,reject:false},fset);
 for(const k of x.rejection_owners)own(featureOwner,k,{x,reject:true},fset);
 for(const k of x.acceptance_owners)own(gateOwner,k,x.id,aset);
 for(const k of x.risk_owners)own(riskOwner,k,x.id,rset)}
 for(const f of F){const v=featureOwner.get(f[0]);ok(v,"unassigned feature "+f[0]);counts[f[2]]=(counts[f[2]]||0)+1;ok(v.reject===(f[2]==="X"),"scope rejection "+f[0]);if(f[2]==="P0")ok(+v.x.id.slice(2)<=13,"P0 deferred "+f[0]);if(f[2]==="P1")ok(v.x.id==="WP14","P1 phase "+f[0]);if(["P2","P3"].includes(f[2]))ok(v.x.id==="WP15","advanced phase "+f[0]);for(const match of f[7].matchAll(/\bA\d{2}\b/g))ok(aset.has(match[0]),"missing feature gate "+match[0])}
 for(const a of A)ok(gateOwner.has(a[0]),"unassigned gate "+a[0]);
 for(const r of R)ok(riskOwner.has(r[0]),"unassigned risk "+r[0]);
 ok(featureOwner.get("F21").x.id==="WP10"&&gateOwner.get("A20")==="WP10"&&gateOwner.get("A27")==="WP13"&&gateOwner.get("A28")==="WP13","critical owner mapping");
 ok(by.get("WP13").depends_on.includes("WP05"),"physical qualification bypass");
 return {packages:p.length,corePackages:p.filter(x=>+x.id.slice(2)<=13).length,coreEdges:p.filter(x=>+x.id.slice(2)<=13).reduce((s,x)=>s+x.depends_on.length,0),allEdges:p.reduce((s,x)=>s+x.depends_on.length,0),tasks:tasks.size,featureIds:F.length,featurePhaseCounts:counts,acceptanceIds:A.length,riskIds:R.length,dag:true};
}
function negativePlan(m,f,a,r){
 const variants=[
 ["cycle",x=>x.packages[0].depends_on.push("WP13")],
 ["missing dependency",x=>x.packages[1].depends_on.push("WP99")],
 ["missing feature",x=>x.packages[9].feature_owners=[]],
 ["duplicate feature",x=>x.packages[0].feature_owners.push("F21")],
 ["P0 deferred",x=>{x.packages[9].feature_owners=[];x.packages[13].feature_owners.push("F21")}],
 ["rejected feature enabled",x=>{x.packages[2].rejection_owners.shift();x.packages[2].feature_owners.push("F28")}],
 ["missing acceptance",x=>x.packages[12].acceptance_owners.pop()],
 ["missing risk",x=>x.packages[0].risk_owners.pop()],
 ["duplicate task",x=>x.packages[0].tasks.push(x.packages[0].tasks[0])],
 ["physical gate bypass",x=>x.packages[12].depends_on=x.packages[12].depends_on.filter(k=>k!=="WP05")]
 ];
 const expected=["cycle WP01","unknown dependency WP99","unassigned feature F21","duplicate owner F21","P0 deferred F21","scope rejection F28","unassigned gate A28","unassigned risk R37","invalid/duplicate task WP01.01","physical qualification bypass"];
 return variants.map(([name,mutate],i)=>{const x=JSON.parse(JSON.stringify(m));mutate(x);if(JSON.stringify(x)===JSON.stringify(m))throw Error("fixture unchanged "+name);try{validatePlan(x,f,a,r)}catch(e){if(e.message!==expected[i])throw Error("unexpected rejection "+name+": "+e.message);return {name,rejected:true,reason:e.message}}throw Error("accepted invalid fixture "+name)});
}
const fs=require('node:fs'),path=require('node:path');const root=path.resolve(__dirname,'../..');const read=p=>fs.readFileSync(path.join(root,p),'utf8');const m=JSON.parse(read('docs/planning/work-packages.json'));const f=read('docs/research/FEATURE_DECISIONS.md'),a=read('docs/research/ACCEPTANCE_CRITERIA.md'),r=read('docs/research/RISK_REGISTER.md');console.log(JSON.stringify({result:validatePlan(m,f,a,r),negative:negativePlan(m,f,a,r)},null,2));
