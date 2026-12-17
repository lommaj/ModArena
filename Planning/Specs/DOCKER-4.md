## Player experience

Enter an operator-provided host and UDP port in the Join screen. See pending connection, current playlist and incompatibility guidance. Provide an operator guide for a private network.

## Behavior

- Offer local defaults and a separate explicit remote address. Validate addresses and ports, keep user input out of engine URL options, never upload recent servers, and avoid public listing or firewall changes without operator action. Preserve the lobby after failure.

## Automated checks

Exercise loopback, a second authorized LAN client, timeout, bad port, profile mismatch and kicked player. Assert no duplicate joins or stuck input. Capture both server shutdown and automatic return to menu.
