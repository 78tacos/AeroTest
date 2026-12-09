# Reproducible Ubuntu 24.04 build & test container for AeroTest
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    cmake \
    ninja-build \
    g++ \
    clang \
    libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
COPY . .

RUN cmake --preset gcc-debug -DAEROTEST_WERROR=ON \
    && cmake --build --preset gcc-debug \
    && ctest --preset gcc-debug --output-on-failure

ENTRYPOINT ["./build/gcc-debug/aerotest"]
CMD ["--help"]
