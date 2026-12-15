import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js'

// One self-contained GLB. Check the manifest before invoking any loaders.
export async function parseCharacter(bytes,{geometryOnly=false}={}) {
  const view=new DataView(bytes)
  if(bytes.byteLength<20 || view.getUint32(0,true)!==0x46546c67 || view.getUint32(4,true)!==2 ||
    view.getUint32(8,true)!==bytes.byteLength || view.getUint32(16,true)!==0x4e4f534a)
    throw Error('Expected a binary glTF 2.0 file (.glb)')
  const json=new TextDecoder().decode(new Uint8Array(bytes,20,view.getUint32(12,true)))
  const data=JSON.parse(json)
  if([...(data.buffers??[]),...(data.images??[])].some(item=>item.uri!==undefined))
    throw Error('Embed all buffers and images in the GLB before importing')
  if(!data.skins?.length)throw Error('No skin found. Export the mesh with its skeleton and vertex weights.')
  if(data.meshes.some(m=>m.primitives.some(p=>(p.mode??4)!==4 || p.attributes.JOINTS_1!==undefined)))
    throw Error('Export triangle meshes with at most four weights per vertex')
  const loader=new GLTFLoader()
  // The CLI checks geometry with the same parser, without a browser image decoder.
  if(geometryOnly)loader.register(parser=>({
    name:'QuankFreeGeometry',
    beforeRoot() {
      const doc=parser.json
      if(doc.materials)doc.materials=doc.materials.map(({name})=>({name}))
    }
  }))
  const {scene}=await loader.parseAsync(bytes,'')
  const meshes=[]
  scene.traverse(o=>{
    if(!o.isMesh)return
    if(!o.isSkinnedMesh)throw Error('Unskinned mesh '+o.name+'. Bind accessories to the character before export.')
    meshes.push(o)
  })
  if(!meshes.length)throw Error('No skinned mesh in the default scene')
  return meshes
}
