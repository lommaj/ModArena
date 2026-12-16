## Player experience

Operators can run and maintain a private community game independently of the editor and without a central matchmaking service.

## Behavior

Validate rotation, slots, mode, profile version and shutdown settings before accepting players. Make invalid configuration and compatibility failures visible to the operator and guest.

## Automated checks

Test missing maps, bad profile digests, a full lobby and a normal shutdown. Verify a reconnect and rotation from an empty slot. Capture the exact executable, launch settings and build identity. Keep tests private and avoid writing secrets or personal network data into the repository.
