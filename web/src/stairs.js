// Turbine Hall stairwell, in metres. See the geometry check in stairs.test.js.
export const stairs={x:8.81,start:5.5,count:16,rise:.19,run:.42,end:5.5-16*.42,height:16*.19}

// The body follows a continuous ramp. Individual boots plant on discrete treads.
export function stairHeight(z) {
  return Math.min(stairs.height,Math.max(0,(stairs.start-z)*stairs.rise/stairs.run))
}
