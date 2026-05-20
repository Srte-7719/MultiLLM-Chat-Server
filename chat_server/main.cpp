#include "ChatServer.h"
#include "../include/util/myLog.h"
#include <gflags/gflags.h>
#include <iostream>
#include <csignal>
#include <filesystem>
#include <thread>

namespace fs = std::filesystem;
DEFINE_string(host, "0.0.0.0", "服务器绑定地址");
DEFINE_int32(port, 8080, "服务器绑定端口");
DEFINE_string(www_root, "./www", "静态文件根目录");
std::unique_ptr<ai_chat_server::ChatServer> g_server;
std::atomic<bool> g_running{true};

void SignalHandler(int signal) {
    LOG_WARN("收到信号: {}, 正在停止...", signal);
    g_running.store(false);
    if (g_server) g_server->Stop();
}

int main(int argc, char** argv) {
    try {
        gflags::ParseCommandLineFlags(&argc, &argv, true);
        ai_chat_server::ServerConfig config;
        config.host = FLAGS_host;
        config.port = FLAGS_port;
        config.logLevel = "INFO";
        config.wwwRoot = FLAGS_www_root;
        // 1. 配置豆包 (Doubao)
        {
            ai_chat_server::CloudModelConfig model;
            model.modelName = "doubao";
            model.apiKey = "ark-c91e869c-0de0-41c4-b33c-c524ea546b2f-48bbb";
            model.endpoint = "https://ark.cn-beijing.volces.com";
            model.temperature = 0.7;
            model.maxTokens = 2048;
            config.cloudModels.push_back(model);
            std::cout << "[配置] 已加载: 豆包" << std::endl;
        }

        // 2. 配置 DeepSeek
        {
            ai_chat_server::CloudModelConfig model;
            model.modelName = "deepseek-v4-flash";
            model.apiKey = "sk-cdcc224ca18746b28ce33daf5166a4ba";
            model.endpoint = "https://api.deepseek.com";
            model.temperature = 0.7;
            model.maxTokens = 2048;
            config.cloudModels.push_back(model);
            std::cout << "[配置] 已加载: DeepSeek" << std::endl;
        }

        // 3. 配置千问 (Qwen)
        {
            ai_chat_server::CloudModelConfig model;
            model.modelName = "qwen";
            model.apiKey = "sk-987bf0c00361439cbd74295884efdb6a";
            model.endpoint = "https://dashscope.aliyuncs.com/compatible-mode/v1";
            model.temperature = 0.7;
            model.maxTokens = 2048;
            config.cloudModels.push_back(model);
            std::cout << "[配置] 已加载: 千问" << std::endl;
        }

        // 4. 配置 Kimi (Moonshot)
        {
            ai_chat_server::CloudModelConfig model;
            model.modelName = "kimi";
            model.apiKey = "sk-shJ89P3YufKkhVWxO81KnhvpomLWCINLnxEoBJHGY3W6hq5V";
            model.endpoint = "https://api.moonshot.cn/v1";
            model.temperature = 0.7;
            model.maxTokens = 2048;
            config.cloudModels.push_back(model);
            std::cout << "[配置] 已加载: Kimi" << std::endl;
        }

        // 5. 配置 Ollama (本地模型)
        // 注意：请确保本地已启动 Ollama 并拉取 deepseek-r1:7b 模型
        config.ollamaModel.modelName = "deepseek-r1:7b";
        config.ollamaModel.modelDesc = "本地DeepSeek模型";
        config.ollamaModel.endpoint = "http://127.0.0.1:11434";
        config.ollamaModel.temperature = 0.7;
        config.ollamaModel.maxTokens = 4096;
        std::cout << "[配置] 已加载: Ollama 本地模型" << std::endl;

        myLog::logger::InitLogger("ChatServer", "./logs/chat_server.log", spdlog::level::info);
        std::signal(SIGINT, SignalHandler);
        g_server = std::make_unique<ai_chat_server::ChatServer>(config);
        if (!g_server->Start()) {
            LOG_ERR("服务器启动失败！");
            return 1;
        }
        LOG_INFO("服务器启动成功！访问 http://localhost:{}", config.port);
        while (g_server->IsRunning() && g_running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        LOG_INFO("服务器已停止。");
        return 0;
    } catch (const std::exception& e) {
        LOG_ERR("程序异常：{}", e.what());
        return 1;
    }
}
