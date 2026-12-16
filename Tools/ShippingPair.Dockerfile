# Use the installed runtime offline. A separate root prevents any stale
# map, profile, executable or cooked asset from entering the tested game.
FROM modarena-server:5.9 AS shipping
USER root
WORKDIR /opt/shipping
COPY --chmod=0555 entry.sh /usr/local/bin/modarena
COPY --from=stage /Engine/ /opt/shipping/Engine/
COPY --from=stage /ModArena/ /opt/shipping/ModArena/
RUN test -f Engine/Content/Maps/Entry.umap && test -f ModArena/Mods/Foundry.ini \
    && chmod 0555 ModArena/Binaries/Linux/ModArenaServer \
    && mkdir -p ModArena/Saved && chown -R arena:arena ModArena/Saved
USER 19001:19001
RUN ldd ModArena/Binaries/Linux/ModArenaServer >/tmp/shipping-libs && ! grep -F 'not found' /tmp/shipping-libs

# A stock Shipping client has no GameplayDebuggerCategoryReplicator.
# Install the startup override in the candidate itself, before it is tagged.
FROM shipping AS candidate
# Older verified snapshots keep their original menu and reject Circuit.
ARG MODARENA_CONVERSIONS=SALTRUN,RELAY,SURGE
ARG MODARENA_COMMUNITY=none
LABEL io.modarena.conversions="${MODARENA_CONVERSIONS}"
LABEL io.modarena.community="${MODARENA_COMMUNITY}"
ENV MODARENA_CONVERSIONS=${MODARENA_CONVERSIONS}
ENV MODARENA_COMMUNITY=${MODARENA_COMMUNITY}
USER root
RUN set -eu; file=/usr/local/bin/modarena; \
    test "$(grep -c '^args=(-server ' "$file")" = 1; \
    sed -i 's/^args=(-server /args=(-server "-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0" /' "$file"; \
    chmod 0555 "$file"; bash -n "$file"
USER 19001:19001
RUN /usr/local/bin/modarena --check | grep -Fxq -- '-ini:Engine:[ConsoleVariables]:GameplayDebugger.AutoCreateGameplayDebuggerManager=0'
RUN if [ "$MODARENA_COMMUNITY" = receipts-v1 ]; then \
        pin="$(printf '%064d' 1),$(printf '%064d' 2)" && \
        COMMUNITY_ID=Drift HOST_RECEIPT="$pin" /usr/local/bin/modarena --check | grep -Fxq -- "-ArenaHostReceipt=$pin"; \
    else test "$MODARENA_COMMUNITY" = none; fi
RUN case "$MODARENA_CONVERSIONS" in \
    SALTRUN,RELAY,SURGE,CIRCUIT) MODE=CIRCUIT /usr/local/bin/modarena --check | grep -Fq 'game=/Script/ModArena.CircuitMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?' ;; \
    SALTRUN,RELAY,SURGE) MODE=CIRCUIT /usr/local/bin/modarena --check >/dev/null 2>&1; test "$?" = 64 ;; \
    *) exit 1 ;; esac
