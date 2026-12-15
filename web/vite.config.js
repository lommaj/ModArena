import { readdirSync,readFileSync } from 'node:fs'

// Include the public profile names on page load, without fetching every GLB.
// Vite calls this for each dev navigation and again for the static build.
const profiles=new URL('./public/characters/',import.meta.url)
export default {
  plugins:[{
    name:'quankfree-characters',
    transformIndexHtml() {
      const roster=[]
      for(const file of readdirSync(profiles).sort()) {
        if(!/^[a-z0-9_-]+\.json$/i.test(file))continue
        try {
          const data=JSON.parse(readFileSync(new URL(file,profiles),'utf8'))
          const name=data?.soldier?.name
          if(data?.kind==='character' && typeof name==='string')
            roster.push({id:file.slice(0,-5),name})
        } catch(error) {
          // A work in progress must not prevent other characters from loading.
          console.warn(file,error.message)
        }
      }
      return [{tag:'script',attrs:{id:'roster',type:'application/json'},
        children:JSON.stringify(roster).replaceAll('<','\\u003c'),injectTo:'head'}]
    }
  }]
}
