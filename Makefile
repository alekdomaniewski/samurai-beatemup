CXXFLAGS ?= -O2
CXXFLAGS += -Wall -Wextra
SDL_CFLAGS := $(shell sdl2-config --cflags)
SDL_LIBS := $(shell sdl2-config --libs)

samurai: main.cpp
	$(CXX) $(CXXFLAGS) $(SDL_CFLAGS) main.cpp -o samurai $(SDL_LIBS)

run: samurai
	./samurai

# Build with memory and undefined behaviour checks (run "make clean" before a normal build)
debug:
	$(CXX) $(CXXFLAGS) -O0 -g -fsanitize=address,undefined $(SDL_CFLAGS) main.cpp -o samurai $(SDL_LIBS)

clean:
	rm -rf samurai *.o *.dSYM

.PHONY: run debug clean
