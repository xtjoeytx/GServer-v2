# GServer Build Environment
FROM amigadev/crosstools:x86_64-w64-mingw32 AS build-env
ARG TARGETARCH

# - ROOT -
USER 0

# 1. Install dependencies and build vcpkg
ENV VCPKG_ROOT=/tmp/gserver/vcpkg
ENV VCPKG_FORCE_SYSTEM_BINARIES=1
ENV VCPKG_DISABLE_METRICS=1

# Something is preventing this from being set via CMakePresets.json, so just force it.
ENV CMAKE_TOOLCHAIN_FILE=/tmp/gserver/vcpkg/scripts/buildsystems/vcpkg.cmake

RUN wget https://packages.microsoft.com/config/debian/13/packages-microsoft-prod.deb -O packages-microsoft-prod.deb \
	&& sudo dpkg -i packages-microsoft-prod.deb \
	&& rm packages-microsoft-prod.deb \
	&& apt update \
    && apt install -y wget dotnet-sdk-11.0 \
	&& wget -q https://github.com/berkley4/icu-74-debian/releases/download/74.2-2/libicu74_74.2-2_amd64.deb \
	&& wget -q https://github.com/PowerShell/PowerShell/releases/download/v7.5.2/powershell_7.5.2-1.deb_amd64.deb \
    && apt -y install ./libicu74_74.2-2_amd64.deb \
    && apt -y install ./powershell_7.5.2-1.deb_amd64.deb \
	&& rm ./libicu74_74.2-2_amd64.deb \
	&& rm ./powershell_7.5.2-1.deb_amd64.deb \
    && apt update \
    && apt install -y powershell libssl-dev libzstd-dev cmake git ninja-build openjdk-21-jre \
    && ln -s /usr/x86_64-w64-mingw32ucrt/include/wincrypt.h /usr/x86_64-w64-mingw32ucrt/include/Wincrypt.h \
    && ln -s /usr/x86_64-w64-mingw32ucrt/include/windows.h /usr/x86_64-w64-mingw32ucrt/include/Windows.h \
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
	&& { $VCPKG_ROOT/vcpkg install --triplet "${ARCH}-mingw-static" || { \
		status=$? \
		cat "/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-mingw-static-out.log" \
			"/tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-mingw-static-err.log" \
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
	&& cmake -GNinja -S/tmp/gserver -B/tmp/gserver/build --preset "Release MINGW" -DCMAKE_BUILD_TYPE:STRING=Release -DVCPKG_TARGET_TRIPLET:STRING=${ARCH}-mingw-static -DSTATIC=ON -DVER_EXTRA=${VER_EXTRA} -DWOLFSSL=ON -DCMAKE_CXX_FLAGS_RELEASE="-O3 -ffast-math" \
        ; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-mingw-static-out.log \
        ; cat /tmp/gserver/vcpkg/buildtrees/gs2compiler/dotnet-publish-${ARCH}-mingw-static-err.log \
	&& cmake --build /tmp/gserver/build --target clean \
	&& cmake --build /tmp/gserver/build --target package --parallel 4 \
	&& chmod 777 -R /tmp/gserver/dist \
	&& rm -rf /tmp/gserver/dist/_CPack_Packages \
	&& apt purge -y libssl-dev libzstd-dev cmake git ninja-build openjdk-21-jre

# GServer Run Environment
FROM alpine:3.22
ARG CACHE_DATE=2025-07-08
COPY --from=build-env --chown=1001:1001 /tmp/gserver/dist /dist
USER 1001
WORKDIR /dist
