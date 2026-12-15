import * as T from 'three/webgpu'
import { batch, box, label, mesh, oval, pipe, placard, shell, vec } from './mesh.js'

import { importedMotion } from './split-skin.js'
import { animate } from './animation.js'
import { faceMotion, skinMotion } from './deform.js'
import { proportions } from './proportions.js'
import { animationDefaults } from './config.js'
import { recon, elbowSkin } from './recon.js'

const sides=[-1,1]
// Faceted plate in local XY. Separate backing and face edges catch light at grazing angles.
function plate(g,m,points,z,depth=.012,r=.004,tilt=0) {
  const shape=new T.Shape(points.map(p=>new T.Vector2(...p)))
  const geo=new T.ExtrudeGeometry(shape,{depth,bevelThickness:r,bevelSize:r,bevelSegments:2})
  return mesh(g,geo,m,[0,0,z],[0,tilt,0])
}
function stud(g,m,x,y,z,r=.005) {
  pipe(g,m,[x,y,z],[x,y,z+.004],r,8)
}

function helmet(g,m) {
  shell(g,m.rubber,[[-.046,.075,.083],[.04,.085,.082],[.19,.113,.105]])
  shell(g,m.black,[[.006,.065,.085,.019],[.03,.103,.115,.012],[.133,.128,.134],[.212,.119,.128],[.261,.078,.08]],.84)
  // One continuous curved optical surface, recessed into the brow.
  shell(g,m.visor,[[.08,.07,.101,.026],[.1,.118,.122,.022],[.162,.13,.139,.017],[.183,.121,.132,.009]],.81,40)
  shell(g,m.guard,[[.157,.132,.155,.003],[.183,.143,.156,.001],[.232,.131,.135,-.012],[.268,.101,.115,-.008],[.28,.066,.064,-.008]],.78)
  shell(g,m.armor,[[.174,.134,.158,.005],[.19,.145,.158,.004],[.227,.137,.148,-.004],[.262,.121,.131,-.007],[.29,.082,.101,-.009],[.3,.044,.066,-.012]],.79,24)
  box(g,m.guard,[0,.266,-.115],[.081,.048,.044],.009,[.42,0,0])
  box(g,m.black,[0,.208,.163],[.075,.044,.025],.008,[-.21,0,0])
  box(g,m.guard,[0,.211,.175],[.06,.024,.014],.003)
  box(g,m.led,[.013,.212,.184],[.023,.007,.003])
  for(const s of sides) {
    const mirror=pts=>pts.map(([x,y])=>[x*s,y])
    plate(g,m.guard,mirror([[.037,.02],[.091,.034],[.125,.11],[.113,.148],[.081,.099],[.031,.073]]),.131,.015,.006,s*.43)
    plate(g,m.armor,mirror([[.049,.031],[.083,.044],[.107,.107],[.095,.102],[.077,.083],[.046,.071]]),.151,.008,.003,s*.43)
    for(let i=0;i<3;i++)box(g,m.black,[s*(.064+i*.007),.052+i*.008,.139-i*.0025],[.018,.003,.008],.001,[0,s*.44,-s*.37])
    box(g,m.black,[s*.129,.117,-.019],[.044,.126,.125],.02,[.22,0,0])
    pipe(g,m.guard,[s*.133,.117,-.022],[s*.16,.117,-.022],.058,10)
    pipe(g,m.armor,[s*.16,.117,-.022],[s*.165,.117,-.022],.045,10)
    box(g,m.black,[s*.165,.117,-.022],[.012,.043,.04],.005)
    box(g,m.orange,[s*.16,.116,.034],[.009,.054,.007],.002,[.22,0,0])
    box(g,m.guard,[s*.135,.2,-.036],[.027,.038,.144],.008,[0,0,s*.25])
    for(let i=0;i<4;i++)box(g,m.black,[s*.149,.201,-.085+i*.024],[.005,.024,.011],.002)
    box(g,m.orange,[s*.093,.199,.144],[.025,.034,.012],.003,[-.14,s*.42,0])
    pipe(g,m.black,[s*.095,.041,-.052],[s*.075,.018,-.117],.016)
  }
  plate(g,m.black,[[-.053,.069],[-.031,.09],[.031,.09],[.053,.069],[.034,.006],[-.034,.006]],.134,.019,.007)
  for(let i=0;i<5;i++)box(g,m.guard,[0,.022+.012*i,.159],[.055+.004*i,.005,.009],.001)
  box(g,m.armor,[0,.006,.13],[.078,.023,.061],.008)
  box(g,m.guard,[0,.092,-.131],[.164,.11,.037],.01)
  box(g,m.orange,[0,.108,-.153],[.075,.009,.004])
}
function thorax(g,m,s,number) {
  shell(g,m.suit,[[-.08,.144,.11],[.09,.18,.125],[.22,.211,.138],[.34,.241,.125],[.39,.209,.113],[.45,.107,.093]],.85,24,.03)
  shell(g,m.black,[[.155,.187,.13],[.206,.222,.155],[.346,.243,.148],[.406,.176,.133],[.439,.131,.113]],.62)
  for(let i=0;i<3;i++) {
    const y=i*.065
    shell(g,m.guard,[[y-.018,.155+y*.27,.118+y*.12],[y,.17+y*.27,.132+y*.12],[y+.046,.166+y*.27,.132+y*.12],[y+.063,.155+y*.27,.119+y*.12]],.61)
    plate(g,m.black,[[-.079,y+.047],[.079,y+.047],[.051,y+.007],[-.051,y+.007]],.128+y*.12,.01)
    box(g,m.guard,[0,y+.033,.147+y*.12],[.098,.01,.007],.002)
  }
  shell(g,m.guard,[[.386,.142,.131],[.41,.172,.151],[.441,.158,.153],[.453,.151,.144]],.74)
  shell(g,m.black,[[.447,.144,.129],[.456,.152,.14],[.462,.142,.131]])
  for(const s of sides) {
    const mirror=pts=>pts.map(([x,y])=>[s*x,y])
    plate(g,m.guard,mirror([[.007,.157],[.135,.179],[.213,.237],[.231,.33],[.174,.395],[.008,.36]]),.148,.021,.011,s*.16)
    plate(g,m.armor,mirror([[.012,.215],[.13,.231],[.203,.265],[.224,.327],[.168,.395],[.013,.358]]),.18,.019,.008,s*.23)
    plate(g,m.armor,mirror([[.014,.166],[.134,.188],[.186,.228],[.123,.215],[.012,.201]]),.17,.013,.004,s*.21)
    box(g,m.black,[s*.184,.382,.103],[.065,.07,.133],.014,[-.33,s*.29,0])
    box(g,m.guard,[s*.18,.408,.088],[.061,.017,.135],.005,[-.26,s*.3,0])
    for(const i of [0,1,2])box(g,m.black,[s*.212,.219+i*.04,.065],[.038,.019,.147],.003)
    for(const [x,y] of [[.031,.233],[.185,.292],[.154,.37]])stud(g,m.black,s*x,y,.207-x*.22)
    box(g,m.black,[s*.189,.112,0],[.046,.11,.137],.014)
    box(g,m.guard,[s*.192,.095,.014],[.055,.044,.142],.006)
    // Rear heat sinks and the two strap routes wrap over the trapezius.
    box(g,m.guard,[s*.12,.298,-.168],[.105,.262,.12],.021,[.04,0,-s*.08])
    box(g,m.armor,[s*.119,.323,-.228],[.084,.173,.022],.013)
    for(let i=0;i<6;i++)box(g,m.black,[s*.118,.28+.018*i,-.241],[.053,.008,.007],.001)
    pipe(g,m.rubber,[s*.12,.4,-.176],[s*.175,.424,-.042],.02)
  }
  box(g,m.black,[0,.277,-.213],[.121,.33,.127],.018)
  for(let i=0;i<6;i++)box(g,m.guard,[0,.17+i*.037,-.279],[.088,.023,.013],.003)
  box(g,m.orange,[0,.401,-.275],[.105,.024,.017],.003)
  box(g,m.black,[0,.34,.209],[.064,.058,.021],.005)
  box(g,m.led,[0,.349,.222],[.035,.009,.006],.002)
  for(let i=0;i<3;i++)box(g,m.orange,[-.081-i*.025,.295,.192-i*.006],[.014,.082,.007],.001,[0,-.23,-.28])
  placard(g,number,[.103,.299,.189],.096,.058,[0,.23,0])
}
function pelvis(g,m) {
  shell(g,m.suit,[[-.131,.078,.08],[-.092,.169,.122],[.033,.197,.147],[.153,.157,.116],[.226,.146,.116]],.74,20,.04)
  shell(g,m.black,[[.053,.19,.138],[.07,.203,.154],[.13,.198,.15],[.147,.182,.139]],.56)
  for(const s of sides) {
    for(let i=0;i<3;i++) {
      const a=s*(.65+i*.54),x=.202*Math.sin(a),z=.17*Math.cos(a)
      box(g,m.rubber,[x,.072,z],[.087,.131,.062],.01,[0,a,0])
      box(g,m.guard,[x*1.086,.097,z*1.112],[.089,.061,.056],.009,[0,a,0])
      box(g,m.black,[x*1.225,.077,z*1.293],[.021,.058,.011],.002,[0,a,0])
    }
  }
  plate(g,m.guard,[[-.073,.052],[.073,.052],[.05,-.069],[0,-.094],[-.05,-.069]],.132,.022,.008)
  box(g,m.guard,[0,.104,.17],[.128,.073,.044],.008)
  box(g,m.black,[0,.104,.194],[.085,.047,.009],.004)
  box(g,m.silver,[0,.104,.201],[.054,.022,.004],.002)
}
function arm(g,m,s,number) {
  shell(g,m.suit,[[-.332,.068,.065],[-.291,.079,.08],[-.264,.085,.087],[-.235,.08,.081],[-.198,.088,.096],[-.121,.096,.101],[-.07,.099,.108],[.02,.106,.111],[.078,.064,.07]],.95,20,.044)
  shell(g,m.black,[[-.247,.081,.082],[-.206,.09,.099],[-.134,.093,.103]],.82)
  shell(g,m.guard,[[-.156,.102,.107,0,s*.018],[-.133,.118,.133,0,s*.02],[.029,.136,.146],[.082,.101,.101]],.52)
  shell(g,m.armor,[[-.121,.116,.136,0,s*.026],[-.091,.131,.151,0,s*.024],[.022,.143,.155,0,s*.006],[.067,.113,.138],[.084,.092,.113]],.49,12)
  shell(g,s===1?m.orange:m.guard,[[-.111,.13,.15,0,s*.026],[-.077,.139,.16,0,s*.022]],.64,16)
  box(g,m.guard,[s*.139,-.01,0],[.027,.105,.155],.01,[0,0,s*.17])
  placard(g,number,[s*.155,-.019,0],.113,.058,[0,s*Math.PI/2,.15])
  for(const i of [-1,1])stud(g,m.guard,s*.062,-.037,i*.153)
  for(let i=0;i<3;i++)box(g,m.black,[.023*s,-.046+i*.015,.154],[.069,.006,.011],.001,[0,0,s*.04])
  box(g,m.guard,[s*.078,-.202,0],[.031,.085,.142],.009)
}
function forearm(g,m,s) {
  oval(g,m.rubber,[0,0,0],[.076,.076,.076])
  oval(g,m.guard,[0,.013,-.055],[.08,.081,.058])
  shell(g,m.suit,[[-.286,.052,.052],[-.213,.061,.06],[-.128,.083,.076],[-.051,.077,.071],[.008,.06,.06]],1,16,.043)
  shell(g,m.guard,[[-.258,.056,.065],[-.236,.068,.073],[-.093,.087,.093],[-.062,.079,.078]],.66)
  box(g,m.armor,[.056*s,-.158,.031],[.063,.179,.124],.018,[-.09,s*.54,-s*.12])
  box(g,m.black,[0,-.265,0],[.128,.031,.113],.01)
  box(g,m.black,[s*.073,-.161,.068],[.031,.101,.044],.006,[0,s*.55,-s*.12])
  for(let i=0;i<3;i++)box(g,s===1?m.led:m.orange,[s*.082,-.137-.021*i,.088],[.016,.006,.012],.001)
}
function glove(g,m,s) {
  box(g,m.suit,[0,-.046,0],[.074,.107,.105],.023)
  box(g,m.guard,[s*.032,-.051,0],[.021,.073,.09],.009)
  for(let i=0;i<4;i++) {
    const z=.035-.024*i, l=.124-.009*Math.max(i-1,0)
    box(g,m.rubber,[.013*s,-.101,z],[.036,.061,.023],.009,[0,0,-s*.22])
    box(g,m.black,[-.016*s,-l,z],[.058,.027,.022],.007,[0,0,s*.26])
    box(g,m.guard,[.031*s,-.084,z],[.013,.022,.021],.004)
  }
  box(g,m.rubber,[-s*.034,-.066,.046],[.037,.083,.039],.012,[.39,0,-s*.2])
}
function thigh(g,m,s) {
  shell(g,m.suit,[[-.444,.068,.068],[-.394,.084,.086],[-.359,.09,.104],[-.301,.099,.109],[-.221,.107,.114],[-.162,.109,.116],[-.074,.113,.12],[.02,.097,.105],[.065,.084,.091]],.89,24,.04)
  for(const y of [-.309,-.159])shell(g,m.rubber,[[y,.106,.118],[y+.038,.11,.123]],.85)
  plate(g,m.guard,[[-.058,-.324],[.058,-.324],[.085,-.143],[.052,-.096],[-.066,-.097],[-.092,-.148]],.091,.021,.009)
  plate(g,m.armor,[[-.047,-.296],[.044,-.296],[.074,-.151],[.043,-.111],[-.054,-.115],[-.076,-.157]],.12,.012,.006)
  for(const e of sides) {
    stud(g,m.black,e*.042,-.151,.138)
    stud(g,m.black,e*.031,-.269,.138)
  }
  box(g,m.guard,[0,-.249,.137],[.084,.009,.007],.002)
  box(g,m.guard,[s*.11,-.198,0],[.071,.203,.16],.014,[0,0,-s*.07])
  box(g,m.black,[s*.138,-.174,0],[.046,.091,.145],.008)
  for(const z of [-.047,0,.047])box(g,m.guard,[s*.16,-.198,z],[.016,.108,.029],.004)
}
function shin(g,m,s) {
  shell(g,m.suit,[[-.446,.067,.071],[-.384,.07,.078],[-.343,.071,.075],[-.302,.065,.079],[-.235,.081,.09],[-.148,.086,.103,-.018],[-.09,.077,.091],[.021,.081,.081],[.067,.062,.062]],.9,20,.04)
  shell(g,m.guard,[[-.361,.069,.075],[-.321,.077,.089],[-.147,.094,.111,-.008],[-.097,.087,.096]],.77)
  plate(g,m.armor,[[-.042,-.342],[.042,-.342],[.076,-.149],[.062,-.103],[-.058,-.103],[-.076,-.149]],.102,.012,.006)
  for(let i=0;i<4;i++)box(g,m.guard,[0,-.281-i*.013,.122],[.063,.006,.008],.001)
  box(g,m.black,[s*.056,-.201,.114],[.013,.154,.012],.003,[0,0,-s*.129])
  oval(g,m.rubber,[0,0,.05],[.102,.119,.073])
  plate(g,m.guard,[[-.061,-.094],[.061,-.094],[.088,-.014],[.066,.067],[0,.09],[-.066,.067],[-.088,-.014]],.094,.029,.011)
  plate(g,m.armor,[[-.041,-.061],[.041,-.061],[.067,.001],[.037,.051],[-.037,.051],[-.067,.001]],.133,.016,.007)
  box(g,m.orange,[0,-.056,.16],[.049,.01,.005],.002)
  for(const y of [-.394,-.345])box(g,m.rubber,[0,y,0],[.158,.032,.173],.009)
}
function boot(g,m) {
  shell(g,m.rubber,[[-.102,.083,.15,.061],[-.064,.087,.164,.063],[-.02,.081,.155,.064],[.012,.074,.128,.042],[.072,.069,.08]],.55)
  box(g,m.black,[0,-.093,.057],[.181,.049,.344],.014)
  box(g,m.guard,[0,-.038,.164],[.168,.071,.133],.019,[.14,0,0])
  for(let i=0;i<5;i++)box(g,m.guard,[0,-.111,-.065+i*.064],[.181,.022,.04],.004)
  for(let i=0;i<3;i++)box(g,m.black,[0,.016+i*.025,.129-i*.022],[.119,.012,.029],.003,[.68,0,0])
}

// The origin of every rigid section is its joint, shared by posing and physics.
export function buildSoldier(scene,m,cfg,obstacles=[],model=null,idlePhase=0) {
  const number=model?null:label(cfg.bay,'#20272b')
  if(number)number.name=cfg.bay
  const ids=new Map([[pelvis,'Pelvis'],[thorax,'Chest'],[helmet,'Head'],[arm,'UpperArm'],
    [forearm,'Forearm'],[glove,'Hand'],[thigh,'Thigh'],[shin,'Shin'],[boot,'Foot']])
  const light=cfg.soldier.kit==='recon'
  const parts=[]
  const fit=proportions(cfg.soldier)
  function add(name,parent,offset,center,size,mass,draw,scale,s=0,limits=null) {
    const node=new T.Group()
    node.name=name
    const part={node,parent,scale,offset:vec(...offset),center:vec(...center).multiply(scale),
      size:vec(...size).multiply(scale),mass:mass*scale.x*scale.y*scale.z,limits,side:s}
    if(parent)part.offset.multiply(parent.scale)
    const id=ids.get(draw)+(s===0?'':s>0?'_L':'_R')
    part.id=id
    const skin=draw===arm||draw===forearm||draw===helmet
    part.surface=light?(skin?'skin':draw===thorax?'vest':'cloth'):'plate'
    if(model) {
      const slot=model.slots.get(id)
      slot.part=part
      if(parent)part.offset.copy(slot.pivot).applyMatrix4(parent.slot.inverse)
      part.slot=slot
      part.center.copy(slot.center)
      part.size.copy(slot.size)
      part.surface=cfg.soldier.surfaces?.[id]??(id==='Head'?'skin':id==='Chest'?'vest':'cloth')
      for(const {geometry,material} of slot.pieces) {
        const detail=material.userData.detail
        if(material.normalScale && (detail==='pores' || detail==='weave')) {
          const ref=detail==='pores'?m.skin:m.suit
          material.normalMap=ref.normalMap
          material.normalScale.copy(ref.normalScale)
          material.map??=ref.map
        }
        mesh(node,geometry,material)
      }
    } else {
      const design=light?types.get(draw)||draw:draw
      design(node,m,s,number)
      batch(node)
    }
    if(!model && !light && skin) {
      const trim=draw===arm?[.818,1,.87]:draw===forearm?[.95,1,.95]:[.92,1,.964]
      for(const mesh of node.children)mesh.geometry.scale(...trim)
    }
    // Bake each fit once. Posed nodes must remain rigid when reparented to Rapier.
    for(const child of node.children) {
      if(!model) {
        child.geometry.scale(scale.x,scale.y,scale.z)
        child.position.multiply(scale)
      }
      child.userData.part=part
    }
    part.meshes=node.children.slice()
    node.position.copy(part.offset)
    ;(parent?.node||scene).add(node)
    parts.push(part)
    return part
  }
  const types=new Map([[pelvis,recon.waist],[thorax,recon.vest],[helmet,recon.head],[arm,recon.arm],[forearm,recon.forearm],[glove,recon.glove],[thigh,recon.thigh],[shin,recon.shin],[boot,recon.boot]])
  const hips=add('Pelvis',null,cfg.subject,[0,light?.01:.033,0],[.34,.219,.254],11,pelvis,fit.pelvis)
  const chest=add('Torso',hips,[0,.17,0],[0,.223,-.01],light?[.37,.431,.31]:[.431,.442,.322],24,thorax,fit.torso,0,[-.31,.49])
  const head=add(light||model?'Head':'Helmet',chest,[0,light?.43:.422,.02],[0,.147,0],light?[.179,.268,.204]:[.261,.299,.263],5,helmet,fit.head,0,[-.48,.56])
  const limbs=sides.map(s=>{
    const dir=s===1?'Left ':'Right '
    const shoulder=add(dir+'upper arm',chest,[s*(light?.199:.26),light?.326:.314,-.002],[0,-.124,0],light?[.139,.34,.153]:[.185,.36,.188],3.3,arm,fit.upper,s)
    const elbow=add(dir+'forearm',shoulder,[0,-.316,0],[0,-.132,0],light?[.102,.27,.107]:[.147,.27,.155],2,forearm,fit.forearm,s,[-2.32,.09])
    const wrist=add(dir+'hand',elbow,[0,-.285,0],[0,-.063,0],[.093,.144,.104],.84,glove,fit.hand,s,[-.46,.44])
    const hip=add(dir+'thigh',hips,[s*(light?.094:.115),0,0],[0,-.207,0],light?[.176,.404,.2]:[.198,.404,.209],8.3,thigh,fit.leg,s,[-1.54,.55])
    const knee=add(dir+'shin',hip,[0,-.434,0],[0,-.186,0],light?[.138,.44,.157]:[.164,.44,.184],4,shin,fit.leg,s,[-.08,2.28])
    const ankle=add(dir+'foot',knee,[0,-.436,0],[0,-.044,.057],light?[.126,.154,.294]:[.17,.157,.315],1.4,boot,fit.foot,s,[-.48,.41])
    // Give the elbows room around loaded vests and wide belts.
    const gearWidth=Math.max(chest.size.x,hips.size.x)*.5
    const clearance=model?T.MathUtils.clamp((gearWidth+elbow.size.x*.5-Math.abs(shoulder.offset.x))/(-elbow.offset.y)-.17,0,.16):0
    return {s,shoulder,elbow,wrist,hip,knee,ankle,clearance}
  })
  const seams=light?limbs.map(l=>elbowSkin(l.shoulder,l.elbow,m.skin)):[]
  const legs=limbs.flatMap(l=>[l.hip,l.knee,l.ankle])
  // Leave a little flex at the knees and frame the whole body, including
  // leg-length changes that are independent of overall stature.
  const soles=limbs.map(({ankle})=>model?-ankle.slot.bounds.min.y:.121*fit.foot.y)
  const restHeight=Math.min(...limbs.map(({hip,knee,ankle},i)=>
    soles[i]-hip.offset.y-knee.offset.y-ankle.offset.y-.032*fit.leg.y))
  const heightScale=(restHeight+chest.offset.y+head.offset.y+head.center.y+head.size.y/2)/1.82
  const rig={parts,hips,head,chest,legs,limbs,soles,restHeight,heightScale}
  const settings={...animationDefaults,...cfg.animation}
  let stride=settings.stepWidth
  const [x,,z]=cfg.subject
  for(const box of obstacles) {
    if(box.max.y<=.01||box.min.y>2*heightScale||box.min.z>z+.45*heightScale||box.max.z<z-.45*heightScale)continue
    const room=Math.max(box.min.x-x,x-box.max.x)-.46*Math.max(fit.torso.x,fit.upper.x)
    stride=Math.min(stride,Math.max(0,room/3))
  }
  // Leave space for a short recovery step from any sidestep endpoint.
  rig.canBrace=stride>=.01 && !obstacles.some(box=>box.max.y>.01 &&
    box.min.y<2*heightScale && box.max.z>z-.6 && box.min.z<z+.6 &&
    box.max.x>x-3*stride-.62 && box.min.x<x+3*stride+.62)
  const motion=animate(rig,settings,stride,idlePhase)
  const skin=model?importedMotion(model.slots):light?skinMotion(rig,m):null
  // The reference head advertises calibrated landmarks via glTF material extras.
  // Leave unrelated heads and weighted facial meshes untouched.
  const face=head.slot?.pieces.find(p=>!p.links.length && p.material.userData.reconFaceScale>0 && Number.isFinite(p.material.userData.reconFaceScale))
  const landmarks=model && cfg.soldier.face
  const expression=landmarks?faceMotion(head,head.meshes[landmarks.piece??0].geometry,1,landmarks)
    :face?faceMotion(head,face.geometry,face.material.userData.reconFaceScale*model.scale):null
  function pose() {
    motion.reset()
    motion.update(0,null,false)
  }
  function bend() {
    skin?.(motion.face)
    expression?.(motion.face)
    for(const seam of seams)seam()
  }
  pose()
  return {...rig,motion,pose,bend,stride}
}
