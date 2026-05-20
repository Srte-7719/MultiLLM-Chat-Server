#pragma once
#include <httplib.h>
#include <memory>
#include <atomic>
#include <string>
#include <vector>
#include "../sdk/include/core/ChatSDK.h"
#include <jsoncpp/json/json.h>

namespace ai_chat_server {

    //  定义单个云端模型的完整配置
    struct CloudModelConfig {
        std::string modelName;      // 模型内部名称
        std::string apiKey;         // API 密钥
        std::string endpoint;       // API 地址
        double temperature = 0.7;   // 温度参数
        int maxTokens = 2048;       // 最大生成长度
    };

    // 定义本地 Ollama 配置
    struct OllamaModelConfig {
        std::string modelName;
        std::string modelDesc;
        std::string endpoint;
        double temperature = 0.7;
        int maxTokens = 4096;
    };

    // 服务器总配置
    struct ServerConfig {
        std::string host = "0.0.0.0";
        int port = 8080;
        std::string logLevel = "INFO";
        std::string wwwRoot = "./www";
        // 改为列表存储，支持多模型
        std::vector<CloudModelConfig> cloudModels;
        // 本地模型配置
        OllamaModelConfig ollamaModel;
    };

    class ChatServer {
    public:
        ChatServer(const ServerConfig& config);
        ~ChatServer() = default;

        // 禁止拷贝、禁止移动
        ChatServer(const ChatServer&) = delete;
        ChatServer& operator=(const ChatServer&) = delete;
        ChatServer(ChatServer&&) = delete;
        ChatServer& operator=(ChatServer&&) = delete;

        bool Start();
        void Stop();
        bool IsRunning() const;

    private:
        // 路由与CORS设置
        void SetupRoutes();
        void SetupCORS(httplib::Response& resp);

        // 辅助工具函数
        std::string BuildJsonResponse(bool success, const std::string& message, const Json::Value& data = Json::Value::null);
        bool ParseRequestBody(const httplib::Request &req, Json::Value &reqJson);

        void HandleGetModels(const httplib::Request& req, httplib::Response& resp);
        void HandleCreateSession(const httplib::Request& req, httplib::Response& resp);
        void HandleGetSessions(const httplib::Request& req, httplib::Response& resp);
        void HandleDeleteSession(const httplib::Request& req, httplib::Response& resp);
        void HandleGetSessionHistory(const httplib::Request& req, httplib::Response& resp);
        void HandleSendMessage(const httplib::Request& req, httplib::Response& resp);
        void HandleSendMessageStream(const httplib::Request& req, httplib::Response& resp);

        // 成员变量
        ServerConfig m_config;
        std::unique_ptr<httplib::Server> m_httpServer;
        std::shared_ptr<ai_chat_sdk::ChatSDK> m_chatSDK;
        std::atomic<bool> m_isRunning{false};
    };
}
