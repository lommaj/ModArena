// Use synchronous paint stubs for labels and iris textures in Node.
export function withCanvas(run) {
  const original=globalThis.document
  const ctx={fillText(){},fillRect(){},translate(){},beginPath(){},moveTo(){},lineTo(){},
    bezierCurveTo(){},rotate(){},ellipse(){},arc(){},fill(){},stroke(){},clip(){},createLinearGradient(){return {addColorStop(){}}}}
  globalThis.document={createElement:()=>({getContext:()=>ctx})}
  try {
    return run()
  } finally {
    if(original===undefined)delete globalThis.document
    else globalThis.document=original
  }
}
