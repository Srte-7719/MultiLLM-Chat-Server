#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/model/DeepSeekProvider.h"
#include "../include/util/myLog.h"
#include "../3rdparty/httplib/httplib.h"
#include "../include/core/common.h"
#include <cstddef>
#include <functional>
#include <jsoncpp/json/config.h>
#include <jsoncpp/json/json.h>
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace ai_chat_sdk {
    //初始化
    void DeepSeekProvider::InitModel(const std::map<std::string, std::string>& modelConfig)
    {
        // 在配置map中查找api_key
        auto apiKeyIter = modelConfig.find("api_key");
        if (apiKeyIter == modelConfig.end())
        {
            LOG_ERR("DeepSeek 初始化失败: 未找到 api_key");
            m_isAvailable = false;
            return;
        }
        m_apiKey = apiKeyIter->second;

        //读取 Endpoint
        auto endpointIter = modelConfig.find("endpoint");
        if(endpointIter == modelConfig.end())
        {
            m_endpoint = "https://api.deepseek.com";
            LOG_INFO("使用 DeepSeek 默认接口地址：{}", m_endpoint);
        }
        else
        {
            m_endpoint = endpointIter->second;
        }

        //初始化完成
        m_isAvailable = true;
        LOG_INFO("DeepSeek 初始化成功！接口地址：{}", m_endpoint);
    }

    //模型运行状态
    bool DeepSeekProvider::IsAvailable() const
    {
       return m_isAvailable;
    }
    std::string DeepSeekProvider::GetModelId() const {
        return "deepseek"; // 内部唯一ID，永远不变
    }

    //查询
    std::string DeepSeekProvider::GetModelName() const
    {
        return "deepseek-v4-flash";
    }

    //获取描述
    std::string DeepSeekProvider::GetModelDesc() const
    {
        return "DeepSeek 商业对话模型，中文优化，支持长文本、创作、问答";
    }

    //全量请求
    std::string DeepSeekProvider::SendMessage(const std::vector<Message>& messages,const std::map<std::string, std::string>&requestParam)
    {

        if (!IsAvailable())
        {
            LOG_ERR("DeepSeek 发送消息失败：模型未初始化/不可用");
            return "";
        }

        //请求临时参数
        double temperature = 0.7;
        int maxTokens = 2048;
        if(requestParam.count("temperature"))
        {
            temperature = std::stod(requestParam.at("temperature"));
        }
        if(requestParam.count("maxTokens"))
        {
            maxTokens = std::stoi(requestParam.at("maxTokens"));
        }

        //构造对话历史
        Json::Value messagesArray;
        for(const auto&msg : messages)
        {
            Json::Value msgObj;
            msgObj["role"] = msg.role;
            std::string textContent;
            for(const auto& item : msg.contents)
            {
                if(item.type == "input_text")
                {
                    textContent += item.text;
                }
            }
            msgObj["content"] = textContent;
            messagesArray.append(msgObj);
        }

        //完整请求JSON
        Json::Value reqBody;
        reqBody["model"] = GetModelName();
        reqBody["messages"] = messagesArray;
        reqBody["temperature"] = temperature;
        reqBody["max_tokens"] = maxTokens;

        //序列化
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("DeepSeek 请求参数：{}", reqStr);

        //发送http——post
        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(30, 0);

        //请求头
        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey},
            {"Content-Type", "application/json"}
        };

        //发送请求
        auto resp = client.Post("/v1/chat/completions", headers, reqStr, "application/json");

        //效验响应结果
        if (!resp)
        {
            LOG_ERR("DeepSeek 请求失败：无法连接服务器");
            return "请求失败：无法连接服务器";
        }

        LOG_INFO("HTTP状态码: {}", resp->status);
        LOG_INFO("AI返回内容: {}", resp->body);

        if (resp->status != 200)
        {
            LOG_ERR("DeepSeek 请求失败,HTTP状态码:{}", resp->status);
            return "请求失败，请检查密钥/模型/网络";
        }

        //反序列化
        Json::Value respBody;
        std::istringstream respStream(resp->body);
        Json::CharReaderBuilder reader;
        std::string parseErr;

        if (Json::parseFromStream(reader, respStream, &respBody, &parseErr))
        {
            // 是否有choices
            if (respBody.isMember("choices") && respBody["choices"].isArray() && !respBody["choices"].empty())
            {
                // 拿到第一条回答
                const Json::Value& choice = respBody["choices"][0];

                //是否有 message 和 content
                if (choice.isMember("message") && choice["message"].isMember("content"))
                {
                    // 取出最终回答
                    std::string reply = choice["message"]["content"].asString();
                    LOG_INFO("AI 回答：{}", reply);
                    return reply;
                }
                else
                {
                    LOG_ERR("AI 返回格式错误：缺少 message 或 content");
                    return "AI 返回格式错误";
                }
            }
            else
            {
                LOG_ERR("AI 返回空回答");
                return "AI 返回空回答";
            }
        }
        else
        {
            // 解析失败
            LOG_ERR("JSON 解析失败：{}", parseErr);
            return "解析AI响应失败";
        }
    }

    //流式请求
    std::string DeepSeekProvider::SendMessageStream(const std::vector<Message>& messages,const std::map<std::string, std::string>&requestParam,const std::function<void(const std::string&,bool)>& callback)
    {
        if(!IsAvailable())
        {
            LOG_ERR("Deepseek流式请求失败");
            callback("",true);
            return "";
        }
        double temperature=0.7;
        int maxTokens=2048;
        if(requestParam.count("temperature"))
        {
            temperature = std::stod(requestParam.at("temperature"));
        }
        if(requestParam.count("maxTokens"))
        {
            maxTokens = std::stoi(requestParam.at("maxTokens"));
        }
        Json::Value messagesArray;
        for(const auto&msg : messages)
        {
            Json::Value msgObj;
            msgObj["role"] = msg.role;
            std::string textContent;
            for(const auto& item : msg.contents)
            {
                if(item.type == "input_text")
                {
                    textContent += item.text;
                }
            }
            msgObj["content"] = textContent;
            messagesArray.append(msgObj);
        }
        //开启流式响应
        Json::Value reqBody;
        reqBody["model"]=GetModelName();
        reqBody["messages"]=messagesArray;
        reqBody["temperature"]= temperature;
        reqBody["max_tokens"] = maxTokens;
        reqBody["stream"] = true;

        //序列化
        Json::StreamWriterBuilder writer;
        writer["indentation"] = "";
        std::string reqStr = Json::writeString(writer, reqBody);
        LOG_INFO("DeepSeek 请求参数：{}", reqStr);
        //发送post
        httplib::Client client(m_endpoint.c_str());
        client.set_connection_timeout(30, 0);
        client.set_read_timeout(300, 0);
        httplib::Headers headers = {
            {"Authorization", "Bearer " + m_apiKey},
            {"Content-Type", "application/json"},
            {"Accept","text/event-stream"}
        };
        //流式处理变量
        std::string buffer;
        bool gotError = false;
        std::string errorMsg;//错误详细
        int statusCode = 0;//状态码
        bool streamFinish = false;
        std::string fullResponse;//拼接


        //创建请求对象
        httplib::Request req;
        req.method = "POST";
        req.path = "/v1/chat/completions";
        req.headers = headers;
        req.body = reqStr;

        // 设置响应处理器,提前终止资源
        req.response_handler = [&](const httplib::Response& res)
        {
            //存服务器的状态码
            statusCode = res.status;
            if(res.status !=200)
            {
                gotError = true;
                errorMsg = "HTTP status code: " + std::to_string(res.status);
                return false;
            }
            return true;
        };

        //设置数据接收处理器
        req.content_receiver = [&](const char* data,size_t length,size_t /*offset*/, size_t totalLength)
        {
            // 出错停止接收
            if(gotError)
            {
                return false;
            }
            //追加数据
            buffer.append(data,length);
            if (totalLength > 0)
            {
                LOG_INFO("接收进度：{} 字节 / 总 {} 字节", buffer.size(), totalLength);
             }
            //处理所有的流式响应的数据块
            size_t pos = 0;
            while((pos = buffer.find("\n\n"))!= std::string::npos)
            {
                std::string chunk = buffer.substr(0,pos);
                buffer.erase(0,pos+2);
                //过滤空行/注释
                if(chunk.empty()||chunk[0] == ':')
                {
                    continue;
                }
                //处理data开头的有效内容
                if(chunk.compare(0,6,"data: " )==0)
                {
                    std::string json_str = chunk.substr(6);
                    if(json_str == "[DONE]")
                    {
                        callback("",true);
                        streamFinish = true;
                        return true;
                    }
                    // 反序列化
                    Json::Value modelDataJson;
                    Json::CharReaderBuilder reader;
                    std::string parseErr;
                    std::istringstream respStream(json_str);
                    if(Json::parseFromStream(reader, respStream, & modelDataJson,&parseErr))
                    {
                        if (modelDataJson.isMember("choices") && modelDataJson["choices"].isArray() &&!modelDataJson["choices"].empty() &&modelDataJson["choices"][0].isMember("delta") &&modelDataJson["choices"][0]["delta"].isMember("content"))
                        {
                            std::string content = modelDataJson["choices"][0]["delta"]["content"].asString();
                            fullResponse += content;
                            callback(content, false);
                        }
                    }
                    else{
                        LOG_ERR("JSON解析失败;{}", parseErr);
                    }
                }
            }
            return true;
        };
        //发送请求
        auto result = client.send(req);
        if(!result)
        {
            LOG_ERR("网络错误 {}",httplib::to_string(result.error()));
            callback("", true);
            return "";
        }
        LOG_INFO("流式请求完成,HTTP状态码;{}", statusCode);
        if(!streamFinish)
        {
            LOG_WARN("数据流已结束，但未收到 [DONE] 结束标记");
            callback("", true);
        }

        return fullResponse;
    }

}
