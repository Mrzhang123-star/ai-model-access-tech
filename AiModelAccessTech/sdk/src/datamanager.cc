#include "../include/datamanager.h"

namespace ai_chat_sdk {
DataManager::DataManager(const std::string &dbName)
    : _dbName(dbName), _db(nullptr) {
  int ret = sqlite3_open(dbName.c_str(), &_db);
  if (ret != SQLITE_OK) {
    ERR("open sqlite db failed, dbName = {}", dbName);
    return;
  }
  INFO("open sqlite db success, dbName = {}", dbName);
  // 初始化数据库表
  if (!initDataBase()) {
    sqlite3_close(_db);
    _db = nullptr;
    ERR("init sqlite db failed, dbName = {}", dbName);
    return;
  }
  INFO("init sqlite db success, dbName = {}", dbName);
}

DataManager::~DataManager() {
  if (_db) {
    sqlite3_close(_db);
    _db = nullptr;
  }
}

// Session相关操作
// 插入新会话
bool DataManager::insertSession(const Session &session) {
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建sql语句
  std::string sql = R"(
        INSERT INTO sessions (session_id, model_name, create_time, update_time)
        VALUES (?, ?, ?, ?)
    )";
  // 准备sql对象
  sqlite3_stmt *stmt = nullptr;
  int ret = sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("prepare sqlite stmt failed, sql = {}", sql);
    return false;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, session.id.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, session.model_name.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int64(stmt, 3, static_cast<int64_t>(session.created_at));
  sqlite3_bind_int64(stmt, 4, static_cast<int64_t>(session.updated_at));
  // 执行sql语句
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_DONE) {
    ERR("step sqlite stmt failed, sql = {}", sql);
    sqlite3_finalize(stmt);
    return false;
  }
  // 释放语句
  sqlite3_finalize(stmt);
  INFO("insert session success, sessionId = {}", session.id);
  return true;
}
// 获取指定会话信息
std::shared_ptr<Session>
DataManager::getSession(const std::string &sessionId) const {
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建sql语句
  std::string sql = R"(
        SELECT session_id, model_name, create_time, update_time
        FROM sessions
        WHERE session_id = ?
    )";
  // 准备sql对象
  sqlite3_stmt *stmt = nullptr;
  int ret = sqlite3_prepare_v2(_db, sql.c_str(), -1, &stmt, nullptr);
  if (ret != SQLITE_OK) {
    ERR("prepare sqlite stmt failed, sql = {}", sql);
    return nullptr;
  }
  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  // 执行sql语句
  ret = sqlite3_step(stmt);
  if (ret != SQLITE_ROW) {
    ERR("step sqlite stmt failed, sql = {}", sql);
    sqlite3_finalize(stmt);
    return nullptr;
  }
  // 获取结果
  std::string modelName =
      reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
  int64_t createTime = sqlite3_column_int64(stmt, 1);
  int64_t updateTime = sqlite3_column_int64(stmt, 2);
  std::shared_ptr<Session> session = std::make_shared<Session>(modelName);
  session->created_at = static_cast<std::time_t>(createTime);
  session->updated_at = static_cast<std::time_t>(updateTime);
  session->id = sessionId;

  // 释放语句
  sqlite3_finalize(stmt);
  INFO("get session success, sessionId = {}", sessionId);
  // 获取该会话的消息列表
  session->messages = getSessionMessages(sessionId);
  INFO("get session messages success, sessionId = {}", sessionId);
  return session;
}

std::vector<std::string> DataManager::getAllSessionIds() const {
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建SQL语句
  std::string selectSQL = R"(
        SELECT session_id FROM sessions ORDER BY update_time DESC;
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt;
  int rc = sqlite3_prepare_v2(_db, selectSQL.c_str(), -1, &stmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("getAllSessionIds - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }

  std::vector<std::string> sessionIds;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    std::string sessionId =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    sessionIds.push_back(sessionId);
  }
  // 释放语句
  sqlite3_finalize(stmt);
  INFO("getAllSessionIds - 获取所有会话id成功, 会话总数：{}",
       sessionIds.size());
  return sessionIds;
}

// 获取所有会话信息,并按照更新时间降序排序
std::vector<std::shared_ptr<Session>> DataManager::getAllSessions() const {
  std::lock_guard<std::mutex> lock(_mutex);
  // 构建SQL语句
  std::string selectSQL = R"(
        SELECT session_id, model_name, create_time, update_time FROM sessions ORDER BY update_time DESC;
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt;
  int rc = sqlite3_prepare_v2(_db, selectSQL.c_str(), -1, &stmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("getAllSessionIds - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }

  std::vector<std::shared_ptr<Session>> sessions;
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    std::string sessionId =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    std::string modelName =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    int64_t createTime = sqlite3_column_int64(stmt, 2);
    int64_t updateTime = sqlite3_column_int64(stmt, 3);

    auto session = std::make_shared<Session>(modelName);
    session->id = sessionId;
    session->created_at = static_cast<std::time_t>(createTime);
    session->updated_at = static_cast<std::time_t>(updateTime);
    sessions.push_back(session);

    // 历史消息暂时不获取，需要时再通过会话id来进行获取
  }

  // 释放语句
  sqlite3_finalize(stmt);
  INFO("getAllSessions - 获取所有会话信息成功, 会话总数：{}", sessions.size());
  return sessions;
}
// 插入新消息--注意：插入消息时，需要更新会话的时间戳
bool DataManager::insertMessage(const std::string &sessionId,
                                const Message &message) {
  std::lock_guard<std::mutex> lock(_mutex);

  // 构建SQL语句
  std::string insertSQL = R"(
        INSERT INTO messages (message_id, session_id, role, content, timestamp)
        VALUES (?, ?, ?, ?, ?);
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt;
  int rc = sqlite3_prepare_v2(_db, insertSQL.c_str(), -1, &stmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("insertMessage - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }

  // 绑定参数
  sqlite3_bind_text(stmt, 1, message.id.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 3, message.role.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(stmt, 4, message.content.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_int64(stmt, 5, static_cast<int64_t>(message.timestamp));

  // 执行SQL语句
  rc = sqlite3_step(stmt);
  if (rc != SQLITE_DONE) {
    ERR("insertMessage - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }

  // 同时更新session的update_time
  std::string updateSQL = R"(
        UPDATE sessions SET update_time = ? WHERE session_id = ?;
    )";

  // 准备SQL语句
  sqlite3_stmt *updateStmt;
  rc = sqlite3_prepare_v2(_db, updateSQL.c_str(), -1, &updateStmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("insertMessage - 准备语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }

  // 绑定参数
  sqlite3_bind_int64(updateStmt, 1, static_cast<int64_t>(message.timestamp));
  sqlite3_bind_text(updateStmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);

  // 执行SQL语句
  rc = sqlite3_step(updateStmt);
  if (rc != SQLITE_DONE) {
    ERR("insertMessage - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(updateStmt);
    return false;
  }

  // 释放语句
  sqlite3_finalize(stmt);
  sqlite3_finalize(updateStmt);
  INFO("insertMessage - 插入消息成功：{}", message.id);
  return true;
}
// 获取指定会话的历史消息
std::vector<Message>
DataManager::getSessionMessages(const std::string &sessionId) const {
  std::lock_guard<std::mutex> lock(_mutex);

  // 准备SQL语句
  std::string selectSQL = R"(
        SELECT message_id, role, content, timestamp FROM messages WHERE session_id = ?;
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt;
  int rc = sqlite3_prepare_v2(_db, selectSQL.c_str(), -1, &stmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("getSessionMessages - 准备语句失败：{}", sqlite3_errmsg(_db));
    return {};
  }

  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

  // 执行SQL语句
  std::vector<Message> messages;
  while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
    Message message;
    message.id = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
    message.role = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    message.content =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    message.timestamp = static_cast<std::time_t>(sqlite3_column_int64(stmt, 3));
    messages.push_back(message);
  }
  // 检查是否正确
  if (rc != SQLITE_DONE) {
    ERR("getSessionMessages - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return {};
  }

  // 释放语句
  sqlite3_finalize(stmt);
  return messages;
}
// 删除指定会话的所有消息
bool DataManager::deleteSessionMessages(const std::string &sessionId) {
  std::lock_guard<std::mutex> lock(_mutex);

  // 构建SQL语句
  std::string deleteSQL = R"(
        DELETE FROM messages WHERE session_id = ?;
    )";

  // 准备SQL语句
  sqlite3_stmt *stmt;
  int rc = sqlite3_prepare_v2(_db, deleteSQL.c_str(), -1, &stmt, nullptr);
  if (rc != SQLITE_OK) {
    ERR("deleteSessionMessages - 准备语句失败：{}", sqlite3_errmsg(_db));
    return false;
  }

  // 绑定参数
  sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

  // 执行SQL语句
  rc = sqlite3_step(stmt);
  if (rc != SQLITE_DONE) {
    ERR("deleteSessionMessages - 执行语句失败：{}", sqlite3_errmsg(_db));
    sqlite3_finalize(stmt);
    return false;
  }

  // 释放语句
  sqlite3_finalize(stmt);
  INFO("deleteSessionMessages - 删除会话消息成功：{}", sessionId);
  return true;
}
// 初始化数据库 -- 创建数据库表
bool DataManager::initDataBase() {
  // 创建会话表
  std::string createSessionTable = R"(
        CREATE TABLE IF NOT EXISTS sessions (
            session_id TEXT PRIMARY KEY,
            model_name TEXT NOT NULL,
            create_time INTEGER NOT NULL,
            update_time INTEGER NOT NULL
        );
    )";

  // 执行创建Sessions表的SQL语句
  if (!executeSQL(createSessionTable)) {
    return false;
  }

  // 创建消息表
  std::string createMessageTable = R"(
        CREATE TABLE IF NOT EXISTS messages (
            message_id TEXT PRIMARY KEY,
            session_id TEXT NOT NULL,
            role TEXT NOT NULL,
            content TEXT NOT NULL,
            timestamp INTEGER NOT NULL,
            FOREIGN KEY (session_id) REFERENCES sessions(session_id) ON DELETE CASCADE
        );
    )";

  // 执行创建Messages表的SQL语句
  if (!executeSQL(createMessageTable)) {
    return false;
  }
  return true;
}
// 执行SQL语句的工具函数
bool DataManager::executeSQL(const std::string &sql) {
  if (!_db) {
    ERR("db is nullptr, cannot execute sql");
    return false;
  }
  int ret = sqlite3_exec(_db, sql.c_str(), nullptr, nullptr, nullptr);
  if (ret != SQLITE_OK) {
    ERR("execute sqlite sql failed, sql = {}", sql);
    return false;
  }
  INFO("execute sqlite sql success, sql = {}", sql);
  return true;
}

// 更新指定会话的时间戳
bool DataManager::updateSessionTimestamp(const std::string &sessionId, std::time_t timestamp)
{
    std::lock_guard<std::mutex> lock(_mutex);

    // 构建SQL语句
    std::string updateSQL = R"(
        UPDATE sessions SET update_time = ? WHERE session_id = ?;
    )";

    // 准备SQL语句
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(_db, updateSQL.c_str(), -1, &stmt, nullptr);
    if(rc != SQLITE_OK){
        ERR("updateSessionTimestamp - 准备语句失败：{}", sqlite3_errmsg(_db));
        return false;
    }

    // 绑定参数
    sqlite3_bind_int64(stmt, 1, static_cast<int64_t>(timestamp));
    sqlite3_bind_text(stmt, 2, sessionId.c_str(), -1, SQLITE_TRANSIENT);

    // 执行SQL语句
    rc = sqlite3_step(stmt);
    if(rc != SQLITE_DONE){
        ERR("updateSessionTimestamp - 执行语句失败：{}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }

    // 释放语句
    sqlite3_finalize(stmt);
    INFO("updateSessionTimestamp - 更新会话时间戳成功：{}", sessionId);
    return true;
}
// 删除指定会话--注意：删除会话时，也需要删除该会话中管理的所有的消息
bool DataManager::deleteSession(const std::string &sessionId)
{
    std::lock_guard<std::mutex> lock(_mutex);

    // 构建SQL语句
    std::string deleteSQL = R"(
        DELETE FROM sessions WHERE session_id = ?;
    )";

    // 准备SQL语句
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(_db, deleteSQL.c_str(), -1, &stmt, nullptr);
    if(rc != SQLITE_OK){
        ERR("deleteSession - 准备语句失败：{}", sqlite3_errmsg(_db));
        return false;
    }

    // 绑定参数
    sqlite3_bind_text(stmt, 1, sessionId.c_str(), -1, SQLITE_TRANSIENT);

    // 执行SQL语句
    rc = sqlite3_step(stmt);
    if(rc != SQLITE_DONE){
        ERR("deleteSession - 执行语句失败：{}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }

    // 释放语句
    sqlite3_finalize(stmt);
    INFO("deleteSession - 删除会话成功：{}", sessionId);
    return true;
}
// 删除所有会话
bool DataManager::clearAllSessions()
{
    std::lock_guard<std::mutex> lock(_mutex);

    // 构建SQL语句
    std::string deleteSQL = R"(
        DELETE FROM sessions;
    )";

    // 准备SQL语句
    sqlite3_stmt* stmt;
    int rc = sqlite3_prepare_v2(_db, deleteSQL.c_str(), -1, &stmt, nullptr);
    if(rc != SQLITE_OK){
        ERR("clearAllSessions - 准备语句失败：{}", sqlite3_errmsg(_db));
        return false;
    }

    // 执行SQL语句
    rc = sqlite3_step(stmt);
    if(rc != SQLITE_DONE){
        ERR("clearAllSessions - 执行语句失败：{}", sqlite3_errmsg(_db));
        sqlite3_finalize(stmt);
        return false;
    }

    // 释放语句
    sqlite3_finalize(stmt);
    INFO("clearAllSessions - 删除所有会话成功");
    return true;
}

} // namespace ai_chat_sdk
