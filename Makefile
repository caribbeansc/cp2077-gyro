# Compila version.dll (el mod) con mingw-w64 desde Linux.
CXX = x86_64-w64-mingw32-g++
CC = x86_64-w64-mingw32-gcc
CXXFLAGS = -O2 -std=c++20 -Wall -Wextra -Wno-unused-parameter -Wno-cast-function-type -Ithird_party/minhook/include
CFLAGS = -O2 -Ithird_party/minhook/include
LDFLAGS = -shared -static -lole32 -lshell32 -luuid -static-libgcc -static-libstdc++ -Wl,--enable-stdcall-fixup -s

SRC = src/main.cpp src/proxy.cpp src/log.cpp src/steam_gyro.cpp src/gyro_math.cpp src/direcciones.cpp src/entrada.cpp src/ajustes.cpp src/menu.cpp src/camara.cpp src/pizarra.cpp src/giro.cpp
MINHOOK = third_party/minhook/src/buffer.c third_party/minhook/src/hook.c third_party/minhook/src/trampoline.c third_party/minhook/src/hde/hde64.c

build/version.dll: $(SRC) src/proxy_stubs.S src/version.def $(wildcard src/*.h)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ $(SRC) src/proxy_stubs.S $(MINHOOK) src/version.def $(LDFLAGS)

clean:
	rm -rf build
