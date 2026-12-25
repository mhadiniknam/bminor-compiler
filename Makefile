CXX      := clang++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Iinclude -O2

CORE_SRCS := src/token.cpp src/lexer.cpp src/ast.cpp src/parser.cpp src/symbol_table.cpp src/semantic_analyzer.cpp src/intellisense.cpp src/highlighter.cpp
CORE_OBJS := $(CORE_SRCS:.cpp=.o)

all: bminor_ide bminor_tests

bminor_ide: $(CORE_OBJS) src/main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

bminor_tests: $(CORE_OBJS) tests/test_main.o
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

test: bminor_tests
	./bminor_tests

clean:
	rm -f $(CORE_OBJS) src/main.o tests/test_main.o bminor_ide bminor_tests

.PHONY: all test clean
