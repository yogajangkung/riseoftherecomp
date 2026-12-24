# The desktop build and run environment: clang 19 plus what the runtime, SDL3 (fetched by CMake)
# and the Intel Vulkan driver need.
#   docker build -t rottr2-build:trixie -f tools/rottr_build.Dockerfile tools
FROM xbox360-build:clang19
RUN apt-get update && apt-get install -y --no-install-recommends \
    git ca-certificates lld pkg-config \
    libvulkan-dev mesa-vulkan-drivers vulkan-tools vulkan-validationlayers \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev \
    libwayland-dev libwayland-bin wayland-protocols libxkbcommon-dev libdecor-0-dev libegl-dev libgl-dev \
    libasound2-dev libpulse-dev libpipewire-0.3-dev libudev-dev libdbus-1-dev \
 && rm -rf /var/lib/apt/lists/*

# Bring-up: every thread's stack of a stalled run (tools/stacks_rottr.sh).
RUN apt-get update && apt-get install -y --no-install-recommends gdb && rm -rf /var/lib/apt/lists/*
RUN apt-get update && apt-get install -y --no-install-recommends glslc && rm -rf /var/lib/apt/lists/*
