#pragma once
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <functional>
#include <optional>
#include "LLMManager.h"
#include "SessionManager.h"
#include "common.h"
#include "../include/util/myLog.h"

namespace ai_chat_sdk {

class ChatSDK {
public:
    // 构造与析构
    ChatSDK();
    ~ChatSDK() = default;
    ChatSDK(const ChatSDK&) = delete;
    ChatSDK& operator=(const ChatSDK&) = delete;
    ChatSDK(ChatSDK&&) = delete;
    ChatSDK& operator=(ChatSDK&&) = delete;

    // 核心初始化
    // 初始化所有模型（唯一入口）
    bool InitModels(const std::vector<std::shared_ptr<Config>>& configs);
    // 检查SDK是否已初始化
    bool IsInitialized() const;

    // 会话管理
    // 创建新会话，返回会话ID
    std::string CreateSession(const std::string& modelName);
    // 获取指定会话
    std::shared_ptr<Session> GetSession(const std::string& sessionId);
    // 获取所有会话ID列表
    std::vector<std::string> GetSessionLists() const;
    // 删除指定会话
    bool DeleteSession(const std::string& sessionId);

    // 模型查询
    // 获取已初始化的可用模型列表
    std::vector<ModelInfo> GetAvailableModels() const;

    // 全量返回（自动支持：单模态 + 多模态）
    std::string SendMessage(const std::string& sessionId, const Message& message);
    // 流式返回（自动支持：单模态 + 多模态）
    std::string SendMessageStream(
        const std::string& sessionId,
        const Message& message,
        const std::function<void(const std::string&, bool)>& callback
    );

private:
    // 注册所有内置模型提供者
    void RegisterBuiltinProviders();

    // 内部抽离辅助函数
    // 统一初始化单个模型（Ollama/云端模型通用）
    bool InitSingleModel(const std::string& modelKey, 
                         const std::map<std::string, std::string>& params,
                         const std::shared_ptr<Config>& config);

    // 消息上下文结构体（用于 SendMessage 前置流程）
    struct MessageContext {
        std::shared_ptr<Session> session;
        std::vector<Message> history;
        std::map<std::string, std::string> params;
    };
    // 统一准备消息发送上下文（获取会话/保存消息/获取历史/构建参数）
    std::optional<MessageContext> PrepareMessageContext(const std::string& sessionId, const Message& message);

    // 原有内部辅助函数
    // 构建请求参数（通用）
    std::map<std::string, std::string> BuildParams(const std::string& modelName) const;

    // 内部状态与管理器
    bool m_initialized = false;                  // SDK 是否已初始化
    LLMManager m_llmManager;                     // 模型管理器
    SessionManager m_sessionManager;             // 会话管理器
    std::unordered_map<std::string, std::shared_ptr<Config>> m_modelConfigs; // 模型配置缓存

    // 内部工具函数：检查初始化状态
    inline bool CheckInitialized() const {
        if (!m_initialized) {
            LOG_ERR("操作失败: SDK 未初始化，请先调用 InitModels()");
            return false;
        }
        return true;
    }
};

}