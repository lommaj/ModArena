## Player experience

The host can independently configure arena mutators and each participant can tell which rules are active.

## Behavior

Implement a server-side gameplay toggle for passing a virtual shot through specifically tagged game surfaces. Resolve contact and feedback once and keep solid game geometry blocking in both configurations.

## Automated checks

Run an authored pane, solid obstacle and empty lane fixture with the toggle in both states. Check server and client events and return to defaults. Treat server settings as the source of truth. Compare enabled and disabled runs with the same game inputs, and retest returning to defaults.
