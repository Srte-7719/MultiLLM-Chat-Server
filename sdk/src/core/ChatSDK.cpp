#include "../include/core/ChatSDK.h"
#include "../include/model/DeepSeekProvider.h"
#include "../include/model/DoubaoProvider.h"
#include "../include/util/myLog.h"
#include "../include/model/QwenProvider.h"
#include "../include/model/KimiProvider.h"
#include "../include/model/OllamaProvider.h"
#include "../include/core/common.h"
#include <memory>
#include <functional>
#include <vector>
#include <string>

namespace ai_chat_sdk {

// 构造函数
ChatSDK::ChatSDK() : m_initialized(false) {
    LOG_INFO("ChatSDK 实例创建成功");
}

// 初始化所有模型
bool ChatSDK::InitModels(const std::vector<std::shared_ptr<Config>>& configs) {
    LOG_INFO("ChatSDK 开始初始化");

    // 1. 注册所有内置大模型
    RegisterBuiltinProviders();

    // 2. 遍历配置，逐个初始化
    for (const auto& config : configs) {
        // 2.1 Ollama 本地模型特殊处理
        if (auto ollama_config =
                std::dynamic_pointer_cast<OllamaConfig>(config)) {
          std::map<std::string, std::string> params;
          params["endpoint"] = ollama_config->endpoint;
          // 【关键修复】确保 model 字段传进去了
          params["model"] = ollama_config->modelName;

          // 【添加日志】打印一下看看接收到的名字对不对
          LOG_INFO("准备初始化 Ollama，配置模型名: {}",
                   ollama_config->modelName);

          // 统一调用初始化函数
          if (!InitSingleModel("ollama", params, ollama_config)) {
            LOG_ERR("Ollama 模型初始化失败！");
            return false;
          }
          LOG_INFO("Ollama 初始化成功，本地模型：{}", ollama_config->modelName);
          continue;
        }

        // 2.2 通用云端模型处理（千问/Kimi/豆包/DeepSeek）
        if (auto api_config = std::dynamic_pointer_cast<APIConfig>(config)) {
            std::map<std::string, std::string> params;

            // 构建参数
            params["api_key"] = api_config->apiKey;
            if (!api_config->endpoint.empty()) {
                params["endpoint"] = api_config->endpoint;
            }
            params["temperature"] = std::to_string(api_config->temperature);
            params["max_tokens"] = std::to_string(api_config->maxTokens);

            // 统一调用初始化函数
            if (!InitSingleModel(api_config->modelName, params, api_config)) {
                LOG_ERR("云端模型 {} 初始化失败！", api_config->modelName);
                return false;
            }
            LOG_INFO("云端模型 {} 初始化成功", api_config->modelName);
        }
    }

    m_initialized = true;
    LOG_INFO("ChatSDK 初始化完成");
    return true;
}

// 统一初始化单个模型
bool ChatSDK::InitSingleModel(const std::string& modelKey,
                               const std::map<std::string, std::string>& params,
                               const std::shared_ptr<Config>& config) {
    // 调用 LLMManager 初始化模型
    if (!m_llmManager.InitModel(modelKey, params)) {
        return false;
    }
    // 保存配置
    m_modelConfigs[modelKey] = config;
    return true;
}

// 检查是否已初始化
bool ChatSDK::IsInitialized() const {
    return m_initialized;
}

// 模型注册逻辑
// 注册所有内置模型提供者
void ChatSDK::RegisterBuiltinProviders() {
    LOG_INFO("正在注册内置模型");

    // 定义工厂函数类型
    using ProviderFactory = std::function<std::unique_ptr<LLMProvider>()>;

    // 内置模型配置结构
    struct BuiltinProvider {
        std::string modelName;
        ProviderFactory factory;
    };

    // 工厂模式
    static const std::vector<BuiltinProvider> builtin_list = {
        {"deepseek-v4-flash", []() { return std::make_unique<DeepSeekProvider>(); }},
        {"doubao",        []() { return std::make_unique<DoubaoProvider>(); }},
        {"qwen",          []() { return std::make_unique<QwenProvider>(); }},
        {"kimi",          []() { return std::make_unique<KimiProvider>(); }},
        {"ollama",        []() { return std::make_unique<OllamaProvider>(); }}
    };

    // 遍历注册
    for (const auto& item : builtin_list) {
        auto provider = item.factory();
        m_llmManager.RegisterProvider(item.modelName, std::move(provider));
        LOG_INFO("  - 注册成功: {}", item.modelName);
    }
}

// 会话管理逻辑
// 会话管理：创建会话
std::string ChatSDK::CreateSession(const std::string& modelName) {
    if (!CheckInitialized()) return "";

    std::string internalName = modelName;

    // 如果直接用传入的名称找不到，尝试通过显示名查找内部注册名
    if (!m_llmManager.IsModelAvailable(internalName)) {
        internalName = m_llmManager.GetInternalModelName(modelName);
    }

    if (internalName.empty() || !m_llmManager.IsModelAvailable(internalName)) {
        LOG_ERR("CreateSession 失败：模型 {} 不可用或未初始化", modelName);
        return "";
    }

    std::string sessionId = m_sessionManager.CreateSession(internalName);
    if (sessionId.empty()) {
        LOG_ERR("CreateSession 失败:SessionManager 返回空 ID");
        return "";
    }

    LOG_INFO("CreateSession 成功：会话 ID = {}, 绑定模型 = {}",
             sessionId, internalName);
    return sessionId;
}

// 会话管理：获取指定会话
std::shared_ptr<Session> ChatSDK::GetSession(const std::string& sessionId) {
    if (!CheckInitialized()) return nullptr;

    auto session = m_sessionManager.GetSession(sessionId);
    if (!session) {
        LOG_WARN("GetSession:会话 {} 不存在", sessionId);
    }
    return session;
}

// 会话管理：获取会话列表
std::vector<std::string> ChatSDK::GetSessionLists() const {
    if (!CheckInitialized()) return {};
    return m_sessionManager.GetSessionLists();
}

// 会话管理：删除指定会话
bool ChatSDK::DeleteSession(const std::string& sessionId) {
    if (!CheckInitialized()) return false;

    bool success = m_sessionManager.DeleteSession(sessionId);
    if (success) {
        LOG_INFO("DeleteSession 成功：{}", sessionId);
    } else {
        LOG_ERR("DeleteSession 失败：{}", sessionId);
    }
    return success;
}

// 获取可用模型列表
std::vector<ModelInfo> ChatSDK::GetAvailableModels() const {
    if (!CheckInitialized()) return {};
    return m_llmManager.GetAvailableModels();
}


// 内部辅助函数实现
// 构建请求参数（通用）
std::map<std::string, std::string> ChatSDK::BuildParams(const std::string& modelName) const {
    std::map<std::string, std::string> params;
    auto configIt = m_modelConfigs.find(modelName);
    if (configIt != m_modelConfigs.end()) {
        params["temperature"] = std::to_string(configIt->second->temperature);
        params["max_tokens"] = std::to_string(configIt->second->maxTokens);
    } else {
        params["temperature"] = "0.7";
        params["max_tokens"] = "4096";
        LOG_WARN("未找到模型 {} 的配置，使用默认参数", modelName);
    }
    return params;
}

// 统一准备消息发送上下文（抽离函数）
std::optional<ChatSDK::MessageContext> ChatSDK::PrepareMessageContext(
    const std::string& sessionId, const Message& message) {
    MessageContext ctx;

    // 1. 获取会话
    ctx.session = m_sessionManager.GetSession(sessionId);
    if (!ctx.session) {
        LOG_ERR("会话不存在");
        return std::nullopt;
    }

    // 2. 保存用户消息
    if (!m_sessionManager.AddMessage(sessionId, message)) {
        LOG_ERR("保存用户消息失败");
        return std::nullopt;
    }

    // 3. 获取历史消息
    ctx.history = m_sessionManager.GetHistoryMessages(sessionId);

    // 4. 构建参数
    ctx.params = BuildParams(ctx.session->modelName);

    return ctx;
}


// 消息发送逻辑
// 全量返回（自动支持：单模态 + 多模态）
std::string ChatSDK::SendMessage(const std::string& sessionId, const Message& message) {
    if (!CheckInitialized()) return "";
    LOG_INFO("SendMessage 开始：会话 = {}", sessionId);

    // 1. 统一准备上下文
    auto ctxOpt = PrepareMessageContext(sessionId, message);
    if (!ctxOpt) {
        return "";
    }
    auto& ctx = *ctxOpt;

    // 2. 发送请求
    std::string response = m_llmManager.SendMessage(ctx.session->modelName, ctx.history, ctx.params);
    if (response.empty()) {
        LOG_ERR("SendMessage 失败：模型返回空响应");
        return "";
    }

    // 3. 保存AI回复
    Message aiMsg("assistant", response);
    m_sessionManager.AddMessage(sessionId, aiMsg);

    LOG_INFO("SendMessage 成功：回复长度 = {}", response.length());
    return response;
}

// 流式返回（自动支持：单模态 + 多模态）
std::string ChatSDK::SendMessageStream(
    const std::string& sessionId,
    const Message& message,
    const std::function<void(const std::string&, bool)>& callback) {

    if (!CheckInitialized()) {
        callback("", true);
        return "";
    }
    LOG_INFO("SendMessageStream 开始：会话 = {}", sessionId);

    // 1. 统一准备上下文
    auto ctxOpt = PrepareMessageContext(sessionId, message);
    if (!ctxOpt) {
        callback("", true);
        return "";
    }
    auto& ctx = *ctxOpt;

    // 2. 包装回调
    std::string fullResponse;
    auto wrappedCallback = [&](const std::string& chunk, bool isDone) {
        if (!isDone) {
            fullResponse += chunk;
        }
        callback(chunk, isDone);

        if (isDone && !fullResponse.empty()) {
            Message aiMsg("assistant", fullResponse);
            m_sessionManager.AddMessage(sessionId, aiMsg);
            LOG_INFO("SendMessageStream 成功：回复长度 = {}", fullResponse.length());
        }
    };
    // 3. 发送流式请求
    m_llmManager.SendMessageStream(ctx.session->modelName, ctx.history, ctx.params, wrappedCallback);
    return fullResponse;
}

}
