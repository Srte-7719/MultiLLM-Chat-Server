#include "../include/core/DataManager.h"
#include "../include/util/myLog.h"
#include <sqlite3.h>
#include <memory>
#include <mutex>
#include <vector>
#include <string>
#include <jsoncpp/json/json.h>

namespace  ai_chat_sdk
{
    //数据库连接与配置
    DataManager::DataManager(const std::string& dbName)
        : m_db(nullptr), m_dbName(dbName)
    {
        LOG_INFO("正在打开数据库：{}",dbName);
        int rc = sqlite3_open(dbName.c_str(), &m_db);
        if (rc != SQLITE_OK) {
            LOG_ERR("打开数据库失败: {}", sqlite3_errstr(rc));
            m_db = nullptr;
            return;
        }
         ExecuteSQL("PRAGMA foreign_keys = ON;");

         if (!InitDataBase()) {
            LOG_ERR("初始化数据库表失败，正在关闭连接...");
            sqlite3_close(m_db);
            m_db = nullptr;
            return;
        }

        LOG_INFO("数据库初始化成功: {}", dbName);
    }
    DataManager::~DataManager() {
        // 检查数据库句柄
        if (m_db) {
            LOG_INFO("正在关闭数据库连接...");
            int rc = sqlite3_close(m_db);
            if (rc != SQLITE_OK) {
                LOG_ERR("关闭数据库失败: {}", sqlite3_errstr(rc));
            } else {
                LOG_INFO("数据库连接已安全关闭");
            }
            m_db = nullptr;
        }
    }
     //初始化建表
     bool DataManager::InitDataBase()
    {
        LOG_INFO("正在检查/初始化数据库表结构...");
        //创建会话表

        std::string createSessionTable = R"(
            CREATE TABLE IF NOT EXISTS sessions (
                session_id TEXT PRIMARY KEY NOT NULL,
                model_name TEXT NOT NULL,
                create_time INTEGER NOT NULL,
                update_time INTEGER NOT NULL
            );
        )";
        if (!ExecuteSQL(createSessionTable)) {
            LOG_ERR("创建失败");
            return false;
        }
        //消息表
        std::string createMessageTable = R"(
            CREATE TABLE IF NOT EXISTS messages (
                message_id TEXT PRIMARY KEY NOT NULL,
                session_id TEXT NOT NULL,
                role TEXT NOT NULL,
                content TEXT NOT NULL,
                timestamp INTEGER NOT NULL,
                FOREIGN KEY (session_id)
                    REFERENCES sessions(session_id)
                    ON DELETE CASCADE
            );
        )";
        if (!ExecuteSQL(createMessageTable)) {
            LOG_ERR("创建消息表失败");
            return false;
        }
    LOG_INFO("初始化完成");
    return true;
    }

    //无返回值的SQL语句
    bool DataManager::ExecuteSQL(const std::string& sql)
    {
        if (!m_db) {
            LOG_ERR("ExecuteSQL 失败：数据库未初始化");
            return false;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        char* errorMsg = nullptr;
        //执行
        int rc = sqlite3_exec(m_db, sql.c_str(), nullptr, nullptr, &errorMsg);
        //检查执行结果
        if (rc != SQLITE_OK) {
            LOG_ERR("ExecuteSQL 失败: {}", errorMsg);
            sqlite3_free(errorMsg);
            return false;
        }
         return true;
    }

    //插入会话
    bool DataManager::InsertSession(const Session& session) {

        if (!m_db) {
            LOG_ERR("InsertSession 失败：数据库未初始化");
            return false;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        //防止SQL注入
        std::string insertSQL = R"(
            INSERT INTO sessions (session_id, model_name, create_time, update_time)
            VALUES (?, ?, ?, ?);
        )";
        sqlite3_stmt* stmt = nullptr;
        int rc = sqlite3_prepare_v2(
            m_db,
            insertSQL.c_str(),
            -1,
            &stmt,
            nullptr
        );
        if (rc != SQLITE_OK) {
            LOG_ERR("InsertSession - 准备语句失败: {}", sqlite3_errmsg(m_db));
            return false;
        }
        //绑定参数
        sqlite3_bind_text(stmt, 1, session.sessionId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, session.modelName.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(stmt, 3, static_cast<int64_t>(session.createTime));
        sqlite3_bind_int64(stmt, 4, static_cast<int64_t>(session.lastUpdateTime));
        rc = sqlite3_step(stmt);

        bool success = false;
        if (rc == SQLITE_DONE) {
            success = true;
            LOG_INFO("InsertSession - 会话插入成功: {}", session.sessionId);
        } else {
            LOG_ERR("InsertSession - 执行失败: {}", sqlite3_errmsg(m_db));
        }
        sqlite3_finalize(stmt);
        return success;
    }


    //获取会话
    std::shared_ptr<Session> DataManager::GetSession(const std::string& sessionId) const {
        if (!m_db) {
            LOG_ERR("GetSession 失败：数据库未初始化");
            return nullptr;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        std::string selectSQL = R"(
            SELECT model_name, create_time, update_time
            FROM sessions
            WHERE session_id = ?;
        )";
         sqlite3_stmt* stmt = nullptr;
        int rc = sqlite3_prepare_v2(m_db, selectSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("GetSession - 准备语句失败: {}", sqlite3_errmsg(m_db));
            return nullptr;
        }
        //绑定参数
        sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
        //执行查询
        std::shared_ptr<Session> session = nullptr;
        rc = sqlite3_step(stmt);
        if(rc == SQLITE_ROW)
        {
            //读取数据
            const char* modelNamePtr = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            int64_t createTime = sqlite3_column_int64(stmt, 1);
            int64_t updateTime = sqlite3_column_int64(stmt, 2);
            //构造 Session 对象
            session = std::make_shared<Session>();
            session->sessionId = sessionId;
            if (modelNamePtr) {
                session->modelName = modelNamePtr;
            }
            session->createTime = static_cast<std::time_t>(createTime);
            session->lastUpdateTime = static_cast<std::time_t>(updateTime);

            LOG_INFO("GetSession - 查询成功: {}", sessionId);
        }
        else if (rc == SQLITE_DONE)
        {
            LOG_WARN("GetSession - 会话不存在: {}", sessionId);
        }
        else
        {
            LOG_ERR("GetSession - 执行失败: {}", sqlite3_errmsg(m_db));
        }
        sqlite3_finalize(stmt);
        return session;
    }

    //插入消息
    bool DataManager::InsertMessage(const std::string& sessionId, const Message& message) {
        if (!m_db) {
            LOG_ERR("InsertMessage 失败：数据库未初始化");
            return false;
        }
        LOG_INFO("正在插入消息到会话: {}", sessionId);
        std::lock_guard<std::mutex> lock(m_mutex);

        //开启事务
        char* errMsg = nullptr;
        int rc = sqlite3_exec(m_db, "BEGIN TRANSACTION;", nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            LOG_ERR("InsertMessage - 开启事务失败: {}", errMsg);
            sqlite3_free(errMsg);
            return false;
        }

        bool success = false; // 最终是否成功

        std::string insertMsgSQL = R"(
        INSERT INTO messages (message_id, session_id, role, content, timestamp)
            VALUES (?, ?, ?, ?, ?);
        )";
        //更新会话时间戳
        std::string updateSessSQL = R"(
            UPDATE sessions SET update_time = ? WHERE session_id = ?;
        )";
        sqlite3_stmt* msgStmt = nullptr;  // 插入消息的语句
        sqlite3_stmt* updStmt = nullptr;  // 更新时间的语句


        rc = sqlite3_prepare_v2(m_db, insertMsgSQL.c_str(), -1, &msgStmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("InsertMessage - 准备消息语句失败: {}", sqlite3_errmsg(m_db));
            goto Rollback;
        }

        // 绑定消息参数
        //多模态contents序列化成JSON字符串
        {
            Json::Value contentArray;
            for(const auto & item:message.contents)
            {
                Json::Value itemObj;
                itemObj["type"] = item.type;
                if(item.type == "input_text")
                {
                    itemObj["text"] = item.text;
                }
                else if(item.type == "input_image")
                {
                    itemObj["image_url"] = item.image_url;
                }
                contentArray.append(itemObj);
            }
            Json::StreamWriterBuilder writer;
            writer["indentation"] = "";
            std::string contentStr = Json::writeString(writer, contentArray);
            sqlite3_bind_text(msgStmt, 1, message.messageId.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(msgStmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(msgStmt, 3, message.role.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(msgStmt, 4, contentStr.c_str(), -1, SQLITE_TRANSIENT); // 绑定JSON
            sqlite3_bind_int64(msgStmt, 5, static_cast<int64_t>(message.timeStamp));
        }//块结束
        rc = sqlite3_step(msgStmt);
        if (rc != SQLITE_DONE) {
            LOG_ERR("InsertMessage - 插入消息失败: {}", sqlite3_errmsg(m_db));
            goto Rollback;
        }

        rc = sqlite3_prepare_v2(m_db, updateSessSQL.c_str(), -1, &updStmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("InsertMessage - 准备更新语句失败: {}", sqlite3_errmsg(m_db));
            goto Rollback;
        }

        // 绑定更新参数
        sqlite3_bind_int64(updStmt, 1, static_cast<int64_t>(message.timeStamp));
        sqlite3_bind_text(updStmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(updStmt);
        if (rc != SQLITE_DONE) {
            LOG_ERR("InsertMessage - 更新时间戳失败: {}", sqlite3_errmsg(m_db));
            goto Rollback;
        }

        //提交事务
        rc = sqlite3_exec(m_db, "COMMIT;", nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            LOG_ERR("InsertMessage - 提交事务失败: {}", errMsg);
            sqlite3_free(errMsg);
            goto Rollback;
        }

        success = true;
        LOG_INFO("InsertMessage - 消息插入成功: {}", message.messageId);
        goto Cleanup;
    Rollback:
        LOG_WARN("InsertMessage - 操作失败，正在回滚事务...");
        sqlite3_exec(m_db, "ROLLBACK;", nullptr, nullptr, nullptr);
        goto Cleanup;
    Cleanup:
        if (msgStmt) sqlite3_finalize(msgStmt);
        if (updStmt) sqlite3_finalize(updStmt);
        if (errMsg) sqlite3_free(errMsg);
        return success;
    }

    // 更新指定会话的时间戳
    bool DataManager::UpdateSessionTimestamp(const Session& session, std::time_t timestamp)
    {
        if (!m_db) return false;
        std::lock_guard<std::mutex> lock(m_mutex);

        std::string updateSQL = R"(UPDATE sessions SET update_time = ? WHERE session_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, updateSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("UpdateSessionTimestamp - 准备失败: {}", sqlite3_errmsg(m_db));
            return false;
        }
        // 从Session对象里取sessionId
        sqlite3_bind_int64(stmt, 1, static_cast<int64_t>(timestamp));
        sqlite3_bind_text(stmt, 2, session.sessionId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(stmt);
        bool success = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (success) {
            LOG_INFO("UpdateSessionTimestamp - 成功: {}", session.sessionId);
        }
        return success;
    }

    //删除指定会话
     bool DataManager::DeleteSession(const std::string& sessionId) {
        if (!m_db) return false;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string deleteSQL = R"(DELETE FROM sessions WHERE session_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, deleteSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("DeleteSession - 准备失败: {}", sqlite3_errmsg(m_db));
            return false;
        }

        sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(stmt);
        bool success = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (success) {
            LOG_INFO("DeleteSession - 成功（级联删除消息）: {}", sessionId);
        }
        return success;
    }
    // 获取所有会话 ID
    std::vector<std::string> DataManager::GetAllSessionIds() const {
        std::vector<std::string> result;
        if (!m_db) return result;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string selectSQL = R"(SELECT session_id FROM sessions ORDER BY update_time DESC;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, selectSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("GetAllSessionIds - 准备失败: {}", sqlite3_errmsg(m_db));
            return result;
        }

        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            const char* idPtr = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            if (idPtr) {
                result.push_back(idPtr);
            }
        }

        sqlite3_finalize(stmt);
        LOG_INFO("GetAllSessionIds - 获取到 {} 个会话", result.size());
        return result;
    }
    //获取所有会话信息
    std::vector<std::shared_ptr<Session>> DataManager::GetAllSessions() const {
        std::vector<std::shared_ptr<Session>> result;
        if (!m_db) return result;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string selectSQL = R"(SELECT session_id, model_name, create_time, update_time FROM sessions ORDER BY update_time DESC;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, selectSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("GetAllSessions - 准备失败: {}", sqlite3_errmsg(m_db));
            return result;
        }

        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            auto session = std::make_shared<Session>();

            const char* sId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            const char* mName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));

            if (sId) session->sessionId = sId;
            if (mName) session->modelName = mName;
            session->createTime = static_cast<std::time_t>(sqlite3_column_int64(stmt, 2));
            session->lastUpdateTime = static_cast<std::time_t>(sqlite3_column_int64(stmt, 3));

            result.push_back(session);
        }

        sqlite3_finalize(stmt);
        LOG_INFO("GetAllSessions - 获取到 {} 个会话", result.size());
        return result;
    }
    //获取会话总数
    size_t DataManager::GetSessionCount() const {
        size_t count = 0;
        if (!m_db) return count;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string selectSQL = R"(SELECT COUNT(*) FROM sessions;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, selectSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("GetSessionCount - 准备失败: {}", sqlite3_errmsg(m_db));
            return 0;
        }

        rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) {
            count = static_cast<size_t>(sqlite3_column_int64(stmt, 0));
        }

        sqlite3_finalize(stmt);
        return count;
    }
    // 清空所有会话
     bool DataManager::ClearAllSessions() {
        if (!m_db) return false;
        LOG_WARN("正在清空所有会话！");
        return ExecuteSQL("DELETE FROM sessions;");
    }

    //获取指定会话的所有消息
    std::vector<Message> DataManager::GetSessionMessages(const std::string& sessionId) const {
        std::vector<Message> result;
        if (!m_db) return result;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string selectSQL = R"(SELECT message_id, role, content, timestamp FROM messages WHERE session_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, selectSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("GetSessionMessages - 准备失败: {}", sqlite3_errmsg(m_db));
            return result;
        }

        sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

        while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
            Message msg;
            const char* mId = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
            const char* role = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            const char* content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));

            if (mId) msg.messageId = mId;
            if (role) msg.role = role;
            msg.timeStamp = static_cast<std::time_t>(sqlite3_column_int64(stmt, 3));
            if (content)
            {
                std::string contentStr = content;
                Json::Value contentArray;
                Json::CharReaderBuilder reader;
                std::string parseErr;
                std::istringstream iss(contentStr);
                if (Json::parseFromStream(reader, iss, &contentArray, &parseErr) && contentArray.isArray()) {
                    for(const auto& item : contentArray) {
                        ContentItem ci;
                        ci.type = item["type"].asString();
                         if(ci.type == "input_text")
                         {
                            ci.text = item["text"].asString();
                         }
                         else if (ci.type == "input_image")
                         {
                            ci.image_url = item["image_url"].asString();
                         }
                         msg.contents.push_back(ci);
                    }
                }
                else
                {
                    ContentItem ci;
                    ci.type = "input_text";
                    ci.text = contentStr;
                    msg.contents.push_back(ci);
                }
            }
            result.push_back(msg);
        }

        sqlite3_finalize(stmt);
        LOG_INFO("GetSessionMessages - 会话 {} 获取到 {} 条消息", sessionId, result.size());
        return result;
    }

    //删除指定会话的所有消息
    bool DataManager::DeleteSessionMessages(const std::string& sessionId) {
        if (!m_db) return false;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string deleteSQL = R"(DELETE FROM messages WHERE session_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, deleteSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("DeleteSessionMessages - 准备失败: {}", sqlite3_errmsg(m_db));
            return false;
        }

        sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(stmt);
        bool success = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (success) {
            LOG_INFO("DeleteSessionMessages - 成功: {}", sessionId);
        }
        return success;
    }
    // 删除单条消息
    bool DataManager::DeleteSingleMessage(const std::string& messageId) {
        if (!m_db) return false;

        std::lock_guard<std::mutex> lock(m_mutex);

        std::string deleteSQL = R"(DELETE FROM messages WHERE message_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, deleteSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("DeleteSingleMessage - 准备失败: {}", sqlite3_errmsg(m_db));
            return false;
        }

        sqlite3_bind_text(stmt, 1, messageId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(stmt);
        bool success = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (success) {
            LOG_INFO("DeleteSingleMessage - 成功: {}", messageId);
        }
        return success;
    }
        // 【新增实现】通过 ID 更新时间戳
    bool DataManager::UpdateSessionTimestamp(const std::string& sessionId, std::time_t timestamp)
    {
        if (!m_db) return false;
        std::lock_guard<std::mutex> lock(m_mutex);

        std::string updateSQL = R"(UPDATE sessions SET update_time = ? WHERE session_id = ?;)";
        sqlite3_stmt* stmt = nullptr;

        int rc = sqlite3_prepare_v2(m_db, updateSQL.c_str(), -1, &stmt, nullptr);
        if (rc != SQLITE_OK) {
            LOG_ERR("UpdateSessionTimestamp (ID) - 准备失败: {}", sqlite3_errmsg(m_db));
            return false;
        }

        sqlite3_bind_int64(stmt, 1, static_cast<int64_t>(timestamp));
        sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);

        rc = sqlite3_step(stmt);
        bool success = (rc == SQLITE_DONE);

        sqlite3_finalize(stmt);

        if (success) {
            LOG_INFO("UpdateSessionTimestamp (ID) - 成功: {}", sessionId);
        }
        return success;
    }
}
