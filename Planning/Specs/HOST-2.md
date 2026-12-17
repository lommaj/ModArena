## Player experience

Operators can run and maintain a private community game independently of the editor and without a central matchmaking service.

## Behavior

Start a dedicated process without local viewport, audio or player controller. The empty server should wait efficiently and support independent joining and departure.

## Automated checks

Start with no clients, attach two, verify their different player IDs, disconnect them in both orders and confirm the process remains responsive. Capture the exact executable, launch settings and build identity. Keep tests private and avoid writing secrets or personal network data into the repository.
