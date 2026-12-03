# Rembgcpp Makefile
# Supports multiple build targets and linking modes.
# NOTE: `bg-remover` was renamed `Rembgcpp`. On Windows use build-windows.bat
# or the CMakeLists.txt instead of GNU make. See README-WINDOWS.md.

CXX = g++
CXXFLAGS = -std=c++17 -O3 -Wall
OPENCV_FLAGS = `pkg-config --cflags --libs opencv4`
BINARY = Rembgcpp
SOURCE = src/rembg.cpp

# Default target
TARGET ?= local
LINK_MODE ?= dynamic
ML ?= 0

# ML support (optional)
ifeq ($(ML),1)
    CXXFLAGS += -DWITH_ML
    # Try pkg-config first, fallback to homebrew paths on macOS
    ML_PKG_CONFIG := $(shell pkg-config --exists onnxruntime 2>/dev/null && echo "yes")
    ifeq ($(ML_PKG_CONFIG),yes)
        ML_INCLUDE = $(shell pkg-config --cflags onnxruntime)
        ML_LIB = $(shell pkg-config --libs onnxruntime)
    else
        # Fallback to macOS Homebrew paths (use brew --prefix for dynamic path)
        ONNX_PREFIX := $(shell brew --prefix onnxruntime 2>/dev/null)
        ifneq ($(ONNX_PREFIX),)
            ML_INCLUDE = -I$(ONNX_PREFIX)/include
            ML_LIB = -L$(ONNX_PREFIX)/lib -lonnxruntime
        endif
    endif
endif

# Platform-specific configurations
ifeq ($(TARGET),ubuntu)
    # Ubuntu build (glibc)
    DOCKERFILE = Dockerfile.ubuntu
    OUTPUT = Rembgcpp-ubuntu-x86_64
endif

ifeq ($(TARGET),linux-arm64)
    # Linux ARM64 build (glibc)
    DOCKERFILE = Dockerfile.ubuntu-arm64
    OUTPUT = Rembgcpp-linux-arm64
endif

ifeq ($(TARGET),macos)
    # macOS build (universal binary)
    CXXFLAGS += -arch arm64 -arch x86_64
    OUTPUT = Rembgcpp-macos-universal
endif

ifeq ($(TARGET),local)
    OUTPUT = $(BINARY)
endif

# Linking mode
ifeq ($(LINK_MODE),static)
    LDFLAGS += -static
endif

# Default build (local)
all: $(OUTPUT)

$(OUTPUT): $(SOURCE)
	$(CXX) $(CXXFLAGS) $(ML_INCLUDE) $(SOURCE) -o $(OUTPUT) $(OPENCV_FLAGS) $(ML_LIB) $(LDFLAGS)
	strip $(OUTPUT)

# Docker build targets
build-docker-ubuntu:
	docker build -f Dockerfile.ubuntu -t Rembgcpp-ubuntu .
	docker create --name Rembgcpp-extract Rembgcpp-ubuntu
	docker cp Rembgcpp-extract:/app/$(BINARY) ./Rembgcpp-ubuntu-x86_64
	docker rm Rembgcpp-extract
	@echo "Built: Rembgcpp-ubuntu-x86_64"

build-docker-linux-arm64:
	docker build --platform linux/arm64 -f Dockerfile.ubuntu-arm64 -t Rembgcpp-linux-arm64 .
	docker create --name Rembgcpp-arm64-extract Rembgcpp-linux-arm64
	docker cp Rembgcpp-arm64-extract:/app/$(BINARY) ./Rembgcpp-linux-arm64
	docker cp Rembgcpp-arm64-extract:/app/lib ./lib
	docker rm Rembgcpp-arm64-extract
	@echo "Built: Rembgcpp-linux-arm64"

# Windows (MSVC) - delegates to the Windows batch script
windows:
	cmd /c build-windows.bat

# Convenience targets
ubuntu: TARGET = ubuntu
ubuntu: DOCKERFILE = Dockerfile.ubuntu
ubuntu: build-docker-ubuntu

linux-arm64: TARGET = linux-arm64
linux-arm64: DOCKERFILE = Dockerfile.ubuntu-arm64
linux-arm64: build-docker-linux-arm64

# Clean
clean:
	rm -f $(BINARY) $(BINARY).exe Rembgcpp-*

.PHONY: all clean windows ubuntu linux-arm64 build-docker-ubuntu build-docker-linux-arm64
