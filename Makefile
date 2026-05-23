CXX = g++
CXXFLAGS = -std=c++11 -O2 -Wall -Wextra -pthread -I./include
LDFLAGS = -pthread

# Debug 模式（带符号表，无优化，方便 GDB/Valgrind 定位）
DEBUG_FLAGS = -g -O0 -DDEBUG

SRC_DIR = src
INC_DIR = include
TEST_DIR = tests
BUILD_DIR = build

# 框架核心源文件（不含 main）
SOURCES = $(wildcard $(SRC_DIR)/*.cpp)
OBJECTS = $(patsubst $(SRC_DIR)/%.cpp,$(BUILD_DIR)/%.o,$(SOURCES))

# 测试可执行文件
TEST_SOURCES = $(wildcard $(TEST_DIR)/test_*.cpp)
TEST_BINS = $(patsubst $(TEST_DIR)/%.cpp,$(BUILD_DIR)/%,$(TEST_SOURCES))

.PHONY: all clean test benchmark valgrind debug dirs

# 默认目标：编译主程序
all: dirs $(BUILD_DIR)/edge-runtime

# 创建 build 目录
dirs:
	@mkdir -p $(BUILD_DIR)

# 主程序
$(BUILD_DIR)/edge-runtime: $(OBJECTS) $(BUILD_DIR)/main.o
	$(CXX) $^ -o $@ $(LDFLAGS)

# 编译 main.cpp
$(BUILD_DIR)/main.o: main.cpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 编译 src/ 下的 .cpp
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp include/%.hpp | dirs
	$(CXX) $(CXXFLAGS) -c $< -o $@

# 编译并运行所有测试
test: dirs $(TEST_BINS)
	@echo "=== Running all tests ==="
	@for t in $(TEST_BINS); do \
		echo ">>> Running $$t"; \
		$$t || exit 1; \
	done
	@echo "=== All tests passed ==="

# 单个测试的编译规则
$(BUILD_DIR)/test_%: $(TEST_DIR)/test_%.cpp $(OBJECTS)
	$(CXX) $(CXXFLAGS) $< $(OBJECTS) -o $@ $(LDFLAGS)

# 压测程序
benchmark: dirs $(BUILD_DIR)/benchmark
	@echo "=== Running benchmark ==="
	$(BUILD_DIR)/benchmark

$(BUILD_DIR)/benchmark: $(TEST_DIR)/benchmark.cpp $(OBJECTS)
	$(CXX) $(CXXFLAGS) $< $(OBJECTS) -o $@ $(LDFLAGS)

# Debug 模式编译（用于 Valgrind 深度检测）
debug: CXXFLAGS += $(DEBUG_FLAGS)
debug: all test

# Valgrind 内存检测（自动跑所有测试）
valgrind: debug
	@echo "=== Running Valgrind on all tests ==="
	@for t in $(TEST_BINS); do \
		echo ">>> Valgrind on $$t"; \
		valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 $$t || exit 1; \
	done
	@echo "=== Valgrind passed: zero leaks ==="

clean:
	rm -rf $(BUILD_DIR)
