#pragma once
#include <string>
#include <vector>
#include <ctime>
namespace ai_chat_sdk {
    // 多模态内容项
    struct ContentItem {
        std::string type;    // 文本图片URL
        std::string text;    // 文本内容
        std::string image_url; // 图片URL
    };

    //单条对话消息（支持多模态）
    struct Message {
        std::string messageId;
        std::vector<ContentItem> contents; // 多模态内容列表（可以同时包含文本和图片）
        std::time_t timeStamp;
        std::string role;


        Message(const std::string& role, const std::string& text)
            : role(role) {
            ContentItem item;
            item.type = "input_text";
            item.text = text;
            contents.push_back(item);
            timeStamp = std::time(nullptr);
        }

        // 多模态构造函数（用于发送图片+文本）
        Message(const std::string& role, const std::vector<ContentItem>& contents)
            : contents(contents),role(role){
            timeStamp = std::time(nullptr);
        }

        Message() = default;
    };

    struct Config{
        std::string modelName;
        double temperature = 0.7;
        int maxTokens = 2048;
        virtual ~Config() = default;
    };
    //云端大模型
    struct APIConfig : public Config{
        std::string apiKey;
        std::string endpoint;
    };
    //  本地
    struct OllamaConfig : public Config {
        std::string endpoint;
    };
    struct ModelInfo{
        std::string modelId;
        std::string modelName;
        std::string modelDescription;
        std::string provider;
        std::string endpoint;
        bool isAvailable = true;

        ModelInfo(const std::string& modelName = "", const std::string& modelDesc = "",
                const std::string& provider = "", const std::string& endpoint = "")
        : modelName(modelName), modelDescription(modelDesc), provider(provider), endpoint(endpoint) {}
    };

    struct Session{
        std::string sessionId;
        std::string modelName;
        std::vector<Message> messages;
        std::time_t createTime;
        std::time_t lastUpdateTime;

        Session(const std::string& modelName = "") : modelName(modelName) {}
    };
}
