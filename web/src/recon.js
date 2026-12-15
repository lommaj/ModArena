import * as T from 'three/webgpu'
import { vec, box, label, mesh, oval, pipe, placard, shell } from './mesh.js'

const sides=[-1,1]
function head(g,m) {
  const face=m.head.scene.getObjectByProperty('isMesh',true)
  const geo=face.geometry.clone()
  geo.scale(.171,.176,.174)
  geo.translate(0,.129,.025)
  // Smooth the normals across texture islands without welding UVs.
  const sums=new Map(),{position,normal}=geo.attributes
  geo.computeVertexNormals()
  const keys=[]
  for(let i=0;i<position.count;i++) {
    const key=[position.getX(i),position.getY(i),position.getZ(i)].map(x=>Math.round(x*1e5)).join(',')
    keys.push(key)
    if(!sums.has(key))sums.set(key,vec())
    sums.get(key).add(vec().fromBufferAttribute(normal,i))
  }
  // Average the directions of neighboring triangles on the broad planes
  // without averaging across the sharp creases around the eyes or mouth.
  const smooth=new Map()
  for(const [key,n] of sums)smooth.set(key,n.normalize().clone().multiplyScalar(4))
  if(geo.index)for(let i=0;i<geo.index.count;i++) {
    const a=keys[geo.index.getX(i)],b=keys[geo.index.getX(i%3===2?i-2:i+1)]
    if(sums.get(a).dot(sums.get(b))>.92)smooth.get(a).add(sums.get(b))
  }
  for(const [i,key] of keys.entries()){
    const n=smooth.get(key).normalize()
    normal.setXYZ(i,n.x,n.y,n.z)
  }
  face.material.metalness=0
  // Keep the face's authored skin, brow and beard response to raking light.
  face.material.normalMap??=m.grain
  face.material.normalScale.set(.38,.38)
  face.material.roughness=face.material.roughnessMap?.78:.64
  mesh(g,geo,face.material)
  shell(g,m.skin,[[-.038,.08,.076,-.011],[-.009,.069,.065,-.008],[.033,.062,.064,-.007],
    [.068,.06,.064,-.004],[.093,.060,.065,-.002],[.127,.061,.068]],1,36)
  // Low-profile radio earpiece, with the cheek and jaw left visible.
  box(g,m.black,[-.091,.121,.001],[.031,.062,.049],.011,[.22,0,0])
  box(g,m.guard,[-.106,.124,.003],[.014,.036,.034],.006)
  box(g,m.led,[-.113,.126,.008],[.003,.006,.009])
  pipe(g,m.rubber,[-.094,.113,.014],[-.087,.061,.062],.003)
  pipe(g,m.rubber,[-.087,.061,.062],[-.051,.049,.114],.003)
  oval(g,m.black,[-.049,.049,.114],[.014,.008,.009])
}
function vest(g,m,s,number) {
  shell(g,m.suit,[[-.113,.146,.112],[-.08,.153,.124],[-.046,.151,.127],
    [-.027,.16,.129],[-.01,.152,.12],[.006,.153,.12],[.04,.15,.118],
    [.129,.162,.123],[.236,.183,.134],[.316,.204,.131],[.353,.201,.12],
    [.383,.167,.106],[.405,.127,.102],[.433,.086,.082]],.91,36,.022)
  // A folded collar that narrows into the neck below the jaw.
  shell(g,m.suit,[[.36,.116,.116,.009],[.381,.12,.118,.009],[.398,.108,.111,.01],
    [.412,.101,.109,.01],[.428,.104,.108,.01],[.444,.092,.101,.012],[.448,.076,.084,.012]],.92,36,.032)
  for(let j=0;j<2;j++) {
    const y=.391+j*.029
    const fold=shell(g,m.suit,[[y,.106,.109,.012],[y+.009,.115,.117,.012],[y+.016,.101,.107,.011]],.95,36,.024)
    fold.rotation.z=(j-.5)*.1
  }
  // A low, soft carrier with webbing loops, keeper straps and a hydration pack.
  shell(g,m.olive,[[.069,.163,.128],[.079,.178,.139],[.16,.184,.144],[.251,.197,.152],[.288,.178,.141],[.357,.11,.131]],.71,24,.014)
  box(g,m.webbing,[0,.213,.13],[.294,.25,.069],.031,[.065,0,0])
  box(g,m.olive,[0,.216,.148],[.275,.224,.055],.021,[.065,0,0])
  for(let j=0;j<5;j++) {
    const y=.12+.033*j
    box(g,m.webbing,[0,y,.18],[.268,.024,.008],.003)
    for(let i=-3;i<=3;i++)box(g,m.olive,[i*.036,y,.186],[.032,.023,.008],.003)
  }
  for(const side of sides) {
    const x=.137*side
    box(g,m.webbing,[x,.342,.118],[.059,.168,.037],.012,[-.53,.13*side,-.123*side])
    box(g,m.olive,[x,.383,0],[.061,.053,.213],.02,[.14,0,0])
    box(g,m.black,[x,.319,.149],[.064,.049,.027],.007,[-.34,0,0])
    box(g,m.webbing,[x,.319,.162],[.039,.031,.012],.004,[-.34,0,0])
    for(const y of [.087,.175,.212])box(g,m.webbing,[side*.172,y,0],[.031,.03,.167],.007)
    box(g,m.webbing,[side*.166,.139,.092],[.046,.109,.069],.01,[0,side*.67,0])
    box(g,m.black,[side*.174,.158,.115],[.039,.025,.049],.006,[0,side*.67,0])
    box(g,m.webbing,[x,.31,-.119],[.061,.155,.035],.01,[.44,0,0])
  }
  for(let i=-1;i<=1;i++) {
    box(g,m.olive,[.087*i,.119,.201],[.081,.119,.065],.012)
    box(g,m.webbing,[.087*i,.141,.233],[.083,.069,.021],.009)
    box(g,m.black,[.087*i,.118,.246],[.023,.037,.012],.005)
  }
  box(g,m.rubber,[-.062,.297,.177],[.123,.055,.014],.006)
  placard(g,label('QF   '+number.name,'#dcd8ba'),[-.062,.298,.185],.106,.037)
  box(g,m.black,[.087,.295,.18],[.056,.069,.021],.007)
  for(let i=0;i<3;i++)box(g,m.guard,[.088,.281+.009*i,.193],[.033,.005,.004],.001)
  box(g,m.led,[.096,.315,.193],[.01,.004,.003])
  for(let i=0;i<3;i++)box(g,m.orange,[-.097+i*.014,.224,.194],[.007,.041,.003],.001,[0,0,-.37])
  for(const side of sides) {
    for(const z of [.083,.135])box(g,m.suit,[side*.143,.368,z],[.063,.012,.021],.004,[-.51,0,-.123*side])
    for(let j=0;j<9;j++) {
      box(g,m.cloth,[side*.123,.082+.009*j,.238],[.004,.005,.002],.0007)
    }
  }
  box(g,m.webbing,[0,.225,-.158],[.247,.302,.109],.042,[.016,0,0])
  box(g,m.olive,[0,.217,-.203],[.212,.242,.059],.021)
  for(const y of [.134,.168,.202,.236])box(g,m.webbing,[0,y,-.233],[.209,.022,.009],.003)
  box(g,m.black,[0,.295,-.232],[.084,.029,.014],.004)
  box(g,m.orange,[0,.295,-.24],[.055,.006,.004],.001)
}
function waist(g,m) {
  shell(g,m.cloth,[[-.051,.023,.05,-.005],[-.041,.072,.071,-.008],[-.022,.128,.097,-.006],
    [.007,.151,.106,-.005],[.048,.17,.118],[.08,.166,.121],[.096,.16,.114]],.92,36,.013)
  shell(g,m.rubber,[[.037,.173,.128],[.042,.178,.133],[.094,.177,.132],[.099,.17,.128]],.8,32)
  box(g,m.black,[0,.068,.137],[.083,.051,.016],.005)
  box(g,m.guard,[0,.068,.146],[.052,.023,.007],.002)
  box(g,m.cloth,[.002,-.004,.118],[.019,.09,.007],.003,[-.05,0,0])
  for(const s of sides)for(const a of [.48,.89,1.38,1.88,2.39,2.83]) {
    const x=.182*Math.sin(a)*s,z=.137*Math.cos(a)
    if(a===1.38 || a===1.88) {
      box(g,m.webbing,[x,.047,z],[.063,.099,.044],.009,[0,a*s,0])
      box(g,m.olive,[x*1.059,.074,z*1.09],[.064,.035,.042],.008,[0,a*s,0])
    } else box(g,m.cloth,[x,.066,z],[.015,.073,.015],.004,[0,s*a,0])
  }
}
// Subdivide lofts along their axis before adding muscle and cloth relief.
// Keep the end rings unchanged so the shared elbow seam remains coincident.
function contour(g,mat,rings,s,kind,power=1) {
  const dense=[]
  for(let i=0;i<rings.length-1;i++) {
    const a=rings[Math.max(i-1,0)],b=rings[i],c=rings[i+1],d=rings[Math.min(i+2,rings.length-1)]
    const n=Math.ceil((c[0]-b[0])/.006)
    for(let k=0;k<n;k++) {
      const t=k/n
      const row=[b[0]+(c[0]-b[0])*t]
      for(let axis=1;axis<=4;axis++) {
        const p=b[axis]||0,q=c[axis]||0
        const m0=(q-(a[axis]||0))*.5,m1=((d[axis]||0)-p)*.5
        row.push(p+(q-p)*t*t*(3-2*t)+t*(1-t)*((1-t)*m0-t*m1))
      }
      dense.push(row)
    }
  }
  dense.push(rings.at(-1))
  const geo=shell(g,mat,dense,power,48).geometry
  if(kind==='upper'||kind==='lower') {
    // The open ends meet at the shared elbow ring. Closed disks here would
    // intersect when the elbow bends. Cut surfaces are added on separation.
    const indices=geo.index.array,open=Array.from(indices.slice(0,(dense.length-1)*48*6))
    const first=kind==='upper'?(dense.length-1)*49:0
    for(let i=1;i<47;i++) {
      if(kind==='upper')open.push(first,first+i,first+i+1)
      else open.push(0,i+1,i)
    }
    geo.setIndex(open)
  }
  const pos=geo.attributes.position
  const gauss=x=>Math.exp(-x*x)
  for(let i=49;i<pos.count-49;i++) {
    const x=pos.getX(i),y=pos.getY(i),z=pos.getZ(i)
    const a=Math.atan2(s*x,z),side=Math.sin(a),front=Math.cos(a)
    let delta
    if(kind==='thigh'||kind==='shin') {
      const bend=kind==='thigh'?-.365:-.073
      const crease=gauss((y-bend)/.068)*(.55-.36*front)+.45*gauss((y+.284)/.048)
      const line=y*91+Math.sin(a*2+s)*1.4+side*2.3+Math.sin(y*38+s)*.76
      delta=.0019*Math.cos(a*7+3*y)+crease*(.0049*Math.sin(line)+.0018*Math.sin(line*1.73))
    } else if(kind==='upper') {
      const wave=gauss((y+.18)/.083)
      const tendon=gauss((side-.72)/.18)*Math.max(0,front)
      delta=wave*(.004*front**4-.0048*tendon)-.001*gauss((y+.248)/.036)
      delta+=.0022*gauss((y+.033)/.055)*side
      if(y>-.03)delta*=Math.max(0,1-(y+.03)*11)
    } else {
      const bulge=gauss((y+.093)/.063),cord=gauss((y+.176)/.091)
      delta=bulge*.0029*Math.cos(3*a+6*y)+cord*.0014*Math.sin(5*a-y*9)
      delta+=cord*.0013*gauss((a-.35-.19*Math.sin(25*y))/.078)
    }
    pos.setXYZ(i,x+s*side*delta,y,z+front*delta)
  }
  geo.computeVertexNormals()
}
function arm(g,m,s) {
  // Axial profiles follow the deltoid, biceps, tendon and elbow taper.
  contour(g,m.skin,[
    [-.316,.05,.052,-.004],[-.296,.048,.052,-.004],[-.276,.048,.055,-.002],
    [-.244,.052,.061,.002],[-.199,.059,.067,.005,s*.001],[-.165,.061,.07,.006],
    [-.129,.06,.071,.004],[-.097,.063,.073,.001],[-.068,.069,.078,0,s*.002],
    [-.038,.075,.084,0,s*.002],[-.011,.077,.087,.002,-s*.003],
    [.016,.074,.082,.004,-s*.008],[.04,.066,.072,.005,-s*.017],
    [.06,.053,.06,.005,-s*.03],[.073,.036,.045,.003,-s*.043],[.08,.013,.02,0,-s*.053]
  ],s,'upper')
  if(s===-1) {
    // Woven ID band, set well above the elbow.
    shell(g,m.suit,[[-.13,.063,.078,.004],[-.115,.064,.078,.003],[-.089,.068,.079]],.98,30)
    shell(g,m.orange,[[-.129,.064,.079,.004],[-.123,.065,.079,.004]],.99,30)
    box(g,m.webbing,[-.047,-.105,.045],[.041,.038,.019],.006,[0,-.85,0])
  }
}
function forearm(g,m,s) {
  contour(g,m.skin,[
    [-.291,.036,.036],[-.264,.037,.036,.001],[-.235,.038,.037,.002],
    [-.212,.04,.04,.004],[-.179,.044,.044,.005],[-.132,.05,.053,.006,s*.002],
    [-.094,.056,.058,.004,s*.004],[-.064,.058,.059,.001,s*.005],
    [-.038,.056,.057,.001,s*.003],[-.017,.052,.054,-.002],[0,.05,.052,-.004]
  ],s,'lower')
  if(s===1) {
    shell(g,m.rubber,[[-.245,.048,.046],[-.201,.05,.049]],.92,24)
    box(g,m.black,[.042,-.22,.023],[.024,.051,.063],.007,[0,.52,0])
    box(g,m.guard,[.053,-.22,.03],[.008,.041,.051],.004,[0,.52,0])
    box(g,m.led,[.058,-.219,.032],[.004,.022,.007],.001,[0,.52,0])
  }
  shell(g,m.rubber,[[-.3,.044,.044],[-.269,.046,.043]],.91,24)
}
function glove(g,m,s) {
  shell(g,m.suit,[[-.103,.025,.046],[-.091,.037,.054],[-.061,.038,.053],[-.039,.035,.048],[.008,.034,.041]],.68)
  box(g,m.rubber,[s*.032,-.063,.002],[.016,.053,.087],.008)
  for(let i=0;i<4;i++) {
    const z=.037-.024*i,y=-.097+.002*i
    const curl=.019+i*.003
    const a=[.016*s,y,z],b=[s*.012,y-.035+i*.002,z],c=[-s*curl,y-.05+i*.003,z+.002]
    oval(g,m.rubber,[.031*s,y+.011,z],[.012,.016,.012])
    pipe(g,m.suit,a,b,.012)
    oval(g,m.suit,b,[.012,.013,.012])
    pipe(g,m.skin,b,c,.0107)
    oval(g,m.skin,c,[.011,.011,.0104])
    pipe(g,m.skin,c,[-s*.036,y-.032+i*.003,z],.0096)
    oval(g,m.skin,[-s*.036,y-.032+i*.003,z],[.01,.012,.0095])
    box(g,m.webbing,[s*.043,-.057,z],[.004,.028,.006],.002)
  }
  const thumb=[-s*.037,-.073,.055]
  pipe(g,m.suit,[-s*.024,-.031,.029],thumb,.018)
  pipe(g,m.skin,thumb,[-s*.043,-.101,.031],.013)
  oval(g,m.skin,[-s*.043,-.101,.031],[.012,.013,.012])
}
function thigh(g,m,s) {
  contour(g,m.cloth,[
    [-.463,.058,.057],[-.433,.069,.078,.001],[-.39,.071,.081,.002],
    [-.369,.069,.081,.004],[-.344,.075,.083,.004],[-.311,.076,.087,.007],
    [-.286,.08,.091,.008],[-.24,.084,.099,.009],[-.203,.089,.104,.008],
    [-.16,.092,.109,.006],[-.109,.095,.113,.002,-s*.003],
    [-.067,.096,.117,-.006,-s*.005],[-.014,.089,.118,-.012,-s*.009],
    [.017,.083,.109,-.014,-s*.009],[.052,.07,.083,-.012,-s*.011]
  ],s,'thigh',.96)
  box(g,m.cloth,[s*.082,-.205,.008],[.048,.158,.135],.016,[.07,s*.14,-.068*s])
  box(g,m.olive,[s*.099,-.153,.006],[.028,.048,.137],.009,[.08,s*.14,-.068*s])
  for(const z of [-.034,.049])box(g,m.webbing,[s*.112,-.165,z],[.007,.036,.017],.003,[0,s*.14,0])
  shell(g,m.webbing,[[-.335,.079,.091,.004],[-.312,.081,.094,.006]],.93,28)
}
function shin(g,m,s) {
  contour(g,m.cloth,[
    [-.374,.043,.046],[-.336,.049,.051],[-.313,.055,.057],
    [-.289,.067,.072],[-.27,.064,.07,-.004],[-.222,.067,.078,-.009],
    [-.171,.073,.088,-.014,-s*.003],[-.128,.075,.087,-.015,-s*.004],
    [-.083,.071,.079,-.012],[-.049,.068,.078,-.004],[-.017,.069,.078],
    [.024,.067,.076],[.063,.055,.054]
  ],s,'shin',.97)
  oval(g,m.webbing,[0,-.005,.063],[.069,.094,.042])
  box(g,m.rubber,[0,-.009,.092],[.102,.13,.031],.015)
  for(let i=0;i<4;i++)box(g,m.suit,[0,-.057+i*.031,.107],[.083,.021,.012],.005)
  shell(g,m.rubber,[[-.46,.053,.062],[-.382,.056,.065],[-.321,.06,.066],
    [-.297,.066,.074],[-.286,.067,.076]],.86,28)
  shell(g,m.black,[[-.316,.064,.071],[-.292,.068,.076]],.85,28)
  for(let i=0;i<4;i++)box(g,m.black,[0,-.399+i*.024,.064],[.072,.011,.019],.005,[0,0,(i%2?1:-1)*.16])
}
function boot(g,m,s) {
  // Narrow heel and arch, flared ball, toe turned slightly toward the midline.
  function shoe(mat,rings) {
    const geo=shell(g,mat,rings,.68,36).geometry
    const pos=geo.attributes.position
    for(let i=0;i<pos.count;i++) {
      const z=pos.getZ(i),t=T.MathUtils.smoothstep(z,.102,.212)
      const width=.85+.18*T.MathUtils.smoothstep(z,.032,.117)
      pos.setX(i,pos.getX(i)*width-s*.009*t)
    }
    geo.computeVertexNormals()
  }
  shoe(m.black,[[-.121,.059,.137,.053],[-.114,.063,.146,.056],
    [-.096,.064,.15,.058],[-.088,.063,.149,.058]])
  shoe(m.rubber,[[-.091,.062,.148,.058],[-.073,.062,.148,.058],
    [-.056,.061,.14,.052],[-.043,.059,.122,.039],[-.032,.059,.101,.018],
    [-.008,.059,.084,.006],[.024,.06,.072,.001],[.063,.055,.067]])
  for(let i=0;i<5;i++) {
    const y=-.04+i*.017,z=.136-i*.016
    for(const side of sides)pipe(g,m.black,[side*.035,y,z],[-side*.035,y+.016,z-.016],.0035,8)
  }
  for(let i=0;i<7;i++) {
    const z=-.055+i*.036
    const w=z<.05?.103:.122
    box(g,m.rubber,[0,-.111,z],[w,.016,.021],.004)
  }
}
// The two meshes share one ring at the elbow. Blend its position and normal
// into the joint's bisector, even when both bones are driven by physics.
export function elbowSkin(upper,lower,skin) {
  function seam(part,y) {
    const geo=part.meshes.find(o=>o.material===skin).geometry
    const {position,normal}=geo.attributes,ring=[]
    for(let i=0;i<position.count;i++) {
      if(Math.abs(position.getY(i)-y)>.0001)continue
      const v=vec(position.getX(i),0,position.getZ(i))
      const n=v.clone()
      n.z+=.004*(part.scale?.z??1)
      ring.push({i,v,n:n.normalize()})
    }
    return {position,normal,ring,y}
  }
  const u=seam(upper,lower.offset.y),l=seam(lower,0)
  const a=new T.Quaternion(),b=new T.Quaternion(),half=new T.Quaternion(),v=vec()
  function bend({position,normal,ring,y},q) {
    for(const point of ring) {
      v.copy(point.v).applyQuaternion(q)
      position.setXYZ(point.i,v.x,v.y+y,v.z)
      v.copy(point.n).applyQuaternion(q)
      normal.setXYZ(point.i,v.x,v.y,v.z)
    }
    position.needsUpdate=normal.needsUpdate=true
  }
  return ()=>{
    if(lower.cut)return
    upper.node.getWorldQuaternion(a)
    lower.node.getWorldQuaternion(b)
    half.copy(a).slerp(b,.5)
    bend(u,a.invert().multiply(half))
    bend(l,b.invert().multiply(half))
  }
}
export const recon={head,vest,waist,arm,forearm,glove,thigh,shin,boot}
