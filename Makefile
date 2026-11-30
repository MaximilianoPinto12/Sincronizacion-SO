CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread
SRCS      = src/rw.cpp src/monitor_rw.cpp src/control_atomico_rw.cpp src/verificador.cpp

all: rw

rw: $(wildcard src/*.cpp src/*.hpp)
	$(CXX) $(CXXFLAGS) $(SRCS) -o rw

# Apoyo para buscar carreras de datos (no prueba correccion)
tsan: $(wildcard src/*.cpp src/*.hpp)
	$(CXX) -std=c++17 -O1 -g -Wall -Wextra -pthread -fsanitize=thread $(SRCS) -o rw_tsan

clean:
	rm -f rw rw_tsan rw_stub

.PHONY: all tsan stub clean