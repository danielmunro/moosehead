FROM ubuntu:24.04 AS build

ARG RUN_VERSION="GAME_VERSION"
ENV RUN_VERSION=${RUN_VERSION}

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        ca-certificates gcc git libargon2-dev libcurl4-openssl-dev libgc-dev libjansson-dev make && \
    rm -rf /var/lib/apt/lists/*

RUN git clone https://github.com/jacketizer/libyuarel.git /tmp/libyuarel && \
    make -C /tmp/libyuarel && \
    make -C /tmp/libyuarel install && \
    ldconfig

WORKDIR /mud/moosehead
COPY src src

WORKDIR /mud/moosehead/src
RUN make

FROM ubuntu:24.04 AS runtime

ARG RUN_VERSION="GAME_VERSION"
ENV RUN_VERSION=${RUN_VERSION}

RUN apt-get update && \
    apt-get install -y --no-install-recommends \
        ca-certificates libargon2-1 libcrypt1 libcurl4t64 libgc1 libjansson4 tzdata && \
    rm -rf /var/lib/apt/lists/*

COPY --from=build /usr/lib/libyuarel.so.1 /usr/lib/libyuarel.so.1
WORKDIR /mud/moosehead/src
COPY --from=build /mud/moosehead/src/moose ./moose

# Mud port
EXPOSE 4000

# HTTP server port
EXPOSE 4080

ENTRYPOINT ["./moose"]
