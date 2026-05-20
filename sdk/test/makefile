# ===================== 编译器与标准 =====================
CXX := g++
CXXFLAGS := -std=c++17 -Wall -g -O2

# ===================== 路径配置（适配 sdk/ 目录） =====================
INCLUDES := -I./include \
            -I./include/util \
            -I./3rdparty \
            -I/usr/include/jsoncpp

# 链接库（HTTPS/JSON/日志/数据库/线程）
LIBS := -ljsoncpp \
        -lspdlog \
        -lfmt \
        -pthread \
        -lssl \
        -lcrypto \
        -lsqlite3

# 编译目录 & 输出程序
BUILD_DIR := build
TARGET := chat_sdk

# ===================== 源文件配置 =====================
SDK_SRCS := \
    src/core/ChatSDK.cpp \
    src/core/LLMManager.cpp \
    src/model/DeepSeekProvider.cpp \
    src/model/DoubaoProvider.cpp \
    src/core/SessionManager.cpp \
    src/core/DataManager.cpp \
    src/util/myLog.cpp  \
    src/model/QwenProvider.cpp    \
    src/model/KimiProvider.cpp    \
    src/model/OllamaProvider.cpp

TEST_SRCS := test/test_sdk.cpp

# 自动生成 .o 目标文件
ALL_SRCS := $(SDK_SRCS) $(TEST_SRCS)
OBJS := $(patsubst %.cpp, $(BUILD_DIR)/%.o, $(ALL_SRCS))

# ===================== 编译规则 =====================
.PHONY: all clean run

# 编译全部
all: $(TARGET)

# 链接生成可执行文件【注意：下行命令必须用 TAB 缩进！】
$(TARGET): $(OBJS)
	@echo "========================================"
	@echo "正在链接 SDK 测试程序..."
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LIBS)
	@echo "✅ 编译成功！运行方式: ./$(TARGET)"
	@echo "========================================"

# 自动编译 cpp 文件【注意：下行命令必须用 TAB 缩进！】
$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 编译并运行
run: $(TARGET)
	@echo "🚀 启动 SDK 测试程序..."
	@./$(TARGET)

# 清理编译文件
clean:
	@echo "正在清理..."
	rm -rf $(BUILD_DIR) $(TARGET)
	rm -f *.log
	@echo "✅ 清理完成"
