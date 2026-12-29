# Build & test Firmware_system in a container.
#   docker build -t firmware-system .
#   docker run --rm firmware-system --suite smoke
# Cross-compile for Raspberry Pi:
#   docker build --build-arg PLATFORM=rpi -t firmware-system-rpi .
ARG UBUNTU_VERSION=24.04
FROM ubuntu:${UBUNTU_VERSION} AS build

ARG PLATFORM=ubuntu
ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install --no-install-recommends -y \
        build-essential git \
        $( [ "$PLATFORM" = "rpi" ] && echo gcc-aarch64-linux-gnu ) \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .
RUN make PLATFORM=${PLATFORM} BUILD=release -j"$(nproc)" && \
    if [ "$PLATFORM" = "ubuntu" ]; then make test; fi

FROM ubuntu:${UBUNTU_VERSION}
WORKDIR /app
ARG PLATFORM=ubuntu
COPY --from=build /src/ModuleTest_${PLATFORM} /app/ModuleTest
COPY --from=build /src/configs /app/configs
ENTRYPOINT ["/app/ModuleTest"]
CMD ["--suite", "smoke"]
