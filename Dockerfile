# 使用 Ubuntu 24.04 作为基础镜像，指定 amd64 架构
FROM --platform=linux/amd64 ubuntu:24.04

# 设置非交互式安装
ENV DEBIAN_FRONTEND=noninteractive

# 更新包列表并安装必要的依赖
RUN apt-get update && apt-get install -y \
    build-essential \
    clang \
    llvm \
    lld \
    libc++-dev \
    libc++abi-dev \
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
    e2fsprogs \
    zipalign \
    && rm -rf /var/lib/apt/lists/*

# 安装 CMake
RUN wget -O - https://apt.kitware.com/keys/kitware-archive-latest.asc 2>/dev/null | gpg --dearmor - | tee /etc/apt/trusted.gpg.d/kitware.gpg >/dev/null \
    && echo 'deb https://apt.kitware.com/ubuntu/ noble main' > /etc/apt/sources.list.d/kitware.list \
    && apt-get update && apt-get install -y cmake && rm -rf /var/lib/apt/lists/*

# 设置工作目录
WORKDIR /android_tools

# 复制项目文件
COPY . .

# 设置环境变量
ENV CC=clang
ENV CXX=clang++
ENV CFLAGS="-fexceptions -fseh-exceptions -fdiagnostics-absolute-paths -Wno-deprecated-non-prototype -Wno-unused-command-line-argument -DHOST -D_FILE_OFFSET_BITS=64 -D_LARGEFILE64_SOURCE -Oz -g"
ENV CXXFLAGS="-std=c++17 -stdlib=libc++ -fexceptions -fseh-exceptions -fdiagnostics-absolute-paths -Wno-deprecated-non-prototype -Wno-unused-command-line-argument -DHOST -D_FILE_OFFSET_BITS=64 -D_LARGEFILE64_SOURCE -Oz -g"
ENV LDFLAGS="-Wl,--gc-sections"

# 创建输出目录
RUN mkdir -p out

RUN wget https://dl.google.com/android/repository/build-tools_r36.1_linux.zip -O build-tools.zip && \
    unzip build-tools.zip -d out && chmod +x out/aapt2
    
# 构建项目
RUN export CC=clang && \
    export CXX="clang++ -fuse-ld=lld" && \
    export AR=llvm-ar && \
    make -f Makefile.linux -j$(nproc)

# 设置默认命令
CMD ["bash"]