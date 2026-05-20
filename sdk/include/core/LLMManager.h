#pragma once
#include <map>
#include <memory>
#include <vector>
#include <functional>
#include "common.h"
#include "LLMProvider.h"

namespace ai_chat_sdk {

class LLMManager{
   public:
    // 注册LLM提供者
    bool RegisterProvider(const std::string& modelName, std::unique_ptr<LLMProvider> provider);
    // 初始化指定模型
    bool InitModel(const std::string& modelName,const std::map<std::string,std::string>& modelParam);
    //获取所有模型
    std::vector<ModelInfo> GetAvailableModels() const;
    //检查指定模型是否可用
    bool IsModelAvailable(const std::string& modelName) const;
    //根据显示名称获取内部模型名称
    std::string GetInternalModelName(const std::string& displayName) const;
     // 全量发送消息给指定模型
    std::string SendMessage(
        const std::string& modelName,
        const std::vector<Message>& messages,
        const std::map<std::string, std::string>& requestParam);

    // 流式发送消息给指定模型
    std::string SendMessageStream(
        const std::string& modelName,
        const std::vector<Message>& messages,
        const std::map<std::string, std::string>& requestParam,
        const std::function<void(const std::string&, bool)>& callback);

    private:
    //存取已经注册的模型提供者
    std::map<std::string, std::unique_ptr<LLMProvider>> m_providers;
    //存取已经注册的模型信息
    std::map<std::string,ModelInfo>m_modelInfos;
};

}
