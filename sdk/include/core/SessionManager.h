#pragma once
#include "common.h"
#include "DataManager.h"
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <atomic>

namespace ai_chat_sdk {
    class SessionManager{
        public:
        explicit SessionManager(const std::string& dbName = "chatDB.db");
        //创建会话
        std::string CreateSession(const std::string& modelName);
        //通过会话id找会话
        std::shared_ptr<Session> GetSession(const std::string& sessionId);
        //删除会话
        bool DeleteSession(const std::string& sessionId);
        // 删除单条消息
        bool DeleteSingleMessage(const std::string& sessionId, const std::string& messageId);
        //清空所有会话
        void ClearAllSessions();
        //2.消息管理
        //指定会话添加消息
        bool AddMessage(const std::string& sessionId,const Message& Message);
        //获取指定会话历史消息
        std::vector<Message> GetHistoryMessages(const std::string& sessionId) const;

        //3.会话查询与统计
        void UpdateSessionTimestamp(const std::string & sessionId);
        std::vector<std::string> GetSessionLists() const;
        size_t GetSessionCount() const;


        private:
        std::string GenerateSessionId();//生成唯一会话ID
        std::string GenerateMessageId(size_t messageCounter);//生成唯一消息id

        std::unordered_map<std::string, std::shared_ptr<Session>> m_sessions;//内存会话缓存
        mutable std::mutex m_mutex;
        std::atomic<int64_t> m_sessionCounter {0};//会话计数器
        DataManager m_dataManager;
    };

}
