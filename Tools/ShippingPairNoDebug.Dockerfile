# Keep the verified server layers intact. A Development-only debugger actor
# has no corresponding client class in Shipping.
FROM modarena-server:qa-shipping
USER root
RUN set -eu; file=/usr/local/bin/modarena; \
    test "$(grep -c '^args=(-server ' "$file")" = 1; \
    sed -i 's/^args=(-server /args=(-server "-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0" /' "$file"; \
    chmod 0555 "$file"; bash -n "$file"
USER 19001:19001
