#include "ChatServer.h"
#include "../include/util/myLog.h"
#include "../include/core/common.h"
#include <jsoncpp/json/json.h>
#include <sstream>
#include <vector>
#include <memory>
#include <thread>

namespace ai_chat_server {

    ChatServer::ChatServer(const ServerConfig& config)
        : m_config(config)
    {
        // 1. 创建 ChatSDK 核心实例
        m_chatSDK = std::make_shared<ai_chat_sdk::ChatSDK>();
        std::vector<std::shared_ptr<ai_chat_sdk::Config>> modelConfigs;

        // 2. 批量初始化云端模型（豆包/DeepSeek/千问/Kimi）
        for (const auto& modelCfg : m_config.cloudModels) {
            // 跳过空密钥的模型
            if (modelCfg.apiKey.empty() || modelCfg.endpoint.empty()) {
                LOG_WARN("跳过模型 {}：API Key 或 Endpoint 为空", modelCfg.modelName);
                continue;
            }

            // 创建和测试代码完全一致的配置对象
            auto cfg = std::make_shared<ai_chat_sdk::APIConfig>();
            cfg->modelName = modelCfg.modelName;
            cfg->apiKey = modelCfg.apiKey;
            cfg->endpoint = modelCfg.endpoint;
            cfg->temperature = modelCfg.temperature;
            cfg->maxTokens = modelCfg.maxTokens;

            modelConfigs.push_back(cfg);
            LOG_INFO("成功加载云端模型: {}", modelCfg.modelName);
        }

        // 3. 初始化本地 Ollama 模型
        if (!m_config.ollamaModel.modelName.empty()) {
            auto ollamaCfg = std::make_shared<ai_chat_sdk::OllamaConfig>();
            ollamaCfg->modelName = m_config.ollamaModel.modelName;
            ollamaCfg->endpoint = m_config.ollamaModel.endpoint;
            ollamaCfg->temperature = m_config.ollamaModel.temperature;
            ollamaCfg->maxTokens = m_config.ollamaModel.maxTokens;

            modelConfigs.push_back(ollamaCfg);
            LOG_INFO("成功加载本地模型: {}", m_config.ollamaModel.modelName);
        }

        // 4. 初始化 SDK（和测试代码逻辑完全一致）
        if (!m_chatSDK->InitModels(modelConfigs)) {
            LOG_ERR("ChatSDK 初始化失败！请检查 API Key、Endpoint 或网络连接");
            return;
        }

        // 5. 初始化 HTTP 服务器
        m_httpServer = std::make_unique<httplib::Server>();
        LOG_INFO("ChatServer 初始化成功！所有模型加载完成");
    }


    bool ChatServer::Start(){
        if (m_isRunning.load())
        {
            LOG_WARN("ChatServer 已经在运行中！");
            return false;
        }
        //设置路由
        SetupRoutes();
        m_httpServer->set_mount_point("/", m_config.wwwRoot.c_str());
        std::thread serverThread([this](){
            LOG_INFO("ChatServer 启动监听: {}:{}", m_config.host, m_config.port);
            m_httpServer->listen(m_config.host.c_str(), m_config.port);
        });
        serverThread.detach();
        m_isRunning.store(true);
        LOG_INFO("ChatServer 启动成功！");
        return true;
    }

    void ChatServer::Stop() {
        if (!m_isRunning.load()) {
            LOG_WARN("ChatServer 未在运行！");
            return;
        }
        if (m_httpServer) {
            m_httpServer->stop();
        }
        m_isRunning.store(false);
        LOG_INFO("ChatServer 已停止！");
    }

    bool ChatServer::IsRunning() const
    {
        return m_isRunning.load();
    }

    // 构建统一 JSON 响应
    std::string ChatServer::BuildJsonResponse(bool success,
                                              const std::string &message,
                                              const Json::Value &data)
    {
      Json::Value respJson;
      respJson["success"] = success;
      respJson["message"] = message;
      if (!data.isNull()) {
        respJson["data"] = data;
      }

      Json::StreamWriterBuilder writer;
      writer["indentation"] = "";
      return Json::writeString(writer, respJson);
    }

    // 解析请求体 JSON
    bool ChatServer::ParseRequestBody(const httplib::Request &req,
                                      Json::Value &reqJson) {
      Json::CharReaderBuilder reader;
      std::string parseErr;
      std::istringstream iss(req.body);

      if (!Json::parseFromStream(reader, iss, &reqJson, &parseErr)) {
        LOG_ERR("JSON 解析失败: {}", parseErr);
        return false;
      }
      return true;
    }

    void ChatServer::SetupCORS(httplib::Response& resp) {
        resp.set_header("Access-Control-Allow-Origin", "*");
        resp.set_header("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
        resp.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization");
    }

    void ChatServer::SetupRoutes()
    {
        // 处理OPTIONS预检请求
        m_httpServer->Options(R"(.*)", [](const httplib::Request&, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            resp.set_header("Access-Control-Allow-Methods", "GET,POST,DELETE,OPTIONS");
            resp.set_header("Access-Control-Allow-Headers", "Content-Type");
            resp.status = 204;
        });

        // 获取可用模型
        m_httpServer->Get("/api/models", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleGetModels(req, resp);
        });

        // 创建会话
        m_httpServer->Post("/api/session", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleCreateSession(req, resp);
        });

        // 获取会话列表
        m_httpServer->Get("/api/sessions", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleGetSessions(req, resp);
        });

        // 删除会话
        m_httpServer->Delete("/api/session/([^/]+)", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleDeleteSession(req, resp);
        });

        // 获取会话历史
        m_httpServer->Get("/api/session/([^/]+)/history", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleGetSessionHistory(req, resp);
        });

        // 发送消息（全量）
        m_httpServer->Post("/api/message", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleSendMessage(req, resp);
        });

        // 发送消息（流式）
        m_httpServer->Post("/api/message/async", [this](const httplib::Request& req, httplib::Response& resp) {
            resp.set_header("Access-Control-Allow-Origin", "*");
            HandleSendMessageStream(req, resp);
        });

        LOG_INFO("HTTP 路由设置完成！");
    }

    void ChatServer::HandleGetModels(const httplib::Request& req, httplib::Response& resp) {
    try {
        LOG_INFO("处理请求: 获取可用模型列表");
        auto models = m_chatSDK->GetAvailableModels();
        Json::Value dataArray(Json::arrayValue);
        for (const auto& model : models) {
            Json::Value modelJson;

            // 显式转换为 std::string，防止 JsonCpp 内部断言失败
            modelJson["name"] = std::string(model.modelName);

            //如果描述太长或为空
            std::string desc = model.modelDescription;
            if (desc.empty() || desc.length() > 1000) {
                desc = "AI模型";
            }
            modelJson["desc"] = desc;

            dataArray.append(modelJson);
        }
        resp.set_content(BuildJsonResponse(true, "获取模型列表成功", dataArray), "application/json");
        resp.status = 200;
    } catch (const std::exception& e) {
        LOG_ERR("获取模型列表异常: {}", e.what());
        // 【降级方案】如果 JSON 组装失败，返回一个空列表或者错误信息
        resp.set_content("{\"success\":false,\"message\":\"服务异常\"}", "application/json");
        resp.status = 500;
    }
}

    void ChatServer::HandleCreateSession(const httplib::Request& req, httplib::Response& resp) {
        try {
            LOG_INFO("处理请求: 创建新会话");
            Json::Value reqJson;
            if (!ParseRequestBody(req, reqJson)) {
                resp.set_content(BuildJsonResponse(false, "请求体 JSON 格式错误"), "application/json");
                resp.status = 400;
                return;
            }
            std::string modelName = reqJson.get("model", "deepseek-chat").asString();
            std::string sessionId = m_chatSDK->CreateSession(modelName);
            if (sessionId.empty()) {
                resp.set_content(BuildJsonResponse(false, "创建会话失败"), "application/json");
                resp.status = 500;
                return;
            }
            Json::Value dataJson;
            dataJson["session_id"] = sessionId;
            dataJson["model"] = modelName;
            resp.set_content(BuildJsonResponse(true, "创建会话成功", dataJson), "application/json");
            resp.status = 200;
        } catch (const std::exception& e) {
            LOG_ERR("创建会话异常: {}", e.what());
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }

    void ChatServer::HandleGetSessions(const httplib::Request& req, httplib::Response& resp) {
        try {
            LOG_INFO("处理请求: 获取会话列表");
            auto sessionIds = m_chatSDK->GetSessionLists();
            Json::Value dataArray(Json::arrayValue);
            for (const auto& sessionId : sessionIds) {
                auto session = m_chatSDK->GetSession(sessionId);
                if (!session) continue;
                Json::Value sessionJson;
                sessionJson["id"] = session->sessionId;
                sessionJson["model"] = session->modelName;
                sessionJson["created_at"] = static_cast<int64_t>(session->createTime);
                sessionJson["updated_at"] = static_cast<int64_t>(session->lastUpdateTime);
                sessionJson["message_count"] = static_cast<int>(session->messages.size());
                if (!session->messages.empty()) {
                    for (const auto& msg : session->messages) {
                        if (msg.role == "user") {
                            std::string firstText;
                            for (const auto& item : msg.contents) {
                                if (item.type == "input_text") {
                                    firstText += item.text;
                                }
                            }
                            sessionJson["first_user_message"] = firstText;
                            break;
                        }
                    }
                }
                dataArray.append(sessionJson);
            }
            resp.set_content(BuildJsonResponse(true, "获取会话列表成功", dataArray), "application/json");
            resp.status = 200;
        } catch (const std::exception& e) {
            LOG_ERR("获取会话列表异常: {}", e.what());
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }

    void ChatServer::HandleDeleteSession(const httplib::Request& req, httplib::Response& resp) {
        try {
            LOG_INFO("处理请求: 删除会话");
            std::string sessionId = req.matches[1];
            bool success = m_chatSDK->DeleteSession(sessionId);
            if (success) {
                resp.set_content(BuildJsonResponse(true, "删除会话成功"), "application/json");
                resp.status = 200;
            } else {
                resp.set_content(BuildJsonResponse(false, "会话不存在"), "application/json");
                resp.status = 404;
            }
        } catch (const std::exception& e) {
            LOG_ERR("删除会话异常: {}", e.what());
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }

    void ChatServer::HandleGetSessionHistory(const httplib::Request& req, httplib::Response& resp) {
        try {
            LOG_INFO("处理请求: 获取会话历史消息");
            std::string sessionId = req.matches[1];
            auto session = m_chatSDK->GetSession(sessionId);
            if (!session) {
                resp.set_content(BuildJsonResponse(false, "会话不存在"), "application/json");
                resp.status = 404;
                return;
            }
            Json::Value dataArray(Json::arrayValue);
            for (const auto& msg : session->messages)
            {
                Json::Value msgJson;
                msgJson["id"] = msg.messageId;
                msgJson["role"] = msg.role;
                msgJson["timestamp"] = static_cast<int64_t>(msg.timeStamp);
               // 构建 contents 数组（包含文本和图片）
                Json::Value contentsArr(Json::arrayValue);
                for (const auto &item : msg.contents)
                {
                  Json::Value itemObj;
                  itemObj["type"] = item.type;
                  if (item.type == "input_text") {
                    itemObj["text"] = item.text;
                  } else if (item.type == "input_image") {
                    itemObj["image_url"] = item.image_url;
                  }
                  contentsArr.append(itemObj);
                }
                msgJson["contents"] = contentsArr;
                //纯文本摘要
                std::string textContent;
                for (const auto &item : msg.contents) {
                  if (item.type == "input_text")
                    textContent += item.text;
                }
                msgJson["content"] = textContent;

                dataArray.append(msgJson);
            }
            resp.set_content(BuildJsonResponse(true, "获取历史消息成功", dataArray), "application/json");
            resp.status = 200;
        } catch (const std::exception& e) {
            LOG_ERR("获取会话历史异常: {}", e.what());
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }

    void ChatServer::HandleSendMessage(const httplib::Request& req, httplib::Response& resp) {
        try {
            LOG_INFO("处理请求: 发送消息（全量）");
            Json::Value reqJson;
            if (!ParseRequestBody(req, reqJson)) {
                resp.set_content(BuildJsonResponse(false, "请求体 JSON 格式错误"), "application/json");
                resp.status = 400;
                return;
            }
            std::string sessionId = reqJson["session_id"].asString();
            // 解析 message 字段（支持字符串或对象）
            ai_chat_sdk::Message userMsg;
            std::string userText;
            if (reqJson["message"].isString()) {
              // 纯文本模式
              userText = reqJson["message"].asString();
              userMsg = ai_chat_sdk::Message("user", userText);
            } else if (reqJson["message"].isObject()) {
              // 多模态模式
              userText = reqJson["message"].get("text", "").asString();
              const Json::Value &imgs = reqJson["message"]["images"];
              std::vector<ai_chat_sdk::ContentItem> items;
              // 先加文本（如果有）
              if (!userText.empty()) {
                ai_chat_sdk::ContentItem textItem;
                textItem.type = "input_text";
                textItem.text = userText;
                items.push_back(textItem);
              }
              // 再加图片
              if (imgs.isArray()) {
                for (const auto &img : imgs) {
                  ai_chat_sdk::ContentItem imgItem;
                  imgItem.type = "input_image";
                  imgItem.image_url =
                      img.asString();
                  items.push_back(imgItem);
                }
              }
              userMsg = ai_chat_sdk::Message("user", items);
            } else {
              resp.set_content(BuildJsonResponse(false, "消息格式错误"),
                               "application/json");
              resp.status = 400;
              return;
            }

            if (sessionId.empty() ||
                (userText.empty() && userMsg.contents.empty())) {
              resp.set_content(
                  BuildJsonResponse(false, "session_id 或消息内容不能为空"),
                  "application/json");
              resp.status = 400;
              return;
            }

            std::string aiResponse = m_chatSDK->SendMessage(sessionId, userMsg);
            (
                 sessionId,
             ai_chat_sdk::Message("user", userText)
            );
            if (aiResponse.empty()) {
                resp.set_content(BuildJsonResponse(false, "获取 AI 响应失败"), "application/json");
                resp.status = 500;
                return;
            }

            Json::Value dataJson;
            dataJson["session_id"] = sessionId;
            dataJson["response"] = aiResponse;
            resp.set_content(BuildJsonResponse(true, "发送消息成功", dataJson), "application/json");
            resp.status = 200;
        } catch (const std::exception& e) {
            LOG_ERR("发送消息异常: {}", e.what());
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }

   void ChatServer::HandleSendMessageStream(const httplib::Request& req, httplib::Response& resp) {
    try {
        LOG_INFO("处理请求: 发送消息（流式）");
        Json::Value reqJson;
        if (!ParseRequestBody(req, reqJson)) {
            resp.set_content(BuildJsonResponse(false, "请求体 JSON 格式错误"), "application/json");
            resp.status = 400;
            return;
        }

        // 参数校验
        if (!reqJson.isMember("session_id") || !reqJson.isMember("message")) {
            resp.set_content(BuildJsonResponse(false, "缺少必要参数"), "application/json");
            resp.status = 400;
            return;
        }

        std::string sessionId = reqJson["session_id"].asString();
        // 解析 message 字段
        ai_chat_sdk::Message userMsg;
        std::string userText;
        if (reqJson["message"].isString()) {
          userText = reqJson["message"].asString();
          userMsg = ai_chat_sdk::Message("user", userText);
        } else if (reqJson["message"].isObject()) {
          userText = reqJson["message"].get("text", "").asString();
          const Json::Value &imgs = reqJson["message"]["images"];
          std::vector<ai_chat_sdk::ContentItem> items;
          if (!userText.empty()) {
            ai_chat_sdk::ContentItem textItem;
            textItem.type = "input_text";
            textItem.text = userText;
            items.push_back(textItem);
          }
          if (imgs.isArray()) {
            for (const auto &img : imgs) {
              ai_chat_sdk::ContentItem imgItem;
              imgItem.type = "input_image";
              imgItem.image_url = img.asString();
              items.push_back(imgItem);
            }
          }
          userMsg = ai_chat_sdk::Message("user", items);
        } else {
          resp.set_content(BuildJsonResponse(false, "消息格式错误"),
                           "application/json");
          resp.status = 400;
          return;
        }

        if (sessionId.empty() ||
            (userText.empty() && userMsg.contents.empty())) {
          resp.set_content(
              BuildJsonResponse(false, "session_id 或消息内容不能为空"),
              "application/json");
          resp.status = 400;
          return;
        }

        // 设置 SSE 响应头
        resp.set_header("Content-Type", "text/event-stream");
        resp.set_header("Cache-Control", "no-cache");
        resp.set_header("Connection", "keep-alive");
        resp.set_header("Access-Control-Allow-Origin", "*");

        resp.set_chunked_content_provider("text/event-stream",
    [this, sessionId, userMsg](size_t offset, httplib::DataSink& sink) {
        // 这里是在多线程环境下运行的
        try {
            // 标记是否已经完成，防止 SDK 多次回调 done
            std::atomic<bool> isDone{false};
            std::atomic<bool> isFirstCall{true};

            // 只有第一次调用时才执行发送逻辑
            if (isFirstCall.exchange(false)) {
                m_chatSDK->SendMessageStream(sessionId, userMsg, [&](const std::string& chunk, bool finish) {
                    if (isDone.load()) return; // 防止重复写入

                    if (!chunk.empty()) {
                        std::string sse = "data: " + chunk + "\n\n";
                        // 检查 sink 是否可写
                        if (!sink.write(sse.data(), sse.size())) {
                            LOG_WARN("流式写入客户端断开");
                            isDone.store(true);
                            return;
                        }
                    }

                    if (finish) {
                        std::string end = "data: [DONE]\n\n";
                        sink.write(end.data(), end.size());
                        sink.done();
                        isDone.store(true);
                    }
                });
            }
        } catch (const std::exception& e) {
            LOG_ERR("流式发送消息 Lambda 异常: {}", e.what());
            std::string err = "data: [ERROR] Service Internal Error\n\n";
            sink.write(err.data(), err.size());
            sink.done();
        }
        return true;
    });
        LOG_INFO("流式响应已开始传输");

    } catch (const std::exception& e) {
        LOG_ERR("流式发送消息异常 (外层): {}", e.what());

        // 主要捕获设置 provider 之前的错误
        if(!resp.has_header("Content-Type")) {
            resp.set_content(BuildJsonResponse(false, "服务异常"), "application/json");
            resp.status = 500;
        }
    }
}

}
