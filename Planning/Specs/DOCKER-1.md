## Player experience

Compile the UE5 Linux ModArenaServer target. Cook the current maps, profiles, characters and mode content. Confirm the packaged binary can boot without an editor, display, audio device or installation of Unreal on the host.

## Behavior

- Use a clean staging directory and a matching source revision. Record the toolchain, engine compatibility, artifact checksum and staged manifest. Fail on missing cooked maps or dynamic assets. Exclude developer code, desktop data, secrets, editor symbols and tests from the runtime copy.

## Automated checks

Run a preflight for target architecture, packaged libraries, executable bit and cooked Entry map. Check logs for world readiness on a clean headless boot. Block release on missing assets or runtime dependencies.
