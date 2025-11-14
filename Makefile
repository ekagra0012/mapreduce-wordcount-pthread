CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -pthread
SRC = src/main.cpp
TARGET = wordcount

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC)

clean:
	rm -f $(TARGET)

.PHONY: all clean