#include "../include/core/SessionManager.h"
#include "../include/util/myLog.h"
#include "../include/core/common.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <iomanip>
#include <algorithm>
#include <utility>
#include <vector>

namespace ai_chat_sdk {
    //初始化
    SessionManager::SessionManager(const std::string& dbName)
      : m_dataManager(dbName)
    {
        LOG_INFO("SessionManager初始化中,正在从数据库加载会话...");
        auto dbSessions = m_dataManager.GetAllSessions();
        for(auto& session:dbSessions)
        {
            m_sessions[session->sessionId] = session;
        }

        m_sessionCounter.store(dbSessions.size());
        LOG_INFO("SessionManager 初始化完成，共加载 {} 个会话", dbSessions.size());
    }
    //生成会话 ID
    std::string SessionManager::GenerateSessionId()
    {
        int64_t currentCount = m_sessionCounter.fetch_add(1);
        std::time_t nowTime = std::time(nullptr);
        std::ostringstream oss;
        oss << "session_"
            << nowTime
            << "_"
            << std::setw(8)
            << std::setfill('0')
            << currentCount;
        std::string sessionId = oss.str();
        LOG_INFO("生成新会话ID: {}", sessionId);
        return sessionId;
    }

    //生成消息ID
    std::string SessionManager::GenerateMessageId(size_t messageCounter)
    {
        size_t currentMsgCount = messageCounter + 1;
        std::time_t nowTime = std::time(nullptr);
        std::ostringstream oss;
        oss << "msg_"
            << nowTime
            << "_"
            << std::setw(8)
            << std::setfill('0')
            << currentMsgCount;
        return oss.str();
    }

    // 创建会话
    std::string SessionManager::CreateSession(const std::string& modelName)
    {
        //1.生成唯一会话ID
        std::string sessionId = GenerateSessionId();
        //2.创建会话对象
        auto newSession = std::make_shared<Session>();
        newSession->sessionId = sessionId;
        newSession->modelName = modelName;
        newSession->createTime = std::time(nullptr);
        newSession->lastUpdateTime = newSession->createTime;
        //3.保护会话内存缓存
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            //4. 存入内存缓存
            m_sessions[sessionId] = newSession;
        }
        //5.存入数据库
        m_dataManager.InsertSession(*newSession);
        LOG_INFO("会话创建成功! ID: {}, 绑定模型: {}", sessionId, modelName);
        return sessionId;
    }

    //获取会话
    std::shared_ptr<Session> SessionManager::GetSession(const std::string & sessionId)
    {
        //1. 在内存缓存中查找
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto it = m_sessions.find(sessionId);
            if(it != m_sessions.end())
            {
                LOG_INFO("从内存缓存中找到会话: {}", sessionId);
                it->second->messages = m_dataManager.GetSessionMessages(sessionId);
                return it->second;
            }
        }
        LOG_INFO("内存中未找到会话 {}，尝试从数据库加载...", sessionId);
        // 2. 去数据库找
        auto dbSession = m_dataManager.GetSession(sessionId);
        if(dbSession)
        {
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                //防止重复插入
                 auto it = m_sessions.find(sessionId);
                if(it == m_sessions.end())
                {
                    m_sessions[sessionId] = dbSession;
                    LOG_INFO("会话 {} 已回填到内存缓存", sessionId);
                }
            }
            dbSession->messages = m_dataManager.GetSessionMessages(sessionId);
            return dbSession;
        }
        LOG_ERR("会话不存在: {}", sessionId);
        return nullptr;
    }

    //添加消息
    bool SessionManager::AddMessage(const std::string &sessionId,const Message& message)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_sessions.find(sessionId);
        if(it == m_sessions.end())
        {
            LOG_ERR("添加消息失败：会话不存在, sessionId = {}", sessionId);
            return false;
        }
        Message newMsg = message;
        newMsg.messageId = GenerateMessageId(it->second->messages.size());
        newMsg.timeStamp = std::time(nullptr);
        it->second->messages.push_back(newMsg);
        it->second->lastUpdateTime = newMsg.timeStamp;
        LOG_INFO("消息添加成功!会话ID: {}, 消息ID: {}", sessionId, newMsg.messageId);

        Message msgToSave = newMsg;
        std::string sessIdToSave = sessionId;
        m_dataManager.InsertMessage(sessIdToSave, msgToSave);
        return true;
    }

    //获取指定历史消息
     std::vector<Message> SessionManager::GetHistoryMessages(const std::string& sessionId) const
     {
        {
            std::lock_guard<std::mutex> lock(m_mutex);

            auto it = m_sessions.find(sessionId);
            if (it != m_sessions.end()) {
                // 内存里有，直接返回
                LOG_INFO("从内存获取历史消息,会话ID: {}, 消息数: {}", sessionId, it->second->messages.size());
                return it->second->messages;
            }
        }
        LOG_INFO("内存无消息缓存,从数据库查询,会话ID: {}", sessionId);
        return m_dataManager.GetSessionMessages(sessionId);
     }

     //获取会话列表
     std::vector<std::string> SessionManager::GetSessionLists() const
     {
        //1.先从数据库获取所有会话
        auto dbSessions = m_dataManager.GetAllSessions();
        std::vector<std::pair<std::time_t, std::shared_ptr<Session>>> tempList;
        //2.读取内存中的会话
        {
            std::lock_guard<std::mutex> lock(m_mutex);

            tempList.reserve(m_sessions.size()+dbSessions.size());
            for (const auto&pair : m_sessions)
            {
                tempList.emplace_back(pair.second->lastUpdateTime,pair.second);
            }
        }
        for(const auto& session:dbSessions)
        {
            bool exists = false;
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                exists = (m_sessions.find(session->sessionId)!= m_sessions.end());
            }

            if(!exists)
            {
                tempList.emplace_back(session->lastUpdateTime,session);
            }
        }
        std::sort(tempList.begin(),tempList.end(),
                [](const auto &a,const auto &b)
                {
                    return a.first > b.first;
                }
        );
        std::vector<std::string> result;
        result.reserve(tempList.size());

        for (const auto& pair : tempList) {
            result.push_back(pair.second->sessionId);
        }

        LOG_INFO("获取会话列表成功，共 {} 个会话", result.size());
        return result;


     }

     // 更新会话的最后活跃时间戳
     void SessionManager::UpdateSessionTimestamp(const std::string & sessionId)
     {
        std::time_t newTime = std::time(nullptr);
        //1.更新内存
        {
            std::lock_guard<std::mutex> lock(m_mutex);

            auto it = m_sessions.find(sessionId);
            if(it!= m_sessions.end())
            {
                it->second->lastUpdateTime = newTime;
            }
        }
        //2.更新数据库
        m_dataManager.UpdateSessionTimestamp(sessionId, newTime);
        LOG_INFO("更新会话时间戳: {}, 新时间: {}", sessionId, newTime);
     }

     // 删除指定会话
     bool SessionManager::DeleteSession(const std::string& sessionId)
     {
        {
            std::lock_guard<std::mutex> lock(m_mutex);

            auto it = m_sessions.find(sessionId);
            if (it == m_sessions.end()) {
                LOG_WARN("删除会话失败：内存中未找到, sessionId = {}", sessionId);
                // 注意：即使内存没有，也要尝试删数据库
            } else {
                m_sessions.erase(it);
                LOG_INFO("从内存删除会话: {}", sessionId);
            }
        }
        m_dataManager.DeleteSession(sessionId);
        return true;
     }

     bool SessionManager::DeleteSingleMessage(const std::string& sessionId, const std::string& messageId)
     {
        // 1. 校验会话是否存在
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_sessions.find(sessionId) == m_sessions.end())
            {
                LOG_ERR("删除消息失败：会话不存在, sessionId = {}", sessionId);
                return false;
            }
        }
        // 2. 删除数据库中的单条消息
        bool dbSuccess = m_dataManager.DeleteSingleMessage(messageId);
        if (!dbSuccess)
        {
            LOG_ERR("数据库删除消息失败, messageId = {}", messageId);
            return false;
        }
        // 3. 删除内存缓存中的对应消息
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            auto sessionIt = m_sessions.find(sessionId);
            if (sessionIt != m_sessions.end())
            {
                auto& messages = sessionIt->second->messages;
                auto msgIt = std::find_if(messages.begin(), messages.end(),
                [&](const Message& msg) {
                    return msg.messageId == messageId;
                });
                if (msgIt != messages.end())
                {
                    messages.erase(msgIt);
                    LOG_INFO("内存缓存中删除消息成功, messageId = {}", messageId);
                }
                else
                {
                    LOG_WARN("内存缓存中未找到该消息, messageId = {}", messageId);
                }
            }
        }
        UpdateSessionTimestamp(sessionId);
        LOG_INFO("单条消息删除成功!sessionId: {}, messageId: {}", sessionId, messageId);
        return true;
     }

     // 清空所有会话
    void SessionManager::ClearAllSessions()
    {
        // 1. 清空内存
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_sessions.clear();
        }

        // 2. 清空数据库
        m_dataManager.ClearAllSessions();
        LOG_WARN("已清空所有会话！");
    }
    // 获取当前会话总数
    size_t SessionManager::GetSessionCount() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_sessions.size();
    }

}
