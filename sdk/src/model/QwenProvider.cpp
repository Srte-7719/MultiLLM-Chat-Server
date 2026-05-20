#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/model/QwenProvider.h"
#include "../include/util/myLog.h"
#include "../3rdparty/httplib/httplib.h"
#include "../include/core/common.h"
#include <jsoncpp/json/json.h>
#include <sstream>
#include <map>

#define QWEN_ENABLE_THINKING false

namespace ai_chat_sdk {

    void QwenProvider::InitModel(const std::map<std::string, std::string>& modelConfig) {
        auto apiKeyIter = modelConfig.find("api_key");
        if (apiKeyIter == modelConfig.end()) {
            LOG_ERR("千问 初始化失败: 未找到 api_key");
            m_isAvailable = false;
            return;
        }
        m_apiKey = apiKeyIter->second;

        auto endpointIter = modelConfig.find("endpoint");
        if (endpointIter == modelConfig.end()) {
            // 阿里云百炼OpenAI兼容模式默认地址
            m_endpoint = "https://dashscope.aliyuncs.com/compatible-mode/v1";
            LOG_INFO("使用 千问 默认接口地址：{}", m_endpoint);
        }
        else
        {
            m_endpoint = endpointIter->second;
        }
        std::string full_url = m_endpoint;
        if(full_url.substr(0,8)=="https://")
        {
            full_url = full_url.substr(8);
        }
        size_t slash_pos = full_url.find('/');
        if (slash_pos != std::string::npos){
            m_endpoint = "https://" + full_url.substr(0, slash_pos);
            m_path_prefix = full_url.substr(slash_pos);
        }
        else{
            m_path_prefix = "";
        }

         m_isAvailable = true;
         LOG_INFO("千问 初始化成功！主机：{}，路径前缀：{}", m_endpoint, m_path_prefix);
    }


    bool QwenProvider::IsAvailable() const {
       return m_isAvailable;
    }
    std::string QwenProvider::GetModelId() const {
        return "qwen";
    }


    std::string QwenProvider::GetModelName() const {
        return "qwen3.6-plus";
    }

    std::string QwenProvider::GetModelDesc() const {
        return "阿里云通义千问3.6-Plus，支持深度思考，中文能力优秀";
    }

    // 全量请求（自动兼容多模态消息，只提取文本）
    std::string QwenProvider::SendMessage(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam) {
        if (!IsAvailable()) {
            LOG_ERR("千问 发送消息失败：模型未初始化/不可用");
            return "";
        }

        double temperature = 0.7;
        int maxTokens = 2048;
        if(requestParam.count("temperature")) temperature = std::stod(requestParam.at("temperature"));
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));

        // 构造对话历史（自动从多模态contents提取文本）
        Json::Value messagesArray;
        for(const auto& msg : messages) {
            Json::Value msgObj;
            msgObj["role"] = msg.role;
            std::string textContent;
            for(const auto& item : msg.contents) {
                if(item.type == "input_text") {
                    textContent += item.text;
                }
                // 千问这里只处理文本，图片自动忽略
            }
            msgObj["content"] = textContent;
            messagesArray.append(msgObj);
        }

        // 构造请求体（和OpenAI完全兼容）
        Json::Value reqBody;
        reqBody["model"] = GetModelName();
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;
        reqBody["enable_thinking"] = QWEN_ENABLE_THINKING;

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("千问 请求参数：{}", reqStr);

        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(60, 0);

        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey}, // 兼容模式用Bearer，不是DASHSCOPE
            {"Content-Type", "application/json"}
        };

        auto resp = client.Post((m_path_prefix + "/chat/completions").c_str(), headers, reqStr, "application/json");

        if (!resp) {
            LOG_ERR("千问 请求失败：无法连接服务器");
            return "请求失败：无法连接服务器";
        }

        LOG_INFO("HTTP状态码: {}", resp->status);
        if (resp->status != 200) {
            LOG_ERR("千问 请求失败, HTTP状态码:{}, 响应体:{}", resp->status, resp->body);
            return "请求失败，请检查密钥/模型/网络";
        }

        // 解析响应（和OpenAI格式完全一致）
        Json::Value respBody;
        std::istringstream respStream(resp->body);
        Json::CharReaderBuilder reader;
        std::string parseErr;

        if (Json::parseFromStream(reader, respStream, &respBody, &parseErr)) {
            if (respBody.isMember("choices") && !respBody["choices"].empty()) {
                std::string reply = respBody["choices"][0]["message"]["content"].asString();
                LOG_INFO("千问 回答：{}", reply);
                return reply;
            }
            LOG_ERR("AI 返回格式错误：未找到有效回复");
            return "AI 返回格式错误";
        } else {
            LOG_ERR("JSON 解析失败：{}", parseErr);
            return "解析AI响应失败";
        }
    }

    // 流式请求（同样支持深度思考）
    std::string QwenProvider::SendMessageStream(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam, const std::function<void(const std::string&, bool)>& callback) {
        if(!IsAvailable()) {
            callback("", true);
            return "";
        }

        double temperature = 0.7;
        int maxTokens = 2048;
        if(requestParam.count("temperature")) temperature = std::stod(requestParam.at("temperature"));
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));

        // 同样自动提取文本内容
        Json::Value messagesArray;
        for(const auto& msg : messages) {
            Json::Value msgObj;
            msgObj["role"] = msg.role;
            std::string textContent;
            for(const auto& item : msg.contents) {
                if(item.type == "input_text") {
                    textContent += item.text;
                }
            }
            msgObj["content"] = textContent;
            messagesArray.append(msgObj);
        }

        Json::Value reqBody;
        reqBody["model"] = GetModelName();
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;
        reqBody["stream"] = true;
        reqBody["enable_thinking"] = QWEN_ENABLE_THINKING;

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("千问 流式请求参数：{}", reqStr);

        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(300, 0);

        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey},
            {"Content-Type", "application/json"},
            {"Accept", "text/event-stream"}
        };

        std::string buffer;
        std::string fullResponse;
        bool streamFinish = false;

        httplib::Request req;
        req.method = "POST";
        req.path = m_path_prefix + "/chat/completions";
        req.headers = headers;
        req.body = reqStr;

        req.response_handler = [&](const httplib::Response& res) {
            if(res.status != 200) {
                LOG_ERR("流式请求失败，HTTP状态码:{}", res.status);
                return false;
            }
            return true;
        };

        req.content_receiver = [&](const char* data, size_t length, size_t /*offset*/, size_t /*totalLength*/) {
            buffer.append(data, length);
            size_t pos = 0;
            while((pos = buffer.find("\n\n")) != std::string::npos) {
                std::string chunk = buffer.substr(0, pos);
                buffer.erase(0, pos + 2);
                if(chunk.empty() || chunk[0] == ':') continue;
                if(chunk.compare(0, 6, "data: " ) == 0) {
                    std::string json_str = chunk.substr(6);
                    if(json_str == "[DONE]") {
                        callback("", true);
                        streamFinish = true;
                        return true;
                    }
                    Json::Value modelDataJson;
                    Json::CharReaderBuilder reader;
                    std::string parseErr;
                    std::istringstream respStream(json_str);
                    if(Json::parseFromStream(reader, respStream, &modelDataJson, &parseErr)) {
                        if (!modelDataJson["choices"].empty()) {
                            // 同时支持思考过程和最终回答
                            const Json::Value& delta = modelDataJson["choices"][0]["delta"];
                            std::string content;

                            // 先输出思考过程（如果有）
                            if(delta.isMember("reasoning_content") && !delta["reasoning_content"].isNull()) {
                                content = delta["reasoning_content"].asString();
                            }
                            // 再输出最终回答
                            else if(delta.isMember("content") && !delta["content"].isNull()) {
                                content = delta["content"].asString();
                            }

                            if (!content.empty()) {
                                fullResponse += content;
                                callback(content, false);
                            }
                        }
                    } else {
                        LOG_ERR("流式JSON解析失败:{}", parseErr);
                    }
                }
            }
            return true;
        };

        auto result = client.send(req);
        if(!result) {
            LOG_ERR("网络错误:{}", httplib::to_string(result.error()));
            callback("", true);
            return "";
        }

        if(!streamFinish) callback("", true);
        return fullResponse;
    }
}
