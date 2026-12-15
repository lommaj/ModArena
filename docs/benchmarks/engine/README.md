# Browser reference captures

Captured from the [WebGPU prototype](../../../web/README.md) on an Apple M1 Max. The [base game plan](../../ENGINE_PLAN.md) uses these as references for a separate Godot test scene.

| Study | Video | Still |
| --- | --- | --- |
| Alpine Ridge, Vega, three sizes | [Small, medium and large](shockwave-comparison.mp4) | [Matched frame](shockwave-size-preview.jpg) |
| Alpine Ridge, large, three characters, four cases | [Divider present and absent](barrier-comparison.mp4) | [Tick 85](barrier-preview.jpg) |
| Alpine Ridge, Vega, large, first pulse | [Glass and timber before character damage](panel-comparison.mp4) | [Tick 82](panel-preview.jpg) |
| Alpine Ridge, Vega, large, glass contacts | [Wide view and character detail](glass-impact.mp4) | [Tick 140](glass-impact.jpg) |

[Open the breakable panel study](http://127.0.0.1:5174/?ridge&study=materials&character=vega&size=large&tick=82&material=glass). Press **Y** to switch materials at the same tick and **R** to see both pulses.

The videos show synchronized slow motion. The [raw performance report](barrier-m1-max.json) comes from a separate 1× playback of the second study at revision `971552d`, with the divider present. It covers 217 browser animation frame intervals at 1360 × 860, WebGPU, daylight and indirect lighting enabled. The median was 20.0 ms and p95 was 20.4 ms. The run reached 49 rigid bodies and 72 cosmetic fragments. The browser measurements include scheduling time. They cannot establish GPU time or predict Godot or RTX performance.

To reproduce, start `tools/qf preview-web`, open [the study](http://127.0.0.1:5174/?ridge&study=barrier&character=vega&size=large&stats), press X until the speed reads 1×, press R and let the timeline finish. Choose **Save JSON**. Press C to change the divider for the next run.
