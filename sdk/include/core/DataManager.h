#pragma once
#include "common.h"
#include <vector>
#include <sqlite3.h>
#include <mutex>
#include <memory>

namespace ai_chat_sdk {
    class DataManager{
        public:
            //指定数据库文件名
            explicit DataManager(const std::string & dbName);
            ~DataManager();
            DataManager(const DataManager&) = delete;
            DataManager& operator=(const DataManager&) = delete;

            //会话相关操作
            //插入新会话
            bool InsertSession(const Session& session);
            //更新会话最后时间戳
            bool UpdateSessionTimestamp(const Session& session,std::time_t timestamp);
            //更新指定会话的时间戳 (通过 ID)
            bool UpdateSessionTimestamp(const std::string& sessionId, std::time_t timestamp);
            //删除指定会话
            bool DeleteSession(const std::string& sessionId);
            bool ClearAllSessions();

            //获取指定会话信息
            std::shared_ptr<Session> GetSession(const std::string& sessionId) const;
            //获取所有会话 ID 列表
            std::vector<std::string> GetAllSessionIds() const;
            //获取所有会话信息
            std::vector<std::shared_ptr<Session>> GetAllSessions() const;
            // 获取当前会话总数
            size_t GetSessionCount() const;
            
            //消息相关操作
            //插入新消息
            bool InsertMessage(const std::string& sessionId, const Message& message);
            //删除指定会话的所有消息
            bool DeleteSessionMessages(const std::string& sessionId);
            //删除单个消息
            bool DeleteSingleMessage(const std::string& messageId); 
            //获取指定会话的所有历史消息
            std::vector<Message> GetSessionMessages(const std::string& sessionId) const;
        private:
            //初始化数据库
            bool InitDataBase();
            // 执行无返回值的 SQL 语句
            bool ExecuteSQL(const std::string& sql);

            sqlite3* m_db = nullptr;// SQLite 数据库句柄
            std::string m_dbName; // 数据库文件名
            mutable std::mutex m_mutex;// 互斥锁：保护数据库操作
    };

}