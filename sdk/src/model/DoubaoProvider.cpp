#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/model/DoubaoProvider.h"
#include "../include/util/myLog.h"
#include "../3rdparty/httplib/httplib.h"
#include "../include/core/common.h"
#include <jsoncpp/json/json.h>
#include <sstream>
#include <map>

namespace ai_chat_sdk {

    void DoubaoProvider::InitModel(const std::map<std::string, std::string>& modelConfig) {
        auto apiKeyIter = modelConfig.find("api_key");
        if (apiKeyIter == modelConfig.end()) {
            LOG_ERR("Doubao 初始化失败: 未找到 api_key");
            m_isAvailable = false;
            return;
        }
        m_apiKey = apiKeyIter->second;

        auto endpointIter = modelConfig.find("endpoint");
        if (endpointIter == modelConfig.end()) {
            // 火山引擎默认地址
            m_endpoint = "https://ark.cn-beijing.volces.com";
            LOG_INFO("使用 Doubao 默认接口地址：{}", m_endpoint);
        } else {
            m_endpoint = endpointIter->second;
        }

        m_isAvailable = true;
        LOG_INFO("Doubao 初始化成功！接口地址：{}", m_endpoint);
    }

    bool DoubaoProvider::IsAvailable() const {
       return m_isAvailable;
    }


    std::string DoubaoProvider::GetModelName() const {
        return "doubao"; //
    }
    std::string DoubaoProvider::GetModelId() const {
        return "doubao";
    }

    std::string DoubaoProvider::GetModelDesc() const {
        return "字节跳动豆包Seed-1.8多模态模型，支持图片理解+文本对话";
    }

    std::string DoubaoProvider::SendMessage(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam) {
        if (!IsAvailable()) {
            LOG_ERR("Doubao 发送消息失败：模型未初始化/不可用");
            return "";
        }

        double temperature = 0.7;
        int maxTokens = 2048;
        if(requestParam.count("temperature")) temperature = std::stod(requestParam.at("temperature"));
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));

        Json::Value messagesArray;
        for (const auto &msg : messages) {
          Json::Value msgObj;
          msgObj["role"] = msg.role;

          // 检查是否包含图片
          bool hasImage = false;
          for (const auto &item : msg.contents) {
            if (item.type == "input_image") {
              hasImage = true;
              break;
            }
          }

          if (hasImage) {
            // 多模态模式：构建 content 数组
            Json::Value contentArray(Json::arrayValue);
            for (const auto &item : msg.contents) {
              Json::Value part;
              if (item.type == "input_text") {
                part["type"] = "text";
                part["text"] = item.text;
                contentArray.append(part);
              } else if (item.type == "input_image") {
                part["type"] = "image_url";
                part["image_url"]["url"] = item.image_url; // base64 DataURL
                contentArray.append(part);
              }
            }
            msgObj["content"] = contentArray;
          } else {
            // 纯文本模式：保持字符串
            std::string text;
            for (const auto &item : msg.contents) {
              if (item.type == "input_text") {
                text += item.text;
              }
            }
            msgObj["content"] = text;
          }
          messagesArray.append(msgObj);
        }

        Json::Value reqBody;
        reqBody["model"] = "doubao-seed-1-8-251228";
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("Doubao V3 请求参数：{}", reqStr);

        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(60, 0);

        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey},
            {"Content-Type", "application/json"}
        };
        //


    httplib::Request req;
    req.method = "POST";
    req.path = "/api/v3/chat/completions";
    req.headers = headers;
    req.body = reqStr;
        auto resp = client.send(req);

        if (!resp) {
            LOG_ERR("Doubao 请求失败：无法连接服务器");
            return "请求失败：无法连接服务器";
        }

        LOG_INFO("HTTP状态码: {}", resp->status);
        if (resp->status != 200) {
            LOG_ERR("Doubao 请求失败, HTTP状态码:{}, 响应体:{}", resp->status, resp->body);
            return "请求失败，请检查密钥/模型/网络";
        }

        // V3响应的content是数组，需要拼接
        Json::Value respBody;
        std::istringstream respStream(resp->body);
        Json::CharReaderBuilder reader;
        std::string parseErr;

        if (Json::parseFromStream(reader, respStream, &respBody, &parseErr)) {
            // 标准格式：choices[0].message.content
            if (respBody.isMember("choices") && !respBody["choices"].empty()) {
                std::string reply = respBody["choices"][0]["message"]["content"].asString();
                LOG_INFO("Doubao 回答：{}", reply);
                return reply;
            }
            LOG_ERR("AI 返回格式错误：未找到有效回复");
            return "AI 返回格式错误";
        } else {
            LOG_ERR("JSON 解析失败：{}", parseErr);
            return "解析AI响应失败";
        }
    }


    std::string DoubaoProvider::SendMessageStream(const std::vector<Message>& messages, const std::map<std::string, std::string>& requestParam, const std::function<void(const std::string&, bool)>& callback) {
        if(!IsAvailable()) {
            callback("", true);
            return "";
        }

        double temperature = 0.7;
        int maxTokens = 2048;
        if(requestParam.count("temperature")) temperature = std::stod(requestParam.at("temperature"));
        if(requestParam.count("maxTokens")) maxTokens = std::stoi(requestParam.at("maxTokens"));

        // 手动转ContentItem为Json数组
        Json::Value messagesArray;
        for (const auto &msg : messages) {
          Json::Value msgObj;
          msgObj["role"] = msg.role;

          // 检查是否包含图片
          bool hasImage = false;
          for (const auto &item : msg.contents) {
            if (item.type == "input_image") {
              hasImage = true;
              break;
            }
          }

          if (hasImage) {
            // 多模态模式：构建 content 数组
            Json::Value contentArray(Json::arrayValue);
            for (const auto &item : msg.contents) {
              Json::Value part;
              if (item.type == "input_text") {
                part["type"] = "text";
                part["text"] = item.text;
                contentArray.append(part);
              } else if (item.type == "input_image") {
                part["type"] = "image_url";
                part["image_url"]["url"] = item.image_url; // base64 DataURL
                contentArray.append(part);
              }
            }
            msgObj["content"] = contentArray;
          } else {
            // 纯文本模式：保持字符串
            std::string text;
            for (const auto &item : msg.contents) {
              if (item.type == "input_text") {
                text += item.text;
              }
            }
            msgObj["content"] = text;
          }
          messagesArray.append(msgObj);
        }

        Json::Value reqBody;
        reqBody["model"] = "doubao-seed-1-8-251228";
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;
        reqBody["stream"] = true;

        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("Doubao V3 流式请求参数：{}", reqStr);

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
        req.path = "/api/v3/chat/completions";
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
                        // 标准流式解析 delta.content
                        if (!modelDataJson["choices"].empty()) {
                            std::string content = modelDataJson["choices"][0]["delta"]["content"].asString();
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
