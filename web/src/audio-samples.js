// One mono buffer per cue. Keep synthesis off the frame loop and the number
// of playing sources independent of the number of layers in each sound.
const rate=24000, turn=2*Math.PI
const white=()=>Math.random()*2-1

function strike(ctx,duration,compose) {
  const buffer=ctx.createBuffer(1,Math.ceil(duration*rate),rate)
  const data=buffer.getChannelData(0)
  // A brief attack, exponential decay and either filtered grit or a mode
  // whose pitch drops as the struck material relaxes. All times in seconds.
  function layer(start,level,decay,hz,noise=false,sweep=0,attack=.002) {
    const offset=Math.round(start*rate)
    const low=1-Math.exp(-turn*hz/rate),high=1-Math.exp(-turn*hz*.18/rate)
    const end=Math.min(data.length,offset+Math.ceil(decay*rate*6))
    let body=0,bass=0,phase=0
    for(let i=offset;i<end;i++) {
      const t=(i-offset)/rate
      let value
      if(noise) {
        body+=low*(white()-body)
        bass+=high*(body-bass)
        value=(body-bass)/Math.sqrt(low)
      } else {
        phase+=turn*hz/rate*(1+sweep*Math.exp(-t/.018))
        value=Math.sin(phase)
      }
      data[i]+=value*level*Math.min(1,t/attack,(end-i)/64)*Math.exp(-t/decay)
    }
  }
  const grit=(start,level,decay,hz,attack)=>layer(start,level,decay,hz,true,0,attack)
  const ring=(start,level,decay,hz,sweep)=>layer(start,level,decay,hz,false,sweep)
  compose(grit,ring)
  return buffer
}

function boot(ctx,metal,shuffle) {
  return strike(ctx,metal?.61:.34,(grit,ring)=>{
    const heel=shuffle?.044:0
    if(shuffle)grit(0,.18,.053,2600,.026)
    grit(heel,.45,.025,580)
    ring(heel,.34,.036,76,.86)
    grit(heel+.004,.22,.014,3600)
    // Sole rolls onto the toe, followed by grit under the ball of the foot.
    grit(heel+.043,.22,.032,320)
    grit(heel+.058,.16,.047,metal?3700:1700,.011)
    if(metal) {
      ring(heel,.15,.104,237)
      ring(heel,.12,.073,612)
      ring(heel+.041,.12,.052,1529)
    }
  })
}

// The low, pitched-down impact carries the weight. The outer layer and
// struck surface settle independently, baked into the same mono buffer.
function body(ctx,kit,steel) {
  return strike(ctx,.46,(g,r)=>{
    r(0,.51,.058,64,1.28)
    g(0,.49,.038,370)
    g(.023,.31,.042,205,.007)
    if(kit==='plate') {
      g(0,.39,.015,4900)
      r(.003,.21,.048,417)
      r(.006,.14,.029,1302)
      g(.041,.31,.012,2900)
      r(.073,.12,.031,733)
    } else {
      g(.004,.38,.043,1020,.006)
      g(.037,.33,.058,2100,.023)
      if(kit==='vest') {
        g(.013,.28,.016,3200)
        r(.025,.16,.028,244)
        g(.065,.24,.024,1700)
      }
    }
    if(steel) {
      r(0,.23,.093,218)
      r(.008,.11,.064,583)
      r(.031,.08,.042,1470)
    } else g(.013,.26,.023,810)
  })
}

function scrape(ctx,steel) {
  return strike(ctx,.32,(g,r)=>{
    g(0,.48,.078,610,.018)
    g(.014,.42,.093,steel?4200:2200,.033)
    for(const t of [.023,.041,.083,.097,.127,.168])g(t,.22,.012,3500)
    if(steel) {
      r(.014,.09,.049,728)
      r(.097,.08,.042,464)
    }
  })
}

export function cues(ctx) {
  return {
    // The pitch rises with each clear. A longer chord marks the exit.
    clear:strike(ctx,.31,(_,r)=>{
      r(0,.18,.042,659,0)
      r(.065,.15,.055,988,0)
    }),
    finish:strike(ctx,.84,(_,r)=>{
      for(const [i,hz] of [494,659,831,988].entries())r(.09*i,.16,.107,hz,0)
    }),
    tag:strike(ctx,.58,(g,r)=>{
      g(0,.35,.029,450)
      r(0,.46,.084,104,.8)
      r(.115,.39,.091,71,.55)
      r(.117,.12,.065,213,.1)
    }),
    // A short bright edge over a falling bass note, followed by a softer
    // wash. All layers share a single voice and the room convolution.
    wave:strike(ctx,.94,(g,r)=>{
      g(0,.43,.012,5400,.0007)
      g(0,.61,.038,1080)
      r(.003,.66,.095,49,2.3)
      r(.017,.23,.071,114,1.04)
      g(.013,.58,.144,205,.009)
      g(.049,.24,.141,680,.035)
      for(const t of [.074,.117,.165,.232])g(t,.089,.019,3100)
    }),
    concrete:boot(ctx,false,false),metal:boot(ctx,true,false),
    shuffle:boot(ctx,false,true),grate:boot(ctx,true,true),
    clothDrop:body(ctx,'cloth',false),clothSteel:body(ctx,'cloth',true),
    vestDrop:body(ctx,'vest',false),vestSteel:body(ctx,'vest',true),
    plateDrop:body(ctx,'plate',false),plateSteel:body(ctx,'plate',true),
    scrape:scrape(ctx,false),scrapeSteel:scrape(ctx,true),
    skin:strike(ctx,.32,(g,r)=>{
      g(0,.55,.018,1700);r(0,.52,.039,89,1.56);g(.013,.47,.043,370)
    }),
    cloth:strike(ctx,.39,(g,r)=>{
      g(0,.46,.031,1020);r(.002,.34,.044,83,1);g(.035,.24,.058,2700,.017)
    }),
    vest:strike(ctx,.46,(g,r)=>{
      g(0,.58,.036,630);r(0,.4,.052,106,.74)
      g(.015,.34,.011,4100);r(.048,.13,.025,462);g(.056,.26,.039,1500)
    }),
    plate:strike(ctx,.69,(g,r)=>{
      g(0,.59,.018,4600);g(.006,.35,.04,440)
      r(0,.33,.093,318);r(.002,.21,.077,790);r(0,.13,.041,2316)
    }),
    split:strike(ctx,.47,(g,r)=>{
      g(.019,.5,.009,3400);r(.021,.31,.021,156,2.3)
      for(const t of [.036,.049,.078,.094,.14])g(t,.3,.014,1280)
      g(.096,.31,.055,410)
    }),
    fall:strike(ctx,.57,(g,r)=>{
      g(0,.27,.085,2400,.048);g(.11,.42,.095,720,.068)
      r(.14,.1,.027,572);g(.17,.29,.023,3000);g(.24,.19,.083,1500,.044)
    }),
    land:strike(ctx,.6,(g,r)=>{
      r(0,.5,.068,56,1.25);g(0,.47,.049,440)
      g(.019,.29,.021,3200);r(.044,.26,.046,95,.72)
      g(.078,.29,.074,680);g(.137,.24,.043,2200);r(.15,.07,.042,413)
    })
  }
}

// The two fans use different playback speeds and start offsets. Integral
// cycle counts and a short filter preroll make the seam continuous.
export function turbine(ctx) {
  const buffer=ctx.createBuffer(1,rate*5,rate),data=buffer.getChannelData(0)
  for(let i=0;i<data.length;i++)data[i]=white()
  let air=0,duct=0,rumble=0
  for(let i=-1024;i<data.length;i++) {
    air+=.26*(data[i<0?i+data.length:i]-air)
    duct+=.045*(air-duct)
    rumble+=.009*(duct-rumble)
    if(i<0)continue
    const cycle=turn*i/data.length
    const rotor=cycle*239+.27*Math.sin(2*cycle)
    const wash=(duct-rumble)*.88+(air-duct)*.12
    data[i]=wash*(1+.1*Math.sin(57*cycle)+.08*Math.sin(cycle))
      +.063*Math.sin(rotor)+.037*Math.sin(2*rotor)+.012*Math.sin(6*rotor)
  }
  return buffer
}

// Sparse early reflections followed by a diffuse, darker stereo tail.
export function room(ctx) {
  const sr=ctx.sampleRate,buffer=ctx.createBuffer(2,Math.ceil(sr*1.1),sr)
  for(let ch=0;ch<2;ch++) {
    const data=buffer.getChannelData(ch)
    let diffuse=0
    for(let i=Math.ceil(.029*sr);i<data.length;i++) {
      diffuse+=.32*(white()-diffuse)
      data[i]=diffuse*.009*Math.exp(-6*i/sr)*Math.min(1,(i/sr-.029)/.046)
    }
    for(const time of [.021,.046,.064,.082])data[Math.round(sr*(time+ch*.003))]+=.06
  }
  return buffer
}
