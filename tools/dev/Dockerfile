# VSX-8 build and test image (vsx8-u24): Ubuntu 24.04 with the toolchain of CI's ubuntu-24.04 jobs.
# Build it with `tools/dev/docker.sh build`, which sends only the files copied below as the context
# (works with and without BuildKit). The checkout is mounted at run time, never copied in. The image
# has no user of its own: docker.sh runs it as the host user's uid and gid.
FROM ubuntu:24.04

ARG NODE_MAJOR=22
ARG EMSDK_VERSION=6.0.13
# Keep in step with @playwright/test in ui/package-lock.json.
ARG PLAYWRIGHT_VERSION=1.65.2
# 0 = only the browsers' system libraries; Playwright then needs `npx --prefix ui playwright install chromium webkit`.
ARG WITH_BROWSERS=1

ENV DEBIAN_FRONTEND=noninteractive \
    LANG=C.UTF-8 \
    HOME=/home/dev \
    EMSDK=/opt/emsdk \
    PLAYWRIGHT_BROWSERS_PATH=/opt/ms-playwright

# xauth: xvfb-run needs it, and Ubuntu's xvfb only recommends it.
RUN apt-get update \
 && apt-get install -y --no-install-recommends sudo ca-certificates curl git python3 xz-utils bzip2 xauth \
 && rm -rf /var/lib/apt/lists/*

# CI's package list for the JUCE build and the headless runs (tools/ci/linux_deps.sh, single source).
COPY tools/ci/linux_deps.sh /tmp/linux_deps.sh
RUN bash /tmp/linux_deps.sh && rm -rf /var/lib/apt/lists/* /tmp/linux_deps.sh

# Node.js 22 (CI: actions/setup-node node-version 22), latest patch, checked against SHASUMS256.txt.
RUN set -eux; \
    base="https://nodejs.org/dist/latest-v${NODE_MAJOR}.x"; \
    cd /tmp; \
    curl -fsSLO "$base/SHASUMS256.txt"; \
    f="$(grep -oE 'node-v[0-9.]+-linux-x64\.tar\.xz' SHASUMS256.txt | head -1)"; \
    curl -fsSLO "$base/$f"; \
    grep " $f\$" SHASUMS256.txt | sha256sum -c -; \
    tar -xJf "$f" -C /usr/local --strip-components=1 --no-same-owner; \
    rm -f "$f" SHASUMS256.txt; \
    node --version

# Emscripten (CI: setup-emsdk 6.0.13). Its cache is EM_CACHE in the home volume (entrypoint).
RUN set -eux; \
    git clone --depth 1 https://github.com/emscripten-core/emsdk.git "$EMSDK"; \
    cd "$EMSDK"; \
    ./emsdk install "$EMSDK_VERSION"; \
    ./emsdk activate "$EMSDK_VERSION"; \
    chmod -R a+rwX "$EMSDK"

# Playwright's Chromium and WebKit with their system libraries (CI: playwright install --with-deps).
RUN set -eux; \
    if [ "$WITH_BROWSERS" = 1 ]; then npx -y "playwright@${PLAYWRIGHT_VERSION}" install --with-deps chromium webkit; \
    else npx -y "playwright@${PLAYWRIGHT_VERSION}" install-deps chromium webkit; fi; \
    mkdir -p "$PLAYWRIGHT_BROWSERS_PATH"; \
    chmod -R a+rwX "$PLAYWRIGHT_BROWSERS_PATH"; \
    rm -rf /var/lib/apt/lists/* /root/.npm

# Any uid: an empty home (the root-run steps above leave caches there; docker.sh mounts a named
# volume here), a passwd entry added by the entrypoint (so tools that look the user up work), and git
# trusting the mounted checkout. There is no sudo at run time: system packages belong in this file
# (or tools/ci/linux_deps.sh).
RUN set -eux; \
    rm -rf /home/dev; \
    mkdir -p /home/dev /tmp/.X11-unix; \
    chmod 1777 /home/dev /tmp/.X11-unix; \
    chmod 666 /etc/passwd /etc/group; \
    git config --system --add safe.directory '*'

COPY tools/dev/entrypoint.sh /usr/local/bin/vsx8-entrypoint
RUN chmod 755 /usr/local/bin/vsx8-entrypoint

WORKDIR /home/dev
ENTRYPOINT ["/usr/local/bin/vsx8-entrypoint"]
CMD ["bash"]
