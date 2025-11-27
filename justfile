# 默认任务
default:
    @just --list

# 在 Docker 中构建
docker-build:
    #!/usr/bin/env bash
    set -e
    echo "在 Docker 中构建 Android Tools..."
    docker build -t android-tools-builder .
    docker run --rm -v {{invocation_directory()}}:/android_tools android-tools-builder

# 清理构建产物
clean:
    #!/usr/bin/env bash
    set -e
    echo "清理构建产物..."
    make clean

# 安装依赖 (Ubuntu/Debian)
install-deps:
    #!/usr/bin/env bash
    set -e
    echo "安装构建依赖..."
    sudo apt-get update
    sudo apt-get install -y \
        build-essential \
        clang \
        llvm \
        lld \
        git \
        wget \
        curl \
        python3 \
        python3-pip \
        zip \
        unzip \
        pkg-config \
        libssl-dev \
        uuid-dev \
        liblz4-dev \
        liblzma-dev \
        libz-dev \
        libbz2-dev \
        e2fsprogs
