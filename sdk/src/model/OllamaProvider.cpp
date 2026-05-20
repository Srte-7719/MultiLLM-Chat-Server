#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/model/OllamaProvider.h"
#include "../include/util/myLog.h"
#include "../3rdparty/httplib/httplib.h"
#include "../include/core/common.h"
#include <jsoncpp/json/json.h>
#include <sstream>
#include <map>
#include <regex>

namespace ai_chat_sdk {


void OllamaProvider::InitModel(const std::map<std::string, std::string>& modelConfig) {
    auto endpointIter = modelConfig.find("endpoint");
    if (endpointIter == modelConfig.end()) {
        m_endpoint = "http://127.0.0.1:11434";
    } else {
        m_endpoint = endpointIter->second;
    }

    auto modelIter = modelConfig.find("model");
    if (modelIter == modelConfig.end()) {
        m_modelName = "deepseek-r1:7b";
    } else {
        m_modelName = modelIter->second;
    }

    std::string full_url = m_endpoint;
    if (full_url.find("http://") == 0) full_url = full_url.substr(7);
    else if (full_url.find("https://") == 0) full_url = full_url.substr(8);

    size_t slash_pos = full_url.find('/');
    if (slash_pos != std::string::npos) {
        m_endpoint = "http://" + full_url.substr(0, slash_pos);
        m_path_prefix = full_url.substr(slash_pos);
    } else {
        m_endpoint = "http://" + full_url;
        m_path_prefix = "/v1";
    }

    m_isAvailable = true;
    LOG_INFO("Ollama Init OK: Host={}, Path={}, Model={}",
             m_endpoint, m_path_prefix, m_modelName);
}

bool OllamaProvider::IsAvailable() const {
   return m_isAvailable;
}
std::string OllamaProvider::GetModelName() const { return m_modelName; }
std::string OllamaProvider::GetModelId() const { return "ollama"; }
std::string OllamaProvider::GetModelDesc() const { return "Ollama Local: " + m_modelName; }


// 直接返回原文不做任何过滤
std::string OllamaProvider::filterThinkingContent(const std::string& input) {

    return input;
}


static Json::Value BuildMessagesJson(const std::vector<Message>& messages) {
    Json::Value arr(Json::arrayValue);
    for (const auto& msg : messages) {
        Json::Value obj;
        obj["role"] = msg.role;
        std::string content;
        for (const auto& item : msg.contents) {
            if (item.type == "input_text") {
                content += item.text;
            }
        }
        obj["content"] = content;
        arr.append(obj);
    }
    return arr;
}

// 全量请求（修复日志占位符，逻辑不变
std::string OllamaProvider::SendMessage(
    const std::vector<Message>& messages,
    const std::map<std::string, std::string>& requestParam)
{
    if (!IsAvailable()) {
        LOG_ERR("Ollama Model not initialized");
        return "";
    }

    // 构建请求体
    Json::Value req_body;
    req_body["model"] = m_modelName;
    req_body["messages"] = BuildMessagesJson(messages);
    req_body["temperature"] = 0.7;
    req_body["max_tokens"] = 4096;

    Json::StreamWriterBuilder w;
    w["indentation"] = "";
    std::string req_str = Json::writeString(w, req_body);
    LOG_INFO("Ollama 全量请求: {}", req_str);

    // 正确设置httplib超时
    httplib::Client cli(m_endpoint.c_str());
    cli.set_connection_timeout(30, 0);
    cli.set_read_timeout(300, 0);
    cli.set_keep_alive(true);

    std::string api_path = m_path_prefix + "/chat/completions";
    httplib::Headers headers = {{"Content-Type", "application/json"}};

    auto resp = cli.Post(api_path.c_str(), headers, req_str, "application/json");

    // 错误处理
    if (!resp) {
        LOG_ERR("Ollama 全量请求连接失败: {}", httplib::to_string(resp.error()));
        return "Connection Error";
    }

    LOG_INFO("Ollama 全量响应状态码: {}", resp->status);
    LOG_INFO("Ollama 全量响应内容: {}", resp->body);

    if (resp->status != 200) {
        LOG_ERR("Ollama API错误: 状态码={}, 响应={}", resp->status, resp->body);
        return "API Error: " + std::to_string(resp->status);
    }

    // 解析JSON
    Json::Value root;
    std::istringstream s(resp->body);
    std::string errs;
    if (!Json::parseFromStream(Json::CharReaderBuilder(), s, &root, &errs)) {
        LOG_ERR("Ollama JSON解析失败: {}", errs);
        return "Parse Error";
    }

    // 提取回复
    if (!root.isMember("choices") || !root["choices"].isArray() || root["choices"].empty()) {
        LOG_ERR("Ollama 返回空回复");
        return "空回复";
    }

    std::string result = root["choices"][0]["message"]["content"].asString();
    // 过滤思考内容
    result = filterThinkingContent(result);

    // 修复日志占位符
    LOG_INFO("Ollama 全量响应成功: 长度={}字符", result.length());

    return result;
}

// 流式请求（无修改）
std::string OllamaProvider::SendMessageStream(
    const std::vector<Message>& messages,
    const std::map<std::string, std::string>& requestParam,
    const std::function<void(const std::string&, bool)>& callback)
{
    if (!IsAvailable()) {
        callback("", true);
        return "";
    }

    Json::Value req_body;
    req_body["model"] = m_modelName;
    req_body["messages"] = BuildMessagesJson(messages);
    req_body["stream"] = true;
    req_body["temperature"] = 0.7;
    req_body["max_tokens"] = 4096;

    Json::StreamWriterBuilder w;
    w["indentation"] = "";
    std::string req_str = Json::writeString(w, req_body);

    httplib::Client cli(m_endpoint.c_str());
    cli.set_connection_timeout(30, 0);
    cli.set_read_timeout(300, 0);

    std::string buffer;
    std::string full_response;
    bool is_done = false;

    httplib::Request req;
    req.method = "POST";
    req.path = m_path_prefix + "/chat/completions";
    req.headers = {
        {"Content-Type", "application/json"},
        {"Accept", "text/event-stream"}
    };
    req.body = req_str;

    req.response_handler = [&](const httplib::Response& res) {
        return res.status == 200;
    };

    req.content_receiver = [&](const char* data, size_t len, size_t, size_t) {
        buffer.append(data, len);
        size_t pos;
        while ((pos = buffer.find("\n\n")) != std::string::npos) {
            std::string chunk = buffer.substr(0, pos);
            buffer.erase(0, pos + 2);
            if (chunk.empty() || chunk[0] == ':') continue;
            if (chunk.substr(0, 6) == "data: ") {
                std::string json_part = chunk.substr(6);
                if (json_part == "[DONE]") {
                    callback("", true);
                    is_done = true;
                    return true;
                }
                Json::Value root;
                std::istringstream s(json_part);
                std::string err;
                if (Json::parseFromStream(Json::CharReaderBuilder(), s, &root, &err)) {
                    if (!root["choices"].empty() && root["choices"][0].isMember("delta")) {
                        const Json::Value& delta = root["choices"][0]["delta"];
                        if (delta.isMember("content")) {
                            std::string token = delta["content"].asString();
                            full_response += token;
                            callback(token, false);
                        }
                    }
                }
            }
        }
        return true;
    };

    auto res = cli.send(req);
    if (!res) {
        LOG_ERR("Ollama Stream Network Error");
        callback("", true);
        return "";
    }

    if (!is_done) callback("", true);
    return filterThinkingContent(full_response);
}

}
