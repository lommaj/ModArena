## Player experience

The target is 4K presentation from a 1080p scene on the player's RTX 3090. Keep the HUD at output resolution and allow immediate fallback if the option is unavailable.

## Behavior

- Gate the option on a compatible UE 5.9 provider, runtime and hardware. Never label engine scaling as DLSS. Restore the previous mode if activation fails, keep Reflex independent and strip client plugins from server builds.

## Automated checks

On a compatible package, record actual scene and output extents, selected provider, mode, visual artifacts, frame timing and UI layout. Test restart, resize and device fallback. Keep the story blocked until genuine provider activation is measured.
