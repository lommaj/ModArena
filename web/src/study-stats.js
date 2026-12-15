// Record actual animation frame intervals, before the simulation's dt clamp.
// A pause, seek or preset change interrupts the series. Never time catch-up
// steps as gameplay. The pool is bounded even on very high refresh displays.
export function studyStats() {
  const samples=new Float64Array(4096)
  let count,previous,bodies,fragments,peakBodies,peakFragments
  function resetFrames() {
    previous=false
    count=0
  }
  function clear() {
    bodies=fragments=peakBodies=peakFragments=0
    resetFrames()
  }
  clear()
  function tick(rigid,loose) {
    bodies=rigid
    fragments=loose
    peakBodies=Math.max(peakBodies,bodies)
    peakFragments=Math.max(peakFragments,fragments)
  }
  function frame(interval,playing,seeking) {
    if(seeking)resetFrames()
    if(previous && playing && !seeking && interval>0 && Number.isFinite(interval))
      samples[count++%samples.length]=interval
    previous=playing && !seeking
  }
  function snapshot() {
    const sorted=samples.slice(0,Math.min(count,samples.length)).sort()
    const percentile=p=>sorted[Math.ceil(sorted.length*p)-1]??null
    return {bodies,fragments,peakBodies,peakFragments,frames:sorted.length,
      p50:percentile(.5),p95:percentile(.95)}
  }
  function intervals() {
    const first=Math.max(0,count-samples.length)
    return Array.from({length:count-first},(_,i)=>samples[(first+i)%samples.length])
  }
  return {tick,frame,clear,resetFrames,snapshot,intervals}
}
