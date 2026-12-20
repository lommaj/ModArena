FROM ubuntu:24.04 AS runtime
ARG NETWORK_VERSION=61469031
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates libstdc++6 libgcc-s1 libatomic1 libcurl4t64 libicu74 zlib1g libunwind8 \
    && apt-get clean && rm -rf /var/lib/apt/lists/*
RUN groupadd --gid 19001 arena && useradd -m -u 19001 -g arena -s /usr/sbin/nologin arena
COPY --chmod=0555 entry.sh /usr/local/bin/modarena
WORKDIR /opt/modarena
ENV HOME=/home/arena \
    LANG=C.UTF-8 \
    PORT=7777 \
    MODE=DM \
    ARENA=Orbital \
    PROFILE=Foundry \
    SLOTS=8 \
    BOT_SLOTS=4 \
    SWITCHES=16 \
    GOAL=15 \
    TIME_LIMIT=600 \
    ENABLE_STATS=1 \
    NETWORK_VERSION=${NETWORK_VERSION} \
    MODARENA_CONVERSIONS=SALTRUN,RELAY,SURGE,CIRCUIT \
    MODARENA_SERIES=overtime-v1
EXPOSE 7777/udp
VOLUME ["/opt/modarena/ModArena/Saved"]
STOPSIGNAL SIGINT
HEALTHCHECK --start-period=45s --interval=5s --timeout=3s --retries=4 \
    CMD hex=$(printf '%04X' "${PORT:-7777}") && grep -qiE ":${hex}[[:space:]]" /proc/net/udp /proc/net/udp6
ENTRYPOINT ["/usr/local/bin/modarena"]

FROM runtime AS game
COPY --from=stage /Engine/ /opt/modarena/Engine/
COPY --from=stage /ModArena/ /opt/modarena/ModArena/
RUN test -f Engine/Content/Maps/Entry.umap && test -f ModArena/Mods/Foundry.ini \
    && chmod 0555 ModArena/Binaries/Linux/ModArenaServer \
    && mkdir -p Engine/Saved ModArena/Saved/Stats ModArena/Saved/Logs \
    && chown -R arena:arena Engine/Saved ModArena/Saved
USER 19001:19001
RUN ldd ModArena/Binaries/Linux/ModArenaServer >/tmp/runtime-libs && ! grep -F 'not found' /tmp/runtime-libs
