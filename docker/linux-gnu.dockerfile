# GServer Build Environment
FROM amigadev/crosstools:x86_64-linux AS build-env
ARG TARGETARCH

# - ROOT -
USER 0

# 1. Install dependencies and build vcpkg
ENV VCPKG_ROOT=/tmp/gserver/vcpkg
ENV VCPKG_FORCE_SYSTEM_BINARIES=1
ENV VCPKG_DISABLE_METRICS=1
RUN wget https://packages.microsoft.com/config/debian/13/packages-microsoft-prod.deb -O packages-microsoft-prod.deb \
	&& sudo dpkg -i packages-microsoft-prod.deb \
	&& rm packages-microsoft-prod.deb \
	&& apt update \
	&& apt install -y libssl-dev libzstd-dev cmake git ninja-build openjdk-21-jre gcc g++ dotnet-sdk-11.0 \
	&& git clone https://github.com/microsoft/vcpkg $VCPKG_ROOT \
	&& cd $VCPKG_ROOT \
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
		status=$?; \
		cat "/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-out.log" \
			"/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-err.log"; \
		exit "$status"; \
	}; }

# 4. Copy over source code and build GServer
COPY --chown=1001:1001 ./ ./
ARG VER_EXTRA
RUN --mount=type=cache,target=/var/cache/vcpkg/archives \
	--mount=type=cache,target=/var/cache/vcpkg/downloads \
	ARCH=`echo $TARGETARCH| sed "s/amd64/x64/g" | sed "s/aarch64/arm64/g"` \
	&& chmod 777 -R /tmp/gserver \
	&& cd /tmp/gserver \
	&& cmake -GNinja -S/tmp/gserver -B/tmp/gserver/build --preset "Linux Release" -DCMAKE_BUILD_TYPE:STRING=Release -DVCPKG_TARGET_TRIPLET:STRING=${ARCH}-linux -DSTATIC=ON -DVER_EXTRA=${VER_EXTRA} -DWOLFSSL=ON -DUPNP=OFF -DCMAKE_CXX_FLAGS_RELEASE="-O3 -ffast-math" \
	; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-out.log \
	; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-linux-err.log \
	&& cmake --build /tmp/gserver/build --target clean \
	&& cmake --build /tmp/gserver/build --target package --parallel 4 \
	&& rm -rf /tmp/gserver/dist/_CPack_Packages \
	&& chown 1001:1001 -R /tmp/gserver \
	&& chmod 777 -R /tmp/gserver/dist \
	&& chmod 777 -R /tmp/gserver/build \
	&& apt purge -y libssl-dev libzstd-dev cmake git ninja-build openjdk-21-jre


# GServer Run Environment
FROM alpine:3.22
ARG CACHE_DATE=2025-07-08
COPY --from=build-env --chown=1001:1001 /tmp/gserver/dist /dist
COPY --from=build-env --chown=1001:1001 /tmp/gserver/build /tmp/gserver/build
RUN apk add --update libstdc++ libatomic cmake
USER 1001
WORKDIR /gserver
