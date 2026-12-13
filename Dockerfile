FROM ubuntu:26.04 AS toolchain
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential cmake ninja-build ccache ca-certificates doxygen pkg-config \
      xorg-dev libgl1-mesa-dev xvfb xauth libgl1-mesa-dri \
      libmysqlclient-dev libsodium-dev libssl-dev openssl curl \
 && rm -rf /var/lib/apt/lists/*
# CMake compiles through ccache, which keeps what the compiler made in a
# cache mount that outlives the build, so protobuf and the other libraries
# compile once, not on every build. Each build prints how much it found there.
ENV CCACHE_DIR=/root/.cache/ccache \
    CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache

FROM toolchain AS build
WORKDIR /src
COPY . .
RUN --mount=type=cache,target=/root/.cache/ccache \
    ccache --zero-stats \
 && cmake --preset release \
 && cmake --build --preset release \
 && ccache --show-stats

FROM build AS test
# xvfb-run gives the client's tests a virtual display to open their window on.
RUN xvfb-run --auto-servernum ctest --preset release

# On Linux, Clang links GCC's runtime library unless told otherwise, and the
# sanitizers need some of Clang's own. Clang 21 is Ubuntu 26.04's own: Clang 18
# crashes generating the code for a lambda that hands its own object to Asio.
FROM toolchain AS clang
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      clang-21 libclang-rt-21-dev llvm-21 \
 && rm -rf /var/lib/apt/lists/*
ENV PATH=/usr/lib/llvm-21/bin:$PATH CC=clang CXX=clang++ \
    LDFLAGS="-rtlib=compiler-rt -unwindlib=libgcc"

FROM clang AS sanitize
# asan or tsan: a workflow preset configures, builds and runs the tests.
ARG PRESET=asan
# For the servers Compose runs from this image; the tests get it from tsan's
# test preset.
ENV TSAN_OPTIONS=suppressions=/src/tsan.supp
WORKDIR /src
COPY . .
RUN --mount=type=cache,target=/root/.cache/ccache \
    ccache --zero-stats \
 && xvfb-run --auto-servernum cmake --workflow --preset ${PRESET} \
 && ccache --show-stats

FROM clang AS fuzz
WORKDIR /src
COPY . .
RUN --mount=type=cache,target=/root/.cache/ccache \
    ccache --zero-stats \
 && cmake --preset fuzz \
 && cmake --build --preset fuzz \
 && ccache --show-stats

FROM clang AS tidy
RUN apt-get update \
 && apt-get install -y --no-install-recommends clang-tidy-21 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
# clang-tidy reads the headers protoc writes, so those come first.
RUN --mount=type=cache,target=/root/.cache/ccache \
    ccache --zero-stats \
 && cmake --preset tidy \
 && cmake --build --preset tidy \
 && ccache --show-stats \
 && run-clang-tidy -quiet -p build-tidy \
      '^/src/(server|gateway|client|common/protocol|common/content|common/terrain|tools/bot|tools/fuzz)/(?!.*_test\.cc)'

FROM clang AS coverage
# scripts/coverage/report.py writes the report's own pages.
RUN apt-get update \
 && apt-get install -y --no-install-recommends python3 \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN --mount=type=cache,target=/root/.cache/ccache \
    ccache --zero-stats \
 && cmake --preset coverage \
 && cmake --build --preset coverage \
 && ccache --show-stats

FROM ubuntu:26.04 AS runtime
RUN apt-get update \
 && apt-get install -y --no-install-recommends libmysqlclient24 libsodium23 libssl3t64 curl \
 && rm -rf /var/lib/apt/lists/*

FROM runtime AS server
COPY --from=test /src/build/bin/nanommo_server /usr/local/bin/
COPY common/content/*.txtpb /usr/local/share/nanommo/content/
ENV NANOMMO_CONTENT=/usr/local/share/nanommo/content
USER ubuntu
EXPOSE 7777 7777/udp 9464
ENTRYPOINT ["nanommo_server"]

FROM runtime AS login
COPY --from=test /src/build/bin/nanommo_login /usr/local/bin/
USER ubuntu
EXPOSE 7778
ENTRYPOINT ["nanommo_login"]

# Between browsers' pages and the servers: WebSocket in, TLS out.
FROM runtime AS gateway
COPY --from=test /src/build/bin/nanommo_gateway /usr/local/bin/
USER ubuntu
EXPOSE 8090
ENTRYPOINT ["nanommo_gateway"]

FROM runtime AS saver
COPY --from=test /src/build/bin/nanommo_saver /usr/local/bin/
USER ubuntu
ENTRYPOINT ["nanommo_saver"]

FROM runtime AS recorder
COPY --from=test /src/build/bin/nanommo_recorder /usr/local/bin/
USER ubuntu
ENTRYPOINT ["nanommo_recorder"]

FROM ubuntu:26.04 AS bot
RUN apt-get update \
 && apt-get install -y --no-install-recommends libssl3t64 \
 && rm -rf /var/lib/apt/lists/*
COPY --from=test /src/build/bin/nanommo_bot /usr/local/bin/
COPY common/content/*.txtpb /usr/local/share/nanommo/content/
ENV NANOMMO_CONTENT=/usr/local/share/nanommo/content
USER ubuntu
ENTRYPOINT ["nanommo_bot"]

FROM ubuntu:26.04 AS certificates
RUN apt-get update \
 && apt-get install -y --no-install-recommends openssl \
 && rm -rf /var/lib/apt/lists/*
COPY scripts/certificates.sh /usr/local/bin/
ENTRYPOINT ["certificates.sh"]

# The servers' programs for a Linux machine that runs them without Docker,
# from the build the images take theirs from, which
# docker build --target server-package --output <folder> . writes out. The
# release adds the migrations, which this context leaves out, and a README.
FROM scratch AS server-package
COPY --from=test /src/build/bin/nanommo_server /src/build/bin/nanommo_login \
     /src/build/bin/nanommo_saver /src/build/bin/nanommo_gateway /bin/
COPY common/content/*.txtpb /content/
COPY scripts/certificates.sh /scripts/

# The client for Linux, as a release's download, which
# docker build --target client-package --output <folder> . writes out. It's
# built on Ubuntu 24.04, the oldest system it's for, as a program asks for the
# C library it was built against, and one from 26.04 wouldn't start on 24.04
# or Debian 13. 24.04's GCC 13 is too old for our C++23, so it's GCC 14.
FROM ubuntu:24.04 AS client-package-build
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      g++-14 cmake ninja-build ccache ca-certificates pkg-config patch \
      xorg-dev libgl1-mesa-dev libmysqlclient-dev libsodium-dev libssl-dev \
 && rm -rf /var/lib/apt/lists/*
ENV CC=gcc-14 CXX=g++-14 CCACHE_DIR=/root/.cache/ccache \
    CMAKE_C_COMPILER_LAUNCHER=ccache CMAKE_CXX_COMPILER_LAUNCHER=ccache
# Docker names the processor amd64 or arm64, as the release's files are named.
ARG TARGETARCH
WORKDIR /src
COPY . .
RUN --mount=type=cache,target=/root/.cache/ccache \
    cmake --preset release -DNANOMMO_PACKAGE=ON \
      -DCPACK_SYSTEM_NAME=linux-${TARGETARCH} \
 && cmake --build --preset release --target nanommo_client \
 && cpack --config build/CPackConfig.cmake -B /packages

FROM scratch AS client-package
COPY --from=client-package-build /packages/*.tar.gz /

# The client for a browser, which
# docker build --target web-package --output <folder> . writes out, built with
# Emscripten 7.0.0 as docs/web.md builds it, with the page that opens it with
# the gateway on the machine it comes from. The release adds a README and the
# licence, and zips it.
FROM emscripten/emsdk:7.0.0 AS web-package-build
RUN apt-get update \
 && apt-get install -y --no-install-recommends ninja-build \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake --preset protoc \
 && cmake --build --preset protoc \
 && emcmake cmake --preset web \
 && cmake --build --preset web --target nanommo_client

FROM scratch AS web-package
COPY --from=web-package-build /src/build-web/bin/nanommo_client.html \
     /src/build-web/bin/nanommo_client.js /src/build-web/bin/nanommo_client.wasm \
     /src/build-web/bin/nanommo_client.data /src/client/web/index.html /

FROM ubuntu:26.04 AS netem
RUN apt-get update \
 && apt-get install -y --no-install-recommends iproute2 ethtool \
 && rm -rf /var/lib/apt/lists/*
COPY tools/bench/netem.sh /usr/local/bin/
ENTRYPOINT ["netem.sh"]

FROM build AS profile-build
RUN --mount=type=cache,target=/root/.cache/ccache \
    cmake --preset profile \
 && cmake --build --preset profile

# Ubuntu's perf wants a build for the running kernel, and Docker Desktop's
# kernel isn't Ubuntu's, so we put the generic build on the path.
FROM runtime AS profile
RUN apt-get update \
 && apt-get install -y --no-install-recommends linux-tools-generic perl \
 && rm -rf /var/lib/apt/lists/* \
 && ln -s /usr/lib/linux-tools/*/perf /usr/local/bin/perf
ADD --checksum=sha256:b1ba3aaaf296ab72ced4dca84514377a4b2c8122831d743f726c106d3d339c2a \
    https://github.com/brendangregg/FlameGraph/archive/41fee1f99f9276008b7cd112fca19dc3ea84ac32.tar.gz /tmp/
RUN mkdir /opt/flamegraph \
 && tar -xzf /tmp/41fee1f99f9276008b7cd112fca19dc3ea84ac32.tar.gz -C /opt/flamegraph --strip-components 1 \
 && rm /tmp/*.tar.gz
ENV PATH=/opt/flamegraph:$PATH
COPY --from=profile-build /src/build-profile/bin/nanommo_server /usr/local/bin/
COPY common/content/*.txtpb /usr/local/share/nanommo/content/
ENV NANOMMO_CONTENT=/usr/local/share/nanommo/content
COPY tools/bench/profile.sh /usr/local/bin/
EXPOSE 7777 7777/udp 9464 8086
ENTRYPOINT ["nanommo_server"]

# The game built for a debugger, beside the release build, in the build image,
# so the sources are where the compiler saw them and gdb can show each line.
# It's several GB and never deployed. gdbserver lets a debugger elsewhere drive
# a program here, and libc6-dbg names the C library's frames, which would show
# as ?? without it. xdotool presses keys in the client, on xvfb-run's display.
FROM build AS debug
RUN apt-get update \
 && apt-get install -y --no-install-recommends gdb gdbserver libc6-dbg xdotool \
 && rm -rf /var/lib/apt/lists/*
# gdb reads a .gdbinit in the folder it starts in only from a folder it's been
# told is safe.
RUN mkdir -p /root/.config/gdb \
 && echo 'add-auto-load-safe-path /src/.gdbinit' > /root/.config/gdb/gdbinit
# A cache of its own, as the objects with -g3 are big enough to push the
# release build's out of the shared one.
RUN --mount=type=cache,id=ccache-debug,target=/root/.cache/ccache \
    ccache --zero-stats \
 && cmake --preset debug \
 && cmake --build --preset debug \
 && ccache --show-stats
# gdb runs a test of the world, and checks what the printers say.
RUN ctest --preset debug -R GdbPrinters

FROM build AS docs-build
RUN cmake --build build --target docs

# The docs' pages, which MkDocs makes from docs/ with Material for its theme, and the game's fonts.
FROM python:3.15-slim AS docs-site
ENV NO_MKDOCS_2_WARNING=1
RUN pip install --no-cache-dir mkdocs==1.6.1 mkdocs-material==9.8.2
WORKDIR /src
COPY mkdocs.yml ./
COPY docs docs
COPY assets/fonts assets/fonts
RUN mkdocs build --strict --site-dir /site

# The docs, with the API's from Doxygen under api/.
FROM scratch AS docs
COPY --from=docs-site /site /
COPY --from=docs-build /src/build/docs/html /api

FROM python:3.15-slim AS lint
RUN pip install --no-cache-dir clang-format==18.1.3 cpplint==2.0.2
# cpplint names each header guard after the path from the folder above this
# one, so the folder is named after the project: NANOMMO_SERVER_TICK_H_.
WORKDIR /nanommo
COPY . .
# And the translations: the template as the sources have it, each language
# merged with it, and each translation one the client can show.
RUN find server gateway tools/bot client tools/cheat common tools/fuzz tools/cinema -name '*.cc' -o -name '*.h' \
 | xargs clang-format --dry-run --Werror \
 && cpplint --root=.. --recursive --quiet server gateway tools/bot client tools/cheat common tools/fuzz tools/cinema \
 && python3 scripts/po.py check
