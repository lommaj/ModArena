## Player experience

During the purchase phase a player can inspect prices, see who may equip an item and choose directly from the shop. Keep a fast keyboard path. Show the current kit and balance after the host accepts or refuses a request.

## Behavior

- Align the pointer targets with the choices on screen across resolutions. Distinguish hover, current equipment and unavailable items. Preserve the action shortcuts and the option to open Settings.
- Defer purchases to the existing server validation. Do not grant items, spend funds or display a purchased state on a rejected request.
- Respect the phase clock. Release the cursor when play resumes and suppress a held purchase click until it is released. Retain menu, result and leave controls.

## Acceptance checks

Use isolated automation to exercise a purchase, a refusal, keyboard selections, menu focus, the phase boundary and a held click. Check the drawn layout at multiple sizes and run the existing inventory tests.
