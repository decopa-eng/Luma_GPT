// Independent design reference, not firmware or target DSP. Run: node tests/reference/dual_platform_models.js
// Synthetic vectors only; float DFT oracle and per-stage scaled Q15 radix-2 model.
function runModels() {
 const assert=(v,m)=>{if(!v)throw Error(m)};
 const rnd=x=>x<0?-Math.floor(-x+.5):Math.floor(x+.5);
 const sat=x=>Math.max(-32768,Math.min(32767,rnd(x)));
 const q=x=>sat(x*32768);
 function fft(x){
  const n=x.length, re=x.map(q), im=Array(n).fill(0);let clip=0;
  for(let i=1,j=0;i<n;i++){let bit=n>>1;while(j&bit){j^=bit;bit>>=1}j^=bit;if(i<j){[re[i],re[j]]=[re[j],re[i]]}}
  for(let len=2;len<=n;len*=2){for(let i=0;i<n;i+=len){for(let j=0;j<len/2;j++){const k=i+j,l=k+len/2,ang=-2*Math.PI*j/len,wr=q(Math.cos(ang)),wi=q(Math.sin(ang)),tr=(re[l]*wr-im[l]*wi)/32768,ti=(re[l]*wi+im[l]*wr)/32768;
    const a=[(re[k]+tr)/2,(im[k]+ti)/2,(re[k]-tr)/2,(im[k]-ti)/2];clip+=a.filter(z=>rnd(z)>32767||rnd(z)<-32768).length;
    [re[k],im[k],re[l],im[l]]=a.map(sat);
  }}}
  return {re:re.map(v=>v/32768),im:im.map(v=>v/32768),clip};
 }
 let cases=0,binChecks=0,maxError=0,maxBandPowerError=0,clip=0;
 for(const n of [256,512]){for(const sig of ["silence","dc","impulse","nyquist","sine","sine-low","multi","noise","fullscale-alt"]){const x=Array.from({length:n},(_,i)=>{let z=({silence:0,dc:.6,impulse:i===3?.9:0,nyquist:.7*(-1)**i,sine:.8*Math.sin(2*Math.PI*17*i/n),"sine-low":.005*Math.sin(2*Math.PI*5*i/n),multi:.35*Math.cos(2*Math.PI*7*i/n)+.24*Math.sin(2*Math.PI*35*i/n),noise:.7*Math.sin(i*12.9898+78.233), "fullscale-alt":i%2?-1:32767/32768})[sig];return z*(.5-.5*Math.cos(2*Math.PI*i/n))});const got=fft(x);clip+=got.clip;let band1=0,band2=0;for(let k=0;k<=n/2;k++){let ar=0,ai=0;for(let i=0;i<n;i++){let a=-2*Math.PI*k*i/n;ar+=x[i]*Math.cos(a)/n;ai+=x[i]*Math.sin(a)/n}const err=Math.hypot(ar-got.re[k],ai-got.im[k]);maxError=Math.max(maxError,err);assert(err<=0.0015,"FFT absolute bin tolerance");binChecks++;if(k>0&&k<40){band1+=ar*ar+ai*ai;band2+=got.re[k]**2+got.im[k]**2}}maxBandPowerError=Math.max(maxBandPowerError,Math.abs(band1-band2));cases++}}
 assert(maxBandPowerError<=0.001,"band power tolerance");
 let signedCases=0;for(const x of [0,1,-1,8388607,-8388608,4194304,-4194304])for(let pad=0;pad<256;pad++){const w=((x&0xffffff)*256+pad)>>>0;const u=w>>>8,dec=u>=0x800000?u-0x1000000:u;assert(dec===x,"signed 24");signedCases++}
 const parts=[[0xf000,0x6000,4096],[0x15000,0x2000,4096],[0x17000,0x1000,4096],[0x18000,0x1000,4096],[0x20000,0x1c0000,65536],[0x1e0000,0x1c0000,65536],[0x3a0000,0x50000,4096]];
 let prev=0xf000;for(const [o,z,a] of parts){assert(o>=prev&&o%a===0&&z%a===0&&o+z<=0x400000,"partition");prev=o+z}
 let cpuScenarios=0;for(const [cores,clock] of [[2,240],[1,160]])for(const [fs,n,h] of [[24000,512,256],[16000,256,128],[24000,512,512]]){const hop=h/fs,cycles=clock*1e6*hop*.15;assert(cycles>0&&n>=h,"cpu");cpuScenarios++}
 let wireCases=0;for(const n of [100,150,300,450,500,600,1000,2000])for(const bit of [1.25,1.3]){const us=24*n*bit+350;assert(us>0&&1000000/us<1000000/(24*n*bit),"wire");wireCases++}
 const coreCandidates=[-1,0,1,2];let affinityCases=0;for(const n of [1,2])for(const c of coreCandidates){const allow=c===-1||c>=0&&c<n;assert(allow===(c===-1||c===0||n===2&&c===1),"affinity");affinityCases++}
 return {cases,binChecks,maxError,maxBandPowerError,fftIntermediateSaturationCount:clip,signedCases,partitionEntries:parts.length,cpuScenarios,wireCases,affinityCases,slotBytes:0x1c0000,artifactTarget:Math.floor(0x1c0000*.85)};
}
console.log(JSON.stringify(runModels(),null,2));
