## Priority

P1 — Competitive FPS frame rate and hardware accessibility.

## Player experience

Selecting the **Competitive** graphics preset delivers a dramatic frame-rate jump (targeting 144–240+ FPS on mid-range and high-end GPUs) with crisp opponent silhouettes and low input latency, rather than a ~9% change over Quality.

## Behavior

Extend `AArenaRunner::ApplyGraphics(bool Competitive)` so Competitive mode disables Hardware Ray Tracing (`r.RayTracing.*`), Lumen Global Illumination (`r.DynamicGlobalIlluminationMethod=0`), and Lumen Reflections (`r.ReflectionMethod=0`), falling back to lightweight skylight/reflection lighting, reduced shadow cost, and crisp anti-aliasing while preserving arena visibility, collision and HUD clarity. Keep Quality mode on the full Lumen + VSM look.

## Acceptance checks

Benchmark Pump House and Spillway at 1440p and 4K (both Native and TSR 50%) comparing Quality vs. Competitive on RTX 3090. Verify substantial GPU frame-time reduction, clean switching back and forth without lighting artifacts or pitch-black interiors, and readable silhouettes across bright skylights and dark corridors.
