#include "../include/core/LLMManager.h"
#include "../include/util/myLog.h"
#include <utility>
namespace ai_chat_sdk {

    // 注册 LLM 提供者
    bool LLMManager::RegisterProvider(const std::string& modelName, std::unique_ptr<LLMProvider> provider) {
        if (!provider) {
            LOG_ERR("LLMManager: 注册失败，Provider 为空！Model: {}", modelName);
            return false;
        }

        // 检查是否已存在
        auto it = m_providers.find(modelName);
        if (it != m_providers.end()) {
            LOG_WARN("LLMManager: 模型 [{}] 已存在，将覆盖旧实例", modelName);
        }

        // 移动语义转移所有权
        m_providers[modelName] = std::move(provider);

        // 同时初始化 ModelInfo 缓存（用于 GetAvailableModels）
        LOG_INFO("LLMManager: 模型 [{}] 注册成功", modelName);
        return true;
    }

    // 初始化指定模型
    bool LLMManager::InitModel(const std::string& modelName, const std::map<std::string, std::string>& modelParam) {
        // 查找 Provider
        auto it = m_providers.find(modelName);
        if (it == m_providers.end()) {
            LOG_ERR("LLMManager: 初始化失败：未找到模型 [{}]！请检查配置名与注册名是否一致。", modelName);
            return false;
        }

        // 调用 Provider 的 InitModel
        it->second->InitModel(modelParam);

        //  检查是否初始化成功
        if (!it->second->IsAvailable()) {
            LOG_ERR("LLMManager: 模型 [{}] 初始化后状态不可用", modelName);
            return false;
        }

        // 缓存 ModelInfo（供 GetAvailableModels 使用）
        ModelInfo info;
        info.modelId = it->second->GetModelId();
        info.modelName = it->second->GetModelName();
        info.modelDescription = it->second->GetModelDesc();
        auto endpoint_it = modelParam.find("endpoint");
        if (endpoint_it != modelParam.end()) {
            info.endpoint = endpoint_it->second;
        }
        info.isAvailable = true;

        m_modelInfos[modelName] = info;

        LOG_INFO("LLMManager: 模型 [{}] 初始化成功", modelName);
        return true;
    }

    // 获取所有可用模型列表
    std::vector<ModelInfo> LLMManager::GetAvailableModels() const {
        std::vector<ModelInfo> result;

        // 优先返回缓存的 ModelInfo，如果没有则动态生成
        for (const auto& pair : m_providers) {
            const std::string& key = pair.first;
            const auto& provider = pair.second;

            if (provider->IsAvailable()) {
                // 先看缓存里有没有
                auto info_it = m_modelInfos.find(key);
                if (info_it != m_modelInfos.end()) {
                    result.push_back(info_it->second);
                } else {
                    // 缓存没有，动态构建
                    ModelInfo info;
                    info.modelId = provider->GetModelId();
                    info.modelName = provider->GetModelName();
                    info.modelDescription = provider->GetModelDesc();
                    info.isAvailable = true;
                    result.push_back(info);
                }
            }
        }

        LOG_INFO("LLMManager: 获取可用模型列表，共 {} 个", result.size());
        return result;
    }

    // 检查指定模型是否可用
    bool LLMManager::IsModelAvailable(const std::string& modelName) const {
        auto it = m_providers.find(modelName);
        if (it == m_providers.end()) {
            return false;
        }
        return it->second->IsAvailable();
    }

    // 全量发送消息
    std::string LLMManager::SendMessage(
        const std::string& modelName,
        const std::vector<Message>& messages,
        const std::map<std::string, std::string>& requestParam) {

        // 1. 查找并校验模型
        auto it = m_providers.find(modelName);
        if (it == m_providers.end()) {
            LOG_ERR("LLMManager: SendMessage 失败：模型 [{}] 未注册", modelName);
            return "";
        }
        if (!it->second->IsAvailable()) {
            LOG_ERR("LLMManager: SendMessage 失败：模型 [{}] 不可用", modelName);
            return "";
        }

        // 委托给具体 Provider 发送
        return it->second->SendMessage(messages, requestParam);
    }

    //  流式发送消息
    std::string LLMManager::SendMessageStream(
        const std::string& modelName,
        const std::vector<Message>& messages,
        const std::map<std::string, std::string>& requestParam,
        const std::function<void(const std::string&, bool)>& callback) {

        //  查找并校验模型
        auto it = m_providers.find(modelName);
        if (it == m_providers.end()) {
            LOG_ERR("LLMManager: SendMessageStream 失败：模型 [{}] 未注册", modelName);
            callback("", true);
            return "";
        }
        if (!it->second->IsAvailable()) {
            LOG_ERR("LLMManager: SendMessageStream 失败：模型 [{}] 不可用", modelName);
            callback("", true);
            return "";
        }

        // 委托给具体 Provider 发送
        return it->second->SendMessageStream(messages, requestParam, callback);
    }
    std::string LLMManager::GetInternalModelName(const std::string& displayName) const {
    for (const auto& pair : m_providers) {
        if (pair.second->GetModelName() == displayName ||
            pair.second->GetModelId() == displayName) {
            return pair.first;  // 返回内部注册名
        }
    }
    return "";
}
}
