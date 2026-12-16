# Use the installed runtime offline. A separate root prevents any stale
# map, profile, executable or cooked asset from entering the tested game.
FROM modarena-server:5.9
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
