CXX := g++
CXXFLAGS := -std=c++17 -Wall -g
# 头文件路径
INCLUDES := -I./include \
            -I./3rdparty \
            -I/usr/include/jsoncpp

# 依赖库（HTTPS + JSON + 日志 + 线程）
LIBS := -ljsoncpp -lspdlog -lfmt -pthread -lssl -lcrypto

# 核心源码
SRCS := src/util/myLog.cpp \
        src/model/DeepSeekProvider.cpp

# 测试源码
TEST_SRC := test/DeepSeekProviderTest.cpp

# 目标文件
OBJS := $(SRCS:.cpp=.o)
TEST_OBJ := $(TEST_SRC:.cpp=.o)
TARGET := test_deepseek

.PHONY: all clean run

all: $(TARGET)

# 链接可执行文件
$(TARGET): $(OBJS) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LIBS)
	@echo "✅ 编译成功！运行: ./test_deepseek"

# 编译cpp文件
%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 运行测试
run: $(TARGET)
	./$(TARGET)

# 清理
clean:
	rm -f $(OBJS) $(TEST_OBJ) $(TARGET) *.log
