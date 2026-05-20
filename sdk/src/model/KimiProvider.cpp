#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/model/KimiProvider.h"
#include "../include/util/myLog.h"
#include "../3rdparty/httplib/httplib.h"
#include "../include/core/common.h"
#include <jsoncpp/json/json.h>
#include <sstream>
#include <map>

//深度思考开关
#define KIMI_ENABLE_THINKING false
namespace ai_chat_sdk {

    void KimiProvider::InitModel(const std::map<std::string, std::string>& modelConfig) {
        auto apiKeyIter = modelConfig.find("api_key");
        if (apiKeyIter == modelConfig.end()) {
            LOG_ERR("Kimi 初始化失败: 未找到 api_key");
            m_isAvailable = false;
            return;
        }
        m_apiKey = apiKeyIter->second;

        auto endpointIter = modelConfig.find("endpoint");
        if (endpointIter == modelConfig.end()) {

            // Moonshot官方OpenAI兼容模式默认地址
            m_endpoint = "https://api.moonshot.cn/v1";
            LOG_INFO("使用 Kimi 默认接口地址：{}", m_endpoint);
        } else {
            m_endpoint = endpointIter->second;
        }

        // 解析base_url拆分主机和路径前缀（解决httplib经典404问题）
        std::string full_url = m_endpoint;
        if (full_url.substr(0, 8) == "https://") {
            full_url = full_url.substr(8);
        }
        size_t slash_pos = full_url.find('/');
        if (slash_pos != std::string::npos) {
            m_endpoint = "https://" + full_url.substr(0, slash_pos);
            m_path_prefix = full_url.substr(slash_pos);
        } else {
            m_path_prefix = "";
        }

        m_isAvailable = true;
        LOG_INFO("Kimi 初始化成功！主机：{}，路径前缀：{}", m_endpoint, m_path_prefix);
    }

    bool KimiProvider::IsAvailable() const {
       return m_isAvailable;
    }
    std::string KimiProvider::GetModelId() const {
        return "kimi";
    }

    std::string KimiProvider::GetModelName() const {
        return "moonshot-v1-8k";
    }

    std::string KimiProvider::GetModelDesc() const {
        return "Moonshot Kimi K2.6，支持256K超长上下文、多模态理解与深度思考";
    }

    // 全量请求
    std::string KimiProvider::SendMessage(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam) {
        if (!IsAvailable()) {
            LOG_ERR("Kimi 发送消息失败：模型未初始化/不可用");
            return "";
        }

        int maxTokens = 32768;
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));
        double temperature = KIMI_ENABLE_THINKING ? 1.0 : 0.6;
        // 构造对话历史（自动转换多模态格式）
        Json::Value messagesArray;
        for(const auto& msg : messages) {
            Json::Value msgObj;
            msgObj["role"] = msg.role;

            // 多模态内容转换适配Kimi的格式要求
            if(msg.contents.size() == 1 && msg.contents[0].type == "input_text") {
                // 纯文本
                msgObj["content"] = msg.contents[0].text;
            } else {
                // 多模态：用数组格式
                Json::Value contentArray;
                for(const auto& item : msg.contents) {
                    Json::Value itemObj;
                    if(item.type == "input_text") {
                        itemObj["type"] = "text";
                        itemObj["text"] = item.text;
                    } else if(item.type == "input_image") {
                        itemObj["type"] = "image_url";
                        itemObj["image_url"]["url"] = item.image_url;
                    }
                    contentArray.append(itemObj);
                }
                msgObj["content"] = contentArray;
            }
            messagesArray.append(msgObj);
        }

        // 构造请求体
        Json::Value reqBody;
        reqBody["model"] = GetModelName();
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;
        // 思考开关
        reqBody["thinking"]["type"] = KIMI_ENABLE_THINKING ? "enabled" : "disabled";

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("Kimi 请求参数：{}", reqStr);

        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(120, 0); // Kimi长上下文需要更长超时

        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey},
            {"Content-Type", "application/json"}
        };

        auto resp = client.Post((m_path_prefix + "/chat/completions").c_str(), headers, reqStr, "application/json");

        if (!resp) {
            LOG_ERR("Kimi 请求失败：无法连接服务器");
            return "请求失败：无法连接服务器";
        }

        LOG_INFO("HTTP状态码: {}", resp->status);
        if (resp->status != 200) {
            LOG_ERR("Kimi 请求失败, HTTP状态码:{}, 响应体:{}", resp->status, resp->body);
            return "请求失败，请检查密钥/模型/网络";
        }

        // 解析响应
        Json::Value respBody;
        std::istringstream respStream(resp->body);
        Json::CharReaderBuilder reader;
        std::string parseErr;

        if (Json::parseFromStream(reader, respStream, &respBody, &parseErr)) {
            if (respBody.isMember("choices") && !respBody["choices"].empty()) {
                std::string reply = respBody["choices"][0]["message"]["content"].asString();
                LOG_INFO("Kimi 回答：{}", reply);
                return reply;
            }
            LOG_ERR("AI 返回格式错误：未找到有效回复");
            return "AI 返回格式错误";
        } else {
            LOG_ERR("JSON 解析失败：{}", parseErr);
            return "解析AI响应失败";
        }
    }

    // 流式请求（支持多模态+思考过程输出）
    std::string KimiProvider::SendMessageStream(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam, const std::function<void(const std::string&, bool)>& callback) {
        if(!IsAvailable()) {
            callback("", true);
            return "";
        }
        int maxTokens = 32768;
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));
        double temperature = KIMI_ENABLE_THINKING ? 1.0 : 0.6;
        // 同样的多模态格式转换
        Json::Value messagesArray;
        for(const auto& msg : messages) {
            Json::Value msgObj;
            msgObj["role"] = msg.role;
            if(msg.contents.size() == 1 && msg.contents[0].type == "input_text") {
                msgObj["content"] = msg.contents[0].text;
            } else {
                Json::Value contentArray;
                for(const auto& item : msg.contents) {
                    Json::Value itemObj;
                    if(item.type == "input_text") {
                        itemObj["type"] = "text";
                        itemObj["text"] = item.text;
                    } else if(item.type == "input_image") {
                        itemObj["type"] = "image_url";
                        itemObj["image_url"]["url"] = item.image_url;
                    }
                    contentArray.append(itemObj);
                }
                msgObj["content"] = contentArray;
            }
            messagesArray.append(msgObj);
        }

        Json::Value reqBody;
        reqBody["model"] = GetModelName();
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;
        reqBody["stream"] = true;
        reqBody["thinking"]["type"] = KIMI_ENABLE_THINKING ? "enabled" : "disabled";

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("Kimi 流式请求参数：{}", reqStr);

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
                            const Json::Value& delta = modelDataJson["choices"][0]["delta"];
                            std::string content;

                            // 先输出思考过程（如果开启）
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
