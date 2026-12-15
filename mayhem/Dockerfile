# syntax=docker/dockerfile:1.7
#
# Commit-image Dockerfile (SMALL form, PREFERRED) — builds ON TOP of the org C/C++ base
# image (ghcr.io/savantenvs/base). The base already provides debian + clang/llvm +
# libFuzzer/afl++ + the identities + the build-contract ENV, so this only adds the
# per-commit build (built on top of the prebuilt base, rather than building the toolchain in-image).
#
# Build (from the repo root):
#   DOCKER_BUILDKIT=1 docker build -f mayhem/Dockerfile \
#       --build-arg COMMIT=$(git rev-parse HEAD) \
#       [--build-arg SOURCE_DATE_EPOCH=$(date +%s)] \
#       -t mytag .

# The org base, pinned to a fixed DATE-tagged base (YYYYMMDD; shared by all integrations
# minted against it). Use the current dated tag; pin by digest in production: ...base@sha256:<digest>.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
# SOURCE_DATE_EPOCH stays an ARG (available to build.sh); do NOT bake it as an ENV — an
# empty value breaks clang ("must be a non-negative decimal integer") both here and for
# any in-image rebuild. build.sh unsets it when empty.
ARG SOURCE_DATE_EPOCH

# Sanitizer override: the base exports SANITIZER_FLAGS (ASan+UBSan, halting) as the default.
# To change it for a build (e.g. ASan-only, or add MSan): --build-arg SANITIZER_FLAGS="...".
# Declare it WITHOUT a default (no '='): an undefaulted ARG lets the base ENV flow through to
# build.sh when not passed, and an explicit --build-arg overrides it. (An empty default — `=` —
# would instead shadow the base ENV and silently wipe the sanitizers.)
ARG SANITIZER_FLAGS
# Coverage (optional, off by default): instrument the TEST build to measure how much of the project
# the suite exercises — --build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping".
# Empty by default (no effect on the normal oracle build); build.sh appends it to the test build only.
ARG COVERAGE_FLAGS=
# Build parallelism (optional). build.sh falls back to nproc when unset: --build-arg MAYHEM_JOBS=8
ARG MAYHEM_JOBS=

# If mayhem/build.sh needs EXTRA apt packages, install them as root before the build
# (re-pin to SOURCE_DATE_EPOCH first for reproducibility — repro-sources-list.sh ships
# in the base):
#   USER root
#   RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
#       apt-get update && apt-get install -yq --no-install-recommends <pkgs> \
#    && rm -rf /var/lib/apt/lists/*
#   USER mayhem

# Anything the upstream build would download, or a library apt lacks or ships at the wrong version, is
# built once from pinned source into a static prefix under /opt/toolchains/deps/<name>-<version>/
# (root-owned, world-readable, no .so); build.sh just points at it, e.g. via PKG_CONFIG_PATH
# (SPEC §6.2 item 19). The source stays in $d/src and the build runs out of tree with -gdwarf-3, so
# backtraces show /opt/toolchains/deps/... paths and the harness binary stays DWARF <= 3. Example:
#   USER root
#   ARG JANSSON_VER=2.14.1
#   ARG JANSSON_SHA256=<sha256 of the tarball>
#   RUN d=/opt/toolchains/deps/jansson-${JANSSON_VER} && mkdir -p "$d/src" /tmp/dep-build \
#    && curl -fsSL -o /tmp/dep.tgz \
#         https://github.com/akheron/jansson/releases/download/v${JANSSON_VER}/jansson-${JANSSON_VER}.tar.gz \
#    && echo "${JANSSON_SHA256}  /tmp/dep.tgz" | sha256sum -c - \
#    && tar -xzf /tmp/dep.tgz --strip-components=1 -C "$d/src" && cd /tmp/dep-build \
#    && "$d/src/configure" --prefix="$d" --disable-shared --enable-static CFLAGS="-O2 -g -gdwarf-3" \
#    && make -j"$(nproc)" install \
#    && cd / && rm -rf /tmp/dep-build /tmp/dep.tgz && chmod -R a+rX "$d"
#   USER mayhem

# Build dependencies of the standalone fuzz build (mayhem/build.sh), all pinned:
#  - apt: absl (flat_hash_map in wsys.hpp), nlohmann_json (dusk/config.hpp, mod.json), SDL3
#    (borealis/src/io.cpp's SDL_IOStream path);
#  - fmt 12.1.0 and cxxopts 3.3.1: the exact URL + sha256 aurora / borealis FetchContent pin,
#    used header-only;
#  - xxhash 0.8.3: the exact URL + sha256 borealis FetchContent pins; only its header is used
#    (borealis/disc.hpp, included by save_manager.hpp through dusk/iso_validate.hpp);
#  - miniz 3.0.2: the zip dusklight's CMakeLists.txt FetchContent downloads (sha256 added here),
#    built once into a static lib (uninstrumented dependency, -g -gdwarf-3).
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends libabsl-dev nlohmann-json3-dev libsdl3-dev \
 && rm -rf /var/lib/apt/lists/*
ARG FMT_VER=12.1.0
ARG FMT_SHA256=ea7de4299689e12b6dddd392f9896f08fb0777ac7168897a244a6d6085043fea
RUN d=/opt/toolchains/deps/fmt-${FMT_VER} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/fmt.tgz https://github.com/fmtlib/fmt/archive/refs/tags/${FMT_VER}.tar.gz \
 && echo "${FMT_SHA256}  /tmp/fmt.tgz" | sha256sum -c - \
 && tar -xzf /tmp/fmt.tgz --strip-components=1 -C "$d/src" \
 && ln -s src/include "$d/include" \
 && rm -f /tmp/fmt.tgz && chmod -R a+rX "$d"
ARG CXXOPTS_VER=3.3.1
ARG CXXOPTS_SHA256=3bfc70542c521d4b55a46429d808178916a579b28d048bd8c727ee76c39e2072
RUN d=/opt/toolchains/deps/cxxopts-${CXXOPTS_VER} && mkdir -p "$d/src" \
 && curl -fsSL -o /tmp/cxxopts.tgz https://github.com/jarro2783/cxxopts/archive/refs/tags/v${CXXOPTS_VER}.tar.gz \
 && echo "${CXXOPTS_SHA256}  /tmp/cxxopts.tgz" | sha256sum -c - \
 && tar -xzf /tmp/cxxopts.tgz --strip-components=1 -C "$d/src" \
 && ln -s src/include "$d/include" \
 && rm -f /tmp/cxxopts.tgz && chmod -R a+rX "$d"
ARG XXHASH_VER=0.8.3
ARG XXHASH_SHA256=aae608dfe8213dfd05d909a57718ef82f30722c392344583d3f39050c7f29a80
RUN d=/opt/toolchains/deps/xxhash-${XXHASH_VER} && mkdir -p "$d/src" "$d/include" \
 && curl -fsSL -o /tmp/xxhash.tgz https://github.com/Cyan4973/xxHash/archive/refs/tags/v${XXHASH_VER}.tar.gz \
 && echo "${XXHASH_SHA256}  /tmp/xxhash.tgz" | sha256sum -c - \
 && tar -xzf /tmp/xxhash.tgz --strip-components=1 -C "$d/src" \
 && cp "$d/src/xxhash.h" "$d/include/" \
 && rm -f /tmp/xxhash.tgz && chmod -R a+rX "$d"
ARG MINIZ_VER=3.0.2
ARG MINIZ_SHA256=ada38db0b703a56d3dd6d57bf84a9c5d664921d870d8fea4db153979fb5332c5
RUN d=/opt/toolchains/deps/miniz-${MINIZ_VER} && mkdir -p "$d/src" "$d/include" "$d/lib" /tmp/miniz-build \
 && curl -fsSL -o /tmp/miniz.zip https://github.com/richgel999/miniz/releases/download/${MINIZ_VER}/miniz-${MINIZ_VER}.zip \
 && echo "${MINIZ_SHA256}  /tmp/miniz.zip" | sha256sum -c - \
 && unzip -q /tmp/miniz.zip -d "$d/src" \
 && cp "$d/src/miniz.h" "$d/include/" \
 && cd /tmp/miniz-build && clang -O2 -g -gdwarf-3 -c "$d/src/miniz.c" -o miniz.o \
 && llvm-ar rcs "$d/lib/libminiz.a" miniz.o \
 && cd / && rm -rf /tmp/miniz-build /tmp/miniz.zip && chmod -R a+rX "$d"
USER mayhem

# Source enters from the build CONTEXT (the CI checkout): the FULL repo (incl. .git
# history) is copied to /mayhem as `mayhem`; build.sh builds in place.
USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

# Anything a Dockerfile step materializes into the tree (downloaded fixtures, generated headers,
# vendored deps) MUST be committed or (re)created by build.sh: rlenv's patch grader runs
# `git clean -ffdX` before every graded build, so a gitignored, untracked file is gone by then and
# every honest patch scores zero (SPEC §6.2 item 16; verify-repo.sh checks it).
#
# OPTIONAL compile-cache pre-fill (SPEC §6.2 item 18). Bases minted with /opt/mayhem/ccache/prefill
# run the build under rlenv's pinned ccache, so the patch grader's first (otherwise cold) rebuild is
# warm — this is what keeps large C/C++ targets inside the build time limit. Older bases fall back to
# the plain build; a missing or stale pre-fill only costs a cold cache. Never enable ccache in
# build.sh or via ENV/PATH, and keep the compiler resolving by name (CC=clang) or nothing is cached.
RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

# Run the project's functional tests at build time IF the repo ships them (mayhem/test.sh is
# optional — omit it only when the repo has no tests meaningful for RL). A failing suite fails the
# image build, so the commit image is guaranteed to build AND pass its own tests.
RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
