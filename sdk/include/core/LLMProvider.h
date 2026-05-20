#pragma once
#include <functional>
#include <string>
#include <map>
#include <vector>
#include "common.h"

namespace ai_chat_sdk {
    class LLMProvider {
    public:
        virtual void InitModel(const std::map<std::string, std::string>& modelConfig) = 0;
        virtual bool IsAvailable() const = 0;
        virtual std::string GetModelId() const = 0;
        virtual std::string GetModelName() const = 0;
        virtual std::string GetModelDesc() const = 0;

        virtual std::string SendMessage(
            const std::vector<Message>& messages,
            const std::map<std::string, std::string>& requestParam) = 0;

        virtual std::string SendMessageStream(
            const std::vector<Message>& messages,
            const std::map<std::string, std::string>& requestParam,
            const std::function<void(const std::string&, bool)>& callback) = 0;

        virtual ~LLMProvider() = default;

    protected:
        bool m_isAvailable = false;
        std::string m_apiKey;
        std::string m_endpoint;
    };
}
