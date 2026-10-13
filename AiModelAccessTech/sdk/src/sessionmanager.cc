#include "../include/sessionmanager.h"
#include <iomanip>
#include <sstream>
#include <vector>

namespace ai_chat_sdk {
SessionManager::SessionManager(const std::string &dbName)
    : _dataManager(dbName) {
  // 从数据库中获取所有对话
  auto sessions = _dataManager.getAllSessions();
  for (const auto &session : sessions) {
    _sessions[session->id] = session;
  }
}
// 创建会话，提供模型名称
std::string SessionManager::createSession(const std::string &modelName) {
  _mutex.lock();
  // 生成会话id
  std::string sessionId = generateSessionId();

  // 创建会话，并设置会话id
  auto session = std::make_shared<Session>(modelName);
  session->id = sessionId;
  session->created_at = std::time(nullptr);
  session->updated_at = session->created_at;

  // 将会话入到会话列表
  _sessions[sessionId] = session;
  _mutex.unlock();

  // 将会话保存到数据库
  _dataManager.insertSession(*session);
  return sessionId;
}

// 通过会话ID获取会话信息
// 从会话列表中获取会话
std::shared_ptr<Session>
SessionManager::getSession(const std::string &sessionId) {
  // 先在内存中查找
  std::shared_ptr<Session> session;
  {
    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _sessions.find(sessionId);
    if (it != _sessions.end()) {
      session = it->second;
    }
  }

  if (session) {
    // 获取当前会话的历史消息
    session->messages = _dataManager.getSessionMessages(sessionId);
    return session;
  }

  // 内存中没有找到，从数据库中查找
  session = _dataManager.getSession(sessionId);
  if (session) {
    std::lock_guard<std::mutex> lock(_mutex);
    auto it = _sessions.find(sessionId);
    if (it == _sessions.end()) {
      // 内存中没有找到，将会话添加到会话列表
      _sessions[sessionId] = session;
    }
    // 获取当前会话的历史消息
    session->messages = _dataManager.getSessionMessages(sessionId);
    return session;
  }
  return nullptr;
}
  // 往某个会话中添加消息
  bool SessionManager::addMessage(const std::string &sessionId,
                                  const Message &message) {
    _mutex.lock();

    // 获取到sessionId对应的会话
    auto it = _sessions.find(sessionId);
    if (it == _sessions.end()) {
      _mutex.unlock();
      return false;
    }

    // 创建消息
    Message msg(message.role, message.content);
    msg.id = generateMessageId(it->second->messages.size());
    msg.timestamp = std::time(nullptr); // 设置消息时间戳
    INFO("message Info: content {}  timestamap {}", msg.content,
         msg.timestamp);

    // 将消息添加到会话中
    it->second->messages.push_back(msg);
    it->second->updated_at = std::time(nullptr);
    INFO("add message success, sessionId = {}, message.content = {}", sessionId,
         msg.content);
    _mutex.unlock();

    // 将会话保存到数据库
    _dataManager.insertMessage(sessionId, msg);
    return true;
  }
  // 获取某个会话的所有历史消息
  std::vector<Message> SessionManager::getHistoryMessages(const std::string &sessionId) const
  {
    // 先从内存中获取会话消息，如果内存中获取不到，再到数据库中获取
    std::shared_ptr<Session> session;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _sessions.find(sessionId);
        if(it != _sessions.end()){
            session = it->second;
        }
    }
    if(session){
        return session->messages;
    }

    // 从数据库中获取消息列表
    return _dataManager.getSessionMessages(sessionId);
  }
  // 更新会话时间戳
  void SessionManager::updateSessionTimestamp(const std::string &sessionId)
  {
    std::time_t timestamp = std::time(nullptr);
    {
        std::lock_guard<std::mutex> lock(_mutex);
        auto it = _sessions.find(sessionId);
        if(it != _sessions.end()){
            it->second->updated_at = timestamp;
        }
    }

    // 更新数据库中的会话时间戳
    _dataManager.updateSessionTimestamp(sessionId, timestamp);
  }
  // 获取会话所有会话列表
  std::vector<std::string> SessionManager::getSessionLists() const
  {
    auto sessions = _dataManager.getAllSessions();

    std::lock_guard<std::mutex> lock(_mutex);
    // 构建一个临时对话列表，将其内容的会话按照会话更新的时间戳降序排列
    std::vector<std::pair<std::time_t, std::shared_ptr<Session>>> temp;
    temp.reserve(_sessions.size());

    // 将会话添加到临时列表中
    for(const auto& pair : _sessions){
        temp.emplace_back(pair.second->updated_at, pair.second);
    }

    // 将数据库中的会话添加到临时列表中
    for(const auto& session : sessions){
        if(_sessions.find(session->id) == _sessions.end()){
            temp.emplace_back(session->updated_at, session);
        }
    }

    // 按照会话更新时间戳降序排序
    std::sort(temp.begin(), temp.end(), [](const auto& a, const auto& b){
        return a.first > b.first;
    });

    std::vector<std::string> sessionIds;
    sessionIds.reserve(_sessions.size());
    // 从临时列表中提取会话id
    for(const auto& pair : temp){
        sessionIds.push_back(pair.second->id);
    }
    return sessionIds;
  }
  // 删除某个会话
  bool SessionManager::deleteSession(const std::string &sessionId)
  {
    _mutex.lock();
    auto it = _sessions.find(sessionId);
    if(it == _sessions.end()){
        _mutex.unlock();
        return false;
    }

    // 从内存中删除会话
    _sessions.erase(it);
    _mutex.unlock();

    // 从数据库中删除会话
    _dataManager.deleteSession(sessionId);
    return true;
  }
  // 清空所有会话
  void SessionManager::clearAllSessions()
  {
    _mutex.lock();
    _sessions.clear();
    _mutex.unlock();

    // 清空数据库中的所有会话
    _dataManager.clearAllSessions();
  }
  // 获取会话总数
  size_t SessionManager::getSessionCount() const
  {
    std::lock_guard<std::mutex> lock(_mutex);
    return _sessions.size();
  }
  std::string SessionManager::generateSessionId() {
    // 会话计数自增
    _sessionCounter.fetch_add(1);
    std::time_t time = std::time(nullptr);

    // 生成会话id
    std::ostringstream os;
    //  session_1234567890_00000001
    os << "session_" << time << "_" << std::setw(8) << std::setfill('0')
       << _sessionCounter;
    return os.str();
  }
  std::string SessionManager::generateMessageId(size_t messageCounter) {
    messageCounter++;
    std::time_t time = std::time(nullptr);

    std::ostringstream os;
    os<<"msg_"<<time<<"_"<<std::setw(8)<<std::setfill('0')<<messageCounter;
    return os.str();
  }
}// namespace ai_chat_sdk
