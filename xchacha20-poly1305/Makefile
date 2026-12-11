SHELL := /bin/bash
UNAME_S := $(shell uname -s)

.PHONY: all clean mrproper libsodium
.DEFAULT_GOAL := all

# Platform-specific settings
ifeq ($(UNAME_S),Darwin)
    CXXFLAGS := -O2 -g -std=c++23
    LDFLAGS := opt/lib/libsodium.a
    STATIC_LINK :=
else
    CXXFLAGS := -O2 -g -std=c++23
    # On Linux, use the full path to the static library like on macOS
    LDFLAGS := opt/lib/libsodium.a -lpthread
    STATIC_LINK := -static
endif

all: libsodium xchacha20-poly1305

libsodium:
	if [ ! -f libsodium-1.0.22.tar.gz ]; then \
	  echo "Downloading libsodium-1.0.22" && \
	  curl -O https://download.libsodium.org/libsodium/releases/libsodium-1.0.22.tar.gz; \
	fi
	if [ ! -d libsodium-1.0.22 ]; then  \
	  echo "Extracting libsodium" && \
	  tar -xf libsodium-1.0.22.tar.gz; \
	fi
	OPT_DIR=$$(pwd)/opt && \
	if [ ! -f $$OPT_DIR/lib/libsodium.a ]; then \
	  echo "Building libsodium" && \
	  cd libsodium-1.0.22 && \
	  ./configure --prefix=$$OPT_DIR --enable-static --disable-shared --disable-pie && \
	  make -j && make install; \
	fi

main.o: main.cpp fd.hpp mmap.hpp rm.hpp stat.hpp
	$(CXX) $(CXXFLAGS) -c $< -Iopt/include

xchacha20-poly1305: main.o libsodium
	$(CXX) $(CXXFLAGS) -o $@ $< $(STATIC_LINK) $(LDFLAGS)

# Check binary dependencies
check-deps: xchacha20-poly1305
ifeq ($(UNAME_S),Darwin)
	@echo "=== macOS Binary Dependencies ==="
	@otool -L xchacha20-poly1305
else
	@echo "=== Linux Binary Dependencies ==="
	@ldd xchacha20-poly1305 || echo "Static binary (no dynamic dependencies)"
endif

clean:
	rm -vf xchacha20-poly1305 *.o

mrproper: clean
	rm -vrf libsodium-1.0.22* opt

