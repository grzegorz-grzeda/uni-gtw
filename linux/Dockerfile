# syntax=docker/dockerfile:1
# Build context: repository root (needs components/cosmo).
#   docker build -f linux/Dockerfile --target test .   # build + unit tests
#   docker build -f linux/Dockerfile -t unigtw .       # runtime image
ARG DEBIAN=debian:trixie-slim

FROM ${DEBIAN} AS deps
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential cmake pkg-config git ca-certificates \
      libgpiod-dev libmosquitto-dev libcjson-dev \
    && rm -rf /var/lib/apt/lists/*

FROM deps AS build
WORKDIR /src
COPY components/cosmo components/cosmo
COPY linux linux
RUN cmake -S linux -B /build -DCMAKE_BUILD_TYPE=Release \
      -DUNIGTW_BUILD_TESTS=ON \
    && cmake --build /build -j"$(nproc)" \
    && DESTDIR=/out cmake --install /build --prefix /usr

FROM build AS test
RUN ctest --test-dir /build --output-on-failure \
    && cmake -S linux -B /build-asan -DUNIGTW_SANITIZE=ON -DUNIGTW_BUILD_APP=OFF \
    && cmake --build /build-asan -j"$(nproc)" \
    && ctest --test-dir /build-asan --output-on-failure

FROM ${DEBIAN} AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends \
      libgpiod3 libmosquitto1 libcjson1 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --system --uid 10001 --no-create-home --shell /usr/sbin/nologin unigtw \
    && install -d -o unigtw -g unigtw /var/lib/unigtw /run/unigtw
COPY --from=build /out/usr/bin/unigtw /usr/bin/unigtw
COPY linux/config.example.toml /usr/share/unigtw/config.example.toml
COPY LICENSE /usr/share/doc/unigtw/LICENSE
USER unigtw
ENV UNIGTW_CONFIG=/etc/unigtw/config.toml
ENTRYPOINT ["/usr/bin/unigtw"]
CMD ["run"]
LABEL org.opencontainers.image.source="https://github.com/alufers/uni-gtw" \
      org.opencontainers.image.licenses="GPL-3.0-only" \
      org.opencontainers.image.description="Linux CC1101 gateway: Mobilus COSMO blinds and Bresser 7-in-1 to MQTT/Home Assistant"
