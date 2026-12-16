## Player experience

A fall, a normal elimination and an arena reset must produce an understandable new life for a player or bot. No one gets to keep a contested pickup by falling out of bounds. The HUD should make any protection period clear to a returning player and their opponents.

## Behavior

- Distinguish escape from a stuck route from a genuine fall out of bounds. A local steering correction keeps the current life. A fall follows the same consequences for a runner and a guide in that playlist. Reset the inventory, temporary effects, movement target and pickup intent exactly once.
- Give each life a stable identity in the event stream. Record the cause and the new life without crediting the wrong participant or removing a second point. A dropped flag and other objectives return through the ordinary mode rules.
- Define the protection period and how offensive actions end it for each mode. Apply the same decision to a direct contact, an area effect and delayed effects from both kinds of bot. Keep the server authoritative.
- Track the originating life of moving gameplay effects. Decide which effects survive their owner and prevent them from drawing on a replacement life or carrying into a fresh room.

## Automated checks

Use a contested resource, a moving effect in flight and a forced fall for both a player and an opponent. Assert one reset, the expected new inventory and a consistent score log. Check contact just before and after protection expires. Then repeat through a full room change with two clients and ensure no old effect or participant cue reaches the new round. Keep a separate case for an unstuck correction during a continuing life.
