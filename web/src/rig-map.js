// Region IDs follow the Godot names. Abdomen and Chest move together here.
const aliases=new Map([['pelvis','Pelvis'],['hips','Pelvis'],['head','Head']])
const spine=['abdomen','spine','chest','spine1','spine01','spine2','spine02','spine3','spine03','upperchest']
for(const name of spine)aliases.set(name,'Chest')
export const regions=['Pelvis','Chest','Head']
const limbs={
  UpperArm:['upperarm','arm'],Forearm:['forearm','lowerarm'],Hand:['hand','wrist'],
  Thigh:['thigh','upleg','upperleg'],Shin:['shin','calf','leg','lowerleg'],Foot:['foot','ankle']
}
for(const s of ['L','R']) {
  for(const [part,names] of Object.entries(limbs)) {
    const id=part+'_'+s
    regions.push(id)
    for(const name of names)for(const side of [s.toLowerCase(),s==='L'?'left':'right']) {
      aliases.set(side+name,id)
      aliases.set(name+side,id)
    }
  }
}
export const optional=id=>id.startsWith('Hand_')||id.startsWith('Foot_')
const normalize=name=>name.toLowerCase().replace(/[^a-z0-9]/g,'').replace(/^(mixamorig\d*|bip0*1|def)/,'')

// Several rigs number the spine from the neck down. The joint nearest the
// hips must pivot the whole torso even if a higher spine bone is named Spine.
function isAncestor(ancestor,bone) {
  for(let p=bone.parent;p;p=p.parent)if(p===ancestor)return true
  return false
}

export function mapJoints(bones,overrides={}) {
  const joint=new Map(),role=new Map()
  const name=b=>b.userData.name||b.name
  const custom=new Map()
  for(const [id,key] of Object.entries(overrides)) {
    const found=bones.filter(b=>name(b)===key)
    if(found.length!==1)throw Error('Expected exactly one bone named '+key+' for '+id)
    if(custom.has(found[0]))throw Error('Duplicate mapping for '+key)
    custom.set(found[0],id)
    joint.set(id,found[0])
  }
  for(const b of bones) {
    const key=normalize(name(b))
    const id=custom.get(b)||aliases.get(key)
    if(!id)continue
    role.set(b,id)
    if(Object.hasOwn(overrides,id))continue
    const old=joint.get(id)
    if(old && id!=='Chest')throw Error('Ambiguous '+id+' bones. Supply an explicit bone map.')
    if(!old || isAncestor(b,old))joint.set(id,b)
  }
  const missing=regions.filter(id=>!optional(id)&&!joint.has(id))
  if(missing.length)throw Error('Missing bones: '+missing.join(', ')+'. Available: '+bones.map(name).join(', '))
  // Fingers, toes, twist helpers and other secondary joints follow the
  // closest mapped ancestor. Never silently assign unmapped weights to hips.
  for(const b of bones) {
    let parent=b.parent
    while(parent && !role.has(parent))parent=parent.parent
    if(!role.has(b) && parent)role.set(b,role.get(parent))
  }
  return {role,joint,names:Object.fromEntries([...joint].map(([id,b])=>[id,name(b)]))}
}
