# ===================== 编译器与标准 =====================
CXX := g++
CXXFLAGS := -std=c++17 -Wall -g -O2

# ===================== 路径配置（完全适配你的项目结构） =====================
# 头文件路径：SDK核心头文件 + 第三方库 + 服务器头文件
INCLUDES := -I./sdk/include \
            -I./sdk/include/core \
            -I./sdk/include/util \
            -I./sdk/3rdparty/httplib    \
            -I./chat_server \
            -I/usr/include/jsoncpp


# 链接库
LIBS := -ljsoncpp \
        -lspdlog \
        -lfmt \
        -lsqlite3 \
        -pthread \
        -lssl \
        -lcrypto    \
        -lgflags

# 中间文件统一放 build/ 目录，避免和源码混在一起
BUILD_DIR := build
# 最终生成的服务器可执行文件
TARGET := AIChatServer

# 源文件配置
# 1. SDK核心源码
SDK_SRCS := \
    sdk/src/core/ChatSDK.cpp \
    sdk/src/core/LLMManager.cpp \
    sdk/src/model/DeepSeekProvider.cpp \
    sdk/src/model/DoubaoProvider.cpp \
    sdk/src/core/SessionManager.cpp \
    sdk/src/core/DataManager.cpp \
    sdk/src/util/myLog.cpp  \
    sdk/src/model/QwenProvider.cpp    \
    sdk/src/model/KimiProvider.cpp    \
    sdk/src/model/OllamaProvider.cpp

# 2. 服务器源码
SERVER_SRCS := \
    chat_server/ChatServer.cpp \
    chat_server/main.cpp

# 合并所有源文件，生成对应的 .o 文件路径（都放到 build/ 下）
ALL_SRCS := $(SDK_SRCS) $(SERVER_SRCS)
OBJS := $(patsubst %.cpp, $(BUILD_DIR)/%.o, $(ALL_SRCS))

#编译规则
.PHONY: all clean run

# 默认目标：编译服务器
all: $(TARGET)

# 链接生成可执行文件
$(TARGET): $(OBJS)
	@echo "========================================"
	@echo "正在链接服务器可执行文件..."
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LIBS)
	@echo "✅ 编译成功！运行方式: ./$(TARGET)"
	@echo "========================================"

# 编译规则：每个 .cpp 生成到 build/ 下的 .o
# 自动创建 build/sdk/ 和 build/chat_server/ 子目录，避免文件混乱
$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# 快捷运行：编译后直接启动服务器
run: $(TARGET)
	@echo "🚀 启动服务器..."
	@./$(TARGET)

# 清理规则：只删除 build/ 目录、可执行文件和临时日志/数据库
clean:
	@echo "正在清理..."
	rm -rf $(BUILD_DIR) $(TARGET)
	rm -f chatDB.db *.log chat_server/*.log
	@echo "✅ 清理完成"
