# GServer Build Environment
FROM alpine:3.24 AS build-env
ARG TARGETARCH

# - ROOT -
USER 0

# 1. Install dependencies and build vcpkg
ENV VCPKG_ROOT=/tmp/gserver/vcpkg
ENV VCPKG_FORCE_SYSTEM_BINARIES=1
ENV VCPKG_DISABLE_METRICS=1
RUN apk add --update --virtual .gserver-build-dependencies \
        --repository=https://dl-cdn.alpinelinux.org/alpine/edge/main \
        --repository=https://dl-cdn.alpinelinux.org/alpine/edge/community \
        cmake \
        gcc \
        g++ \
        bison \
        flex \
        bash \
        make \
        git \
        curl \
        automake \
        autoconf \
        openjdk21-jdk \
        zip \
        ninja-build \
        ninja-is-really-ninja \
        openssl-dev \
        openssl-libs-static \
        python3 \
        dotnet11-sdk \
    && git clone https://github.com/microsoft/vcpkg $VCPKG_ROOT \
    && cd $VCPKG_ROOT \
    && git checkout 1600ce2ba1b6b621bfc5a31a785c4963b817a1c7 \
    && git fetch origin 1600ce2ba1b6b621bfc5a31a785c4963b817a1c7 \
    && sh bootstrap-vcpkg.sh -disableMetrics

WORKDIR /tmp/gserver

# 2. Copy over vcpkg manifest and overlays
COPY --chown=1001:1001 --parents vcpkg.json vcpkg-overlays/ ./

# 3. Install dependencies using BuildKit cache mounts for downloads and compiled binaries
ENV VCPKG_DEFAULT_BINARY_CACHE=/var/cache/vcpkg/archives
ENV VCPKG_DOWNLOADS=/var/cache/vcpkg/downloads
ENV VCPKG_OVERLAY_PORTS=/tmp/gserver/vcpkg-overlays/ports
RUN --mount=type=cache,target=/var/cache/vcpkg/archives \
    --mount=type=cache,target=/var/cache/vcpkg/downloads \
    ARCH=`echo $TARGETARCH | sed "s/amd64/x64/g" | sed "s/aarch64/arm64/g"` \
	&& { $VCPKG_ROOT/vcpkg install --triplet "${ARCH}-linux" || { \
		status=$? \
		cat "/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-out.log" \
			"/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-err.log" \
		exit "$status" \
	}; }

# 4. Copy over source code and build GServer
COPY --chown=1001:1001 ./ ./
ARG VER_EXTRA
RUN --mount=type=cache,target=/var/cache/vcpkg/archives \
    --mount=type=cache,target=/var/cache/vcpkg/downloads \
    ARCH=`echo $TARGETARCH| sed "s/amd64/x64/g" | sed "s/aarch64/arm64/g"` \
    && chmod 777 -R /tmp/gserver \
    && cd /tmp/gserver \
    && cmake -GNinja -S/tmp/gserver -B/tmp/gserver/build --preset "Linux Release" -DMUSL=ON -DCMAKE_BUILD_TYPE:STRING=Release -DVCPKG_TARGET_TRIPLET:STRING=${ARCH}-linux -DVER_EXTRA=${VER_EXTRA} -DWOLFSSL=ON -DUPNP=OFF -DCMAKE_CXX_FLAGS_RELEASE="-O3 -ffast-math" \
    ; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-out.log \
    ; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-err.log \
    && cmake --build /tmp/gserver/build --config Release --target clean \
    && cmake --build /tmp/gserver/build --config Release --target package --parallel 4 \
    && chmod 777 -R /tmp/gserver/dist \
    && rm -rf /tmp/gserver/dist/_CPack_Packages \
    && chown 1001:1001 -R /tmp/gserver \
    && chmod 777 -R /tmp/gserver/build \
    && apk del --purge .gserver-build-dependencies

# GServer Run Environment
FROM alpine:3.24
USER 0
ARG CACHE_DATE=2026-08-03
COPY --from=build-env --chown=1001:1001 /tmp/gserver/bin /gserver
COPY entrypoint.sh /gserver/
RUN apk add --update libstdc++ libatomic
USER 1001
WORKDIR /gserver
VOLUME /gserver/servers
ENTRYPOINT ["/gserver/entrypoint.sh"]
CMD ["/gserver/gs2emu"]
