## Player experience

Start one container from a private local build with map, mode, slot limit and UDP port configurable. Preserve profiles read-only and game logs separately. Support graceful shutdown and restart.

## Behavior

- Keep the image build context to the staged LinuxServer. Drop root and extra capabilities, set an explicit working directory and publish only the requested game UDP port. Include a known two-player default and clear diagnostics. No public registration by default.

## Automated checks

Build the image twice, inspect the entrypoint and user, check the readiness probe, stop and restart. Reject bad settings and a port conflict. Confirm no web endpoints or other container ports are published.
