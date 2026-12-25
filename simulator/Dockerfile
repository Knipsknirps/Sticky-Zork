FROM ubuntu:24.04 AS builder

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    ca-certificates curl xz-utils patch build-essential ninja-build pkg-config \
    python3 python3-venv libglib2.0-dev libpixman-1-dev libgcrypt20-dev libfdt-dev zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build
RUN curl -fsSL --retry 3 -o qemu.tar.xz \
    https://github.com/espressif/qemu/releases/download/esp-develop-9.2.2-20261109/qemu-esp_develop_9.2.2_20261109-src.tar.xz \
    && echo "8de22e32eccaccfdc4c3429abf9a3a546c76120fcf129ee8d66a75383e33bdc4  qemu.tar.xz" | sha256sum -c - \
    && mkdir src && tar -xJf qemu.tar.xz -C src --strip-components=1 \
    && curl -fsSL --retry 3 -o keycodemapdb.tar.gz \
       https://github.com/qemu/keycodemapdb/archive/f5772a62ec52591ff6870b7e8ef32482371f22c6.tar.gz \
    && echo "d014b53382dbb17b8196ad12f50de7f20d0ef1b9f7d54b0be51a6cbb14209195  keycodemapdb.tar.gz" | sha256sum -c - \
    && mkdir -p src/subprojects/keycodemapdb \
    && tar -xzf keycodemapdb.tar.gz -C src/subprojects/keycodemapdb --strip-components=1
RUN curl -fsSL --retry 3 -o softfloat.tar.gz \
       https://github.com/qemu/berkeley-softfloat-3/archive/b64af41c3276f97f0e181920400ee056b9c88037.tar.gz \
    && echo "faae889814ea6a292f7ca03d9b36e6c7e95bab2a64777804883cc822b8d48757  softfloat.tar.gz" | sha256sum -c - \
    && mkdir -p src/subprojects/berkeley-softfloat-3 \
    && tar -xzf softfloat.tar.gz -C src/subprojects/berkeley-softfloat-3 --strip-components=1 \
    && cp -a src/subprojects/packagefiles/berkeley-softfloat-3/. src/subprojects/berkeley-softfloat-3/ \
    && curl -fsSL --retry 3 -o testfloat.tar.gz \
       https://github.com/qemu/berkeley-testfloat-3/archive/e7af9751d9f9fd3b47911f51a5cfd08af256a9ab.tar.gz \
    && echo "e7a09d51dc7e96cb8422c919c85fc3833d4f788567638c9162ef5cd7db59b1df  testfloat.tar.gz" | sha256sum -c - \
    && mkdir -p src/subprojects/berkeley-testfloat-3 \
    && tar -xzf testfloat.tar.gz -C src/subprojects/berkeley-testfloat-3 --strip-components=1 \
    && cp -a src/subprojects/packagefiles/berkeley-testfloat-3/. src/subprojects/berkeley-testfloat-3/
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends libslirp-dev \
    && rm -rf /var/lib/apt/lists/*
COPY simulator/esp32s3-32mb.patch /build/esp32s3-32mb.patch
RUN cd src && patch -p1 < /build/esp32s3-32mb.patch \
    && ./configure --target-list=xtensa-softmmu --enable-gcrypt \
       --disable-docs --disable-sdl --disable-gtk --disable-vnc --enable-slirp --disable-capstone \
       --disable-werror --disable-download \
    && ninja -C build -j2 && ninja -C build install

FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    python3 libglib2.0-0t64 libpixman-1-0 libgcrypt20 libfdt1 libslirp0 \
    && rm -rf /var/lib/apt/lists/*
COPY --from=builder /usr/local/ /usr/local/
COPY --from=builder /build/src/COPYING /usr/local/share/licenses/qemu/COPYING
COPY simulator/esp32s3-32mb.patch /usr/local/share/licenses/qemu/esp32s3-32mb.patch
COPY simulator/run.py /simulator/run.py
ENTRYPOINT ["python3", "/simulator/run.py"]
