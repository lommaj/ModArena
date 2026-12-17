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
ARG MODARENA_CATALOG=none
LABEL io.modarena.catalog="${MODARENA_CATALOG}"
ARG MODARENA_ART=none
LABEL io.modarena.art="${MODARENA_ART}"
ENV MODARENA_ART=${MODARENA_ART}
ARG MODARENA_INTERVALS=none
LABEL io.modarena.intervals="${MODARENA_INTERVALS}"
ENV MODARENA_INTERVALS=${MODARENA_INTERVALS}
ARG MODARENA_RESOURCES=none
LABEL io.modarena.resources="${MODARENA_RESOURCES}"
ENV MODARENA_RESOURCES=${MODARENA_RESOURCES}
ARG MODARENA_SERIES=none
LABEL io.modarena.series="${MODARENA_SERIES}"
ENV MODARENA_SERIES=${MODARENA_SERIES}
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
RUN if [ "$MODARENA_SERIES" = overtime-v1 ]; then \
        MODE=SALTRUN GOAL=3 /usr/local/bin/modarena --check | grep -Fq '?Target=3?TimeLimit=0'; \
    else test "$MODARENA_SERIES" = none; fi
RUN if [ "$MODARENA_COMMUNITY" = receipts-v1 ]; then \
        pin="$(printf '%064d' 1),$(printf '%064d' 2)" && \
        COMMUNITY_ID=Drift HOST_RECEIPT="$pin" /usr/local/bin/modarena --check | grep -Fxq -- "-ArenaHostReceipt=$pin"; \
    else test "$MODARENA_COMMUNITY" = none; fi
RUN set -eu; export COMMUNITY_ID=GlyphDuel HOST_RECEIPT="$(printf '%064d' 1)" COMMUNITY_ART=glyphs-v1; \
    if [ "$MODARENA_ART" = glyphs-v1 ]; then \
        test "$MODARENA_CATALOG" = arena@1; test "$MODARENA_COMMUNITY" = receipts-v1; \
        /usr/local/bin/modarena --check | grep -Fq '?Profile=Community_GlyphDuel?'; \
        /usr/local/bin/modarena --check | grep -Fxq -- "-ArenaHostReceipt=$HOST_RECEIPT"; \
    else test "$MODARENA_ART" = none; fi; \
    if MODARENA_ART=none /usr/local/bin/modarena --check >/dev/null 2>&1; then exit 1; else test "$?" = 64; fi
RUN set -eu; export COMMUNITY_ID=TempoDuel HOST_RECEIPT="$(printf '%064d' 1)" COMMUNITY_ART=glyphs-v1 COMMUNITY_RESOURCES=charges-v1; \
    if [ "$MODARENA_RESOURCES" = charges-v1 ]; then \
        test "$MODARENA_ART" = glyphs-v1; \
        /usr/local/bin/modarena --check | grep -Fq '?Profile=Community_TempoDuel?'; \
        /usr/local/bin/modarena --check | grep -Fxq -- "-ArenaHostReceipt=$HOST_RECEIPT"; \
    else test "$MODARENA_RESOURCES" = none; fi; \
    if MODARENA_RESOURCES=none /usr/local/bin/modarena --check >/dev/null 2>&1; then exit 1; else test "$?" = 64; fi; \
    if COMMUNITY_ART=none /usr/local/bin/modarena --check >/dev/null 2>&1; then exit 1; else test "$?" = 64; fi
RUN set -eu; export COMMUNITY_ID=CadenceDuel HOST_RECEIPT="$(printf '%064d' 1)" COMMUNITY_ART=glyphs-v1 COMMUNITY_RESOURCES=charges-v1 COMMUNITY_INTERVALS=intervals-v1; \
    if [ "$MODARENA_INTERVALS" = intervals-v1 ]; then \
        test "$MODARENA_RESOURCES" = charges-v1; \
        /usr/local/bin/modarena --check | grep -Fq '?Profile=Community_CadenceDuel?'; \
    else test "$MODARENA_INTERVALS" = none; fi; \
    if MODARENA_INTERVALS=none /usr/local/bin/modarena --check >/dev/null 2>&1; then exit 1; else test "$?" = 64; fi
RUN case "$MODARENA_CONVERSIONS" in \
    SALTRUN,RELAY,SURGE,CIRCUIT) MODE=CIRCUIT /usr/local/bin/modarena --check | grep -Fq 'game=/Script/ModArena.CircuitMode?Arena=PumpHouse?Mode=DM?Profile=Foundry?' ;; \
    SALTRUN,RELAY,SURGE) MODE=CIRCUIT /usr/local/bin/modarena --check >/dev/null 2>&1; test "$?" = 64 ;; \
    *) exit 1 ;; esac
