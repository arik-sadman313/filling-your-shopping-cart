CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude
BUILD    := build

CORE_SRCS := src/dataset.cpp src/greedy_solver.cpp src/dp_solver.cpp \
             src/bnb_solver.cpp src/graph_solver.cpp src/benchmark.cpp
CORE_OBJS := $(patsubst src/%.cpp,$(BUILD)/%.o,$(CORE_SRCS))

APP_BIN  := $(BUILD)/shopping_cart
TEST_BIN := $(BUILD)/test_suite

.PHONY: all test benchmark run clean

all: $(APP_BIN) $(TEST_BIN)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(APP_BIN): src/main.cpp $(CORE_OBJS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(TEST_BIN): tests/test_suite.cpp $(CORE_OBJS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $^ -o $@

test: $(TEST_BIN)
	./$(TEST_BIN)

benchmark: $(APP_BIN)
	./$(APP_BIN) --benchmark

run: $(APP_BIN)
	./$(APP_BIN)

clean:
	rm -rf $(BUILD)
