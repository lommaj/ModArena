## Player experience

A conversion author defines the path from waiting room to play and results without reimplementing the networked match clock or roster.

## Behavior

Connect purchase input to a request with the current phase and choice. Show cost and ownership only after server confirmation. Ignore repeated or expired transactions.

## Automated checks

Drive a purchase from an actual client, repeat it, try an unaffordable choice and cross the timeout boundary. Compare inventory and balance on reconnect. The server owns phase changes and deadlines. Clients display synchronized phase state and issue requests that are validated against the current phase. Test restart and return to base.
