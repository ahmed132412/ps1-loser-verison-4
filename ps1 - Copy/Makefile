CXX = g++
CXXFLAGS = -Iheaders -std=c++17 -O2 -IC:/msys64/mingw64/include/SDL2 -Wall -g
LDFLAGS = -Wl,-subsystem,console -LC:/msys64/mingw64/lib -lmingw32 -lSDL2main -lSDL2

SRC = cpu.cpp memory.cpp dma.cpp dma_channels.cpp gpu.cpp
OBJ = $(SRC:.cpp=.o)

all: run

test.exe: $(OBJ)
	$(CXX) $(CXXFLAGS) $(OBJ) -o $@ $(LDFLAGS)

run: test.exe
	test.exe

clean:
	rm -f *.o *.exe
