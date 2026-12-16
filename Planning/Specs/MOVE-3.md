## Player experience

Players can build momentum, reverse course and land at the intended spot on every supported frame rate. The classic Quake III arena feel is the reference for responsiveness.

## Behavior

Keep the gameplay view, movement vector and hit query consistent when the presentation changes. Treat camera effects independently from sensitivity, vertical inversion and field of view.

## Automated checks

Switch camera modes at fixed yaw and pitch. Compare the center target and travel direction before and after a restart. Use the same timestamped input, start position and map seed for fixed-rate comparisons. Check a normal uncapped run as well. Preserve the saved camera and input settings.
