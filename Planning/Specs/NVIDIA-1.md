## Player experience

Players on supported hardware can select Reflex independently of resolution scaling. Unsupported machines see an explanation and retain normal gameplay.

## Behavior

- Preserve the selected preference, activate exactly one supported provider and display actual runtime availability after restart. Keep the server and other GPU paths free of graphics-only dependencies. Test both native and upscaled rendering.

## Automated checks

Compare input-to-present measurements for the same GPU-bound path with Reflex off and on. Verify driver fallback, absent plugin and clean exit. Do not report improvement without paired measurements.
