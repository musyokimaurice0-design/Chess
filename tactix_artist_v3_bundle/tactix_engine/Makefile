CXX := g++
CXXFLAGS := -std=c++17 -O3 -march=native -Wall -Wextra -Wno-unused-parameter -Isrc
LDFLAGS := -pthread

ENGINE_SRCS := src/bitboard.cpp \
               src/zobrist.cpp \
               src/board.cpp \
               src/movegen.cpp \
               src/personality.cpp \
               src/endgame.cpp \
               src/evaluate.cpp \
               src/transposition.cpp \
               src/tactical.cpp \
               src/sacrifice.cpp \
               src/search.cpp \
               src/weights.cpp \
               src/nnue.cpp \
               src/intelligence.cpp \
               src/uci.cpp

ENGINE_OBJS := $(ENGINE_SRCS:.cpp=.o)

TEST_SRCS := tests/perft_tests.cpp \
             tests/evaluation_tests.cpp \
             tests/sacrifice_tests.cpp \
             tests/tactical_tests.cpp \
             tests/uci_tests.cpp \
             tests/intelligence_tests.cpp \
             tests/artist_tests.cpp \
             tests/test_runner.cpp

all: tactix tactix_tests

tactix: $(ENGINE_OBJS) src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

tactix_tests: $(ENGINE_OBJS) $(TEST_SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: tactix_tests
	./tactix_tests

bench: tactix
	./tactix bench

clean:
	rm -f src/*.o tactix tactix_tests

.PHONY: all test bench clean
